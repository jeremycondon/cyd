#include "ui.hpp"

namespace {
lv_obj_t *reason, *age;
}

void no_data_create(lv_obj_t* p, const Theme& t) {
  auto centered = [&](int y, const lv_font_t* f, uint32_t rgb, const char* text) {
    lv_obj_t* l = ui::label(p, 0, y, f, rgb, text);
    lv_obj_set_width(l, 320);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    return l;
  };
  centered(56, &lv_font_montserrat_48, t.crit, "NO DATA");
  reason = centered(124, &lv_font_montserrat_20, t.text, "");
  age = centered(160, &lv_font_montserrat_14, t.muted, "");
}

void no_data_update(const char* cause, uint32_t age_s, bool ever_good) {
  lv_label_set_text(reason, cause);
  char s[48] = "no data received yet";
  if (ever_good && age_s < 120) snprintf(s, sizeof(s), "last update %u s ago", (unsigned)age_s);
  else if (ever_good) snprintf(s, sizeof(s), "last update %u min ago", (unsigned)(age_s / 60));
  lv_label_set_text(age, s);
}
