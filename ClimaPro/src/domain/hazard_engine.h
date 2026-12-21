#pragma once

#include <stdint.h>
#include <time.h>
#include "weather_models.h"

namespace hazard {

uint16_t aqiColor(int eaqi);
uint16_t pollenColor(float grains);
uint16_t uvColor(float uv);
uint16_t riskLevelColor(int score);

int computeFireRisk(const WeatherData &weather);
bool isRecentQuake(const QuakeData &quake, time_t nowSec, int maxHours);

const char *getExtremeWeatherLabel(const WeatherData &weather, uint8_t lang, uint16_t &col);
const char *getActiveAlert(const WeatherData &weather, const AirData &air,
                           const QuakeData &quake, time_t nowSec,
                           uint8_t lang, uint16_t &alertCol);

}  // namespace hazard
