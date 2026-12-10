#include "screen_saver.h"

void ScreenSaver::update(uint32_t buttons, bool usbSuspended, uint8_t sleepMin, uint32_t nowUs) {
  if (!started_) {
    started_ = true;
    prev_ = buttons;
    lastUs_ = nowUs;
  }
  const uint32_t dt = nowUs - lastUs_;  // diferença curta: certa na volta do relógio
  lastUs_ = nowUs;
  const bool activity = buttons != prev_;
  prev_ = buttons;
  idleUs_ = activity ? 0 : idleUs_ + dt;
  sinceShiftUs_ = (sinceShiftUs_ > UINT32_MAX - dt) ? UINT32_MAX : sinceShiftUs_ + dt;

  const uint64_t idleLimit = static_cast<uint64_t>(sleepMin) * 60000000ull;
  const bool idle = sleepMin != 0 && idleUs_ >= idleLimit;
  const bool sleep = usbSuspended || idle;

  if (sleep != asleep_) {
    asleep_ = sleep;
    if (!sleep) {  // acordou: anda a origem
      shift_ = static_cast<uint8_t>((shift_ + 1) % kMaxShift);
      sinceShiftUs_ = 0;
    }
    ++revision_;
    return;
  }
  if (!asleep_ && sinceShiftUs_ >= kShiftEveryUs) {
    shift_ = static_cast<uint8_t>((shift_ + 1) % kMaxShift);
    sinceShiftUs_ = 0;
    ++revision_;
  }
}
