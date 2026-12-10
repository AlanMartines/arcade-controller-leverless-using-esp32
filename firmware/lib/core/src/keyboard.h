// Modo teclado (InputMode::Keyboard): relatório de teclado "boot" de 8 bytes
// (6KRO), aceito por BIOS, consoles com teclado e qualquer sistema.
// Combo de boot: segure R2 ao conectar o cabo.
//
// Mapa fixo, igual ao padrão do GP2040-CE (configs/Pico/BoardConfig.h,
// KEY_DPAD_* e KEY_BUTTON_*, commit 8d1d58a de dez/2026):
//
//   botão   tecla            uso HID     |  botão   tecla       uso HID
//   ↑       seta p/ cima     0x52        |  R1      Espaço      0x2C
//   ↓       seta p/ baixo    0x51        |  L1      C           0x06
//   ←       seta p/ esquerda 0x50        |  S1      5           0x22
//   →       seta p/ direita  0x4F        |  S2      1           0x1E
//   B1      Shift esquerdo   (modific.)  |  L3      =           0x2E
//   B2      Z                0x1D        |  R3      -           0x2D
//   R2      X                0x1B        |  A1      9           0x26
//   L2      V                0x19        |
//   B3      Ctrl esquerdo    (modific.)  |
//   B4      Alt esquerdo     (modific.)  |
//
// Shift, Ctrl e Alt vão no byte de modificadores e não contam no limite de 6.
// Com mais de 6 teclas comuns apertadas, o relatório leva ErrorRollOver
// (0x01 nas 6 posições), como manda a especificação HID (boot keyboard).
// As direções chegam já limpas pelo SOCD.
#pragma once

#include <stdint.h>

constexpr uint8_t kKeyboardReportSize = 8;  // [modificadores][0][6 teclas]

// Código de uso HID (página 0x07) de cada botão (bit de buttons.h). Valores
// 0xE0..0xE7 são modificadores.
extern const uint8_t kKeyboardMap[17];

namespace hidkey {
constexpr uint8_t ERROR_ROLLOVER = 0x01;
constexpr uint8_t CONTROL_LEFT = 0xE0, SHIFT_LEFT = 0xE1, ALT_LEFT = 0xE2;
}  // namespace hidkey

void buildKeyboardReport(uint32_t cleaned, uint8_t out[kKeyboardReportSize]);
