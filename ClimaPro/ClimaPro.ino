#include <WiFi.h>
#include <time.h>

#include "src/config/app_config.h"
#include "src/domain/weather_models.h"
#include "src/drivers/ESP32_C3_LCD_1in47.h"
#include "src/net/api_client.h"
#include "src/net/web_portal.h"
#include "src/ui/ui_screens.h"
#include "src/version.h"

// ============================================================
// CONSTANTS & APPLICATION STATE
// ============================================================
constexpr unsigned long DATA_REFRESH_MS     = 900000UL;  // 15 min
constexpr unsigned long DATA_RETRY_MS       = 30000UL;   // 30s retry on failure
constexpr unsigned long WIFI_RECONNECT_MS   = 15000UL;   // 15s reconnect check
constexpr unsigned long TOAST_DURATION_MS   = 700UL;
constexpr uint8_t BRIGHTNESS_DAY            = 65;
constexpr uint8_t BRIGHTNESS_NIGHT          = 30;

ESP32_C3_LCD_1in47 lcd;
Arduino_GFX *gfx = nullptr;
WebPortal portal;

WeatherData weather;
AirData air;
QuakeData quake;

int currentPage = 0;
int lastDrawnMinute = -1;
uint8_t currentBrightness = 0;
unsigned long lastDataUpdate = 0;
unsigned long lastPageSwitch = 0;
unsigned long lastWifiCheck = 0;
unsigned long toastUntilMs = 0;
bool needsFullRedraw = true;
bool pendingDataRefresh = false;

bool bootWasPressed = false;
unsigned long bootPressStart = 0;
bool bootLongHandled = false;

// ============================================================
// TIMEZONE, BRIGHTNESS & SPLASH HELPERS
// ============================================================
void syncTimezone() {
  if (portal.cfg.tzInfo.length() > 0) {
    configTzTime(portal.cfg.tzInfo.c_str(), "pool.ntp.org", "time.nist.gov");
  } else if (weather.hasUtcOffset) {
    configTime(weather.utcOffsetSec, 0, "pool.ntp.org", "time.nist.gov");
  } else {
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  }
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

void showSplashStatus(const char *line1, const char *line2) {
  ui_screens::drawSplash(gfx, portal.cfg, weather, line1, line2);
}

void showToastNonBlocking(const char *msg) {
  ui_screens::drawToast(gfx, weather, msg);
  toastUntilMs = millis() + TOAST_DURATION_MS;
}

void refreshData() {
  int32_t prevOffset = weather.utcOffsetSec;
  bool prevHasOffset = weather.hasUtcOffset;

  if (api_client::fetchAll(portal.cfg, weather, air, quake)) {
    if (portal.cfg.tzInfo.length() == 0 &&
        (!prevHasOffset || weather.utcOffsetSec != prevOffset)) {
      syncTimezone();
    }
  }
  lastDataUpdate = millis();
  needsFullRedraw = true;
}

// ============================================================
// PORTAL CALLBACKS & BOOT BUTTON
// ============================================================
PortalCallbacks makeCallbacks() {
  PortalCallbacks cbs;
  cbs.onSettingsChanged = [](bool locChanged) {
    applyBrightness();
    if (locChanged) {
      syncTimezone();
      pendingDataRefresh = true;
    }
    needsFullRedraw = true;
  };
  cbs.onPageAction = [](int action, int val) {
    if (action == 0) currentPage = (currentPage + 1) % ui_screens::TOTAL_PAGES;
    else if (action == 1) currentPage = (currentPage + ui_screens::TOTAL_PAGES - 1) % ui_screens::TOTAL_PAGES;
    else if (action == 2) currentPage = constrain(val, 0, ui_screens::TOTAL_PAGES - 1);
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
      ui_screens::drawSetupAPScreen(gfx, portal.cfg, weather);
    }
  } else if (!pressed && bootWasPressed) {
    unsigned long held = millis() - bootPressStart;
    if (!bootLongHandled) {
      if (held >= 800UL) {
        portal.cfg.brightnessMode = (portal.cfg.brightnessMode + 1) % 5;
        portal.saveConfig();
        applyBrightness();
        static const char *namesPt[5] = {"Brilho: Auto", "Brilho: 15%", "Brilho: 35%", "Brilho: 65%", "Brilho: 90%"};
        static const char *namesEn[5] = {"Bright: Auto", "Bright: 15%", "Bright: 35%", "Bright: 65%", "Bright: 90%"};
        showToastNonBlocking(portal.cfg.lang == 1 ? namesPt[portal.cfg.brightnessMode]
                                                  : namesEn[portal.cfg.brightnessMode]);
      } else if (held >= 30UL && !portal.apMode) {
        currentPage = (currentPage + 1) % ui_screens::TOTAL_PAGES;
        lastPageSwitch = millis();
        needsFullRedraw = true;
      }
    }
  }
  bootWasPressed = pressed;
}

// ============================================================
// SETUP & MAIN LOOP
// ============================================================
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("Starting %s v%s (ESP32-C3-LCD-1.47)...\n", CLIMAPRO_NAME, CLIMAPRO_VERSION);

  portal.loadConfig();

  if (!lcd.begin(BRIGHTNESS_NIGHT)) {
    Serial.printf("lcd.begin failed: %s\n", esp_err_to_name(lcd.lastError()));
    while (true) delay(1000);
  }
  currentBrightness = BRIGHTNESS_NIGHT;

  gfx = lcd.gfx();
  gfx->setUTF8Print(true);

  if (portal.connectSavedWiFi(showSplashStatus)) {
    portal.startWebServer(makeCallbacks());
    String ipStr = WiFi.localIP().toString();
    showSplashStatus("climapro.local", ipStr.c_str());
    syncTimezone();
    refreshData();
    lastPageSwitch = millis();
  } else {
    portal.startSetupAP(makeCallbacks());
    ui_screens::drawSetupAPScreen(gfx, portal.cfg, weather);
  }
}

void loop() {
  portal.handleClient();
  handleBootButton();

  if (portal.apMode) {
    delay(20);
    return;
  }

  unsigned long nowMs = millis();

  // Keep toast visible without blocking loop()
  if (toastUntilMs != 0) {
    if ((long)(nowMs - toastUntilMs) >= 0) {
      toastUntilMs = 0;
      needsFullRedraw = true;
    } else {
      delay(20);
      return;
    }
  }

  // Periodic Wi-Fi auto-reconnect recovery
  if (WiFi.status() != WL_CONNECTED && (nowMs - lastWifiCheck >= WIFI_RECONNECT_MS)) {
    lastWifiCheck = nowMs;
    Serial.println("Wi-Fi disconnected, attempting reconnect...");
    WiFi.reconnect();
  }

  if (pendingDataRefresh) {
    pendingDataRefresh = false;
    refreshData();
  }

  if (!portal.cfg.paused && (nowMs - lastPageSwitch >= (unsigned long)portal.cfg.rotateSec * 1000UL)) {
    currentPage = (currentPage + 1) % ui_screens::TOTAL_PAGES;
    lastPageSwitch = nowMs;
    needsFullRedraw = true;
  }

  unsigned long interval = (weather.valid && air.valid) ? DATA_REFRESH_MS : DATA_RETRY_MS;
  if (nowMs - lastDataUpdate >= interval) {
    refreshData();
  }

  struct tm timeinfo;
  bool timeValid = getLocalTime(&timeinfo, 10);
  applyBrightness(timeValid ? &timeinfo : nullptr);

  if (needsFullRedraw || (timeValid && timeinfo.tm_min != lastDrawnMinute)) {
    ui_screens::drawPage(gfx, currentPage, timeValid ? &timeinfo : nullptr, timeValid,
                         portal.cfg, weather, air, quake, WiFi.status() == WL_CONNECTED);
    if (timeValid) lastDrawnMinute = timeinfo.tm_min;
    needsFullRedraw = false;
  }

  delay(20);
}
