#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "../ClimaPro/src/domain/hazard_engine.h"
#include "../ClimaPro/src/domain/i18n.h"
#include "../ClimaPro/src/domain/text_utils.h"
#include "../ClimaPro/src/domain/weather_models.h"

static void testParseIsoMinutes() {
  assert(text_utils::parseIsoMinutes("2026-06-21T05:30") == 5 * 60 + 30);
  assert(text_utils::parseIsoMinutes("2026-06-21T00:00") == 0);
  assert(text_utils::parseIsoMinutes("2026-06-21T23:59") == 23 * 60 + 59);
  assert(text_utils::parseIsoMinutes("2026-06-21T25:00") == 0);
  assert(text_utils::parseIsoMinutes("short") == 0);
  assert(text_utils::parseIsoMinutes(nullptr) == 0);
}

static void testUtf8Truncate() {
  char buf[32];

  // ASCII truncation
  text_utils::utf8Truncate("Luxembourg City", buf, sizeof(buf), 10);
  assert(std::string(buf) == "Luxembourg");

  // Multi-byte UTF-8: "São Paulo" has 9 codepoints (10 bytes)
  text_utils::utf8Truncate("São Paulo", buf, sizeof(buf), 3);
  assert(std::string(buf) == "São");

  // Truncating "Zürich-Nord" to 6 codepoints must not split 'ü'
  text_utils::utf8Truncate("Zürich-Nord", buf, sizeof(buf), 6);
  assert(std::string(buf) == "Zürich");

  // Tiny buffer boundary safety
  char tiny[4];
  text_utils::utf8Truncate("São", tiny, sizeof(tiny), 10);
  // 'S' (1) + 'ã' (2) = 3 bytes + NUL = 4 bytes
  assert(std::string(tiny) == "Sã");
}

static void testHtmlEscape() {
  assert(text_utils::htmlEscapeStd("London") == "London");
  assert(text_utils::htmlEscapeStd("St. John's") == "St. John&#39;s");
  assert(text_utils::htmlEscapeStd("<script>alert(\"x\" & 'y')</script>") ==
         "&lt;script&gt;alert(&quot;x&quot; &amp; &#39;y&#39;)&lt;/script&gt;");
  assert(text_utils::htmlEscapeStd(nullptr) == "");
}

static void testUnitConversions() {
  assert(std::fabs(convertTemp(0.0f, false) - 0.0f) < 0.01f);
  assert(std::fabs(convertTemp(0.0f, true) - 32.0f) < 0.01f);
  assert(std::fabs(convertTemp(100.0f, true) - 212.0f) < 0.01f);
  assert(std::fabs(convertWind(100.0f, true) - 62.1371f) < 0.01f);
  assert(std::string(windUnit(false)) == "km/h");
  assert(std::string(windUnit(true)) == "mph");
}

static void testFireRisk() {
  WeatherData w;
  w.valid = false;
  assert(hazard::computeFireRisk(w) == 0);

  // Cold or wet day -> low risk
  w.valid = true;
  w.temp = 8.0f;
  w.humidity = 85;
  w.precipitation = 1.5f;
  w.windGusts = 30.0f;
  assert(hazard::computeFireRisk(w) <= 18);

  // Hot, dry, windy day -> high/extreme risk
  w.temp = 38.0f;
  w.humidity = 18;
  w.precipitation = 0.0f;
  w.windGusts = 60.0f;
  w.rainProb = 5;
  int extreme = hazard::computeFireRisk(w);
  assert(extreme >= 80 && extreme <= 100);

  // High rain probability cuts risk in half
  w.rainProb = 70;
  int reduced = hazard::computeFireRisk(w);
  assert(reduced < extreme);
}

static void testRecentQuakeAndAlerts() {
  WeatherData w;
  w.valid = true;
  w.temp = 22.0f;
  w.feelsLike = 22.0f;
  w.humidity = 50;
  w.windSpeed = 10.0f;
  w.windGusts = 15.0f;
  w.weatherCode = 0;

  AirData a;
  a.valid = true;
  a.eaqi = 15;
  a.uvIndex = 3.0f;
  a.totalPollen = 5.0f;

  QuakeData q;
  q.checked = true;
  q.hasEvent = true;
  q.mag = 4.2f;
  const time_t nowSec = 1760000000L;
  q.timeMs = (int64_t)(nowSec - 3600) * 1000LL;  // 1 hour ago

  // Unsynced clock must NOT trigger recent quake
  assert(!hazard::isRecentQuake(q, 1000L, 48));
  assert(hazard::isRecentQuake(q, nowSec, 48));

  uint16_t col = 0;
  const char *alert = hazard::getActiveAlert(w, a, q, nowSec, i18n::LANG_EN, col);
  assert(alert != nullptr && std::string(alert) == "QUAKE ALERT");

  // Old quake (72h ago) -> no quake alert, no other alert
  q.timeMs = (int64_t)(nowSec - 72 * 3600) * 1000LL;
  assert(!hazard::isRecentQuake(q, nowSec, 48));
  alert = hazard::getActiveAlert(w, a, q, nowSec, i18n::LANG_EN, col);
  assert(alert == nullptr);

  // Thunderstorm alert in Portuguese and Luxembourgish
  w.weatherCode = 95;
  alert = hazard::getActiveAlert(w, a, q, nowSec, i18n::LANG_PT, col);
  assert(alert != nullptr && std::string(alert) == "TEMPESTADE");
  alert = hazard::getActiveAlert(w, a, q, nowSec, i18n::LANG_LB, col);
  assert(alert != nullptr && std::string(alert) == "DONNERWIEDER");
}

static void testI18n() {
  assert(std::string(i18n::weekdayName(i18n::LANG_EN, 0)) == "Sun");
  assert(std::string(i18n::weekdayName(i18n::LANG_EN, 7)) == "Sun");
  assert(std::string(i18n::weekdayName(i18n::LANG_PT, 6)) == "Sáb");
  assert(std::string(i18n::weekdayName(i18n::LANG_FR, 1)) == "Lun");
  assert(std::string(i18n::weekdayName(i18n::LANG_DE, 3)) == "Mi");
  assert(std::string(i18n::weekdayName(i18n::LANG_LB, 1)) == "Méi");
  assert(std::string(i18n::weatherDescription(i18n::LANG_EN, 0)) == "Clear Sky");
  assert(std::string(i18n::weatherDescription(i18n::LANG_ES, 0)) == "Despejado");
  assert(std::string(i18n::aqiLabel(i18n::LANG_LB, 18)) == "Gutt");
  assert(std::string(i18n::langCode(99)) == "EN");
}

int main() {
  testParseIsoMinutes();
  testUtf8Truncate();
  testHtmlEscape();
  testUnitConversions();
  testFireRisk();
  testRecentQuakeAndAlerts();
  testI18n();
  std::puts("All ClimaPro native unit tests passed!");
  return 0;
}
