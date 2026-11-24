#include "ui.hpp"

namespace {
constexpr int kRows = 5  /* the bridge sends at most 5 */;
const Theme* th;
lv_obj_t *row[kRows], *name[kRows], *bars[kRows], *pct[kRows], *empty;

void create(lv_obj_t* p, const Theme& t) {
  th = &t;
  for (int i = 0; i < kRows; i++) {
    row[i] = ui::box(p, 8, 8 + i * 46, 304, 40, t.card);
    name[i] = ui::label(row[i], 10, 9, &lv_font_montserrat_20, t.text);
    lv_obj_set_width(name[i], 110);
    lv_label_set_long_mode(name[i], LV_LABEL_LONG_DOT);
    lv_obj_set_height(name[i], 24);
    bars[i] = ui::bar(row[i], 126, 14, 108, 12, t);
    pct[i] = ui::label(row[i], 236, 9, &lv_font_montserrat_20, t.text);
    lv_obj_set_width(pct[i], 60);
    lv_obj_set_style_text_align(pct[i], LV_TEXT_ALIGN_RIGHT, 0);
  }
  empty = ui::label(p, 0, 0, &lv_font_montserrat_20, t.muted, "No disks reported");
  lv_obj_center(empty);
}

void update(const Model& m) {
  lv_obj_set_hidden(empty, !m.disks.empty());
  for (int i = 0; i < kRows; i++) {
    bool used = i < (int)m.disks.size();
    lv_obj_set_hidden(row[i], !used);
    if (!used) continue;
    const Disk& d = m.disks[i];
    lv_label_set_text(name[i], d.mount.c_str());
    lv_bar_set_value(bars[i], (int)d.pct, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bars[i], ui::c(ui::severity_color(m, d.mount, *th)), LV_PART_INDICATOR);
    lv_label_set_text(pct[i], ui::percent(d.pct).c_str());
  }
}
}  // namespace

extern const Screen kDisksScreen = {"disks", create, update};
