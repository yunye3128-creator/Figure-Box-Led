// SPDX-License-Identifier: MIT
// Copyright (c) 2026 li303

#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFiUdp.h>
#include <time.h>
#include "HalLed.h"
#include "Effects.h"

enum ConnMode : uint8_t {
  CONN_MODE_BLE = 0,   // 蓝牙模式：仅启用 BLE 远程控制，不初始化 WiFi / HTTP / UDP
  CONN_MODE_WIFI = 1   // WiFi 模式：仅启用 WiFi（AP 配网 + STA 局域网 HTTP），不启用 BLE
};

class WebRouter {
 public:
  /**
   * @brief 构造 HTTP API 路由与配网控制器。
   */
  WebRouter(HalLed& led, Effects& effects);
  /**
   * @brief 按已保存的远程模式启动：蓝牙模式不初始化 WiFi；WiFi 模式不启用 BLE。
   * @param apNameBase const char* AP 名称前缀。
   * @param apPwd const char* AP 密码，空字符串表示无密码。
   * @note 首次开机尚未选择模式时既不初始化 WiFi 也不启动 WebServer。
   */
  void begin(const char* apNameBase, const char* apPwd);
  /** @brief 是否已选择远程模式（NVS 中存在 mode 键）。 */
  bool hasConnMode() const;
  /** @brief 当前远程模式（CONN_MODE_BLE / CONN_MODE_WIFI）。 */
  uint8_t connMode() const;
  /** @brief 当前是否为 WiFi 模式（已选择且 mode == CONN_MODE_WIFI）。 */
  bool isWifiMode() const;
  /** @brief 远程模式名称 "ble" / "wifi"。 */
  const char* connModeName() const;
  /** @brief 保存远程模式（NVS），不立即生效，通常随后重启。 */
  bool setConnMode(uint8_t mode);
  /** @brief 保存远程模式并按需清空 WiFi 凭据后重启，用于首次选择或切换模式。 */
  void switchConnMode(uint8_t mode, bool clearWifi);
  /**
   * @brief 处理 Web 请求与后台状态更新。
   * @return 无。
   * @note 需在主循环中高频调用。
   * @throws 无异常抛出。
   */
  void handle();
  /**
   * @brief 查询是否处于配网模式。
   * @return bool true 表示配网中，false 表示已完成。
   * @note 该状态会影响 UI 展示。
   * @throws 无异常抛出。
   */
  bool isProvisioning() const;
  /**
   * @brief 查询 STA 是否已连接。
   * @return bool true 表示已连接。
   * @note 仅反映内部连接状态。
   * @throws 无异常抛出。
   */
  bool isStaConnected() const;
  /**
   * @brief 获取当前 AP SSID。
   * @param out char* 输出缓冲区。
   * @param n size_t 缓冲区长度。
   * @return 无。
   * @note 结果以 '\0' 结尾。
   * @throws 无异常抛出。
   */
  void getApSsid(char* out, size_t n) const;
  /**
   * @brief 获取当前 AP IP。
   * @param out char* 输出缓冲区。
   * @param n size_t 缓冲区长度。
   * @return 无。
   * @note 结果以 '\0' 结尾。
   * @throws 无异常抛出。
   */
  void getApIp(char* out, size_t n) const;
  /**
   * @brief 获取当前 STA IP。
   * @param out char* 输出缓冲区。
   * @param n size_t 缓冲区长度。
   * @return 无。
   * @note 未连接时输出为空字符串。
   * @throws 无异常抛出。
   */
  void getStaIp(char* out, size_t n) const;
  /**
   * @brief 触发重新配网流程。
   * @return 无。
   * @note 会切换到 AP 配网模式。
   * @throws 无异常抛出。
   */
  void reprovision();
  /**
   * @brief 保存当前状态到指定场景槽。
   * @param slot uint8_t 场景槽位（从 1 开始）。
   * @return bool 成功返回 true，失败返回 false。
   * @note 失败可能因为槽位无效或存储错误。
   * @throws 无异常抛出。
   */
  bool saveScene(uint8_t slot);
  /**
   * @brief 应用指定场景槽的状态。
   * @param slot uint8_t 场景槽位（从 1 开始）。
   * @return bool 成功返回 true，失败返回 false。
   * @note 失败可能因为槽位无效或读取错误。
   * @throws 无异常抛出。
   */
  bool applyScene(uint8_t slot);
  /**
   * @brief 获取当前状态 JSON 快照（与 /api/status 相同）。
   * @return String JSON 字符串。
   * @note 供 BLE 等其他控制通道复用，避免重复拼装状态格式。
   * @throws 无异常抛出。
   */
  String stateJson() const;
  /** @brief 当前 WiFi 配网进程状态 JSON（与 /api/wifi/status 相同）。 */
  String wifiStatusJson() const;
  /**
   * @brief 扫描附近 2.4 GHz WiFi 并返回 JSON。
   * @param maxItems 0 表示返回全部；非 0 时按信号强度取前 N 个（最多 8 个，供 BLE 短特征使用）。
   */
  String wifiScanJson(uint8_t maxItems = 0);
  /**
   * @brief 保存 WiFi 凭据并发起 STA 连接（期间开启 AP 热点兜底）。
   * @param ssid 1–32 字节；pwd 0–64 字节。
   * @return 参数合法并已发起连接返回 true。
   */
  bool wifiConfigure(const String& ssid, const String& pwd);
  /** @brief 清除已保存 WiFi 凭据并回到 AP 配网模式。 */
  void wifiForget();
 private:
  HalLed& _led;
  Effects& _effects;
  WebServer _server;
  Preferences _prefs;
  DNSServer _dns;
  WiFiUDP _udp;
  bool _udpStarted = false;
  uint8_t _connMode = CONN_MODE_BLE;
  bool _hasConnMode = false;
  bool _provisioning = true;
  String _apSsid;
  bool _staConnecting = false;
  uint32_t _staStartMs = 0;
  uint32_t _staTimeoutMs = 60000;
  bool _staFinalizePending = false;
  uint32_t _staFinalizeAtMs = 0;
  uint32_t _staLastFailMs = 0;
  int _staLastFailCode = 0;
  bool _timeSyncPending = false;
  bool _timeSynced = false;
  bool _ntpStarted = false;
  uint32_t _ntpStartMs = 0;
  bool _mdnsStarted = false;
  bool _dnsRunning = false;
  const uint16_t _lightMinIntervalMs = 16;
  uint32_t _lastLightUpdateMs = 0;
  String _lastLightResponse;
  void handleUdpDiscovery();
  void startUdpDiscovery();
  void stopUdpDiscovery();
  String buildDiscoveryReply() const;
  /**
   * @brief 处理 WiFi 状态查询接口。
   * @return 无。
   * @note 返回 JSON 数据。
   * @throws 无异常抛出。
   */
  void handleApiWifiStatus();
  void handleApiWifiScan();
  /**
   * @brief 处理 WiFi 配置接口。
   * @return 无。
   * @note 读取请求参数并尝试连接。
   * @throws 无异常抛出。
   */
  void handleApiWifiConfig();
  /**
   * @brief 处理忘记 WiFi 的接口。
   * @return 无。
   * @note 清除已保存的 WiFi 信息。
   * @throws 无异常抛出。
   */
  void handleApiWifiForget();
  /**
   * @brief 处理灯光总体状态查询接口。
   * @return 无。
   * @note 返回包含灯光与效果的 JSON。
   * @throws 无异常抛出。
   */
  void handleApiStatus();
  void handleApiDiag();
  /**
   * @brief 处理灯光基础参数设置接口。
   * @return 无。
   * @note 包括色温与亮度等。
   * @throws 无异常抛出。
   */
  void handleApiLight();
  /**
   * @brief 处理效果参数设置接口。
   * @return 无。
   * @note 包括模式、速度、颜色等。
   * @throws 无异常抛出。
   */
  void handleApiEffect();
  void handleApiConfig();
  void handleApiTurntable();
  /**
   * @brief 处理电源开关控制接口。
   * @return 无。
   * @note 可能影响 RGB 与 CCT 开关。
   * @throws 无异常抛出。
   */
  void handleApiPower();
  /**
   * @brief 处理保存场景的接口。
   * @return 无。
   * @note 读取槽位参数并保存。
   * @throws 无异常抛出。
   */
  void handleApiSceneSave();
  /**
   * @brief 处理应用场景的接口。
   * @return 无。
   * @note 读取槽位参数并应用。
   * @throws 无异常抛出。
   */
  void handleApiSceneApply();
  /**
   * @brief 启动 AP 配网模式。
   * @param apPwd const char* AP 密码。
   * @return 无。
   * @note 会启动 DNS 以及 WebServer。
   * @throws 无异常抛出。
   */
  void startAp(const char* apPwd);
  /**
   * @brief 发送通用 CORS 响应头。
   * @return 无。
   * @note 用于跨域 API 请求。
   * @throws 无异常抛出。
   */
  void sendApiCors();
  /**
   * @brief 构建当前系统状态 JSON。
   * @return String JSON 字符串。
   * @note 用于前端状态刷新。
   * @throws 无异常抛出。
   */
  String buildStateJson() const;
  /**
   * @brief 构建 WiFi 状态 JSON。
   * @return String JSON 字符串。
   * @note 包含配网与连接信息。
   * @throws 无异常抛出。
   */
  String buildWifiStatusJson() const;
  /**
   * @brief 从请求参数更新灯光状态。
   * @return bool 成功返回 true，参数非法返回 false。
   * @note 仅处理灯光基础参数。
   * @throws 无异常抛出。
   */
  bool updateLightFromArgs();
  /**
   * @brief 从请求参数应用效果设置。
   * @return 无。
   * @note 需要先通过 updateLightFromArgs 完成基础同步。
   * @throws 无异常抛出。
   */
  bool applyEffectFromArgs();
};
