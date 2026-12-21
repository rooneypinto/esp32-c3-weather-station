# Security Policy

## Supported Versions

| Version | Supported |
| :--- | :--- |
| `1.x` | ✅ Yes |

## Security & Privacy Model

ClimaPro is designed as a **privacy-first local desk instrument**:

- **Zero Telemetry & Zero Accounts:** The device never sends analytics, crash logs, or user identifiers to any third party.
- **Public Read-Only APIs:** Outbound HTTPS requests go strictly to Open-Meteo (weather & air quality) and USGS (nearby earthquakes) using your configured latitude/longitude.
- **Local Web Control Panel:** `http://climapro.local` (and the `ClimaPro-Setup` captive portal at `192.168.4.1`) is intended for **trusted local networks (LAN)** only. Do not port-forward port `80` to the public internet.
- **Wi-Fi Credentials:** Stored locally in ESP32 NVS flash (`Preferences`) and never exposed in the web UI or serial logs. Optional compile-time `secrets.h` files are excluded via `.gitignore`.
- **TLS Certificate Verification:** By default, `WiFiClientSecure` uses `setInsecure()` for broad compatibility across ESP32 cores. To enforce strict TLS certificate validation against the built-in ESP-IDF Mozilla CA bundle, compile with `-DCLIMAPRO_USE_CERT_BUNDLE` (see `platformio.ini`).

## Reporting a Vulnerability

If you discover a security issue (e.g., XSS, buffer overflow, OTA bypass, or credential leak), please report it privately via **GitHub Security Advisories** ("Report a vulnerability" in the Security tab) rather than opening a public issue. We will respond as quickly as possible.
