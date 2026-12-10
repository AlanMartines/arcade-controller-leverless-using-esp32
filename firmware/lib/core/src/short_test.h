// Autoteste da matriz de curtos entre as linhas dos botões (R2-P3.14).
//
// O firmware leva cada GPIO de botão, um por vez, a saída em nível baixo por
// ~50 µs e anota quais OUTRAS entradas caem junto (fell[i]). É seguro: os
// botões só ligam ao GND, então nada briga com o pino. Aqui só a
// interpretação, pura. Botão apertado durante o teste (já baixo antes) não
// dá para testar: entra em `untested`.
#pragma once

#include <stdint.h>

enum class ShortTestState : uint8_t {
  NeverRun = 0,
  Running = 1,
  Ok = 2,          // nenhum curto entre os testados
  Shorted = 3,     // achou pelo menos um par
  Untestable = 4,  // todos os pedidos estavam apertados
  Refused = 5,     // recusado (trava ligada ou fora do modo HID)
};

struct ShortTestResult {
  ShortTestState state = ShortTestState::NeverRun;
  uint32_t shorted = 0;    // botões que aparecem em algum par
  uint32_t untested = 0;   // pedidos, mas já estavam baixos (apertados)
  uint8_t pairs = 0;       // nº de pares distintos
  uint8_t firstA = 0xFF;   // primeiro par (menor a, depois menor b); 0xFF = nenhum
  uint8_t firstB = 0xFF;
};

constexpr uint8_t kShortTestPins = 17;

// `fell[i]`: entradas (bits de buttons.h) que leram nível baixo com o botão i
// levado a 0; só os i de `tested` são olhados. `baselineLow`: entradas que já
// estavam baixas antes do teste. Um curto de i com j conta uma vez só, visto
// de qualquer um dos lados.
ShortTestResult interpretShortTest(const uint32_t fell[kShortTestPins], uint32_t tested,
                                   uint32_t baselineLow);
