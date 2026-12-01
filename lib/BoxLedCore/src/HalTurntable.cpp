// SPDX-License-Identifier: MIT
// Copyright (c) 2026 li303

#include "HalTurntable.h"
#include "StateManager.h"

HalTurntable::HalTurntable(uint8_t pinA, uint8_t pinB) : _pinA(pinA), _pinB(pinB) {}

void HalTurntable::begin() {
  pinMode(_pinA, OUTPUT);
  pinMode(_pinB, OUTPUT);
  digitalWrite(_pinA, LOW);
  digitalWrite(_pinB, LOW);

  StateManager::instance().subscribe(TOPIC_CONFIG_CHANGE, HalTurntable::onEvent, this);
  applyFromState();
}

void HalTurntable::onEvent(Topic topic, const SystemState&, void* ctx) {
  if (!ctx) return;
  if (topic != TOPIC_CONFIG_CHANGE) return;
  ((HalTurntable*)ctx)->applyFromState();
}

void HalTurntable::applyFromState() {
  const SystemState& s = StateManager::instance().get();

  bool softOff = s.softOff;
  TurntableMode desired = (TurntableMode)s.turntableMode;
  if (desired != TURNTABLE_STOP && desired != TURNTABLE_CW && desired != TURNTABLE_CCW) {
    desired = TURNTABLE_STOP;
  }
  if (softOff) {
    desired = TURNTABLE_STOP;
  }

  if (desired == _lastApplied && softOff == _lastSoftOff) {
    return;
  }

  _lastApplied = desired;
  _lastSoftOff = softOff;
  applyPins(desired);
}

void HalTurntable::applyPins(TurntableMode mode) {
  bool aHigh = false;
  bool bHigh = false;
  if (mode == TURNTABLE_CW) {
    aHigh = true;
    bHigh = false;
  } else if (mode == TURNTABLE_CCW) {
    aHigh = false;
    bHigh = true;
  } else {
    aHigh = false;
    bHigh = false;
  }

  if (aHigh && bHigh) {
    aHigh = false;
    bHigh = false;
  }

  digitalWrite(_pinA, LOW);
  digitalWrite(_pinB, LOW);
  if (aHigh) digitalWrite(_pinA, HIGH);
  if (bHigh) digitalWrite(_pinB, HIGH);
}
