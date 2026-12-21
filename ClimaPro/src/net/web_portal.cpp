#include "web_portal.h"
#include "../domain/i18n.h"
#include "../domain/text_utils.h"
#include "../version.h"

#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <WiFi.h>
#include <math.h>

namespace {

const char HTML_HEAD[] PROGMEM = R"rawliteral(<!DOCTYPE html><html><head><meta charset='utf-8'>
<meta name='viewport' content='width=device-width,initial-scale=1'>
<title>ClimaPro ESP32</title><style>
*{box-sizing:border-box}body{margin:0;padding:16px;font-family:-apple-system,BlinkMacSystemFont,sans-serif;
background:#0b132b;color:#dce6f2;max-width:520px;margin:auto}
h1{font-size:22px;margin:4px 0 6px;color:#fff}
.ver{font-size:12px;color:#7c97bc;margin-bottom:10px}
h2{font-size:15px;color:#7cc6fe;margin:0 0 10px;text-transform:uppercase;letter-spacing:.5px}
.card{background:#15223d;border:1px solid #2b4168;border-radius:14px;padding:14px;margin-bottom:14px}
label{display:block;font-size:13px;color:#9db4d4;margin:8px 0 4px}
input,select{width:100%;padding:10px;border-radius:9px;border:1px solid #35507c;background:#0e1930;color:#eef4fb;font-size:15px}
.row{display:flex;gap:8px;flex-wrap:wrap}.row>*{flex:1;min-width:74px}
button{padding:10px;border:none;border-radius:9px;background:#2a7de1;color:#fff;font-weight:600;font-size:13px;cursor:pointer;margin-top:8px}
button.sec{background:#23375a}button.on{background:#2ea86a}button.del{background:#9e3340;flex:0 0 auto;padding:8px 12px}
.pill{display:inline-block;padding:4px 10px;border-radius:99px;font-size:12px;background:#1e355a;color:#9bd2ff;margin-bottom:10px}
.slot{display:flex;align-items:center;justify-content:space-between;background:#0e1930;padding:8px 10px;border-radius:9px;margin-bottom:6px}
.hint{font-size:12px;color:#7c97bc;margin-top:4px}
</style></head><body>)rawliteral";

const char HTML_SCRIPT[] PROGMEM = R"rawliteral(<script>
async function scanWifi(){
  const sel=document.getElementById('found');
  sel.style.display='block';
  sel.innerHTML='<option>...</option>';
  try{
    const r=await fetch('/api/scan');
    const list=await r.json();
    sel.innerHTML='<option value="">-- Wi-Fi --</option>';
    list.forEach(n=>{
      const o=document.createElement('option');
      o.value=n.ssid;
      o.text=n.ssid+' ('+n.rssi+' dBm)';
      sel.appendChild(o);
    });
  }catch(e){sel.innerHTML='<option>Scan error</option>';}
}
async function findCity(){
  const q=document.getElementById('q').value.trim();
  if(!q)return;
  const box=document.getElementById('res');
  box.textContent='...';
  try{
    const r=await fetch('https://geocoding-api.open-meteo.com/v1/search?count=1&name='+encodeURIComponent(q));
    const d=await r.json();
    if(d.results&&d.results[0]){
      const c=d.results[0];
      document.getElementById('city').value=c.name;
      document.getElementById('lat').value=c.latitude.toFixed(4);
      document.getElementById('lon').value=c.longitude.toFixed(4);
      document.getElementById('tz').value='';
      box.textContent=c.name+', '+(c.country||'')+(c.timezone?' ('+c.timezone+')':'');
    }else{box.textContent='Not found';}
  }catch(e){box.textContent='Offline';}
}
</script></body></html>)rawliteral";

}  // namespace

void WebPortal::loadConfig() {
  config_store::load(cfg);
}

void WebPortal::saveConfig() {
  config_store::save(cfg);
}

String WebPortal::htmlEscape(const String &s) {
  std::string escaped = text_utils::htmlEscapeStd(s.c_str());
  return String(escaped.c_str());
}

bool WebPortal::connectSavedWiFi(void (*onStatus)(const char *, const char *)) {
  apMode = false;
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.disconnect(true, true);
  delay(150);

  if (onStatus) {
    onStatus(cfg.lang == i18n::LANG_PT ? "Procurando" : "Scanning",
             cfg.lang == i18n::LANG_PT ? "redes Wi-Fi..." : "Wi-Fi networks...");
  }
  int n = WiFi.scanNetworks(false, false);

  int bestSlot = -1;
  int bestRssi = -999;
  for (int i = 0; i < n; i++) {
    String found = WiFi.SSID(i);
    int rssi = WiFi.RSSI(i);
    for (int s = 0; s < MAX_WIFI_SLOTS; s++) {
      if (cfg.wifiSsid[s].length() > 0 && found == cfg.wifiSsid[s]) {
        if (rssi > bestRssi) {
          bestRssi = rssi;
          bestSlot = s;
        }
      }
    }
  }
  WiFi.scanDelete();

  if (bestSlot >= 0 && tryConnectSlot(bestSlot, onStatus)) {
    return true;
  }

  for (int s = 0; s < MAX_WIFI_SLOTS; s++) {
    if (s == bestSlot || cfg.wifiSsid[s].length() == 0) continue;
    if (tryConnectSlot(s, onStatus)) return true;
  }
  return false;
}

void WebPortal::startWebServer(const PortalCallbacks &cbs) {
  _cbs = cbs;
  if (!apMode && WiFi.status() == WL_CONNECTED) {
    if (MDNS.begin("climapro")) {
      MDNS.addService("http", "tcp", 80);
      Serial.println("mDNS active: http://climapro.local");
    }
  }
  setupRoutes();
  _server.begin();
  Serial.println("Web server started on port 80");
}

void WebPortal::startSetupAP(const PortalCallbacks &cbs) {
  _cbs = cbs;
  apMode = true;
  WiFi.disconnect(true, true);
  delay(150);
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP("ClimaPro-Setup");
  delay(200);
  _dns.start(53, "*", WiFi.softAPIP());
  setupRoutes();
  _server.begin();
  Serial.print("Setup AP active! SSID: ClimaPro-Setup | IP: ");
  Serial.println(WiFi.softAPIP());
}

void WebPortal::handleClient() {
  if (apMode) _dns.processNextRequest();
  _server.handleClient();
}

bool WebPortal::tryConnectSlot(int slot, void (*onStatus)(const char *, const char *)) {
  Serial.printf("Connecting to '%s'...\n", cfg.wifiSsid[slot].c_str());
  if (onStatus) {
    onStatus(cfg.lang == i18n::LANG_PT ? "Conectando:" : "Connecting:", cfg.wifiSsid[slot].c_str());
  }
  WiFi.begin(cfg.wifiSsid[slot].c_str(), cfg.wifiPass[slot].c_str());
  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 24) {
    delay(500);
    tries++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Connected! IP: ");
    Serial.println(WiFi.localIP());
    return true;
  }
  WiFi.disconnect(true);
  delay(100);
  return false;
}

void WebPortal::setupRoutes() {
  _server.on("/", HTTP_GET, [this]() { sendMainPage(); });
  _server.on("/generate_204", HTTP_GET, [this]() { sendMainPage(); });
  _server.on("/hotspot-detect.html", HTTP_GET, [this]() { sendMainPage(); });
  _server.onNotFound([this]() { sendMainPage(); });

  _server.on("/api/scan", HTTP_GET, [this]() {
    int n = WiFi.scanNetworks(false, false);
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    for (int i = 0; i < n; i++) {
      JsonObject obj = arr.add<JsonObject>();
      obj["ssid"] = WiFi.SSID(i);
      obj["rssi"] = WiFi.RSSI(i);
    }
    WiFi.scanDelete();
    String json;
    serializeJson(doc, json);
    _server.send(200, "application/json", json);
  });

  _server.on("/save-settings", HTTP_POST, [this]() {
    bool locChanged = false;
    if (_server.hasArg("city")) {
      String c = _server.arg("city");
      c.trim();
      if (c.length() > 0 && c != cfg.cityName) {
        cfg.cityName = c;
        locChanged = true;
      }
    }
    if (_server.hasArg("lat")) {
      float v = _server.arg("lat").toFloat();
      if (fabsf(v - cfg.lat) > 0.0001f) {
        cfg.lat = constrain(v, -90.0f, 90.0f);
        locChanged = true;
      }
    }
    if (_server.hasArg("lon")) {
      float v = _server.arg("lon").toFloat();
      if (fabsf(v - cfg.lon) > 0.0001f) {
        cfg.lon = constrain(v, -180.0f, 180.0f);
        locChanged = true;
      }
    }
    if (_server.hasArg("tz")) {
      String t = _server.arg("tz");
      t.trim();
      if (t != cfg.tzInfo) {
        cfg.tzInfo = t;
        locChanged = true;
      }
    }
    if (_server.hasArg("lang")) {
      cfg.lang = (uint8_t)constrain(_server.arg("lang").toInt(), 0, i18n::LANG_COUNT - 1);
    }
    if (_server.hasArg("units")) {
      cfg.useImperial = (_server.arg("units") == "imperial");
    }
    if (_server.hasArg("bmode")) {
      cfg.brightnessMode = (uint8_t)constrain(_server.arg("bmode").toInt(), 0, 4);
    }
    if (_server.hasArg("rot")) {
      cfg.rotateSec = (uint16_t)constrain(_server.arg("rot").toInt(), 3, 120);
    }
    cfg.paused = _server.hasArg("paused");
    saveConfig();
    if (_cbs.onSettingsChanged) _cbs.onSettingsChanged(locChanged);
    _server.sendHeader("Location", "/");
    _server.send(303);
  });

  _server.on("/save-wifi", HTTP_POST, [this]() {
    int slot = constrain(_server.arg("slot").toInt(), 0, MAX_WIFI_SLOTS - 1);
    String s = _server.arg("ssid");
    s.trim();
    String pw = _server.arg("pass");
    if (s.length() > 0) {
      cfg.wifiSsid[slot] = s;
      cfg.wifiPass[slot] = pw;
      saveConfig();
    }
    if (_server.hasArg("reboot")) {
      _server.send(200, "text/html",
                   cfg.lang != i18n::LANG_PT
                       ? "<html><body style='background:#0b132b;color:#e6eef8;font-family:sans-serif;text-align:center;padding:40px'><h2>Wi-Fi saved!</h2><p>Restarting ESP32 to connect...</p></body></html>"
                       : "<html><body style='background:#0b132b;color:#e6eef8;font-family:sans-serif;text-align:center;padding:40px'><h2>Wi-Fi salvo!</h2><p>Reiniciando ESP32 para conectar...</p></body></html>");
      delay(600);
      ESP.restart();
      return;
    }
    _server.sendHeader("Location", "/");
    _server.send(303);
  });

  _server.on("/delete-wifi", HTTP_POST, [this]() {
    int slot = constrain(_server.arg("slot").toInt(), 0, MAX_WIFI_SLOTS - 1);
    cfg.wifiSsid[slot] = "";
    cfg.wifiPass[slot] = "";
    saveConfig();
    _server.sendHeader("Location", "/");
    _server.send(303);
  });

  _server.on("/action", HTTP_POST, [this]() {
    String cmd = _server.arg("cmd");
    int val = _server.arg("val").toInt();
    if (cmd == "next" && _cbs.onPageAction) _cbs.onPageAction(0, 0);
    else if (cmd == "prev" && _cbs.onPageAction) _cbs.onPageAction(1, 0);
    else if (cmd == "page" && _cbs.onPageAction) _cbs.onPageAction(2, val);
    else if (cmd == "pause" && _cbs.onPageAction) {
      cfg.paused = !cfg.paused;
      saveConfig();
      _cbs.onPageAction(3, cfg.paused ? 1 : 0);
    } else if (cmd == "bright" && _cbs.onPageAction) {
      cfg.brightnessMode = (uint8_t)constrain(val, 0, 4);
      saveConfig();
      _cbs.onPageAction(4, cfg.brightnessMode);
    } else if (cmd == "lang" && _cbs.onPageAction) {
      cfg.lang = (uint8_t)constrain(val, 0, i18n::LANG_COUNT - 1);
      saveConfig();
      _cbs.onPageAction(5, cfg.lang);
    } else if (cmd == "units" && _cbs.onPageAction) {
      cfg.useImperial = (val == 1);
      saveConfig();
      _cbs.onPageAction(6, val);
    } else if (cmd == "reboot") {
      _server.send(200, "text/plain", "OK");
      delay(400);
      ESP.restart();
      return;
    }
    _server.sendHeader("Location", "/");
    _server.send(303);
  });

  // Web OTA firmware upload (requires an OTA-capable partition scheme, e.g., Default or Minimal SPIFFS)
  _server.on(
      "/update", HTTP_POST,
      [this]() {
        bool ok = !Update.hasError();
        _server.send(200, "text/html",
                     ok ? "<html><body style='background:#0b132b;color:#2ea86a;font-family:sans-serif;text-align:center;padding:40px'><h2>Update OK!</h2><p>Rebooting...</p></body></html>"
                        : "<html><body style='background:#0b132b;color:#ea4c58;font-family:sans-serif;text-align:center;padding:40px'><h2>Update Failed</h2><p>Check partition scheme (OTA required) and .bin file.</p><a href='/' style='color:#7cc6fe'>Back</a></body></html>");
        if (ok) {
          delay(600);
          ESP.restart();
        }
      },
      [this]() {
        HTTPUpload &upload = _server.upload();
        if (upload.status == UPLOAD_FILE_START) {
          Serial.printf("OTA Start: %s\n", upload.filename.c_str());
          if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
            Update.printError(Serial);
          }
        } else if (upload.status == UPLOAD_FILE_WRITE) {
          if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
            Update.printError(Serial);
          }
        } else if (upload.status == UPLOAD_FILE_END) {
          if (Update.end(true)) {
            Serial.printf("OTA Success: %u bytes\n", upload.totalSize);
          } else {
            Update.printError(Serial);
          }
        }
      });
}

void WebPortal::sendMainPage() {
  bool en = (cfg.lang != i18n::LANG_PT);
  _server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  _server.send(200, "text/html", "");
  _server.sendContent_P(HTML_HEAD);

  String chunk;
  chunk.reserve(1024);

  chunk = "<h1>" CLIMAPRO_NAME " ESP32-C3</h1><div class='ver'>v" CLIMAPRO_VERSION "</div>";
  if (apMode) {
    chunk += en ? "<div class='pill'>Setup Mode (AP): 192.168.4.1</div>"
                : "<div class='pill'>Modo Configura&ccedil;&atilde;o (AP): 192.168.4.1</div>";
  } else {
    chunk += "<div class='pill'>Wi-Fi: " + htmlEscape(WiFi.SSID()) +
             " &bull; " + WiFi.localIP().toString() + "</div>";
  }
  _server.sendContent(chunk);

  // Card 1: Quick Controls, Language & Units
  chunk = "<div class='card'><h2>" + String(en ? "Quick Controls" : "Controle R&aacute;pido") + "</h2>";
  chunk += "<form method='POST' action='/action' class='row'><input type='hidden' name='cmd' value='lang'>";
  for (uint8_t i = 0; i < i18n::LANG_COUNT; i++) {
    chunk += "<button name='val' value='" + String(i) + "' class='" +
             String(cfg.lang == i ? "on" : "sec") + "'>" + i18n::langCode(i) + "</button>";
  }
  chunk += "</form>";

  chunk += "<form method='POST' action='/action' class='row'><input type='hidden' name='cmd' value='units'>";
  chunk += "<button name='val' value='0' class='" + String(!cfg.useImperial ? "on" : "sec") + "'>&deg;C / km/h</button>";
  chunk += "<button name='val' value='1' class='" + String(cfg.useImperial ? "on" : "sec") + "'>&deg;F / mph</button></form>";

  chunk += "<form method='POST' action='/action' class='row'>";
  chunk += "<button name='cmd' value='prev' class='sec'>" + String(en ? "&laquo; Prev" : "&laquo; Anterior") + "</button>";
  chunk += "<button name='cmd' value='pause' class='" + String(cfg.paused ? "on" : "sec") + "'>" +
           String(cfg.paused ? (en ? "Resume" : "Retomar") : (en ? "Pause" : "Pausar")) + "</button>";
  chunk += "<button name='cmd' value='next' class='sec'>" + String(en ? "Next &raquo;" : "Pr&oacute;xima &raquo;") + "</button></form>";

  chunk += "<form method='POST' action='/action' class='row'><input type='hidden' name='cmd' value='page'>";
  chunk += "<button name='val' value='0' class='sec'>" + String(en ? "1 Now" : "1 Clima") + "</button>";
  chunk += "<button name='val' value='1' class='sec'>2 12h</button>";
  chunk += "<button name='val' value='2' class='sec'>" + String(en ? "3 Sun" : "3 Sol") + "</button>";
  chunk += "<button name='val' value='3' class='sec'>" + String(en ? "4 Risks" : "4 Riscos") + "</button>";
  chunk += "<button name='val' value='4' class='sec'>" + String(en ? "5 Air" : "5 Ar") + "</button>";
  chunk += "<button name='val' value='5' class='sec'>" + String(en ? "6 3-Day" : "6 3 Dias") + "</button></form>";

  chunk += "<label>" + String(en ? "Screen Brightness" : "Brilho da tela") + "</label>";
  chunk += "<form method='POST' action='/action' class='row'><input type='hidden' name='cmd' value='bright'>";
  const char *bLabels[5] = {"Auto", "15%", "35%", "65%", "90%"};
  for (int i = 0; i < 5; i++) {
    chunk += "<button name='val' value='" + String(i) + "' class='" +
             (cfg.brightnessMode == i ? "on" : "sec") + "'>" + bLabels[i] + "</button>";
  }
  chunk += "</form></div>";
  _server.sendContent(chunk);

  // Card 2: City & Preferences
  chunk = "<div class='card'><h2>" + String(en ? "City &amp; Preferences" : "Cidade &amp; Prefer&ecirc;ncias") + "</h2>";
  chunk += "<label>" + String(en ? "Search city (uses phone internet)" : "Buscar cidade (requer internet no celular)") + "</label>";
  chunk += "<div class='row'><input id='q' placeholder='" + String(en ? "e.g. London, New York, Tokyo" : "Ex: Lisboa, S&atilde;o Paulo, Paris") + "'>";
  chunk += "<button type='button' class='sec' style='flex:0 0 auto;margin-top:0' onclick='findCity()'>" + String(en ? "Search" : "Buscar") + "</button></div>";
  chunk += "<div id='res' style='font-size:13px;color:#8cc8ff;margin-top:6px'></div>";
  chunk += "<form method='POST' action='/save-settings'>";
  chunk += "<label>" + String(en ? "City Name" : "Nome da Cidade") + "</label><input id='city' name='city' value='" + htmlEscape(cfg.cityName) + "'>";
  chunk += "<div class='row'><div><label>Latitude</label><input id='lat' name='lat' value='" + String(cfg.lat, 4) + "'></div>";
  chunk += "<div><label>Longitude</label><input id='lon' name='lon' value='" + String(cfg.lon, 4) + "'></div></div>";
  chunk += "<label>" + String(en ? "POSIX Timezone (leave blank for auto)" : "Fuso POSIX (vazio = autom&aacute;tico)") + "</label>";
  chunk += "<input id='tz' name='tz' placeholder='Auto (Open-Meteo)' value='" + htmlEscape(cfg.tzInfo) + "'>";
  chunk += "<div class='row'><div><label>" + String(en ? "Page rotate (sec)" : "Troca de tela (seg)") + "</label>";
  chunk += "<input name='rot' type='number' min='3' max='120' value='" + String(cfg.rotateSec) + "'></div>";
  chunk += "<div style='display:flex;align-items:end;padding-bottom:8px'><label style='margin:0'>";
  chunk += "<input type='checkbox' name='paused' style='width:auto;margin-right:6px' " + String(cfg.paused ? "checked" : "") + ">";
  chunk += String(en ? "Pause rotation" : "Pausar rota&ccedil;&atilde;o") + "</label></div></div>";
  chunk += "<input type='hidden' name='lang' value='" + String(cfg.lang) + "'>";
  chunk += "<input type='hidden' name='units' value='" + String(cfg.useImperial ? "imperial" : "metric") + "'>";
  chunk += "<input type='hidden' name='bmode' value='" + String(cfg.brightnessMode) + "'>";
  chunk += "<button type='submit' style='width:100%'>" + String(en ? "Save Settings" : "Salvar Configura&ccedil;&otilde;es") + "</button></form></div>";
  _server.sendContent(chunk);

  // Card 3: Saved Wi-Fi Networks
  chunk = "<div class='card'><h2>" + String(en ? "Saved Wi-Fi Networks (Home / Phone)" : "Redes Wi-Fi Salvas (Casa / Celular)") + "</h2>";
  for (int i = 0; i < MAX_WIFI_SLOTS; i++) {
    chunk += "<div class='slot'><span><b>#" + String(i + 1) + "</b> " +
             (cfg.wifiSsid[i].length() ? htmlEscape(cfg.wifiSsid[i])
                                       : String(en ? "<i style='color:#6b82a6'>empty</i>" : "<i style='color:#6b82a6'>vazio</i>")) +
             "</span>";
    if (cfg.wifiSsid[i].length()) {
      chunk += "<form method='POST' action='/delete-wifi' style='margin:0'><input type='hidden' name='slot' value='" + String(i) +
               "'><button class='del' style='margin:0'>X</button></form>";
    }
    chunk += "</div>";
  }
  chunk += "<button type='button' class='sec' style='width:100%' onclick='scanWifi()'>" +
           String(en ? "Scan nearby Wi-Fi networks" : "Procurar redes Wi-Fi pr&oacute;ximas") + "</button>";
  chunk += "<select id='found' style='margin-top:8px;display:none' onchange=\"document.getElementById('ssid').value=this.value\"></select>";
  chunk += "<form method='POST' action='/save-wifi'><label>Slot (1–4)</label><select name='slot'>"
           "<option value='0'>Slot 1</option><option value='1' selected>Slot 2 (Hotspot)</option>"
           "<option value='2'>Slot 3</option><option value='3'>Slot 4</option></select>";
  chunk += "<label>SSID</label><input id='ssid' name='ssid' placeholder='" + String(en ? "Wi-Fi or Phone Hotspot" : "Nome do Wi-Fi ou Hotspot") + "'>";
  chunk += "<label>" + String(en ? "Password" : "Senha") + "</label><input name='pass' type='password'>";
  chunk += "<div class='row'><button type='submit'>" + String(en ? "Save Network" : "Salvar Rede") + "</button>";
  chunk += "<button type='submit' name='reboot' value='1' class='on'>" + String(en ? "Save &amp; Connect" : "Salvar e Conectar") + "</button></div></form></div>";
  _server.sendContent(chunk);

  // Card 4: Firmware OTA Update
  chunk = "<div class='card'><h2>" + String(en ? "Firmware Update (OTA)" : "Atualiza&ccedil;&atilde;o OTA") + "</h2>";
  chunk += "<form method='POST' action='/update' enctype='multipart/form-data'>";
  chunk += "<input type='file' name='firmware' accept='.bin' required>";
  chunk += "<button type='submit' class='sec' style='width:100%'>" + String(en ? "Upload .bin Firmware" : "Enviar Firmware .bin") + "</button></form>";
  chunk += "<div class='hint'>" + String(en ? "Requires an OTA partition scheme (e.g., Minimal SPIFFS)."
                                            : "Requer parti&ccedil;&atilde;o com OTA (ex: Minimal SPIFFS).") +
           "</div></div>";
  _server.sendContent(chunk);

  _server.sendContent_P(HTML_SCRIPT);
  _server.sendContent("");
}
