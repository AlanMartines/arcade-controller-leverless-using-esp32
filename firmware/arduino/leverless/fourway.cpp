#include "fourway.h"

#include "buttons.h"

namespace {
// Ordem de desempate quando duas direções chegam na mesma varredura: a última
// da lista vence (fica no topo da pilha).
constexpr uint32_t kTieOrder[4] = {btn::RIGHT, btn::LEFT, btn::DOWN, btn::UP};
}  // namespace

uint32_t FourWayFilter::apply(uint32_t mask) {
  const uint32_t dir = mask & btn::DIRECTIONS;

  // Tira da pilha o que foi solto.
  uint8_t n = 0;
  for (uint8_t i = 0; i < count_; ++i)
    if (dir & order_[i]) order_[n++] = order_[i];
  count_ = n;

  // Empilha o que acabou de ser apertado.
  const uint32_t pressed = dir & ~prev_;
  for (uint32_t d : kTieOrder)
    if ((pressed & d) && count_ < 4) order_[count_++] = d;

  prev_ = dir;
  current_ = count_ ? order_[count_ - 1] : 0;
  return (mask & ~btn::DIRECTIONS) | current_;
}

void FourWayFilter::reset() {
  prev_ = current_ = 0;
  count_ = 0;
}
