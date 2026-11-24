#pragma once
#if defined(PACKAGE_RACK)
#include "rack.hpp"
inline Package make_package() { return rack_package(); }
#elif defined(PACKAGE_DESK)
#include "desk.hpp"
inline Package make_package() { return desk_package(); }
#else
#error "No package selected"
#endif
