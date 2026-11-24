#include "ui.hpp"

namespace {
const Theme* th;
lv_obj_t *dot, *state, *value[2], *bars[2], *reset[2], *age;

void create(lv_obj_t* p, const Theme& t) {
  th = &t;
  ui::label(p, 10, 8, &lv_font_montserrat_28, t.text, "Claude");
  dot = ui::box(p, 148, 18, 14, 14, t.muted, 7);
  state = ui::label(p, 170, 13, &lv_font_montserrat_20, t.text);
  const char* names[] = {"5 HOUR", "WEEKLY"};
  for (int i = 0; i < 2; i++) {
    lv_obj_t* card = ui::box(p, 8, 50 + i * 82, 304, 76, t.card);
    ui::label(card, 12, 8, &lv_font_montserrat_14, t.muted, names[i]);
    value[i] = ui::label(card, 12, 26, &lv_font_montserrat_28, t.text);
    reset[i] = ui::label(card, 132, 8, &lv_font_montserrat_14, t.muted);
    lv_obj_set_width(reset[i], 160);
    lv_obj_set_style_text_align(reset[i], LV_TEXT_ALIGN_RIGHT, 0);
    bars[i] = ui::bar(card, 100, 36, 192, 16, t);
  }
  age = ui::label(p, 10, 217, &lv_font_montserrat_14, t.muted);
}

std::string span(float seconds) {
  char s[24];
  int m = (int)(seconds / 60);
  if (m >= 2880) snprintf(s, sizeof(s), "%dd %dh", m / 1440, m % 1440 / 60);
  else if (m >= 60) snprintf(s, sizeof(s), "%dh %02dm", m / 60, m % 60);
  else snprintf(s, sizeof(s), "%d min", m);
  return s;
}

void update(const Model& m) {
  Claude c = m.claude.value_or(Claude{});
  uint32_t color = th->muted;
  std::string text = "no reports";
  if (c.state == "waiting") color = th->crit, text = "needs you";
  if (c.state == "running") color = th->accent, text = c.running > 1 ? std::to_string(c.running) + " running" : "running";
  if (c.state == "idle") text = "idle";
  lv_obj_set_style_bg_color(dot, ui::c(color), 0);
  lv_label_set_text(state, text.c_str());

  const std::optional<float> pct[] = {c.five_pct, c.week_pct}, left[] = {c.five_reset_s, c.week_reset_s};
  for (int i = 0; i < 2; i++) {
    lv_label_set_text(value[i], ui::percent(pct[i]).c_str());
    lv_bar_set_value(bars[i], pct[i] ? (int)*pct[i] : 0, LV_ANIM_OFF);
    uint32_t level = !pct[i] || *pct[i] < 80 ? th->accent : *pct[i] < 95 ? th->warn : th->crit;
    lv_obj_set_style_bg_color(bars[i], ui::c(level), LV_PART_INDICATOR);
    lv_label_set_text(reset[i], left[i] && *left[i] > 0 ? ("resets in " + span(*left[i])).c_str() : "");
  }
  std::string seen = "usage not reported yet";
  if (c.age_s) seen = *c.age_s < 60 ? "updated just now" : "updated " + span(*c.age_s) + " ago";
  lv_label_set_text(age, seen.c_str());
}
}  // namespace

extern const Screen kClaudeScreen = {"claude", create, update};
