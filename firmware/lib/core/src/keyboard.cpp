#include "keyboard.h"

#include "buttons.h"

// Ordem dos bits de buttons.h: UP DOWN LEFT RIGHT B1 B2 B3 B4 L1 R1 L2 R2 S1 S2 L3 R3 A1
const uint8_t kKeyboardMap[17] = {
    0x52,                // UP     seta p/ cima
    0x51,                // DOWN   seta p/ baixo
    0x50,                // LEFT   seta p/ esquerda
    0x4F,                // RIGHT  seta p/ direita
    hidkey::SHIFT_LEFT,  // B1
    0x1D,                // B2     Z
    hidkey::CONTROL_LEFT,  // B3
    hidkey::ALT_LEFT,    // B4
    0x06,                // L1     C
    0x2C,                // R1     Espaço
    0x19,                // L2     V
    0x1B,                // R2     X
    0x22,                // S1     5
    0x1E,                // S2     1
    0x2E,                // L3     =
    0x2D,                // R3     -
    0x26,                // A1     9
};

void buildKeyboardReport(uint32_t cleaned, uint8_t out[kKeyboardReportSize]) {
  for (uint8_t i = 0; i < kKeyboardReportSize; ++i) out[i] = 0;
  uint8_t n = 0;
  bool overflow = false;
  for (uint8_t i = 0; i < 17; ++i) {
    if (!(cleaned & (1u << i))) continue;
    const uint8_t k = kKeyboardMap[i];
    if (k >= 0xE0 && k <= 0xE7) {
      out[0] |= static_cast<uint8_t>(1u << (k - 0xE0));
    } else if (n < 6) {
      out[2 + n++] = k;
    } else {
      overflow = true;
    }
  }
  if (overflow)
    for (uint8_t i = 0; i < 6; ++i) out[2 + i] = hidkey::ERROR_ROLLOVER;
}
