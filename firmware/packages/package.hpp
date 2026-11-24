#pragma once
#include "screens.hpp"

struct Package {
  const char* name;  // also the feed it asks the bridge for
  std::vector<Screen> screens;
  // true: cycles, any tap advances, alerts take over the screen.
  // false: stays put; tapping the right half advances.
  bool auto_cycle;
  const Theme* theme;
  uint32_t poll_ms;
};
