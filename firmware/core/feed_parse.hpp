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
    if (auto pct = number(d["pct"])) m.disks.push_back({text(d["mount"]), *pct});
  for (JsonVariantConst v : doc["trend"]["cpu"].as<JsonArrayConst>()) m.trend_cpu.push_back(number(v));
  for (JsonVariantConst v : doc["trend"]["mem"].as<JsonArrayConst>()) m.trend_mem.push_back(number(v));
  for (JsonVariantConst a : doc["alerts"].as<JsonArrayConst>())
    m.alerts.push_back({text(a["screen"]), text(a["sev"]) == "crit", text(a["text"])});
  out = std::move(m);
  return true;
}
