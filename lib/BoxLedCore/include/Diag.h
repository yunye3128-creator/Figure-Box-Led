// SPDX-License-Identifier: MIT
// Copyright (c) 2026 li303

#pragma once
#include <Arduino.h>
#include <stdint.h>

/**
 * @brief 运行时性能诊断计数器（主循环、show()、帧间隔与丢帧）。
 *
 * 所有耗时单位为微秒（micros()）。统计只累加，不参与业务逻辑，可通过
 * reset() 或 /api/diag?reset=1 清零后重新采样。
 */
class Diag {
 public:
  enum Stage : uint8_t {
    STAGE_WEB = 0,
    STAGE_EFFECTS = 1,
    STAGE_MENU = 2,
    STAGE_COUNT = 3,
  };

  static Diag& instance();

  /// 清空所有统计；目标帧周期保持不变。
  void reset();
  /// 设置期望帧周期（微秒），用于丢帧统计，默认 10000（100 FPS）。
  void setFrameTargetUs(uint32_t periodUs);

  /// 主循环一次迭代：startUs 为本轮起点，durationUs 为本轮总耗时。
  void recordLoop(uint32_t startUs, uint32_t durationUs);
  /// 主循环内某个阶段的耗时。
  void recordStage(Stage stage, uint32_t durationUs);
  /// 一次 WS2812 发送：startUs 为调用 show() 前时间，durationUs 为发送耗时。
  void recordShow(uint32_t startUs, uint32_t durationUs);
  /// 关闭 RGB 输出时调用，避免把停机时间误算成帧间隔/丢帧。
  void markShowIdle();

  uint32_t targetFrameUs() const { return _targetFrameUs; }
  /// 以 JSON 字符串输出当前统计。
  String toJson() const;

 private:
  struct Stat {
    uint32_t count = 0;
    uint64_t sumUs = 0;
    uint32_t maxUs = 0;
    uint32_t lastUs = 0;
    void add(uint32_t v);
    uint32_t avgUs() const;
  };
  struct IntervalStat {
    uint32_t count = 0;
    uint64_t sumUs = 0;
    uint32_t maxUs = 0;
    uint32_t lastUs = 0;
    void add(uint32_t v);
    uint32_t avgUs() const;
  };

  Diag();

  Stat _loop;
  Stat _show;
  Stat _stage[STAGE_COUNT];
  IntervalStat _loopInterval;
  IntervalStat _frameInterval;

  uint32_t _lastLoopStartUs = 0;
  bool _hasLoopStart = false;

  uint32_t _lastShowStartUs = 0;
  bool _hasShowStart = false;

  // 一段连续输出期间的丢帧统计。
  bool _frameActive = false;
  uint32_t _frameActiveStartUs = 0;
  uint32_t _frameActiveCount = 0;
  uint32_t _frameActiveMissed = 0;
  uint32_t _frameMissed = 0;

  uint32_t _targetFrameUs = 10000;
};
