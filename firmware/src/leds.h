// LED RGB de status da DevKit, pelo periférico RMT do ESP32-S3 (API do
// núcleo, sem biblioteca externa). Paleta sem o par vermelho/verde e sem
// depender só de cor (piscadas). Tabela em docs/uso.md:
//
//   azul / ciano / amarelo / magenta  modo HID / XInput / Switch / Teclado
//   cor do modo piscando devagar      esperando o USB montar (cabo só de carga?)
//   cor do modo com piscada curta     trava (modo torneio) ligada (a cada 2 s)
//   branco fixo                       camada de atalhos ou menu aberto
//   branco piscando devagar           modo configuração por Wi-Fi
//   branco piscando rápido            "Segure Start 2 s" (confirmação física)
//   3 piscadas magenta no boot        SOCD Bypass ativo
//   vermelho/azul alternando          modo seguro
#pragma once

#include <stdint.h>

#include "config.h"

struct LedState {
  InputMode mode = InputMode::Hid;
  bool lock = false;
  bool layer = false;       // camada de atalhos ou menu do OLED aberto
  bool webMode = false;     // modo configuração por Wi-Fi
  bool safeMode = false;
  bool mounted = true;      // USB montado (no Wi-Fi não importa)
  bool confirming = false;  // esperando o jogador segurar Start
};

void ledsBegin();

// Começa as 3 piscadas magenta do aviso de Bypass (no boot).
void ledsBypassWarning(uint32_t nowUs);

// Chame a cada volta do loop; só escreve no LED quando a cor muda.
void ledsUpdate(const LedState& s, uint32_t nowUs);
