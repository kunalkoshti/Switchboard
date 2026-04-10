#include "fiber.h"
#include <cassert>

thread_local Fiber *t_running = nullptr;
thread_local FiberContext *t_sched_ctx = nullptr;

// Bridges raw C ucontext with C++ lambdas and handles cleanup
extern "C" void fiber_trampoline() {
  Fiber *f = t_running;
  try {
    f->fn();
  } catch (...) {
    f->exception = std::current_exception();
  }
  f->state = FINISHED;
  fiber_switch(&f->fctx, t_sched_ctx);
}

void prime_fiber_context(Fiber *f) {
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

Fiber *create_fiber(std::function<void()> fn) {
  Fiber *f = new Fiber();
  f->fn = std::move(fn);
  f->state = READY;
  void *mem;

  // Allocate page-aligned memory for the stack (needed for mprotect guard pages
  // later)
  if (posix_memalign(&mem, PAGE_SIZE, STACK_SIZE) != 0) {
    delete f;
    throw std::bad_alloc();
  }
  f->stack = static_cast<uint8_t *>(mem);

  prime_fiber_context(f);
  return f;
}

void yield() {
  assert(t_running != nullptr && "yield() called from outside a fiber!");
  assert(t_sched_ctx != nullptr && "yield() called before scheduler started!");
  t_running->state = READY;
  fiber_switch(&t_running->fctx, t_sched_ctx);
}
