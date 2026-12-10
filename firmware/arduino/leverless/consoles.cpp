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
