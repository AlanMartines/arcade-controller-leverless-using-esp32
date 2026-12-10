// Prioridade do LED RGB de status e do buzzer, pura (A-P3.31): testada no PC
// contra a tabela do docs/uso.md. leds.cpp só converte a cor em RGB e escreve
// no LED (RMT) e no buzzer (LEDC).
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

enum class LedColor : uint8_t {
  Off = 0,
  Mode = 1,     // cor de LedState::mode
  NewMode = 2,  // cor de LedState::bootComboMode (combo de boot)
  White = 3,
  Red = 4,
  Blue = 5,
  Magenta = 6,
};

struct LedDecision {
  LedColor color = LedColor::Off;
  // Cor da sequência de piscadas usada nesta volta (Off = nenhuma, ou outra
  // coisa de prioridade maior valeu). O buzzer segue esta cor.
  BlinkColor plan = BlinkColor::Off;
};

// `planActive`: há uma sequência de piscadas em andamento; `planNow`: a cor
// dela neste instante (colorAt).
LedDecision ledDecide(const LedState& s, uint32_t nowUs, bool planActive, BlinkColor planNow);

constexpr uint32_t kBuzzHighHz = 2000;  // cor do modo / magenta
constexpr uint32_t kBuzzLowHz = 1000;   // branco
// Frequência do buzzer (0 = mudo): só as piscadas de estado, mudo com a trava.
uint32_t buzzerHz(bool lock, BlinkColor plan);

// Mesma sequência (para não reiniciar uma que já está em andamento, A-P3.3).
bool samePlan(const BlinkPlan& a, const BlinkPlan& b);
