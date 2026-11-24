#include "ui.hpp"

namespace {
const Theme* th;
lv_obj_t *host, *up, *value[3], *bars[3], *net, *banner, *banner_text;

void create(lv_obj_t* p, const Theme& t) {
  th = &t;
  host = ui::label(p, 10, 8, &lv_font_montserrat_28, t.text);
  up = ui::label(p, 10, 16, &lv_font_montserrat_14, t.muted);
  lv_obj_set_width(up, 300);
  lv_obj_set_style_text_align(up, LV_TEXT_ALIGN_RIGHT, 0);
  const char* names[] = {"CPU", "MEMORY", "DISK"};
  for (int i = 0; i < 3; i++) {
    lv_obj_t* card = ui::box(p, 8 + i * 102, 50, 98, 100, t.card);
    ui::label(card, 10, 8, &lv_font_montserrat_14, t.muted, names[i]);
    value[i] = ui::label(card, 10, 32, &lv_font_montserrat_28, t.text);
    bars[i] = ui::bar(card, 10, 78, 78, 10, t);
  }
  net = ui::label(p, 10, 160, &lv_font_montserrat_14, t.muted);
  banner = ui::box(p, 8, 188, 304, 44, t.card);
  banner_text = ui::label(banner, 0, 0, &lv_font_montserrat_20, t.text);
  lv_obj_set_width(banner_text, 288);
  lv_label_set_long_mode(banner_text, LV_LABEL_LONG_DOT);
  lv_obj_set_style_text_align(banner_text, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_center(banner_text);
}

void update(const Model& m) {
  lv_label_set_text(host, m.host.c_str());
  lv_label_set_text(up, ui::uptime(m.uptime_s).c_str());
  std::optional<float> disk;
  std::string mount = "?";
  for (const Disk& d : m.disks)
    if (!disk || d.pct > *disk) disk = d.pct, mount = d.mount;
  const std::optional<float> values[] = {m.cpu, m.mem, disk};
  const std::string labels[] = {"CPU", "Memory", mount};
  for (int i = 0; i < 3; i++) {
    lv_label_set_text(value[i], ui::percent(values[i]).c_str());
    lv_bar_set_value(bars[i], values[i] ? (int)*values[i] : 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bars[i], ui::c(ui::severity_color(m, labels[i], *th)), LV_PART_INDICATOR);
  }
  char load[16] = "--";
  if (m.load1) snprintf(load, sizeof(load), "%.1f", *m.load1);
  std::string line = std::string(LV_SYMBOL_DOWN " ") + ui::rate(m.rx_bps) + "   " LV_SYMBOL_UP " " +
                     ui::rate(m.tx_bps) + "   load " + load;
  lv_label_set_text(net, line.c_str());
  if (m.alerts.empty()) {
    lv_obj_set_style_bg_color(banner, ui::c(th->card), 0);
    lv_obj_set_style_text_color(banner_text, ui::c(th->muted), 0);
    lv_label_set_text(banner_text, LV_SYMBOL_OK " All good");
  } else {
    lv_obj_set_style_bg_color(banner, ui::c(m.alerts[0].crit ? th->crit : th->warn), 0);
    lv_obj_set_style_text_color(banner_text, lv_color_black(), 0);
    lv_label_set_text(banner_text, (LV_SYMBOL_WARNING " " + m.alerts[0].text).c_str());
  }
}
}  // namespace

extern const Screen kOverviewScreen = {"overview", create, update};
