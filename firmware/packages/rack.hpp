#pragma once
#include "package.hpp"

inline Package rack_package() {
  return {"rack", {kOverviewScreen, kServerScreen, kIoScreen, kDisksScreen, kDnsScreen}, true, &kPaperTheme, 15000};
}
