// LED RGB de status da DevKit, pelo periférico RMT do ESP32-S3 (API do
// núcleo, sem biblioteca externa), e o buzzer opcional (pins::kBuzzer, LEDC).
// Paleta sem o par vermelho/verde e sem depender só de cor (piscadas).
// Tabela em docs/uso.md:
//
//   azul / ciano / amarelo / magenta  modo HID / XInput / Switch / Teclado
//   branco fraco                      minis retrô (Astro, Egret, NEOGEO...)
//   cor do modo piscando devagar      esperando o USB montar (cabo só de carga?)
//   cor do modo com piscada curta     trava (modo torneio) ligada (a cada 2 s)
//   branco fixo                       camada de atalhos ou menu aberto
//   branco piscando devagar           modo configuração por Wi-Fi
//   branco piscando rápido            "Segure Start 2 s" (confirmação física)
//   cor do modo novo piscando rápido  combo de boot esperando soltar (branco:
//                                     padrão de fábrica)
//   N piscadas + M brancas            estado (status_blink.h): SOCD e perfil;
//                                     Bypass = 3 magenta
//   N piscadas brancas                jogador do XInput (1..4)
//   vermelho/azul alternando          modo seguro
//
// Prioridade (a primeira que vale): modo seguro, "Segure Start", Wi-Fi,
// camada/menu, combo de boot, piscadas de estado, esperando o USB, trava,
// cor do modo. O buzzer toca só as piscadas de estado (agudo na cor do modo
// ou magenta, grave no branco) e fica mudo com a trava.
#pragma once

#include <stdint.h>

#include "config.h"
#include "status_blink.h"

struct LedState {
  InputMode mode = InputMode::Hid;
  bool lock = false;
  bool layer = false;       // camada de atalhos ou menu do OLED aberto
  bool webMode = false;     // modo configuração por Wi-Fi
  bool safeMode = false;
  bool mounted = true;      // USB montado (no Wi-Fi não importa)
  bool confirming = false;  // esperando o jogador segurar Start
  bool bootCombo = false;   // combo de boot esperando soltar (boot_gate.h)
  bool bootComboWhite = false;  // ...e é o padrão de fábrica
  InputMode bootComboMode = InputMode::Hid;  // cor do modo novo
};

void ledsBegin();

// Começa uma sequência de piscadas (status_blink.h). Substitui a anterior.
void ledsShowPlan(const BlinkPlan& plan, uint32_t nowUs);
bool ledsPlanActive(uint32_t nowUs);

// Chame a cada volta do loop; só escreve no LED (e no buzzer) quando muda.
void ledsUpdate(const LedState& s, uint32_t nowUs);
