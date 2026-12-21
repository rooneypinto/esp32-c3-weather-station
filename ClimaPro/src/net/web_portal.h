#pragma once

#include <Arduino.h>
#include <DNSServer.h>
#include <WebServer.h>
#include "../config/app_config.h"

struct PortalCallbacks {
  void (*onSettingsChanged)(bool locationChanged) = nullptr;
  // action: 0=next, 1=prev, 2=setPage, 3=togglePause, 4=setBright, 5=setLang, 6=setUnits
  void (*onPageAction)(int action, int value) = nullptr;
};

class WebPortal {
public:
  AppConfig cfg;
  bool apMode = false;

  void loadConfig();
  void saveConfig();

  bool connectSavedWiFi(void (*onStatus)(const char *, const char *) = nullptr);
  void startWebServer(const PortalCallbacks &cbs);
  void startSetupAP(const PortalCallbacks &cbs);
  void handleClient();

private:
  WebServer _server{80};
  DNSServer _dns;
  PortalCallbacks _cbs;

  bool tryConnectSlot(int slot, void (*onStatus)(const char *, const char *));
  void setupRoutes();
  void sendMainPage();
  static String htmlEscape(const String &s);
};
