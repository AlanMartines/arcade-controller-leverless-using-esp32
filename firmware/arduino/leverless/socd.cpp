#include "socd.h"

#include "buttons.h"

namespace {

// Atualiza qual lado do eixo foi pressionado por último (borda de subida).
void trackLast(uint32_t raw, uint32_t prev, uint32_t a, uint32_t b,
               uint32_t& last) {
  const uint32_t pressed = raw & ~prev;
  if (pressed & a) last = a;
  if (pressed & b) last = b;
  // Se os dois chegaram na mesma varredura, nenhum é "último": neutro.
  if ((pressed & a) && (pressed & b)) last = 0;
}

// Lado do eixo que já estava segurado antes do oposto (0 = nenhum, ou os
// dois chegaram juntos).
void trackFirst(uint32_t raw, uint32_t prev, uint32_t a, uint32_t b,
                uint32_t& first) {
  const bool ha = raw & a;
  const bool hb = raw & b;
  if (ha && !hb) first = a;
  else if (hb && !ha) first = b;
  // nenhum segurado, ou os dois chegaram na mesma varredura
  else if ((!ha && !hb) || !(prev & (a | b))) first = 0;
}

uint32_t resolveAxis(uint32_t raw, uint32_t a, uint32_t b, uint32_t winner) {
  if ((raw & a) && (raw & b)) return winner;
  return raw & (a | b);
}

}  // namespace

uint32_t SocdCleaner::apply(uint32_t raw) {
  using namespace btn;
  trackLast(raw, prev_, LEFT, RIGHT, lastHorizontal_);
  trackLast(raw, prev_, UP, DOWN, lastVertical_);
  trackFirst(raw, prev_, LEFT, RIGHT, firstHorizontal_);
  trackFirst(raw, prev_, UP, DOWN, firstVertical_);
  prev_ = raw;

  uint32_t horizontal = 0;
  uint32_t vertical = 0;
  switch (mode_) {
    case SocdMode::UpPriority:
      horizontal = resolveAxis(raw, LEFT, RIGHT, 0);
      vertical = resolveAxis(raw, UP, DOWN, UP);
      break;
    case SocdMode::Neutral:
      horizontal = resolveAxis(raw, LEFT, RIGHT, 0);
      vertical = resolveAxis(raw, UP, DOWN, 0);
      break;
    case SocdMode::LastWin:
      horizontal = resolveAxis(raw, LEFT, RIGHT, lastHorizontal_);
      vertical = resolveAxis(raw, UP, DOWN, lastVertical_);
      break;
    case SocdMode::FirstWin:
      horizontal = resolveAxis(raw, LEFT, RIGHT, firstHorizontal_);
      vertical = resolveAxis(raw, UP, DOWN, firstVertical_);
      break;
    case SocdMode::Bypass:
      return raw;
  }
  return (raw & ~DIRECTIONS) | horizontal | vertical;
}
