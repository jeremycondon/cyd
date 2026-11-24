#include "ui.hpp"

namespace {
constexpr int kPoints = 30;
const Theme* th;
lv_obj_t *value[2], *chart[2];
lv_chart_series_t* series[2];

void create(lv_obj_t* p, const Theme& t) {
  th = &t;
  const char* names[] = {"CPU", "MEMORY"};
  const uint32_t colors[] = {t.accent, t.accent2};
  for (int i = 0; i < 2; i++) {
    lv_obj_t* card = ui::box(p, 8, 8 + i * 114, 304, 110, t.card);
    ui::label(card, 12, 10, &lv_font_montserrat_14, t.muted, names[i]);
    value[i] = ui::label(card, 12, 36, &lv_font_montserrat_28, t.text);
    ui::label(card, 12, 84, &lv_font_montserrat_14, t.muted, "1 hour");
    chart[i] = lv_chart_create(card);
    lv_obj_remove_style_all(chart[i]);
    lv_obj_set_pos(chart[i], 98, 10);
    lv_obj_set_size(chart[i], 196, 90);
    lv_chart_set_type(chart[i], LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(chart[i], kPoints);
    lv_chart_set_axis_range(chart[i], LV_CHART_AXIS_PRIMARY_Y, 0, 100);
    lv_chart_set_div_line_count(chart[i], 3, 0);
    lv_obj_set_style_line_color(chart[i], ui::c(t.muted), LV_PART_MAIN);
    lv_obj_set_style_line_opa(chart[i], LV_OPA_30, LV_PART_MAIN);
    lv_obj_set_style_line_width(chart[i], 1, LV_PART_MAIN);
    lv_obj_set_style_line_width(chart[i], 2, LV_PART_ITEMS);
    lv_obj_set_style_size(chart[i], 0, 0, LV_PART_INDICATOR);
    lv_obj_set_clickable(chart[i], false);
    series[i] = lv_chart_add_series(chart[i], ui::c(colors[i]), LV_CHART_AXIS_PRIMARY_Y);
  }
}

void fill(int i, const std::vector<std::optional<float>>& trend) {
  // Right-align so a short history still ends at "now".
  int gap = kPoints - (int)trend.size();
  for (int n = 0; n < kPoints; n++) {
    bool has = n >= gap && n - gap < (int)trend.size() && trend[n - gap];
    lv_chart_set_series_value_by_id(chart[i], series[i], n, has ? (int)*trend[n - gap] : LV_CHART_POINT_NONE);
  }
  lv_chart_refresh(chart[i]);
}

void update(const Model& m) {
  const std::optional<float> values[] = {m.cpu, m.mem};
  const char* labels[] = {"CPU", "Memory"};
  for (int i = 0; i < 2; i++) {
    lv_label_set_text(value[i], ui::percent(values[i]).c_str());
    uint32_t s = ui::severity_color(m, labels[i], *th);
    lv_obj_set_style_text_color(value[i], ui::c(s == th->accent ? th->text : s), 0);
  }
  fill(0, m.trend_cpu);
  fill(1, m.trend_mem);
}
}  // namespace

extern const Screen kServerScreen = {"server", create, update};
