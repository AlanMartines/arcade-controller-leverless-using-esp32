#include "config.h"

#include <string.h>

#include "buttons.h"

namespace {
bool exactlyOne(uint32_t m) { return m != 0 && (m & (m - 1)) == 0; }

bool sameRemap(const uint8_t* a, const uint8_t* b) {
  for (uint8_t i = 0; i < kButtons; ++i)
    if (a[i] != b[i]) return false;
  return true;
}

bool sameName(const char* a, const char* b, size_t n) { return memcmp(a, b, n) == 0; }

uint32_t get32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 |
         static_cast<uint32_t>(p[2]) << 16 | static_cast<uint32_t>(p[3]) << 24;
}

// Lê o bloco global (sem os perfis) de qualquer versão conhecida. false se
// algum valor for inválido. `global` recebe o tamanho do bloco global e
// `profileSize` o de cada perfil. Os perfis de `out` ficam no padrão.
bool decodeGlobal(const uint8_t* in, size_t len, Config& out, size_t& global,
                  size_t& profileSize) {
  if (in == nullptr || len < 1) return false;
  size_t need;
  switch (in[0]) {
    case kFormatVersion:
      global = kGlobalSize;
      profileSize = kProfileSize;
      need = kConfigSize;
      break;
    case kFormatVersionV3:
      global = kGlobalSizeV3;
      profileSize = kProfileSizeV3;
      need = kConfigSizeV3;
      break;
    case kFormatVersionV2:
      global = kGlobalSizeV2;
      profileSize = kProfileSizeV2;
      need = kConfigSizeV2;
      break;
    case kFormatVersionV1:
      global = kGlobalSizeV1;
      profileSize = kProfileSizeV2;
      need = kConfigSizeV1;
      break;
    default:
      return false;
  }
  if (len < need) return false;
  if (in[2] > 1) return false;
  Config tmp;
  tmp.mode = static_cast<InputMode>(in[1]);
  tmp.lockMenu = in[2] == 1;
  tmp.active = in[3];
  if (in[0] >= kFormatVersionV2) tmp.orientation = in[4];  // v2: giro 0..3
  if (in[0] >= kFormatVersionV3) {
    tmp.debounceUs = static_cast<uint16_t>(in[5] | (in[6] << 8));
    if (in[7] > 1) return false;
    tmp.debounceConfirm = in[7] == 1;
    tmp.hidLayout = static_cast<HidLayout>(in[8]);
    tmp.oledContrast = in[9];
    tmp.oledSleepMin = in[10];
    tmp.oledLayout = static_cast<OledLayout>(in[11]);
    tmp.xinputSubtype = static_cast<XInputSubtype>(in[12]);
  }
  if (in[0] == kFormatVersion) {
    if (in[13] & ~kOptAll) return false;
    tmp.wifiDisabled = (in[13] & kOptWifiDisabled) != 0;
    tmp.xinputFull = (in[13] & kOptXInputFull) != 0;
    memcpy(tmp.usbName, in + 14, kUsbNameSize);
  }
  // Valida só o global: perfis padrão são sempre válidos.
  if (!isValid(tmp)) return false;
  if (in[0] == kFormatVersionV2 && tmp.orientation >= 4) return false;
  out = tmp;
  return true;
}

}  // namespace

Profile::Profile() {
  for (uint8_t i = 0; i < kButtons; ++i) remap[i] = i;
  memset(name, 0, sizeof(name));
  memcpy(name, "Perfil", 6);
}

Profile defaultProfile(uint8_t index) {
  Profile p;
  p.name[6] = ' ';
  p.name[7] = static_cast<char>('1' + (index % 9));
  return p;
}

Config::Config() {
  memset(usbName, 0, sizeof(usbName));
  for (uint8_t i = 0; i < kProfiles; ++i) profiles[i] = defaultProfile(i);
}

bool isValidName(const char* name, size_t size, bool allowEmpty) {
  if (name == nullptr || size == 0) return false;
  size_t n = 0;
  while (n < size && name[n] != 0) {
    const unsigned char c = static_cast<unsigned char>(name[n]);
    if (c < 0x20 || c > 0x7E) return false;
    ++n;
  }
  if (n >= size) return false;  // sem o zero final
  if (n == 0 && !allowEmpty) return false;
  for (size_t i = n; i < size; ++i)
    if (name[i] != 0) return false;
  return true;
}

bool setName(char* name, size_t size, const char* text, bool allowEmpty) {
  if (name == nullptr || size == 0 || text == nullptr) return false;
  char tmp[32];
  if (size > sizeof(tmp)) return false;
  memset(tmp, 0, sizeof(tmp));
  size_t n = 0;
  while (n < size - 1 && text[n] != 0) {
    tmp[n] = text[n];
    ++n;
  }
  if (text[n] != 0) return false;  // não cabe
  if (!isValidName(tmp, size, allowEmpty)) return false;
  memcpy(name, tmp, size);
  return true;
}

bool Profile::operator==(const Profile& o) const {
  return socd == o.socd && dpad == o.dpad && fourWay == o.fourWay && enabled == o.enabled &&
         targetGame == o.targetGame && toggleMask == o.toggleMask &&
         sameRemap(remap, o.remap) && sameName(name, o.name, kProfileNameSize);
}

bool Config::operator==(const Config& o) const {
  if (mode != o.mode || lockMenu != o.lockMenu || active != o.active ||
      orientation != o.orientation || debounceUs != o.debounceUs ||
      debounceConfirm != o.debounceConfirm || hidLayout != o.hidLayout ||
      oledContrast != o.oledContrast || oledSleepMin != o.oledSleepMin ||
      oledLayout != o.oledLayout || xinputSubtype != o.xinputSubtype ||
      wifiDisabled != o.wifiDisabled || xinputFull != o.xinputFull ||
      !sameName(usbName, o.usbName, kUsbNameSize))
    return false;
  for (uint8_t i = 0; i < kProfiles; ++i)
    if (!(profiles[i] == o.profiles[i])) return false;
  return true;
}

bool applyBootCombo(uint32_t held, Config& cfg) {
  const Config before = cfg;
  const bool locked = cfg.lockMenu;

  if (held == (btn::S1 | btn::S2 | btn::A1)) {
    if (!locked) cfg = Config{};
    return cfg != before;
  }
  if (held == btn::B3) cfg.mode = InputMode::Hid;
  if (held == btn::B2) cfg.mode = InputMode::XInput;
  if (held == btn::B1) cfg.mode = InputMode::Switch;
  if (held == btn::R2) cfg.mode = InputMode::Keyboard;
  if (held == (btn::S2 | btn::A1) && !locked) cfg.profile().socd = SocdMode::Bypass;

  const uint32_t dir = held & btn::DIRECTIONS;
  const uint32_t rest = held & ~btn::DIRECTIONS;
  if (!locked && exactlyOne(dir) && (rest == btn::S1 || rest == btn::S2)) {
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
  if (!isValidTargetGame(static_cast<uint8_t>(p.targetGame))) return false;
  if (p.toggleMask & ~btn::ALL) return false;
  return isValidName(p.name, kProfileNameSize, false);
}

bool isValid(const Config& cfg) {
  if (static_cast<uint8_t>(cfg.mode) > static_cast<uint8_t>(kLastInputMode)) return false;
  if (cfg.active >= kProfiles) return false;
  if (cfg.orientation >= kOrientations) return false;
  if (cfg.debounceUs > kDebounceMaxUs) return false;
  if (static_cast<uint8_t>(cfg.hidLayout) > static_cast<uint8_t>(kLastHidLayout)) return false;
  if (cfg.oledSleepMin > kOledSleepMaxMin) return false;
  if (static_cast<uint8_t>(cfg.oledLayout) > static_cast<uint8_t>(kLastOledLayout)) return false;
  if (static_cast<uint8_t>(cfg.xinputSubtype) > static_cast<uint8_t>(kLastXInputSubtype))
    return false;
  if (!isValidName(cfg.usbName, kUsbNameSize, true)) return false;
  for (const auto& p : cfg.profiles)
    if (!isValid(p)) return false;
  return cfg.profiles[cfg.active].enabled;  // o ativo nunca fica desativado
}

uint8_t nextEnabledProfile(const Config& cfg, uint8_t from, int dir) {
  if (from >= kProfiles) return 0;
  const int step = dir < 0 ? kProfiles - 1 : 1;
  uint8_t i = from;
  for (uint8_t n = 1; n < kProfiles; ++n) {
    i = static_cast<uint8_t>((i + step) % kProfiles);
    if (cfg.profiles[i].enabled) return i;
  }
  return from;
}

bool configChangeAllowed(const Config& cur, const Config& next) {
  if (!cur.lockMenu) return true;
  return next.lockMenu && next.mode == cur.mode;
}

SocdMode effectiveSocd(SocdMode m, InputMode mode) {
  return (mode == InputMode::Switch && m == SocdMode::Bypass) ? SocdMode::Neutral : m;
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

uint32_t applyOrientation(uint32_t buttons, uint8_t orientation) {
  const uint32_t out = buttons & ~btn::DIRECTIONS;
  uint32_t dir = buttons & btn::DIRECTIONS;
  orientation %= kOrientations;
  if (orientation >= 4) {  // espelho horizontal antes do giro
    const uint32_t lr = dir & (btn::LEFT | btn::RIGHT);
    dir &= ~(btn::LEFT | btn::RIGHT);
    if (lr & btn::LEFT) dir |= btn::RIGHT;
    if (lr & btn::RIGHT) dir |= btn::LEFT;
  }
  for (uint8_t i = 0; i < orientation % 4; ++i) {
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
  out[19] = p.fourWay ? 1 : 0;
  out[20] = p.enabled ? 1 : 0;
  out[21] = static_cast<uint8_t>(p.targetGame);
  for (int i = 0; i < 4; ++i) out[22 + i] = static_cast<uint8_t>(p.toggleMask >> (8 * i));
  memcpy(out + 26, p.name, kProfileNameSize);
}

bool decodeProfile(const uint8_t* in, size_t len, Profile& p) {
  if (in == nullptr) return false;
  if (len != kProfileSizeV2 && len != kProfileSizeV3 && len < kProfileSize) return false;
  Profile tmp = p;  // campos que o formato antigo não tem
  tmp.socd = static_cast<SocdMode>(in[0]);
  tmp.dpad = static_cast<DpadMode>(in[1]);
  for (uint8_t i = 0; i < kButtons; ++i) tmp.remap[i] = in[2 + i];
  tmp.fourWay = false;
  if (len >= kProfileSizeV3) {
    if (in[19] > 1) return false;
    tmp.fourWay = in[19] == 1;
  }
  if (len >= kProfileSize) {
    if (in[20] > 1) return false;
    tmp.enabled = in[20] == 1;
    tmp.targetGame = static_cast<TargetGame>(in[21]);
    tmp.toggleMask = get32(in + 22);
    memcpy(tmp.name, in + 26, kProfileNameSize);
  }
  if (!isValid(tmp)) return false;
  p = tmp;
  return true;
}

size_t encodeConfig(const Config& cfg, uint8_t* out) {
  out[0] = kFormatVersion;
  out[1] = static_cast<uint8_t>(cfg.mode);
  out[2] = cfg.lockMenu ? 1 : 0;
  out[3] = cfg.active;
  out[4] = cfg.orientation;
  out[5] = static_cast<uint8_t>(cfg.debounceUs & 0xFF);
  out[6] = static_cast<uint8_t>(cfg.debounceUs >> 8);
  out[7] = cfg.debounceConfirm ? 1 : 0;
  out[8] = static_cast<uint8_t>(cfg.hidLayout);
  out[9] = cfg.oledContrast;
  out[10] = cfg.oledSleepMin;
  out[11] = static_cast<uint8_t>(cfg.oledLayout);
  out[12] = static_cast<uint8_t>(cfg.xinputSubtype);
  out[13] = static_cast<uint8_t>((cfg.wifiDisabled ? kOptWifiDisabled : 0) |
                                 (cfg.xinputFull ? kOptXInputFull : 0));
  memcpy(out + 14, cfg.usbName, kUsbNameSize);
  for (uint8_t i = 0; i < kProfiles; ++i)
    encodeProfile(cfg.profiles[i], out + kGlobalSize + static_cast<size_t>(i) * kProfileSize);
  return kConfigSize;
}

bool decodeConfig(const uint8_t* in, size_t len, Config& cfg) {
  Config tmp;
  size_t global = 0, profileSize = 0;
  if (!decodeGlobal(in, len, tmp, global, profileSize)) return false;
  for (uint8_t i = 0; i < kProfiles; ++i) {
    if (!decodeProfile(in + global + static_cast<size_t>(i) * profileSize, profileSize, tmp.profiles[i])) return false;
  }
  if (!isValid(tmp)) return false;  // ex.: perfil ativo desativado
  cfg = tmp;
  return true;
}

LoadResult loadConfig(const uint8_t* in, size_t len, Config& cfg) {
  LoadResult r;
  cfg = Config{};
  if (in == nullptr || len == 0) return r;  // Empty
  r.version = in[0];
  if (configIsReadOnly(in, len)) {
    r.status = LoadStatus::Newer;
    return r;
  }
  Config tmp;
  size_t global = 0, profileSize = 0;
  if (!decodeGlobal(in, len, tmp, global, profileSize)) {
    r.status = LoadStatus::Invalid;
    return r;
  }
  for (uint8_t i = 0; i < kProfiles; ++i) {
    if (!decodeProfile(in + global + static_cast<size_t>(i) * profileSize, profileSize, tmp.profiles[i])) {
      tmp.profiles[i] = defaultProfile(i);
      r.badProfiles |= static_cast<uint8_t>(1u << i);
    }
  }
  if (!tmp.profiles[tmp.active].enabled) {  // não deveria acontecer: reativa
    tmp.profiles[tmp.active].enabled = true;
    r.badProfiles |= static_cast<uint8_t>(1u << tmp.active);
  }
  cfg = tmp;
  r.status = r.badProfiles ? LoadStatus::Recovered : LoadStatus::Ok;
  return r;
}

bool configIsReadOnly(const uint8_t* in, size_t len) {
  return in != nullptr && len > 0 && in[0] > kFormatVersion && in[0] != 0xFF;
}

bool configNeedsWrite(const uint8_t* stored, size_t storedLen, const Config& cfg) {
  if (configIsReadOnly(stored, storedLen)) return false;
  if (stored == nullptr || storedLen != kConfigSize) return true;
  uint8_t blob[kConfigSize];
  encodeConfig(cfg, blob);
  for (size_t i = 0; i < kConfigSize; ++i)
    if (blob[i] != stored[i]) return true;
  return false;
}
