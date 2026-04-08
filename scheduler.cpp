#include "scheduler.h"

void Scheduler::run() {
  t_sched_ctx = &sched_ctx_;
  while (!ready_.empty()) {
    t_running = ready_.front();
    ready_.pop_front();
    t_running->state = RUNNING;

    swapcontext(t_sched_ctx, &t_running->ctx);

    // We return here when the fiber calls yield() or finishes
    if (t_running && t_running->state == FINISHED) {
      if (t_running->exception) {
        exceptions_.push_back(t_running->exception);
      }

      // TODO(Phase 3): Defer this destruction if using assembly context switch
      delete t_running;
      t_running = nullptr;
    } else if (t_running && t_running->state == READY) {
      ready_.push_back(t_running);
    }
  }

  if (!exceptions_.empty()) {
    std::exception_ptr ex = exceptions_.front();
    exceptions_.clear();
    std::rethrow_exception(ex);
  }
}

void Scheduler::spawn(std::function<void()> fn) {
  Fiber *f = create_fiber(fn);
  ready_.push_back(f);
}
