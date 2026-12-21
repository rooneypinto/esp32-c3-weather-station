#include "ui_icons.h"
#include "../domain/weather_models.h"
#include <math.h>

namespace {

void drawSun(Arduino_GFX *gfx, int16_t cx, int16_t cy, int16_t r) {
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

void drawMoon(Arduino_GFX *gfx, int16_t cx, int16_t cy, int16_t r, uint16_t bgCol) {
  gfx->fillCircle(cx, cy, r, rgb565(238, 220, 154));
  gfx->fillCircle(cx + r / 2, cy - r / 3, r - 1, bgCol);
  gfx->fillCircle(cx + r + 5, cy - r + 2, 1, rgb565(210, 224, 240));
  gfx->fillCircle(cx + r + 9, cy + 3, 1, rgb565(160, 192, 232));
}

void drawCloud(Arduino_GFX *gfx, int16_t cx, int16_t cy, uint16_t lightCol, uint16_t shadeCol, bool small) {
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

}  // namespace

namespace ui_icons {

void drawWeatherIcon(Arduino_GFX *gfx, int16_t cx, int16_t cy, int code,
                     bool isDay, uint16_t bgCol, bool small) {
  uint16_t cloudWhite = rgb565(214, 224, 236);
  uint16_t cloudShade = rgb565(160, 178, 198);

  if (code == 0) {
    if (isDay) drawSun(gfx, cx, cy, small ? 8 : 14);
    else       drawMoon(gfx, cx, cy, small ? 8 : 14, bgCol);
  } else if (code <= 2) {
    if (isDay) drawSun(gfx, cx - (small ? 6 : 10), cy - (small ? 6 : 9), small ? 6 : 10);
    else       drawMoon(gfx, cx - (small ? 6 : 10), cy - (small ? 6 : 9), small ? 6 : 10, bgCol);
    drawCloud(gfx, cx + (small ? 3 : 5), cy + (small ? 4 : 6), cloudWhite, cloudShade, small);
  } else if (code == 3) {
    drawCloud(gfx, cx, cy + 2, cloudWhite, cloudShade, small);
  } else if (code <= 48) {
    drawCloud(gfx, cx, cy - 3, rgb565(202, 214, 226), rgb565(148, 166, 184), small);
    uint16_t fogCol = rgb565(172, 192, 212);
    int16_t fw = small ? 22 : 34;
    gfx->fillRoundRect(cx - fw / 2, cy + (small ? 8 : 12), fw, 3, 1, fogCol);
    gfx->fillRoundRect(cx - fw / 3, cy + (small ? 13 : 18), (fw * 2) / 3, 3, 1, fogCol);
  } else if (code <= 67 || (code >= 80 && code <= 82)) {
    drawCloud(gfx, cx, cy - (small ? 3 : 5), rgb565(204, 218, 232), rgb565(138, 160, 184), small);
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
    drawCloud(gfx, cx, cy - 4, cloudWhite, cloudShade, small);
    uint16_t snow = rgb565(204, 236, 248);
    int16_t sp = small ? 7 : 11;
    gfx->fillCircle(cx - sp, cy + (small ? 10 : 14), 2, snow);
    gfx->fillCircle(cx,      cy + (small ? 13 : 18), 2, snow);
    gfx->fillCircle(cx + sp, cy + (small ? 10 : 14), 2, snow);
  } else {
    drawCloud(gfx, cx, cy - 5, rgb565(166, 182, 200), rgb565(108, 126, 146), small);
    uint16_t bolt = rgb565(245, 212, 64);
    gfx->fillTriangle(cx + 1, cy + 4, cx - 5, cy + 13, cx + 1, cy + 13, bolt);
    gfx->fillTriangle(cx - 1, cy + 11, cx + 5, cy + 11, cx - 2, cy + 20, bolt);
  }
}

}  // namespace ui_icons
