// Relatórios dos modos XInput (Xbox 360 no PC) e Nintendo Switch (HORIPAD).
// Só montagem de bytes: o transporte USB fica em src/.
// Mapeamento dos botões igual ao do GP2040-CE, para quem já usa outro
// leverless não precisar reaprender.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "report.h"

// ------------------------------------------------------------ XInput ----
//   B1=A  B2=B  B3=X  B4=Y  L1=LB  R1=RB  L2=LT  R2=RT
//   S1=Back  S2=Start  L3/R3=analógicos  A1=Guide
namespace xbtn {
constexpr uint16_t DPAD_UP = 1u << 0, DPAD_DOWN = 1u << 1, DPAD_LEFT = 1u << 2,
                   DPAD_RIGHT = 1u << 3, START = 1u << 4, BACK = 1u << 5,
                   LS = 1u << 6, RS = 1u << 7, LB = 1u << 8, RB = 1u << 9,
                   GUIDE = 1u << 10, A = 1u << 12, B = 1u << 13, X = 1u << 14,
                   Y = 1u << 15;
}

struct XInputReport {
  uint16_t buttons = 0;
  uint8_t lt = 0, rt = 0;  // gatilhos: 0 ou 255
  int16_t lx = 0, ly = 0;  // ly positivo = para cima (convenção XInput)
  int16_t rx = 0, ry = 0;

  bool operator==(const XInputReport& o) const {
    return buttons == o.buttons && lt == o.lt && rt == o.rt && lx == o.lx &&
           ly == o.ly && rx == o.rx && ry == o.ry;
  }
  bool operator!=(const XInputReport& o) const { return !(*this == o); }
};

constexpr uint8_t kXInputReportSize = 20;

XInputReport buildXInputReport(uint32_t cleaned, DpadMode mode);
// Byte de subtipo no descritor de classe do XInput (XInputSubtype da config):
// 0x01 = gamepad, 0x03 = arcade stick (valores do XInputDescriptors.h do GP2040-CE).
uint8_t xinputSubtypeByte(uint8_t subtype);
// Bytes no formato do controle de Xbox 360: [0x00][0x14][botões LE]...
void packXInput(const XInputReport& r, uint8_t* out);  // kXInputReportSize bytes

// ------------------------------------------------------------ Switch ----
//   B1=B  B2=A  B3=Y  B4=X  L1=L  R1=R  L2=ZL  R2=ZR
//   S1=−  S2=+  L3/R3=analógicos  A1=Home
//   Capture = btn::CAPTURE (camada S1+S2 + R3, só no modo Switch: hotkeys.h)
namespace sbtn {
constexpr uint16_t Y = 1u << 0, B = 1u << 1, A = 1u << 2, X = 1u << 3, L = 1u << 4,
                   R = 1u << 5, ZL = 1u << 6, ZR = 1u << 7, MINUS = 1u << 8,
                   PLUS = 1u << 9, LSTICK = 1u << 10, RSTICK = 1u << 11,
                   HOME = 1u << 12, CAPTURE = 1u << 13;
constexpr uint8_t HAT_CENTER = 8;  // 0 = cima, sentido horário até 7
}

struct SwitchReport {
  uint16_t buttons = 0;
  uint8_t hat = sbtn::HAT_CENTER;
  uint8_t lx = 0x80, ly = 0x80, rx = 0x80, ry = 0x80;  // 0x00 = cima/esquerda

  bool operator==(const SwitchReport& o) const {
    return buttons == o.buttons && hat == o.hat && lx == o.lx && ly == o.ly &&
           rx == o.rx && ry == o.ry;
  }
  bool operator!=(const SwitchReport& o) const { return !(*this == o); }
};

constexpr uint8_t kSwitchReportSize = 8;

SwitchReport buildSwitchReport(uint32_t cleaned, DpadMode mode);
void packSwitch(const SwitchReport& r, uint8_t* out);  // kSwitchReportSize bytes

// ------------------------------------------------- XInput: nº do jogador ----
// O host manda, no endpoint OUT do XInput, a mensagem de LED [0x01][0x03][p]:
//   p = 0x02..0x05  pisca e acende o quadrante 1..4
//   p = 0x06..0x09  acende o quadrante 1..4
// Devolve o jogador (1..4) ou 0 se a mensagem não for de LED/jogador (outros
// padrões, vibração [0x00][0x08]..., tamanho curto). A vibração é ignorada.
uint8_t xinputPlayerFromLed(const uint8_t* buf, size_t len);

// ------------------------------------------------------- minis retrô ----
// Mesmos bytes do GP2040-CE (MIT), drivers de src/drivers/{astro,egret,
// neogeo,mdmini,pcengine,psclassic} no commit
// 8d1d58a56f28c4009c78b92fa98048a19efd8521 (dez/2026). `cleaned` é a
// máscara depois do SOCD (buttons.h). O D-pad vira o que cada console
// espera (eixos ou hat); direções opostas juntas (só no Bypass) = centro,
// como no GP2040-CE (no Mega Drive mini, igual a ele, ganha → e ↓).
// Mapeamento dos botões (nomes do GP2040-CE, os mesmos deste projeto):
//   Astro City mini: B1=A B2=B B3=D B4=E R1=F R2=C S1=Crédito S2=Start
//   Egret II mini:   o mesmo + A1=Menu
//   NEOGEO mini:     B3=A B1=B B4=C B2=D S1=Select S2=Start A1=Options
//                    L1 L2 R1 R2
//   Mega Drive mini: B1=A B2=B B3=X B4=Y R1=Z R2=C S2=Start S1=Mode
//   PC Engine mini:  B1=I B2=II S1=Select S2=Run
//   PlayStation Classic: B1=✕ B2=○ B3=□ B4=△ L1 R1 L2 R2 S1=Select S2=Start
constexpr uint8_t kAstroReportSize = 8;     // [1][7F][7F][x][y][botões LE][0]
constexpr uint8_t kEgretReportSize = 4;     // [botões LE][x][y]
constexpr uint8_t kNeoGeoReportSize = 21;   // [botões LE][hat][80 x4][0 x14]
constexpr uint8_t kMdMiniReportSize = 8;    // como o Astro
constexpr uint8_t kPcEngineReportSize = 8;  // [botões LE][hat][80 x4][0]
constexpr uint8_t kPsClassicReportSize = 2; // [botões LE] (D-pad nos bits 10..13)
constexpr uint8_t kRetroReportMax = kNeoGeoReportSize;

// Tamanho do relatório do modo (0 se não for modo retrô; o modo é o valor
// numérico de InputMode, 4..9).
uint8_t retroReportSize(uint8_t inputMode);
// Monta o relatório do modo em `out` (retroReportSize bytes). Devolve o
// tamanho, ou 0 se o modo não for retrô.
uint8_t buildRetroReport(uint8_t inputMode, uint32_t cleaned, uint8_t* out);
