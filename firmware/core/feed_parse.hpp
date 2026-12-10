#pragma once
#include <ArduinoJson.h>

#include <cstddef>

#include "model.hpp"

constexpr size_t kMaxFeedBytes = 8192;

// Leaves `out` untouched unless the whole feed is good.
inline bool parse_feed(const char* data, size_t len, Model& out) {
  if (len > kMaxFeedBytes) return false;
  JsonDocument doc;
  if (deserializeJson(doc, data, len)) return false;
  if (doc["v"] != 1 || doc["ok"] != true) return false;

  auto number = [](JsonVariantConst v) -> std::optional<float> {
    return v.is<float>() ? std::optional<float>(v.as<float>()) : std::nullopt;
  };
  auto text = [](JsonVariantConst v) { return std::string(v | ""); };

  Model m;
  m.host = text(doc["host"]);
  m.cpu = number(doc["cpu"]);
  m.mem = number(doc["mem"]);
  m.load1 = number(doc["load1"]);
  m.uptime_s = number(doc["uptime_s"]);
  m.rx_bps = number(doc["net"]["rx_bps"]);
  m.tx_bps = number(doc["net"]["tx_bps"]);
  for (JsonVariantConst d : doc["disks"].as<JsonArrayConst>())
    if (auto pct = number(d["pct"])) m.disks.push_back({text(d["mount"]), *pct, d["sub"] == true});
  m.read_bps = number(doc["disk_io"]["read_bps"]);
  m.write_bps = number(doc["disk_io"]["write_bps"]);
  auto trend = [&](const char* key, Trend& out) {
    for (JsonVariantConst v : doc["trend"][key].as<JsonArrayConst>()) out.push_back(number(v));
  };
  trend("cpu", m.trend_cpu);
  trend("mem", m.trend_mem);
  trend("rx", m.trend_rx);
  trend("tx", m.trend_tx);
  trend("read", m.trend_read);
  trend("write", m.trend_write);
  for (JsonVariantConst a : doc["alerts"].as<JsonArrayConst>())
    m.alerts.push_back({text(a["screen"]), text(a["sev"]) == "crit", text(a["text"])});
  for (JsonVariantConst d : doc["dns"].as<JsonArrayConst>()) {
    DnsServer s{text(d["name"]), d["up"] == true, number(d["cached_ms"]), number(d["blocked_pct"]),
                number(d["qps"]), number(d["upstream_ms"])};
    for (JsonVariantConst v : d["trend_qps"].as<JsonArrayConst>()) s.trend_qps.push_back(number(v));
    m.dns.push_back(std::move(s));
  }
  if (JsonObjectConst c = doc["claude"]) {
    Claude k;
    k.state = text(c["state"]);
    k.running = c["running"] | 0;
    k.waiting = c["waiting"] | 0;
    k.five_pct = number(c["five_pct"]);
    k.five_reset_s = number(c["five_reset_s"]);
    k.week_pct = number(c["week_pct"]);
    k.week_reset_s = number(c["week_reset_s"]);
    k.age_s = number(c["age_s"]);
    m.claude = std::move(k);
  }
  out = std::move(m);
  return true;
}
