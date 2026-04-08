#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <functional>
#include <ucontext.h>

enum FiberState {
  READY,
  RUNNING,
  FINISHED,
};

struct Fiber {
  ucontext_t ctx;
  FiberState state;
  uint8_t *stack;
  std::function<void()> fn;
  std::exception_ptr exception;
};
static constexpr size_t STACK_SIZE = 512 * 1024;
static constexpr size_t PAGE_SIZE = 4096;

extern thread_local Fiber *t_running;
extern thread_local ucontext_t *t_main_ctx;

extern "C" void fiber_trampoline();

Fiber *create_fiber(std::function<void()> fn);