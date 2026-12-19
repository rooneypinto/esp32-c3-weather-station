#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#if __has_include("secrets.h")
  #include "secrets.h"
#endif

#ifndef DEFAULT_WIFI_SSID
  #define DEFAULT_WIFI_SSID ""
#endif
#ifndef DEFAULT_WIFI_PASS
  #define DEFAULT_WIFI_PASS ""
#endif

constexpr int MAX_WIFI_SLOTS = 4;

struct AppConfig {
  String wifiSsid[MAX_WIFI_SLOTS];
  String wifiPass[MAX_WIFI_SLOTS];
  String cityName = "Berdorf";
  float lat = 49.82f;
  float lon = 6.35f;
  String tzInfo = "CET-1CEST,M3.5.0,M10.5.0/3";
  bool langEn = true;          // true = English (default), false = Portuguese
  uint8_t brightnessMode = 0;  // 0=Auto, 1=15%, 2=35%, 3=65%, 4=90%
  uint16_t rotateSec = 8;
  bool paused = false;
};

struct PortalCallbacks {
  void (*onSettingsChanged)(bool locationChanged) = nullptr;
  void (*onPageAction)(int action, int value) = nullptr; // 0=next, 1=prev, 2=setPage, 3=togglePause, 4=setBright, 5=setLang
  void (*onEnterSetupAP)() = nullptr;
};

class ConfigPortal {
public:
  AppConfig cfg;
  bool apMode = false;

  void load() {
    Preferences p;
    p.begin("climapro", true);
    bool initialized = p.getBool("init", false);
    if (!initialized) {
      p.end();
      String defSsid = DEFAULT_WIFI_SSID;
      String defPass = DEFAULT_WIFI_PASS;
      if (defSsid != "YOUR_WIFI_SSID" && defSsid != "INSIRA_SEU_WIFI_AQUI") {
        cfg.wifiSsid[0] = defSsid;
        cfg.wifiPass[0] = defPass;
      }
      save();
      return;
    }

    for (int i = 0; i < MAX_WIFI_SLOTS; i++) {
      cfg.wifiSsid[i] = p.getString(("s" + String(i)).c_str(), "");
      cfg.wifiPass[i] = p.getString(("p" + String(i)).c_str(), "");
    }
    cfg.cityName       = p.getString("city", "Berdorf");
    cfg.lat            = p.getFloat("lat", 49.82f);
    cfg.lon            = p.getFloat("lon", 6.35f);
    cfg.tzInfo         = p.getString("tz", "CET-1CEST,M3.5.0,M10.5.0/3");
    cfg.langEn         = p.getBool("langEn", true);
    cfg.brightnessMode = p.getUChar("bmode", 0);
    cfg.rotateSec      = p.getUShort("rot", 8);
    cfg.paused         = p.getBool("pause", false);
    p.end();
  }

  void save() {
    Preferences p;
    p.begin("climapro", false);
    p.putBool("init", true);
    for (int i = 0; i < MAX_WIFI_SLOTS; i++) {
      p.putString(("s" + String(i)).c_str(), cfg.wifiSsid[i]);
      p.putString(("p" + String(i)).c_str(), cfg.wifiPass[i]);
    }
    p.putString("city", cfg.cityName);
    p.putFloat("lat", cfg.lat);
    p.putFloat("lon", cfg.lon);
    p.putString("tz", cfg.tzInfo);
    p.putBool("langEn", cfg.langEn);
    p.putUChar("bmode", cfg.brightnessMode);
    p.putUShort("rot", cfg.rotateSec);
    p.putBool("pause", cfg.paused);
    p.end();
  }

  bool connectSavedWiFi(void (*onStatus)(const char*, const char*) = nullptr) {
    apMode = false;
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(true, true);
    delay(150);

    if (onStatus) onStatus(cfg.langEn ? "Scanning" : "Procurando", cfg.langEn ? "Wi-Fi networks..." : "redes Wi-Fi...");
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

    if (bestSlot >= 0) {
      if (tryConnectSlot(bestSlot, onStatus)) return true;
    }

    for (int s = 0; s < MAX_WIFI_SLOTS; s++) {
      if (s == bestSlot || cfg.wifiSsid[s].length() == 0) continue;
      if (tryConnectSlot(s, onStatus)) return true;
    }
    return false;
  }

  void startWebServer(const PortalCallbacks &cbs) {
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

  void startSetupAP(const PortalCallbacks &cbs) {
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

  void handleClient() {
    if (apMode) _dns.processNextRequest();
    _server.handleClient();
  }

private:
  WebServer _server{80};
  DNSServer _dns;
  PortalCallbacks _cbs;

  bool tryConnectSlot(int slot, void (*onStatus)(const char*, const char*)) {
    Serial.printf("Connecting to '%s'...\n", cfg.wifiSsid[slot].c_str());
    if (onStatus) onStatus(cfg.langEn ? "Connecting:" : "Conectando:", cfg.wifiSsid[slot].c_str());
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

  static String htmlEscape(const String &s) {
    String out;
    out.reserve(s.length() + 8);
    for (size_t i = 0; i < s.length(); i++) {
      char c = s[i];
      if (c == '&') out += "&amp;";
      else if (c == '<') out += "&lt;";
      else if (c == '>') out += "&gt;";
      else if (c == '"') out += "&quot;";
      else out += c;
    }
    return out;
  }

  void setupRoutes() {
    _server.on("/", HTTP_GET, [this]() { sendMainPage(); });
    _server.on("/generate_204", HTTP_GET, [this]() { sendMainPage(); });
    _server.on("/hotspot-detect.html", HTTP_GET, [this]() { sendMainPage(); });
    _server.onNotFound([this]() { sendMainPage(); });

    _server.on("/api/scan", HTTP_GET, [this]() {
      int n = WiFi.scanNetworks(false, false);
      String json = "[";
      for (int i = 0; i < n; i++) {
        if (i > 0) json += ",";
        String s = WiFi.SSID(i);
        s.replace("\\", "\\\\");
        s.replace("\"", "\\\"");
        json += "{\"ssid\":\"" + s + "\",\"rssi\":" + String(WiFi.RSSI(i)) + "}";
      }
      json += "]";
      WiFi.scanDelete();
      _server.send(200, "application/json", json);
    });

    _server.on("/save-settings", HTTP_POST, [this]() {
      bool locChanged = false;
      if (_server.hasArg("city")) {
        String c = _server.arg("city");
        c.trim();
        if (c.length() > 0 && c != cfg.cityName) { cfg.cityName = c; locChanged = true; }
      }
      if (_server.hasArg("lat")) {
        float v = _server.arg("lat").toFloat();
        if (fabsf(v - cfg.lat) > 0.0001f) { cfg.lat = v; locChanged = true; }
      }
      if (_server.hasArg("lon")) {
        float v = _server.arg("lon").toFloat();
        if (fabsf(v - cfg.lon) > 0.0001f) { cfg.lon = v; locChanged = true; }
      }
      if (_server.hasArg("tz")) {
        String t = _server.arg("tz");
        t.trim();
        if (t.length() > 0 && t != cfg.tzInfo) { cfg.tzInfo = t; locChanged = true; }
      }
      if (_server.hasArg("lang")) {
        cfg.langEn = (_server.arg("lang") == "en");
      }
      if (_server.hasArg("bmode")) {
        cfg.brightnessMode = (uint8_t)constrain(_server.arg("bmode").toInt(), 0, 4);
      }
      if (_server.hasArg("rot")) {
        cfg.rotateSec = (uint16_t)constrain(_server.arg("rot").toInt(), 3, 120);
      }
      cfg.paused = _server.hasArg("paused");
      save();
      if (_cbs.onSettingsChanged) _cbs.onSettingsChanged(locChanged);
      _server.sendHeader("Location", "/");
      _server.send(303);
    });

    _server.on("/save-wifi", HTTP_POST, [this]() {
      int slot = constrain(_server.arg("slot").toInt(), 0, MAX_WIFI_SLOTS - 1);
      String s = _server.arg("ssid"); s.trim();
      String pw = _server.arg("pass");
      if (s.length() > 0) {
        cfg.wifiSsid[slot] = s;
        cfg.wifiPass[slot] = pw;
        save();
      }
      if (_server.hasArg("reboot")) {
        _server.send(200, "text/html",
          cfg.langEn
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
      save();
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
        save();
        _cbs.onPageAction(3, cfg.paused ? 1 : 0);
      }
      else if (cmd == "bright" && _cbs.onPageAction) {
        cfg.brightnessMode = (uint8_t)constrain(val, 0, 4);
        save();
        _cbs.onPageAction(4, cfg.brightnessMode);
      }
      else if (cmd == "lang" && _cbs.onPageAction) {
        cfg.langEn = (val == 1);
        save();
        _cbs.onPageAction(5, val);
      }
      else if (cmd == "reboot") {
        _server.send(200, "text/plain", "OK");
        delay(400);
        ESP.restart();
        return;
      }
      _server.sendHeader("Location", "/");
      _server.send(303);
    });
  }

  void sendMainPage() {
    bool en = cfg.langEn;
    String h;
    h.reserve(6800);
    h += F("<!DOCTYPE html><html><head><meta charset='utf-8'>"
           "<meta name='viewport' content='width=device-width,initial-scale=1'>"
           "<title>ClimaPro ESP32</title><style>"
           "*{box-sizing:border-box}body{margin:0;padding:16px;font-family:-apple-system,BlinkMacSystemFont,sans-serif;"
           "background:#0b132b;color:#dce6f2;max-width:520px;margin:auto}"
           "h1{font-size:22px;margin:4px 0 10px;color:#fff}h2{font-size:15px;color:#7cc6fe;margin:0 0 10px;text-transform:uppercase;letter-spacing:.5px}"
           ".card{background:#15223d;border:1px solid #2b4168;border-radius:14px;padding:14px;margin-bottom:14px}"
           "label{display:block;font-size:13px;color:#9db4d4;margin:8px 0 4px}"
           "input,select{width:100%;padding:10px;border-radius:9px;border:1px solid #35507c;background:#0e1930;color:#eef4fb;font-size:15px}"
           ".row{display:flex;gap:8px;flex-wrap:wrap}.row>*{flex:1;min-width:74px}"
           "button{padding:10px 10px;border:none;border-radius:9px;background:#2a7de1;color:#fff;font-weight:600;font-size:13px;cursor:pointer;margin-top:8px}"
           "button.sec{background:#23375a}button.on{background:#2ea86a}button.del{background:#9e3340;flex:0 0 auto;padding:8px 12px}"
           ".pill{display:inline-block;padding:4px 10px;border-radius:99px;font-size:12px;background:#1e355a;color:#9bd2ff;margin-bottom:10px}"
           ".slot{display:flex;align-items:center;justify-content:space-between;background:#0e1930;padding:8px 10px;border-radius:9px;margin-bottom:6px}"
           "</style></head><body>");

    h += F("<h1>ClimaPro ESP32-C3</h1>");
    if (apMode) {
      h += en ? F("<div class='pill'>Setup Mode (AP): 192.168.4.1</div>")
              : F("<div class='pill'>Modo Configura&ccedil;&atilde;o (AP): 192.168.4.1</div>");
    } else {
      h += "<div class='pill'>Wi-Fi: " + htmlEscape(WiFi.SSID()) + " &bull; " + WiFi.localIP().toString() + "</div>";
    }

    // Quick Controls & Language (EN / PT)
    h += "<div class='card'><h2>" + String(en ? "Quick Controls" : "Controle R&aacute;pido") + "</h2>";
    h += F("<form method='POST' action='/action' class='row'><input type='hidden' name='cmd' value='lang'>");
    h += "<button name='val' value='0' class='" + String(!en ? "on" : "sec") + "'>Portugu&ecirc;s</button>";
    h += "<button name='val' value='1' class='" + String(en ? "on" : "sec") + "'>English</button></form>";

    h += F("<form method='POST' action='/action' class='row'>");
    h += "<button name='cmd' value='prev' class='sec'>" + String(en ? "&laquo; Prev" : "&laquo; Anterior") + "</button>";
    h += "<button name='cmd' value='pause' class='" + String(cfg.paused ? "on" : "sec") + "'>" +
         String(cfg.paused ? (en ? "Resume" : "Retomar") : (en ? "Pause" : "Pausar")) + "</button>";
    h += "<button name='cmd' value='next' class='sec'>" + String(en ? "Next &raquo;" : "Pr&oacute;xima &raquo;") + "</button></form>";

    h += F("<form method='POST' action='/action' class='row'><input type='hidden' name='cmd' value='page'>");
    h += "<button name='val' value='0' class='sec'>" + String(en ? "1 Now" : "1 Clima") + "</button>";
    h += "<button name='val' value='1' class='sec'>2 12h</button>";
    h += "<button name='val' value='2' class='sec'>" + String(en ? "3 Sun" : "3 Sol") + "</button>";
    h += "<button name='val' value='3' class='sec'>" + String(en ? "4 Risks" : "4 Riscos") + "</button>";
    h += "<button name='val' value='4' class='sec'>" + String(en ? "5 Air" : "5 Ar") + "</button>";
    h += "<button name='val' value='5' class='sec'>" + String(en ? "6 3-Day" : "6 3 Dias") + "</button></form>";

    h += "<label>" + String(en ? "Screen Brightness" : "Brilho da tela") + "</label>";
    h += F("<form method='POST' action='/action' class='row'><input type='hidden' name='cmd' value='bright'>");
    const char* bLabels[5] = {"Auto", "15%", "35%", "65%", "90%"};
    for (int i = 0; i < 5; i++) {
      h += "<button name='val' value='" + String(i) + "' class='" + (cfg.brightnessMode == i ? "on" : "sec") + "'>" + bLabels[i] + "</button>";
    }
    h += F("</form></div>");

    // Location & Preferences
    h += "<div class='card'><h2>" + String(en ? "City &amp; Preferences" : "Cidade &amp; Prefer&ecirc;ncias") + "</h2>";
    h += "<label>" + String(en ? "Search city (uses phone internet)" : "Buscar cidade (requer internet no celular)") + "</label>";
    h += "<div class='row'><input id='q' placeholder='" + String(en ? "e.g. London, New York, Tokyo" : "Ex: Lisboa, S&atilde;o Paulo, Paris") + "'>";
    h += "<button type='button' class='sec' style='flex:0 0 auto;margin-top:0' onclick='findCity()'>" + String(en ? "Search" : "Buscar") + "</button></div>";
    h += F("<div id='res' style='font-size:13px;color:#8cc8ff;margin-top:6px'></div>"
           "<form method='POST' action='/save-settings'>");
    h += "<label>" + String(en ? "City Name" : "Nome da Cidade") + "</label><input id='city' name='city' value='" + htmlEscape(cfg.cityName) + "'>";
    h += "<div class='row'><div><label>Latitude</label><input id='lat' name='lat' value='" + String(cfg.lat, 4) + "'></div>";
    h += "<div><label>Longitude</label><input id='lon' name='lon' value='" + String(cfg.lon, 4) + "'></div></div>";
    h += "<label>" + String(en ? "POSIX Timezone" : "Fuso Hor&aacute;rio POSIX") + "</label><input name='tz' value='" + htmlEscape(cfg.tzInfo) + "'>";
    h += "<div class='row'><div><label>" + String(en ? "Page rotate (sec)" : "Troca de tela (seg)") + "</label><input name='rot' type='number' min='3' max='120' value='" + String(cfg.rotateSec) + "'></div>";
    h += "<div style='display:flex;align-items:end;padding-bottom:8px'><label style='margin:0'><input type='checkbox' name='paused' style='width:auto;margin-right:6px' " +
         String(cfg.paused ? "checked" : "") + ">" + String(en ? "Pause rotation" : "Pausar rota&ccedil;&atilde;o") + "</label></div></div>";
    h += "<input type='hidden' name='lang' value='" + String(en ? "en" : "pt") + "'>";
    h += "<input type='hidden' name='bmode' value='" + String(cfg.brightnessMode) + "'>";
    h += "<button type='submit' style='width:100%'>" + String(en ? "Save Settings" : "Salvar Configura&ccedil;&otilde;es") + "</button></form></div>";

    // Saved Wi-Fi Networks
    h += "<div class='card'><h2>" + String(en ? "Saved Wi-Fi Networks (Home / Phone)" : "Redes Wi-Fi Salvas (Casa / Celular)") + "</h2>";
    for (int i = 0; i < MAX_WIFI_SLOTS; i++) {
      h += "<div class='slot'><span><b>#" + String(i + 1) + "</b> " +
           (cfg.wifiSsid[i].length() ? htmlEscape(cfg.wifiSsid[i]) : String(en ? "<i style='color:#6b82a6'>empty</i>" : "<i style='color:#6b82a6'>vazio</i>")) + "</span>";
      if (cfg.wifiSsid[i].length()) {
        h += "<form method='POST' action='/delete-wifi' style='margin:0'><input type='hidden' name='slot' value='" + String(i) +
             "'><button class='del' style='margin:0'>X</button></form>";
      }
      h += "</div>";
    }

    h += "<button type='button' class='sec' style='width:100%' onclick='scanWifi()'>" +
         String(en ? "Scan nearby Wi-Fi networks" : "Procurar redes Wi-Fi pr&oacute;ximas") + "</button>";
    h += F("<select id='found' style='margin-top:8px;display:none' onchange=\"document.getElementById('ssid').value=this.value\"></select>"
           "<form method='POST' action='/save-wifi'><label>Slot (1–4)</label><select name='slot'>"
           "<option value='0'>Slot 1</option><option value='1' selected>Slot 2 (Hotspot)</option>"
           "<option value='2'>Slot 3</option><option value='3'>Slot 4</option></select>");
    h += "<label>SSID</label><input id='ssid' name='ssid' placeholder='" + String(en ? "Wi-Fi or Phone Hotspot" : "Nome do Wi-Fi ou Hotspot") + "'>";
    h += "<label>" + String(en ? "Password" : "Senha") + "</label><input name='pass' type='password'>";
    h += "<div class='row'><button type='submit'>" + String(en ? "Save Network" : "Salvar Rede") + "</button>";
    h += "<button type='submit' name='reboot' value='1' class='on'>" + String(en ? "Save &amp; Connect" : "Salvar e Conectar") + "</button></div></form></div>";

    h += F("<script>"
           "async function scanWifi(){"
           "const sel=document.getElementById('found');sel.style.display='block';sel.innerHTML='<option>...</option>';"
           "const r=await fetch('/api/scan');const list=await r.json();"
           "sel.innerHTML='<option value=\"\">-- Wi-Fi --</option>';"
           "list.forEach(n=>{const o=document.createElement('option');o.value=n.ssid;o.text=n.ssid+' ('+n.rssi+' dBm)';sel.appendChild(o);});}"
           "async function findCity(){"
           "const q=document.getElementById('q').value.trim();if(!q)return;"
           "const box=document.getElementById('res');box.textContent='...';"
           "try{const r=await fetch('https://geocoding-api.open-meteo.com/v1/search?count=1&name='+encodeURIComponent(q));"
           "const d=await r.json();if(d.results&&d.results[0]){const c=d.results[0];"
           "document.getElementById('city').value=c.name;document.getElementById('lat').value=c.latitude.toFixed(4);"
           "document.getElementById('lon').value=c.longitude.toFixed(4);"
           "box.textContent=c.name+', '+(c.country||'');}"
           "else{box.textContent='Not found';}}catch(e){box.textContent='Offline';}}"
           "</script></body></html>");

    _server.send(200, "text/html", h);
  }
};
