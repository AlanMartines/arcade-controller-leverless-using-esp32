// Botões como máscara de bits (1 = pressionado). Sem dependência de Arduino.
#pragma once

#include <stdint.h>

namespace btn {
constexpr uint32_t UP = 1u << 0;
constexpr uint32_t DOWN = 1u << 1;
constexpr uint32_t LEFT = 1u << 2;
constexpr uint32_t RIGHT = 1u << 3;
constexpr uint32_t B1 = 1u << 4;
constexpr uint32_t B2 = 1u << 5;
constexpr uint32_t B3 = 1u << 6;
constexpr uint32_t B4 = 1u << 7;
constexpr uint32_t L1 = 1u << 8;
constexpr uint32_t R1 = 1u << 9;
constexpr uint32_t L2 = 1u << 10;
constexpr uint32_t R2 = 1u << 11;
constexpr uint32_t S1 = 1u << 12;
constexpr uint32_t S2 = 1u << 13;
constexpr uint32_t L3 = 1u << 14;
constexpr uint32_t R3 = 1u << 15;
constexpr uint32_t A1 = 1u << 16;

constexpr uint32_t DIRECTIONS = UP | DOWN | LEFT | RIGHT;
constexpr uint32_t ALL = (1u << 17) - 1;  // os 17 botões físicos

// Botão virtual (não existe fisicamente): Capture do Switch, gerado pela
// camada de atalhos S1+S2+R3 (hotkeys.h). Entra na máscara lógica depois do
// remapeamento; só o relatório do Switch o usa.
constexpr uint32_t CAPTURE = 1u << 17;
}  // namespace btn
