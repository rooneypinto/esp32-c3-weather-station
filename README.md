# ClimaPro — ESP32-C3 Weather, Air Quality & Hazard Station

[![CI](https://github.com/rooneypinto/esp32-c3-weather-station/actions/workflows/ci.yml/badge.svg)](https://github.com/rooneypinto/esp32-c3-weather-station/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform: ESP32-C3](https://img.shields.io/badge/Platform-ESP32--C3-informational.svg)](https://www.espressif.com/)
[![APIs: Zero Key](https://img.shields.io/badge/APIs-Free%20%2F%20No%20Key-brightgreen.svg)](#apis-used)

A smartphone-style desktop weather, air quality, pollen, and environmental hazard monitoring station for the **Waveshare ESP32-C3-LCD-1.47** development board (1.47" IPS ST7789 display with I2C I/O expander).

> **Tip:** Add a photo or animated GIF of your board cycling through the 6 screens in `docs/` and embed it here before announcing the release!

---

## Highlights & Screens

- **6 high-legibility screens (U8g2 Helvetica typography) with dynamic day/night sky themes:**
  1. **Weather Now:** Vector weather icon, large `30px` temperature, condition description, feels-like, daily high/low, and priority hazard alert badge.
  2. **Next 12 Hours:** Temperature sparkline curve + hourly precipitation probability bar chart.
  3. **Sun & Atmos:** Live solar arc with sunrise/sunset times, wind speed, wind gusts, humidity, and atmospheric pressure.
  4. **Hazards & Risks:** Meteorological wildfire risk index (`0–100`), extreme weather detector (storm, extreme heat/cold, frost, high wind, heavy rain), and live nearby earthquake monitoring within 500 km via **USGS**.
  5. **Air, UV & Pollen:** European Air Quality Index (**EAQI**) with 5-band scale, **PM2.5**, **UV Index**, and European pollen breakdown (Grass, Birch, Alder).
  6. **Next 3 Days:** 3-day forecast cards with vector icons, rain probability, and high/low temperatures.
- **Bilingual UI (English / Portuguese)** & **Metric / Imperial Units (`°C · km/h` / `°F · mph`)** — one-tap switching from the web portal, saved in NVS flash.
- **Automatic Timezone Sync:** Automatically adjusts local clock from Open-Meteo's `utc_offset_seconds` whenever you pick a new city, with optional manual POSIX TZ override.
- **Automatic PWM Backlight:** Soft night mode (`30%`) and day mode (`65%`) with glare-free off-white typography, plus manual overrides (`15%`, `35%`, `65%`, `90%`).
- **Mobile Web Control Panel (`http://climapro.local`):** Built-in city geocoding search, page navigation, pause/resume rotation, brightness, units, language, saved Wi-Fi networks, and **Web OTA firmware updates (`/update`)**.
- **Multi-Wi-Fi & Captive Portal:** Stores up to 4 Wi-Fi networks in NVS (e.g., home Wi-Fi + phone hotspot), auto-connects to the strongest available network, and automatically reconnects after outages. If no network is found—or when holding `BOOT` for 3 seconds—it launches **`ClimaPro-Setup`** at `http://192.168.4.1`.

### `BOOT` Button Controls

| Action | Behavior |
| :--- | :--- |
| **Short press** | Advance to next screen |
| **Medium hold (~1s)** | Cycle brightness (`Auto → 15% → 35% → 65% → 90%`) |
| **Long hold (3s)** | Enter Wi-Fi Setup AP mode (`ClimaPro-Setup`) |

---

## Architecture

```mermaid
flowchart LR
  subgraph APIs["Free Public APIs (No API Key)"]
    OMW["Open-Meteo Forecast"]
    OMA["Open-Meteo Air & Pollen"]
    USGS["USGS Earthquakes"]
  end

  subgraph ESP["ESP32-C3 (ClimaPro)"]
    NET["api_client (Streaming JSON)"]
    DOM["hazard_engine & i18n"]
    UI["ui_screens & ui_icons"]
    WEB["web_portal (mDNS / AP / OTA)"]
    NVS["app_config (NVS Flash)"]
  end

  subgraph HW["Waveshare ESP32-C3-LCD-1.47"]
    LCD["ST7789 1.47&quot; IPS (SPI)"]
    IOX["I2C I/O Expander (PWM BL, CS, RST)"]
    BTN["BOOT Button (GPIO 9)"]
  end

  APIs -->|HTTPS| NET --> DOM --> UI --> LCD
  UI --> IOX
  BTN --> UI
  WEB <--> NVS
  WEB -->|Phone Browser| UI
```

### Project Layout

```text
├── ClimaPro/
│   ├── ClimaPro.ino              # Main setup/loop, button & Wi-Fi recovery
│   ├── sketch.yaml               # Reproducible arduino-cli build profile
│   └── src/
│       ├── version.h             # Firmware version constant
│       ├── config/               # NVS configuration persistence
│       ├── domain/               # Pure models, hazard engine, i18n, UTF-8/HTML utils
│       ├── drivers/              # Waveshare ST7789 + I2C I/O expander drivers
│       ├── net/                  # Streaming API client + chunked Web Portal & OTA
│       └── ui/                   # Sky themes, vector icons, and 6 screen renderers
├── tests/
│   └── test_core.cpp             # Host-runnable C++17 unit tests
├── platformio.ini                # PlatformIO build configuration (ESP32 Core 3.x)
├── secrets.example.h             # Optional initial Wi-Fi template
└── .github/workflows/ci.yml      # GitHub Actions CI (unit tests + ESP32-C3 build)
```

---

## Hardware & Pinout

Designed for the **Waveshare ESP32-C3-LCD-1.47** (1.47" 172×320 visible IPS ST7789 panel driven via a 180×320 logical canvas with 30 px X-offset).

| Peripheral | Signal | ESP32-C3 Pin / Address |
| :--- | :--- | :--- |
| **ST7789 LCD (SPI)** | `SCK` / `MOSI` / `MISO` / `DC` | `GPIO 7` / `GPIO 5` / `GPIO 6` / `GPIO 8` |
| **I2C I/O Expander** | `SDA` / `SCL` (Addr `0x24`, 400 kHz) | `GPIO 4` / `GPIO 3` |
| **I/O Expander Pins** | `LCD_CS` / `LCD_RST` / `SD_CS` / `BL_PWM` | `IO0` / `IO1` / `IO2` / `PWM Reg 0x05` |
| **User Button** | `BOOT` (active low, internal pull-up) | `GPIO 9` |

---

## Build & Flash

> **Requirement:** **ESP32 Arduino Core 3.x (ESP-IDF 5.x)** is required for `driver/i2c_master.h`.

### Option 1: Arduino IDE 2.x

1. Install the **esp32** board package (`>= 3.0.0`) by Espressif Systems.
2. Install the required libraries from Library Manager:
   - `GFX Library for Arduino` (Moon On Our Nation, `>= 1.5.0`)
   - `U8g2` (`>= 2.35.0`)
   - `ArduinoJson` (`>= 7.2.0`)
3. *(Optional)* Copy `secrets.example.h` to `ClimaPro/secrets.h` with your Wi-Fi credentials — or skip this step and configure Wi-Fi via `ClimaPro-Setup` on first boot.
4. Open `ClimaPro/ClimaPro.ino` and configure:
   - **Board:** `ESP32C3 Dev Module`
   - **USB CDC On Boot:** `Enabled`
   - **Partition Scheme:** `Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)` *(required for Web OTA)* or `Huge APP (3MB No OTA/1MB SPIFFS)`
5. Click **Upload**.

### Option 2: `arduino-cli`

```bash
arduino-cli compile --profile esp32c3 ClimaPro
arduino-cli upload --profile esp32c3 -p /dev/cu.usbmodemXXXX ClimaPro
```

### Option 3: PlatformIO

```bash
pio run -t upload
pio device monitor
```

### Web OTA Updates

Once flashed with an OTA-enabled partition scheme (`Minimal SPIFFS`), open `http://climapro.local`, scroll to **Firmware Update (OTA)**, and upload a newly compiled `.bin` file directly from your phone or computer.

---

## APIs Used

All data sources are free and require **no API key**:

- [Open-Meteo Forecast API](https://open-meteo.com/)
- [Open-Meteo Air Quality & Pollen API](https://open-meteo.com/en/docs/air-quality-api)
- [Open-Meteo Geocoding API](https://open-meteo.com/en/docs/geocoding-api) *(used client-side in the web portal)*
- [USGS Earthquake Hazards API](https://earthquake.usgs.gov/fdsnws/event/1/)

> **Security Note:** The web control panel is designed for trusted local networks (LAN). To enable strict TLS certificate verification against the ESP-IDF Mozilla root CA bundle, compile with `-DCLIMAPRO_USE_CERT_BUNDLE`.

---

## Running Unit Tests

Domain logic (`hazard_engine`, `text_utils`, `i18n`, unit conversions) is decoupled from hardware and tested natively in CI:

```bash
g++ -std=c++17 -Wall -Wextra -Werror \
  tests/test_core.cpp \
  ClimaPro/src/domain/hazard_engine.cpp \
  -o test_climapro && ./test_climapro
```

---

## Acknowledgements

- Display and I2C I/O expander drivers adapted from the [Waveshare ESP32-C3-LCD-1.47](https://www.waveshare.com/wiki/ESP32-C3-LCD-1.47) board support package.
- Built with [Arduino_GFX](https://github.com/moononournation/Arduino_GFX), [U8g2](https://github.com/olikraus/u8g2), and [ArduinoJson](https://arduinojson.org/).

## License

Released under the [MIT License](LICENSE).
