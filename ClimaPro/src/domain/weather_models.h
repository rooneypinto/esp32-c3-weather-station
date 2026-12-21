#pragma once

#include <stdint.h>

#ifdef ARDUINO
#include <Arduino.h>
#endif

struct DayForecast {
  int weatherCode = 0;
  float tempMax = 0.0f;
  float tempMin = 0.0f;
  int rainProb = 0;
};

struct WeatherData {
  bool valid = false;
  float temp = 0.0f;
  float feelsLike = 0.0f;
  float tempMax = 0.0f;
  float tempMin = 0.0f;
  int humidity = 0;
  int rainProb = 0;
  float windSpeed = 0.0f;
  float windGusts = 0.0f;
  float precipitation = 0.0f;
  float pressure = 0.0f;
  int weatherCode = 0;
  bool isDay = true;
  int32_t utcOffsetSec = 0;
  bool hasUtcOffset = false;
  char sunrise[6] = "07:00";
  char sunset[6] = "18:00";
  int sunriseMin = 420;
  int sunsetMin = 1080;
  float hourTemp[12] = {0};
  int hourRain[12] = {0};
  int hourLabel[12] = {0};
  bool hourlyValid = false;
  DayForecast nextDays[3];
};

struct AirData {
  bool valid = false;
  int eaqi = 0;
  float pm25 = 0.0f;
  float uvIndex = 0.0f;
  float grassPollen = 0.0f;
  float birchPollen = 0.0f;
  float alderPollen = 0.0f;
  float totalPollen = 0.0f;
};

struct QuakeData {
  bool checked = false;
  bool hasEvent = false;
  float mag = 0.0f;
  int64_t timeMs = 0;
  char place[64] = "";
};

struct Theme {
  uint16_t bgTop;
  uint16_t bgBot;
  uint16_t cardBg;
  uint16_t cardBorder;
  uint16_t text;
  uint16_t muted;
  uint16_t accent;
};

static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

static inline float convertTemp(float celsius, bool useImperial) {
  return useImperial ? (celsius * 9.0f / 5.0f + 32.0f) : celsius;
}

static inline float convertWind(float kmh, bool useImperial) {
  return useImperial ? (kmh * 0.621371f) : kmh;
}

static inline const char *windUnit(bool useImperial) {
  return useImperial ? "mph" : "km/h";
}
