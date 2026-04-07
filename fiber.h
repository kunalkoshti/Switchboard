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

inline thread_local Fiber *t_running = nullptr;
inline thread_local ucontext_t *t_main_ctx = nullptr;

extern "C" void fiber_trampoline() {
  Fiber *f = t_running;
  try {
    f->fn();
  } catch (...) {
    f->exception = std::current_exception();
  }
  f->state = FINISHED;
  swapcontext(&f->ctx, t_main_ctx);
}

inline Fiber *create_fiber(std::function<void()> fn) {
  Fiber *f = new Fiber();
  f->fn = std::move(fn);
  f->state = READY;
  void *mem;
  if (getcontext(&f->ctx) != 0 ||
      posix_memalign(&mem, PAGE_SIZE, STACK_SIZE) != 0) {
    delete f;
    throw std::bad_alloc();
  }
  f->stack = static_cast<uint8_t *>(mem);
  f->ctx.uc_stack.ss_sp = f->stack;
  f->ctx.uc_stack.ss_size = STACK_SIZE;
  f->ctx.uc_link = nullptr;
  makecontext(&f->ctx, &fiber_trampoline, 0);
  return f;
}