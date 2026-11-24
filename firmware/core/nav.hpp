#pragma once
#include <algorithm>
#include <set>
#include <utility>

#include "model.hpp"

// Chooses which screen to show. Times are millis(); subtraction is wraparound-safe.
class Nav {
 public:
  Nav(std::vector<std::string> screens, bool auto_cycle)
      : screens_(std::move(screens)), auto_cycle_(auto_cycle) {}

  size_t tick(uint32_t now, const std::vector<Alert>& alerts) {
    if (!started_) {
      started_ = true;
      last_switch_ = now;
    }
    // An alert's text changes with its value, so it is identified by screen and severity.
    std::set<Key> present;
    const Alert* best = nullptr;
    for (const Alert& a : alerts) {
      if (!auto_cycle_) break;  // a manual device stays where it was left
      if (index_of(a.screen) == screens_.size()) continue;
      Key key{a.screen, a.crit};
      present.insert(key);
      if (!dismissed_.count(key) && (!best || (a.crit && !best->crit))) best = &a;
    }
    for (auto it = dismissed_.begin(); it != dismissed_.end();)
      it = present.count(*it) ? std::next(it) : dismissed_.erase(it);

    holding_ = best != nullptr;
    if (best) {
      held_ = {best->screen, best->crit};
      index_ = index_of(best->screen);
      last_switch_ = now;
      paused_ = false;
    } else if (auto_cycle_ && now - last_switch_ >= (paused_ ? kPauseMs : kCycleMs)) {
      advance(now);
      paused_ = false;
    }
    return index_;
  }

  void tap(uint32_t now) {
    if (holding_) dismissed_.insert(held_);
    holding_ = false;
    advance(now);
    paused_ = true;
  }

 private:
  using Key = std::pair<std::string, bool>;
  static constexpr uint32_t kCycleMs = 10000, kPauseMs = 60000;

  size_t index_of(const std::string& id) const {
    return std::find(screens_.begin(), screens_.end(), id) - screens_.begin();
  }
  void advance(uint32_t now) {
    index_ = (index_ + 1) % screens_.size();
    last_switch_ = now;
  }

  std::vector<std::string> screens_;
  bool auto_cycle_, started_ = false, paused_ = false, holding_ = false;
  size_t index_ = 0;
  uint32_t last_switch_ = 0;
  Key held_;
  std::set<Key> dismissed_;
};
