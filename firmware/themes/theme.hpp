#pragma once
#include <cstdint>

struct Theme {
  const char* name;
  uint32_t bg, card, text, muted, accent, accent2, warn, crit;
};

extern const Theme kDarkTheme;
extern const Theme kAmberTheme;
