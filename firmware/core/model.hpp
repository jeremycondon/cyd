#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

struct Disk {
  std::string mount;
  float pct;
};

struct Alert {
  std::string screen;
  bool crit;
  std::string text;
};

using Trend = std::vector<std::optional<float>>;

// Empty optionals mean "unknown" and draw as "--", never 0.
struct Model {
  std::string host;
  std::optional<float> cpu, mem, load1, uptime_s, rx_bps, tx_bps, read_bps, write_bps;
  std::vector<Disk> disks;
  Trend trend_cpu, trend_mem, trend_rx, trend_tx, trend_read, trend_write;
  std::vector<Alert> alerts;
};

constexpr uint32_t kStaleMs = 60000;
inline bool is_stale(uint32_t now, uint32_t last_good) { return now - last_good >= kStaleMs; }
