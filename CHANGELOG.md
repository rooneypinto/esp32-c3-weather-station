# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.0.0] - 2026-12-21

### Added
- Modular C++ architecture (`src/config`, `src/domain`, `src/drivers`, `src/net`, `src/ui`).
- 6-language UI localization (`EN`, `PT`, `FR`, `ES`, `DE`, `LB`) with NVS migration from legacy `langEn`.
- Interactive 1.47" browser simulator (`docs/index.html`) with live Open-Meteo fetching and condition presets.
- Animated SVG hero banner (`assets/preview.svg`) and social preview card (`assets/social-preview.svg`).
- Automated tag-triggered GitHub Release workflow (`.github/workflows/release.yml`) publishing OTA & merged `.bin` firmware with `SHA256SUMS.txt`.
- Governance & documentation suite: `SECURITY.md`, `CODE_OF_CONDUCT.md`, `ROADMAP.md`, `.gitattributes`.
- Automatic timezone synchronization from Open-Meteo `utc_offset_seconds` (with optional POSIX TZ override).
- Metric (`°C`, `km/h`) and Imperial (`°F`, `mph`) unit switching in the web control panel.
- Web OTA firmware update endpoint (`/update`) in the control panel.
- Periodic Wi-Fi auto-reconnect recovery after network outages.
- Streaming JSON deserialization with `ArduinoJson` filters for reduced SRAM usage.
- Chunked `PROGMEM` HTML streaming in the web portal to reduce heap fragmentation.
- Native C++17 host unit tests (`tests/test_core.cpp`) and GitHub Actions CI (`arduino-cli` + unit tests).
- `platformio.ini`, `ClimaPro/sketch.yaml`, `.clang-format`, `.editorconfig`, MIT `LICENSE`, and contribution templates.

### Fixed
- Escaped single quotes (`&#39;`) in web portal HTML attributes to prevent broken forms and XSS on city names with apostrophes.
- Replaced manual JSON concatenation in `/api/scan` with `ArduinoJson` serialization.
- Fixed UTF-8 truncation so accented city names and earthquake locations never split multi-byte characters.
- Prevented false earthquake alerts and splash-screen freezes when NTP has not yet synced.
- Made brightness toast notifications non-blocking so button input and web requests stay responsive.
- Changed default location from a personal town to London (`51.5074, -0.1278`).
