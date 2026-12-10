#include "report.h"

#include "buttons.h"

namespace {

constexpr int8_t kAxisMax = 127;
constexpr int8_t kAxisMin = -127;

struct ButtonBit {
  uint32_t button;
  uint8_t hidBit;
};

constexpr uint8_t kMapped = 13;

constexpr ButtonBit kDInputOrder[kMapped] = {
    {btn::B3, 0}, {btn::B1, 1}, {btn::B2, 2},  {btn::B4, 3},  {btn::L1, 4},
    {btn::R1, 5}, {btn::L2, 6}, {btn::R2, 7},  {btn::S1, 8},  {btn::S2, 9},
    {btn::L3, 10}, {btn::R3, 11}, {btn::A1, 12},
};

// Fonte: Linux drivers/hid/hid-input.c (HID_UP_BUTTON numa coleção
// HID_GD_GAMEPAD: code = BTN_GAMEPAD + n - 1) e Android
// frameworks/base/data/keyboards/Generic.kl (key 304 BUTTON_A ... 318 BUTTON_THUMBR).
constexpr ButtonBit kAndroidOrder[kMapped] = {
    {btn::B1, 0},  {btn::B2, 1},  {btn::B3, 3},  {btn::B4, 4},  {btn::L1, 6},
    {btn::R1, 7},  {btn::L2, 8},  {btn::R2, 9},  {btn::S1, 10}, {btn::S2, 11},
    {btn::A1, 12}, {btn::L3, 13}, {btn::R3, 14},
};

const ButtonBit* orderFor(HidLayout layout) {
  return layout == HidLayout::Android ? kAndroidOrder : kDInputOrder;
}

// -1, 0 ou +1 num eixo (opostos juntos = 0).
int axis(uint32_t cleaned, uint32_t negative, uint32_t positive) {
  const bool n = cleaned & negative;
  const bool p = cleaned & positive;
  if (n == p) return 0;
  return p ? 1 : -1;
}

int8_t toAxis(int dir) {
  return dir > 0 ? kAxisMax : (dir < 0 ? kAxisMin : 0);
}

}  // namespace

uint8_t directionsToHat(uint32_t cleaned) {
  const int h = axis(cleaned, btn::LEFT, btn::RIGHT);
  const int v = axis(cleaned, btn::UP, btn::DOWN);  // +1 = baixo
  // Tabela [v+1][h+1]
  static constexpr uint8_t kTable[3][3] = {
      {hat::UP_LEFT, hat::UP, hat::UP_RIGHT},
      {hat::LEFT, hat::CENTER, hat::RIGHT},
      {hat::DOWN_LEFT, hat::DOWN, hat::DOWN_RIGHT},
  };
  return kTable[v + 1][h + 1];
}

int hidButtonBit(uint32_t button, HidLayout layout) {
  const ButtonBit* order = orderFor(layout);
  for (uint8_t i = 0; i < kMapped; ++i)
    if (order[i].button == button) return order[i].hidBit;
  return -1;
}

GamepadReport buildReport(uint32_t cleaned, DpadMode mode, HidLayout layout) {
  GamepadReport r;
  const ButtonBit* order = orderFor(layout);
  for (uint8_t i = 0; i < kMapped; ++i) {
    if (cleaned & order[i].button) r.buttons |= 1u << order[i].hidBit;
  }

  const int8_t ax = toAxis(axis(cleaned, btn::LEFT, btn::RIGHT));
  const int8_t ay = toAxis(axis(cleaned, btn::UP, btn::DOWN));  // cima = -127
  switch (mode) {
    case DpadMode::Dpad:
      r.hat = directionsToHat(cleaned);
      break;
    case DpadMode::LeftStick:
      r.x = ax;
      r.y = ay;
      break;
    case DpadMode::RightStick:
      r.z = ax;
      r.rz = ay;
      break;
  }
  return r;
}
