#include <algorithm>

#include "ui.hpp"

namespace {
constexpr int kPoints = 30;
const Theme* th;
struct Column {
  lv_obj_t *name, *dot, *qps, *unit, *chart, *row[3];
  lv_chart_series_t* series;
} cols[2];

void create(lv_obj_t* p, const Theme& t) {
  th = &t;
  const char* rows[] = {"cached", "blocked", "upstream"};
  for (int i = 0; i < 2; i++) {
    Column& k = cols[i];
    lv_obj_t* card = ui::box(p, 8 + i * 156, 8, 148, 224, t.card);
    k.name = ui::label(card, 12, 10, &lv_font_montserrat_20, t.text);
    k.dot = ui::box(card, 124, 15, 12, 12, t.accent, 6);
    k.qps = ui::label(card, 12, 40, &lv_font_montserrat_28, t.text);
    k.unit = ui::label(card, 0, 0, &lv_font_montserrat_14, t.muted, "q/s");
    k.chart = lv_chart_create(card);
    lv_obj_remove_style_all(k.chart);
    lv_obj_set_pos(k.chart, 12, 80);
    lv_obj_set_size(k.chart, 124, 56);
    lv_chart_set_type(k.chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(k.chart, kPoints);
    lv_chart_set_div_line_count(k.chart, 3, 0);
    lv_obj_set_style_line_color(k.chart, ui::c(t.muted), LV_PART_MAIN);
    lv_obj_set_style_line_opa(k.chart, LV_OPA_30, LV_PART_MAIN);
    lv_obj_set_style_line_width(k.chart, 1, LV_PART_MAIN);
    lv_obj_set_style_line_width(k.chart, 2, LV_PART_ITEMS);
    lv_obj_set_style_size(k.chart, 0, 0, LV_PART_INDICATOR);
    lv_obj_set_clickable(k.chart, false);
    k.series = lv_chart_add_series(k.chart, ui::c(t.accent), LV_CHART_AXIS_PRIMARY_Y);
    for (int r = 0; r < 3; r++) {
      ui::label(card, 12, 146 + r * 24, &lv_font_montserrat_14, t.muted, rows[r]);
      k.row[r] = ui::label(card, 12, 146 + r * 24, &lv_font_montserrat_14, t.text);
      lv_obj_set_width(k.row[r], 124);
      lv_obj_set_style_text_align(k.row[r], LV_TEXT_ALIGN_RIGHT, 0);
    }
  }
}

std::string fmt(const std::optional<float>& v, const char* f) {
  if (!v) return "--";
  char s[24];
  snprintf(s, sizeof(s), f, *v);
  return s;
}

bool has_alert(const Model& m, const std::string& text) {
  return std::any_of(m.alerts.begin(), m.alerts.end(), [&](const Alert& a) { return a.text == text; });
}

void update_column(Column& k, const DnsServer* d, const Model& m) {
  static const DnsServer kNone;
  const DnsServer& s = d ? *d : kNone;
  lv_label_set_text(k.name, d ? s.name.c_str() : "--");
  if (d) lv_obj_remove_flag(k.dot, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(k.dot, LV_OBJ_FLAG_HIDDEN);
  uint32_t color = !s.up ? th->crit : has_alert(m, s.name + " slow") ? th->warn : th->accent;
  lv_obj_set_style_bg_color(k.dot, ui::c(color), 0);
  lv_label_set_text(k.qps, fmt(s.qps, "%.1f").c_str());
  lv_obj_align_to(k.unit, k.qps, LV_ALIGN_OUT_RIGHT_BOTTOM, 4, -5);
  lv_label_set_text(k.row[0], fmt(s.cached_ms, "%.1f ms").c_str());
  lv_label_set_text(k.row[1], fmt(s.blocked_pct, "%.0f%%").c_str());
  lv_label_set_text(k.row[2], fmt(s.upstream_ms, "%.0f ms").c_str());

  // Tenths of a query, so a quiet resolver still draws a line.
  float peak = 1.f;
  for (const auto& v : s.trend_qps) peak = std::max(peak, v.value_or(0));
  lv_chart_set_axis_range(k.chart, LV_CHART_AXIS_PRIMARY_Y, 0, (int)(peak * 10) + 1);
  const Trend& t = s.trend_qps;
  int gap = kPoints - (int)t.size();
  for (int i = 0; i < kPoints; i++) {
    bool has = i >= gap && i - gap < (int)t.size() && t[i - gap];
    lv_chart_set_series_value_by_id(k.chart, k.series, i, has ? (int)(*t[i - gap] * 10) : LV_CHART_POINT_NONE);
  }
  lv_chart_refresh(k.chart);
}

void update(const Model& m) {
  for (int i = 0; i < 2; i++) update_column(cols[i], i < (int)m.dns.size() ? &m.dns[i] : nullptr, m);
}
}  // namespace

extern const Screen kDnsScreen = {"dns", create, update};
