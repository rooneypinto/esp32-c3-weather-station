#pragma once

#include "../config/app_config.h"
#include "../domain/weather_models.h"

namespace api_client {

// Fetches Weather (Open-Meteo), Air Quality & Pollen (Open-Meteo), and Earthquakes (USGS).
// Returns true if at least weather data was successfully updated.
bool fetchAll(const AppConfig &cfg, WeatherData &weather, AirData &air, QuakeData &quake);

}  // namespace api_client
