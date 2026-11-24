#pragma once
// Plain includes on purpose: the build does not track headers included through a macro.
#if defined(BOARD_CYD28_ST7789)
#include "cyd28_st7789.hpp"
#else
#error "No board selected"
#endif
