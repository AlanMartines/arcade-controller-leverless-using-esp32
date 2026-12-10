// Modo "alternar" para acessibilidade (R2-P3.30): cada botão lógico da
// máscara (Profile::toggleMask) muda de estado a cada aperto, em vez de
// valer só enquanto segurado. Aplicado depois do remapeamento e antes do
// SOCD. Desligado por padrão; com a trava a máscara efetiva é 0
// (effectiveToggleMask em config.h) e o aviso TOGGLE_ATIVO continua.
// Turbo e macro continuam fora do projeto.
#pragma once

#include <stdint.h>

class ToggleFilter {
 public:
  // `logical`: botões lógicos desta varredura. `mask`: os que alternam.
  // Mudar a máscara (outro perfil, trava) solta o que saiu dela.
  uint32_t apply(uint32_t logical, uint32_t mask) {
    latched_ &= mask;
    const uint32_t rising = logical & ~prev_ & mask;
    latched_ ^= rising;
    prev_ = logical;
    return (logical & ~mask) | latched_;
  }
  void reset() { latched_ = prev_ = 0; }
  uint32_t latched() const { return latched_; }

 private:
  uint32_t latched_ = 0;
  uint32_t prev_ = 0;
};
