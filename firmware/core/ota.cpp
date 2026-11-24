#include "ota.hpp"

#include <Arduino.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <esp_ota_ops.h>

#include "ota_public_key.h"
#include "ota_trial.hpp"

// Keep the new image on trial until ota_poll accepts it; the core would otherwise accept at boot.
// The hook is declared in a C file, so it needs C linkage or the override silently does nothing.
extern "C" bool verifyRollbackLater() { return true; }

namespace {
UpdaterECDSAVerifier verifier(OTA_PUBLIC_KEY, sizeof(OTA_PUBLIC_KEY), HASH_SHA256);
Settings settings;
void (*progress_cb)(int) = nullptr;
bool started = false;
bool on_trial = false;
uint32_t trial_started = 0;

void start_listener() {
  started = true;
  ArduinoOTA.setHostname(settings.name.c_str());
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.setSignature(&verifier);
  ArduinoOTA.onProgress([](unsigned done, unsigned total) {
    static int last = -1;
    int pct = total ? (int)((uint64_t)done * 100 / total) : 0;
    if (pct / 5 == last / 5 && last >= 0 && pct != 100) return;
    last = pct;
    if (progress_cb) progress_cb(pct);
  });
  ArduinoOTA.onError([](ota_error_t e) {
    Serial.printf("OTA rejected: error %u, %s\n", (unsigned)e, Update.errorString());
    if (progress_cb) progress_cb(-1);
  });
  ArduinoOTA.begin();
  Serial.println("OTA listening");
}
}  // namespace

void ota_begin(const Settings& s, void (*on_progress)(int)) {
  settings = s;
  progress_cb = on_progress;
  esp_ota_img_states_t state;
  on_trial = esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
             state == ESP_OTA_IMG_PENDING_VERIFY;
  trial_started = millis();
  Serial.printf("slot=%s trial=%d\n", esp_ota_get_running_partition()->label, on_trial);
}

void ota_poll(bool feed_configured, bool feed_ok) {
  if (!started && net_connected()) start_listener();
  if (started) ArduinoOTA.handle();
  if (!on_trial) return;
  switch (ota_trial(trial_started, millis(), net_connected(), feed_configured, feed_ok)) {
    case Trial::Accept:
      on_trial = false;
      esp_ota_mark_app_valid_cancel_rollback();
      Serial.println("OTA trial accepted");
      break;
    case Trial::Reject:
      Serial.println("OTA trial rejected, rolling back");
      Serial.flush();
      esp_ota_mark_app_invalid_rollback_and_reboot();
      break;
    case Trial::Waiting:
      break;
  }
}

bool ota_on_trial() { return on_trial; }
