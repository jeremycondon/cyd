#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

struct Disk {
  std::string mount;
  float pct;
  bool sub = false;  // a volume inside the pool listed above it
};

struct Alert {
  std::string screen;
  bool crit;
  std::string text;
};

struct Claude {
  std::string state;  // running, waiting, idle or unknown
  int running = 0, waiting = 0;
  std::optional<float> five_pct, five_reset_s, week_pct, week_reset_s, age_s;
};

using Trend = std::vector<std::optional<float>>;

struct DnsServer {
  std::string name;
  bool up = false;
  std::optional<float> cached_ms, blocked_pct, qps, upstream_ms;
  Trend trend_qps;
};

// Empty optionals mean "unknown" and draw as "--", never 0.
struct Model {
  std::string host;
  std::optional<float> cpu, mem, load1, uptime_s, rx_bps, tx_bps, read_bps, write_bps;
  std::vector<Disk> disks;
  Trend trend_cpu, trend_mem, trend_rx, trend_tx, trend_read, trend_write;
  std::vector<Alert> alerts;
  std::optional<Claude> claude;
  std::vector<DnsServer> dns;
};

constexpr uint32_t kStaleMs = 60000;
inline bool is_stale(uint32_t now, uint32_t last_good) { return now - last_good >= kStaleMs; }
