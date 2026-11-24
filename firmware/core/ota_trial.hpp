#pragma once
#include <cstdint>

enum class Trial { Waiting, Accept, Reject };

constexpr uint32_t kTrialWindowMs = 600000;

// Decides whether a freshly updated image may be kept.
inline Trial ota_trial(uint32_t started_ms, uint32_t now_ms, bool wifi, bool feed_configured,
                       bool feed_ok) {
  if (wifi && (!feed_configured || feed_ok)) return Trial::Accept;
  if (now_ms - started_ms < kTrialWindowMs) return Trial::Waiting;
  // A bridge outage must not reject a good build; only missing WiFi does.
  return wifi ? Trial::Accept : Trial::Reject;
}
