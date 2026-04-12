#include "channel.h"
#include "fiber.h"
#include "scheduler.h"
#include <cassert>
#include <cstdio>
#include <stdexcept>
#include <string>

// ─────────────────────────────────────────────────────────────────────────────
// Test helpers
// ─────────────────────────────────────────────────────────────────────────────

static int tests_run = 0;
static int tests_passed = 0;

#define TEST_BEGIN(name)                                                       \
  do {                                                                         \
    tests_run++;                                                               \
    printf("\n[TEST %d] %s\n", tests_run, name);                               \
  } while (0)

#define TEST_PASS(name)                                                        \
  do {                                                                         \
    tests_passed++;                                                            \
    printf("[PASS] %s\n", name);                                               \
  } while (0)

#define TEST_FAIL(name, msg)                                                   \
  do {                                                                         \
    printf("[FAIL] %s — %s\n", name, msg);                                     \
  } while (0)

// ─────────────────────────────────────────────────────────────────────────────
// SUITE A: Basic yield and resume
// ─────────────────────────────────────────────────────────────────────────────

void suite_a() {
  TEST_BEGIN("Basic yield and resume with lambda captures");

  Scheduler sched;
  int order[4];
  int idx = 0;

  // fiber 1: yields once, then finishes
  sched.spawn([&] {
    order[idx++] = 1; // step 1
    yield();
    order[idx++] = 3; // step 3 — after fiber 2 runs
  });

  // fiber 2: runs while fiber 1 is yielded
  sched.spawn([&] {
    order[idx++] = 2; // step 2
    yield();
    order[idx++] = 4; // step 4
  });

  sched.run();

  assert(order[0] == 1 && "fiber 1 should run first");
  assert(order[1] == 2 && "fiber 2 should run second");
  assert(order[2] == 3 && "fiber 1 should resume third");
  assert(order[3] == 4 && "fiber 2 should resume fourth");

  TEST_PASS("Basic yield and resume with lambda captures");
}

// ─────────────────────────────────────────────────────────────────────────────
// SUITE B: Persistent state across multiple yields
// ─────────────────────────────────────────────────────────────────────────────

void suite_b() {
  TEST_BEGIN("Persistent state across multiple yields");

  Scheduler sched;
  int ticks = 0;

  sched.spawn([&] {
    for (int i = 1; i <= 5; i++) {
      ticks++;
      yield();
    }
  });

  // dummy fiber to interleave with
  sched.spawn([&] {
    for (int i = 0; i < 5; i++)
      yield();
  });

  sched.run();

  assert(ticks == 5 && "counter fiber must complete all 5 ticks");
  printf("  ticks = %d (expected 5)\n", ticks);

  TEST_PASS("Persistent state across multiple yields");
}

// ─────────────────────────────────────────────────────────────────────────────
// SUITE C: Exception propagation
// ─────────────────────────────────────────────────────────────────────────────

void suite_c() {
  TEST_BEGIN("Exception propagation — crashing fiber does not kill others");

  Scheduler sched;
  int completed = 0;

  sched.spawn([&] {
    yield();
    completed++;
  }); // fiber 1 — fine
  sched.spawn([] {
    throw std::runtime_error("deliberate crash");
  }); // fiber 2 — crashes
  sched.spawn([&] {
    yield();
    completed++;
  }); // fiber 3 — fine

  bool caught = false;
  try {
    sched.run();
  } catch (const std::exception &e) {
    caught = true;
    printf("  caught: %s\n", e.what());
  }

  assert(caught && "scheduler must rethrow fiber exception");
  assert(completed == 2 && "non-crashing fibers must still complete");
  printf("  completed = %d (expected 2)\n", completed);

  TEST_PASS("Exception propagation — crashing fiber does not kill others");
}

// ─────────────────────────────────────────────────────────────────────────────
// SUITE D: Unbuffered channel — receiver blocks first
// ─────────────────────────────────────────────────────────────────────────────

void suite_d() {
  TEST_BEGIN("Unbuffered channel — receiver blocks first");

  Scheduler sched;
  Channel<int> ch(0);
  int received = -1;

  // receiver spawned first — will block immediately
  sched.spawn([&] {
    printf("  [Receiver] blocking on recv...\n");
    received = ch.recv();
    printf("  [Receiver] got %d\n", received);
  });

  // sender arrives second — finds waiting receiver, hands off directly
  sched.spawn([&] {
    yield(); // ensure receiver runs and blocks first
    printf("  [Sender] sending 42...\n");
    ch.send(42);
    printf("  [Sender] send complete\n");
  });

  sched.run();

  assert(received == 42 && "unbuffered channel must deliver correct value");
  TEST_PASS("Unbuffered channel — receiver blocks first");
}

// ─────────────────────────────────────────────────────────────────────────────
// SUITE E: Unbuffered channel — sender blocks first
// ─────────────────────────────────────────────────────────────────────────────

void suite_e() {
  TEST_BEGIN("Unbuffered channel — sender blocks first");

  Scheduler sched;
  Channel<int> ch(0);
  int received = -1;
  bool sender_completed = false;

  // sender spawned first — will block because no receiver yet
  sched.spawn([&] {
    printf("  [Sender] sending 99 (will block)...\n");
    ch.send(99);
    sender_completed = true;
    printf("  [Sender] send complete, receiver took value\n");
  });

  // receiver arrives second — finds waiting sender
  sched.spawn([&] {
    yield(); // ensure sender runs and blocks first
    printf("  [Receiver] receiving...\n");
    received = ch.recv();
    printf("  [Receiver] got %d\n", received);
  });

  sched.run();

  assert(received == 99 && "value must be delivered correctly");
  assert(sender_completed && "sender must complete after receiver arrives");
  TEST_PASS("Unbuffered channel — sender blocks first");
}

// ─────────────────────────────────────────────────────────────────────────────
// SUITE F: Buffered channel — sender blocks when full
// ─────────────────────────────────────────────────────────────────────────────

void suite_f() {
  TEST_BEGIN("Buffered channel — sender blocks when full");

  Scheduler sched;
  Channel<std::string> ch(2);
  bool sender_completed = false;

  sched.spawn([&] {
    printf("  [Sender] pushing A (no block)\n");
    ch.send("A");
    printf("  [Sender] pushing B (no block)\n");
    ch.send("B");
    printf("  [Sender] pushing C (SHOULD BLOCK — cap=2)\n");
    ch.send("C");
    sender_completed = true;
    printf("  [Sender] resumed after C accepted\n");
  });

  sched.spawn([&] {
    yield(); // let sender fill buffer and block
    printf("  [Receiver] reading: %s\n", ch.recv().c_str());
    printf("  [Receiver] reading: %s\n", ch.recv().c_str());
    printf("  [Receiver] reading: %s\n", ch.recv().c_str());
  });

  sched.run();

  assert(sender_completed &&
         "sender must complete after receiver drains buffer");
  TEST_PASS("Buffered channel — sender blocks when full");
}

// ─────────────────────────────────────────────────────────────────────────────
// SUITE G: Buffered channel — receiver blocks when empty
// ─────────────────────────────────────────────────────────────────────────────

void suite_g() {
  TEST_BEGIN("Buffered channel — receiver blocks when empty");

  Scheduler sched;
  Channel<int> ch(2);
  int received = -1;

  // receiver first — buffer empty, must block
  sched.spawn([&] {
    printf("  [Receiver] buffer empty, blocking...\n");
    received = ch.recv();
    printf("  [Receiver] got %d\n", received);
  });

  sched.spawn([&] {
    yield(); // let receiver block first
    printf("  [Sender] sending 7...\n");
    ch.send(7);
    printf("  [Sender] sent\n");
  });

  sched.run();

  assert(received == 7 && "blocked receiver must get correct value");
  TEST_PASS("Buffered channel — receiver blocks when empty");
}

// ─────────────────────────────────────────────────────────────────────────────
// SUITE H: Buffered channel — FIFO ordering
// ─────────────────────────────────────────────────────────────────────────────

void suite_h() {
  TEST_BEGIN("Buffered channel — FIFO ordering preserved");

  Scheduler sched;
  Channel<int> ch(5);
  int results[5] = {};

  sched.spawn([&] {
    for (int i = 0; i < 5; i++)
      ch.send(i);
  });

  sched.spawn([&] {
    for (int i = 0; i < 5; i++) {
      results[i] = ch.recv();
    }
  });

  sched.run();

  for (int i = 0; i < 5; i++) {
    printf("  results[%d] = %d (expected %d)\n", i, results[i], i);
    assert(results[i] == i && "FIFO order must be preserved");
  }

  TEST_PASS("Buffered channel — FIFO ordering preserved");
}

// ─────────────────────────────────────────────────────────────────────────────
// SUITE I: Spawn from within a fiber
// ─────────────────────────────────────────────────────────────────────────────

void suite_i() {
  TEST_BEGIN("Spawn from within a fiber");

  Scheduler sched;
  int order[2];
  int idx = 0;

  sched.spawn([&sched, &order, &idx] {
    printf("  [Parent] running, spawning child...\n");
    order[idx++] = 1; // parent runs first

    sched.spawn([&order, &idx] {
      printf("  [Child] I was spawned dynamically\n");
      order[idx++] = 2; // child runs after parent yields
    });

    printf("  [Parent] yielding to let child run...\n");
    yield();
    printf("  [Parent] resuming after child\n");
  });

  sched.run();

  assert(order[0] == 1 && "parent must run first");
  assert(order[1] == 2 && "child must run after parent yields");
  TEST_PASS("Spawn from within a fiber");
}

// ─────────────────────────────────────────────────────────────────────────────
// SUITE J: Deadlock detection
// ─────────────────────────────────────────────────────────────────────────────

void suite_j() {
  TEST_BEGIN("Deadlock detection — all fibers blocked");

  Scheduler sched;
  Channel<int> ch(0);

  // fiber blocks on recv — nobody will ever send
  sched.spawn([&ch] {
    printf("  [Deadlock Fiber] waiting for data that will never arrive...\n");
    ch.recv();
  });

  bool caught = false;
  try {
    sched.run();
    printf("  [ERROR] scheduler returned without detecting deadlock!\n");
  } catch (const std::exception &e) {
    caught = true;
    printf("  caught deadlock: %s\n", e.what());
  }

  assert(caught && "scheduler must detect and throw on deadlock");
  TEST_PASS("Deadlock detection — all fibers blocked");
}

// ─────────────────────────────────────────────────────────────────────────────
// SUITE K: Channel with non-trivial type
// ─────────────────────────────────────────────────────────────────────────────

struct Point {
  int x;
  int y;
};

void suite_k() {
  TEST_BEGIN("Channel with non-trivial struct type");

  Scheduler sched;
  Channel<Point> ch(0);
  Point received = {-1, -1};

  sched.spawn([&ch] { ch.send({42, 99}); });

  sched.spawn([&ch, &received] {
    yield();
    received = ch.recv();
  });

  sched.run();

  assert(received.x == 42 && "struct field x must be delivered correctly");
  assert(received.y == 99 && "struct field y must be delivered correctly");
  printf("  received = {%d, %d} (expected {42, 99})\n", received.x, received.y);

  TEST_PASS("Channel with non-trivial struct type");
}

// ─────────────────────────────────────────────────────────────────────────────
// SUITE L: High concurrency — 1000 fibers
// ─────────────────────────────────────────────────────────────────────────────

void suite_l() {
  TEST_BEGIN("High concurrency — 1000 fibers each yielding once");

  Scheduler sched;
  int counter = 0;

  for (int i = 0; i < 1000; i++) {
    sched.spawn([&counter] {
      yield();
      counter++;
    });
  }

  sched.run();

  assert(counter == 1000 && "all 1000 fibers must complete");
  printf("  counter = %d (expected 1000)\n", counter);

  TEST_PASS("High concurrency — 1000 fibers each yielding once");
}

// ─────────────────────────────────────────────────────────────────────────────
// SUITE M: Pipeline — three stage fiber chain
// ─────────────────────────────────────────────────────────────────────────────

void suite_m() {
  TEST_BEGIN("Pipeline — three stage fiber chain via channels");

  Scheduler sched;
  Channel<int> stage1(0);
  Channel<int> stage2(0);
  int final_result = -1;

  // stage A: produces values
  sched.spawn([&stage1] {
    for (int i = 1; i <= 3; i++) {
      printf("  [Stage A] producing %d\n", i);
      stage1.send(i);
    }
  });

  // stage B: doubles each value
  sched.spawn([&stage1, &stage2] {
    for (int i = 0; i < 3; i++) {
      int val = stage1.recv();
      printf("  [Stage B] doubling %d -> %d\n", val, val * 2);
      stage2.send(val * 2);
    }
  });

  // stage C: sums all values
  sched.spawn([&stage2, &final_result] {
    int sum = 0;
    for (int i = 0; i < 3; i++) {
      sum += stage2.recv();
    }
    final_result = sum;
    printf("  [Stage C] sum = %d\n", sum);
  });

  sched.run();

  // (1*2) + (2*2) + (3*2) = 2 + 4 + 6 = 12
  assert(final_result == 12 && "pipeline must produce correct result");
  printf("  final_result = %d (expected 12)\n", final_result);

  TEST_PASS("Pipeline — three stage fiber chain via channels");
}

// ─────────────────────────────────────────────────────────────────────────────
// SUITE N: Guard page — stack overflow (run separately, calls abort)
// Uncomment and run standalone to verify guard page detection.
// ─────────────────────────────────────────────────────────────────────────────

// void suite_n() {
//     TEST_BEGIN("Guard page — stack overflow detection");
//     Scheduler sched;
//     sched.spawn([] {
//         auto recurse = [](auto& self) -> void {
//             volatile char padding[4096];
//             padding[0] = 'x';
//             self(self);
//         };
//         recurse(recurse);
//     });
//     printf("  [Guard Test] spawning infinite recursion fiber...\n");
//     sched.run();   // should abort with [FATAL] Fiber Stack Overflow message
// }

// ─────────────────────────────────────────────────────────────────────────────
// main
// ─────────────────────────────────────────────────────────────────────────────

int main() {
  printf("========================================\n");
  printf("  switchboard — fiber library test suite\n");
  printf("========================================\n");

  suite_a(); // basic yield and resume
  suite_b(); // persistent state across yields
  suite_c(); // exception propagation
  suite_d(); // unbuffered channel — receiver blocks first
  suite_e(); // unbuffered channel — sender blocks first
  suite_f(); // buffered channel — sender blocks when full
  suite_g(); // buffered channel — receiver blocks when empty
  suite_h(); // buffered channel — FIFO ordering
  suite_i(); // spawn from within a fiber
  suite_j(); // deadlock detection
  suite_k(); // channel with non-trivial type
  suite_l(); // high concurrency — 1000 fibers
  suite_m(); // pipeline — three stage fiber chain

  printf("\n========================================\n");
  printf("  results: %d / %d tests passed\n", tests_passed, tests_run);
  printf("========================================\n");

  if (tests_passed == tests_run) {
    printf("  ALL TESTS PASSED\n");
    return 0;
  } else {
    printf("  SOME TESTS FAILED\n");
    return 1;
  }
}