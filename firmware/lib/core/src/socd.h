// Limpeza SOCD (Simultaneous Opposing Cardinal Directions).
// Num leverless dá para apertar Esquerda+Direita ao mesmo tempo; o jogo
// precisa receber uma direção válida. Este módulo resolve o conflito.
#pragma once

#include <stdint.h>

// Os valores numéricos ficam gravados na flash: não renumere.
//
// Regulamentos mudam por evento e por ano: nada de "legal em torneio"
// genérico. A tabela por jogo-alvo fica em ruleset.h (a mesma de
// docs/regras.json e docs/torneio.md). Resumo (dez/2026):
//   SF6 (CPT 2026 v2.00, Anexo C 4.2.3; vale nas Premiers: EVO, Combo
//     Breaker, EVO Japan...) .. só Neutro (o Bypass passaria pelo CPT, mas
//                               a EVO o proíbe); 4 direções proibido
//   Tekken 8 (TWT/EWC 2026) .... Cima prioritário
//   2XKO ....................... Neutro ou Cima prioritário
//   Fatal Fury CotW (SWC 2026) . Neutro ou Bypass (Cima prioritário não)
//   Outros SNK (SWC 2026) ...... Neutro, Bypass ou Cima prioritário
//   Outros jogos na EVO ........ tudo menos Bypass
// Na UI, o rótulo curto é "Neutro (padrão; veja docs/torneio.md)".
enum class SocdMode : uint8_t {
  // Esq+Dir = neutro, Cima+Baixo = Cima (Hit Box clássico).
  UpPriority = 0,
  // Esq+Dir = neutro, Cima+Baixo = neutro. PADRÃO de fábrica.
  Neutral = 1,
  // Nos dois eixos vale a última direção pressionada ("Second Input Priority").
  LastWin = 2,
  // Nos dois eixos vale a primeira direção pressionada ("First Input Priority").
  FirstWin = 3,
  // Sem limpeza: as direções opostas passam juntas. Só para jogos que fazem
  // a própria limpeza. Proibido na EVO. No modo Switch vira Neutro na saída
  // (effectiveSocd em config.h).
  Bypass = 4,
};

constexpr SocdMode kLastSocdMode = SocdMode::Bypass;

class SocdCleaner {
 public:
  explicit SocdCleaner(SocdMode mode = SocdMode::Neutral) : mode_(mode) {}

  void setMode(SocdMode mode) {
    mode_ = mode;
    lastHorizontal_ = 0;
    lastVertical_ = 0;
    firstHorizontal_ = 0;
    firstVertical_ = 0;
    prev_ = 0;
  }
  SocdMode mode() const { return mode_; }

  // Recebe a máscara crua (buttons.h) e devolve a máscara com as direções
  // resolvidas. Os bits que não são direção passam sem alteração.
  // Tem estado (LastWin/FirstWin precisam saber a ordem das direções):
  // chame uma vez por varredura, sempre em ordem.
  uint32_t apply(uint32_t raw);

 private:
  SocdMode mode_;
  uint32_t lastHorizontal_ = 0;  // btn::LEFT ou btn::RIGHT
  uint32_t lastVertical_ = 0;    // btn::UP ou btn::DOWN
  uint32_t firstHorizontal_ = 0;  // quem já estava segurado quando o oposto chegou
  uint32_t firstVertical_ = 0;
  uint32_t prev_ = 0;
};
