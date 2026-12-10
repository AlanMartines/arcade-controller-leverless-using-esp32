// Estado visível sem display (R2-P2.15): sequências de piscadas do LED (e,
// com o buzzer opcional, de bipes) que dizem o SOCD e o perfil.
//
//   ao ligar, ao ativar a trava, ao fechar a camada de atalhos depois de uma
//   mudança e no gesto de consulta (S1+A1 por 2 s, vale com a trava):
//     N piscadas na cor do modo USB (N = SOCD: 1 Neutro, 2 Cima prioritário,
//     3 Última vence, 4 Primeira vence) — com o Bypass ativo de verdade,
//     3 piscadas magenta, como antes —, pausa, M piscadas brancas
//     (M = perfil 1..4).
//     A-P2.46: se o perfil ativo tem aviso de regra (conformity.h: SOCD fora
//     da regra, 4 direções proibido, direção ou ataque duplicado), depois de
//     outra pausa vêm kWarnBlinks piscadas brancas RÁPIDAS (50 ms): o aviso
//     de "fora da regra" para quem não tem OLED. Sem cor nova (leds.cpp não
//     muda); o buzzer faz bipes graves rápidos.
//   número do jogador do XInput (R2-P3.7): N piscadas brancas (countPlan).
//
// Pura: o firmware pergunta a cor em cada instante (sem bloquear o laço). O
// buzzer usa o mesmo plano: Mode/Magenta = bipe agudo, White = bipe grave
// (sugestão), e fica mudo com a trava.
#pragma once

#include <stdint.h>

#include "socd.h"

enum class BlinkColor : uint8_t {
  Off = 0,
  Mode = 1,     // cor do modo USB (leds.cpp)
  White = 2,
  Magenta = 3,  // Bypass
};

struct BlinkPlan {
  uint8_t first = 0;  // piscadas do 1º grupo
  BlinkColor firstColor = BlinkColor::Mode;
  uint8_t second = 0;  // piscadas brancas do 2º grupo (0 = sem 2º grupo)
  uint8_t warn = 0;    // piscadas brancas rápidas do aviso (0 = sem aviso)
};

constexpr uint32_t kBlinkOnMs = 150;
constexpr uint32_t kBlinkOffMs = 150;
constexpr uint32_t kBlinkPauseMs = 600;  // entre os grupos
constexpr uint32_t kWarnOnMs = 50;       // aviso: piscadas rápidas
constexpr uint32_t kWarnOffMs = 50;
constexpr uint8_t kWarnBlinks = 6;

// `socd`: o SOCD que vai de fato para a saída (effectiveSocd em config.h).
// `profile`: índice 0..3 do perfil ativo. `conformity`: avisos do perfil
// ativo (conformityFlags); só os de regra acendem o grupo de aviso.
BlinkPlan statusPlan(SocdMode socd, uint8_t profile, uint8_t conformity = 0);
// Avisos que contam como "fora da regra" no grupo de aviso.
bool blinkWarns(uint8_t conformity);
// N piscadas brancas (ex.: jogador do XInput, 1..4).
BlinkPlan countPlan(uint8_t n);

// Nº de piscadas do SOCD no 1º grupo (Bypass: 3, em magenta).
uint8_t socdBlinkCount(SocdMode socd);

uint32_t planDurationMs(const BlinkPlan& p);
// Cor no instante `elapsedMs` desde o início; Off nas pausas e depois do fim.
BlinkColor colorAt(const BlinkPlan& p, uint32_t elapsedMs);
