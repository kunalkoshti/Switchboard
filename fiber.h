#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <functional>
#include <ucontext.h>

class Scheduler;

// Represents the lifecycle state of a fiber
enum FiberState {
  READY,
  RUNNING,
  FINISHED,
};

struct FiberContext {
  uint64_t rsp; // offset 0
  uint64_t rbp; // offset 8
  uint64_t rbx; // offset 16
  uint64_t r12; // offset 24
  uint64_t r13; // offset 32
  uint64_t r14; // offset 40
  uint64_t r15; // offset 48
  uint64_t rip; // offset 56
};

extern "C" void fiber_switch(FiberContext *old_ctx, FiberContext *new_ctx);

// Core context and state for a single thread of execution
struct Fiber {
  FiberContext fctx;
  FiberState state;
  uint8_t *stack;               // Allocated stack memory
  std::function<void()> fn;     // The payload function
  std::exception_ptr exception; // Captured exceptions from fn

  ~Fiber() { free(stack); }
};
static constexpr size_t STACK_SIZE = 512 * 1024; // 512KB
static constexpr size_t PAGE_SIZE = 4096;        // Page size for alignment

// Allocates and initializes a new fiber
Fiber *create_fiber(std::function<void()> fn);

// Cooperatively suspends the current fiber
void yield();