#include "screen_saver.h"

void ScreenSaver::update(uint32_t buttons, bool usbSuspended, uint8_t sleepMin, uint32_t nowUs) {
  if (!started_) {
    started_ = true;
    prev_ = buttons;
    lastActivityUs_ = lastShiftUs_ = nowUs;
  }
  const bool activity = buttons != prev_;
  prev_ = buttons;
  if (activity) lastActivityUs_ = nowUs;

  const uint64_t idleLimit = static_cast<uint64_t>(sleepMin) * 60000000ull;
  const bool idle = sleepMin != 0 && static_cast<uint64_t>(nowUs - lastActivityUs_) >= idleLimit;
  const bool sleep = usbSuspended || idle;

  if (sleep != asleep_) {
    asleep_ = sleep;
    if (!sleep) {  // acordou: anda a origem
      shift_ = static_cast<uint8_t>((shift_ + 1) % kMaxShift);
      lastShiftUs_ = nowUs;
    }
    ++revision_;
    return;
  }
  if (!asleep_ && nowUs - lastShiftUs_ >= kShiftEveryUs) {
    shift_ = static_cast<uint8_t>((shift_ + 1) % kMaxShift);
    lastShiftUs_ = nowUs;
    ++revision_;
  }
}
