#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <functional>
#include <ucontext.h>

// Represents the lifecycle state of a fiber
enum FiberState {
  READY,
  RUNNING,
  FINISHED,
};

// Core context and state for a single thread of execution
struct Fiber {
  ucontext_t ctx; // Machine state (registers, stack ptr)
  FiberState state;
  uint8_t *stack;               // Allocated stack memory
  std::function<void()> fn;     // The payload function
  std::exception_ptr exception; // Captured exceptions from fn

  ~Fiber() { free(stack); }
};
static constexpr size_t STACK_SIZE = 512 * 1024; // 512KB
static constexpr size_t PAGE_SIZE = 4096;        // Page size for alignment

// Globals to track the currently running fiber and the scheduler's base context
extern thread_local Fiber *t_running;
extern thread_local ucontext_t *t_sched_ctx;

// Entry point for all newly created fibers
extern "C" void fiber_trampoline();

// Allocates and initializes a new fiber
Fiber *create_fiber(std::function<void()> fn);

// Cooperatively suspends the current fiber
void yield();