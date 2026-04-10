#include "scheduler.h"
#include <cstdio>
#include <stdexcept>

// Access internal library globals without exposing them to users
extern thread_local Fiber *t_running;
extern thread_local FiberContext *t_sched_ctx;

void Scheduler::run() {
  t_sched_ctx = &sched_ctx_;
  while (!ready_.empty()) {
    t_running = ready_.front();
    ready_.pop_front();
    t_running->state = RUNNING;

    fiber_switch(&sched_ctx_, &t_running->fctx);

    // We return here when the fiber calls yield() or finishes
    if (t_running && t_running->state == FINISHED) {
      if (t_running->exception) {
        exceptions_.push_back(t_running->exception);
      }
      delete t_running;
      t_running = nullptr;
    } else if (t_running && t_running->state == READY) {
      ready_.push_back(t_running);
    }
  }
  // Cleanup globals
  t_running = nullptr;
  t_sched_ctx = nullptr;

  if (!exceptions_.empty()) {
    // Print every captured exception
    for (const auto &ex_ptr : exceptions_) {
      try {
        std::rethrow_exception(ex_ptr);
      } catch (const std::exception &e) {
        fprintf(stderr, "Fiber exception: %s\n", e.what());
      } catch (...) {
        fprintf(stderr, "Fiber exception: Unknown exception type\n");
      }
    }

    // Clear them and throw a final summary exception
    exceptions_.clear();
    throw std::runtime_error("One or more fibers failed with an exception.");
  }
}

void Scheduler::spawn(std::function<void()> fn) {
  Fiber *f = create_fiber(fn);
  ready_.push_back(f);
}
