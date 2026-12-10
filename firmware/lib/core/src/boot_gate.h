// Combos de boot com segurança (R2-P2.16 e R2-P2.20):
//
//   - todo combo que grava ou apaga (config.h) só vale se TODOS os botões
//     forem soltos em até kComboReleaseUs (5 s) depois do boot: um fio em
//     curto com o GND não grava a NVS a cada ligação;
//   - com a trava (modo torneio) ligada, as trocas de modo USB (B1/B2/B3/R2)
//     só valem se o combo for segurado por kLockedComboHoldUs (1,5 s) antes
//     de soltar (o LED pisca a cor do modo novo enquanto conta): um dedo
//     apoiado ao conectar no evento não tira o controle do ar;
//   - apertar um botão que não estava no combo cancela.
//
// O firmware chama begin() com o que estava segurado no boot e update() até
// sair de Waiting; com Apply, aplica applyBootCombo(combo(), cfg) e grava.
//
// A-P1.1: o combo do Wi-Fi (S2 sozinho) passa pelo MESMO portão. S2 preso
// (Start colado, fio no GND) não prende mais o controle num laço eterno de
// modo Wi-Fi: sem soltar em 5 s o boot segue no modo normal e o S2 vira
// entrada presa (SinceBoot, stuck_input.h) com o aviso PRESO.
#pragma once

#include <stdint.h>

#include "config.h"

constexpr uint32_t kLockedComboHoldUs = 1500000;
constexpr uint32_t kComboReleaseUs = 5000000;

enum class BootGateResult : uint8_t {
  Waiting = 0,  // ainda segurando (ou soltando)
  Apply = 1,
  Ignore = 2,   // nada segurado, soltou cedo demais com a trava, passou de
                // 5 s ou apertou outro botão
};

class BootComboGate {
 public:
  void begin(uint32_t held, bool locked, uint32_t nowUs);
  BootGateResult update(uint32_t held, uint32_t nowUs);

  BootGateResult result() const { return result_; }
  uint32_t combo() const { return combo_; }
  // Com a trava: já segurou o bastante (o LED pode parar de contar).
  bool holdReached(uint32_t nowUs) const;

 private:
  uint32_t combo_ = 0;
  bool locked_ = false;
  bool releasing_ = false;
  uint32_t startUs_ = 0;
  uint32_t heldUs_ = 0;  // quanto o combo inteiro ficou segurado
  BootGateResult result_ = BootGateResult::Ignore;
};

// Que combo de boot os botões segurados pedem (planBootCombo).
enum class BootComboKind : uint8_t {
  None = 0,     // nenhum: boot normal
  WebMode = 1,  // S2 sozinho: modo configuração por Wi-Fi (web_api.h)
  Factory = 2,  // S1+S2+A1: padrão de fábrica (apaga NVS, cópia A/B e senha)
  Config = 3,   // modo USB, D-pad ou SOCD (applyBootCombo): `next` é gravado
};

struct BootComboPlan {
  BootComboKind kind = BootComboKind::None;
  Config next;  // a configuração depois do combo (Factory: Config{})
};

// `held`: botões físicos crus do boot (sem orientação). A orientação gravada
// em `cfg` vale para os combos com direção. Todo plano diferente de None só
// vale depois de BootComboGate devolver Apply.
BootComboPlan planBootCombo(uint32_t held, const Config& cfg);
