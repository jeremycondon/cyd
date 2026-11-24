#pragma once
#include <cstddef>
#include <cstdint>

struct Theme {
  const char* name;
  bool sun;  // which icon the theme button shows: sun for light themes
  uint32_t bg, card, text, muted, accent, accent2, warn, crit, on_alert;
};

extern const Theme kPaperTheme, kSkyTheme, kCreamTheme, kDarkTheme, kAmberTheme;

// The theme button steps through these in order.
inline const Theme* const kThemes[] = {&kPaperTheme, &kSkyTheme, &kCreamTheme, &kDarkTheme, &kAmberTheme};
constexpr size_t kThemeCount = sizeof(kThemes) / sizeof(kThemes[0]);

inline const Theme* next_theme(const Theme* t) {
  for (size_t i = 0; i < kThemeCount; i++)
    if (kThemes[i] == t) return kThemes[(i + 1) % kThemeCount];
  return kThemes[0];
}
