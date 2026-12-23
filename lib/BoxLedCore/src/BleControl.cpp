// SPDX-License-Identifier: MIT
// Copyright (c) 2026 li303

#include "BleControl.h"
#include "StateManager.h"
#include <NimBLEDevice.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <stdio.h>

// 128 位自定义 UUID：6f1a0000-7b3c-4d2e-9a10-53484f57424f（末尾 "SHOWBO"）
static const char* BLE_SERVICE_UUID = "6f1a0000-7b3c-4d2e-9a10-53484f57424f";
static const char* BLE_COMMAND_UUID = "6f1a0001-7b3c-4d2e-9a10-53484f57424f";
static const char* BLE_STATE_UUID = "6f1a0002-7b3c-4d2e-9a10-53484f57424f";
static const char* BLE_EVENT_UUID = "6f1a0003-7b3c-4d2e-9a10-53484f57424f";

static const uint8_t MAX_ARGS = 12;
struct Arg {
  char key[10];
  char val[20];
};

static char* trimLine(char* s) {
  while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') ++s;
  size_t n = strlen(s);
  while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' || s[n - 1] == '\n')) {
    s[--n] = 0;
  }
  return s;
}

// 解析 a=1&b=2 形式的查询串，键统一转小写，值保持原样（命令内大小写不敏感比较时再处理）
static bool parseQuery(char* query, Arg* args, uint8_t& count) {
  count = 0;
  if (!query || !*query) return true;
  char* save = nullptr;
  for (char* tok = strtok_r(query, "&", &save); tok != nullptr; tok = strtok_r(nullptr, "&", &save)) {
    if (tok[0] == 0) continue;
    char* eq = strchr(tok, '=');
    if (!eq || eq == tok) return false;
    *eq = 0;
    const char* k = tok;
    const char* v = eq + 1;
    size_t kl = strlen(k);
    size_t vl = strlen(v);
    if (kl == 0 || kl >= sizeof(args[0].key) || vl >= sizeof(args[0].val)) return false;
    if (count >= MAX_ARGS) return false;
    Arg& a = args[count];
    for (size_t i = 0; i <= kl; ++i) a.key[i] = (char)tolower((unsigned char)k[i]);
    memcpy(a.val, v, vl + 1);
    ++count;
  }
  return true;
}

static bool parseLongStrict(const char* s, long& out) {
  if (!s || !*s) return false;
  char* end = nullptr;
  long v = strtol(s, &end, 10);
  if (end == s || *end != 0) return false;
  out = v;
  return true;
}

static bool parseFloatStrict(const char* s, float& out) {
  if (!s || !*s) return false;
  char* end = nullptr;
  float v = strtof(s, &end);
  if (end == s || *end != 0) return false;
  if (v != v) return false;  // NaN
  out = v;
  return true;
}

// 返回：1 true，0 false，-1 非法
static int parseBoolStrict(const char* s, bool& out) {
  if (!s) return -1;
  if (strcasecmp(s, "1") == 0 || strcasecmp(s, "true") == 0 || strcasecmp(s, "on") == 0) {
    out = true;
    return 1;
  }
  if (strcasecmp(s, "0") == 0 || strcasecmp(s, "false") == 0 || strcasecmp(s, "off") == 0) {
    out = false;
    return 1;
  }
  return -1;
}

static long clampLong(long v, long lo, long hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

class BleServerCallbacks : public NimBLEServerCallbacks {
 public:
  explicit BleServerCallbacks(BleControl* owner) : _owner(owner) {}
  void onConnect(NimBLEServer*) override { _owner->onBleConnect(true); }
  void onDisconnect(NimBLEServer*) override { _owner->onBleConnect(false); }

 private:
  BleControl* _owner;
};

class BleCommandCallbacks : public NimBLECharacteristicCallbacks {
 public:
  explicit BleCommandCallbacks(BleControl* owner) : _owner(owner) {}
  void onWrite(NimBLECharacteristic* c) override {
    std::string v = c->getValue();
    if (!v.empty()) _owner->enqueueCommand((const uint8_t*)v.data(), v.size());
  }

 private:
  BleControl* _owner;
};

BleControl::BleControl(HalLed& led, Effects& effects, WebRouter& web)
    : _led(led), _effects(effects), _web(web) {}

void BleControl::begin(const char* nameBase) {
  char name[32];
  snprintf(name, sizeof(name), "%s-BLE-%04X", (nameBase && nameBase[0]) ? nameBase : "ShowBox",
           (uint16_t)(ESP.getEfuseMac() & 0xFFFF));

  NimBLEDevice::init(name);
  NimBLEDevice::setMTU(247);

  _server = NimBLEDevice::createServer();
  _server->setCallbacks(new BleServerCallbacks(this));
  _server->advertiseOnDisconnect(true);

  NimBLEService* svc = _server->createService(BLE_SERVICE_UUID);

  NimBLECharacteristic* cmd = svc->createCharacteristic(
      BLE_COMMAND_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR, CMD_MAX);
  cmd->setCallbacks(new BleCommandCallbacks(this));

  _stateChar = svc->createCharacteristic(BLE_STATE_UUID, NIMBLE_PROPERTY::READ);
  _eventChar = svc->createCharacteristic(
      BLE_EVENT_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY, 24);

  String j = _web.stateJson();
  _stateChar->setValue((const uint8_t*)j.c_str(), j.length());
  _eventChar->setValue((const uint8_t*)"BOOT", 4);

  svc->start();

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->setName(name);
  adv->setMinPreferred(0x06);
  adv->setMaxPreferred(0x12);
  NimBLEDevice::startAdvertising();
}

void BleControl::onBleConnect(bool connected) {
  _connectedFlag = connected ? 1 : 0;
}

bool BleControl::enqueueCommand(const uint8_t* data, size_t len) {
  if (!data || len == 0) return true;
  if (len > CMD_MAX) {
    _rejectFlag = 2;
    return false;
  }
  bool ok = false;
  portENTER_CRITICAL(&_qMux);
  uint8_t next = (uint8_t)((_qHead + 1) % CMD_SLOTS);
  if (next != _qTail) {
    CmdSlot& slot = _queue[_qHead];
    memcpy(slot.data, data, len);
    slot.data[len] = 0;
    slot.len = (uint16_t)len;
    _qHead = next;
    ok = true;
  }
  portEXIT_CRITICAL(&_qMux);
  if (!ok) _rejectFlag = 1;
  return ok;
}

void BleControl::clearQueue() {
  portENTER_CRITICAL(&_qMux);
  _qHead = 0;
  _qTail = 0;
  portEXIT_CRITICAL(&_qMux);
}

bool BleControl::popCommand(CmdSlot& out) {
  bool has = false;
  portENTER_CRITICAL(&_qMux);
  if (_qHead != _qTail) {
    out = _queue[_qTail];
    _qTail = (uint8_t)((_qTail + 1) % CMD_SLOTS);
    has = true;
  }
  portEXIT_CRITICAL(&_qMux);
  return has;
}

void BleControl::syncConnection() {
  bool now = (_connectedFlag != 0);
  if (now == _connectedSynced) return;
  _connectedSynced = now;
  StateManager::instance().setBleConnected(now);
  if (now) {
    _stateInitialized = false;
    _lastStateJson = "";
    _rejectFlag = 0;
    _lastChangeCheckMs = millis();
    refreshState(false);
  } else {
    clearQueue();
    _stateInitialized = false;
    _lastStateJson = "";
    _rejectFlag = 0;
  }
}

void BleControl::refreshState(bool notifyChange) {
  if (!_connectedSynced || !_stateChar) return;
  String j = _web.stateJson();
  bool changed = !_stateInitialized || (j != _lastStateJson);
  if (!changed) return;
  _stateChar->setValue((const uint8_t*)j.c_str(), j.length());
  _lastStateJson = j;
  _stateInitialized = true;
  if (notifyChange) pushEvent("CHG");
}

void BleControl::pushEvent(const char* msg) {
  if (!_connectedSynced || !_eventChar || !msg) return;
  size_t len = strlen(msg);
  if (len > 20) len = 20;
  _eventChar->setValue((const uint8_t*)msg, len);
  _eventChar->notify((const uint8_t*)msg, len);
}

void BleControl::handle() {
  syncConnection();
  if (!_connectedSynced) return;

  uint8_t rej = _rejectFlag;
  if (rej != 0) {
    _rejectFlag = 0;
    pushEvent(rej == 2 ? "ERR:too_long" : "ERR:busy");
  }

  CmdSlot slot;
  if (popCommand(slot)) {
    slot.data[CMD_MAX] = 0;
    const char* res = execCommand(slot.data);
    // 命令可能改变了状态：立即同步 State 特征值，再回结果事件。
    _lastStateJson = _web.stateJson();
    _stateChar->setValue((const uint8_t*)_lastStateJson.c_str(), _lastStateJson.length());
    _stateInitialized = true;
    pushEvent(res);
    _lastChangeCheckMs = millis();
    return;
  }

  uint32_t nowMs = millis();
  if ((nowMs - _lastChangeCheckMs) >= 250) {
    _lastChangeCheckMs = nowMs;
    refreshState(true);
  }
}

const char* BleControl::execCommand(char* line) {
  char* p = trimLine(line);
  if (*p == 0) return "ERR:empty";
  if (*p == '/') ++p;

  char* query = nullptr;
  char* q = strchr(p, '?');
  if (q) {
    *q = 0;
    query = q + 1;
  }

  if (strcasecmp(p, "status") == 0) return "OK status";
  if (strcasecmp(p, "ping") == 0) return "OK ping";
  if (strcasecmp(p, "light") == 0 || strcasecmp(p, "api/light") == 0) return cmdLight(query);
  if (strcasecmp(p, "effect") == 0 || strcasecmp(p, "api/effect") == 0) return cmdEffect(query);
  if (strcasecmp(p, "turntable") == 0 || strcasecmp(p, "api/turntable") == 0) {
    return cmdTurntable(query);
  }
  if (strcasecmp(p, "power") == 0 || strcasecmp(p, "api/power") == 0) return cmdPower(query);
  if (strcasecmp(p, "config") == 0 || strcasecmp(p, "api/config") == 0) return cmdConfig(query);
  if (strcasecmp(p, "scene/save") == 0 || strcasecmp(p, "api/scene/save") == 0) {
    return cmdScene(query, true);
  }
  if (strcasecmp(p, "scene/apply") == 0 || strcasecmp(p, "api/scene/apply") == 0) {
    return cmdScene(query, false);
  }
  // 蓝牙模式与 WiFi 模式解耦：WiFi 配网/扫描只在 WiFi 模式通过 HTTP 完成，BLE 不提供。
  if (strncasecmp(p, "wifi/", 5) == 0 || strncasecmp(p, "api/wifi/", 9) == 0) {
    return "ERR:not_supported";
  }
  return "ERR:unknown_cmd";
}

const char* BleControl::cmdLight(char* query) {
  if (StateManager::instance().get().softOff) return "ERR:soft_off";

  Arg args[MAX_ARGS];
  uint8_t n = 0;
  if (!parseQuery(query, args, n)) return "ERR:bad_arg";
  if (n == 0) return "ERR:no_args";

  long k = _led.getKelvin();
  long cctB = _led.getCCTBrightness();
  bool cctOn = _led.getCCTEnabled();
  long wb = _led.getBrightness();
  bool wsOn = _led.getEnabled();

  bool rgbR = false, rgbG = false, rgbB = false;
  long cr = 0, cg = 0, cb = 0;
  bool hasBs = false;
  float bsMs = 0;
  bool hasScOn = false;
  bool scOn = _effects.getSolidCycleEnabled();
  bool hasScs = false;
  float scsMs = 0;

  for (uint8_t i = 0; i < n; ++i) {
    const char* key = args[i].key;
    const char* val = args[i].val;
    long iv;
    float fv;
    bool bv;
    if (strcasecmp(key, "ct") == 0) {
      if (!parseLongStrict(val, iv)) return "ERR:bad_arg";
      k = clampLong(iv, 2700, 6500);
    } else if (strcasecmp(key, "b") == 0) {
      if (!parseLongStrict(val, iv)) return "ERR:bad_arg";
      cctB = clampLong(iv, 0, 100);
    } else if (strcasecmp(key, "wb") == 0) {
      if (!parseLongStrict(val, iv)) return "ERR:bad_arg";
      wb = clampLong(iv, 0, 255);
    } else if (strcasecmp(key, "ccton") == 0) {
      if (parseBoolStrict(val, bv) < 0) return "ERR:bad_arg";
      cctOn = bv;
    } else if (strcasecmp(key, "wson") == 0) {
      if (parseBoolStrict(val, bv) < 0) return "ERR:bad_arg";
      wsOn = bv;
    } else if (strcasecmp(key, "cr") == 0) {
      if (!parseLongStrict(val, iv)) return "ERR:bad_arg";
      cr = clampLong(iv, 0, 255);
      rgbR = true;
    } else if (strcasecmp(key, "cg") == 0) {
      if (!parseLongStrict(val, iv)) return "ERR:bad_arg";
      cg = clampLong(iv, 0, 255);
      rgbG = true;
    } else if (strcasecmp(key, "cb") == 0) {
      if (!parseLongStrict(val, iv)) return "ERR:bad_arg";
      cb = clampLong(iv, 0, 255);
      rgbB = true;
    } else if (strcasecmp(key, "bs") == 0) {
      if (!parseFloatStrict(val, fv)) return "ERR:bad_arg";
      if (fv < 0.2f) fv = 0.2f;
      if (fv > 10.0f) fv = 10.0f;
      bsMs = fv * 1000.0f + 0.5f;
      hasBs = true;
    } else if (strcasecmp(key, "scon") == 0) {
      if (parseBoolStrict(val, bv) < 0) return "ERR:bad_arg";
      scOn = bv;
      hasScOn = true;
    } else if (strcasecmp(key, "scs") == 0) {
      if (!parseFloatStrict(val, fv)) return "ERR:bad_arg";
      if (fv < 0.2f) fv = 0.2f;
      if (fv > 20.0f) fv = 20.0f;
      scsMs = fv * 1000.0f + 0.5f;
      hasScs = true;
    } else {
      return "ERR:bad_arg";
    }
  }

  if ((rgbR || rgbG || rgbB) && !(rgbR && rgbG && rgbB)) return "ERR:color_needs_rgb";

  _led.setCCT((int)k, (int)cctB);
  _led.setCCTEnabled(cctOn);
  _led.setBrightness((uint8_t)wb);
  _led.setEnabled(wsOn);

  StateManager& sm = StateManager::instance();
  if (rgbR) sm.setBreatheColor((uint8_t)cr, (uint8_t)cg, (uint8_t)cb);
  if (hasBs) sm.setBreatheHalfMs((uint16_t)bsMs);
  if (hasScOn) sm.setSolidCycle(scOn);
  if (hasScs) sm.setSolidCycleMs((uint16_t)scsMs);
  sm.setLight(_led.getKelvin(), _led.getCCTBrightness(), _led.getCCTEnabled(), _led.getBrightness(),
              _led.getEnabled(), true);
  return "OK light";
}

const char* BleControl::cmdEffect(char* query) {
  if (StateManager::instance().get().softOff) return "ERR:soft_off";

  Arg args[MAX_ARGS];
  uint8_t n = 0;
  if (!parseQuery(query, args, n)) return "ERR:bad_arg";
  if (n == 0) return "ERR:no_args";

  const char* name = nullptr;
  for (uint8_t i = 0; i < n; ++i) {
    if (strcasecmp(args[i].key, "name") == 0) {
      name = args[i].val;
    } else {
      return "ERR:bad_arg";
    }
  }
  if (!name) return "ERR:missing_arg";

  EffectMode m;
  if (strcasecmp(name, "off") == 0) m = EFFECT_OFF;
  else if (strcasecmp(name, "rainbow") == 0) m = EFFECT_RAINBOW;
  else if (strcasecmp(name, "breathe") == 0) m = EFFECT_BREATHE;
  else if (strcasecmp(name, "breathe_color") == 0) m = EFFECT_BREATHE_COLOR;
  else if (strcasecmp(name, "solid") == 0) m = EFFECT_SOLID;
  else if (strcasecmp(name, "wipe") == 0) m = EFFECT_WIPE;
  else if (strcasecmp(name, "manual") == 0) m = EFFECT_MANUAL;
  else return "ERR:bad_effect";

  StateManager::instance().setEffectMode(m);
  return "OK effect";
}

const char* BleControl::cmdTurntable(char* query) {
  if (StateManager::instance().get().softOff) return "ERR:soft_off";

  Arg args[MAX_ARGS];
  uint8_t n = 0;
  if (!parseQuery(query, args, n)) return "ERR:bad_arg";
  if (n == 0) return "ERR:no_args";

  const char* v = nullptr;
  for (uint8_t i = 0; i < n; ++i) {
    if (strcasecmp(args[i].key, "state") == 0 || strcasecmp(args[i].key, "tt") == 0) {
      v = args[i].val;
    } else {
      return "ERR:bad_arg";
    }
  }
  if (!v) return "ERR:missing_arg";

  uint8_t mode;
  if (strcasecmp(v, "cw") == 0 || strcasecmp(v, "forward") == 0 || strcasecmp(v, "fwd") == 0 ||
      strcmp(v, "1") == 0) {
    mode = TURNTABLE_CW;
  } else if (strcasecmp(v, "ccw") == 0 || strcasecmp(v, "reverse") == 0 ||
             strcasecmp(v, "rev") == 0 || strcmp(v, "2") == 0) {
    mode = TURNTABLE_CCW;
  } else if (strcasecmp(v, "stop") == 0 || strcmp(v, "0") == 0) {
    mode = TURNTABLE_STOP;
  } else {
    return "ERR:bad_state";
  }

  StateManager::instance().setTurntableMode(mode);
  return "OK turntable";
}

const char* BleControl::cmdPower(char* query) {
  Arg args[MAX_ARGS];
  uint8_t n = 0;
  if (!parseQuery(query, args, n)) return "ERR:bad_arg";
  if (n == 0) return "ERR:no_args";

  const char* v = nullptr;
  for (uint8_t i = 0; i < n; ++i) {
    if (strcasecmp(args[i].key, "state") == 0) {
      v = args[i].val;
    } else {
      return "ERR:bad_arg";
    }
  }
  if (!v) return "ERR:missing_arg";

  StateManager& sm = StateManager::instance();
  if (strcasecmp(v, "off") == 0) {
    sm.setSoftOff(true);
  } else if (strcasecmp(v, "on") == 0) {
    sm.setSoftOff(false);
  } else if (strcasecmp(v, "toggle") == 0) {
    sm.setSoftOff(!sm.get().softOff);
  } else {
    return "ERR:bad_state";
  }
  return "OK power";
}

const char* BleControl::cmdConfig(char* query) {
  Arg args[MAX_ARGS];
  uint8_t n = 0;
  if (!parseQuery(query, args, n)) return "ERR:bad_arg";
  if (n == 0) return "ERR:no_args";

  StateManager& sm = StateManager::instance();
  bool any = false;
  for (uint8_t i = 0; i < n; ++i) {
    long v;
    if (strcasecmp(args[i].key, "ssm") == 0) {
      if (!parseLongStrict(args[i].val, v)) return "ERR:bad_arg";
      sm.setScreenSaverMode((uint8_t)clampLong(v, 0, 3));
      any = true;
    } else if (strcasecmp(args[i].key, "to") == 0) {
      if (!parseLongStrict(args[i].val, v)) return "ERR:bad_arg";
      sm.setScreenTimeout((uint8_t)clampLong(v, 5, 255));
      any = true;
    } else {
      return "ERR:bad_arg";
    }
  }
  return any ? "OK config" : "ERR:no_args";
}

const char* BleControl::cmdScene(char* query, bool save) {
  if (StateManager::instance().get().softOff) return "ERR:soft_off";

  Arg args[MAX_ARGS];
  uint8_t n = 0;
  if (!parseQuery(query, args, n)) return "ERR:bad_arg";
  if (n == 0) return "ERR:no_args";

  long slot = 0;
  for (uint8_t i = 0; i < n; ++i) {
    if (strcasecmp(args[i].key, "slot") == 0) {
      if (!parseLongStrict(args[i].val, slot)) return "ERR:bad_arg";
      if (slot < 1 || slot > 4) return "ERR:bad_slot";
    } else {
      return "ERR:bad_arg";
    }
  }
  if (slot == 0) return "ERR:missing_arg";

  bool ok = save ? _web.saveScene((uint8_t)slot) : _web.applyScene((uint8_t)slot);
  if (!ok) return save ? "ERR:nvs" : "ERR:no_scene";
  return save ? "OK scene/save" : "OK scene/apply";
}

