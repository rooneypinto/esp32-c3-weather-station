#include "api_client.h"
#include "../domain/text_utils.h"
#include "../domain/hazard_engine.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

// Optional: Define CLIMAPRO_USE_CERT_BUNDLE to verify TLS certificates against the
// built-in ESP-IDF Mozilla CA bundle (requires ESP32 Arduino Core 3.x).
#ifdef CLIMAPRO_USE_CERT_BUNDLE
#include <esp_crt_bundle.h>
#endif

namespace {

constexpr uint16_t HTTP_TIMEOUT_MS = 10000;

bool fetchJsonFiltered(const String &url, JsonDocument &doc, const JsonDocument &filter) {
  WiFiClientSecure client;
#ifdef CLIMAPRO_USE_CERT_BUNDLE
  client.setCACertBundle(esp_crt_bundle_attach);
#else
  client.setInsecure();
#endif

  HTTPClient http;
  http.setTimeout(HTTP_TIMEOUT_MS);
  http.useHTTP10(true);  // Disables chunked encoding so deserializeJson streams cleanly
  if (!http.begin(client, url)) {
    return false;
  }

  int code = http.GET();
  if (code == HTTP_CODE_OK) {
    DeserializationError err = deserializeJson(
        doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();
    if (err) {
      Serial.printf("JSON parse error (%s): %s\n", url.c_str(), err.c_str());
      return false;
    }
    return true;
  }

  Serial.printf("HTTP %d for %s\n", code, url.c_str());
  http.end();
  return false;
}

bool fetchWeather(const AppConfig &cfg, const String &coords, WeatherData &weather) {
  String url = "https://api.open-meteo.com/v1/forecast" + coords +
               "&current=temperature_2m,relative_humidity_2m,apparent_temperature,"
               "is_day,precipitation,weather_code,wind_speed_10m,wind_gusts_10m,surface_pressure"
               "&hourly=temperature_2m,precipitation_probability"
               "&daily=weather_code,temperature_2m_max,temperature_2m_min,"
               "precipitation_probability_max,sunrise,sunset"
               "&timezone=auto&forecast_days=4&forecast_hours=12";

  JsonDocument filter;
  filter["utc_offset_seconds"] = true;
  filter["current"] = true;
  filter["hourly"]["time"] = true;
  filter["hourly"]["temperature_2m"] = true;
  filter["hourly"]["precipitation_probability"] = true;
  filter["daily"]["weather_code"] = true;
  filter["daily"]["temperature_2m_max"] = true;
  filter["daily"]["temperature_2m_min"] = true;
  filter["daily"]["precipitation_probability_max"] = true;
  filter["daily"]["sunrise"] = true;
  filter["daily"]["sunset"] = true;

  JsonDocument doc;
  if (!fetchJsonFiltered(url, doc, filter) || !doc["current"].is<JsonObject>()) {
    return false;
  }

  if (doc["utc_offset_seconds"].is<int32_t>()) {
    weather.utcOffsetSec = doc["utc_offset_seconds"].as<int32_t>();
    weather.hasUtcOffset = true;
  }

  JsonObject cur = doc["current"];
  weather.temp          = cur["temperature_2m"].as<float>();
  weather.feelsLike     = cur["apparent_temperature"].as<float>();
  weather.humidity      = cur["relative_humidity_2m"].as<int>();
  weather.windSpeed     = cur["wind_speed_10m"].as<float>();
  weather.windGusts     = cur["wind_gusts_10m"].as<float>();
  weather.precipitation = cur["precipitation"].as<float>();
  weather.pressure      = cur["surface_pressure"].as<float>();
  weather.weatherCode   = cur["weather_code"].as<int>();
  weather.isDay         = cur["is_day"].as<int>() == 1;

  if (doc["hourly"].is<JsonObject>()) {
    JsonObject hr = doc["hourly"];
    for (int i = 0; i < 12; i++) {
      weather.hourTemp[i] = hr["temperature_2m"][i].as<float>();
      weather.hourRain[i] = hr["precipitation_probability"][i].as<int>();
      const char *ts = hr["time"][i] | "";
      weather.hourLabel[i] = (strlen(ts) >= 13) ? ((ts[11] - '0') * 10 + (ts[12] - '0')) : i;
    }
    weather.hourlyValid = true;
  }

  if (doc["daily"].is<JsonObject>()) {
    JsonObject d = doc["daily"];
    weather.tempMax  = d["temperature_2m_max"][0].as<float>();
    weather.tempMin  = d["temperature_2m_min"][0].as<float>();
    weather.rainProb = d["precipitation_probability_max"][0].as<int>();

    const char *sr = d["sunrise"][0] | "";
    const char *ss = d["sunset"][0]  | "";
    if (strlen(sr) >= 16) {
      memcpy(weather.sunrise, sr + 11, 5);
      weather.sunrise[5] = '\0';
      weather.sunriseMin = text_utils::parseIsoMinutes(sr);
    }
    if (strlen(ss) >= 16) {
      memcpy(weather.sunset, ss + 11, 5);
      weather.sunset[5] = '\0';
      weather.sunsetMin = text_utils::parseIsoMinutes(ss);
    }

    for (int i = 0; i < 3; i++) {
      weather.nextDays[i].weatherCode = d["weather_code"][i + 1].as<int>();
      weather.nextDays[i].tempMax     = d["temperature_2m_max"][i + 1].as<float>();
      weather.nextDays[i].tempMin     = d["temperature_2m_min"][i + 1].as<float>();
      weather.nextDays[i].rainProb    = d["precipitation_probability_max"][i + 1].as<int>();
    }
  }

  weather.valid = true;
  Serial.printf("Weather OK (%s): %.1fC, Gusts %.0fkm/h, FireRisk=%d, UTC%+d\n",
                cfg.cityName.c_str(), weather.temp, weather.windGusts,
                hazard::computeFireRisk(weather), (int)(weather.utcOffsetSec / 3600));
  return true;
}

void fetchAirQuality(const String &coords, AirData &air) {
  String url = "https://air-quality-api.open-meteo.com/v1/air-quality" + coords +
               "&current=european_aqi,pm2_5,uv_index,alder_pollen,birch_pollen,"
               "grass_pollen,mugwort_pollen,ragweed_pollen&timezone=auto";

  JsonDocument filter;
  filter["current"] = true;

  JsonDocument doc;
  if (!fetchJsonFiltered(url, doc, filter) || !doc["current"].is<JsonObject>()) {
    return;
  }

  JsonObject cur  = doc["current"];
  air.eaqi        = cur["european_aqi"].as<int>();
  air.pm25        = cur["pm2_5"].as<float>();
  air.uvIndex     = cur["uv_index"].as<float>();
  air.grassPollen = cur["grass_pollen"].as<float>();
  air.birchPollen = cur["birch_pollen"].as<float>();
  air.alderPollen = cur["alder_pollen"].as<float>();
  float mugwort   = cur["mugwort_pollen"].as<float>();
  float ragweed   = cur["ragweed_pollen"].as<float>();
  air.totalPollen = air.grassPollen + air.birchPollen + air.alderPollen + mugwort + ragweed;
  air.valid = true;

  Serial.printf("Air OK: EAQI=%d, PM2.5=%.1f, UV=%.1f, Pollen=%.1f\n",
                air.eaqi, air.pm25, air.uvIndex, air.totalPollen);
}

void fetchEarthquakes(const AppConfig &cfg, QuakeData &quake) {
  String url = "https://earthquake.usgs.gov/fdsnws/event/1/query?format=geojson&latitude=" +
               String(cfg.lat, 3) + "&longitude=" + String(cfg.lon, 3) +
               "&maxradiuskm=500&minmagnitude=2.5&limit=1";

  JsonDocument filter;
  filter["features"][0]["properties"]["mag"]   = true;
  filter["features"][0]["properties"]["time"]  = true;
  filter["features"][0]["properties"]["place"] = true;

  JsonDocument doc;
  if (!fetchJsonFiltered(url, doc, filter) || !doc["features"].is<JsonArray>()) {
    return;
  }

  JsonArray feats = doc["features"].as<JsonArray>();
  quake.checked = true;
  if (feats.size() > 0) {
    JsonObject props = feats[0]["properties"];
    quake.hasEvent = true;
    quake.mag      = props["mag"].as<float>();
    quake.timeMs   = props["time"].as<int64_t>();
    const char *pl = props["place"] | "";
    strncpy(quake.place, pl, sizeof(quake.place) - 1);
    quake.place[sizeof(quake.place) - 1] = '\0';
    Serial.printf("USGS OK: M%.1f (%s)\n", quake.mag, quake.place);
  } else {
    quake.hasEvent = false;
    quake.place[0] = '\0';
    Serial.println("USGS OK: no events (500km)");
  }
}

}  // namespace

namespace api_client {

bool fetchAll(const AppConfig &cfg, WeatherData &weather, AirData &air, QuakeData &quake) {
  if (WiFi.status() != WL_CONNECTED) return false;

  String coords = "?latitude=" + String(cfg.lat, 4) + "&longitude=" + String(cfg.lon, 4);
  bool weatherOk = fetchWeather(cfg, coords, weather);
  fetchAirQuality(coords, air);
  fetchEarthquakes(cfg, quake);
  return weatherOk;
}

}  // namespace api_client
