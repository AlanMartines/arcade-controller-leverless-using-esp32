// Relógio em ms a partir do esp_timer de 64 bits (A-P2.4, R2). NÃO use
// static_cast<uint32_t>(us) / 1000: o uint32 em µs dá a volta a cada
// ~71,6 min e o ms derivado pula para trás no meio da faixa de 32 bits
// (gravação adiada, entrada presa, prazos). Aqui o ms só dá a volta a cada
// ~49,7 dias, e as diferenças em uint32 continuam certas.
#pragma once

#include <stdint.h>

constexpr uint32_t msFromUs64(int64_t us) {
  return us <= 0 ? 0u : static_cast<uint32_t>(static_cast<uint64_t>(us) / 1000u);
}
