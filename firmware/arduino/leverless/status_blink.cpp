#include "status_blink.h"

namespace {
constexpr uint32_t kPeriod = kBlinkOnMs + kBlinkOffMs;

uint32_t groupMs(uint8_t n) { return n ? n * kPeriod - kBlinkOffMs : 0; }

// Dentro de um grupo de n piscadas: aceso?
bool onInGroup(uint8_t n, uint32_t t) {
  if (t >= groupMs(n)) return false;
  return (t % kPeriod) < kBlinkOnMs;
}
}  // namespace

uint8_t socdBlinkCount(SocdMode socd) {
  switch (socd) {
    case SocdMode::Neutral: return 1;
    case SocdMode::UpPriority: return 2;
    case SocdMode::LastWin: return 3;
    case SocdMode::FirstWin: return 4;
    case SocdMode::Bypass: return 3;
  }
  return 1;
}

BlinkPlan statusPlan(SocdMode socd, uint8_t profile) {
  BlinkPlan p;
  p.first = socdBlinkCount(socd);
  p.firstColor = socd == SocdMode::Bypass ? BlinkColor::Magenta : BlinkColor::Mode;
  p.second = static_cast<uint8_t>((profile % 4) + 1);
  return p;
}

BlinkPlan countPlan(uint8_t n) {
  BlinkPlan p;
  p.first = n;
  p.firstColor = BlinkColor::White;
  p.second = 0;
  return p;
}

uint32_t planDurationMs(const BlinkPlan& p) {
  uint32_t d = groupMs(p.first);
  if (p.second) d += (p.first ? kBlinkPauseMs : 0) + groupMs(p.second);
  return d;
}

BlinkColor colorAt(const BlinkPlan& p, uint32_t t) {
  const uint32_t g1 = groupMs(p.first);
  if (t < g1) return onInGroup(p.first, t) ? p.firstColor : BlinkColor::Off;
  if (!p.second) return BlinkColor::Off;
  const uint32_t start2 = g1 + (p.first ? kBlinkPauseMs : 0);
  if (t < start2) return BlinkColor::Off;
  return onInGroup(p.second, t - start2) ? BlinkColor::White : BlinkColor::Off;
}
