#include "ui_theme.h"

namespace ui_theme {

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

Theme getTheme(const WeatherData &weather) {
  if (!weather.isDay) {
    return {
        rgb565(8, 14, 34), rgb565(20, 34, 62), rgb565(16, 28, 52),
        rgb565(46, 68, 106), rgb565(206, 218, 234), rgb565(142, 166, 200),
        rgb565(92, 186, 242)};
  }
  if (weather.weatherCode <= 1) {
    return {
        rgb565(20, 86, 156), rgb565(48, 134, 192), rgb565(22, 76, 136),
        rgb565(82, 158, 212), rgb565(234, 240, 246), rgb565(192, 222, 244),
        rgb565(245, 206, 88)};
  }
  if (weather.weatherCode <= 48) {
    return {
        rgb565(38, 54, 72), rgb565(68, 92, 116), rgb565(34, 50, 68),
        rgb565(96, 120, 146), rgb565(228, 236, 244), rgb565(182, 200, 218),
        rgb565(122, 198, 244)};
  }
  return {
      rgb565(18, 28, 46), rgb565(36, 56, 82), rgb565(24, 38, 60),
      rgb565(64, 92, 124), rgb565(220, 230, 240), rgb565(162, 186, 210),
      rgb565(88, 188, 242)};
}

void drawSkyGradient(Arduino_GFX *gfx, const Theme &th) {
  for (int y = 0; y < 320; y++) {
    uint8_t t = (uint8_t)((y * 255) / 319);
    gfx->drawFastHLine(0, y, 180, blend565(th.bgTop, th.bgBot, t));
  }
}

void drawGlassCard(Arduino_GFX *gfx, int16_t x, int16_t y, int16_t w, int16_t h, const Theme &th) {
  gfx->fillRoundRect(x, y, w, h, 11, th.cardBg);
  gfx->drawRoundRect(x, y, w, h, 11, th.cardBorder);
}

void drawCenteredText(Arduino_GFX *gfx, const char *text, int16_t cx, int16_t baselineY, uint16_t color) {
  int16_t x1, y1;
  uint16_t w, h;
  gfx->getTextBounds(text, 0, baselineY, &x1, &y1, &w, &h);
  gfx->setTextColor(color);
  gfx->setCursor(cx - (int16_t)(w / 2), baselineY);
  gfx->print(text);
}

void drawRightText(Arduino_GFX *gfx, const char *text, int16_t rightX, int16_t baselineY, uint16_t color) {
  int16_t x1, y1;
  uint16_t w, h;
  gfx->getTextBounds(text, 0, baselineY, &x1, &y1, &w, &h);
  gfx->setTextColor(color);
  gfx->setCursor(rightX - (int16_t)w, baselineY);
  gfx->print(text);
}

}  // namespace ui_theme
