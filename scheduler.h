#pragma once

#include "fiber.h"
#include <deque>
#include <exception>
#include <functional>
#include <vector>

// Central cooperative execution loop that manages many fibers on one OS thread
class Scheduler {
public:
  void run();                           // Blocks until all fibers finish
  void spawn(std::function<void()> fn); // Adds a new ready fiber to the queue

private:
  std::deque<Fiber *> ready_;
  std::vector<std::exception_ptr>
      exceptions_; // Collects crashes from finished fibers
  FiberContext sched_ctx_;
};
