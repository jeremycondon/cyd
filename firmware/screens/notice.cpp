#include "notice.hpp"

#include "ui.hpp"

namespace {
lv_obj_t *banner, *text;
void (*dismiss)();
}  // namespace

void notice_create(void (*on_dismiss)()) {
  dismiss = on_dismiss;
  banner = ui::box(lv_layer_top(), 4, 186, 312, 50, 0, 10);
  lv_obj_set_clickable(banner, true);
  lv_obj_add_event_cb(banner, [](lv_event_t*) { dismiss(); }, LV_EVENT_CLICKED, nullptr);
  text = ui::label(banner, 0, 0, &lv_font_montserrat_20, 0);
  lv_obj_set_width(text, 300);
  lv_obj_set_style_text_align(text, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_center(text);
  lv_obj_set_hidden(banner, true);
}

void notice_show(Notice n, const Theme& t) {
  static Notice shown = Notice::None;
  static const Theme* shown_theme = nullptr;
  if (n == shown && &t == shown_theme) return;
  shown = n;
  shown_theme = &t;
  lv_obj_set_hidden(banner, n == Notice::None);
  bool waiting = n == Notice::Waiting;
  lv_obj_set_style_bg_color(banner, ui::c(waiting ? t.crit : t.accent), 0);
  lv_obj_set_style_text_color(text, ui::c(t.sun ? 0xFFFFFF : t.on_alert), 0);
  lv_label_set_text(text, waiting ? LV_SYMBOL_BELL " Claude needs you" : LV_SYMBOL_OK " Claude finished");
}
