# ClimaPro Roadmap

## v1.0 (Current)
- [x] 6 high-legibility screens (Weather Now, 12h Chart, Sun & Atmos, Hazards & Risks, Air/UV/Pollen, 3-Day Forecast)
- [x] 6-language UI (`EN`, `PT`, `FR`, `ES`, `DE`, `LB`) + Metric (`°C · km/h`) & Imperial (`°F · mph`) units
- [x] Automatic timezone sync from Open-Meteo `utc_offset_seconds`
- [x] Multi-Wi-Fi (4 slots), Captive Portal (`ClimaPro-Setup`), and periodic auto-reconnect
- [x] Web OTA firmware updates (`/update`)
- [x] Modular C++ architecture, host unit tests, `platformio.ini`, `sketch.yaml`, and GitHub Actions CI
- [x] Interactive browser simulator (`docs/index.html`) and animated SVG preview

## v1.1 (Planned)
- [ ] Partial dirty-region redraws for minute clock updates (eliminates full-screen wipe on tick)
- [ ] FreeRTOS background task for non-blocking HTTPS API polling
- [ ] Optional PIN / HTTP Basic Auth protection for the local web portal
- [ ] GitHub Pages **ESP Web Tools** manifest pointing directly to release merged `.bin`

## v1.2 (Ideas & Community)
- [ ] Home Assistant / MQTT integration (expose indoor/outdoor metrics and remote screen control)
- [ ] Optional local I2C sensor support (BME280 / SHT40 / SCD40) for indoor temperature, humidity & CO₂
- [ ] 3D-printable angled desk stand (`.stl` / `.step`) for Waveshare ESP32-C3-LCD-1.47
- [ ] Additional display board profiles (ESP32-S3-LCD-1.47, LilyGO T-Display-S3)
