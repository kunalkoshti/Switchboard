# Switchboard

`switchboard` is a user-space cooperative fiber runtime for Linux x86-64, written in C++17. It implements stack management, cooperative scheduling, an x86-64 context switch in assembly, and message-passing channels from scratch without relying on `ucontext`, Boost.Context, or a language coroutine library.

I built it to understand what a runtime has to do to pause one execution context and resume another: allocate alternate stacks, preserve the right register state, bootstrap a fresh stack into valid execution, return control to a scheduler on `yield()`, and coordinate fibers with blocking message passing.

The project implements:

- manual fiber stack allocation with a guard page
- a round-robin cooperative scheduler
- an x86-64 context switch written in assembly
- a trampoline-based fiber entry path
- a simple channel abstraction for message passing
- tests for yielding, blocking, exception handling, deadlock detection, and pipeline-style coordination

This is a scoped systems project, not a production-ready coroutine library. It runs on a single OS thread and the current channel implementation is intentionally limited to one blocked sender and one blocked receiver per channel.

## Why This Project Exists

The goal of this project is to make the mechanics of a runtime visible instead of hiding them behind a library or compiler feature. In particular, it focuses on:

- allocating and protecting alternate stacks
- preserving callee-saved registers correctly
- bootstrapping a brand-new stack into a valid function entry
- transferring control back to a scheduler on `yield()` and exit
- coordinating fibers with blocking message passing

Instead of relying on `ucontext`, this project uses a hand-written assembly switch routine in [`fiber_switch.S`](./fiber_switch.S).

## Architecture

At a high level, execution flows like this:

```text
main
  |
  v
Scheduler::run()
  |
  +--> picks next ready fiber
  |
  +--> fiber_switch(scheduler_ctx, fiber_ctx)
           |
           v
      fiber_trampoline()
           |
           +--> user function runs
           +--> yield() returns to scheduler
           +--> fiber_exit() returns to scheduler when done
```

Channels sit on top of the scheduler:

```text
sender fiber --send()--> Channel --> recv()--> receiver fiber
                     |                    |
                     +-- may block        +-- may block
```

## Core Components

### Fibers

[`fiber.h`](./fiber.h) defines:

- `FiberContext`: saved register state for a suspended fiber
- `Fiber`: execution state, stack pointer, function payload, and captured exception
- `FiberState`: `READY`, `RUNNING`, `FINISHED`, `BLOCKED`

Each fiber gets a 512 KB stack allocated with `posix_memalign`, and the lowest page is protected with `mprotect(PROT_NONE)` to catch stack overflow.

### Scheduler

[`scheduler.cpp`](./scheduler.cpp) provides the cooperative runtime:

- `spawn()` creates a fiber and queues it
- `run()` drives the round-robin event loop
- `yield()` re-enqueues the current fiber and switches back
- `yield_blocked()` suspends the current fiber without re-enqueuing it
- `fiber_exit()` returns finished fibers to the scheduler

The scheduler also:

- captures exceptions thrown inside fibers
- reports deadlock when all remaining fibers are blocked
- installs a `SIGSEGV` handler on an alternate signal stack to make guard-page failures easier to diagnose

### Context Switch

[`fiber_switch.S`](./fiber_switch.S) contains the low-level switch routine for the x86-64 System V ABI.

It saves and restores:

- `rsp`
- `rbp`
- `rbx`
- `r12`
- `r13`
- `r14`
- `r15`
- the saved instruction pointer

New fibers are bootstrapped by priming their stack with the trampoline address and initializing a `FiberContext` that jumps into `fiber_trampoline`.

### Channels

[`channel.h`](./channel.h) implements a minimal message-passing primitive:

- unbuffered mode with `cap = 0`
- buffered mode with `cap > 0`
- blocking send when the channel is full
- blocking receive when the channel is empty

Current scope limitation:

- one blocked sender and one blocked receiver per channel

That is enough for the included tests and for demonstrating cooperative blocking semantics, but it is not a general-purpose multi-waiter channel yet.


## Build And Run

This project currently builds as a single test binary.

```bash
g++ -std=c++17 -O2 test.cpp scheduler.cpp fiber_switch.S -o switchboard_test
./switchboard_test
```

There is no separate `fiber.cpp` in the current layout; fiber allocation logic lives in [`fiber.h`](./fiber.h).

## Test Coverage

[`test.cpp`](./test.cpp) includes cases for:

- basic yield and resume ordering
- multiple yields with preserved local state
- exception propagation from crashing fibers
- unbuffered channel behavior
- buffered channel behavior
- FIFO channel ordering
- spawning a fiber from inside another fiber
- deadlock detection
- passing non-trivial types through channels
- a 1000-fiber stress test
- a three-stage channel pipeline

There is also a commented-out guard-page overflow test that can be run separately because it intentionally aborts the process.

## Example

Minimal scheduling example:

```cpp
Scheduler sched;

sched.spawn([] {
  printf("fiber A: start\n");
  yield();
  printf("fiber A: resume\n");
});

sched.spawn([] {
  printf("fiber B: start\n");
  yield();
  printf("fiber B: resume\n");
});

sched.run();
```

Minimal channel example:

```cpp
Scheduler sched;
Channel<int> ch(0);

sched.spawn([&] {
  ch.send(42);
});

sched.spawn([&] {
  yield();
  int v = ch.recv();
  printf("received %d\n", v);
});

sched.run();
```
