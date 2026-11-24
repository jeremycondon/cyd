#pragma once
#include "net.hpp"

void ota_begin(const Settings& settings, void (*on_progress)(int percent));
void ota_poll(bool feed_configured, bool feed_ok);  // call every loop
bool ota_on_trial();
