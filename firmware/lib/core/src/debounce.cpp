#include "debounce.h"

uint32_t Debouncer::update(uint32_t raw, uint32_t nowUs) {
  // Libera os botões cujo holdoff já acabou.
  for (uint32_t m = locked_; m != 0; m &= m - 1) {
    const int i = __builtin_ctz(m);
    if (static_cast<uint32_t>(nowUs - lastChangeUs_[i]) >= holdoffUs_) {
      locked_ &= ~(1u << i);
    }
  }

  uint32_t changed = (raw ^ state_) & ~locked_;
  if (changed == 0) return state_;

  if (confirm_ != nullptr) {
    // Só vale o bit que ainda está no nível novo na segunda leitura.
    const uint32_t again = confirm_(confirmCtx_);
    const uint32_t kept = changed & ~(again ^ raw);
    rejected_ += static_cast<uint32_t>(__builtin_popcount(changed & ~kept));
    changed = kept;
    if (changed == 0) return state_;
  }

  state_ ^= changed;
  if (holdoffUs_ > 0) {
    locked_ |= changed;
    for (uint32_t m = changed; m != 0; m &= m - 1) {
      lastChangeUs_[__builtin_ctz(m)] = nowUs;
    }
  }
  return state_;
}
