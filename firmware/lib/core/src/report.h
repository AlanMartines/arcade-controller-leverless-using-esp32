// Converte a máscara de botões (já limpa pelo SOCD) no relatório HID de gamepad.
#pragma once

#include <stdint.h>

enum class DpadMode : uint8_t {
  Dpad = 0,        // direções no "hat" (D-pad) — padrão para jogos de luta
  LeftStick = 1,   // direções no analógico esquerdo (eixos X/Y)
  RightStick = 2,  // direções no analógico direito (eixos Z/Rz)
};
constexpr DpadMode kLastDpadMode = DpadMode::RightStick;  // A-P3.4

// Ordem dos botões no relatório HID (campo hidLayout da configuração).
// Os valores numéricos ficam gravados na flash: não renumere.
enum class HidLayout : uint8_t {
  DInput = 0,   // PS3/DirectInput, a ordem do GP2040-CE (padrão)
  Android = 1,  // Android/Linux: segue o hid-input do Linux (BTN_SOUTH...)
};
constexpr HidLayout kLastHidLayout = HidLayout::Android;

// Mesmos valores de hid_gamepad_hat_t da TinyUSB (GAMEPAD_HAT_*).
namespace hat {
constexpr uint8_t CENTER = 0, UP = 1, UP_RIGHT = 2, RIGHT = 3, DOWN_RIGHT = 4,
                  DOWN = 5, DOWN_LEFT = 6, LEFT = 7, UP_LEFT = 8;
}

struct GamepadReport {
  int8_t x = 0, y = 0;    // analógico esquerdo
  int8_t z = 0, rz = 0;   // analógico direito
  int8_t rx = 0, ry = 0;  // não usados (gatilhos analógicos)
  uint8_t hat = hat::CENTER;
  uint32_t buttons = 0;  // bit n = botão n+1 no Windows ("joy.cpl")

  bool operator==(const GamepadReport& o) const {
    return x == o.x && y == o.y && z == o.z && rz == o.rz && rx == o.rx &&
           ry == o.ry && hat == o.hat && buttons == o.buttons;
  }
  bool operator!=(const GamepadReport& o) const { return !(*this == o); }
};

// Ordem dos botões HID (número do botão no Windows, "joy.cpl"):
//
//  DInput (padrão; estilo DirectInput/PS3, a mesma do GP2040-CE):
//    1=B3(□) 2=B1(✕) 3=B2(○) 4=B4(△) 5=L1 6=R1 7=L2 8=R2 9=S1 10=S2
//    11=L3 12=R3 13=A1
//  Android (Android e Linux). O hid-input do Linux numa coleção Gamepad
//  transforma o botão n em BTN_GAMEPAD+n-1 (drivers/hid/hid-input.c), e o
//  Android lê esses códigos pelo Generic.kl:
//    1=B1 (BTN_SOUTH, BUTTON_A)   2=B2 (BTN_EAST, BUTTON_B)   3=nada (BTN_C)
//    4=B3 (BTN_NORTH, BUTTON_X)   5=B4 (BTN_WEST, BUTTON_Y)   6=nada (BTN_Z)
//    7=L1 (BTN_TL)  8=R1 (BTN_TR)  9=L2 (BTN_TL2)  10=R2 (BTN_TR2)
//    11=S1 (BTN_SELECT)  12=S2 (BTN_START)  13=A1 (BTN_MODE)
//    14=L3 (BTN_THUMBL)  15=R3 (BTN_THUMBR)
//  Com a ordem DInput, no Android o L3 vira SELECT e o R3 vira START.
GamepadReport buildReport(uint32_t cleaned, DpadMode mode,
                          HidLayout layout = HidLayout::DInput);
// Bit HID (0 = botão 1) de cada botão de buttons.h no layout; -1 = sem botão.
int hidButtonBit(uint32_t button, HidLayout layout);

// Só as direções -> valor do hat. Espera entrada já limpa pelo SOCD;
// se ainda houver direções opostas juntas, trata cada eixo como neutro.
uint8_t directionsToHat(uint32_t cleaned);

// Teste de polling (R2-P2.5, comando 8/9 do relatório 7; só HID, só RAM):
// alterna o bit menos significativo do eixo rz a cada relatório, para que
// evhz, Gamepadla e a Gamepad API vejam relatórios diferentes e contem a taxa
// real (o evdev e o navegador descartam relatórios repetidos). Mede a taxa
// de relatórios, não a latência. `phase` alterna a cada relatório enviado.
inline void applyPollingTest(GamepadReport& r, bool phase) {
  r.rz = static_cast<int8_t>((r.rz & ~1) | (phase ? 1 : 0));
}
