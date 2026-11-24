#pragma once
#include "package.hpp"

inline Package make_package() {
  return {"rack", {kOverviewScreen, kServerScreen, kDisksScreen}, true, &kPaperTheme};
}
