#pragma once
#include "screens.hpp"

struct Package {
  const char* name;
  std::vector<Screen> screens;
  bool auto_cycle;
  const Theme* theme;
};
