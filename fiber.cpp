#include "fiber.h"
#include <cassert>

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

  return f;
}
