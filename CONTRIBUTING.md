# Contributing to ClimaPro

Contributions, bug reports, and feature ideas are welcome!

## Development Setup

1. **Fork and clone** the repository:
   ```bash
   git clone https://github.com/rooneypinto/esp32-c3-weather-station.git
   cd esp32-c3-weather-station
   ```
2. **Optional local Wi-Fi credentials:** Copy `secrets.example.h` to `ClimaPro/secrets.h` (ignored by Git). Never commit `secrets.h`.
3. **Build the firmware** using any of:
   - **Arduino IDE 2.x:** Open `ClimaPro/ClimaPro.ino` with ESP32 Arduino Core **3.x** (`ESP32C3 Dev Module`, `USB CDC On Boot: Enabled`, `Partition Scheme: Minimal SPIFFS`).
   - **`arduino-cli`:**
     ```bash
     arduino-cli compile --profile esp32c3 ClimaPro
     ```
   - **PlatformIO:**
     ```bash
     pio run
     ```

## Running Unit Tests

Pure domain logic (`hazard_engine`, `text_utils`, `i18n`, unit conversions) can be tested directly on your computer without hardware:

```bash
g++ -std=c++17 -Wall -Wextra -Werror \
  tests/test_core.cpp \
  ClimaPro/src/domain/hazard_engine.cpp \
  -o test_climapro && ./test_climapro
```

## Code Style & Pull Requests

- Format C++ changes using the repository's `.clang-format` rules.
- Keep domain logic hardware-independent in `ClimaPro/src/domain/` so it remains unit-testable.
- Ensure both the native unit tests and ESP32-C3 firmware build pass before opening a PR.
