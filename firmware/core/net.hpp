#pragma once
#include <string>

struct Settings {
  std::string name, bridge_url;
};

Settings net_begin();
void net_poll();  // call every loop
bool net_connected();
bool net_portal_open();
