#pragma once
#include <cmath>
#include <cstdio>

#include "screens.hpp"

namespace ui {
inline lv_color_t c(uint32_t rgb) { return lv_color_hex(rgb); }

inline lv_obj_t* box(lv_obj_t* parent, int x, int y, int w, int h, uint32_t rgb, int radius = 8) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, c(rgb), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(o, radius, 0);
  lv_obj_set_clickable(o, false);
  return o;
}

inline lv_obj_t* label(lv_obj_t* parent, int x, int y, const lv_font_t* font, uint32_t rgb,
                       const char* text = "") {
  lv_obj_t* l = lv_label_create(parent);
  lv_obj_set_pos(l, x, y);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, c(rgb), 0);
  lv_label_set_text(l, text);
  return l;
}

inline lv_obj_t* bar(lv_obj_t* parent, int x, int y, int w, int h, const Theme& t) {
  lv_obj_t* b = lv_bar_create(parent);
  lv_obj_remove_style_all(b);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, h);
  lv_bar_set_range(b, 0, 100);
  lv_obj_set_style_bg_color(b, c(t.bg), 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(b, h / 2, 0);
  lv_obj_set_style_bg_color(b, c(t.accent), LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_radius(b, h / 2, LV_PART_INDICATOR);
  lv_obj_set_clickable(b, false);
  return b;
}

inline std::string percent(const std::optional<float>& v) {
  if (!v) return "--";
  char s[16];
  snprintf(s, sizeof(s), "%.0f%%", *v);
  return s;
}

inline std::string rate(const std::optional<float>& v) {
  if (!v) return "--";
  char s[24];
  if (*v >= 1e6f) snprintf(s, sizeof(s), "%.1f MB/s", *v / 1e6f);
  else snprintf(s, sizeof(s), "%.0f kB/s", *v / 1e3f);
  return s;
}

inline std::string uptime(const std::optional<float>& v) {
  if (!v) return "up --";
  char s[24];
  int hours = (int)(*v / 3600);
  if (hours >= 48) snprintf(s, sizeof(s), "up %dd", hours / 24);
  else snprintf(s, sizeof(s), "up %dh", hours);
  return s;
}

// Alert text is "<label> <value>%"; the bridge owns the thresholds.
inline uint32_t severity_color(const Model& m, const std::string& label, const Theme& t) {
  for (const Alert& a : m.alerts)
    if (a.text.rfind(label + " ", 0) == 0) return a.crit ? t.crit : t.warn;
  return t.accent;
}
}  // namespace ui
