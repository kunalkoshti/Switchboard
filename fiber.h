#pragma once

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <functional>
#include <sys/mman.h>

// Represents the lifecycle state of a fiber
enum FiberState {
  READY,
  RUNNING,
  FINISHED,
  BLOCKED,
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

static constexpr size_t STACK_SIZE = 512 * 1024; // 512KB
static constexpr size_t PAGE_SIZE = 4096;        // Page size for alignment

// Core context and state for a single thread of execution
struct Fiber {
  FiberContext fctx;
  FiberState state;
  uint8_t *stack;               // Allocated stack memory
  std::function<void()> fn;     // The payload function
  std::exception_ptr exception; // Captured exceptions from fn

  static Fiber *create_fiber(std::function<void()> fn) {
    Fiber *f = new Fiber();
    f->fn = std::move(fn);
    f->state = READY;
    f->stack = nullptr;
    void *mem;

    // Allocate page-aligned memory for the stack (needed for mprotect guard
    // pages later)
    if (posix_memalign(&mem, PAGE_SIZE, STACK_SIZE) != 0) {
      delete f;
      throw std::bad_alloc();
    }
    f->stack = static_cast<uint8_t *>(mem);
    mprotect(f->stack, PAGE_SIZE, PROT_NONE);

    return f;
  }

  ~Fiber() {
    mprotect(stack, PAGE_SIZE, PROT_READ | PROT_WRITE);
    free(stack);
  }
};
