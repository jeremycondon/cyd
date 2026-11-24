#pragma once
#include "theme.hpp"

constexpr int kMinBrightness = 5;  // never fully dark

// An invisible strip on the left edge of every screen. Touching it shows the slider; dragging up or
// down changes brightness from where it was. `done` is true once, on release.
void brightness_create(int percent, void (*on_change)(int percent, bool done));
void brightness_theme(const Theme& theme);
bool brightness_visible();
