#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <lvgl.h>

#include "brightness.hpp"
#include "current.hpp"
#include "display.hpp"
#include "feed_client.hpp"
#include "nav.hpp"
#include "notice.hpp"
#include "net.hpp"
#include "ota.hpp"
#include "ui.hpp"
#include "version.gen.h"

namespace {
constexpr int kStatus = -1, kNoData = -2;  // views; 0 and up are package screens
constexpr uint32_t kFirstFeedMs = 20000;

Package package = make_package();
const Theme* theme = package.theme;
std::vector<std::string> screen_ids() {
  std::vector<std::string> ids;
  for (const Screen& s : package.screens) ids.push_back(s.id);
  return ids;
}
Nav nav(screen_ids(), package.auto_cycle);

ClaudeNotifier notifier;

Settings settings;
std::string bridge_url;
Model model;
uint32_t last_good = 0;
bool ever_good = false;
int view = -99;
uint32_t hold_until = 0;  // keeps an update message on screen
bool holding = false;
lv_obj_t* status_text;

void build(int v) {
  view = v;
  lv_obj_t* s = lv_screen_active();
  lv_obj_clean(s);
  status_text = nullptr;
  brightness_theme(*theme);
  lv_obj_set_style_bg_color(s, lv_color_hex(theme->bg), 0);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
  lv_obj_set_scrollbar_mode(s, LV_SCROLLBAR_MODE_OFF);
  if (v >= 0) {
    package.screens[v].create(s, *theme);
    package.screens[v].update(model);
  } else if (v == kNoData) {
    no_data_create(s, *theme);
  } else {
    ui::label(s, 12, 12, &lv_font_montserrat_28, theme->text, settings.name.empty() ? "cyd" : settings.name.c_str());
    status_text = ui::label(s, 12, 64, &lv_font_montserrat_20, theme->text);
    lv_obj_set_width(status_text, 296);
    ui::label(s, 12, 216, &lv_font_montserrat_14, theme->muted, FW_VERSION);
  }
}

void status(const char* text) {
  if (view != kStatus) build(kStatus);
  if (strcmp(lv_label_get_text(status_text), text)) lv_label_set_text(status_text, text);
}

void toggle_theme() {
  theme = next_theme(theme);
  Preferences p;
  p.begin("cyd", false);
  p.putString("theme", theme->name);
  p.end();
  build(view);
}

void load_theme() {
  Preferences p;
  p.begin("cyd", false);
  String saved = p.getString("theme", package.theme->name);
  p.end();
  for (const Theme* t : kThemes)
    if (saved == t->name) theme = t;
}

void set_brightness(int percent, bool done) {
  display_brightness(percent);
  if (!done) return;
  Preferences p;
  p.begin("cyd", false);
  p.putInt("bright", percent);
  p.end();
}

int load_brightness() {
  Preferences p;
  p.begin("cyd", false);
  int percent = p.getInt("bright", 90);
  p.end();
  return percent;
}

void update_progress(int percent) {
  char s[32] = "Update rejected";
  if (percent >= 0) snprintf(s, sizeof(s), "Updating %d%%", percent);
  status(s);
  holding = true;
  hold_until = millis() + 3000;
  lv_refr_now(nullptr);
}

void refresh() {
  if (holding && (int32_t)(millis() - hold_until) < 0) return;
  holding = false;
  bool fresh = feed_take(model, last_good);
  ever_good |= fresh;

  bool live = ever_good && !is_stale(millis(), last_good);
  Notice notice = live && model.claude ? notifier.tick(millis(), *model.claude) : Notice::None;
  notice_show(notice, *theme);

  if (net_portal_open()) return status("Setup: join WiFi \"cyd-setup\", then open 192.168.4.1");
  if (bridge_url.empty()) return status("Set bridge URL: hold BOOT to open setup");
  if (!ever_good && millis() < kFirstFeedMs) return status("Connecting...");
  if (!live) {
    if (view != kNoData) build(kNoData);
    no_data_update(net_connected() ? "can't reach server" : "WiFi down", (millis() - last_good) / 1000, ever_good);
    return;
  }
  int wanted = nav.tick(millis(), model.alerts);
  if (wanted != view) build(wanted);
  else if (fresh) package.screens[view].update(model);
}
}  // namespace

void setup() {
  Serial.begin(115200);
#ifdef OTA_TEST_CRASH
  abort();
#endif
  load_theme();
  display_begin();
  int brightness = load_brightness();
  display_brightness(brightness);
  brightness_create(brightness, set_brightness);
  set_theme_toggle(toggle_theme);
  notice_create([] { notifier.dismiss(); });
  lv_obj_add_event_cb(lv_screen_active(), [](lv_event_t*) {
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    if (view >= 0 && (package.auto_cycle || p.x >= 160)) nav.tap(millis());
  }, LV_EVENT_CLICKED, nullptr);
  status("Starting WiFi...");
  lv_refr_now(nullptr);
  settings = net_begin();
  bridge_url = settings.bridge_url.empty() ? DEFAULT_BRIDGE_URL : settings.bridge_url;
  view = -99;  // redraw with the device name
  ota_begin(settings, update_progress);
  if (!bridge_url.empty()) feed_begin(bridge_url, package.name, package.poll_ms);
  Serial.printf("READY %s ver=%s heap=%u largest=%u\n", settings.name.c_str(), FW_VERSION,
                (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
}

void loop() {
  static uint32_t last = 0;
  net_poll();
  ota_poll(!bridge_url.empty(), ever_good);
  if (millis() - last >= 100) {
    last = millis();
    refresh();
  }
  display_poll();
  delay(5);
}
