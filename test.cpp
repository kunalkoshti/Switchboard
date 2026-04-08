#include "fiber.h"
#include "scheduler.h"
#include <cstdio>
#include <iostream>
#include <stdexcept>

void test_fiber_1() {
  printf("Hello from fiber 1 before yield!\n");
  yield();
  printf("Hello from fiber 1 after yield!\n");
}
void test_fiber_2() {
  printf("Hello from fiber 2 before yield!\n");
  yield();
  printf("Hello from fiber 2 after yield!\n");
}

void test_fiber_3() {
  printf("Hello from fiber 3 before yield!\n");
  yield();
  printf("Hello from fiber 3 after yield!\n");
}

int main() {
  Scheduler scheduler;
  scheduler.spawn(test_fiber_1);
  scheduler.spawn(test_fiber_2);
  scheduler.spawn(test_fiber_3);
  scheduler.run();
  printf("Back in main!\n");
  return 0;
}