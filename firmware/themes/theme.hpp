#pragma once
#include <cstdint>

struct Theme {
  const char* name;
  bool sun;  // which icon the theme button shows
  uint32_t bg, card, text, muted, accent, accent2, warn, crit;
};

extern const Theme kDarkTheme;
extern const Theme kAmberTheme;

inline const Theme* other_theme(const Theme* t) { return t == &kDarkTheme ? &kAmberTheme : &kDarkTheme; }
