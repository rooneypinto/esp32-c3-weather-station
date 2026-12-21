#pragma once

#include <Arduino_GFX_Library.h>
#include <time.h>
#include "../config/app_config.h"
#include "../domain/weather_models.h"

namespace ui_screens {

constexpr int TOTAL_PAGES = 6;

void drawPage(Arduino_GFX *gfx, int page, const struct tm *t, bool timeValid,
              const AppConfig &cfg, const WeatherData &weather,
              const AirData &air, const QuakeData &quake, bool wifiConnected);

void drawSplash(Arduino_GFX *gfx, const AppConfig &cfg, const WeatherData &weather,
                const char *line1, const char *line2);

void drawSetupAPScreen(Arduino_GFX *gfx, const AppConfig &cfg, const WeatherData &weather);

void drawToast(Arduino_GFX *gfx, const WeatherData &weather, const char *msg);

}  // namespace ui_screens
