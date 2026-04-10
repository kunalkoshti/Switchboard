#include "fiber.h"
#include "scheduler.h"
#include <cstdio>
#include <stdexcept>

// TEST 1: Basic Yielding & Parameter Captures

void test_fiber(int id) {
  printf("  [Fiber %d] Starting computation...\n", id);
  yield();
  printf("  [Fiber %d] Resumed! Finishing up...\n", id);
}

// TEST 2: Persistent State over Multiple Yields

void test_counter() {
  printf("  [Counter Fiber] Starting loop\n");
  for (int i = 1; i <= 3; i++) {
    printf("  [Counter Fiber] Tick %d\n", i);
    yield(); // Suspends execution temporarily
  }
  printf("  [Counter Fiber] Finished loop\n");
}

// TEST 3: Exception Handling

void test_crash() {
  printf("  [Crash Fiber] I am about to crash purposefully...\n");
  throw std::runtime_error("Simulated fiber crash!");
}

int main() {
  printf("\n--- SUITE A: Normal Execution & Parameters ---\n");
  Scheduler schedA;
  // Passing parameters using Lambda captures
  schedA.spawn([] { test_fiber(1); });
  schedA.spawn([] { test_fiber(2); });
  schedA.spawn(test_counter);
  schedA.run();

  printf("\n--- SUITE B: Exception Propagation ---\n");
  Scheduler schedB;
  schedB.spawn([] { test_fiber(3); }); // This one is fine
  schedB.spawn(test_crash);            // This one blows up
  schedB.spawn([] { test_fiber(4); }); // This one is also fine

  try {
    schedB.run();
  } catch (const std::exception &e) {
    printf("\n[MAIN] Successfully caught the exception from the scheduler:\n");
    printf("[MAIN] Log: %s\n", e.what());
  }

  printf("\nAll test suites completed successfully!\n");
  return 0;
}