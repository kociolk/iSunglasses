#include "web_server.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include "config.h"
#include "web_ui.h"

namespace {

int32_t parseIntArg(WebServer &server, const char *name, int32_t fallback = -1) {
  if (!server.hasArg(name)) {
    return fallback;
  }
  const String val = server.arg(name);
  if (val.length() == 0) {
    return fallback;
  }
  return val.toInt();
}

} // namespace

SunglassesWebServer::SunglassesWebServer(LensDriver &driver)
    : _driver(driver), _server(80) {}

bool SunglassesWebServer::begin() {
  WiFi.mode(WIFI_AP);
  const IPAddress localIp(192, 168, 4, 1);
  const IPAddress gateway(192, 168, 4, 1);
  const IPAddress subnet(255, 255, 255, 0);
  WiFi.softAPConfig(localIp, gateway, subnet);

  const bool apOk = WiFi.softAP(AP_SSID, AP_PASS, AP_CHANNEL, 0, AP_MAX_CONN);
  if (!apOk) {
    return false;
  }

  MDNS.begin(MDNS_HOST);

  _server.on("/", HTTP_GET, [this]() { handleRoot(); });
  _server.on("/api/state", HTTP_GET, [this]() { handleGetState(); });
  _server.on("/api/control", HTTP_POST, [this]() { handlePostControl(); });
  _server.onNotFound([this]() { handleRoot(); });

  _server.begin();
  return true;
}

void SunglassesWebServer::handleClient() {
  _server.handleClient();
}

void SunglassesWebServer::handleRoot() {
  _server.sendHeader("Cache-Control", "no-store");
  _server.send_P(200, "text/html; charset=utf-8", WEB_UI_HTML);
}

void SunglassesWebServer::handleGetState() {
  _server.sendHeader("Cache-Control", "no-store");
  _server.send(200, "application/json", buildStateJson());
}

void SunglassesWebServer::handlePostControl() {
  if (_server.hasArg("stop") && _server.arg("stop") == "1") {
    _driver.emergencyStop();
  } else {
    const int32_t tint = parseIntArg(_server, "tint", -1);
    const int32_t enabled = parseIntArg(_server, "enabled", -1);
    const int32_t pwmFreq = parseIntArg(_server, "pwmFreq", -1);
    const int32_t acFreq = parseIntArg(_server, "acFreq", -1);
    const int32_t driveMode = parseIntArg(_server, "driveMode", -1);
    const int32_t maxDuty = parseIntArg(_server, "maxDuty", -1);
    const int32_t timeoutMin = parseIntArg(_server, "timeoutMin", -1);

    _driver.applyPartialConfig(
        static_cast<int>(tint),
        static_cast<int>(enabled),
        pwmFreq,
        acFreq,
        static_cast<int>(driveMode),
        static_cast<int>(maxDuty),
        static_cast<int>(timeoutMin));
  }

  _server.sendHeader("Cache-Control", "no-store");
  _server.send(200, "application/json", buildStateJson());
}

String SunglassesWebServer::buildStateJson() const {
  const LensStatus st = _driver.getStatus();
  char buf[280];
  snprintf(buf, sizeof(buf),
           "{\"enabled\":%s,\"tint\":%u,\"effDuty\":%u,\"rampedTint\":%u,"
           "\"pwmFreq\":%lu,\"acFreq\":%u,\"driveMode\":%u,\"maxDuty\":%u,"
           "\"timeoutMin\":%u,\"remSec\":%lu,\"active\":%s,\"timedOut\":%s,"
           "\"watchdog\":%s,\"cycles\":%lu}",
           st.config.enabled ? "true" : "false",
           st.config.tintPct,
           st.effectiveDutyPct,
           st.rampedTintPct,
           static_cast<unsigned long>(st.config.pwmFreqHz),
           st.config.acFreqHz,
           static_cast<unsigned>(st.config.driveMode),
           st.config.maxDutyPct,
           st.config.timeoutMin,
           static_cast<unsigned long>(st.remainingSec),
           st.outputActive ? "true" : "false",
           st.timedOut ? "true" : "false",
           st.watchdogTripped ? "true" : "false",
           static_cast<unsigned long>(st.cycleCount));
  return String(buf);
}
