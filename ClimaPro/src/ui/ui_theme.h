#pragma once

#include <Arduino_GFX_Library.h>
#include "../domain/weather_models.h"

namespace ui_theme {

uint16_t blend565(uint16_t c1, uint16_t c2, uint8_t t);
Theme getTheme(const WeatherData &weather);

void drawSkyGradient(Arduino_GFX *gfx, const Theme &th);
void drawGlassCard(Arduino_GFX *gfx, int16_t x, int16_t y, int16_t w, int16_t h, const Theme &th);
void drawCenteredText(Arduino_GFX *gfx, const char *text, int16_t cx, int16_t baselineY, uint16_t color);
void drawRightText(Arduino_GFX *gfx, const char *text, int16_t rightX, int16_t baselineY, uint16_t color);

}  // namespace ui_theme
