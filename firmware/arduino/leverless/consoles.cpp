#include "consoles.h"

#include "buttons.h"

namespace {

struct Map16 {
  uint32_t button;
  uint16_t bit;
};

constexpr Map16 kXInputMap[] = {
    {btn::B1, xbtn::A},      {btn::B2, xbtn::B},     {btn::B3, xbtn::X},
    {btn::B4, xbtn::Y},      {btn::L1, xbtn::LB},    {btn::R1, xbtn::RB},
    {btn::S1, xbtn::BACK},   {btn::S2, xbtn::START}, {btn::L3, xbtn::LS},
    {btn::R3, xbtn::RS},     {btn::A1, xbtn::GUIDE},
};

constexpr Map16 kSwitchMap[] = {
    {btn::B1, sbtn::B},      {btn::B2, sbtn::A},       {btn::B3, sbtn::Y},
    {btn::B4, sbtn::X},      {btn::L1, sbtn::L},       {btn::R1, sbtn::R},
    {btn::L2, sbtn::ZL},     {btn::R2, sbtn::ZR},      {btn::S1, sbtn::MINUS},
    {btn::S2, sbtn::PLUS},   {btn::L3, sbtn::LSTICK},  {btn::R3, sbtn::RSTICK},
    {btn::A1, sbtn::HOME},     {btn::CAPTURE, sbtn::CAPTURE},
};

template <size_t N>
uint16_t mapButtons(uint32_t cleaned, const Map16 (&map)[N]) {
  uint16_t out = 0;
  for (const auto& m : map)
    if (cleaned & m.button) out |= m.bit;
  return out;
}

// -1, 0 ou +1 (opostos juntos = 0, mesmo no modo Bypass: analógico não
// tem como representar os dois lados).
int axisDir(uint32_t cleaned, uint32_t negative, uint32_t positive) {
  const bool n = cleaned & negative;
  const bool p = cleaned & positive;
  if (n == p) return 0;
  return p ? 1 : -1;
}

int16_t toXAxis(int dir) { return dir > 0 ? 32767 : (dir < 0 ? -32768 : 0); }
uint8_t toSwitchAxis(int dir) { return dir > 0 ? 0xFF : (dir < 0 ? 0x00 : 0x80); }

}  // namespace

XInputReport buildXInputReport(uint32_t cleaned, DpadMode mode) {
  XInputReport r;
  r.buttons = mapButtons(cleaned, kXInputMap);
  r.lt = (cleaned & btn::L2) ? 255 : 0;
  r.rt = (cleaned & btn::R2) ? 255 : 0;

  const int h = axisDir(cleaned, btn::LEFT, btn::RIGHT);
  const int up = axisDir(cleaned, btn::DOWN, btn::UP);  // XInput: +Y = cima
  switch (mode) {
    case DpadMode::Dpad:
      // Bits independentes: no modo Bypass os opostos passam juntos, como pedido.
      if (cleaned & btn::UP) r.buttons |= xbtn::DPAD_UP;
      if (cleaned & btn::DOWN) r.buttons |= xbtn::DPAD_DOWN;
      if (cleaned & btn::LEFT) r.buttons |= xbtn::DPAD_LEFT;
      if (cleaned & btn::RIGHT) r.buttons |= xbtn::DPAD_RIGHT;
      break;
    case DpadMode::LeftStick:
      r.lx = toXAxis(h);
      r.ly = toXAxis(up);
      break;
    case DpadMode::RightStick:
      r.rx = toXAxis(h);
      r.ry = toXAxis(up);
      break;
  }
  return r;
}

uint8_t xinputSubtypeByte(uint8_t subtype) { return subtype == 1 ? 0x03 : 0x01; }

void packXInput(const XInputReport& r, uint8_t* out) {
  for (uint8_t i = 0; i < kXInputReportSize; ++i) out[i] = 0;
  out[0] = 0x00;  // tipo de mensagem: entradas
  out[1] = kXInputReportSize;
  out[2] = r.buttons & 0xFF;
  out[3] = r.buttons >> 8;
  out[4] = r.lt;
  out[5] = r.rt;
  const int16_t axes[4] = {r.lx, r.ly, r.rx, r.ry};
  for (int i = 0; i < 4; ++i) {
    const uint16_t v = static_cast<uint16_t>(axes[i]);
    out[6 + 2 * i] = v & 0xFF;
    out[7 + 2 * i] = v >> 8;
  }
}

SwitchReport buildSwitchReport(uint32_t cleaned, DpadMode mode) {
  SwitchReport r;
  r.buttons = mapButtons(cleaned, kSwitchMap);

  const int h = axisDir(cleaned, btn::LEFT, btn::RIGHT);
  const int v = axisDir(cleaned, btn::UP, btn::DOWN);  // +1 = baixo
  switch (mode) {
    case DpadMode::Dpad: {
      const uint8_t hatValue = directionsToHat(cleaned);  // 0 = centro, 1 = cima...
      r.hat = hatValue == hat::CENTER ? sbtn::HAT_CENTER : hatValue - 1;
      break;
    }
    case DpadMode::LeftStick:
      r.lx = toSwitchAxis(h);
      r.ly = toSwitchAxis(v);
      break;
    case DpadMode::RightStick:
      r.rx = toSwitchAxis(h);
      r.ry = toSwitchAxis(v);
      break;
  }
  return r;
}

void packSwitch(const SwitchReport& r, uint8_t* out) {
  out[0] = r.buttons & 0xFF;
  out[1] = r.buttons >> 8;
  out[2] = r.hat;
  out[3] = r.lx;
  out[4] = r.ly;
  out[5] = r.rx;
  out[6] = r.ry;
  out[7] = 0;  // byte de fabricante
}

uint8_t xinputPlayerFromLed(const uint8_t* buf, size_t len) {
  if (buf == nullptr || len < 3 || buf[0] != 0x01 || buf[1] != 0x03) return 0;
  const uint8_t p = buf[2];
  if (p >= 0x02 && p <= 0x05) return static_cast<uint8_t>(p - 0x01);
  if (p >= 0x06 && p <= 0x09) return static_cast<uint8_t>(p - 0x05);
  return 0;
}

// ------------------------------------------------------- minis retrô ----
namespace {

// Modos (valores de InputMode; consoles.h não inclui config.h).
constexpr uint8_t kModeAstro = 4, kModeEgret = 5, kModeNeoGeo = 6, kModeMdMini = 7,
                  kModePcEngine = 8, kModePsClassic = 9;

constexpr Map16 kAstroMap[] = {
    {btn::B1, 0x0040}, {btn::B2, 0x0020}, {btn::B3, 0x0080}, {btn::B4, 0x0010},
    {btn::R1, 0x0100}, {btn::R2, 0x0200}, {btn::S1, 0x1000}, {btn::S2, 0x2000},
};
constexpr Map16 kEgretMap[] = {
    {btn::B1, 1u << 4}, {btn::B2, 1u << 2}, {btn::B3, 1u << 8}, {btn::B4, 1u << 3},
    {btn::R1, 1u << 0}, {btn::R2, 1u << 1}, {btn::S1, 1u << 7}, {btn::S2, 1u << 6},
    {btn::A1, 1u << 9},
};
constexpr Map16 kNeoGeoMap[] = {
    {btn::B3, 1u << 0}, {btn::B1, 1u << 1}, {btn::B4, 1u << 3},  {btn::B2, 1u << 4},
    {btn::S1, 1u << 10}, {btn::S2, 1u << 11}, {btn::A1, 1u << 9}, {btn::L1, 1u << 6},
    {btn::L2, 1u << 7}, {btn::R1, 1u << 2}, {btn::R2, 1u << 5},
};
constexpr Map16 kMdMiniMap[] = {
    {btn::B1, 0x0040}, {btn::B2, 0x0020}, {btn::B3, 0x0080}, {btn::B4, 0x0010},
    {btn::R1, 0x0100}, {btn::R2, 0x0200}, {btn::S2, 0x2000}, {btn::S1, 0x1000},
};
constexpr Map16 kPcEngineMap[] = {
    {btn::B1, 1u << 1}, {btn::B2, 1u << 2}, {btn::S1, 1u << 8}, {btn::S2, 1u << 9},
};
constexpr Map16 kPsClassicMap[] = {
    {btn::S2, 1u << 8}, {btn::S1, 1u << 9}, {btn::B1, 1u << 2}, {btn::B2, 1u << 1},
    {btn::B3, 1u << 3}, {btn::B4, 1u << 0}, {btn::L1, 1u << 6}, {btn::R1, 1u << 7},
    {btn::L2, 1u << 4}, {btn::R2, 1u << 5},
};

// Índice 0..7 (cima, cima-dir., dir., baixo-dir., baixo, baixo-esq., esq.,
// cima-esq.) da combinação EXATA de direções, ou 8 (centro / outra).
// É o switch(dpad) dos drivers do GP2040-CE.
uint8_t dir8(uint32_t cleaned) {
  switch (cleaned & btn::DIRECTIONS) {
    case btn::UP: return 0;
    case btn::UP | btn::RIGHT: return 1;
    case btn::RIGHT: return 2;
    case btn::DOWN | btn::RIGHT: return 3;
    case btn::DOWN: return 4;
    case btn::DOWN | btn::LEFT: return 5;
    case btn::LEFT: return 6;
    case btn::UP | btn::LEFT: return 7;
    default: return 8;
  }
}

// Eixos 0x00/0x7F/0xFF do Astro e do Egret a partir de dir8.
void stickAxes(uint8_t d, uint8_t& x, uint8_t& y) {
  constexpr uint8_t kMin = 0x00, kMid = 0x7F, kMax = 0xFF;
  static constexpr uint8_t kX[9] = {kMid, kMax, kMax, kMax, kMid, kMin, kMin, kMin, kMid};
  static constexpr uint8_t kY[9] = {kMin, kMin, kMid, kMax, kMax, kMax, kMid, kMin, kMid};
  x = kX[d];
  y = kY[d];
}

void put16(uint8_t* p, uint16_t v) {
  p[0] = static_cast<uint8_t>(v & 0xFF);
  p[1] = static_cast<uint8_t>(v >> 8);
}

}  // namespace

uint8_t retroReportSize(uint8_t inputMode) {
  switch (inputMode) {
    case kModeAstro: return kAstroReportSize;
    case kModeEgret: return kEgretReportSize;
    case kModeNeoGeo: return kNeoGeoReportSize;
    case kModeMdMini: return kMdMiniReportSize;
    case kModePcEngine: return kPcEngineReportSize;
    case kModePsClassic: return kPsClassicReportSize;
    default: return 0;
  }
}

uint8_t buildRetroReport(uint8_t inputMode, uint32_t cleaned, uint8_t* out) {
  const uint8_t n = retroReportSize(inputMode);
  if (n == 0 || out == nullptr) return 0;
  for (uint8_t i = 0; i < n; ++i) out[i] = 0;
  const uint8_t d = dir8(cleaned);
  switch (inputMode) {
    case kModeAstro:
    case kModeMdMini: {
      out[0] = 0x01;  // "id" do struct do GP2040-CE (vai junto nos dados)
      out[1] = 0x7F;
      out[2] = 0x7F;
      if (inputMode == kModeAstro) {
        stickAxes(d, out[3], out[4]);
        put16(out + 5, static_cast<uint16_t>(0x0F | mapButtons(cleaned, kAstroMap)));
      } else {
        // Eixos independentes, na ordem do GP2040-CE (→ e ↓ ganham).
        out[3] = 0x7F;
        out[4] = 0x7F;
        if (cleaned & btn::LEFT) out[3] = 0x00;
        if (cleaned & btn::RIGHT) out[3] = 0xFF;
        if (cleaned & btn::UP) out[4] = 0x00;
        if (cleaned & btn::DOWN) out[4] = 0xFF;
        put16(out + 5, static_cast<uint16_t>(0x0F | mapButtons(cleaned, kMdMiniMap)));
      }
      out[7] = 0;
      break;
    }
    case kModeEgret:
      put16(out, mapButtons(cleaned, kEgretMap));
      stickAxes(d, out[2], out[3]);
      break;
    case kModeNeoGeo:
    case kModePcEngine:
      put16(out, inputMode == kModeNeoGeo ? mapButtons(cleaned, kNeoGeoMap)
                                         : mapButtons(cleaned, kPcEngineMap));
      out[2] = d == 8 ? 0x0F : d;  // hat: 0 = cima, horário; 0x0F = centro
      for (uint8_t i = 3; i < 7; ++i) out[i] = 0x80;
      break;
    case kModePsClassic: {
      // D-pad em dois campos de 2 bits: x (bits 10..11) e y (12..13), com
      // 0 = esq./cima, 1 = centro, 2 = dir./baixo; centro = 0x1400.
      static constexpr uint16_t kDpad[9] = {0x0400, 0x0800, 0x1800, 0x2800, 0x2400,
                                           0x2000, 0x1000, 0x0000, 0x1400};
      put16(out, static_cast<uint16_t>(kDpad[d] | mapButtons(cleaned, kPsClassicMap)));
      break;
    }
    default:
      break;
  }
  return n;
}
