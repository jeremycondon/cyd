#pragma once
#include "package.hpp"

inline Package desk_package() {
  return {"desk", {kClaudeScreen, kOverviewScreen, kServerScreen, kIoScreen, kDnsScreen, kDisksScreen}, false, &kPaperTheme, 5000};
}
