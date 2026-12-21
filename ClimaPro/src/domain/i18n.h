#pragma once

#include <stdint.h>

namespace i18n {

enum Lang : uint8_t {
  LANG_EN = 0,
  LANG_PT = 1,
  LANG_FR = 2,
  LANG_ES = 3,
  LANG_DE = 4,
  LANG_LB = 5,
  LANG_COUNT = 6
};

static inline uint8_t clampLang(uint8_t lang) {
  return (lang < static_cast<uint8_t>(LANG_COUNT)) ? lang : static_cast<uint8_t>(LANG_EN);
}

static inline const char *langCode(uint8_t lang) {
  static const char *codes[LANG_COUNT] = {"EN", "PT", "FR", "ES", "DE", "LB"};
  return codes[clampLang(lang)];
}

static inline const char *pick(uint8_t lang, const char *en, const char *pt,
                               const char *fr, const char *es,
                               const char *de, const char *lb) {
  switch (clampLang(lang)) {
    case LANG_PT: return pt;
    case LANG_FR: return fr;
    case LANG_ES: return es;
    case LANG_DE: return de;
    case LANG_LB: return lb;
    default:      return en;
  }
}

static inline const char *weekdayName(uint8_t lang, int wday) {
  static const char *names[LANG_COUNT][7] = {
      {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"},  // EN
      {"Dom", "Seg", "Ter", "Qua", "Qui", "Sex", "Sáb"},  // PT
      {"Dim", "Lun", "Mar", "Mer", "Jeu", "Ven", "Sam"},  // FR
      {"Dom", "Lun", "Mar", "Mié", "Jue", "Vie", "Sáb"},  // ES
      {"So",  "Mo",  "Di",  "Mi",  "Do",  "Fr",  "Sa"},   // DE
      {"Son", "Méi", "Dën", "Mët", "Don", "Fre", "Sam"},  // LB
  };
  int idx = ((wday % 7) + 7) % 7;
  return names[clampLang(lang)][idx];
}

static inline const char *weatherDescription(uint8_t lang, int code) {
  if (code == 0)  return pick(lang, "Clear Sky", "Céu Limpo", "Ciel Clair", "Despejado", "Klar", "Kloer");
  if (code == 1)  return pick(lang, "Mostly Clear", "Quase Limpo", "Peu Nuageux", "Poco Nuboso", "Heiter", "Meescht kloer");
  if (code == 2)  return pick(lang, "Partly Cloudy", "Parc. Nublado", "Éclaircies", "Parc. Nublado", "Teils wolkig", "Deels wollekeg");
  if (code == 3)  return pick(lang, "Overcast", "Nublado", "Couvert", "Nublado", "Bedeckt", "Bedeckt");
  if (code <= 48) return pick(lang, "Foggy", "Nevoeiro", "Brouillard", "Niebla", "Nebel", "Niwwel");
  if (code <= 57) return pick(lang, "Drizzle", "Garoa", "Bruine", "Llovizna", "Nieselregen", "Niselreen");
  if (code <= 67) return pick(lang, "Rain", "Chuva", "Pluie", "Lluvia", "Regen", "Reen");
  if (code <= 77) return pick(lang, "Snow", "Neve", "Neige", "Nieve", "Schnee", "Schnéi");
  if (code <= 82) return pick(lang, "Showers", "Pancadas", "Averses", "Chubascos", "Schauer", "Schaueren");
  if (code <= 86) return pick(lang, "Heavy Snow", "Neve Forte", "Forte Neige", "Nieve Fuerte", "Starker Schnee", "Staarke Schnéi");
  return pick(lang, "Thunderstorm", "Tempestade", "Orage", "Tormenta", "Gewitter", "Donnerwieder");
}

static inline const char *aqiLabel(uint8_t lang, int eaqi) {
  if (eaqi <= 20)  return pick(lang, "Good", "Bom", "Bon", "Bueno", "Gut", "Gutt");
  if (eaqi <= 40)  return pick(lang, "Fair", "Razoável", "Correct", "Aceptable", "Passabel", "Akzeptabel");
  if (eaqi <= 60)  return pick(lang, "Moderate", "Moderado", "Modéré", "Moderado", "Mäßig", "Mëttel");
  if (eaqi <= 80)  return pick(lang, "Poor", "Ruim", "Médiocre", "Malo", "Schlecht", "Schlecht");
  if (eaqi <= 100) return pick(lang, "Very Poor", "Muito Ruim", "Très Mauvais", "Muy Malo", "Sehr schlecht", "Ganz schlecht");
  return pick(lang, "Extreme", "Extremo", "Extrême", "Extremo", "Extrem", "Extrem");
}

static inline const char *pollenLabel(uint8_t lang, float grains) {
  if (grains < 10.0f)  return pick(lang, "Low", "Baixo", "Faible", "Bajo", "Gering", "Niddereg");
  if (grains < 50.0f)  return pick(lang, "Moderate", "Moderado", "Modéré", "Moderado", "Mäßig", "Mëttel");
  if (grains < 150.0f) return pick(lang, "High", "Alto", "Élevé", "Alto", "Hoch", "Héich");
  return pick(lang, "Very High", "Muito Alto", "Très Élevé", "Muy Alto", "Sehr hoch", "Ganz héich");
}

static inline const char *uvLabel(uint8_t lang, float uv) {
  if (uv < 3.0f)  return pick(lang, "Low", "Baixo", "Faible", "Bajo", "Gering", "Niddereg");
  if (uv < 6.0f)  return pick(lang, "Moderate", "Moderado", "Modéré", "Moderado", "Mäßig", "Mëttel");
  if (uv < 8.0f)  return pick(lang, "High", "Alto", "Élevé", "Alto", "Hoch", "Héich");
  if (uv < 11.0f) return pick(lang, "V. High", "M. Alto", "T. Élevé", "M. Alto", "S. Hoch", "G. Héich");
  return pick(lang, "Extreme", "Extremo", "Extrême", "Extremo", "Extrem", "Extrem");
}

static inline const char *riskLevelLabel(uint8_t lang, int score) {
  if (score < 25) return pick(lang, "Low", "Baixo", "Faible", "Bajo", "Gering", "Niddereg");
  if (score < 55) return pick(lang, "Moderate", "Moderado", "Modéré", "Moderado", "Mäßig", "Mëttel");
  if (score < 80) return pick(lang, "High", "Alto", "Élevé", "Alto", "Hoch", "Héich");
  return pick(lang, "Extreme", "Extremo", "Extrême", "Extremo", "Extrem", "Extrem");
}

}  // namespace i18n
