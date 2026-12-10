#include <algorithm>

#include "ui.hpp"

namespace {
constexpr int kPoints = 30;
struct Card {
  lv_obj_t *value[2], *chart, *peak;
  lv_chart_series_t* series[2];
} cards[2];

void create(lv_obj_t* p, const Theme& t) {
  const char* names[] = {"NETWORK", "DISK"};
  const char* labels[2][2] = {{LV_SYMBOL_DOWN " in", LV_SYMBOL_UP " out"}, {"read", "write"}};
  const uint32_t colors[] = {t.accent, t.accent2};
  for (int i = 0; i < 2; i++) {
    Card& k = cards[i];
    lv_obj_t* card = ui::box(p, 8, 8 + i * 114, 304, 110, t.card);
    ui::label(card, 12, 8, &lv_font_montserrat_14, t.muted, names[i]);
    for (int n = 0; n < 2; n++) {
      ui::label(card, 12, 28 + n * 40, &lv_font_montserrat_14, colors[n], labels[i][n]);
      k.value[n] = ui::label(card, 12, 44 + n * 40, &lv_font_montserrat_20, t.text);
    }
    k.peak = ui::label(card, 136, 4, &lv_font_montserrat_14, t.muted);
    lv_obj_set_width(k.peak, 158);
    lv_obj_set_style_text_align(k.peak, LV_TEXT_ALIGN_RIGHT, 0);
    k.chart = lv_chart_create(card);
    lv_obj_remove_style_all(k.chart);
    lv_obj_set_pos(k.chart, 136, 24);
    lv_obj_set_size(k.chart, 158, 76);
    lv_chart_set_type(k.chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(k.chart, kPoints);
    lv_chart_set_div_line_count(k.chart, 3, 0);
    lv_obj_set_style_line_color(k.chart, ui::c(t.muted), LV_PART_MAIN);
    lv_obj_set_style_line_opa(k.chart, LV_OPA_30, LV_PART_MAIN);
    lv_obj_set_style_line_width(k.chart, 1, LV_PART_MAIN);
    lv_obj_set_style_line_width(k.chart, 2, LV_PART_ITEMS);
    lv_obj_set_style_size(k.chart, 0, 0, LV_PART_INDICATOR);
    lv_obj_set_clickable(k.chart, false);
    for (int n = 0; n < 2; n++)
      k.series[n] = lv_chart_add_series(k.chart, ui::c(colors[n]), LV_CHART_AXIS_PRIMARY_Y);
  }
}

void update_card(Card& k, const std::optional<float> now[2], const Trend* trends[2]) {
  float peak = 1e4f;  // keeps idle noise from filling the chart
  for (int n = 0; n < 2; n++) {
    lv_label_set_text(k.value[n], ui::rate(now[n]).c_str());
    for (const auto& v : *trends[n]) peak = std::max(peak, v.value_or(0));
  }
  lv_label_set_text(k.peak, ("peak " + ui::rate(peak)).c_str());
  lv_chart_set_axis_range(k.chart, LV_CHART_AXIS_PRIMARY_Y, 0, (int)(peak / 1000) + 1);
  for (int n = 0; n < 2; n++) {
    const Trend& t = *trends[n];
    int gap = kPoints - (int)t.size();
    for (int i = 0; i < kPoints; i++) {
      bool has = i >= gap && i - gap < (int)t.size() && t[i - gap];
      lv_chart_set_series_value_by_id(k.chart, k.series[n], i, has ? (int)(*t[i - gap] / 1000) : LV_CHART_POINT_NONE);
    }
  }
  lv_chart_refresh(k.chart);
}

void update(const Model& m) {
  const std::optional<float> net[] = {m.rx_bps, m.tx_bps}, disk[] = {m.read_bps, m.write_bps};
  const Trend *net_t[] = {&m.trend_rx, &m.trend_tx}, *disk_t[] = {&m.trend_read, &m.trend_write};
  update_card(cards[0], net, net_t);
  update_card(cards[1], disk, disk_t);
}
}  // namespace

extern const Screen kIoScreen = {"io", create, update};
