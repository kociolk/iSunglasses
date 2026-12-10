#include <Arduino.h>
#include <WiFi.h>
#include "config.h"
#include "lens_driver.h"
#include "web_server.h"

namespace {

LensDriver lensDriver;
SunglassesWebServer webServer(lensDriver);

void updateStatusLed() {
  static uint32_t lastToggleMs = 0;
  static bool ledState = false;

  const LensStatus st = lensDriver.getStatus();
  uint32_t intervalMs = 1500;
  if (st.watchdogTripped || st.timedOut) {
    intervalMs = 200; // Fast blink on safety shutoff
  } else if (st.outputActive) {
    intervalMs = 500; // Medium blink when LCD lenses are driven
  }

  const uint32_t now = millis();
  if ((now - lastToggleMs) >= intervalMs) {
    lastToggleMs = now;
    ledState = !ledState;
    digitalWrite(PIN_STATUS_LED, ledState ? HIGH : LOW);
  }
}

} // namespace

void setup() {
  Serial.begin(115200);
  pinMode(PIN_STATUS_LED, OUTPUT);
  digitalWrite(PIN_STATUS_LED, LOW);

  if (!lensDriver.begin()) {
    Serial.println("ERR: LensDriver init failed, forcing 0V!");
    lensDriver.emergencyStop();
  } else {
    Serial.println("LensDriver ready (AC zero-DC protection active).");
  }

  if (!webServer.begin()) {
    Serial.println("ERR: WiFi AP start failed!");
  } else {
    Serial.print("WiFi AP ready: ");
    Serial.print(AP_SSID);
    Serial.print(" @ http://");
    Serial.println(WiFi.softAPIP());
  }
}

void loop() {
  webServer.handleClient();
  lensDriver.checkSafety();
  updateStatusLed();
}
