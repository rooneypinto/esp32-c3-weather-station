#pragma once

#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <SPI.h>
#include "io_extension.h"

// Display & hardware abstraction for Waveshare ESP32-C3-LCD-1.47 (ST7789 IPS).
// Adapted from Waveshare ESP32-C3-LCD-1.47 board support package.

class ESP32_C3_LCD_1in47 {
public:
  static constexpr int16_t WIDTH  = 180;
  static constexpr int16_t HEIGHT = 320;

  explicit ESP32_C3_LCD_1in47(uint8_t rotation = 4);
  ~ESP32_C3_LCD_1in47();

  ESP32_C3_LCD_1in47(const ESP32_C3_LCD_1in47 &) = delete;
  ESP32_C3_LCD_1in47 &operator=(const ESP32_C3_LCD_1in47 &) = delete;

  bool begin(uint8_t brightness = 100, int32_t speed = 80000000);
  bool beginSD(SPIClass &spi = SPI, uint8_t cs = 10, uint32_t hz = 1000000);
  Arduino_GFX *gfx() const;
  esp_err_t setBacklight(uint8_t value);
  esp_err_t selectLCD();
  esp_err_t selectSD();
  esp_err_t lastError() const;
  bool bootPressed() const;

private:
  bool createDisplay();
  void initBootKey();
  esp_err_t resetLcd();
  esp_err_t initIo();
  void writeCmd(uint8_t cmd, const uint8_t *data, uint32_t len);
  void initPanel();

  uint8_t _rot;
  esp_err_t _err;
  io_extension_obj_t _io;
  Arduino_DataBus *_bus;
  Arduino_GFX *_gfx;
};
