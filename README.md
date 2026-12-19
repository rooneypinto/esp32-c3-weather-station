# ClimaPro — ESP32-C3 Weather, Air Quality & Hazard Station

A smartphone-style weather, air quality, pollen, and hazard monitoring station for the **Waveshare ESP32-C3-LCD-1.47** development board (1.47" 172×320 IPS ST7789 display with I2C I/O expander).

## Features

- **6 high-legibility screens (Helvetica / U8g2 fonts) with dynamic day/night sky themes:**
  1. **Weather Now:** Vector weather icon, large temperature (`30px`), condition, feels-like, high/low, and automatic alert badge.
  2. **Next 12 Hours:** Temperature sparkline curve + hourly rain probability bar chart.
  3. **Sun & Atmos:** Solar arc with sunrise/sunset times, wind speed, wind gusts, humidity, and atmospheric pressure.
  4. **Hazards & Risks:** Meteorological wildfire risk index (`0–100`), extreme weather alerts (storm, extreme heat/cold, frost, high wind, heavy rain), and live nearby earthquake monitoring within 500 km via **USGS**.
  5. **Air, UV & Pollen:** European Air Quality Index (**EAQI**) with multicolor bar, **PM2.5**, **UV Index**, and European pollen breakdown (Grass, Birch, Alder).
  6. **Next 3 Days:** 3-day forecast with weather icons, rain probability, and high/low temperatures.
- **Bilingual UI (English / Portuguese):** Instant one-tap switch in the web portal, saved in NVS flash.
- **Automatic PWM Backlight:** Soft night mode (`30%`) and day mode (`65%`) with off-white typography to prevent glare, plus manual brightness overrides (`15%`, `35%`, `65%`, `90%`).
- **Mobile Web Control Panel (`http://climapro.local`):** Change language, city (with built-in geocoding search), brightness, active page, rotation speed/pause, and saved Wi-Fi networks directly from your phone.
- **Multi-Wi-Fi & Captive Portal:** Stores up to 4 Wi-Fi networks in NVS (e.g., home Wi-Fi + phone hotspot) and automatically connects to the strongest available network. If none is found — or when holding the `BOOT` button for 3 seconds — it starts an open setup hotspot (**`ClimaPro-Setup`** at `http://192.168.4.1`).
- **`BOOT` Button Controls:**
  - **Short press:** Next page
  - **Medium hold (~1s):** Cycle brightness (`Auto → 15% → 35% → 65% → 90%`)
  - **Long hold (3s):** Enter Wi-Fi Setup AP mode (`ClimaPro-Setup`)

## APIs Used (Free, No API Key Required)

- [Open-Meteo Forecast API](https://open-meteo.com/)
- [Open-Meteo Air Quality & Pollen API](https://open-meteo.com/en/docs/air-quality-api)
- [USGS Earthquake Hazards API](https://earthquake.usgs.gov/fdsnws/event/1/)

## Build & Flash (Arduino IDE / `arduino-cli`)

1. Install the required libraries:
   - `GFX Library for Arduino` (Moon On Our Nation)
   - `U8g2`
   - `ArduinoJson` (v7)
2. *(Optional)* Copy `secrets.example.h` to `secrets.h` and set your default Wi-Fi credentials — or leave it out and configure Wi-Fi from your phone via `ClimaPro-Setup` on first boot.
3. Board settings:
   - **Board:** `ESP32C3 Dev Module`
   - **USB CDC On Boot:** `Enabled`
   - **Partition Scheme:** `Huge APP (3MB No OTA/1MB SPIFFS)`
