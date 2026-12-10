#include "stuck_input.h"

#include "buttons.h"
#include "config.h"

void StuckInputDetector::begin(uint32_t bootHeld, uint32_t comboMask, uint32_t nowMs) {
  static_assert(kBits == kButtons && ((1u << kBits) - 1) == btn::ALL,
                "StuckInputDetector::kBits tem de ser kButtons (A-P3.4)");
  const uint32_t valid = (1u << kBits) - 1;
  prev_ = bootHeld & valid;
  sinceBoot_ = bootHeld & ~comboMask & valid;
  bootStuck_ = idleStuck_ = 0;
  startMs_ = lastCheckMs_ = nowMs;
  for (auto& t : lastChangeMs_) t = nowMs;
  started_ = true;
}

void StuckInputDetector::update(uint32_t held, uint32_t nowMs) {
  if (!started_) begin(held, 0, nowMs);
  const uint32_t valid = (1u << kBits) - 1;
  held &= valid;
  const uint32_t changed = held ^ prev_;
  if (changed) {
    for (uint32_t m = changed; m != 0; m &= m - 1) lastChangeMs_[__builtin_ctz(m)] = nowMs;
    idleStuck_ &= ~changed;
    prev_ = held;
  }
  sinceBoot_ &= held;  // soltou uma vez: deixa de ser "desde o boot"
  bootStuck_ &= sinceBoot_;
  if (nowMs - lastCheckMs_ < 250) return;
  lastCheckMs_ = nowMs;
  if (nowMs - startMs_ >= kStuckBootMs) bootStuck_ = sinceBoot_;
  for (uint32_t m = held & ~idleStuck_; m != 0; m &= m - 1) {
    const int i = __builtin_ctz(m);
    if (nowMs - lastChangeMs_[i] >= kStuckIdleMs) idleStuck_ |= 1u << i;
  }
}

StuckReason StuckInputDetector::reason() const {
  if (bootStuck_) return StuckReason::SinceBoot;
  if (idleStuck_) return StuckReason::NoChange;
  return StuckReason::None;
}

bool IdleTicker::due(uint32_t nowMs, bool idle) {
  if (!idle) return false;
  if (started_ && nowMs - lastMs_ < periodMs_) return false;
  started_ = true;
  lastMs_ = nowMs;
  return true;
}
