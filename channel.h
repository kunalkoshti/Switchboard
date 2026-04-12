#pragma once

#include "fiber.h"
#include "scheduler.h"
#include <cassert>
#include <queue>

extern thread_local Scheduler *t_scheduler;
extern thread_local Fiber *t_running;

template <typename T> class Channel {
  std::queue<T> buf_;
  size_t cap_;
  Fiber *waiting_sender_ = nullptr;
  Fiber *waiting_receiver_ = nullptr;

  Scheduler *sched() {
    assert(t_scheduler != nullptr && "Channel used outside scheduler!");
    return t_scheduler;
  }

public:
  explicit Channel(size_t cap = 0) : cap_(cap) {}

  void send(T val) {
    if (waiting_receiver_) {
      buf_.push(std::move(val));
      Fiber *r = waiting_receiver_;
      waiting_receiver_ = nullptr;
      sched()->enqueue(r);
      return;
    }

    if (buf_.size() < cap_) {
      buf_.push(std::move(val));
      return;
    }
    buf_.push(std::move(val));
    waiting_sender_ = t_running;
    sched()->yield_blocked();
  }

  T recv() {
    if (!buf_.empty()) {
      T val = std::move(buf_.front());
      buf_.pop();
      if (waiting_sender_) {
        Fiber *s = waiting_sender_;
        waiting_sender_ = nullptr;
        sched()->enqueue(s);
      }
      return val;
    }

    waiting_receiver_ = t_running;
    sched()->yield_blocked();
    assert(!buf_.empty() && "receiver woke to empty buffer — sender bug");
    T val = std::move(buf_.front());
    buf_.pop();
    return val;
  }
};