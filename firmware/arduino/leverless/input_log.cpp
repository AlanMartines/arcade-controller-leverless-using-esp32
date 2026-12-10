#include "input_log.h"

void InputLog::update(uint32_t mask, uint32_t nowUs) {
  if (!started_) {
    started_ = true;
    lastUs_ = nowUs;
    sinceUs_ = 0;
    prev_ = 0;
  }
  // Soma volta a volta (A-P2.3): o µs de 32 bits dá a volta a cada ~71,6 min
  // e uma pausa longa precisa saturar, não "encolher".
  const uint32_t step = nowUs - lastUs_;
  lastUs_ = nowUs;
  sinceUs_ = sinceUs_ > UINT32_MAX - step ? UINT32_MAX : sinceUs_ + step;
  if (mask == prev_) return;
  prev_ = mask;
  mask_[head_] = mask;
  dt_[head_] = sinceUs_;
  sinceUs_ = 0;
  head_ = static_cast<uint8_t>((head_ + 1) % kSize);
  if (count_ < kSize) ++count_;
  ++revision_;
}

void InputLog::clear() {
  head_ = count_ = 0;
  started_ = false;
  prev_ = 0;
  ++revision_;  // a página percebe que mudou
}

uint32_t InputLog::maskAt(uint8_t i) const {
  if (i >= count_) return 0;
  return mask_[(head_ + kSize - 1 - i) % kSize];
}

uint32_t InputLog::dtAt(uint8_t i) const {
  if (i >= count_) return 0;
  return dt_[(head_ + kSize - 1 - i) % kSize];
}

void InputLog::fill(feature::History& h) const {
  h.revision = revision_;
  h.count = count_;
  for (uint8_t i = 0; i < kSize; ++i) {
    h.mask[i] = maskAt(i);
    h.dtUs[i] = dtAt(i);
  }
}
