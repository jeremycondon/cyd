#pragma once
#include "claude_notify.hpp"
#include "theme.hpp"

// A banner over whatever screen is showing. Tapping it calls on_dismiss and does not change screen.
void notice_create(void (*on_dismiss)());
void notice_show(Notice notice, const Theme& theme);
