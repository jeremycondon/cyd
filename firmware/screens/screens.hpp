#pragma once
#include <lvgl.h>

#include "model.hpp"
#include "theme.hpp"

struct Screen {
  const char* id;
  void (*create)(lv_obj_t* parent, const Theme& theme);
  void (*update)(const Model& model);
};

extern const Screen kClaudeScreen;
extern const Screen kOverviewScreen;
extern const Screen kServerScreen;
extern const Screen kIoScreen;
extern const Screen kDisksScreen;
extern const Screen kDnsScreen;

// Called when the sun button on the overview is tapped. Runs outside the button's own event, so it
// may rebuild the screen.
void set_theme_toggle(void (*callback)());

void no_data_create(lv_obj_t* parent, const Theme& theme);
void no_data_update(const char* cause, uint32_t age_s, bool ever_good);
