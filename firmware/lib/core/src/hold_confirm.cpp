#include "hold_confirm.h"

#include "buttons.h"

void HoldConfirm::start(uint32_t held, uint32_t nowUs) {
  active_ = true;
  armed_ = !(held & btn::S2);
  holding_ = false;
  startUs_ = nowUs;
}

HoldConfirm::Result HoldConfirm::update(uint32_t held, uint32_t nowUs) {
  if (!active_) return Result::Idle;
  if (nowUs - startUs_ >= kConfirmWindowUs) {
    active_ = false;
    return Result::Expired;
  }
  const bool s2Alone = held == btn::S2;
  if (!(held & btn::S2)) armed_ = true;
  if (!armed_ || !s2Alone) {
    holding_ = false;
    return Result::Waiting;
  }
  if (!holding_) {
    holding_ = true;
    holdStartUs_ = nowUs;
  } else if (nowUs - holdStartUs_ >= kConfirmHoldUs) {
    active_ = false;
    return Result::Confirmed;
  }
  return Result::Waiting;
}

uint32_t HoldConfirm::remainingHoldUs(uint32_t nowUs) const {
  if (!active_) return 0;
  if (!holding_) return kConfirmHoldUs;
  const uint32_t held = nowUs - holdStartUs_;
  return held >= kConfirmHoldUs ? 0 : kConfirmHoldUs - held;
}
