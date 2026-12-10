#include "feed_client.hpp"

#include <Arduino.h>
#include <NetworkClient.h>
#include <WiFi.h>

#include <mutex>

#include "feed_parse.hpp"

namespace {
constexpr uint32_t kTimeoutMs = 4000;

std::mutex lock;
Model latest;
uint32_t latest_ms = 0;
bool fresh = false;
std::string host, path;
uint16_t port = 80;
uint32_t poll_every = 15000;

// HTTPClient would link the whole TLS stack, so this is a bare HTTP/1.0 GET.
std::string get() {
  NetworkClient c;
  IPAddress ip;
  // hostByName returns 1 on success and a non-zero error otherwise.
  if (WiFi.hostByName(host.c_str(), ip) != 1) {
    Serial.printf("feed: cannot resolve %s via %s, trying public DNS\n", host.c_str(), WiFi.dnsIP().toString().c_str());
    // Some routers drop public names that point at LAN addresses. A later DHCP renewal may undo
    // this; the next failed lookup just sets it again.
    WiFi.setDNS(IPAddress(1, 1, 1, 1), IPAddress(1, 0, 0, 1));
    if (WiFi.hostByName(host.c_str(), ip) != 1) return {};
  }
  if (!c.connect(ip, port, kTimeoutMs)) {
    Serial.printf("feed: cannot connect to %s:%u\n", ip.toString().c_str(), port);
    return {};
  }
  c.setTimeout(kTimeoutMs);
  c.printf("GET %s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n", path.c_str(), host.c_str());
  std::string in;
  char buf[512];
  uint32_t start = millis();
  while (millis() - start < kTimeoutMs && in.size() < kMaxFeedBytes + 1024) {
    int n = c.available() ? c.read(reinterpret_cast<uint8_t*>(buf), sizeof(buf)) : 0;
    if (n > 0) in.append(buf, n);
    else if (!c.connected()) break;
    else delay(5);
  }
  if (in.compare(0, 7, "HTTP/1.") != 0 || in.compare(8, 5, " 200 ") != 0)
    Serial.printf("feed: bad response, %u bytes: %.40s\n", (unsigned)in.size(), in.c_str());
  size_t body = in.find("\r\n\r\n");
  if (body == std::string::npos || in.compare(0, 7, "HTTP/1.") != 0 || in.compare(8, 5, " 200 ") != 0) return {};
  return in.substr(body + 4);
}

void fetch() {
  std::string body = get();
  Model m;
  if (body.empty() || !parse_feed(body.data(), body.size(), m)) {
    Serial.printf("feed: failed (%u bytes)\n", (unsigned)body.size());
    return;
  }
  std::lock_guard<std::mutex> g(lock);
  latest = std::move(m);
  latest_ms = millis();
  fresh = true;
}

void task(void*) {
  for (;;) {
    if (WiFi.status() == WL_CONNECTED) fetch();
    vTaskDelay(pdMS_TO_TICKS(WiFi.status() == WL_CONNECTED ? poll_every : 1000));
  }
}
}  // namespace

void feed_begin(const std::string& bridge_url, const char* package, uint32_t poll_ms) {
  poll_every = poll_ms;
  std::string rest = bridge_url.substr(bridge_url.find("://") + 3);
  host = rest.substr(0, rest.find('/'));
  size_t colon = host.find(':');
  if (colon != std::string::npos) {
    port = (uint16_t)atoi(host.c_str() + colon + 1);
    host.resize(colon);
  }
  path = std::string("/v1/feed/") + package;
  xTaskCreatePinnedToCore(task, "feed", 8192, nullptr, 1, nullptr, 0);
}

bool feed_take(Model& model, uint32_t& last_good_ms) {
  std::lock_guard<std::mutex> g(lock);
  if (!fresh) return false;
  fresh = false;
  model = latest;
  last_good_ms = latest_ms;
  return true;
}
