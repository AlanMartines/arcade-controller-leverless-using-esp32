// Validador de conformidade do perfil: só AVISA (não bloqueia nada).
// Regras da EVO e do Combo Breaker ("um mecanismo não pode acionar vários
// inputs" já é garantido pelo remap). Aqui o contrário: vários mecanismos no
// mesmo input, que alguns regulamentos proíbem, e funções que o CPT proíbe.
//
//   bit 0 DIRECAO_DUPLICADA   duas entradas físicas mandam o mesmo direcional
//   bit 1 ATAQUE_DUPLICADO    duas entradas físicas mandam o mesmo botão de
//                             ataque (B1..B4, L1, R1, L2, R2, L3, R3). O
//                             validador não enxerga o mapeamento feito no jogo.
//   bit 2 DIRECAO_E_ALAVANCA  reservado (versão com alavanca + botões de
//                             direção); NUNCA gerado. A-P3.73: fica reservado
//                             de propósito (o nome continua em conformityCode
//                             para páginas antigas); o bit não será reusado
//                             para outro aviso. Texto curto/tradução: nenhum.
//   bit 3 MODO_4_DIRECOES     modo 4 direções ligado E o jogo-alvo proíbe
//                             (ruleset.h fourWayAllowed / regras.json
//                             "quatro_direcoes" = false: SF6/CPT Anexo C
//                             4.2.3, jogos SNK). No "Livre" e nos jogos que
//                             aceitam, não avisa (A-P3.37).
//   bit 4 SOCD_FORA_DA_REGRA  o SOCD do perfil não está entre os permitidos
//                             pelo jogo-alvo (ruleset.h)
//   bit 5 TOGGLE_ATIVO        há botão em modo "alternar" (toggle.h); com a
//                             trava ele é ignorado, mas o aviso continua
// O byte de avisos não mudou de tamanho: bits 6 e 7 ficam em 0.
#pragma once

#include <stdint.h>

#include "config.h"

namespace conformity {
constexpr uint8_t kDuplicateDirection = 1u << 0;
constexpr uint8_t kDuplicateAttack = 1u << 1;
constexpr uint8_t kDirectionAndLever = 1u << 2;  // reservado
constexpr uint8_t kFourWay = 1u << 3;
constexpr uint8_t kSocdOutOfRule = 1u << 4;
constexpr uint8_t kToggleActive = 1u << 5;
constexpr uint8_t kLast = kToggleActive;  // maior bit conhecido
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
