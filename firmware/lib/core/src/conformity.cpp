#include "conformity.h"

#include "buttons.h"
#include "ruleset.h"

namespace {
constexpr uint32_t kAttacks = btn::B1 | btn::B2 | btn::B3 | btn::B4 | btn::L1 | btn::R1 |
                              btn::L2 | btn::R2 | btn::L3 | btn::R3;
}  // namespace

ConformityReport checkConformity(const Profile& p) {
  ConformityReport r;
  uint32_t seen = 0, twice = 0;
  for (uint8_t i = 0; i < kButtons; ++i) {
    const uint8_t t = p.remap[i];
    if (t >= kButtons) continue;  // desligado (ou inválido)
    const uint32_t bit = 1u << t;
    if (seen & bit) twice |= bit;
    seen |= bit;
  }
  r.directions = twice & btn::DIRECTIONS;
  r.attacks = twice & kAttacks;
  if (r.directions) r.flags |= conformity::kDuplicateDirection;
  if (r.attacks) r.flags |= conformity::kDuplicateAttack;
  // A-P3.37: só avisa se o jogo-alvo proíbe (regras.json "quatro_direcoes").
  if (p.fourWay && !fourWayAllowedBy(p.targetGame)) r.flags |= conformity::kFourWay;
  if (!socdAllowedBy(p.targetGame, p.socd)) r.flags |= conformity::kSocdOutOfRule;
  if (p.toggleMask != 0) r.flags |= conformity::kToggleActive;
  return r;
}

const char* conformityCode(uint8_t bit) {
  switch (bit) {
    case conformity::kDuplicateDirection: return "DIRECAO_DUPLICADA";
    case conformity::kDuplicateAttack: return "ATAQUE_DUPLICADO";
    case conformity::kDirectionAndLever: return "DIRECAO_E_ALAVANCA";
    case conformity::kFourWay: return "MODO_4_DIRECOES";
    case conformity::kSocdOutOfRule: return "SOCD_FORA_DA_REGRA";
    case conformity::kToggleActive: return "TOGGLE_ATIVO";
    default: return nullptr;
  }
}

const char* conformityShortText(uint8_t flags) {
  if (flags & conformity::kSocdOutOfRule) return "SOCD x REGRA";
  if (flags & conformity::kDuplicateDirection) return "DIR DUPLICADA";
  if (flags & conformity::kDuplicateAttack) return "ATQ DUPLICADO";
  if (flags & conformity::kFourWay) return "4 DIRECOES";
  if (flags & conformity::kToggleActive) return "ALTERNAR";
  return "";  // kDirectionAndLever: reservado, nunca gerado (A-P3.73)
}
