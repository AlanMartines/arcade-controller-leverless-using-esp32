// Modo 4 direções (perfil.fourWay): a cardinal apertada por último vence e
// diagonal nunca sai. Para jogos de alavanca de 4 direções (Pac-Man, puzzle)
// e para quem quer um D-pad "sem diagonal".
//
// Ordem no laço: orientação -> remapeamento -> trava -> filterFourWay -> SOCD.
// Tem estado (ordem dos apertos): chame uma vez por varredura e zere com
// reset() ao trocar de perfil.
#pragma once

#include <stdint.h>

class FourWayFilter {
 public:
  // Devolve `mask` com no máximo uma direção; os outros bits passam iguais.
  uint32_t apply(uint32_t mask);
  void reset();

 private:
  uint32_t prev_ = 0;     // direções da varredura anterior
  uint32_t current_ = 0;  // direção que está saindo (0 = nenhuma)
  uint32_t order_[4] = {};  // pilha das direções seguradas, mais recente no fim
  uint8_t count_ = 0;
};
