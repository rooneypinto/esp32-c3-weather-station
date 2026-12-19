#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include <U8g2lib.h>
#include "ESP32_C3_LCD_1in47.h"
#include "config_portal.h"

// ============================================================
// 1. CONSTANTES E ESTRUTURAS
// ============================================================
constexpr int TOTAL_PAGES               = 6;
constexpr unsigned long DATA_REFRESH_MS = 900000UL; // 15 min
constexpr unsigned long DATA_RETRY_MS   = 30000UL;  // 30s se falhar
constexpr uint8_t BRIGHTNESS_DAY        = 65;
constexpr uint8_t BRIGHTNESS_NIGHT      = 30;

ESP32_C3_LCD_1in47 lcd;
Arduino_GFX *gfx = nullptr;
ConfigPortal portal;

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
  String sunrise = "07:00";
  String sunset  = "18:00";
  int sunriseMin = 420;
  int sunsetMin  = 1080;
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
  String place = "";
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

WeatherData weather;
AirData air;
QuakeData quake;

int currentPage = 0; // 0=Clima, 1=12h, 2=Sol/Atmos, 3=Riscos, 4=Ar/Polen, 5=3 Dias
int lastDrawnMinute = -1;
uint8_t currentBrightness = 0;
unsigned long lastDataUpdate = 0;
unsigned long lastPageSwitch = 0;
bool needsFullRedraw = true;
bool pendingDataRefresh = false;

bool bootWasPressed = false;
unsigned long bootPressStart = 0;
bool bootLongHandled = false;

// ============================================================
// 2. CORES, TEMA E BRILHO
// ============================================================
static inline const char* tr(const char* pt, const char* en) {
  return portal.cfg.langEn ? en : pt;
}

static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

uint16_t blend565(uint16_t c1, uint16_t c2, uint8_t t) {
  uint8_t r1 = ((c1 >> 11) & 0x1F) << 3;
  uint8_t g1 = ((c1 >> 5) & 0x3F) << 2;
  uint8_t b1 = (c1 & 0x1F) << 3;
  uint8_t r2 = ((c2 >> 11) & 0x1F) << 3;
  uint8_t g2 = ((c2 >> 5) & 0x3F) << 2;
  uint8_t b2 = (c2 & 0x1F) << 3;
  uint8_t r = r1 + (((int)r2 - r1) * t) / 255;
  uint8_t g = g1 + (((int)g2 - g1) * t) / 255;
  uint8_t b = b1 + (((int)b2 - b1) * t) / 255;
  return rgb565(r, g, b);
}

Theme getTheme() {
  if (!weather.isDay) {
    return {
      rgb565(8, 14, 34), rgb565(20, 34, 62), rgb565(16, 28, 52),
      rgb565(46, 68, 106), rgb565(206, 218, 234), rgb565(142, 166, 200), rgb565(92, 186, 242)
    };
  }
  if (weather.weatherCode <= 1) {
    return {
      rgb565(20, 86, 156), rgb565(48, 134, 192), rgb565(22, 76, 136),
      rgb565(82, 158, 212), rgb565(234, 240, 246), rgb565(192, 222, 244), rgb565(245, 206, 88)
    };
  }
  if (weather.weatherCode <= 48) {
    return {
      rgb565(38, 54, 72), rgb565(68, 92, 116), rgb565(34, 50, 68),
      rgb565(96, 120, 146), rgb565(228, 236, 244), rgb565(182, 200, 218), rgb565(122, 198, 244)
    };
  }
  return {
    rgb565(18, 28, 46), rgb565(36, 56, 82), rgb565(24, 38, 60),
    rgb565(64, 92, 124), rgb565(220, 230, 240), rgb565(162, 186, 210), rgb565(88, 188, 242)
  };
}

void applyBrightness(const struct tm *t = nullptr) {
  static const uint8_t fixedLevels[5] = {0, 15, 35, 65, 90};
  uint8_t target = BRIGHTNESS_NIGHT;
  if (portal.cfg.brightnessMode == 0) {
    bool nightMode = !weather.isDay;
    if (t != nullptr) {
      nightMode = (t->tm_hour >= 21 || t->tm_hour < 7 || !weather.isDay);
    }
    target = nightMode ? BRIGHTNESS_NIGHT : BRIGHTNESS_DAY;
  } else {
    target = fixedLevels[constrain(portal.cfg.brightnessMode, 1, 4)];
  }
  if (target != currentBrightness) {
    lcd.setBacklight(target);
    currentBrightness = target;
  }
}

void drawSkyGradient(const Theme &th) {
  for (int y = 0; y < 320; y++) {
    uint8_t t = (uint8_t)((y * 255) / 319);
    gfx->drawFastHLine(0, y, 180, blend565(th.bgTop, th.bgBot, t));
  }
}

void drawGlassCard(int16_t x, int16_t y, int16_t w, int16_t h, const Theme &th) {
  gfx->fillRoundRect(x, y, w, h, 11, th.cardBg);
  gfx->drawRoundRect(x, y, w, h, 11, th.cardBorder);
}

void drawCenteredText(const char* text, int16_t cx, int16_t baselineY, uint16_t color) {
  int16_t x1, y1;
  uint16_t w, h;
  gfx->getTextBounds(text, 0, baselineY, &x1, &y1, &w, &h);
  gfx->setTextColor(color);
  gfx->setCursor(cx - (int16_t)(w / 2), baselineY);
  gfx->print(text);
}

void drawRightText(const char* text, int16_t rightX, int16_t baselineY, uint16_t color) {
  int16_t x1, y1;
  uint16_t w, h;
  gfx->getTextBounds(text, 0, baselineY, &x1, &y1, &w, &h);
  gfx->setTextColor(color);
  gfx->setCursor(rightX - (int16_t)w, baselineY);
  gfx->print(text);
}

// ============================================================
// 3. CLASSIFICACOES, RISCOS DE CATASTROFES E TRADUCAO PT/EN
// ============================================================
const char* weatherDescription(int code) {
  if (code == 0)  return tr("Céu Limpo", "Clear Sky");
  if (code == 1)  return tr("Quase Limpo", "Mostly Clear");
  if (code == 2)  return tr("Parc. Nublado", "Partly Cloudy");
  if (code == 3)  return tr("Nublado", "Overcast");
  if (code <= 48) return tr("Nevoeiro", "Foggy");
  if (code <= 57) return tr("Garoa", "Drizzle");
  if (code <= 67) return tr("Chuva", "Rain");
  if (code <= 77) return tr("Neve", "Snow");
  if (code <= 82) return tr("Pancadas", "Showers");
  if (code <= 86) return tr("Neve Forte", "Heavy Snow");
  return tr("Tempestade", "Thunderstorm");
}

const char* aqiLabel(int eaqi) {
  if (eaqi <= 20)  return tr("Bom", "Good");
  if (eaqi <= 40)  return tr("Razoável", "Fair");
  if (eaqi <= 60)  return tr("Moderado", "Moderate");
  if (eaqi <= 80)  return tr("Ruim", "Poor");
  if (eaqi <= 100) return tr("Muito Ruim", "Very Poor");
  return tr("Extremo", "Extreme");
}

uint16_t aqiColor(int eaqi) {
  if (eaqi <= 20)  return rgb565(64, 208, 124);
  if (eaqi <= 40)  return rgb565(168, 218, 72);
  if (eaqi <= 60)  return rgb565(245, 200, 64);
  if (eaqi <= 80)  return rgb565(245, 132, 56);
  if (eaqi <= 100) return rgb565(234, 76, 88);
  return rgb565(182, 85, 214);
}

const char* pollenLabel(float grains) {
  if (grains < 10.0f)  return tr("Baixo", "Low");
  if (grains < 50.0f)  return tr("Moderado", "Moderate");
  if (grains < 150.0f) return tr("Alto", "High");
  return tr("Muito Alto", "Very High");
}

uint16_t pollenColor(float grains) {
  if (grains < 10.0f)  return rgb565(64, 208, 124);
  if (grains < 50.0f)  return rgb565(245, 200, 64);
  if (grains < 150.0f) return rgb565(245, 132, 56);
  return rgb565(234, 76, 88);
}

const char* uvLabel(float uv) {
  if (uv < 3.0f)  return tr("Baixo", "Low");
  if (uv < 6.0f)  return tr("Moderado", "Moderate");
  if (uv < 8.0f)  return tr("Alto", "High");
  if (uv < 11.0f) return tr("M. Alto", "V. High");
  return tr("Extremo", "Extreme");
}

uint16_t uvColor(float uv) {
  if (uv < 3.0f)  return rgb565(64, 208, 124);
  if (uv < 6.0f)  return rgb565(245, 200, 64);
  if (uv < 8.0f)  return rgb565(245, 132, 56);
  return rgb565(234, 76, 88);
}

const char* weekdayName(int wday) {
  static const char* pt[7] = {"Dom", "Seg", "Ter", "Qua", "Qui", "Sex", "Sáb"};
  static const char* en[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  return portal.cfg.langEn ? en[wday % 7] : pt[wday % 7];
}

// Indice meteorologico de risco de incendio florestal (0..100)
int computeFireRisk() {
  if (!weather.valid) return 0;
  if (weather.precipitation > 0.2f || weather.humidity >= 80 || weather.temp < 10.0f) {
    return constrain((int)(weather.temp * 0.8f), 2, 18);
  }
  float score = 0.0f;
  score += constrain((weather.temp - 10.0f) * 2.2f, 0.0f, 45.0f);
  score += constrain((75.0f - (float)weather.humidity) * 0.9f, 0.0f, 40.0f);
  score += constrain(weather.windGusts * 0.45f, 0.0f, 25.0f);
  if (weather.rainProb > 50) score *= 0.5f;
  return constrain((int)score, 0, 100);
}

const char* riskLevelLabel(int score) {
  if (score < 25) return tr("Baixo", "Low");
  if (score < 55) return tr("Moderado", "Moderate");
  if (score < 80) return tr("Alto", "High");
  return tr("Extremo", "Extreme");
}

uint16_t riskLevelColor(int score) {
  if (score < 25) return rgb565(64, 208, 124);
  if (score < 55) return rgb565(245, 200, 64);
  if (score < 80) return rgb565(245, 132, 56);
  return rgb565(234, 76, 88);
}

bool isRecentQuake(int maxHours) {
  if (!quake.hasEvent) return false;
  time_t nowSec;
  time(&nowSec);
  if (nowSec < 1700000000L) return true;
  int64_t ageHours = ((int64_t)nowSec - (quake.timeMs / 1000LL)) / 3600LL;
  return ageHours >= 0 && ageHours <= maxHours;
}

const char* getExtremeWeatherLabel(uint16_t &col) {
  if (!weather.valid) { col = rgb565(142, 166, 200); return "--"; }
  if (weather.weatherCode >= 95) { col = rgb565(234, 76, 88);  return tr("Tempestade", "Storm"); }
  if (weather.windGusts >= 60.0f || weather.windSpeed >= 45.0f) {
    col = rgb565(245, 132, 56); return tr("Vento Intenso", "High Wind");
  }
  if (weather.feelsLike >= 37.0f || weather.temp >= 36.0f) {
    col = rgb565(234, 76, 88);  return tr("Calor Extremo", "Extreme Heat");
  }
  if (weather.temp >= 31.0f) {
    col = rgb565(245, 168, 56); return tr("Calor Intenso", "High Heat");
  }
  if (weather.temp <= -5.0f || weather.feelsLike <= -8.0f) {
    col = rgb565(72, 186, 242); return tr("Frio Extremo", "Extreme Cold");
  }
  if (weather.temp <= 0.5f) {
    col = rgb565(96, 198, 246); return tr("Risco Geada", "Frost Risk");
  }
  if (weather.precipitation >= 5.0f || (weather.rainProb >= 85 && weather.weatherCode >= 61)) {
    col = rgb565(78, 174, 246); return tr("Chuva Intensa", "Heavy Rain");
  }
  col = rgb565(64, 208, 124);
  return tr("Normal", "Normal");
}

const char* getActiveAlert(uint16_t &alertCol) {
  if (!weather.valid) return nullptr;
  if (quake.hasEvent && quake.mag >= 3.5f && isRecentQuake(48)) {
    alertCol = rgb565(234, 76, 88); return tr("ALERTA SÍSMICO", "QUAKE ALERT");
  }
  if (weather.weatherCode >= 95) { alertCol = rgb565(234, 76, 88);  return tr("TEMPESTADE", "STORM ALERT"); }
  if (computeFireRisk() >= 60)   { alertCol = rgb565(245, 124, 48); return tr("RISCO INCÊNDIO", "FIRE RISK"); }
  if (weather.temp >= 35.0f)     { alertCol = rgb565(234, 76, 88);  return tr("CALOR EXTREMO", "EXTREME HEAT"); }
  if (weather.temp <= 0.5f)      { alertCol = rgb565(72, 186, 238); return tr("ALERTA GEADA", "FROST ALERT"); }
  if (weather.windGusts >= 55.0f){ alertCol = rgb565(245, 148, 52); return tr("VENTO FORTE", "HIGH WIND"); }
  if (air.valid && air.eaqi > 60){ alertCol = rgb565(234, 76, 88);  return tr("AR RUIM (EAQI)", "POOR AIR"); }
  if (air.valid && air.totalPollen >= 50.0f) { alertCol = rgb565(245, 148, 52); return tr("PÓLEN ALTO", "HIGH POLLEN"); }
  if (air.valid && air.uvIndex >= 7.0f)      { alertCol = rgb565(245, 148, 52); return tr("UV ALTO", "HIGH UV"); }
  if (weather.rainProb >= 85 && weather.weatherCode >= 61) {
    alertCol = rgb565(66, 152, 232); return tr("CHUVA FORTE", "HEAVY RAIN");
  }
  return nullptr;
}

// ============================================================
// 4. ICONES VETORIAIS
// ============================================================
void drawSun(int16_t cx, int16_t cy, int16_t r) {
  uint16_t glow = rgb565(242, 168, 48);
  uint16_t core = rgb565(246, 214, 92);
  for (int i = 0; i < 8; i++) {
    float a = i * 0.785398f;
    gfx->drawLine(cx + (int16_t)(cosf(a) * (r + 3)), cy + (int16_t)(sinf(a) * (r + 3)),
                  cx + (int16_t)(cosf(a) * (r + 8)), cy + (int16_t)(sinf(a) * (r + 8)), glow);
  }
  gfx->fillCircle(cx, cy, r, glow);
  gfx->fillCircle(cx, cy, r - 2, core);
}

void drawMoon(int16_t cx, int16_t cy, int16_t r, uint16_t bgCol) {
  gfx->fillCircle(cx, cy, r, rgb565(238, 220, 154));
  gfx->fillCircle(cx + r / 2, cy - r / 3, r - 1, bgCol);
  gfx->fillCircle(cx + r + 5, cy - r + 2, 1, rgb565(210, 224, 240));
  gfx->fillCircle(cx + r + 9, cy + 3, 1, rgb565(160, 192, 232));
}

void drawCloud(int16_t cx, int16_t cy, uint16_t lightCol, uint16_t shadeCol, bool small = false) {
  if (small) {
    gfx->fillRoundRect(cx - 12, cy - 1, 25, 9, 4, shadeCol);
    gfx->fillCircle(cx - 6, cy - 3, 6, lightCol);
    gfx->fillCircle(cx + 2, cy - 5, 8, lightCol);
    gfx->fillCircle(cx + 9, cy - 1, 5, lightCol);
    gfx->fillRoundRect(cx - 11, cy, 23, 7, 3, lightCol);
  } else {
    gfx->fillRoundRect(cx - 20, cy - 2, 42, 15, 7, shadeCol);
    gfx->fillCircle(cx - 10, cy - 5, 11, lightCol);
    gfx->fillCircle(cx + 4,  cy - 8, 13, lightCol);
    gfx->fillCircle(cx + 15, cy - 1, 9, lightCol);
    gfx->fillRoundRect(cx - 19, cy - 1, 40, 12, 6, lightCol);
  }
}

void drawWeatherIcon(int16_t cx, int16_t cy, int code, bool isDay, uint16_t bgCol, bool small = false) {
  uint16_t cloudWhite = rgb565(214, 224, 236);
  uint16_t cloudShade = rgb565(160, 178, 198);

  if (code == 0) {
    if (isDay) drawSun(cx, cy, small ? 8 : 14);
    else       drawMoon(cx, cy, small ? 8 : 14, bgCol);
  } else if (code <= 2) {
    if (isDay) drawSun(cx - (small ? 6 : 10), cy - (small ? 6 : 9), small ? 6 : 10);
    else       drawMoon(cx - (small ? 6 : 10), cy - (small ? 6 : 9), small ? 6 : 10, bgCol);
    drawCloud(cx + (small ? 3 : 5), cy + (small ? 4 : 6), cloudWhite, cloudShade, small);
  } else if (code == 3) {
    drawCloud(cx, cy + 2, cloudWhite, cloudShade, small);
  } else if (code <= 48) {
    drawCloud(cx, cy - 3, rgb565(202, 214, 226), rgb565(148, 166, 184), small);
    uint16_t fogCol = rgb565(172, 192, 212);
    int16_t fw = small ? 22 : 34;
    gfx->fillRoundRect(cx - fw / 2, cy + (small ? 8 : 12), fw, 3, 1, fogCol);
    gfx->fillRoundRect(cx - fw / 3, cy + (small ? 13 : 18), (fw * 2) / 3, 3, 1, fogCol);
  } else if (code <= 67 || (code >= 80 && code <= 82)) {
    drawCloud(cx, cy - (small ? 3 : 5), rgb565(204, 218, 232), rgb565(138, 160, 184), small);
    uint16_t drop = rgb565(78, 190, 246);
    int16_t step = small ? 7 : 10;
    int16_t yTop = cy + (small ? 7 : 11);
    int16_t yBot = cy + (small ? 13 : 19);
    for (int i = -1; i <= 1; i++) {
      int16_t dx = cx + i * step;
      gfx->drawLine(dx + 1, yTop, dx - 2, yBot, drop);
      gfx->drawLine(dx + 2, yTop, dx - 1, yBot, drop);
    }
  } else if (code <= 77 || (code >= 85 && code <= 86)) {
    drawCloud(cx, cy - 4, cloudWhite, cloudShade, small);
    uint16_t snow = rgb565(204, 236, 248);
    int16_t sp = small ? 7 : 11;
    gfx->fillCircle(cx - sp, cy + (small ? 10 : 14), 2, snow);
    gfx->fillCircle(cx,      cy + (small ? 13 : 18), 2, snow);
    gfx->fillCircle(cx + sp, cy + (small ? 10 : 14), 2, snow);
  } else {
    drawCloud(cx, cy - 5, rgb565(166, 182, 200), rgb565(108, 126, 146), small);
    uint16_t bolt = rgb565(245, 212, 64);
    gfx->fillTriangle(cx + 1, cy + 4, cx - 5, cy + 13, cx + 1, cy + 13, bolt);
    gfx->fillTriangle(cx - 1, cy + 11, cx + 5, cy + 11, cx - 2, cy + 20, bolt);
  }
}

// ============================================================
// 5. APIS (OPEN-METEO CLIMA + AR + USGS TERREMOTOS)
// ============================================================
int parseIsoMinutes(const char* iso) {
  if (!iso || strlen(iso) < 16) return 0;
  return ((iso[11] - '0') * 10 + (iso[12] - '0')) * 60 + ((iso[14] - '0') * 10 + (iso[15] - '0'));
}

bool fetchJson(const String &url, JsonDocument &doc) {
  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(client, url)) return false;

  int code = http.GET();
  if (code == HTTP_CODE_OK) {
    String payload = http.getString();
    DeserializationError err = deserializeJson(doc, payload);
    http.end();
    return !err;
  }
  http.end();
  return false;
}

void updateAllData() {
  if (WiFi.status() != WL_CONNECTED) return;

  String coords = "?latitude=" + String(portal.cfg.lat, 4) + "&longitude=" + String(portal.cfg.lon, 4);

  // 1) Previsao Atual + 12h + 4 dias + Sol + Rajadas
  {
    String url = "https://api.open-meteo.com/v1/forecast" + coords +
      "&current=temperature_2m,relative_humidity_2m,apparent_temperature,is_day,precipitation,weather_code,wind_speed_10m,wind_gusts_10m,surface_pressure"
      "&hourly=temperature_2m,precipitation_probability"
      "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,sunrise,sunset"
      "&timezone=auto&forecast_days=4&forecast_hours=12";
    JsonDocument doc;
    if (fetchJson(url, doc) && doc["current"].is<JsonObject>()) {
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
          const char* ts = hr["time"][i] | "2026-01-01T00:00";
          weather.hourLabel[i] = (strlen(ts) >= 13) ? ((ts[11] - '0') * 10 + (ts[12] - '0')) : i;
        }
        weather.hourlyValid = true;
      }

      if (doc["daily"].is<JsonObject>()) {
        JsonObject d = doc["daily"];
        weather.tempMax  = d["temperature_2m_max"][0].as<float>();
        weather.tempMin  = d["temperature_2m_min"][0].as<float>();
        weather.rainProb = d["precipitation_probability_max"][0].as<int>();

        const char* sr = d["sunrise"][0] | "2026-01-01T07:00";
        const char* ss = d["sunset"][0]  | "2026-01-01T18:00";
        weather.sunrise    = (strlen(sr) >= 16) ? String(sr).substring(11, 16) : "07:00";
        weather.sunset     = (strlen(ss) >= 16) ? String(ss).substring(11, 16) : "18:00";
        weather.sunriseMin = parseIsoMinutes(sr);
        weather.sunsetMin  = parseIsoMinutes(ss);

        for (int i = 0; i < 3; i++) {
          weather.nextDays[i].weatherCode = d["weather_code"][i + 1].as<int>();
          weather.nextDays[i].tempMax     = d["temperature_2m_max"][i + 1].as<float>();
          weather.nextDays[i].tempMin     = d["temperature_2m_min"][i + 1].as<float>();
          weather.nextDays[i].rainProb    = d["precipitation_probability_max"][i + 1].as<int>();
        }
      }
      weather.valid = true;
      Serial.printf("Clima OK (%s): %.1fC, Raj %.0fkm/h, FireRisk=%d\n",
                    portal.cfg.cityName.c_str(), weather.temp, weather.windGusts, computeFireRisk());
    }
  }

  // 2) Qualidade do Ar & Polen
  {
    String url = "https://air-quality-api.open-meteo.com/v1/air-quality" + coords +
      "&current=european_aqi,pm2_5,uv_index,alder_pollen,birch_pollen,grass_pollen,mugwort_pollen,ragweed_pollen&timezone=auto";
    JsonDocument doc;
    if (fetchJson(url, doc) && doc["current"].is<JsonObject>()) {
      JsonObject cur = doc["current"];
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
      Serial.printf("Ar OK: EAQI=%d, PM2.5=%.1f, UV=%.1f, Polen=%.1f\n",
                    air.eaqi, air.pm25, air.uvIndex, air.totalPollen);
    }
  }

  // 3) USGS Terremotos proximos (raio 500km, M >= 2.5)
  {
    String url = "https://earthquake.usgs.gov/fdsnws/event/1/query?format=geojson&latitude=" +
      String(portal.cfg.lat, 3) + "&longitude=" + String(portal.cfg.lon, 3) +
      "&maxradiuskm=500&minmagnitude=2.5&limit=1";
    JsonDocument doc;
    if (fetchJson(url, doc) && doc["features"].is<JsonArray>()) {
      JsonArray feats = doc["features"].as<JsonArray>();
      quake.checked = true;
      if (feats.size() > 0) {
        JsonObject props = feats[0]["properties"];
        quake.hasEvent = true;
        quake.mag      = props["mag"].as<float>();
        quake.timeMs   = props["time"].as<int64_t>();
        quake.place    = props["place"] | "";
        Serial.printf("USGS OK: M%.1f (%s)\n", quake.mag, quake.place.c_str());
      } else {
        quake.hasEvent = false;
        Serial.println("USGS OK: sem eventos (500km)");
      }
    }
  }

  lastDataUpdate = millis();
  needsFullRedraw = true;
}

// ============================================================
// 6. CABECALHO, RODAPE E 6 TELAS (PT / EN)
// ============================================================
void drawTopBar(const struct tm &t, const Theme &th) {
  gfx->setFont(u8g2_font_helvB12_tf);
  gfx->setTextColor(th.text);
  gfx->setCursor(12, 23);
  String name = portal.cfg.cityName;
  if (name.length() > 10) name = name.substring(0, 10);
  gfx->print(name);

  uint16_t wifiCol = (WiFi.status() == WL_CONNECTED) ? rgb565(72, 208, 124) : rgb565(228, 76, 76);
  gfx->fillCircle(116, 17, 3, wifiCol);

  char clockBuf[8];
  snprintf(clockBuf, sizeof(clockBuf), "%02d:%02d", t.tm_hour, t.tm_min);
  drawRightText(clockBuf, 168, 23, th.text);
}

void drawFooter(const struct tm &t, const Theme &th) {
  char dateBuf[16];
  if (portal.cfg.paused) snprintf(dateBuf, sizeof(dateBuf), "%02d/%02d ||", t.tm_mday, t.tm_mon + 1);
  else                   snprintf(dateBuf, sizeof(dateBuf), "%02d/%02d", t.tm_mday, t.tm_mon + 1);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(12, 312);
  gfx->print(dateBuf);

  for (int i = 0; i < TOTAL_PAGES; i++) {
    int16_t dx = 114 + i * 11;
    gfx->fillCircle(dx, 308, currentPage == i ? 4 : 3,
                    currentPage == i ? th.text : th.cardBorder);
  }
}

// --- PAGINA 1: CLIMA AGORA + ALERTAS ---
void drawPage1Hero(const struct tm &t, const Theme &th) {
  drawSkyGradient(th);
  drawTopBar(t, th);

  uint16_t alertCol = 0;
  const char* alertTxt = getActiveAlert(alertCol);

  int16_t iconY = alertTxt ? 60 : 68;
  uint16_t iconBg = blend565(th.bgTop, th.bgBot, (uint8_t)((iconY * 255) / 319));
  drawWeatherIcon(90, iconY, weather.weatherCode, weather.isDay, iconBg, false);

  char tempBuf[12];
  if (weather.valid) snprintf(tempBuf, sizeof(tempBuf), "%.1f°", weather.temp);
  else               snprintf(tempBuf, sizeof(tempBuf), "--°");

  gfx->setFont(u8g2_font_fub30_tf);
  drawCenteredText(tempBuf, 90, alertTxt ? 130 : 142, th.text);

  gfx->setFont(u8g2_font_helvB14_tf);
  drawCenteredText(weather.valid ? weatherDescription(weather.weatherCode) : tr("Atualizando...", "Updating..."),
                   90, alertTxt ? 156 : 172, th.text);

  if (alertTxt) {
    gfx->fillRoundRect(16, 165, 148, 22, 11, alertCol);
    gfx->setFont(u8g2_font_helvB10_tf);
    drawCenteredText(alertTxt, 90, 180, rgb565(12, 18, 30));
  }

  drawGlassCard(10, 194, 160, 44, th);
  gfx->setFont(u8g2_font_helvR12_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(20, 221);
  gfx->print(tr("Sensação", "Feels like"));

  char buf[20];
  if (weather.valid) snprintf(buf, sizeof(buf), "%.1f°", weather.feelsLike);
  else               snprintf(buf, sizeof(buf), "--°");
  gfx->setFont(u8g2_font_helvB14_tf);
  drawRightText(buf, 160, 222, th.text);

  drawGlassCard(10, 245, 160, 44, th);
  gfx->setFont(u8g2_font_helvR12_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(20, 272);
  gfx->print(tr("Máx / Mín", "High / Low"));

  if (weather.valid) snprintf(buf, sizeof(buf), "%.0f° / %.0f°", weather.tempMax, weather.tempMin);
  else               snprintf(buf, sizeof(buf), "--° / --°");
  gfx->setFont(u8g2_font_helvB14_tf);
  drawRightText(buf, 160, 273, th.accent);

  drawFooter(t, th);
}

// --- PAGINA 2: GRAFICO 12 HORAS ---
void drawPage2HourlyChart(const struct tm &t, const Theme &th) {
  drawSkyGradient(th);
  drawTopBar(t, th);

  gfx->setFont(u8g2_font_helvB12_tf);
  gfx->setTextColor(th.accent);
  gfx->setCursor(12, 46);
  gfx->print(tr("PRÓXIMAS 12H", "NEXT 12 HOURS"));

  drawGlassCard(10, 56, 160, 114, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 74);
  gfx->print(tr("TEMPERATURA", "TEMPERATURE"));

  if (weather.hourlyValid) {
    float tMin = weather.hourTemp[0], tMax = weather.hourTemp[0];
    for (int i = 1; i < 12; i++) {
      if (weather.hourTemp[i] < tMin) tMin = weather.hourTemp[i];
      if (weather.hourTemp[i] > tMax) tMax = weather.hourTemp[i];
    }
    char rangeBuf[20];
    snprintf(rangeBuf, sizeof(rangeBuf), "%.0f°–%.0f°", tMin, tMax);
    drawRightText(rangeBuf, 162, 74, th.text);

    float span = (tMax - tMin < 1.0f) ? 1.0f : (tMax - tMin);
    int16_t gx = 20, gw = 140, gyTop = 88, gh = 54;
    gfx->drawFastHLine(gx, gyTop, gw, th.cardBorder);
    gfx->drawFastHLine(gx, gyTop + gh / 2, gw, th.cardBorder);
    gfx->drawFastHLine(gx, gyTop + gh, gw, th.cardBorder);

    int16_t prevX = 0, prevY = 0;
    uint16_t lineCol = rgb565(245, 198, 76);
    for (int i = 0; i < 12; i++) {
      int16_t px = gx + (i * gw) / 11;
      int16_t py = gyTop + gh - (int16_t)(((weather.hourTemp[i] - tMin) / span) * gh);
      if (i > 0) {
        gfx->drawLine(prevX, prevY, px, py, lineCol);
        gfx->drawLine(prevX, prevY + 1, px, py + 1, lineCol);
      }
      gfx->fillCircle(px, py, 2, th.text);
      prevX = px; prevY = py;
    }

    gfx->setFont(u8g2_font_helvR10_tf);
    char hBuf[6];
    for (int idx : {0, 4, 8, 11}) {
      snprintf(hBuf, sizeof(hBuf), "%02dh", weather.hourLabel[idx]);
      int16_t px = gx + (idx * gw) / 11;
      if (idx == 0)       { gfx->setTextColor(th.muted); gfx->setCursor(gx - 2, 162); gfx->print(hBuf); }
      else if (idx == 11) { drawRightText(hBuf, gx + gw + 2, 162, th.muted); }
      else                { drawCenteredText(hBuf, px, 162, th.muted); }
    }
  }

  drawGlassCard(10, 178, 160, 112, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(rgb565(96, 194, 246));
  gfx->setCursor(18, 196);
  gfx->print(tr("CHUVA (%)", "RAIN (%)"));

  if (weather.hourlyValid) {
    int maxR = 0;
    for (int i = 0; i < 12; i++) if (weather.hourRain[i] > maxR) maxR = weather.hourRain[i];
    char rBuf[14];
    snprintf(rBuf, sizeof(rBuf), "%s %d%%", tr("Máx", "Max"), maxR);
    drawRightText(rBuf, 162, 196, th.text);

    int16_t bx0 = 20, byBase = 266, maxH = 56;
    gfx->drawFastHLine(bx0, byBase, 140, th.cardBorder);
    for (int i = 0; i < 12; i++) {
      int16_t bh = (weather.hourRain[i] * maxH) / 100;
      if (bh < 3 && weather.hourRain[i] > 0) bh = 3;
      uint16_t bCol = (weather.hourRain[i] >= 60) ? rgb565(72, 176, 246) : rgb565(64, 132, 196);
      if (bh > 0) gfx->fillRoundRect(bx0 + i * 12, byBase - bh, 8, bh, 2, bCol);
    }

    gfx->setFont(u8g2_font_helvR10_tf);
    char hBuf[6];
    for (int idx : {0, 4, 8, 11}) {
      snprintf(hBuf, sizeof(hBuf), "%02dh", weather.hourLabel[idx]);
      int16_t px = bx0 + idx * 12 + 4;
      if (idx == 0)       { gfx->setTextColor(th.muted); gfx->setCursor(bx0 - 2, 282); gfx->print(hBuf); }
      else if (idx == 11) { drawRightText(hBuf, 162, 282, th.muted); }
      else                { drawCenteredText(hBuf, px, 282, th.muted); }
    }
  }

  drawFooter(t, th);
}

// --- PAGINA 3: SOL & ATMOSFERA (SEM RELOGIO BRASIL, MAIS ESPACOSA) ---
void drawPage3SolarAndAtmos(const struct tm &t, const Theme &th) {
  drawSkyGradient(th);
  drawTopBar(t, th);

  gfx->setFont(u8g2_font_helvB12_tf);
  gfx->setTextColor(th.accent);
  gfx->setCursor(12, 46);
  gfx->print(tr("SOL & ATMOSFERA", "SUN & ATMOS"));

  // Card 1: Arco Solar
  drawGlassCard(10, 56, 160, 102, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 74);
  gfx->print(tr("NASCER / PÔR DO SOL", "SUNRISE / SUNSET"));

  int16_t cx = 90, cy = 122, rx = 54, ry = 30;
  for (int deg = 180; deg <= 360; deg += 4) {
    float rad = deg * 0.0174533f;
    gfx->fillCircle(cx + (int16_t)(cosf(rad) * rx), cy + (int16_t)(sinf(rad) * ry), 1, th.cardBorder);
  }
  int nowMin = t.tm_hour * 60 + t.tm_min;
  if (weather.sunsetMin > weather.sunriseMin) {
    float frac = (float)(nowMin - weather.sunriseMin) / (float)(weather.sunsetMin - weather.sunriseMin);
    if (frac >= 0.0f && frac <= 1.0f) {
      float rad = (180.0f + frac * 180.0f) * 0.0174533f;
      gfx->fillCircle(cx + (int16_t)(cosf(rad) * rx), cy + (int16_t)(sinf(rad) * ry), 5, rgb565(245, 206, 76));
    }
  }
  gfx->drawFastHLine(20, cy, 140, th.cardBorder);

  gfx->setFont(u8g2_font_helvB14_tf);
  gfx->setTextColor(rgb565(245, 206, 88));
  gfx->setCursor(18, 146);
  gfx->print(weather.sunrise);
  drawRightText(weather.sunset.c_str(), 162, 146, rgb565(242, 142, 82));

  // Card 2: Vento + Rajadas
  drawGlassCard(10, 166, 160, 58, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 184);
  gfx->print(tr("VENTO", "WIND"));
  drawRightText(tr("RAJADAS", "GUSTS"), 162, 184, th.muted);

  gfx->setFont(u8g2_font_helvB14_tf);
  gfx->setTextColor(th.text);
  gfx->setCursor(18, 210);
  if (weather.valid) gfx->printf("%.0f km/h", weather.windSpeed);
  else               gfx->print("-- km/h");

  char buf[20];
  if (weather.valid) snprintf(buf, sizeof(buf), "%.0f km/h", weather.windGusts);
  else               snprintf(buf, sizeof(buf), "-- km/h");
  drawRightText(buf, 162, 210, th.accent);

  // Card 3: Umidade + Pressao
  drawGlassCard(10, 232, 160, 58, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 250);
  gfx->print(tr("UMIDADE", "HUMIDITY"));
  drawRightText(tr("PRESSÃO", "PRESSURE"), 162, 250, th.muted);

  gfx->setFont(u8g2_font_helvB14_tf);
  gfx->setTextColor(rgb565(96, 194, 246));
  gfx->setCursor(18, 276);
  if (weather.valid) gfx->printf("%d%%", weather.humidity);
  else               gfx->print("--%");

  if (weather.valid) snprintf(buf, sizeof(buf), "%.0f hPa", weather.pressure);
  else               snprintf(buf, sizeof(buf), "-- hPa");
  drawRightText(buf, 162, 276, th.text);

  drawFooter(t, th);
}

// --- PAGINA 4: RISCOS & CATASTROFES (INCENDIO, EXTREMO, TERREMOTOS) ---
void drawPage4Hazards(const struct tm &t, const Theme &th) {
  drawSkyGradient(th);
  drawTopBar(t, th);

  gfx->setFont(u8g2_font_helvB12_tf);
  gfx->setTextColor(th.accent);
  gfx->setCursor(12, 46);
  gfx->print(tr("RISCOS & ALERTAS", "HAZARDS & RISKS"));

  // Card 1: Risco de Incendio Florestal
  drawGlassCard(10, 56, 160, 74, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 74);
  gfx->print(tr("INCÊNDIO FLOR.", "WILDFIRE RISK"));

  int fireScore = computeFireRisk();
  uint16_t fireCol = riskLevelColor(fireScore);
  gfx->setFont(u8g2_font_helvB18_tf);
  gfx->setTextColor(fireCol);
  gfx->setCursor(18, 104);
  gfx->print(weather.valid ? riskLevelLabel(fireScore) : "--");

  char scoreBuf[12];
  snprintf(scoreBuf, sizeof(scoreBuf), "%d/100", fireScore);
  gfx->setFont(u8g2_font_helvR10_tf);
  drawRightText(scoreBuf, 162, 102, th.muted);

  gfx->fillRoundRect(18, 114, 144, 6, 3, th.cardBorder);
  int fw = constrain((fireScore * 144) / 100, 6, 144);
  gfx->fillRoundRect(18, 114, fw, 6, 3, fireCol);

  // Card 2: Clima Extremo (Calor / Frio / Chuva / Vento)
  drawGlassCard(10, 138, 160, 74, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 156);
  gfx->print(tr("CLIMA EXTREMO", "EXTREME WEATHER"));

  uint16_t extCol = 0;
  const char* extLbl = getExtremeWeatherLabel(extCol);
  gfx->setFont(u8g2_font_helvB14_tf);
  gfx->setTextColor(extCol);
  gfx->setCursor(18, 184);
  gfx->print(extLbl);

  gfx->setFont(u8g2_font_helvR10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 204);
  if (weather.valid) {
    gfx->printf("%s %.0fkm/h • %s %d%%",
                tr("Raj", "Gst"), weather.windGusts,
                tr("Chuv", "Rain"), weather.rainProb);
  } else {
    gfx->print("--");
  }

  // Card 3: Terremotos (USGS raio 500km)
  drawGlassCard(10, 220, 160, 70, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 238);
  gfx->print(tr("TERREMOTOS 500km", "QUAKES 500km"));

  if (!quake.checked) {
    gfx->setFont(u8g2_font_helvB14_tf);
    gfx->setTextColor(th.muted);
    gfx->setCursor(18, 266);
    gfx->print(tr("Verificando...", "Checking..."));
  } else if (!quake.hasEvent) {
    gfx->setFont(u8g2_font_helvB14_tf);
    gfx->setTextColor(rgb565(64, 208, 124));
    gfx->setCursor(18, 266);
    gfx->print(tr("Sem eventos", "None nearby"));
    gfx->setFont(u8g2_font_helvR10_tf);
    gfx->setTextColor(th.muted);
    gfx->setCursor(18, 284);
    gfx->print("USGS (M>=2.5 / 30d)");
  } else {
    uint16_t qCol = (quake.mag >= 4.5f) ? rgb565(234, 76, 88)
                  : (quake.mag >= 3.5f) ? rgb565(245, 132, 56)
                                        : rgb565(245, 200, 64);
    gfx->setFont(u8g2_font_helvB18_tf);
    gfx->setTextColor(qCol);
    gfx->setCursor(18, 268);
    gfx->printf("M %.1f", quake.mag);

    String p = quake.place;
    if (p.length() > 18) p = p.substring(0, 18);
    gfx->setFont(u8g2_font_helvR10_tf);
    gfx->setTextColor(th.muted);
    gfx->setCursor(18, 284);
    gfx->print(p);
  }

  drawFooter(t, th);
}

// --- PAGINA 5: AR, UV & POLEN ---
void drawPollenRowBig(int16_t y, const char* name, float val, const Theme &th) {
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.text);
  gfx->setCursor(20, y);
  gfx->print(name);

  char valBuf[16];
  snprintf(valBuf, sizeof(valBuf), "%.0f", val);
  drawRightText(valBuf, 160, y, th.muted);

  gfx->fillRoundRect(20, y + 5, 140, 6, 3, th.cardBorder);
  int bw = constrain((int)(val * 140 / 100.0f), 6, 140);
  gfx->fillRoundRect(20, y + 5, bw, 6, 3, pollenColor(val));
}

void drawPage5AirAndPollen(const struct tm &t, const Theme &th) {
  drawSkyGradient(th);
  drawTopBar(t, th);

  gfx->setFont(u8g2_font_helvB12_tf);
  gfx->setTextColor(th.accent);
  gfx->setCursor(12, 46);
  gfx->print(tr("AR, UV & PÓLEN", "AIR, UV & POLLEN"));

  drawGlassCard(10, 56, 160, 100, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(20, 74);
  gfx->print("EAQI");

  char uvBuf[16];
  if (air.valid) snprintf(uvBuf, sizeof(uvBuf), "UV %.1f", air.uvIndex);
  else           snprintf(uvBuf, sizeof(uvBuf), "UV --");
  drawRightText(uvBuf, 160, 74, uvColor(air.uvIndex));

  uint16_t ac = aqiColor(air.eaqi);
  gfx->setFont(u8g2_font_helvB24_tf);
  gfx->setTextColor(th.text);
  gfx->setCursor(20, 109);
  if (air.valid) gfx->printf("%d", air.eaqi);
  else           gfx->print("--");

  gfx->setFont(u8g2_font_helvB14_tf);
  drawRightText(air.valid ? aqiLabel(air.eaqi) : "--", 160, 106, ac);

  const uint16_t barCols[5] = {
    rgb565(64, 208, 124), rgb565(245, 204, 64), rgb565(245, 132, 56),
    rgb565(234, 76, 88), rgb565(182, 85, 214)
  };
  for (int i = 0; i < 5; i++) {
    gfx->fillRoundRect(20 + i * 28, 120, 26, 7, 3, barCols[i]);
  }
  if (air.valid) {
    int markerX = 20 + constrain((air.eaqi * 138) / 100, 3, 136);
    gfx->fillCircle(markerX, 123, 5, th.text);
    gfx->drawCircle(markerX, 123, 5, th.cardBg);
  }

  gfx->setFont(u8g2_font_helvR10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(20, 148);
  if (air.valid) gfx->printf("PM2.5: %.1f µg/m³", air.pm25);
  else           gfx->print("PM2.5: -- µg/m³");

  drawGlassCard(10, 164, 160, 126, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(20, 182);
  gfx->print(tr("PÓLEN", "POLLEN"));
  gfx->setFont(u8g2_font_helvB12_tf);
  drawRightText(air.valid ? pollenLabel(air.totalPollen) : "--", 160, 183, pollenColor(air.totalPollen));

  drawPollenRowBig(208, tr("Gramíneas", "Grass"), air.grassPollen, th);
  drawPollenRowBig(239, tr("Bétula", "Birch"),    air.birchPollen, th);
  drawPollenRowBig(270, tr("Amieiro", "Alder"),   air.alderPollen, th);

  drawFooter(t, th);
}

// --- PAGINA 6: PROXIMOS 3 DIAS ---
void drawPage6Forecast(const struct tm &t, const Theme &th) {
  drawSkyGradient(th);
  drawTopBar(t, th);

  gfx->setFont(u8g2_font_helvB12_tf);
  gfx->setTextColor(th.accent);
  gfx->setCursor(12, 46);
  gfx->print(tr("PRÓXIMOS DIAS", "NEXT 3 DAYS"));

  for (int i = 0; i < 3; i++) {
    int16_t cy = 56 + i * 80;
    drawGlassCard(10, cy, 160, 72, th);

    const char* dayLabel = (i == 0) ? tr("Amanhã", "Tomorrow") : weekdayName(t.tm_wday + i + 1);
    gfx->setFont(u8g2_font_helvB12_tf);
    gfx->setTextColor(th.text);
    gfx->setCursor(18, cy + 28);
    gfx->print(dayLabel);

    gfx->setFont(u8g2_font_helvR10_tf);
    gfx->setTextColor(rgb565(96, 194, 246));
    gfx->setCursor(18, cy + 54);
    if (weather.valid) gfx->printf("%s %d%%", tr("Chuva", "Rain"), weather.nextDays[i].rainProb);
    else               gfx->print("--%");

    drawWeatherIcon(100, cy + 34, weather.nextDays[i].weatherCode, true, th.cardBg, true);

    char maxBuf[10], minBuf[10];
    if (weather.valid) {
      snprintf(maxBuf, sizeof(maxBuf), "%.0f°", weather.nextDays[i].tempMax);
      snprintf(minBuf, sizeof(minBuf), "%.0f°", weather.nextDays[i].tempMin);
    } else {
      snprintf(maxBuf, sizeof(maxBuf), "--°");
      snprintf(minBuf, sizeof(minBuf), "--°");
    }
    gfx->setFont(u8g2_font_helvB14_tf);
    drawRightText(maxBuf, 160, cy + 30, th.text);

    gfx->setFont(u8g2_font_helvR12_tf);
    drawRightText(minBuf, 160, cy + 56, th.muted);
  }

  drawFooter(t, th);
}

void drawSplash(const char* line1, const char* line2) {
  Theme th = getTheme();
  drawSkyGradient(th);
  uint16_t iconBg = blend565(th.bgTop, th.bgBot, (uint8_t)((96 * 255) / 319));
  drawWeatherIcon(90, 96, 2, true, iconBg, false);
  gfx->setFont(u8g2_font_helvB14_tf);
  drawCenteredText(portal.cfg.cityName.c_str(), 90, 154, th.text);
  gfx->setFont(u8g2_font_helvR12_tf);
  drawCenteredText(line1, 90, 192, th.muted);
  drawCenteredText(line2, 90, 214, th.accent);
}

void drawSetupAPScreen() {
  Theme th = getTheme();
  drawSkyGradient(th);
  gfx->setFont(u8g2_font_helvB14_tf);
  drawCenteredText(tr("MODO WI-FI", "WI-FI SETUP"), 90, 56, th.accent);

  drawGlassCard(10, 74, 160, 102, th);
  gfx->setFont(u8g2_font_helvR10_tf);
  drawCenteredText(tr("1. Conecte o celular:", "1. Connect phone:"), 90, 100, th.muted);
  gfx->setFont(u8g2_font_helvB12_tf);
  drawCenteredText("ClimaPro-Setup", 90, 128, th.text);
  gfx->setFont(u8g2_font_helvR10_tf);
  drawCenteredText(tr("(rede aberta)", "(open network)"), 90, 154, th.muted);

  drawGlassCard(10, 188, 160, 94, th);
  gfx->setFont(u8g2_font_helvR10_tf);
  drawCenteredText(tr("2. Abra no navegador:", "2. Open browser:"), 90, 214, th.muted);
  gfx->setFont(u8g2_font_helvB14_tf);
  drawCenteredText("192.168.4.1", 90, 246, rgb565(72, 208, 124));
  gfx->setFont(u8g2_font_helvR10_tf);
  drawCenteredText(tr("Configure sua rede", "Configure Wi-Fi"), 90, 270, th.muted);
}

void showToast(const char* msg) {
  Theme th = getTheme();
  gfx->fillRoundRect(16, 138, 148, 42, 12, rgb565(12, 22, 42));
  gfx->drawRoundRect(16, 138, 148, 42, 12, th.accent);
  gfx->setFont(u8g2_font_helvB12_tf);
  drawCenteredText(msg, 90, 165, th.text);
  delay(700);
  needsFullRedraw = true;
}

// ============================================================
// 7. CALLBACKS & BOTAO BOOT
// ============================================================
PortalCallbacks makeCallbacks() {
  PortalCallbacks cbs;
  cbs.onSettingsChanged = [](bool locChanged) {
    applyBrightness();
    if (locChanged) {
      configTzTime(portal.cfg.tzInfo.c_str(), "pool.ntp.org", "time.nist.gov");
      pendingDataRefresh = true;
    }
    needsFullRedraw = true;
  };
  cbs.onPageAction = [](int action, int val) {
    if (action == 0) currentPage = (currentPage + 1) % TOTAL_PAGES;
    else if (action == 1) currentPage = (currentPage + TOTAL_PAGES - 1) % TOTAL_PAGES;
    else if (action == 2) currentPage = constrain(val, 0, TOTAL_PAGES - 1);
    else if (action == 4) applyBrightness();
    lastPageSwitch = millis();
    needsFullRedraw = true;
  };
  return cbs;
}

void handleBootButton() {
  bool pressed = lcd.bootPressed();
  if (pressed && !bootWasPressed) {
    bootPressStart = millis();
    bootLongHandled = false;
  } else if (pressed && bootWasPressed && !bootLongHandled) {
    if (millis() - bootPressStart >= 3000UL) {
      bootLongHandled = true;
      portal.startSetupAP(makeCallbacks());
      drawSetupAPScreen();
    }
  } else if (!pressed && bootWasPressed) {
    unsigned long held = millis() - bootPressStart;
    if (!bootLongHandled) {
      if (held >= 800UL) {
        portal.cfg.brightnessMode = (portal.cfg.brightnessMode + 1) % 5;
        portal.save();
        applyBrightness();
        static const char* namesPt[5] = {"Brilho: Auto", "Brilho: 15%", "Brilho: 35%", "Brilho: 65%", "Brilho: 90%"};
        static const char* namesEn[5] = {"Bright: Auto", "Bright: 15%", "Bright: 35%", "Bright: 65%", "Bright: 90%"};
        showToast(portal.cfg.langEn ? namesEn[portal.cfg.brightnessMode] : namesPt[portal.cfg.brightnessMode]);
      } else if (held >= 30UL && !portal.apMode) {
        currentPage = (currentPage + 1) % TOTAL_PAGES;
        lastPageSwitch = millis();
        needsFullRedraw = true;
      }
    }
  }
  bootWasPressed = pressed;
}

// ============================================================
// 8. SETUP E LOOP
// ============================================================
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("Iniciando Estacao Clima Pro v4 (ESP32-C3-LCD-1.47)...");

  portal.load();

  if (!lcd.begin(BRIGHTNESS_NIGHT)) {
    Serial.printf("lcd.begin falhou: %s\n", esp_err_to_name(lcd.lastError()));
    while (true) delay(1000);
  }
  currentBrightness = BRIGHTNESS_NIGHT;

  gfx = lcd.gfx();
  gfx->setUTF8Print(true);

  if (portal.connectSavedWiFi(drawSplash)) {
    portal.startWebServer(makeCallbacks());
    String ipStr = WiFi.localIP().toString();
    drawSplash("climapro.local", ipStr.c_str());
    configTzTime(portal.cfg.tzInfo.c_str(), "pool.ntp.org", "time.nist.gov");
    updateAllData();
    lastPageSwitch = millis();
  } else {
    portal.startSetupAP(makeCallbacks());
    drawSetupAPScreen();
  }
}

void loop() {
  portal.handleClient();
  handleBootButton();

  if (portal.apMode) {
    delay(20);
    return;
  }

  if (pendingDataRefresh) {
    pendingDataRefresh = false;
    updateAllData();
  }

  if (!portal.cfg.paused && (millis() - lastPageSwitch >= (unsigned long)portal.cfg.rotateSec * 1000UL)) {
    currentPage = (currentPage + 1) % TOTAL_PAGES;
    lastPageSwitch = millis();
    needsFullRedraw = true;
  }

  unsigned long interval = (weather.valid && air.valid) ? DATA_REFRESH_MS : DATA_RETRY_MS;
  if (millis() - lastDataUpdate >= interval) {
    updateAllData();
  }

  struct tm timeinfo;
  if (getLocalTime(&timeinfo, 100)) {
    applyBrightness(&timeinfo);
    if (needsFullRedraw || timeinfo.tm_min != lastDrawnMinute) {
      Theme th = getTheme();
      if      (currentPage == 0) drawPage1Hero(timeinfo, th);
      else if (currentPage == 1) drawPage2HourlyChart(timeinfo, th);
      else if (currentPage == 2) drawPage3SolarAndAtmos(timeinfo, th);
      else if (currentPage == 3) drawPage4Hazards(timeinfo, th);
      else if (currentPage == 4) drawPage5AirAndPollen(timeinfo, th);
      else                       drawPage6Forecast(timeinfo, th);
      lastDrawnMinute = timeinfo.tm_min;
      needsFullRedraw = false;
    }
  }

  delay(20);
}
