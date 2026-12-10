#include "ui.hpp"

namespace {
const Theme* th;
lv_obj_t *host, *up, *value[3], *bars[3], *net, *disk_line, *banner, *banner_text;

void (*toggle)() = nullptr;

void sun_button(lv_obj_t* p, const Theme& t) {
  lv_obj_t* b = ui::box(p, 272, 0, 48, 48, t.bg, 0);
  lv_obj_set_clickable(b, true);
  lv_obj_add_event_cb(b, [](lv_event_t*) {
    lv_async_call([](void*) { if (toggle) toggle(); }, nullptr);
  }, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* disc = ui::box(b, 17, 16, 14, 14, t.sun ? t.accent : t.bg, 7);
  lv_obj_set_style_border_width(disc, 2, 0);
  lv_obj_set_style_border_color(disc, ui::c(t.sun ? t.accent : t.muted), 0);
  if (!t.sun) return;
  static lv_point_precise_t rays[8][2];
  for (int i = 0; i < 8; i++) {
    float a = i * 3.14159f / 4;
    rays[i][0] = {(lv_value_precise_t)std::lround(24 + 10 * std::cos(a)), (lv_value_precise_t)std::lround(23 + 10 * std::sin(a))};
    rays[i][1] = {(lv_value_precise_t)std::lround(24 + 14 * std::cos(a)), (lv_value_precise_t)std::lround(23 + 14 * std::sin(a))};
    lv_obj_t* l = lv_line_create(b);
    lv_line_set_points(l, rays[i], 2);
    lv_obj_set_style_line_width(l, 2, 0);
    lv_obj_set_style_line_color(l, ui::c(t.accent), 0);
    lv_obj_set_clickable(l, false);
  }
}

void create(lv_obj_t* p, const Theme& t) {
  th = &t;
  host = ui::label(p, 10, 8, &lv_font_montserrat_28, t.text);
  up = ui::label(p, 10, 16, &lv_font_montserrat_14, t.muted);
  lv_obj_set_width(up, 258);
  lv_obj_set_style_text_align(up, LV_TEXT_ALIGN_RIGHT, 0);
  sun_button(p, t);
  const char* names[] = {"CPU", "MEMORY", "DISK"};
  for (int i = 0; i < 3; i++) {
    lv_obj_t* card = ui::box(p, 8 + i * 102, 46, 98, 96, t.card);
    ui::label(card, 10, 8, &lv_font_montserrat_14, t.muted, names[i]);
    value[i] = ui::label(card, 10, 32, &lv_font_montserrat_28, t.text);
    bars[i] = ui::bar(card, 10, 78, 78, 10, t);
  }
  net = ui::label(p, 10, 150, &lv_font_montserrat_14, t.muted);
  disk_line = ui::label(p, 10, 168, &lv_font_montserrat_14, t.muted);
  banner = ui::box(p, 8, 192, 304, 42, t.card);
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
  lv_label_set_text(net, ("Net   " LV_SYMBOL_DOWN " " + ui::rate(m.rx_bps) + "   " LV_SYMBOL_UP " " +
                          ui::rate(m.tx_bps) + "   load " + load).c_str());
  lv_label_set_text(disk_line, ("Disk  R " + ui::rate(m.read_bps) + "   W " + ui::rate(m.write_bps)).c_str());
  if (m.alerts.empty()) {
    lv_obj_set_style_bg_color(banner, ui::c(th->card), 0);
    lv_obj_set_style_text_color(banner_text, ui::c(th->muted), 0);
    lv_label_set_text(banner_text, LV_SYMBOL_OK " All good");
  } else {
    lv_obj_set_style_bg_color(banner, ui::c(m.alerts[0].crit ? th->crit : th->warn), 0);
    lv_obj_set_style_text_color(banner_text, ui::c(m.alerts[0].crit && th->sun ? 0xFFFFFF : th->on_alert), 0);
    lv_label_set_text(banner_text, (LV_SYMBOL_WARNING " " + m.alerts[0].text).c_str());
  }
}
}  // namespace

void set_theme_toggle(void (*callback)()) { toggle = callback; }

extern const Screen kOverviewScreen = {"overview", create, update};
