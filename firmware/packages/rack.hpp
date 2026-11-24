#pragma once
#include "package.hpp"

inline Package rack_package() {
  return {"rack", {kOverviewScreen, kServerScreen, kIoScreen, kDisksScreen}, true, &kPaperTheme, 15000};
}
