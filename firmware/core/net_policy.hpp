#pragma once
#include <cstdint>

enum class NetAction { None, Retry, OpenPortal };

constexpr uint32_t kRetryMs = 30000;

// What to do about WiFi right now. Once the portal times out, saved WiFi is retried, so a router
// outage never needs a visit. With nothing saved there is nothing to retry, so reopen the portal.
inline NetAction net_step(bool connected, bool portal_open, bool has_saved_wifi,
                          uint32_t ms_since_last_attempt) {
  if (connected || portal_open) return NetAction::None;
  if (!has_saved_wifi) return NetAction::OpenPortal;
  return ms_since_last_attempt >= kRetryMs ? NetAction::Retry : NetAction::None;
}
