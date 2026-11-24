#pragma once
#include <string>

inline bool valid_device_name(const std::string& s) {
  if (s.empty() || s.size() > 32) return false;
  return s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == std::string::npos;
}

// Empty means "use the built-in default". Plain HTTP only: TLS costs about 100KB of a tight slot.
inline bool valid_bridge_url(const std::string& s) {
  return s.empty() || s.rfind("http://", 0) == 0;
}
