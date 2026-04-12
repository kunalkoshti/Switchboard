#pragma once

#include "fiber.h"
#include <deque>
#include <exception>
#include <functional>
#include <vector>

template <typename T> class Channel;

void yield();
extern "C" void fiber_trampoline();

// Central cooperative execution loop that manages many fibers on one OS thread
class Scheduler {
public:
  void run();                           // Blocks until all fibers finish
  void spawn(std::function<void()> fn); // Adds a new ready fiber to the queue

private:
  template <typename T> friend class Channel;
  friend void ::yield();
  friend void ::fiber_trampoline();
  void enqueue(Fiber *f);
  void yield();
  void yield_blocked();
  void fiber_exit();
  void prime_fiber_context(Fiber *f);
  std::deque<Fiber *> ready_;
  std::vector<std::exception_ptr>
      exceptions_; // Collects crashes from finished fibers
  FiberContext sched_ctx_;
  int64_t waiting_count_ = 0;
};
