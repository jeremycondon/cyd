#pragma once
#include "model.hpp"

enum class Notice { None, Waiting, Finished };

// Turns changes in Claude's session counts into at most one notice at a time.
class ClaudeNotifier {
 public:
  Notice tick(uint32_t now, const Claude& c) {
    if (started_) {
      if (c.waiting > waiting_) notice_ = Notice::Waiting;
      else if (c.running > running_ && notice_ == Notice::Finished) notice_ = Notice::None;
      else if (c.running < running_ && c.waiting == 0) notice_ = Notice::Finished, since_ = now;
    } else if (c.waiting > 0) {
      notice_ = Notice::Waiting;
    }
    if (notice_ == Notice::Waiting && c.waiting == 0) notice_ = Notice::None;
    if (notice_ == Notice::Finished && now - since_ >= kFinishedMs) notice_ = Notice::None;
    started_ = true;
    running_ = c.running;
    waiting_ = c.waiting;
    return notice_;
  }

  void dismiss() { notice_ = Notice::None; }

 private:
  static constexpr uint32_t kFinishedMs = 60000;
  bool started_ = false;
  int running_ = 0, waiting_ = 0;
  uint32_t since_ = 0;
  Notice notice_ = Notice::None;
};
