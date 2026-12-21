#pragma once

#include <Arduino_GFX_Library.h>

namespace ui_icons {

void drawWeatherIcon(Arduino_GFX *gfx, int16_t cx, int16_t cy, int code,
                     bool isDay, uint16_t bgCol, bool small = false);

}  // namespace ui_icons
