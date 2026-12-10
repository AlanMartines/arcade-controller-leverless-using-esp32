#include "conformity.h"

#include "buttons.h"

namespace {
constexpr uint32_t kAttacks =
    btn::B1 | btn::B2 | btn::B3 | btn::B4 | btn::L1 | btn::R1 | btn::L2 | btn::R2;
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
  return r;
}

const char* conformityCode(uint8_t bit) {
  switch (bit) {
    case conformity::kDuplicateDirection: return "DIRECAO_DUPLICADA";
    case conformity::kDuplicateAttack: return "ATAQUE_DUPLICADO";
    case conformity::kDirectionAndLever: return "DIRECAO_E_ALAVANCA";
    default: return nullptr;
  }
}

const char* conformityShortText(uint8_t flags) {
  if (flags & conformity::kDuplicateDirection) return "DIR DUPLICADA";
  if (flags & conformity::kDuplicateAttack) return "ATQ DUPLICADO";
  if (flags & conformity::kDirectionAndLever) return "DIR+ALAVANCA";
  return "";
}
