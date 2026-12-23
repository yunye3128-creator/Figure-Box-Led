// SPDX-License-Identifier: MIT
// Copyright (c) 2026 li303

#include "WebRouter.h"
#include "StateManager.h"
#include "Diag.h"
#include <esp_wifi.h>

static void applyWifiTxPower() {
  esp_wifi_set_max_tx_power(34);
}

WebRouter::WebRouter(HalLed& led, Effects& effects)
    : _led(led), _effects(effects), _server(80) {}

void WebRouter::startAp(const char* apPwd) {
  WiFi.mode(WIFI_AP_STA);
  applyWifiTxPower();
  if (apPwd && apPwd[0]) WiFi.softAP(_apSsid.c_str(), apPwd);
  else WiFi.softAP(_apSsid.c_str());
  _provisioning = true;
  StateManager::instance().setStaConnecting(false);
  StateManager::instance().setWifiProvisioning(true);
  StateManager::instance().setApInfo(_apSsid.c_str(), WiFi.softAPIP().toString().c_str());
  if (!_dnsRunning) {
    _dns.start(53, "*", WiFi.softAPIP());
    _dnsRunning = true;
  }
}

bool WebRouter::hasConnMode() const { return _hasConnMode; }
uint8_t WebRouter::connMode() const { return _connMode; }
bool WebRouter::isWifiMode() const { return _hasConnMode && _connMode == CONN_MODE_WIFI; }
const char* WebRouter::connModeName() const { return _connMode == CONN_MODE_WIFI ? "wifi" : "ble"; }

bool WebRouter::setConnMode(uint8_t mode) {
  if (mode != CONN_MODE_BLE && mode != CONN_MODE_WIFI) return false;
  _prefs.putInt("mode", (int)mode);
  _connMode = mode;
  _hasConnMode = true;
  return true;
}

void WebRouter::switchConnMode(uint8_t mode, bool clearWifi) {
  if (mode != CONN_MODE_BLE && mode != CONN_MODE_WIFI) return;
  if (clearWifi) {
    _prefs.putString("ssid", "");
    _prefs.putString("pwd", "");
  }
  _prefs.putInt("mode", (int)mode);
  _prefs.end();
  delay(80);
  ESP.restart();
}

void WebRouter::startUdpDiscovery() {
  if (_udpStarted) {
    _udp.stop();
    _udpStarted = false;
  }
  if (_udp.begin(8766)) _udpStarted = true;
}

void WebRouter::stopUdpDiscovery() {
  if (_udpStarted) {
    _udp.stop();
    _udpStarted = false;
  }
}

String WebRouter::buildDiscoveryReply() const {
  bool sta = (WiFi.status() == WL_CONNECTED);
  String ip = sta ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
  String id = _apSsid;
  int us = id.lastIndexOf('_');
  if (us >= 0 && us + 1 < (int)id.length()) id = String("ShowBox-") + id.substring(us + 1);
  String apIp = (WiFi.getMode() == WIFI_AP || WiFi.getMode() == WIFI_AP_STA) ? WiFi.softAPIP().toString() : "";
  if (apIp == "0.0.0.0") apIp = "";
  String s = String("{\"showbox\":1,\"id\":\"") + id +
             "\",\"name\":\"ShowBox\",\"fw\":\"2.2.0\",\"ip\":\"" + ip +
             "\",\"port\":80,\"connMode\":\"" + connModeName() +
             "\",\"staConnected\":" + (sta ? "true" : "false") +
             ",\"provisioning\":" + (_provisioning ? "true" : "false") +
             ",\"apSsid\":\"" + _apSsid + "\",\"apIp\":\"" + apIp + "\"}";
  return s;
}

void WebRouter::handleUdpDiscovery() {
  if (!_udpStarted) return;
  int sz = _udp.parsePacket();
  if (sz <= 0) return;
  char buf[48];
  int len = _udp.read(buf, sizeof(buf) - 1);
  if (len <= 0) return;
  buf[len] = 0;
  if (strncmp(buf, "SHOWBOX_DISCOVER", 16) != 0) return;
  String reply = buildDiscoveryReply();
  _udp.beginPacket(_udp.remoteIP(), _udp.remotePort());
  _udp.write((const uint8_t*)reply.c_str(), reply.length());
  _udp.endPacket();
}

void WebRouter::begin(const char* apNameBase, const char* apPwd) {
  _prefs.begin("wifi", false);
  String ssid = _prefs.getString("ssid", "");
  String pwd = _prefs.getString("pwd", "");
  int savedMode = _prefs.getInt("mode", -1);
  _hasConnMode = (savedMode == (int)CONN_MODE_BLE || savedMode == (int)CONN_MODE_WIFI);
  _connMode = (savedMode == (int)CONN_MODE_WIFI) ? CONN_MODE_WIFI : CONN_MODE_BLE;

  uint64_t mac = ESP.getEfuseMac();
  char suf[5];
  snprintf(suf, sizeof(suf), "%04X", (uint16_t)(mac & 0xFFFF));
  _apSsid = String(apNameBase) + "_" + String(suf);

  if (isWifiMode()) {
    _server.on("/", HTTP_ANY, [this]() {
      if (_server.method() == HTTP_OPTIONS) {
        sendApiCors();
        _server.send(204, "text/plain", "");
        return;
      }
      sendApiCors();
      _server.send(200, "application/json", "{\"ok\":true,\"name\":\"ShowBox\",\"api\":\"/api/status\"}");
    });
    _server.on("/api/status", HTTP_ANY, [this]() { handleApiStatus(); });
    _server.on("/api/diag", HTTP_ANY, [this]() { handleApiDiag(); });
    _server.on("/api/light", HTTP_ANY, [this]() { handleApiLight(); });
    _server.on("/api/effect", HTTP_ANY, [this]() { handleApiEffect(); });
    _server.on("/api/power", HTTP_ANY, [this]() { handleApiPower(); });
    _server.on("/api/config", HTTP_ANY, [this]() { handleApiConfig(); });
    _server.on("/api/turntable", HTTP_ANY, [this]() { handleApiTurntable(); });
    _server.on("/api/scene/save", HTTP_ANY, [this]() { handleApiSceneSave(); });
    _server.on("/api/scene/apply", HTTP_ANY, [this]() { handleApiSceneApply(); });
    _server.on("/api/wifi/status", HTTP_ANY, [this]() { handleApiWifiStatus(); });
    _server.on("/api/wifi/scan", HTTP_ANY, [this]() { handleApiWifiScan(); });
    _server.on("/api/wifi/config", HTTP_ANY, [this]() { handleApiWifiConfig(); });
    _server.on("/api/wifi/forget", HTTP_ANY, [this]() { handleApiWifiForget(); });
    _server.onNotFound([this]() { _server.send(404, "application/json", "{\"error\":\"not_found\"}"); });
  }

  if (!isWifiMode()) {
    // 首次开机未选择，或蓝牙模式：不初始化 WiFi / WebServer / UDP 发现，
    // BLE 与 WiFi 远程通道完全解耦（蓝牙模式只需要 BLE）。
    _provisioning = false;
    StateManager::instance().setWifiProvisioning(false);
    StateManager::instance().setStaConnecting(false);
    StateManager::instance().setStaFail(0, false);
    StateManager::instance().setApInfo("", "");
  } else {
    // WiFi 模式：不启用 BLE；无凭据时开启 AP 配网热点，有凭据先尝试联网，失败再回退热点。
    if (ssid.length() > 0) {
      _provisioning = false;
      StateManager::instance().setWifiProvisioning(false);
      WiFi.mode(WIFI_STA);
      applyWifiTxPower();
      WiFi.begin(ssid.c_str(), pwd.c_str());
      _staConnecting = true;
      _staStartMs = millis();
      StateManager::instance().setStaConnecting(true);
      StateManager::instance().setStaFail(0, false);
    } else {
      startAp(apPwd);
    }
    _server.begin();
  }

  Preferences sp;
  if (sp.begin("scene", true)) {
    uint8_t last = sp.getUChar("last", 0);
    bool lastOk = (last >= 1 && last <= 4);
    if (lastOk) {
      char k[20];
      snprintf(k, sizeof(k), "s%u_ok", (unsigned)last);
      lastOk = sp.getBool(k, false);
    }
    sp.end();
    if (lastOk) applyScene(last);
  }
}

void WebRouter::handle() {
  if (!isWifiMode()) return;
  _server.handleClient();
  bool staReady = (WiFi.status() == WL_CONNECTED);
  bool apReady = (WiFi.getMode() == WIFI_AP || WiFi.getMode() == WIFI_AP_STA) &&
                 (WiFi.softAPIP() != IPAddress(0, 0, 0, 0));
  if ((staReady || apReady) && !_udpStarted) startUdpDiscovery();
  if (_udpStarted) handleUdpDiscovery();
  if (_dnsRunning) _dns.processNextRequest();

  if (WiFi.status() == WL_CONNECTED) {
    if (!_mdnsStarted) {
      if (MDNS.begin("esp32c3-led")) {
        MDNS.addService("http", "tcp", 80);
        _mdnsStarted = true;
      }
    }
    if (_dnsRunning && !_provisioning) {
      _dns.stop();
      _dnsRunning = false;
    }
    char ip[24]; strncpy(ip, WiFi.localIP().toString().c_str(), sizeof(ip)-1); ip[sizeof(ip)-1]=0;
    StateManager::instance().setStaConnected(true, ip);
  } else {
    if (_mdnsStarted) {
      MDNS.end();
      _mdnsStarted = false;
    }
    StateManager::instance().setStaConnected(false, nullptr);
  }

  if (_staFinalizePending && (millis() >= _staFinalizeAtMs)) {
    _provisioning = false;
    StateManager::instance().setWifiProvisioning(false);
    if (_dnsRunning) {
      _dns.stop();
      _dnsRunning = false;
    }
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    applyWifiTxPower();
    StateManager::instance().setApInfo("", "");
    _staFinalizePending = false;
    stopUdpDiscovery();
    startUdpDiscovery();
  }

  if (_timeSyncPending && (WiFi.status() == WL_CONNECTED)) {
    if (!_ntpStarted) {
      configTime(8 * 3600, 0, "ntp.aliyun.com", "pool.ntp.org", "time.nist.gov");
      _ntpStarted = true;
      _ntpStartMs = millis();
    }
    struct tm t;
    if (getLocalTime(&t, 0) && (t.tm_year + 1900) >= 2022) {
      _timeSynced = true;
      _timeSyncPending = false;
      _ntpStarted = false;
    } else if ((millis() - _ntpStartMs) >= 15000U) {
      _timeSyncPending = false;
      _ntpStarted = false;
    }
  }

  if (_staConnecting) {
    if (WiFi.status() == WL_CONNECTED) {
      _staConnecting = false;
      _staFinalizePending = true;
      _staFinalizeAtMs = millis() + 3500;
      _timeSyncPending = true;
      _ntpStarted = false;
      _staLastFailMs = 0;
      _staLastFailCode = 0;
      StateManager::instance().setStaConnecting(false);
      StateManager::instance().setStaFail(0, false);
    } else if ((millis() - _staStartMs) >= _staTimeoutMs) {
      _staConnecting = false;
      _staLastFailMs = millis();
      _staLastFailCode = (int)WiFi.status();
      StateManager::instance().setStaConnecting(false);
      StateManager::instance().setStaFail(_staLastFailCode, true);
      bool apUp = (WiFi.getMode() == WIFI_AP_STA || WiFi.getMode() == WIFI_AP) &&
                  WiFi.softAPIP() != IPAddress(0, 0, 0, 0);
      WiFi.disconnect(!apUp);
      if (!apUp) {
        startAp(nullptr);
      } else {
        _provisioning = true;
        StateManager::instance().setWifiProvisioning(true);
        StateManager::instance().setApInfo(_apSsid.c_str(), WiFi.softAPIP().toString().c_str());
      }
      if (!_dnsRunning) {
        _dns.start(53, "*", WiFi.softAPIP());
        _dnsRunning = true;
      }
    }
  }
}

bool WebRouter::isProvisioning() const { return _provisioning; }
bool WebRouter::isStaConnected() const { return WiFi.status() == WL_CONNECTED; }

void WebRouter::reprovision() {
  if (!isWifiMode()) return;
  _prefs.putString("ssid", "");
  _prefs.putString("pwd", "");
  _staConnecting = false;
  _staFinalizePending = false;
  _staLastFailMs = 0;
  _staLastFailCode = 0;
  StateManager::instance().setStaConnecting(false);
  StateManager::instance().setStaFail(0, false);
  bool apUp = (WiFi.getMode() == WIFI_AP_STA || WiFi.getMode() == WIFI_AP) &&
              WiFi.softAPIP() != IPAddress(0, 0, 0, 0);
  WiFi.disconnect(!apUp);
  if (!apUp) {
    startAp(nullptr);
  } else {
    _provisioning = true;
    StateManager::instance().setWifiProvisioning(true);
    StateManager::instance().setApInfo(_apSsid.c_str(), WiFi.softAPIP().toString().c_str());
  }
}

void WebRouter::wifiForget() {
  reprovision();
}

void WebRouter::getApSsid(char* out, size_t n) const {
  if (!out || n == 0) return;
  strncpy(out, _apSsid.c_str(), n - 1);
  out[n - 1] = 0;
  StateManager::instance().setApInfo(out, nullptr);
}

void WebRouter::getApIp(char* out, size_t n) const {
  if (!out || n == 0) return;
  String s = WiFi.softAPIP().toString();
  strncpy(out, s.c_str(), n - 1);
  out[n - 1] = 0;
  StateManager::instance().setApInfo(nullptr, out);
}

void WebRouter::getStaIp(char* out, size_t n) const {
  if (!out || n == 0) return;
  String s = WiFi.localIP().toString();
  strncpy(out, s.c_str(), n - 1);
  out[n - 1] = 0;
}

void WebRouter::handleApiWifiForget() {
  if (_server.method() == HTTP_OPTIONS) {
    sendApiCors();
    _server.send(204, "text/plain", "");
    return;
  }
  wifiForget();
  sendApiCors();
  _server.send(200, "application/json", "{\"ok\":true}");
}

String WebRouter::wifiStatusJson() const { return buildWifiStatusJson(); }

String WebRouter::wifiScanJson(uint8_t maxItems) {
  if (!isWifiMode()) return "{\"items\":[]}";
  int n = WiFi.scanNetworks(false, true);
  String s = "{\"items\":[";
  bool first = true;
  if (maxItems == 0) {
    for (int i = 0; i < n; ++i) {
      String ssid = WiFi.SSID(i);
      if (ssid.length() == 0) continue;
      ssid.replace("\\", "\\\\");
      ssid.replace("\"", "\\\"");
      int rssi = WiFi.RSSI(i);
      bool secure = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
      if (!first) s += ",";
      s += "{\"ssid\":\"" + ssid + "\",\"rssi\":" + String(rssi) +
           ",\"secure\":" + String(secure ? "true" : "false") + "}";
      first = false;
    }
  } else {
    uint8_t limit = maxItems > 8 ? 8 : maxItems;
    int chosen[8];
    uint8_t chosenCount = 0;
    while (chosenCount < limit) {
      int best = -1;
      int bestRssi = -1000;
      for (int i = 0; i < n; ++i) {
        bool used = false;
        for (uint8_t j = 0; j < chosenCount; ++j) {
          if (chosen[j] == i) { used = true; break; }
        }
        if (used) continue;
        String name = WiFi.SSID(i);
        if (name.length() == 0) continue;
        int r = WiFi.RSSI(i);
        if (best < 0 || r > bestRssi) { best = i; bestRssi = r; }
      }
      if (best < 0) break;
      chosen[chosenCount++] = best;
      String name = WiFi.SSID(best);
      name.replace("\\", "\\\\");
      name.replace("\"", "\\\"");
      bool sec = WiFi.encryptionType(best) != WIFI_AUTH_OPEN;
      String item = String("{\"ssid\":\"") + name + "\",\"rssi\":" + String(WiFi.RSSI(best)) +
                    ",\"secure\":" + (sec ? "true" : "false") + "}";
      if (s.length() + item.length() + 2 > 470) break;
      if (!first) s += ",";
      s += item;
      first = false;
    }
  }
  s += "]}";
  WiFi.scanDelete();
  return s;
}

bool WebRouter::wifiConfigure(const String& ssid, const String& pwd) {
  // WiFi 模式专属：蓝牙模式不初始化 WiFi，也不提供 WiFi 配网。
  if (!isWifiMode()) return false;
  if (ssid.length() == 0 || ssid.length() > 32) return false;
  if (pwd.length() > 64) return false;

  _prefs.putString("ssid", ssid);
  _prefs.putString("pwd", pwd);

  wifi_mode_t mode = WiFi.getMode();
  bool apActive = (mode == WIFI_AP || mode == WIFI_AP_STA) &&
                  (WiFi.softAPIP() != IPAddress(0, 0, 0, 0));
  if (!apActive) startAp(nullptr);
  WiFi.mode(WIFI_AP_STA);
  applyWifiTxPower();
  _provisioning = true;
  StateManager::instance().setWifiProvisioning(true);
  StateManager::instance().setApInfo(_apSsid.c_str(), WiFi.softAPIP().toString().c_str());
  if (!_dnsRunning) {
    _dns.start(53, "*", WiFi.softAPIP());
    _dnsRunning = true;
  }

  WiFi.begin(ssid.c_str(), pwd.c_str());
  _staConnecting = true;
  _staStartMs = millis();
  _staFinalizePending = false;
  _staLastFailMs = 0;
  _staLastFailCode = 0;
  StateManager::instance().setStaConnecting(true);
  StateManager::instance().setStaFail(0, false);
  return true;
}

String WebRouter::buildWifiStatusJson() const {
  bool connected = (WiFi.status() == WL_CONNECTED);
  bool connecting = _staConnecting;
  bool failed = (!connected && !connecting && _staLastFailMs != 0 && (millis() - _staLastFailMs) < 120000);

  String staIp = connected ? WiFi.localIP().toString() : "";
  String s = String("{\"provisioning\":") + (_provisioning ? "true" : "false") +
             ",\"connecting\":" + (connecting ? "true" : "false") +
             ",\"connected\":" + (connected ? "true" : "false") +
             ",\"failed\":" + (failed ? "true" : "false") +
             ",\"connMode\":\"" + connModeName() + "\"" +
             ",\"elapsedMs\":" + (connecting ? (millis() - _staStartMs) : 0) +
             ",\"timeoutMs\":" + _staTimeoutMs +
             ",\"failCode\":" + _staLastFailCode +
             ",\"staIp\":\"" + staIp + "\"}";
  return s;
}

void WebRouter::handleApiWifiStatus() {
  if (_server.method() == HTTP_OPTIONS) {
    sendApiCors();
    _server.send(204, "text/plain", "");
    return;
  }
  String s = buildWifiStatusJson();
  sendApiCors();
  _server.send(200, "application/json", s);
}

void WebRouter::handleApiWifiScan() {
  if (_server.method() == HTTP_OPTIONS) {
    sendApiCors();
    _server.send(204, "text/plain", "");
    return;
  }
  String s = wifiScanJson(0);
  sendApiCors();
  _server.send(200, "application/json", s);
}

void WebRouter::handleApiWifiConfig() {
  if (_server.method() == HTTP_OPTIONS) {
    sendApiCors();
    _server.send(204, "text/plain", "");
    return;
  }
  if (!_server.hasArg("ssid")) {
    sendApiCors();
    _server.send(400, "application/json", "{\"error\":\"missing ssid\"}");
    return;
  }
  String ssid = _server.arg("ssid");
  String pwd = _server.hasArg("pwd") ? _server.arg("pwd") : "";
  if (!wifiConfigure(ssid, pwd)) {
    sendApiCors();
    _server.send(400, "application/json", "{\"error\":\"bad ssid or pwd\"}");
    return;
  }
  sendApiCors();
  _server.send(200, "application/json", "{\"ok\":true}");
}

void WebRouter::handleApiStatus() {
  if (_server.method() == HTTP_OPTIONS) {
    sendApiCors();
    _server.send(204, "text/plain", "");
    return;
  }
  sendApiCors();
  String s = buildStateJson();
  _server.send(200, "application/json", s);
}

void WebRouter::handleApiDiag() {
  if (_server.method() == HTTP_OPTIONS) {
    sendApiCors();
    _server.send(204, "text/plain", "");
    return;
  }
  if (_server.hasArg("reset")) {
    Diag::instance().reset();
  }
  sendApiCors();
  _server.send(200, "application/json", Diag::instance().toJson());
}

void WebRouter::handleApiPower() {
  if (_server.method() == HTTP_OPTIONS) {
    sendApiCors();
    _server.send(204, "text/plain", "");
    return;
  }
  if (!_server.hasArg("state")) {
    sendApiCors();
    _server.send(400, "application/json", "{\"error\":\"missing_arg\"}");
    return;
  }
  String v = _server.arg("state");
  v.toLowerCase();
  if (v == "off") {
    StateManager::instance().setSoftOff(true);
  } else if (v == "on") {
    StateManager::instance().setSoftOff(false);
  } else if (v == "toggle") {
    const SystemState& s = StateManager::instance().get();
    StateManager::instance().setSoftOff(!s.softOff);
  } else {
    sendApiCors();
    _server.send(400, "application/json", "{\"error\":\"bad_state\"}");
    return;
  }
  sendApiCors();
  String s = buildStateJson();
  _server.send(200, "application/json", s);
}

void WebRouter::handleApiConfig() {
  if (_server.method() == HTTP_OPTIONS) {
    sendApiCors();
    _server.send(204, "text/plain", "");
    return;
  }
  if (!_server.hasArg("ssm") && !_server.hasArg("to") && !_server.hasArg("scrTo")) {
    sendApiCors();
    _server.send(400, "application/json", "{\"error\":\"missing_arg\"}");
    return;
  }
  if (_server.hasArg("ssm")) {
    int mode = _server.arg("ssm").toInt();
    if (mode < 0) mode = 0;
    if (mode > 3) mode = 3;
    StateManager::instance().setScreenSaverMode((uint8_t)mode);
  }
  if (_server.hasArg("to") || _server.hasArg("scrTo")) {
    int v = (_server.hasArg("scrTo") ? _server.arg("scrTo") : _server.arg("to")).toInt();
    if (v != 255 && v < 5) v = 5;
    if (v > 255) v = 255;
    StateManager::instance().setScreenTimeout((uint8_t)v);
  }
  sendApiCors();
  String s = buildStateJson();
  _server.send(200, "application/json", s);
}

void WebRouter::handleApiTurntable() {
  if (_server.method() == HTTP_OPTIONS) {
    sendApiCors();
    _server.send(204, "text/plain", "");
    return;
  }
  if (StateManager::instance().get().softOff) {
    sendApiCors();
    _server.send(409, "application/json", "{\"error\":\"soft_off\"}");
    return;
  }
  String v;
  if (_server.hasArg("state")) v = _server.arg("state");
  else if (_server.hasArg("tt")) v = _server.arg("tt");
  if (v.length() == 0) {
    sendApiCors();
    _server.send(400, "application/json", "{\"error\":\"missing_arg\"}");
    return;
  }
  v.toLowerCase();
  uint8_t mode;
  if (v == "cw" || v == "forward" || v == "fwd" || v == "1") mode = TURNTABLE_CW;
  else if (v == "ccw" || v == "reverse" || v == "rev" || v == "2") mode = TURNTABLE_CCW;
  else if (v == "stop" || v == "0") mode = TURNTABLE_STOP;
  else {
    sendApiCors();
    _server.send(400, "application/json", "{\"error\":\"bad_state\"}");
    return;
  }
  StateManager::instance().setTurntableMode(mode);
  sendApiCors();
  String s = buildStateJson();
  _server.send(200, "application/json", s);
}

void WebRouter::sendApiCors() {
  _server.sendHeader("Access-Control-Allow-Origin", "*");
  _server.sendHeader("Access-Control-Allow-Methods", "GET,POST,PATCH,OPTIONS");
  _server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
}

String WebRouter::buildStateJson() const {
  const SystemState& s0 = StateManager::instance().get();
  char hex[8];
  snprintf(hex, sizeof(hex), "#%02X%02X%02X", s0.breatheR, s0.breatheG, s0.breatheB);
  String fxName = "off";
  EffectMode m = s0.effect;
  if (m == EFFECT_RAINBOW) fxName = "rainbow";
  else if (m == EFFECT_BREATHE) fxName = "breathe";
  else if (m == EFFECT_BREATHE_COLOR) fxName = "breathe_color";
  else if (m == EFFECT_WIPE) fxName = "wipe";
  else if (m == EFFECT_SOLID) fxName = "solid";
  else if (m == EFFECT_MANUAL) fxName = "manual";
  String ttName = "stop";
  if (s0.turntableMode == TURNTABLE_CW) ttName = "cw";
  else if (s0.turntableMode == TURNTABLE_CCW) ttName = "ccw";
  String s = String("{\"ct\":") + s0.kelvin +
             ",\"b\":" + s0.cctBrightness +
             ",\"wb\":" + s0.wsBrightness +
             ",\"wsOn\":" + (s0.wsOn ? "true" : "false") +
             ",\"cctOn\":" + (s0.cctOn ? "true" : "false") +
             ",\"hex\":\"" + String(hex) + "\"" +
             ",\"fx\":\"" + fxName + "\"" +
             ",\"tt\":\"" + ttName + "\"" +
             ",\"bs\":" + (s0.breatheHalfMs / 1000.0f) +
             ",\"scOn\":" + (s0.solidCycleOn ? "true" : "false") +
             ",\"scs\":" + (s0.solidCycleMs / 1000.0f) +
             ",\"n\":" + s0.numPixels +
             ",\"provisioning\":" + (s0.provisioning ? "true" : "false") +
             ",\"staConnected\":" + (s0.staConnected ? "true" : "false") +
             ",\"staConnecting\":" + (s0.staConnecting ? "true" : "false") +
             ",\"staFailed\":" + (s0.staFailed ? "true" : "false") +
             ",\"staFailCode\":" + s0.staFailCode +
             ",\"staIp\":\"" + String(s0.staIp) + "\"" +
             ",\"apSsid\":\"" + String(s0.apSsid) + "\"" +
             ",\"apIp\":\"" + String(s0.apIp) + "\"" +
             ",\"softOff\":" + (s0.softOff ? "true" : "false") +
             ",\"ssm\":" + s0.screenSaverMode +
             ",\"scrTo\":" + s0.screenTimeoutSec +
             ",\"bleConnected\":" + (s0.bleConnected ? "true" : "false") +
             ",\"bleEnabled\":" + ((_hasConnMode && _connMode == CONN_MODE_BLE) ? "true" : "false") +
             ",\"wifiEnabled\":" + (isWifiMode() ? "true" : "false") +
             ",\"connMode\":\"" + connModeName() + "\"" +
             ",\"connModeChosen\":" + (_hasConnMode ? "true" : "false") +
             "}";
  return s;
}

String WebRouter::stateJson() const { return buildStateJson(); }

bool WebRouter::updateLightFromArgs() {
  bool changed = false;
  if (_server.hasArg("ct")) {
    int k = _server.arg("ct").toInt();
    int b = _led.getCCTBrightness();
    _led.setCCT(k, b);
    StateManager::instance().setLight(_led.getKelvin(), _led.getCCTBrightness(), _led.getCCTEnabled(), _led.getBrightness(), _led.getEnabled());
    changed = true;
  }
  if (_server.hasArg("b")) {
    int k = _led.getKelvin();
    int b = _server.arg("b").toInt();
    _led.setCCT(k, b);
    StateManager::instance().setLight(_led.getKelvin(), _led.getCCTBrightness(), _led.getCCTEnabled(), _led.getBrightness(), _led.getEnabled());
    changed = true;
  }
  if (_server.hasArg("wb")) {
    int v = _server.arg("wb").toInt();
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    _led.setBrightness((uint8_t)v);
    StateManager::instance().setLight(_led.getKelvin(), _led.getCCTBrightness(), _led.getCCTEnabled(), _led.getBrightness(), _led.getEnabled());
    changed = true;
  }
  if (_server.hasArg("wsOn")) {
    String v = _server.arg("wsOn"); v.toLowerCase();
    bool on = (v == "1" || v == "true" || v == "on");
    _led.setEnabled(on);
    StateManager::instance().setLight(_led.getKelvin(), _led.getCCTBrightness(), _led.getCCTEnabled(), _led.getBrightness(), _led.getEnabled());
    changed = true;
  }
  if (_server.hasArg("cctOn")) {
    String v = _server.arg("cctOn"); v.toLowerCase();
    bool on = (v == "1" || v == "true" || v == "on");
    _led.setCCTEnabled(on);
    StateManager::instance().setLight(_led.getKelvin(), _led.getCCTBrightness(), _led.getCCTEnabled(), _led.getBrightness(), _led.getEnabled());
    changed = true;
  }
  if (_server.hasArg("cr") && _server.hasArg("cg") && _server.hasArg("cb")) {
    uint8_t r = (uint8_t)_server.arg("cr").toInt();
    uint8_t g = (uint8_t)_server.arg("cg").toInt();
    uint8_t b = (uint8_t)_server.arg("cb").toInt();
    StateManager::instance().setBreatheColor(r, g, b);
    _effects.setBreatheColor(r, g, b);
    changed = true;
  }
  if (_server.hasArg("bs")) {
    float s = _server.arg("bs").toFloat();
    if (s < 0.2f) s = 0.2f;
    if (s > 10.0f) s = 10.0f;
    uint16_t v = (uint16_t)(s * 1000.0f);
    StateManager::instance().setBreatheHalfMs(v);
    _effects.setBreatheHalfMs(v);
    changed = true;
  }
  if (_server.hasArg("scOn")) {
    String v = _server.arg("scOn"); v.toLowerCase();
    bool on = (v == "1" || v == "true" || v == "on");
    StateManager::instance().setSolidCycle(on);
    _effects.setSolidCycleEnabled(on);
    changed = true;
  }
  if (_server.hasArg("scs")) {
    float s = _server.arg("scs").toFloat();
    if (s < 0.2f) s = 0.2f;
    if (s > 20.0f) s = 20.0f;
    uint16_t v = (uint16_t)(s * 1000.0f);
    StateManager::instance().setSolidCycleMs(v);
    _effects.setSolidCycleMs(v);
  }
  return changed;
}

void WebRouter::handleApiLight() {
  if (_server.method() == HTTP_OPTIONS) {
    sendApiCors();
    _server.send(204, "text/plain", "");
    return;
  }
  if (StateManager::instance().get().softOff) {
    sendApiCors();
    _server.send(409, "application/json", "{\"error\":\"soft_off\"}");
    return;
  }
  uint32_t nowMs = millis();
  if (_lastLightUpdateMs != 0 && (nowMs - _lastLightUpdateMs) < _lightMinIntervalMs && _lastLightResponse.length() > 0) {
    sendApiCors();
    _server.send(200, "application/json", _lastLightResponse);
    return;
  }
  updateLightFromArgs();
  sendApiCors();
  String s = buildStateJson();
  _lastLightUpdateMs = nowMs;
  _lastLightResponse = s;
  _server.send(200, "application/json", s);
}

bool WebRouter::applyEffectFromArgs() {
  if (!_server.hasArg("name")) return false;
  String n = _server.arg("name");
  EffectMode m;
  if (n == "off") m = EFFECT_OFF;
  else if (n == "rainbow") m = EFFECT_RAINBOW;
  else if (n == "breathe") m = EFFECT_BREATHE;
  else if (n == "breathe_color") m = EFFECT_BREATHE_COLOR;
  else if (n == "solid") m = EFFECT_SOLID;
  else if (n == "wipe") m = EFFECT_WIPE;
  else if (n == "manual") m = EFFECT_MANUAL;
  else return false;
  StateManager::instance().setEffectMode(m);
  _effects.setEffect(m);
  return true;
}

void WebRouter::handleApiEffect() {
  if (_server.method() == HTTP_OPTIONS) {
    sendApiCors();
    _server.send(204, "text/plain", "");
    return;
  }
  if (StateManager::instance().get().softOff) {
    sendApiCors();
    _server.send(409, "application/json", "{\"error\":\"soft_off\"}");
    return;
  }
  if (!applyEffectFromArgs()) {
    sendApiCors();
    _server.send(400, "application/json", "{\"error\":\"bad_effect\"}");
    return;
  }
  sendApiCors();
  String s = buildStateJson();
  _server.send(200, "application/json", s);
}

static uint8_t clampSlot(int v) {
  if (v < 1) return 0;
  if (v > 4) return 0;
  return (uint8_t)v;
}

bool WebRouter::saveScene(uint8_t slot) {
  if (slot < 1 || slot > 4) return false;
  Preferences p;
  if (!p.begin("scene", false)) return false;

  char k[20];
  snprintf(k, sizeof(k), "s%u_ok", (unsigned)slot);
  p.putBool(k, true);

  snprintf(k, sizeof(k), "s%u_ct", (unsigned)slot);
  p.putUShort(k, (uint16_t)_led.getKelvin());
  snprintf(k, sizeof(k), "s%u_b", (unsigned)slot);
  p.putUChar(k, (uint8_t)_led.getCCTBrightness());
  snprintf(k, sizeof(k), "s%u_cctOn", (unsigned)slot);
  p.putBool(k, _led.getCCTEnabled());

  snprintf(k, sizeof(k), "s%u_wb", (unsigned)slot);
  p.putUChar(k, _led.getBrightness());
  snprintf(k, sizeof(k), "s%u_wsOn", (unsigned)slot);
  p.putBool(k, _led.getEnabled());

  uint8_t r, g, b;
  _effects.getBreatheColor(r, g, b);
  snprintf(k, sizeof(k), "s%u_r", (unsigned)slot);
  p.putUChar(k, r);
  snprintf(k, sizeof(k), "s%u_g", (unsigned)slot);
  p.putUChar(k, g);
  snprintf(k, sizeof(k), "s%u_b2", (unsigned)slot);
  p.putUChar(k, b);

  snprintf(k, sizeof(k), "s%u_fx", (unsigned)slot);
  p.putUChar(k, (uint8_t)_effects.getEffect());
  snprintf(k, sizeof(k), "s%u_bs", (unsigned)slot);
  p.putUShort(k, _effects.getBreatheHalfMs());
  snprintf(k, sizeof(k), "s%u_scOn", (unsigned)slot);
  p.putBool(k, _effects.getSolidCycleEnabled());
  snprintf(k, sizeof(k), "s%u_scs", (unsigned)slot);
  p.putUShort(k, _effects.getSolidCycleMs());
  snprintf(k, sizeof(k), "s%u_rs", (unsigned)slot);
  p.putUChar(k, _effects.getRainbowSpeed());
  snprintf(k, sizeof(k), "s%u_rf", (unsigned)slot);
  p.putBool(k, _effects.getRainbowDirection());
  snprintf(k, sizeof(k), "s%u_ws", (unsigned)slot);
  p.putUShort(k, _effects.getWipeSpeed());
  snprintf(k, sizeof(k), "s%u_wf", (unsigned)slot);
  p.putBool(k, _effects.getWipeDirection());

  p.end();
  return true;
}

bool WebRouter::applyScene(uint8_t slot) {
  if (slot < 1 || slot > 4) return false;
  Preferences p;
  if (!p.begin("scene", true)) return false;

  char k[20];
  snprintf(k, sizeof(k), "s%u_ok", (unsigned)slot);
  bool ok = p.getBool(k, false);
  if (!ok) {
    p.end();
    return false;
  }

  snprintf(k, sizeof(k), "s%u_ct", (unsigned)slot);
  uint16_t ct = p.getUShort(k, (uint16_t)_led.getKelvin());
  snprintf(k, sizeof(k), "s%u_b", (unsigned)slot);
  uint8_t b = p.getUChar(k, (uint8_t)_led.getCCTBrightness());
  snprintf(k, sizeof(k), "s%u_cctOn", (unsigned)slot);
  bool cctOn = p.getBool(k, _led.getCCTEnabled());

  snprintf(k, sizeof(k), "s%u_wb", (unsigned)slot);
  uint8_t wb = p.getUChar(k, _led.getBrightness());
  snprintf(k, sizeof(k), "s%u_wsOn", (unsigned)slot);
  bool wsOn = p.getBool(k, _led.getEnabled());

  snprintf(k, sizeof(k), "s%u_r", (unsigned)slot);
  uint8_t r = p.getUChar(k, 255);
  snprintf(k, sizeof(k), "s%u_g", (unsigned)slot);
  uint8_t g = p.getUChar(k, 255);
  snprintf(k, sizeof(k), "s%u_b2", (unsigned)slot);
  uint8_t bb = p.getUChar(k, 255);

  snprintf(k, sizeof(k), "s%u_fx", (unsigned)slot);
  EffectMode fx = (EffectMode)p.getUChar(k, (uint8_t)_effects.getEffect());
  snprintf(k, sizeof(k), "s%u_bs", (unsigned)slot);
  uint16_t bs = p.getUShort(k, _effects.getBreatheHalfMs());
  snprintf(k, sizeof(k), "s%u_scOn", (unsigned)slot);
  bool scOn = p.getBool(k, _effects.getSolidCycleEnabled());
  snprintf(k, sizeof(k), "s%u_scs", (unsigned)slot);
  uint16_t scs = p.getUShort(k, _effects.getSolidCycleMs());
  snprintf(k, sizeof(k), "s%u_rs", (unsigned)slot);
  uint8_t rs = p.getUChar(k, _effects.getRainbowSpeed());
  snprintf(k, sizeof(k), "s%u_rf", (unsigned)slot);
  bool rf = p.getBool(k, _effects.getRainbowDirection());
  snprintf(k, sizeof(k), "s%u_ws", (unsigned)slot);
  uint16_t ws = p.getUShort(k, _effects.getWipeSpeed());
  snprintf(k, sizeof(k), "s%u_wf", (unsigned)slot);
  bool wf = p.getBool(k, _effects.getWipeDirection());

  p.end();

  _led.setCCT(ct, (int)b);
  _led.setCCTEnabled(cctOn);
  _led.setBrightness(wb);
  _led.setEnabled(wsOn);

  _effects.setRainbowSpeed(rs);
  _effects.setRainbowDirection(rf);
  _effects.setWipeSpeed(ws);
  _effects.setWipeDirection(wf);

  if ((uint8_t)fx > (uint8_t)EFFECT_MANUAL) fx = EFFECT_OFF;

  // 先同步到 StateManager，再借事件让 Effects/MenuUI 按唯一状态源刷新，
  // 避免场景应用后接口、OLED 仍显示旧状态。
  int finalCt = _led.getKelvin();
  int finalCb = _led.getCCTBrightness();
  uint8_t finalWb = _led.getBrightness();
  StateManager& sm = StateManager::instance();
  sm.setBreatheColor(r, g, bb, false);
  sm.setBreatheHalfMs(bs, false);
  sm.setSolidCycle(scOn, false);
  sm.setSolidCycleMs(scs, false);
  sm.setLight(finalCt, finalCb, cctOn, finalWb, wsOn, true);
  sm.setEffectMode(fx, true);

  // 软关灯期间只更新场景状态，不点亮硬件；退出软关灯后恢复该场景。
  if (sm.get().softOff) {
    _led.setCCTEnabled(false);
    _led.setEnabled(false);
  }

  Preferences pw;
  if (pw.begin("scene", false)) {
    pw.putUChar("last", slot);
    pw.end();
  }

  return true;
}

void WebRouter::handleApiSceneSave() {
  if (_server.method() == HTTP_OPTIONS) {
    sendApiCors();
    _server.send(204, "text/plain", "");
    return;
  }
  if (StateManager::instance().get().softOff) {
    sendApiCors();
    _server.send(409, "application/json", "{\"error\":\"soft_off\"}");
    return;
  }
  uint8_t slot = 0;
  if (_server.hasArg("slot")) slot = clampSlot(_server.arg("slot").toInt());
  if (slot == 0) {
    sendApiCors();
    _server.send(400, "application/json", "{\"error\":\"bad slot\"}");
    return;
  }
  bool ok = saveScene(slot);
  if (ok) {
    String s = buildStateJson();
    sendApiCors();
    _server.send(200, "application/json", s);
  } else {
    sendApiCors();
    _server.send(500, "application/json", "{\"error\":\"nvs\"}");
  }
}

void WebRouter::handleApiSceneApply() {
  if (_server.method() == HTTP_OPTIONS) {
    sendApiCors();
    _server.send(204, "text/plain", "");
    return;
  }
  if (StateManager::instance().get().softOff) {
    sendApiCors();
    _server.send(409, "application/json", "{\"error\":\"soft_off\"}");
    return;
  }
  uint8_t slot = 0;
  if (_server.hasArg("slot")) slot = clampSlot(_server.arg("slot").toInt());
  if (slot == 0) {
    sendApiCors();
    _server.send(400, "application/json", "{\"error\":\"bad slot\"}");
    return;
  }
  bool ok = applyScene(slot);
  if (ok) {
    String s = buildStateJson();
    sendApiCors();
    _server.send(200, "application/json", s);
  } else {
    sendApiCors();
    _server.send(404, "application/json", "{\"error\":\"no_scene\"}");
  }
}
