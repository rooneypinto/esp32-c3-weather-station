#include "ui_screens.h"
#include "ui_icons.h"
#include "ui_theme.h"
#include "../domain/hazard_engine.h"
#include "../domain/i18n.h"
#include "../domain/text_utils.h"

#include <U8g2lib.h>
#include <math.h>
#include <stdio.h>

namespace {

using i18n::pick;
using ui_theme::blend565;
using ui_theme::drawCenteredText;
using ui_theme::drawGlassCard;
using ui_theme::drawRightText;
using ui_theme::drawSkyGradient;

void drawTopBar(Arduino_GFX *gfx, const struct tm *t, bool timeValid,
                const AppConfig &cfg, const Theme &th, bool wifiConnected) {
  gfx->setFont(u8g2_font_helvB12_tf);
  gfx->setTextColor(th.text);
  gfx->setCursor(12, 23);

  char cityBuf[32];
  text_utils::utf8Truncate(cfg.cityName.c_str(), cityBuf, sizeof(cityBuf), 10);
  gfx->print(cityBuf);

  uint16_t wifiCol = wifiConnected ? rgb565(72, 208, 124) : rgb565(228, 76, 76);
  gfx->fillCircle(116, 17, 3, wifiCol);

  char clockBuf[8];
  if (timeValid && t != nullptr) {
    snprintf(clockBuf, sizeof(clockBuf), "%02d:%02d", t->tm_hour, t->tm_min);
  } else {
    snprintf(clockBuf, sizeof(clockBuf), "--:--");
  }
  drawRightText(gfx, clockBuf, 168, 23, th.text);
}

void drawFooter(Arduino_GFX *gfx, const struct tm *t, bool timeValid,
                const AppConfig &cfg, const Theme &th, int currentPage) {
  char dateBuf[16];
  if (timeValid && t != nullptr) {
    if (cfg.paused) snprintf(dateBuf, sizeof(dateBuf), "%02d/%02d ||", t->tm_mday, t->tm_mon + 1);
    else            snprintf(dateBuf, sizeof(dateBuf), "%02d/%02d", t->tm_mday, t->tm_mon + 1);
  } else {
    snprintf(dateBuf, sizeof(dateBuf), cfg.paused ? "--/-- ||" : "--/--");
  }

  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(12, 312);
  gfx->print(dateBuf);

  for (int i = 0; i < ui_screens::TOTAL_PAGES; i++) {
    int16_t dx = 114 + i * 11;
    gfx->fillCircle(dx, 308, currentPage == i ? 4 : 3,
                    currentPage == i ? th.text : th.cardBorder);
  }
}

void drawPage1Hero(Arduino_GFX *gfx, const struct tm *t, bool timeValid,
                   const AppConfig &cfg, const WeatherData &weather,
                   const AirData &air, const QuakeData &quake,
                   const Theme &th, bool wifiConnected) {
  uint8_t L = cfg.lang;
  drawSkyGradient(gfx, th);
  drawTopBar(gfx, t, timeValid, cfg, th, wifiConnected);

  time_t nowSec = 0;
  time(&nowSec);
  uint16_t alertCol = 0;
  const char *alertTxt = hazard::getActiveAlert(weather, air, quake, nowSec, L, alertCol);

  int16_t iconY = alertTxt ? 60 : 68;
  uint16_t iconBg = blend565(th.bgTop, th.bgBot, (uint8_t)((iconY * 255) / 319));
  ui_icons::drawWeatherIcon(gfx, 90, iconY, weather.weatherCode, weather.isDay, iconBg, false);

  char tempBuf[14];
  if (weather.valid) {
    snprintf(tempBuf, sizeof(tempBuf), "%.1f°", convertTemp(weather.temp, cfg.useImperial));
  } else {
    snprintf(tempBuf, sizeof(tempBuf), "--°");
  }

  gfx->setFont(u8g2_font_fub30_tf);
  drawCenteredText(gfx, tempBuf, 90, alertTxt ? 130 : 142, th.text);

  gfx->setFont(u8g2_font_helvB14_tf);
  drawCenteredText(gfx,
                   weather.valid ? i18n::weatherDescription(L, weather.weatherCode)
                                 : pick(L, "Updating...", "Atualizando...", "Mise à jour...",
                                        "Actualizando...", "Lade Daten...", "Aktualiséieren..."),
                   90, alertTxt ? 156 : 172, th.text);

  if (alertTxt) {
    gfx->fillRoundRect(16, 165, 148, 22, 11, alertCol);
    gfx->setFont(u8g2_font_helvB10_tf);
    drawCenteredText(gfx, alertTxt, 90, 180, rgb565(12, 18, 30));
  }

  drawGlassCard(gfx, 10, 194, 160, 44, th);
  gfx->setFont(u8g2_font_helvR12_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(20, 221);
  gfx->print(pick(L, "Feels like", "Sensação", "Ressenti", "Sensación", "Gefühlt", "Gefillt"));

  char buf[20];
  if (weather.valid) {
    snprintf(buf, sizeof(buf), "%.1f°", convertTemp(weather.feelsLike, cfg.useImperial));
  } else {
    snprintf(buf, sizeof(buf), "--°");
  }
  gfx->setFont(u8g2_font_helvB14_tf);
  drawRightText(gfx, buf, 160, 222, th.text);

  drawGlassCard(gfx, 10, 245, 160, 44, th);
  gfx->setFont(u8g2_font_helvR12_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(20, 272);
  gfx->print(pick(L, "High / Low", "Máx / Mín", "Max / Min", "Máx / Mín", "Max / Min", "Max / Min"));

  if (weather.valid) {
    snprintf(buf, sizeof(buf), "%.0f° / %.0f°",
             convertTemp(weather.tempMax, cfg.useImperial),
             convertTemp(weather.tempMin, cfg.useImperial));
  } else {
    snprintf(buf, sizeof(buf), "--° / --°");
  }
  gfx->setFont(u8g2_font_helvB14_tf);
  drawRightText(gfx, buf, 160, 273, th.accent);

  drawFooter(gfx, t, timeValid, cfg, th, 0);
}

void drawPage2HourlyChart(Arduino_GFX *gfx, const struct tm *t, bool timeValid,
                          const AppConfig &cfg, const WeatherData &weather,
                          const Theme &th, bool wifiConnected) {
  uint8_t L = cfg.lang;
  drawSkyGradient(gfx, th);
  drawTopBar(gfx, t, timeValid, cfg, th, wifiConnected);

  gfx->setFont(u8g2_font_helvB12_tf);
  gfx->setTextColor(th.accent);
  gfx->setCursor(12, 46);
  gfx->print(pick(L, "NEXT 12 HOURS", "PRÓXIMAS 12H", "12 PROCH. H", "PRÓXIMAS 12H", "NÄCHSTE 12 STD", "NÄCHST 12H"));

  drawGlassCard(gfx, 10, 56, 160, 114, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 74);
  gfx->print(pick(L, "TEMPERATURE", "TEMPERATURA", "TEMPÉRATURE", "TEMPERATURA", "TEMPERATUR", "TEMPERATUR"));

  if (weather.hourlyValid) {
    float tMin = convertTemp(weather.hourTemp[0], cfg.useImperial);
    float tMax = tMin;
    for (int i = 1; i < 12; i++) {
      float v = convertTemp(weather.hourTemp[i], cfg.useImperial);
      if (v < tMin) tMin = v;
      if (v > tMax) tMax = v;
    }
    char rangeBuf[20];
    snprintf(rangeBuf, sizeof(rangeBuf), "%.0f°–%.0f°", tMin, tMax);
    drawRightText(gfx, rangeBuf, 162, 74, th.text);

    float span = (tMax - tMin < 1.0f) ? 1.0f : (tMax - tMin);
    int16_t gx = 20, gw = 140, gyTop = 88, gh = 54;
    gfx->drawFastHLine(gx, gyTop, gw, th.cardBorder);
    gfx->drawFastHLine(gx, gyTop + gh / 2, gw, th.cardBorder);
    gfx->drawFastHLine(gx, gyTop + gh, gw, th.cardBorder);

    int16_t prevX = 0, prevY = 0;
    uint16_t lineCol = rgb565(245, 198, 76);
    for (int i = 0; i < 12; i++) {
      float v = convertTemp(weather.hourTemp[i], cfg.useImperial);
      int16_t px = gx + (i * gw) / 11;
      int16_t py = gyTop + gh - (int16_t)(((v - tMin) / span) * gh);
      if (i > 0) {
        gfx->drawLine(prevX, prevY, px, py, lineCol);
        gfx->drawLine(prevX, prevY + 1, px, py + 1, lineCol);
      }
      gfx->fillCircle(px, py, 2, th.text);
      prevX = px;
      prevY = py;
    }

    gfx->setFont(u8g2_font_helvR10_tf);
    char hBuf[6];
    for (int idx : {0, 4, 8, 11}) {
      snprintf(hBuf, sizeof(hBuf), "%02dh", weather.hourLabel[idx]);
      int16_t px = gx + (idx * gw) / 11;
      if (idx == 0)       { gfx->setTextColor(th.muted); gfx->setCursor(gx - 2, 162); gfx->print(hBuf); }
      else if (idx == 11) { drawRightText(gfx, hBuf, gx + gw + 2, 162, th.muted); }
      else                { drawCenteredText(gfx, hBuf, px, 162, th.muted); }
    }
  }

  drawGlassCard(gfx, 10, 178, 160, 112, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(rgb565(96, 194, 246));
  gfx->setCursor(18, 196);
  gfx->print(pick(L, "RAIN (%)", "CHUVA (%)", "PLUIE (%)", "LLUVIA (%)", "REGEN (%)", "REEN (%)"));

  if (weather.hourlyValid) {
    int maxR = 0;
    for (int i = 0; i < 12; i++) {
      if (weather.hourRain[i] > maxR) maxR = weather.hourRain[i];
    }
    char rBuf[14];
    snprintf(rBuf, sizeof(rBuf), "%s %d%%",
             pick(L, "Max", "Máx", "Max", "Máx", "Max", "Max"), maxR);
    drawRightText(gfx, rBuf, 162, 196, th.text);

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
      else if (idx == 11) { drawRightText(gfx, hBuf, 162, 282, th.muted); }
      else                { drawCenteredText(gfx, hBuf, px, 282, th.muted); }
    }
  }

  drawFooter(gfx, t, timeValid, cfg, th, 1);
}

void drawPage3SolarAndAtmos(Arduino_GFX *gfx, const struct tm *t, bool timeValid,
                            const AppConfig &cfg, const WeatherData &weather,
                            const Theme &th, bool wifiConnected) {
  uint8_t L = cfg.lang;
  drawSkyGradient(gfx, th);
  drawTopBar(gfx, t, timeValid, cfg, th, wifiConnected);

  gfx->setFont(u8g2_font_helvB12_tf);
  gfx->setTextColor(th.accent);
  gfx->setCursor(12, 46);
  gfx->print(pick(L, "SUN & ATMOS", "SOL & ATMOSFERA", "SOLEIL & ATMOS", "SOL & ATMÓS", "SONNE & ATMOS", "SONN & ATMOS"));

  drawGlassCard(gfx, 10, 56, 160, 102, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 74);
  gfx->print(pick(L, "SUNRISE / SUNSET", "NASCER / PÔR DO SOL", "LEVER / COUCHER", "ALBA / OCASO", "AUF- / UNTERGANG", "SONNENOP / ËNNER"));

  int16_t cx = 90, cy = 122, rx = 54, ry = 30;
  for (int deg = 180; deg <= 360; deg += 4) {
    float rad = deg * 0.0174533f;
    gfx->fillCircle(cx + (int16_t)(cosf(rad) * rx), cy + (int16_t)(sinf(rad) * ry), 1, th.cardBorder);
  }
  if (timeValid && t != nullptr && weather.sunsetMin > weather.sunriseMin) {
    int nowMin = t->tm_hour * 60 + t->tm_min;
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
  drawRightText(gfx, weather.sunset, 162, 146, rgb565(242, 142, 82));

  const char *wUnit = windUnit(cfg.useImperial);
  drawGlassCard(gfx, 10, 166, 160, 58, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 184);
  gfx->print(pick(L, "WIND", "VENTO", "VENT", "VIENTO", "WIND", "WAND"));
  drawRightText(gfx, pick(L, "GUSTS", "RAJADAS", "RAFALES", "RÁFAGAS", "BÖEN", "BÖEN"), 162, 184, th.muted);

  gfx->setFont(u8g2_font_helvB14_tf);
  gfx->setTextColor(th.text);
  gfx->setCursor(18, 210);
  if (weather.valid) gfx->printf("%.0f %s", convertWind(weather.windSpeed, cfg.useImperial), wUnit);
  else               gfx->printf("-- %s", wUnit);

  char buf[20];
  if (weather.valid) snprintf(buf, sizeof(buf), "%.0f %s", convertWind(weather.windGusts, cfg.useImperial), wUnit);
  else               snprintf(buf, sizeof(buf), "-- %s", wUnit);
  drawRightText(gfx, buf, 162, 210, th.accent);

  drawGlassCard(gfx, 10, 232, 160, 58, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 250);
  gfx->print(pick(L, "HUMIDITY", "UMIDADE", "HUMIDITÉ", "HUMEDAD", "FEUCHTE", "FIICHTEGK."));
  drawRightText(gfx, pick(L, "PRESSURE", "PRESSÃO", "PRESSION", "PRESIÓN", "DRUCK", "DROCK"), 162, 250, th.muted);

  gfx->setFont(u8g2_font_helvB14_tf);
  gfx->setTextColor(rgb565(96, 194, 246));
  gfx->setCursor(18, 276);
  if (weather.valid) gfx->printf("%d%%", weather.humidity);
  else               gfx->print("--%");

  if (weather.valid) snprintf(buf, sizeof(buf), "%.0f hPa", weather.pressure);
  else               snprintf(buf, sizeof(buf), "-- hPa");
  drawRightText(gfx, buf, 162, 276, th.text);

  drawFooter(gfx, t, timeValid, cfg, th, 2);
}

void drawPage4Hazards(Arduino_GFX *gfx, const struct tm *t, bool timeValid,
                      const AppConfig &cfg, const WeatherData &weather,
                      const QuakeData &quake, const Theme &th, bool wifiConnected) {
  uint8_t L = cfg.lang;
  drawSkyGradient(gfx, th);
  drawTopBar(gfx, t, timeValid, cfg, th, wifiConnected);

  gfx->setFont(u8g2_font_helvB12_tf);
  gfx->setTextColor(th.accent);
  gfx->setCursor(12, 46);
  gfx->print(pick(L, "HAZARDS & RISKS", "RISCOS & ALERTAS", "RISQUES & ALERTES", "RIESGOS & ALERTAS", "RISIKEN & WARN.", "RISIKEN & ALARM"));

  drawGlassCard(gfx, 10, 56, 160, 74, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 74);
  gfx->print(pick(L, "WILDFIRE RISK", "INCÊNDIO FLOR.", "RISQUE INCENDIE", "INCENDIO FOR.", "WALDBRANDRISIKO", "BËSCHBRAND"));

  int fireScore = hazard::computeFireRisk(weather);
  uint16_t fireCol = hazard::riskLevelColor(fireScore);
  gfx->setFont(u8g2_font_helvB18_tf);
  gfx->setTextColor(fireCol);
  gfx->setCursor(18, 104);
  gfx->print(weather.valid ? i18n::riskLevelLabel(L, fireScore) : "--");

  char scoreBuf[12];
  snprintf(scoreBuf, sizeof(scoreBuf), "%d/100", fireScore);
  gfx->setFont(u8g2_font_helvR10_tf);
  drawRightText(gfx, scoreBuf, 162, 102, th.muted);

  gfx->fillRoundRect(18, 114, 144, 6, 3, th.cardBorder);
  int fw = constrain((fireScore * 144) / 100, 6, 144);
  gfx->fillRoundRect(18, 114, fw, 6, 3, fireCol);

  drawGlassCard(gfx, 10, 138, 160, 74, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 156);
  gfx->print(pick(L, "EXTREME WEATHER", "CLIMA EXTREMO", "MÉTÉO EXTRÊME", "CLIMA EXTREMO", "EXTREMWETTER", "EXTREMWIEDER"));

  uint16_t extCol = 0;
  const char *extLbl = hazard::getExtremeWeatherLabel(weather, L, extCol);
  gfx->setFont(u8g2_font_helvB14_tf);
  gfx->setTextColor(extCol);
  gfx->setCursor(18, 184);
  gfx->print(extLbl);

  gfx->setFont(u8g2_font_helvR10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 204);
  if (weather.valid) {
    gfx->printf("%s %.0f%s • %s %d%%",
                pick(L, "Gst", "Raj", "Raf", "Ráf", "Bö", "Bö"),
                convertWind(weather.windGusts, cfg.useImperial),
                windUnit(cfg.useImperial),
                pick(L, "Rain", "Chuv", "Pluie", "Lluv", "Reg", "Reen"), weather.rainProb);
  } else {
    gfx->print("--");
  }

  drawGlassCard(gfx, 10, 220, 160, 70, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(18, 238);
  gfx->print(pick(L, "QUAKES 500km", "TERREMOTOS 500km", "SÉISMES 500km", "SISMOS 500km", "BEBEN 500km", "ÄERDBIEWEN 500km"));

  if (!quake.checked) {
    gfx->setFont(u8g2_font_helvB14_tf);
    gfx->setTextColor(th.muted);
    gfx->setCursor(18, 266);
    gfx->print(pick(L, "Checking...", "Verificando...", "Vérification...", "Verificando...", "Prüfe...", "Iwwerpréifen..."));
  } else if (!quake.hasEvent) {
    gfx->setFont(u8g2_font_helvB14_tf);
    gfx->setTextColor(rgb565(64, 208, 124));
    gfx->setCursor(18, 266);
    gfx->print(pick(L, "None nearby", "Sem eventos", "Aucun séisme", "Sin eventos", "Keine Beben", "Keng Eventer"));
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

    char placeBuf[48];
    text_utils::utf8Truncate(quake.place, placeBuf, sizeof(placeBuf), 18);
    gfx->setFont(u8g2_font_helvR10_tf);
    gfx->setTextColor(th.muted);
    gfx->setCursor(18, 284);
    gfx->print(placeBuf);
  }

  drawFooter(gfx, t, timeValid, cfg, th, 3);
}

void drawPollenRowBig(Arduino_GFX *gfx, int16_t y, const char *name, float val, const Theme &th) {
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.text);
  gfx->setCursor(20, y);
  gfx->print(name);

  char valBuf[16];
  snprintf(valBuf, sizeof(valBuf), "%.0f", val);
  drawRightText(gfx, valBuf, 160, y, th.muted);

  gfx->fillRoundRect(20, y + 5, 140, 6, 3, th.cardBorder);
  int bw = constrain((int)(val * 140 / 100.0f), 6, 140);
  gfx->fillRoundRect(20, y + 5, bw, 6, 3, hazard::pollenColor(val));
}

void drawPage5AirAndPollen(Arduino_GFX *gfx, const struct tm *t, bool timeValid,
                           const AppConfig &cfg, const AirData &air,
                           const Theme &th, bool wifiConnected) {
  uint8_t L = cfg.lang;
  drawSkyGradient(gfx, th);
  drawTopBar(gfx, t, timeValid, cfg, th, wifiConnected);

  gfx->setFont(u8g2_font_helvB12_tf);
  gfx->setTextColor(th.accent);
  gfx->setCursor(12, 46);
  gfx->print(pick(L, "AIR, UV & POLLEN", "AR, UV & PÓLEN", "AIR, UV & POLLEN", "AIRE, UV & POLEN", "LUFT, UV & POLLEN", "LOFT, UV & POLLEN"));

  drawGlassCard(gfx, 10, 56, 160, 100, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(20, 74);
  gfx->print("EAQI");

  char uvBuf[16];
  if (air.valid) snprintf(uvBuf, sizeof(uvBuf), "UV %.1f", air.uvIndex);
  else           snprintf(uvBuf, sizeof(uvBuf), "UV --");
  drawRightText(gfx, uvBuf, 160, 74, hazard::uvColor(air.uvIndex));

  uint16_t ac = hazard::aqiColor(air.eaqi);
  gfx->setFont(u8g2_font_helvB24_tf);
  gfx->setTextColor(th.text);
  gfx->setCursor(20, 109);
  if (air.valid) gfx->printf("%d", air.eaqi);
  else           gfx->print("--");

  gfx->setFont(u8g2_font_helvB14_tf);
  drawRightText(gfx, air.valid ? i18n::aqiLabel(L, air.eaqi) : "--", 160, 106, ac);

  const uint16_t barCols[5] = {
      rgb565(64, 208, 124), rgb565(245, 204, 64), rgb565(245, 132, 56),
      rgb565(234, 76, 88), rgb565(182, 85, 214)};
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

  drawGlassCard(gfx, 10, 164, 160, 126, th);
  gfx->setFont(u8g2_font_helvB10_tf);
  gfx->setTextColor(th.muted);
  gfx->setCursor(20, 182);
  gfx->print(pick(L, "POLLEN", "PÓLEN", "POLLEN", "POLEN", "POLLEN", "POLLEN"));
  gfx->setFont(u8g2_font_helvB12_tf);
  drawRightText(gfx,
                air.valid ? i18n::pollenLabel(L, air.totalPollen) : "--",
                160, 183, hazard::pollenColor(air.totalPollen));

  drawPollenRowBig(gfx, 208, pick(L, "Grass", "Gramíneas", "Graminées", "Gramíneas", "Gräser", "Gras"), air.grassPollen, th);
  drawPollenRowBig(gfx, 239, pick(L, "Birch", "Bétula", "Bouleau", "Abedul", "Birke", "Bierk"), air.birchPollen, th);
  drawPollenRowBig(gfx, 270, pick(L, "Alder", "Amieiro", "Aulne", "Aliso", "Erle", "Ell"), air.alderPollen, th);

  drawFooter(gfx, t, timeValid, cfg, th, 4);
}

void drawPage6Forecast(Arduino_GFX *gfx, const struct tm *t, bool timeValid,
                       const AppConfig &cfg, const WeatherData &weather,
                       const Theme &th, bool wifiConnected) {
  uint8_t L = cfg.lang;
  drawSkyGradient(gfx, th);
  drawTopBar(gfx, t, timeValid, cfg, th, wifiConnected);

  gfx->setFont(u8g2_font_helvB12_tf);
  gfx->setTextColor(th.accent);
  gfx->setCursor(12, 46);
  gfx->print(pick(L, "NEXT 3 DAYS", "PRÓXIMOS DIAS", "3 PROCH. JOURS", "PRÓX. 3 DÍAS", "NÄCHSTE 3 TAGE", "NÄCHST 3 DEEG"));

  for (int i = 0; i < 3; i++) {
    int16_t cy = 56 + i * 80;
    drawGlassCard(gfx, 10, cy, 160, 72, th);

    const char *dayLabel = (i == 0)
                               ? pick(L, "Tomorrow", "Amanhã", "Demain", "Mañana", "Morgen", "Muer")
                               : (timeValid && t != nullptr
                                      ? i18n::weekdayName(L, t->tm_wday + i + 1)
                                      : (i == 1 ? "+2d" : "+3d"));
    gfx->setFont(u8g2_font_helvB12_tf);
    gfx->setTextColor(th.text);
    gfx->setCursor(18, cy + 28);
    gfx->print(dayLabel);

    gfx->setFont(u8g2_font_helvR10_tf);
    gfx->setTextColor(rgb565(96, 194, 246));
    gfx->setCursor(18, cy + 54);
    if (weather.valid) {
      gfx->printf("%s %d%%",
                  pick(L, "Rain", "Chuva", "Pluie", "Lluvia", "Regen", "Reen"),
                  weather.nextDays[i].rainProb);
    } else {
      gfx->print("--%");
    }

    ui_icons::drawWeatherIcon(gfx, 100, cy + 34, weather.nextDays[i].weatherCode, true, th.cardBg, true);

    char maxBuf[10], minBuf[10];
    if (weather.valid) {
      snprintf(maxBuf, sizeof(maxBuf), "%.0f°", convertTemp(weather.nextDays[i].tempMax, cfg.useImperial));
      snprintf(minBuf, sizeof(minBuf), "%.0f°", convertTemp(weather.nextDays[i].tempMin, cfg.useImperial));
    } else {
      snprintf(maxBuf, sizeof(maxBuf), "--°");
      snprintf(minBuf, sizeof(minBuf), "--°");
    }
    gfx->setFont(u8g2_font_helvB14_tf);
    drawRightText(gfx, maxBuf, 160, cy + 30, th.text);

    gfx->setFont(u8g2_font_helvR12_tf);
    drawRightText(gfx, minBuf, 160, cy + 56, th.muted);
  }

  drawFooter(gfx, t, timeValid, cfg, th, 5);
}

}  // namespace

namespace ui_screens {

void drawPage(Arduino_GFX *gfx, int page, const struct tm *t, bool timeValid,
              const AppConfig &cfg, const WeatherData &weather,
              const AirData &air, const QuakeData &quake, bool wifiConnected) {
  Theme th = ui_theme::getTheme(weather);
  switch (page) {
    case 0: drawPage1Hero(gfx, t, timeValid, cfg, weather, air, quake, th, wifiConnected); break;
    case 1: drawPage2HourlyChart(gfx, t, timeValid, cfg, weather, th, wifiConnected); break;
    case 2: drawPage3SolarAndAtmos(gfx, t, timeValid, cfg, weather, th, wifiConnected); break;
    case 3: drawPage4Hazards(gfx, t, timeValid, cfg, weather, quake, th, wifiConnected); break;
    case 4: drawPage5AirAndPollen(gfx, t, timeValid, cfg, air, th, wifiConnected); break;
    default: drawPage6Forecast(gfx, t, timeValid, cfg, weather, th, wifiConnected); break;
  }
}

void drawSplash(Arduino_GFX *gfx, const AppConfig &cfg, const WeatherData &weather,
                const char *line1, const char *line2) {
  Theme th = ui_theme::getTheme(weather);
  drawSkyGradient(gfx, th);
  uint16_t iconBg = blend565(th.bgTop, th.bgBot, (uint8_t)((96 * 255) / 319));
  ui_icons::drawWeatherIcon(gfx, 90, 96, 2, true, iconBg, false);
  gfx->setFont(u8g2_font_helvB14_tf);
  drawCenteredText(gfx, cfg.cityName.c_str(), 90, 154, th.text);
  gfx->setFont(u8g2_font_helvR12_tf);
  drawCenteredText(gfx, line1, 90, 192, th.muted);
  drawCenteredText(gfx, line2, 90, 214, th.accent);
}

void drawSetupAPScreen(Arduino_GFX *gfx, const AppConfig &cfg, const WeatherData &weather) {
  uint8_t L = cfg.lang;
  Theme th = ui_theme::getTheme(weather);
  drawSkyGradient(gfx, th);
  gfx->setFont(u8g2_font_helvB14_tf);
  drawCenteredText(gfx, pick(L, "WI-FI SETUP", "MODO WI-FI", "CONFIG WI-FI", "CONFIG WI-FI", "WLAN-SETUP", "WLAN-SETUP"), 90, 56, th.accent);

  drawGlassCard(gfx, 10, 74, 160, 102, th);
  gfx->setFont(u8g2_font_helvR10_tf);
  drawCenteredText(gfx, pick(L, "1. Connect phone:", "1. Conecte o celular:", "1. Connecter tél.:", "1. Conectar móvil:", "1. Handy verbinden:", "1. Handy verbannen:"), 90, 100, th.muted);
  gfx->setFont(u8g2_font_helvB12_tf);
  drawCenteredText(gfx, "ClimaPro-Setup", 90, 128, th.text);
  gfx->setFont(u8g2_font_helvR10_tf);
  drawCenteredText(gfx, pick(L, "(open network)", "(rede aberta)", "(réseau ouvert)", "(red abierta)", "(offenes Netz)", "(oppent Netz)"), 90, 154, th.muted);

  drawGlassCard(gfx, 10, 188, 160, 94, th);
  gfx->setFont(u8g2_font_helvR10_tf);
  drawCenteredText(gfx, pick(L, "2. Open browser:", "2. Abra no navegador:", "2. Ouvrir navigateur:", "2. Abrir navegador:", "2. Browser öffnen:", "2. Browser opmaachen:"), 90, 214, th.muted);
  gfx->setFont(u8g2_font_helvB14_tf);
  drawCenteredText(gfx, "192.168.4.1", 90, 246, rgb565(72, 208, 124));
  gfx->setFont(u8g2_font_helvR10_tf);
  drawCenteredText(gfx, pick(L, "Configure Wi-Fi", "Configure sua rede", "Configurer Wi-Fi", "Configurar Wi-Fi", "WLAN einrichten", "WLAN ariichten"), 90, 270, th.muted);
}

void drawToast(Arduino_GFX *gfx, const WeatherData &weather, const char *msg) {
  Theme th = ui_theme::getTheme(weather);
  gfx->fillRoundRect(16, 138, 148, 42, 12, rgb565(12, 22, 42));
  gfx->drawRoundRect(16, 138, 148, 42, 12, th.accent);
  gfx->setFont(u8g2_font_helvB12_tf);
  drawCenteredText(gfx, msg, 90, 165, th.text);
}

}  // namespace ui_screens
