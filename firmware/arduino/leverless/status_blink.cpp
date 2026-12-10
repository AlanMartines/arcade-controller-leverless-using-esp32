#include "status_blink.h"

#include "config.h"
#include "conformity.h"

namespace {
constexpr uint32_t kPeriod = kBlinkOnMs + kBlinkOffMs;

uint32_t groupMs(uint8_t n) { return n ? n * kPeriod - kBlinkOffMs : 0; }

// Dentro de um grupo de n piscadas: aceso?
bool onInGroup(uint8_t n, uint32_t t) {
  if (t >= groupMs(n)) return false;
  return (t % kPeriod) < kBlinkOnMs;
}

constexpr uint32_t kWarnPeriod = kWarnOnMs + kWarnOffMs;
uint32_t warnMs(uint8_t n) { return n ? n * kWarnPeriod - kWarnOffMs : 0; }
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

bool blinkWarns(uint8_t c) {
  return (c & (conformity::kSocdOutOfRule | conformity::kFourWay | conformity::kDuplicateDirection |
               conformity::kDuplicateAttack)) != 0;
}

BlinkPlan statusPlan(SocdMode socd, uint8_t profile, uint8_t conformity) {
  BlinkPlan p;
  p.warn = blinkWarns(conformity) ? kWarnBlinks : 0;
  p.first = socdBlinkCount(socd);
  p.firstColor = socd == SocdMode::Bypass ? BlinkColor::Magenta : BlinkColor::Mode;
  p.second = static_cast<uint8_t>((profile % kProfiles) + 1);  // A-P3.4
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
  if (p.warn) d += (d ? kBlinkPauseMs : 0) + warnMs(p.warn);
  return d;
}

BlinkColor colorAt(const BlinkPlan& p, uint32_t t) {
  const uint32_t g1 = groupMs(p.first);
  if (t < g1) return onInGroup(p.first, t) ? p.firstColor : BlinkColor::Off;
  uint32_t end = g1;
  if (p.second) {
    const uint32_t start2 = g1 + (p.first ? kBlinkPauseMs : 0);
    if (t < start2) return BlinkColor::Off;
    if (t < start2 + groupMs(p.second))
      return onInGroup(p.second, t - start2) ? BlinkColor::White : BlinkColor::Off;
    end = start2 + groupMs(p.second);
  }
  if (!p.warn) return BlinkColor::Off;
  const uint32_t start3 = end + (end ? kBlinkPauseMs : 0);
  if (t < start3) return BlinkColor::Off;
  const uint32_t w = t - start3;
  if (w >= warnMs(p.warn)) return BlinkColor::Off;
  return (w % kWarnPeriod) < kWarnOnMs ? BlinkColor::White : BlinkColor::Off;
}
