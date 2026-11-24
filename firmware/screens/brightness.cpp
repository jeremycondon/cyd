#include "brightness.hpp"

#include <algorithm>

#include "ui.hpp"

namespace {
constexpr int kZone = 36, kDragPerPercent = 2;
constexpr uint32_t kHideMs = 1500;

void (*change)(int, bool);
lv_obj_t *panel, *bar, *text;
lv_timer_t* hide_timer;
int percent, start_percent, start_y;

void draw() {
  lv_bar_set_value(bar, percent, LV_ANIM_OFF);
  lv_label_set_text_fmt(text, "%d", percent);
}

int touch_y() {
  lv_point_t p;
  lv_indev_get_point(lv_indev_active(), &p);
  return p.y;
}

void on_event(lv_event_t* e) {
  switch (lv_event_get_code(e)) {
    case LV_EVENT_PRESSED:
      start_y = touch_y();
      start_percent = percent;
      lv_obj_set_hidden(panel, false);
      lv_timer_pause(hide_timer);
      break;
    case LV_EVENT_PRESSING: {
      int next = std::clamp(start_percent + (start_y - touch_y()) / kDragPerPercent, kMinBrightness, 100);
      if (next == percent) break;
      percent = next;
      draw();
      change(percent, false);
      break;
    }
    case LV_EVENT_RELEASED:
    case LV_EVENT_PRESS_LOST:
      if (percent != start_percent) change(percent, true);
      lv_timer_reset(hide_timer);
      lv_timer_resume(hide_timer);
      break;
    default:
      break;
  }
}
}  // namespace

void brightness_create(int initial, void (*on_change)(int, bool)) {
  percent = std::clamp(initial, kMinBrightness, 100);
  change = on_change;
  lv_obj_t* zone = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(zone);
  lv_obj_set_pos(zone, 0, 0);
  lv_obj_set_size(zone, kZone, 240);
  lv_obj_set_scrollable(zone, false);
  lv_obj_add_event_cb(zone, on_event, LV_EVENT_ALL, nullptr);

  panel = ui::box(lv_layer_top(), 4, 10, 40, 220, 0, 10);
  lv_obj_set_style_border_width(panel, 2, 0);
  text = ui::label(panel, 0, 8, &lv_font_montserrat_14, 0);
  lv_obj_set_width(text, 36);
  lv_obj_set_style_text_align(text, LV_TEXT_ALIGN_CENTER, 0);
  bar = ui::bar(panel, 11, 32, 14, 172, *kThemes[0]);
  draw();
  lv_obj_set_hidden(panel, true);
  hide_timer = lv_timer_create([](lv_timer_t* t) {
    lv_obj_set_hidden(panel, true);
    lv_timer_pause(t);
  }, kHideMs, nullptr);
  lv_timer_pause(hide_timer);
}

void brightness_theme(const Theme& t) {
  lv_obj_set_style_bg_color(panel, ui::c(t.card), 0);
  lv_obj_set_style_border_color(panel, ui::c(t.muted), 0);
  lv_obj_set_style_text_color(text, ui::c(t.text), 0);
  lv_obj_set_style_bg_color(bar, ui::c(t.bg), LV_PART_MAIN);
  lv_obj_set_style_bg_color(bar, ui::c(t.accent), LV_PART_INDICATOR);
}

bool brightness_visible() { return !lv_obj_is_hidden(panel); }
