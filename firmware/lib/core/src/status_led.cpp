#include "status_led.h"

namespace {

// Fase de uma piscada periódica: true na parte acesa.
bool blinkOn(uint32_t nowUs, uint32_t periodUs, uint32_t onUs) { return nowUs % periodUs < onUs; }

LedColor fromPlan(BlinkColor c) {
  switch (c) {
    case BlinkColor::Off:
      return LedColor::Off;
    case BlinkColor::Mode:
      return LedColor::Mode;
    case BlinkColor::White:
      return LedColor::White;
    case BlinkColor::Magenta:
      return LedColor::Magenta;
  }
  return LedColor::Off;
}

}  // namespace

LedDecision ledDecide(const LedState& s, uint32_t nowUs, bool planActive, BlinkColor planNow) {
  LedDecision d;
  if (s.safeMode) {  // alterna a cada 0,5 s
    d.color = blinkOn(nowUs, 1000000, 500000) ? LedColor::Red : LedColor::Blue;
  } else if (s.confirming) {  // 5 Hz
    d.color = blinkOn(nowUs, 200000, 100000) ? LedColor::White : LedColor::Off;
  } else if (s.webMode) {  // 1 Hz
    d.color = blinkOn(nowUs, 1000000, 500000) ? LedColor::White : LedColor::Off;
  } else if (s.layer) {
    d.color = LedColor::White;
  } else if (s.bootCombo) {  // 4 Hz
    const LedColor c = s.bootComboWhite ? LedColor::White : LedColor::NewMode;
    d.color = blinkOn(nowUs, 250000, 125000) ? c : LedColor::Off;
  } else if (planActive) {
    d.plan = planNow;
    d.color = fromPlan(planNow);
  } else if (!s.mounted) {  // 1 Hz
    d.color = blinkOn(nowUs, 1000000, 500000) ? LedColor::Mode : LedColor::Off;
  } else if (s.lock) {  // 100 ms apagado a cada 2 s
    d.color = blinkOn(nowUs, 2000000, 1900000) ? LedColor::Mode : LedColor::Off;
  } else {
    d.color = LedColor::Mode;
  }
  return d;
}

uint32_t buzzerHz(bool lock, BlinkColor plan) {
  if (lock) return 0;
  if (plan == BlinkColor::Mode || plan == BlinkColor::Magenta) return kBuzzHighHz;
  if (plan == BlinkColor::White) return kBuzzLowHz;
  return 0;
}

bool samePlan(const BlinkPlan& a, const BlinkPlan& b) {
  return a.first == b.first && a.firstColor == b.firstColor && a.second == b.second && a.warn == b.warn;
}
