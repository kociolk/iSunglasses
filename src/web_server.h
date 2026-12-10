#pragma once

#include <Arduino.h>
#include <WebServer.h>
#include "lens_driver.h"

class SunglassesWebServer {
public:
  explicit SunglassesWebServer(LensDriver &driver);

  bool begin();
  void handleClient();

private:
  void handleRoot();
  void handleGetState();
  void handlePostControl();
  String buildStateJson() const;

  LensDriver &_driver;
  WebServer _server;
};
