#include "channel.h"
#include "fiber.h"
#include "scheduler.h"
#include <cstdio>
#include <stdexcept>
#include <string>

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

  printf("\n--- SUITE C: Unbuffered Channels (cap = 0) ---\n");
  Scheduler schedC;
  Channel<int> unbuffered_chan(0);

  schedC.spawn([&unbuffered_chan] {
    printf("  [Receiver] Waiting for data...\n");
    int val = unbuffered_chan.recv(); // Will block here immediately!
    printf("  [Receiver] Got perfectly synchronized data: %d!\n", val);
  });

  schedC.spawn([&unbuffered_chan] {
    printf("  [Sender] Doing some setup work...\n");
    yield(); // Simulate doing work
    printf("  [Sender] Sending data '42' into channel...\n");
    unbuffered_chan.send(42);
    printf("  [Sender] Data sent, sender moving on.\n");
  });

  schedC.run();

  printf("\n--- SUITE D: Buffered Channels (cap = 2) ---\n");
  Scheduler schedD;
  Channel<std::string> buffered_chan(2);

  schedD.spawn([&buffered_chan] {
    printf("  [Sender] Pushing 'A' (should not block)\n");
    buffered_chan.send("A");
    printf("  [Sender] Pushing 'B' (should not block)\n");
    buffered_chan.send("B");
    printf("  [Sender] Pushing 'C' (SHOULD BLOCK because capacity is 2!)\n");
    buffered_chan.send("C");
    printf("  [Sender] Sender resumed! 'C' successfully entered channel.\n");
  });

  schedD.spawn([&buffered_chan] {
    printf("  [Receiver] Wait, let sender fill up buffer...\n");
    yield(); // Let sender fill the buffer and block

    printf("  [Receiver] Reading first item: %s\n",
           buffered_chan.recv().c_str());
    printf("  [Receiver] Reading second item: %s\n",
           buffered_chan.recv().c_str());
    printf("  [Receiver] Reading third item: %s\n",
           buffered_chan.recv().c_str());
  });

  schedD.run();

  printf("\n--- SUITE E: Deadlock Detection ---\n");
  Scheduler schedE;
  Channel<int> deadlock_chan(0);

  schedE.spawn([&deadlock_chan] {
    printf("  [Deadlock Fiber] Waiting for data that will NEVER arrive...\n");
    deadlock_chan.recv();
  });

  try {
    schedE.run();
    printf("\n[ERROR] Scheduler finished without detecting a deadlock! This "
           "shouldn't happen.\n");
  } catch (const std::exception &e) {
    printf("\n[MAIN] Successfully caught the DEADLOCK exception:\n");
    printf("[MAIN] Log: %s\n", e.what());
  }

  printf("\nAll test suites completed successfully!\n");
  return 0;
}