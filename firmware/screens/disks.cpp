#include "ui.hpp"

namespace {
constexpr int kRows = 8;
const Theme* th;
lv_obj_t *row[kRows], *name[kRows], *bars[kRows], *pct[kRows], *empty;

void create(lv_obj_t* p, const Theme& t) {
  th = &t;
  for (int i = 0; i < kRows; i++) {
    row[i] = ui::box(p, 8, 0, 304, 40, t.card);
    name[i] = ui::label(row[i], 10, 9, &lv_font_montserrat_20, t.text);
    lv_label_set_long_mode(name[i], LV_LABEL_LONG_DOT);
    bars[i] = ui::bar(row[i], 150, 14, 84, 12, t);
    pct[i] = ui::label(row[i], 236, 9, &lv_font_montserrat_20, t.text);
    lv_obj_set_width(pct[i], 60);
    lv_obj_set_style_text_align(pct[i], LV_TEXT_ALIGN_RIGHT, 0);
  }
  empty = ui::label(p, 0, 0, &lv_font_montserrat_20, t.muted, "No disks reported");
  lv_obj_center(empty);
}

void update(const Model& m) {
  lv_obj_set_hidden(empty, !m.disks.empty());
  int y = 8;
  for (int i = 0; i < kRows; i++) {
    const Disk* d = i < (int)m.disks.size() ? &m.disks[i] : nullptr;
    int h = d && d->sub ? 26 : 40;
    bool fits = d && y + h <= 236;
    lv_obj_set_hidden(row[i], !fits);
    if (!fits) continue;
    const lv_font_t* font = d->sub ? &lv_font_montserrat_14 : &lv_font_montserrat_20;
    int indent = d->sub ? 20 : 0, text_y = d->sub ? 5 : 9;
    lv_obj_set_pos(row[i], 8 + indent, y);
    lv_obj_set_size(row[i], 304 - indent, h);
    lv_obj_set_style_text_font(name[i], font, 0);
    lv_obj_set_style_text_font(pct[i], font, 0);
    lv_obj_set_pos(name[i], 10, text_y);
    lv_obj_set_size(name[i], 134 - indent, h - text_y - 3);
    lv_obj_set_pos(bars[i], 150 - indent, d->sub ? 9 : 14);
    lv_obj_set_height(bars[i], d->sub ? 8 : 12);
    lv_obj_set_pos(pct[i], 236 - indent, text_y);
    lv_label_set_text(name[i], d->mount.c_str());
    lv_bar_set_value(bars[i], (int)d->pct, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bars[i], ui::c(ui::severity_color(m, d->mount, *th)), LV_PART_INDICATOR);
    lv_label_set_text(pct[i], ui::percent(d->pct).c_str());
    y += h + 5;
  }
}
}  // namespace

extern const Screen kDisksScreen = {"disks", create, update};
