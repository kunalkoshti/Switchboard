#include "scheduler.h"

#include <cassert>
#include <cstdio>
#include <stdexcept>

thread_local Fiber *t_running = nullptr;
thread_local Scheduler *t_scheduler = nullptr;

extern "C" void fiber_switch(FiberContext *old_ctx, FiberContext *new_ctx);

extern "C" void fiber_trampoline() {
  Fiber *f = t_running;
  try {
    f->fn();
  } catch (...) {
    f->exception = std::current_exception();
  }
  f->state = FINISHED;
  t_scheduler->fiber_exit();
}

void Scheduler::prime_fiber_context(Fiber *f) {
  uint64_t *sp = reinterpret_cast<uint64_t *>(f->stack + STACK_SIZE);
  // Align to 16 bytes, then subtract 8 for the "return address" slot (currently
  // isn't necessary as we are using posix_memalign for stack with
  // PAGE_SIZE=4096 but still added if any other stack allocation method is
  // used)
  sp = reinterpret_cast<uint64_t *>((reinterpret_cast<uint64_t>(sp) & ~15ULL) -
                                    8);
  // Place the trampoline address as the "return address"
  *sp = reinterpret_cast<uint64_t>(&fiber_trampoline);

  f->fctx.rsp = reinterpret_cast<uint64_t>(sp);
  f->fctx.rbp = 0;
  f->fctx.rbx = 0;
  f->fctx.r12 = 0;
  f->fctx.r13 = 0;
  f->fctx.r14 = 0;
  f->fctx.r15 = 0;
  f->fctx.rip = reinterpret_cast<uint64_t>(&fiber_trampoline);
}

void Scheduler::run() {
  t_scheduler = this;

  while (!ready_.empty()) {
    t_running = ready_.front();
    ready_.pop_front();
    t_running->state = RUNNING;
    fiber_switch(&sched_ctx_, &t_running->fctx);

    if (t_running == nullptr) {
    } else if (t_running->state == FINISHED) {
      if (t_running->exception)
        exceptions_.push_back(std::move(t_running->exception));
      delete t_running;
      t_running = nullptr;
    }
  }

  t_running = nullptr;
  t_scheduler = nullptr;

  if (!exceptions_.empty()) {
    for (const auto &ex_ptr : exceptions_) {
      try {
        std::rethrow_exception(ex_ptr);
      } catch (const std::exception &e) {
        fprintf(stderr, "Fiber exception: %s\n", e.what());
      } catch (...) {
        fprintf(stderr, "Fiber exception: unknown\n");
      }
    }
    exceptions_.clear();
    throw std::runtime_error("One or more fibers failed with an exception.");
  }
  if (waiting_count_ > 0) {
    throw std::runtime_error(
        "One or more fibers are blocked waiting for a channel. Deadlock!");
  }
}

void Scheduler::yield() {
  assert(t_running != nullptr);
  t_running->state = READY;
  ready_.push_back(t_running);
  Fiber *prev = t_running;
  t_running = nullptr;
  fiber_switch(&prev->fctx, &sched_ctx_);
}

void Scheduler::yield_blocked() {
  waiting_count_++;
  assert(t_running != nullptr && "yield_blocked() called outside a fiber!");
  t_running->state = BLOCKED;
  Fiber *prev = t_running;
  t_running = nullptr;
  fiber_switch(&prev->fctx, &sched_ctx_);
  waiting_count_--;
}

void Scheduler::fiber_exit() {
  assert(t_running != nullptr && "fiber_exit() called outside a fiber!");
  Fiber *prev = t_running;
  fiber_switch(&prev->fctx, &sched_ctx_);
  __builtin_unreachable();
}

void Scheduler::spawn(std::function<void()> fn) {
  Fiber *f = Fiber::create_fiber(fn);
  prime_fiber_context(f);
  ready_.push_back(f);
}

void Scheduler::enqueue(Fiber *f) {
  f->state = READY;
  ready_.push_back(f);
}

void yield() {
  assert(t_scheduler != nullptr && t_running != nullptr &&
         "yield() called outside scheduler context");
  t_scheduler->yield();
}