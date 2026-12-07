#include "config.h"

#include "buttons.h"

namespace {
bool exactlyOne(uint32_t m) { return m != 0 && (m & (m - 1)) == 0; }
}  // namespace

bool applyBootCombo(uint32_t held, Config& cfg) {
  using namespace btn;
  const uint32_t dir = held & DIRECTIONS;
  const bool s1 = held & S1;
  const bool s2 = held & S2;
  if (s1 == s2 || !exactlyOne(dir)) return false;  // nenhum ou os dois modificadores

  const Config before = cfg;
  if (s1) {
    if (dir == LEFT) cfg.dpad = DpadMode::Dpad;
    if (dir == DOWN) cfg.dpad = DpadMode::LeftStick;
    if (dir == RIGHT) cfg.dpad = DpadMode::RightStick;
  } else {
    if (dir == UP) cfg.socd = SocdMode::UpPriority;
    if (dir == LEFT) cfg.socd = SocdMode::Neutral;
    if (dir == RIGHT) cfg.socd = SocdMode::LastWin;
  }
  return !(cfg == before);
}

bool isValid(const Config& cfg) {
  return static_cast<uint8_t>(cfg.socd) <= static_cast<uint8_t>(SocdMode::LastWin) &&
         static_cast<uint8_t>(cfg.dpad) <= static_cast<uint8_t>(DpadMode::RightStick);
}
