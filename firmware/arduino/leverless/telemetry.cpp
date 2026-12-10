#include "telemetry.h"

void Telemetry::update(uint32_t raw, uint32_t debounced, uint32_t nowUs) {
  if (!started_) {
    started_ = true;
    lastRaw_ = raw;
    lastDebounced_ = debounced;
    lastUs_ = windowStartUs_ = nowUs;
    return;
  }

  const uint32_t rawChanged = raw ^ lastRaw_;
  const uint32_t debChanged = debounced ^ lastDebounced_;
  const uint32_t pressed = debChanged & debounced;
  const uint32_t held = rawChanged & ~debChanged;  // o debounce segurou
  const uint32_t valid = (1u << kButtons) - 1;
  for (uint32_t m = (pressed | held) & valid; m != 0; m &= m - 1) {
    const int i = __builtin_ctz(m);
    if (pressed & (1u << i)) ++presses_[i];
    if (held & (1u << i)) ++bounces_[i];
  }
  lastRaw_ = raw;
  lastDebounced_ = debounced;

  const uint32_t gap = nowUs - lastUs_;
  if (gap > gapUs_) gapUs_ = gap;
  loopHist_.add(gap);
  lastUs_ = nowUs;
  ++loops_;
  if (nowUs - windowStartUs_ >= kWindowUs) {
    loopsPerSecond_ = static_cast<uint32_t>(
        static_cast<uint64_t>(loops_) * kWindowUs / (nowUs - windowStartUs_));
    maxGapUs_ = gapUs_;
    loops_ = gapUs_ = 0;
    windowStartUs_ = nowUs;
  }
}

void Telemetry::reset() {
  for (uint8_t i = 0; i < kButtons; ++i) presses_[i] = bounces_[i] = 0;
  loopHist_.reset();
}
