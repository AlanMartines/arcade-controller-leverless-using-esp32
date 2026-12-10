// Validador de conformidade do perfil: só AVISA (não bloqueia nada).
// Regras da EVO e do Combo Breaker ("um mecanismo não pode acionar vários
// inputs" já é garantido pelo remap). Aqui o contrário: vários mecanismos no
// mesmo input, que alguns regulamentos proíbem.
//
//   DIRECAO_DUPLICADA  duas entradas físicas mandam o mesmo direcional
//   ATAQUE_DUPLICADO   duas entradas físicas mandam o mesmo botão de ataque
//                      (B1..B4, L1, R1, L2, R2)
//   DIRECAO_E_ALAVANCA reservado (versão com alavanca + botões de direção);
//                      nunca gerado por enquanto
#pragma once

#include <stdint.h>

#include "config.h"

namespace conformity {
constexpr uint8_t kDuplicateDirection = 1u << 0;
constexpr uint8_t kDuplicateAttack = 1u << 1;
constexpr uint8_t kDirectionAndLever = 1u << 2;  // reservado
}  // namespace conformity

struct ConformityReport {
  uint8_t flags = 0;          // conformity::k*
  uint32_t directions = 0;    // botões lógicos de direção repetidos (buttons.h)
  uint32_t attacks = 0;       // botões lógicos de ataque repetidos
};

ConformityReport checkConformity(const Profile& p);
inline uint8_t conformityFlags(const Profile& p) { return checkConformity(p).flags; }

// Nome do aviso (o do código, como no JSON e na página): "DIRECAO_DUPLICADA"...
// `bit` é um dos conformity::k*; nullptr se não for um aviso conhecido.
const char* conformityCode(uint8_t bit);

// Texto curto para o OLED (até 13 letras): o aviso mais grave, ou "" se nenhum.
const char* conformityShortText(uint8_t flags);
