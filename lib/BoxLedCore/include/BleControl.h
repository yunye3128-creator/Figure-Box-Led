// SPDX-License-Identifier: MIT
// Copyright (c) 2026 li303

#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include "HalLed.h"
#include "Effects.h"
#include "WebRouter.h"

class NimBLEServer;
class NimBLECharacteristic;

/**
 * @brief BLE 控制服务（NimBLE 外设，仅蓝牙模式启用）。
 *
 * GATT 服务使用 128 位自定义 UUID，提供：
 * - Command（写）：文本命令，语法与 HTTP 查询接口一致，最长 240 字节；
 * - State（读）：当前系统状态 JSON（与 `/api/status` 相同）；
 * - Event（读/通知）：`OK ...` / `ERR:...` 命令结果，`CHG` 表示状态被其他来源修改。
 *
 * 蓝牙模式与 WiFi 模式解耦：本服务不包含任何 WiFi 配网命令；WiFi 配网仅在 WiFi 模式下
 * 通过 HTTP 接口完成。
 *
 * NimBLE 回调运行在 NimBLE host 任务，只负责入队/置位；所有业务操作与状态同步
 * 都在主循环 `handle()` 中执行，避免与 Effects/MenuUI/NVS 并发访问。
 */
class BleControl {
 public:
  /**
   * @brief 构造 BLE 控制对象。
   * @param led 灯光硬件对象。
   * @param effects 效果引擎对象。
   * @param web Web 路由对象（复用状态 JSON 与场景保存/应用）。
   */
  BleControl(HalLed& led, Effects& effects, WebRouter& web);

  /**
   * @brief 初始化 NimBLE、注册 GATT 服务并开始广播。
   * @param nameBase 广播名前缀，最终名称为 `<nameBase>-BLE-<MAC后四位>`。
   * @note 需在 StateManager::begin() 之后调用。
   */
  void begin(const char* nameBase = "ShowBox");

  /**
   * @brief 主循环轮询：同步连接状态、执行命令队列、推送状态变化事件。
   * @note 需在主循环中高频调用，不阻塞。
   */
  void handle();

  /**
   * @brief NimBLE 连接/断开回调（host 任务上下文），只置位不操作业务。
   * @param connected true 表示已连接。
   */
  void onBleConnect(bool connected);

  /**
   * @brief 将客户端写入的命令拷贝进环形队列（host 任务上下文）。
   * @param data 命令字节。
   * @param len 命令长度。
   * @return bool 入队成功返回 true；过长或队列满返回 false（由 handle 发错误事件）。
   */
  bool enqueueCommand(const uint8_t* data, size_t len);

 private:
  static const uint8_t CMD_SLOTS = 4;
  static const uint8_t CMD_MAX = 240;
  struct CmdSlot {
    uint16_t len;
    char data[CMD_MAX + 1];
  };

  HalLed& _led;
  Effects& _effects;
  WebRouter& _web;
  NimBLEServer* _server = nullptr;
  NimBLECharacteristic* _stateChar = nullptr;
  NimBLECharacteristic* _eventChar = nullptr;

  CmdSlot _queue[CMD_SLOTS];
  volatile uint8_t _qHead = 0;
  volatile uint8_t _qTail = 0;
  portMUX_TYPE _qMux = portMUX_INITIALIZER_UNLOCKED;

  volatile uint8_t _connectedFlag = 0;
  volatile uint8_t _rejectFlag = 0;  // 0 无，1 队列满，2 命令过长
  bool _connectedSynced = false;
  bool _stateInitialized = false;
  String _lastStateJson;
  uint32_t _lastChangeCheckMs = 0;

  void syncConnection();
  void clearQueue();
  bool popCommand(CmdSlot& out);
  void refreshState(bool notifyChange);
  void pushEvent(const char* msg);
  const char* execCommand(char* line);
  const char* cmdLight(char* query);
  const char* cmdEffect(char* query);
  const char* cmdTurntable(char* query);
  const char* cmdPower(char* query);
  const char* cmdConfig(char* query);
  const char* cmdScene(char* query, bool save);
};
