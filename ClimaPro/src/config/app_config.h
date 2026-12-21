#pragma once

#include <Arduino.h>

constexpr int MAX_WIFI_SLOTS = 4;

struct AppConfig {
  String wifiSsid[MAX_WIFI_SLOTS];
  String wifiPass[MAX_WIFI_SLOTS];
  String cityName = "London";
  float lat = 51.5074f;
  float lon = -0.1278f;
  String tzInfo = "";          // Empty = auto-sync UTC offset from Open-Meteo; or custom POSIX TZ
  bool langEn = true;          // true = English (default), false = Portuguese
  bool useImperial = false;    // false = °C & km/h, true = °F & mph
  uint8_t brightnessMode = 0;  // 0=Auto, 1=15%, 2=35%, 3=65%, 4=90%
  uint16_t rotateSec = 8;
  bool paused = false;
};

namespace config_store {

void load(AppConfig &cfg);
void save(const AppConfig &cfg);

}  // namespace config_store
