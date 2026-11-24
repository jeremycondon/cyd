#include "net.hpp"

#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiManager.h>

#include "net_policy.hpp"
#include "settings.hpp"

namespace {
constexpr char kApName[] = "cyd-setup";
constexpr int kBootPin = 0;
constexpr uint32_t kHoldMs = 5000;

WiFiManager wm;
WiFiManagerParameter name_field("name", "Device name (a-z, 0-9, -)", "", 32);
WiFiManagerParameter url_field("bridge", "Bridge URL (optional)", "", 128);
Settings settings;
uint32_t last_attempt = 0;
uint32_t pressed_at = 0;
bool pressed = false;
bool restart_when_connected = false;

std::string default_name() {
  uint64_t mac = ESP.getEfuseMac();  // low byte is the first MAC octet
  char buf[16];
  snprintf(buf, sizeof(buf), "cyd-%02x%02x", (unsigned)(mac >> 32 & 0xFF),
           (unsigned)(mac >> 40 & 0xFF));
  return buf;
}

void load() {
  Preferences p;
  p.begin("cyd", true);
  settings.name = p.getString("name", "").c_str();
  settings.bridge_url = p.getString("bridge", "").c_str();
  p.end();
  if (!valid_device_name(settings.name)) settings.name = default_name();
  if (!valid_bridge_url(settings.bridge_url)) settings.bridge_url.clear();
}

void save_fields() {
  Settings next = settings;
  std::string name = tidy_device_name(name_field.getValue());
  if (valid_device_name(name)) next.name = name;
  if (valid_bridge_url(url_field.getValue())) next.bridge_url = url_field.getValue();
  if (next.name == settings.name && next.bridge_url == settings.bridge_url) return;
  settings = next;
  Preferences p;
  p.begin("cyd", false);
  p.putString("name", settings.name.c_str());
  p.putString("bridge", settings.bridge_url.c_str());
  p.end();
  restart_when_connected = true;  // the name is used as the OTA hostname at startup
}

// The library's upload page takes unsigned firmware over the open setup network. Handlers
// registered here win over the library's own.
void block_unsigned_update() {
  auto refuse = [] { wm.server->send(403, "text/plain", "disabled"); };
  wm.server->on("/update", refuse);
  wm.server->on("/u", refuse);
}

void open_portal() {
  last_attempt = millis();
  wm.startConfigPortal(kApName);
}

void check_reset_button() {
  if (digitalRead(kBootPin) != LOW) {
    pressed = false;
    return;
  }
  if (!pressed) {
    pressed = true;
    pressed_at = millis();
  } else if (millis() - pressed_at >= kHoldMs) {
    Serial.println("clearing settings");
    Preferences p;
    p.begin("cyd", false);
    p.clear();
    p.end();
    wm.resetSettings();
    delay(200);
    ESP.restart();
  }
}
}  // namespace

Settings net_begin() {
  pinMode(kBootPin, INPUT_PULLUP);
  load();
  name_field.setValue(settings.name.c_str(), 32);
  url_field.setValue(settings.bridge_url.c_str(), 128);
  wm.addParameter(&name_field);
  wm.addParameter(&url_field);
  wm.setSaveParamsCallback(save_fields);
  wm.setWebServerCallback(block_unsigned_update);
  wm.setConfigPortalBlocking(false);
  wm.setConfigPortalTimeout(180);
  wm.setConnectTimeout(15);
  wm.setDebugOutput(false);  // its log includes WiFi passwords
  const char* menu[] = {"wifi", "exit"};
  wm.setMenu(menu, 2);
  wm.autoConnect(kApName);
  last_attempt = millis();
  return settings;
}

void net_poll() {
  check_reset_button();
  wm.process();
  if (restart_when_connected && net_connected() && !net_portal_open()) {
    delay(200);
    ESP.restart();
  }
  switch (net_step(net_connected(), net_portal_open(), wm.getWiFiIsSaved(),
                   millis() - last_attempt)) {
    case NetAction::Retry:
      last_attempt = millis();
      WiFi.mode(WIFI_STA);
      WiFi.begin();
      break;
    case NetAction::OpenPortal:
      open_portal();
      break;
    case NetAction::None:
      break;
  }
}

bool net_connected() {
#ifdef OTA_TEST_NO_WIFI
  return false;  // build flag for the rollback check
#else
  return WiFi.status() == WL_CONNECTED;
#endif
}
bool net_portal_open() { return wm.getConfigPortalActive(); }
