// SPDX-License-Identifier: MIT
// Copyright (c) 2026 li303

#include "Diag.h"
#include <stdio.h>

void Diag::Stat::add(uint32_t v) {
  ++count;
  sumUs += v;
  if (v > maxUs) maxUs = v;
  lastUs = v;
}

uint32_t Diag::Stat::avgUs() const {
  if (count == 0) return 0;
  return (uint32_t)(sumUs / count);
}

void Diag::IntervalStat::add(uint32_t v) {
  ++count;
  sumUs += v;
  if (v > maxUs) maxUs = v;
  lastUs = v;
}

uint32_t Diag::IntervalStat::avgUs() const {
  if (count == 0) return 0;
  return (uint32_t)(sumUs / count);
}

Diag& Diag::instance() {
  static Diag d;
  return d;
}

Diag::Diag() {}

void Diag::reset() {
  _loop = Stat();
  _show = Stat();
  for (uint8_t i = 0; i < STAGE_COUNT; ++i) _stage[i] = Stat();
  _loopInterval = IntervalStat();
  _frameInterval = IntervalStat();

  _lastLoopStartUs = 0;
  _hasLoopStart = false;
  _lastShowStartUs = 0;
  _hasShowStart = false;

  _frameActive = false;
  _frameActiveStartUs = 0;
  _frameActiveCount = 0;
  _frameActiveMissed = 0;
  _frameMissed = 0;
}

void Diag::setFrameTargetUs(uint32_t periodUs) {
  if (periodUs < 1000) periodUs = 1000;
  _targetFrameUs = periodUs;
}

void Diag::recordLoop(uint32_t startUs, uint32_t durationUs) {
  if (_hasLoopStart) {
    _loopInterval.add(startUs - _lastLoopStartUs);
  }
  _lastLoopStartUs = startUs;
  _hasLoopStart = true;
  _loop.add(durationUs);
}

void Diag::recordStage(Stage stage, uint32_t durationUs) {
  if (stage >= STAGE_COUNT) return;
  _stage[stage].add(durationUs);
}

void Diag::recordShow(uint32_t startUs, uint32_t durationUs) {
  _show.add(durationUs);

  if (_hasShowStart) {
    _frameInterval.add(startUs - _lastShowStartUs);
  }
  _lastShowStartUs = startUs;
  _hasShowStart = true;

  if (!_frameActive) {
    _frameActive = true;
    _frameActiveStartUs = startUs;
    _frameActiveCount = 1;
    _frameActiveMissed = 0;
    return;
  }

  ++_frameActiveCount;
  uint32_t elapsedUs = startUs - _frameActiveStartUs;
  uint32_t expected = elapsedUs / _targetFrameUs + 1;
  if (expected > _frameActiveCount) {
    uint32_t deficit = expected - _frameActiveCount;
    if (deficit > _frameActiveMissed) {
      _frameMissed += deficit - _frameActiveMissed;
      _frameActiveMissed = deficit;
    }
  }
}

void Diag::markShowIdle() {
  _hasShowStart = false;
  _frameActive = false;
}

String Diag::toJson() const {
  String out;
  out.reserve(700);
  char b[256];
  const uint32_t avgFrameUs = _frameInterval.avgUs();
  const uint32_t fpsX10 = avgFrameUs ? (uint32_t)(10000000ULL / avgFrameUs) : 0;

  snprintf(b, sizeof(b), "{\"uptime_ms\":%lu,\"target_frame_us\":%lu,",
           (unsigned long)millis(), (unsigned long)_targetFrameUs);
  out += b;

  snprintf(b, sizeof(b),
           "\"loop\":{\"count\":%lu,\"avg_us\":%lu,\"max_us\":%lu,\"last_us\":%lu,"
           "\"interval_avg_us\":%lu,\"interval_max_us\":%lu,\"interval_last_us\":%lu},",
           (unsigned long)_loop.count, (unsigned long)_loop.avgUs(),
           (unsigned long)_loop.maxUs, (unsigned long)_loop.lastUs,
           (unsigned long)_loopInterval.avgUs(), (unsigned long)_loopInterval.maxUs,
           (unsigned long)_loopInterval.lastUs);
  out += b;

  snprintf(b, sizeof(b),
           "\"show\":{\"count\":%lu,\"avg_us\":%lu,\"max_us\":%lu,\"last_us\":%lu},",
           (unsigned long)_show.count, (unsigned long)_show.avgUs(),
           (unsigned long)_show.maxUs, (unsigned long)_show.lastUs);
  out += b;

  snprintf(b, sizeof(b),
           "\"frame\":{\"count\":%lu,\"missed\":%lu,\"avg_interval_us\":%lu,"
           "\"max_interval_us\":%lu,\"last_interval_us\":%lu,\"fps_x10\":%lu},",
           (unsigned long)_show.count, (unsigned long)_frameMissed,
           (unsigned long)_frameInterval.avgUs(), (unsigned long)_frameInterval.maxUs,
           (unsigned long)_frameInterval.lastUs, (unsigned long)fpsX10);
  out += b;

  static const char* const stageNames[STAGE_COUNT] = {"web", "effects", "menu"};
  out += "\"stages\":{";
  for (uint8_t i = 0; i < STAGE_COUNT; ++i) {
    if (i) out += ",";
    snprintf(b, sizeof(b),
             "\"%s\":{\"count\":%lu,\"avg_us\":%lu,\"max_us\":%lu,\"last_us\":%lu}",
             stageNames[i], (unsigned long)_stage[i].count,
             (unsigned long)_stage[i].avgUs(), (unsigned long)_stage[i].maxUs,
             (unsigned long)_stage[i].lastUs);
    out += b;
  }
  out += "}}";
  return out;
}
