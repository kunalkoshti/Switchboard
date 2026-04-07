#include "fiber.h"
#include <cstdio>
#include <iostream>
#include <stdexcept>

void test_fiber() { printf("Hello from fiber!\n"); }

int main() {
  ucontext_t main_ctx;
  t_main_ctx = &main_ctx;
  Fiber *f = create_fiber(test_fiber);
  t_running = f;
  f->state = RUNNING;
  swapcontext(&main_ctx, &f->ctx);
  printf("Back in main!\n");
  return 0;
}