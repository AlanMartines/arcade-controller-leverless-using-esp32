#include "boot_gate.h"

void BootComboGate::begin(uint32_t held, bool locked, uint32_t nowUs) {
  combo_ = held;
  locked_ = locked;
  releasing_ = false;
  startUs_ = nowUs;
  heldUs_ = 0;
  result_ = held ? BootGateResult::Waiting : BootGateResult::Ignore;
}

bool BootComboGate::holdReached(uint32_t nowUs) const {
  if (!locked_) return true;
  const uint32_t held = releasing_ ? heldUs_ : nowUs - startUs_;
  return held >= kLockedComboHoldUs;
}

BootGateResult BootComboGate::update(uint32_t held, uint32_t nowUs) {
  if (result_ != BootGateResult::Waiting) return result_;
  const uint32_t elapsed = nowUs - startUs_;
  if (held & ~combo_) {  // botão novo: cancela
    result_ = BootGateResult::Ignore;
    return result_;
  }
  if (!releasing_) {
    if (held == combo_) {
      heldUs_ = elapsed;
    } else {
      releasing_ = true;  // começou a soltar: o tempo segurado para aqui
      heldUs_ = elapsed;
    }
  }
  if (elapsed > kComboReleaseUs) {
    result_ = BootGateResult::Ignore;  // preso (ou segurou demais)
    return result_;
  }
  if (held == 0) {
    result_ = (locked_ && heldUs_ < kLockedComboHoldUs) ? BootGateResult::Ignore
                                                         : BootGateResult::Apply;
  }
  return result_;
}
