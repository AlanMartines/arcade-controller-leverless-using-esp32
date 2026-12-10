// Regras de torneio por jogo-alvo (campo `targetGame` do perfil, formato v4).
//
// Só serve para AVISAR (conformity.h, aviso SOCD_FORA_DA_REGRA): nada é
// bloqueado. Regulamentos mudam por evento e por ano; a tabela abaixo é a
// mesma de docs/regras.json (o teste firmware/test/test_r2 confere as duas) e
// de docs/torneio.md, onde ficam o trecho literal e a cópia arquivada.
//
// Fontes (acesso em dez/2026):
//   SF6 / CPT 2026 v2.00, Anexo C 4.2.3 ("both inputs must be maintained or
//     both inputs must be rejected"): só Neutro. O Bypass passaria pelo texto
//     do CPT, mas a regra geral da EVO o proíbe: não entra. 4 direções
//     descarta entradas de movimento de propósito ("functions ... to disable
//     input information"): não. https://sf.esports.capcom.com/cpt/rules/
//   Tekken 8 / TWT e EWC 2026: Cima prioritário obrigatório.
//     https://cdn.esportsworldcup.com/resources/uploads/TEKKEN_8_at_2026_Esports_World_Cup_Rulebook_96eb65d7f9.pdf
//   2XKO: Neutro ou Cima prioritário (Última e Primeira vence proibidas).
//     https://2xko.riotgames.com/en-us/news/announcements/2xko-competitive-permitted-peripherals/
//   Fatal Fury CotW / SNK SWC 2026: Neutro ou Bypass; Cima prioritário NÃO.
//   Outros jogos SNK / SWC 2026: Neutro, Bypass ou Cima prioritário.
//   SNK (os dois): 4 direções NÃO, pelo item 7 ("Any function other than the
//   above that invalidates input information must not be added").
//     https://www.snk-corp.co.jp/swc2026/rulebook_ver1_eng.pdf
//   Outros jogos na EVO: tudo menos Bypass. https://evo.gg/rules/
#pragma once

#include <stdint.h>

#include "socd.h"

// Os valores numéricos ficam gravados na flash: não renumere.
enum class TargetGame : uint8_t {
  Free = 0,        // Livre (sem regra)
  SF6 = 1,         // Street Fighter 6 (CPT 2026)
  Tekken8 = 2,     // Tekken 8 (TWT/EWC 2026)
  TwoXKO = 3,      // 2XKO
  FatalFury = 4,   // Fatal Fury: City of the Wolves (SNK SWC 2026)
  EvoOther = 5,    // outros jogos na EVO
  SnkOther = 6,    // outros jogos SNK (SWC 2026)
};
constexpr TargetGame kLastTargetGame = TargetGame::SnkOther;
constexpr uint8_t kTargetGames = static_cast<uint8_t>(kLastTargetGame) + 1;

// Bit (1 << SocdMode) de cada modo SOCD.
constexpr uint8_t socdBit(SocdMode m) { return static_cast<uint8_t>(1u << static_cast<uint8_t>(m)); }
constexpr uint8_t kAllSocd = socdBit(SocdMode::UpPriority) | socdBit(SocdMode::Neutral) |
                             socdBit(SocdMode::LastWin) | socdBit(SocdMode::FirstWin) |
                             socdBit(SocdMode::Bypass);

struct GameRule {
  TargetGame game;
  const char* name;      // nome curto (mesmo "nome" de docs/regras.json)
  uint8_t socdAllowed;   // máscara de socdBit()
  bool fourWayAllowed;   // modo 4 direções aceito
  const char* date;      // data da conferência (AAAA-MM)
};

// Na ordem do enum: kRules[i].game == TargetGame(i).
constexpr GameRule kRules[kTargetGames] = {
    {TargetGame::Free, "Livre", kAllSocd, true, "2026-12"},
    {TargetGame::SF6, "SF6 (CPT 2026)", socdBit(SocdMode::Neutral), false, "2026-12"},
    {TargetGame::Tekken8, "Tekken 8 (TWT/EWC 2026)", socdBit(SocdMode::UpPriority), true, "2026-12"},
    {TargetGame::TwoXKO, "2XKO", socdBit(SocdMode::Neutral) | socdBit(SocdMode::UpPriority), true,
     "2026-12"},
    {TargetGame::FatalFury, "Fatal Fury CotW (SWC 2026)",
     socdBit(SocdMode::Neutral) | socdBit(SocdMode::Bypass), false, "2026-12"},
    {TargetGame::EvoOther, "Outros jogos na EVO", kAllSocd & ~socdBit(SocdMode::Bypass), true,
     "2026-12"},
    {TargetGame::SnkOther, "Outros SNK (SWC 2026)",
     socdBit(SocdMode::Neutral) | socdBit(SocdMode::Bypass) | socdBit(SocdMode::UpPriority), false,
     "2026-12"},
};

constexpr bool rulesInOrder(uint8_t i = 0) {
  return i >= kTargetGames ||
         (static_cast<uint8_t>(kRules[i].game) == i && rulesInOrder(static_cast<uint8_t>(i + 1)));
}
static_assert(rulesInOrder(), "kRules fora da ordem do enum TargetGame");

constexpr bool isValidTargetGame(uint8_t g) { return g < kTargetGames; }

// Regra do jogo; jogo desconhecido = Livre.
constexpr const GameRule& ruleFor(TargetGame g) {
  return isValidTargetGame(static_cast<uint8_t>(g)) ? kRules[static_cast<uint8_t>(g)] : kRules[0];
}

constexpr bool socdAllowedBy(TargetGame g, SocdMode m) {
  return static_cast<uint8_t>(m) <= static_cast<uint8_t>(kLastSocdMode) &&
         (ruleFor(g).socdAllowed & socdBit(m)) != 0;
}

constexpr bool fourWayAllowedBy(TargetGame g) { return ruleFor(g).fourWayAllowed; }
