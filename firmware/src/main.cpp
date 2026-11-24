#include <Arduino.h>
#include <WiFi.h>
#include <lvgl.h>

#include "display.hpp"
#include "net.hpp"
#include "ota.hpp"
#include "version.gen.h"

static lv_obj_t *title, *state, *version;
static Settings settings;

static void show_state() {
  if (net_portal_open()) {
    lv_label_set_text(state, "Setup: join WiFi \"cyd-setup\"\nthen open 192.168.4.1");
  } else if (net_connected()) {
    lv_label_set_text_fmt(state, "WiFi connected\n%s", WiFi.localIP().toString().c_str());
  } else {
    lv_label_set_text(state, "WiFi down, retrying");
  }
}

static void show_progress(int percent) {
  if (percent < 0) {
    lv_label_set_text(state, "Update rejected");
  } else {
    lv_label_set_text_fmt(state, "Updating %d%%", percent);
  }
  lv_refr_now(nullptr);
}

void setup() {
  Serial.begin(115200);
#ifdef OTA_TEST_CRASH
  abort();
#endif
  display_begin();
  title = lv_label_create(lv_screen_active());
  lv_obj_align(title, LV_ALIGN_TOP_LEFT, 10, 10);
  state = lv_label_create(lv_screen_active());
  lv_obj_align(state, LV_ALIGN_TOP_LEFT, 10, 50);
  version = lv_label_create(lv_screen_active());
  lv_obj_align(version, LV_ALIGN_BOTTOM_LEFT, 10, -10);
  lv_label_set_text(version, FW_VERSION);
  lv_label_set_text(title, "cyd");
  lv_label_set_text(state, "Starting WiFi...");
  lv_refr_now(nullptr);
  settings = net_begin();
  lv_label_set_text(title, settings.name.c_str());
  ota_begin(settings, show_progress);
  Serial.printf("READY %s ver=%s heap=%u largest=%u\n", settings.name.c_str(), FW_VERSION, (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
}

void loop() {
  static uint32_t last = 0;
  net_poll();
  ota_poll(false, false);
  if (millis() - last >= 500) {
    last = millis();
    show_state();
  }
  display_poll();
  delay(5);
}
