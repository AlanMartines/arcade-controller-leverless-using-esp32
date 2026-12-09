#include "config.h"

#include "buttons.h"

namespace {
bool exactlyOne(uint32_t m) { return m != 0 && (m & (m - 1)) == 0; }
}  // namespace

bool Profile::operator==(const Profile& o) const {
  if (socd != o.socd || dpad != o.dpad) return false;
  for (uint8_t i = 0; i < kButtons; ++i)
    if (remap[i] != o.remap[i]) return false;
  return true;
}

bool Config::operator==(const Config& o) const {
  if (mode != o.mode || lockMenu != o.lockMenu || active != o.active || rotation != o.rotation)
    return false;
  for (uint8_t i = 0; i < kProfiles; ++i)
    if (!(profiles[i] == o.profiles[i])) return false;
  return true;
}

bool applyBootCombo(uint32_t held, Config& cfg) {
  const Config before = cfg;

  if (held == (btn::S1 | btn::S2 | btn::A1)) {
    cfg = Config{};
    return cfg != before;
  }
  if (held == btn::B3) cfg.mode = InputMode::Hid;
  if (held == btn::B2) cfg.mode = InputMode::XInput;
  if (held == btn::B1) cfg.mode = InputMode::Switch;
  if (held == (btn::S2 | btn::A1)) cfg.profile().socd = SocdMode::Bypass;

  const uint32_t dir = held & btn::DIRECTIONS;
  const uint32_t rest = held & ~btn::DIRECTIONS;
  if (exactlyOne(dir) && (rest == btn::S1 || rest == btn::S2)) {
    Profile& p = cfg.profile();
    if (rest == btn::S1) {
      if (dir == btn::LEFT) p.dpad = DpadMode::Dpad;
      if (dir == btn::DOWN) p.dpad = DpadMode::LeftStick;
      if (dir == btn::RIGHT) p.dpad = DpadMode::RightStick;
    } else {
      if (dir == btn::LEFT) p.socd = SocdMode::Neutral;
      if (dir == btn::UP) p.socd = SocdMode::UpPriority;
      if (dir == btn::RIGHT) p.socd = SocdMode::LastWin;
      if (dir == btn::DOWN) p.socd = SocdMode::FirstWin;
    }
  }
  return cfg != before;
}

bool isValid(const Profile& p) {
  if (static_cast<uint8_t>(p.socd) > static_cast<uint8_t>(kLastSocdMode)) return false;
  if (static_cast<uint8_t>(p.dpad) > static_cast<uint8_t>(DpadMode::RightStick)) return false;
  for (uint8_t i = 0; i < kButtons; ++i)
    if (p.remap[i] >= kButtons && p.remap[i] != kNoButton) return false;
  return true;
}

bool isValid(const Config& cfg) {
  if (static_cast<uint8_t>(cfg.mode) > static_cast<uint8_t>(kLastInputMode)) return false;
  if (cfg.active >= kProfiles) return false;
  if (cfg.rotation >= kRotations) return false;
  for (const auto& p : cfg.profiles)
    if (!isValid(p)) return false;
  return true;
}

uint32_t applyRemap(uint32_t physical, const Profile& p) {
  uint32_t logical = 0;
  for (uint8_t i = 0; i < kButtons; ++i) {
    if ((physical & (1u << i)) && p.remap[i] != kNoButton) logical |= 1u << p.remap[i];
  }
  return logical;
}

uint32_t applyLock(uint32_t logical, const Config& cfg) {
  return cfg.lockMenu ? logical & ~(btn::S1 | btn::S2 | btn::A1) : logical;
}

uint32_t applyRotation(uint32_t buttons, uint8_t rotation) {
  uint32_t out = buttons & ~btn::DIRECTIONS;
  uint32_t dir = buttons & btn::DIRECTIONS;
  for (uint8_t i = 0; i < rotation % kRotations; ++i) {
    uint32_t next = 0;  // um passo de 90° no sentido horário
    if (dir & btn::UP) next |= btn::RIGHT;
    if (dir & btn::RIGHT) next |= btn::DOWN;
    if (dir & btn::DOWN) next |= btn::LEFT;
    if (dir & btn::LEFT) next |= btn::UP;
    dir = next;
  }
  return out | dir;
}

void encodeProfile(const Profile& p, uint8_t* out) {
  out[0] = static_cast<uint8_t>(p.socd);
  out[1] = static_cast<uint8_t>(p.dpad);
  for (uint8_t i = 0; i < kButtons; ++i) out[2 + i] = p.remap[i];
}

bool decodeProfile(const uint8_t* in, size_t len, Profile& p) {
  if (len < kProfileSize) return false;
  Profile tmp;
  tmp.socd = static_cast<SocdMode>(in[0]);
  tmp.dpad = static_cast<DpadMode>(in[1]);
  for (uint8_t i = 0; i < kButtons; ++i) tmp.remap[i] = in[2 + i];
  if (!isValid(tmp)) return false;
  p = tmp;
  return true;
}

size_t encodeConfig(const Config& cfg, uint8_t* out) {
  out[0] = kFormatVersion;
  out[1] = static_cast<uint8_t>(cfg.mode);
  out[2] = cfg.lockMenu ? 1 : 0;
  out[3] = cfg.active;
  out[4] = cfg.rotation;
  for (uint8_t i = 0; i < kProfiles; ++i)
    encodeProfile(cfg.profiles[i], out + kGlobalSize + i * kProfileSize);
  return kConfigSize;
}

bool decodeConfig(const uint8_t* in, size_t len, Config& cfg) {
  if (in == nullptr || len < 1) return false;
  size_t global;
  if (in[0] == kFormatVersion && len >= kConfigSize) {
    global = kGlobalSize;
  } else if (in[0] == kFormatVersionV1 && len >= kConfigSizeV1) {
    global = kGlobalSizeV1;  // firmware 2.0: sem giro
  } else {
    return false;
  }
  if (in[2] > 1) return false;
  Config tmp;
  tmp.mode = static_cast<InputMode>(in[1]);
  tmp.lockMenu = in[2] == 1;
  tmp.active = in[3];
  tmp.rotation = global == kGlobalSize ? in[4] : 0;
  for (uint8_t i = 0; i < kProfiles; ++i) {
    if (!decodeProfile(in + global + i * kProfileSize, kProfileSize, tmp.profiles[i]))
      return false;
  }
  if (!isValid(tmp)) return false;
  cfg = tmp;
  return true;
}
