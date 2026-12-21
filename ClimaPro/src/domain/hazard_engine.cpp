#include "hazard_engine.h"
#include "i18n.h"

namespace {

template <typename T>
inline T clampVal(T v, T lo, T hi) {
  return (v < lo) ? lo : ((v > hi) ? hi : v);
}

constexpr time_t MIN_VALID_EPOCH = 1700000000L;  // Nov 2023

}  // namespace

namespace hazard {

uint16_t aqiColor(int eaqi) {
  if (eaqi <= 20)  return rgb565(64, 208, 124);
  if (eaqi <= 40)  return rgb565(168, 218, 72);
  if (eaqi <= 60)  return rgb565(245, 200, 64);
  if (eaqi <= 80)  return rgb565(245, 132, 56);
  if (eaqi <= 100) return rgb565(234, 76, 88);
  return rgb565(182, 85, 214);
}

uint16_t pollenColor(float grains) {
  if (grains < 10.0f)  return rgb565(64, 208, 124);
  if (grains < 50.0f)  return rgb565(245, 200, 64);
  if (grains < 150.0f) return rgb565(245, 132, 56);
  return rgb565(234, 76, 88);
}

uint16_t uvColor(float uv) {
  if (uv < 3.0f) return rgb565(64, 208, 124);
  if (uv < 6.0f) return rgb565(245, 200, 64);
  if (uv < 8.0f) return rgb565(245, 132, 56);
  return rgb565(234, 76, 88);
}

uint16_t riskLevelColor(int score) {
  if (score < 25) return rgb565(64, 208, 124);
  if (score < 55) return rgb565(245, 200, 64);
  if (score < 80) return rgb565(245, 132, 56);
  return rgb565(234, 76, 88);
}

int computeFireRisk(const WeatherData &weather) {
  if (!weather.valid) return 0;
  if (weather.precipitation > 0.2f || weather.humidity >= 80 || weather.temp < 10.0f) {
    return clampVal((int)(weather.temp * 0.8f), 2, 18);
  }
  float score = 0.0f;
  score += clampVal((weather.temp - 10.0f) * 2.2f, 0.0f, 45.0f);
  score += clampVal((75.0f - (float)weather.humidity) * 0.9f, 0.0f, 40.0f);
  score += clampVal(weather.windGusts * 0.45f, 0.0f, 25.0f);
  if (weather.rainProb > 50) score *= 0.5f;
  return clampVal((int)score, 0, 100);
}

bool isRecentQuake(const QuakeData &quake, time_t nowSec, int maxHours) {
  if (!quake.hasEvent || nowSec < MIN_VALID_EPOCH || maxHours <= 0) return false;
  int64_t ageHours = ((int64_t)nowSec - (quake.timeMs / 1000LL)) / 3600LL;
  return ageHours >= 0 && ageHours <= maxHours;
}

const char *getExtremeWeatherLabel(const WeatherData &weather, bool langEn, uint16_t &col) {
  if (!weather.valid) {
    col = rgb565(142, 166, 200);
    return "--";
  }
  if (weather.weatherCode >= 95) {
    col = rgb565(234, 76, 88);
    return i18n::tr(langEn, "Tempestade", "Storm");
  }
  if (weather.windGusts >= 60.0f || weather.windSpeed >= 45.0f) {
    col = rgb565(245, 132, 56);
    return i18n::tr(langEn, "Vento Intenso", "High Wind");
  }
  if (weather.feelsLike >= 37.0f || weather.temp >= 36.0f) {
    col = rgb565(234, 76, 88);
    return i18n::tr(langEn, "Calor Extremo", "Extreme Heat");
  }
  if (weather.temp >= 31.0f) {
    col = rgb565(245, 168, 56);
    return i18n::tr(langEn, "Calor Intenso", "High Heat");
  }
  if (weather.temp <= -5.0f || weather.feelsLike <= -8.0f) {
    col = rgb565(72, 186, 242);
    return i18n::tr(langEn, "Frio Extremo", "Extreme Cold");
  }
  if (weather.temp <= 0.5f) {
    col = rgb565(96, 198, 246);
    return i18n::tr(langEn, "Risco Geada", "Frost Risk");
  }
  if (weather.precipitation >= 5.0f || (weather.rainProb >= 85 && weather.weatherCode >= 61)) {
    col = rgb565(78, 174, 246);
    return i18n::tr(langEn, "Chuva Intensa", "Heavy Rain");
  }
  col = rgb565(64, 208, 124);
  return i18n::tr(langEn, "Normal", "Normal");
}

const char *getActiveAlert(const WeatherData &weather, const AirData &air,
                           const QuakeData &quake, time_t nowSec,
                           bool langEn, uint16_t &alertCol) {
  if (!weather.valid) return nullptr;
  if (quake.hasEvent && quake.mag >= 3.5f && isRecentQuake(quake, nowSec, 48)) {
    alertCol = rgb565(234, 76, 88);
    return i18n::tr(langEn, "ALERTA SÍSMICO", "QUAKE ALERT");
  }
  if (weather.weatherCode >= 95) {
    alertCol = rgb565(234, 76, 88);
    return i18n::tr(langEn, "TEMPESTADE", "STORM ALERT");
  }
  if (computeFireRisk(weather) >= 60) {
    alertCol = rgb565(245, 124, 48);
    return i18n::tr(langEn, "RISCO INCÊNDIO", "FIRE RISK");
  }
  if (weather.temp >= 35.0f) {
    alertCol = rgb565(234, 76, 88);
    return i18n::tr(langEn, "CALOR EXTREMO", "EXTREME HEAT");
  }
  if (weather.temp <= 0.5f) {
    alertCol = rgb565(72, 186, 238);
    return i18n::tr(langEn, "ALERTA GEADA", "FROST ALERT");
  }
  if (weather.windGusts >= 55.0f) {
    alertCol = rgb565(245, 148, 52);
    return i18n::tr(langEn, "VENTO FORTE", "HIGH WIND");
  }
  if (air.valid && air.eaqi > 60) {
    alertCol = rgb565(234, 76, 88);
    return i18n::tr(langEn, "AR RUIM (EAQI)", "POOR AIR");
  }
  if (air.valid && air.totalPollen >= 50.0f) {
    alertCol = rgb565(245, 148, 52);
    return i18n::tr(langEn, "PÓLEN ALTO", "HIGH POLLEN");
  }
  if (air.valid && air.uvIndex >= 7.0f) {
    alertCol = rgb565(245, 148, 52);
    return i18n::tr(langEn, "UV ALTO", "HIGH UV");
  }
  if (weather.rainProb >= 85 && weather.weatherCode >= 61) {
    alertCol = rgb565(66, 152, 232);
    return i18n::tr(langEn, "CHUVA FORTE", "HEAVY RAIN");
  }
  return nullptr;
}

}  // namespace hazard
