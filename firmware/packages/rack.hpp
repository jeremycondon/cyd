#pragma once
#include "package.hpp"

inline Package make_package() {
  return {"rack", {kOverviewScreen, kServerScreen, kIoScreen, kDisksScreen}, true, &kPaperTheme};
}
