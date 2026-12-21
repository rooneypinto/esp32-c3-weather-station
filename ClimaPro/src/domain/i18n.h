#pragma once

namespace i18n {

static inline const char *tr(bool langEn, const char *pt, const char *en) {
  return langEn ? en : pt;
}

static inline const char *weekdayName(bool langEn, int wday) {
  static const char *pt[7] = {"Dom", "Seg", "Ter", "Qua", "Qui", "Sex", "Sáb"};
  static const char *en[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  int idx = ((wday % 7) + 7) % 7;
  return langEn ? en[idx] : pt[idx];
}

static inline const char *weatherDescription(bool langEn, int code) {
  if (code == 0)  return tr(langEn, "Céu Limpo", "Clear Sky");
  if (code == 1)  return tr(langEn, "Quase Limpo", "Mostly Clear");
  if (code == 2)  return tr(langEn, "Parc. Nublado", "Partly Cloudy");
  if (code == 3)  return tr(langEn, "Nublado", "Overcast");
  if (code <= 48) return tr(langEn, "Nevoeiro", "Foggy");
  if (code <= 57) return tr(langEn, "Garoa", "Drizzle");
  if (code <= 67) return tr(langEn, "Chuva", "Rain");
  if (code <= 77) return tr(langEn, "Neve", "Snow");
  if (code <= 82) return tr(langEn, "Pancadas", "Showers");
  if (code <= 86) return tr(langEn, "Neve Forte", "Heavy Snow");
  return tr(langEn, "Tempestade", "Thunderstorm");
}

static inline const char *aqiLabel(bool langEn, int eaqi) {
  if (eaqi <= 20)  return tr(langEn, "Bom", "Good");
  if (eaqi <= 40)  return tr(langEn, "Razoável", "Fair");
  if (eaqi <= 60)  return tr(langEn, "Moderado", "Moderate");
  if (eaqi <= 80)  return tr(langEn, "Ruim", "Poor");
  if (eaqi <= 100) return tr(langEn, "Muito Ruim", "Very Poor");
  return tr(langEn, "Extremo", "Extreme");
}

static inline const char *pollenLabel(bool langEn, float grains) {
  if (grains < 10.0f)  return tr(langEn, "Baixo", "Low");
  if (grains < 50.0f)  return tr(langEn, "Moderado", "Moderate");
  if (grains < 150.0f) return tr(langEn, "Alto", "High");
  return tr(langEn, "Muito Alto", "Very High");
}

static inline const char *uvLabel(bool langEn, float uv) {
  if (uv < 3.0f)  return tr(langEn, "Baixo", "Low");
  if (uv < 6.0f)  return tr(langEn, "Moderado", "Moderate");
  if (uv < 8.0f)  return tr(langEn, "Alto", "High");
  if (uv < 11.0f) return tr(langEn, "M. Alto", "V. High");
  return tr(langEn, "Extremo", "Extreme");
}

static inline const char *riskLevelLabel(bool langEn, int score) {
  if (score < 25) return tr(langEn, "Baixo", "Low");
  if (score < 55) return tr(langEn, "Moderado", "Moderate");
  if (score < 80) return tr(langEn, "Alto", "High");
  return tr(langEn, "Extremo", "Extreme");
}

}  // namespace i18n
