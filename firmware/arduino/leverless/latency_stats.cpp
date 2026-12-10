#include "latency_stats.h"

uint8_t Log2Histogram::bucketOf(uint32_t v) {
  return v == 0 ? 0 : static_cast<uint8_t>(32 - __builtin_clz(v));
}

uint32_t Log2Histogram::bucketUpper(uint8_t i) {
  if (i == 0) return 0;
  if (i >= 32) return 0xFFFFFFFFu;
  return (1u << i) - 1;
}

void Log2Histogram::add(uint32_t v) {
  ++buckets_[bucketOf(v)];
  if (count_ != 0xFFFFFFFFu) ++count_;
  if (v > max_) max_ = v;
}

void Log2Histogram::reset() {
  for (auto& b : buckets_) b = 0;
  count_ = max_ = 0;
}

uint32_t Log2Histogram::percentile(uint8_t p) const {
  if (count_ == 0) return 0;
  if (p > 100) p = 100;
  if (p == 0) p = 1;
  // Posição (1..count) da amostra do percentil, arredondando para cima.
  const uint64_t rank = (static_cast<uint64_t>(count_) * p + 99) / 100;
  uint64_t acc = 0;
  for (uint8_t i = 0; i < kBuckets; ++i) {
    acc += buckets_[i];
    if (acc >= rank) {
      const uint32_t up = bucketUpper(i);
      return up < max_ ? up : max_;
    }
  }
  return max_;
}

HistSummary Log2Histogram::summary() const {
  HistSummary s;
  s.p50 = percentile(50);
  s.p99 = percentile(99);
  s.max = max_;
  s.count = count_;
  return s;
}
