#pragma once
#include <string>

#include "model.hpp"

void feed_begin(const std::string& bridge_url, const char* package);
// Copies the newest feed if there is one since the last call.
bool feed_take(Model& model, uint32_t& last_good_ms);
