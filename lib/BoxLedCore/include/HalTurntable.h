// SPDX-License-Identifier: MIT
// Copyright (c) 2026 li303

#pragma once
#include <Arduino.h>
#include "StateManager.h"

class HalTurntable {
public:
  HalTurntable(uint8_t pinA, uint8_t pinB);
  void begin();

private:
  uint8_t _pinA;
  uint8_t _pinB;
  TurntableMode _lastApplied = TURNTABLE_STOP;
  bool _lastSoftOff = false;

  void applyFromState();
  void applyPins(TurntableMode mode);
  static void onEvent(Topic topic, const SystemState& s, void* ctx);
};
