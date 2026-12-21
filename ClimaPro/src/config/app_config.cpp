#include "app_config.h"
#include <Preferences.h>

#if __has_include("../../secrets.h")
  #include "../../secrets.h"
#elif __has_include("../../../secrets.h")
  #include "../../../secrets.h"
#endif

#ifndef DEFAULT_WIFI_SSID
  #define DEFAULT_WIFI_SSID ""
#endif
#ifndef DEFAULT_WIFI_PASS
  #define DEFAULT_WIFI_PASS ""
#endif

namespace config_store {

void load(AppConfig &cfg) {
  Preferences p;
  p.begin("climapro", true);
  bool initialized = p.getBool("init", false);
  if (!initialized) {
    p.end();
    String defSsid = DEFAULT_WIFI_SSID;
    String defPass = DEFAULT_WIFI_PASS;
    if (defSsid.length() > 0 &&
        defSsid != "YOUR_WIFI_SSID" &&
        defSsid != "INSIRA_SEU_WIFI_AQUI") {
      cfg.wifiSsid[0] = defSsid;
      cfg.wifiPass[0] = defPass;
    }
    save(cfg);
    return;
  }

  for (int i = 0; i < MAX_WIFI_SLOTS; i++) {
    cfg.wifiSsid[i] = p.getString(("s" + String(i)).c_str(), "");
    cfg.wifiPass[i] = p.getString(("p" + String(i)).c_str(), "");
  }
  cfg.cityName       = p.getString("city", "London");
  cfg.lat            = p.getFloat("lat", 51.5074f);
  cfg.lon            = p.getFloat("lon", -0.1278f);
  cfg.tzInfo         = p.getString("tz", "");
  if (p.isKey("lang")) {
    cfg.lang = p.getUChar("lang", 0);
  } else {
    cfg.lang = p.getBool("langEn", true) ? 0 : 1;
  }
  if (cfg.lang >= 6) cfg.lang = 0;
  cfg.useImperial    = p.getBool("imperial", false);
  cfg.brightnessMode = p.getUChar("bmode", 0);
  cfg.rotateSec      = p.getUShort("rot", 8);
  cfg.paused         = p.getBool("pause", false);
  p.end();
}

void save(const AppConfig &cfg) {
  Preferences p;
  p.begin("climapro", false);
  p.putBool("init", true);
  for (int i = 0; i < MAX_WIFI_SLOTS; i++) {
    p.putString(("s" + String(i)).c_str(), cfg.wifiSsid[i]);
    p.putString(("p" + String(i)).c_str(), cfg.wifiPass[i]);
  }
  p.putString("city", cfg.cityName);
  p.putFloat("lat", cfg.lat);
  p.putFloat("lon", cfg.lon);
  p.putString("tz", cfg.tzInfo);
  p.putUChar("lang", cfg.lang);
  p.putBool("imperial", cfg.useImperial);
  p.putUChar("bmode", cfg.brightnessMode);
  p.putUShort("rot", cfg.rotateSec);
  p.putBool("pause", cfg.paused);
  p.end();
}

}  // namespace config_store
