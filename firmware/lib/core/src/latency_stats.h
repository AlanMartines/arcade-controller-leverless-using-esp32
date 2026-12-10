// Histograma log2 (estrutura pura, sem relógio): intervalo do laço,
// tempo varredura -> conclusão USB (aperto e soltura separados) etc.
//
// Balde 0 = valor 0; balde i (1..32) = [2^(i-1), 2^i - 1]. Somar custa um
// __builtin_clz e um incremento: dá para chamar a cada volta do laço.
// Percentis devolvem o limite superior do balde (no máximo o maior valor
// visto): erro de até 2x para cima, nunca para baixo.
#pragma once

#include <stdint.h>

struct HistSummary {
  uint32_t p50 = 0, p99 = 0, max = 0;
  uint32_t count = 0;
};

class Log2Histogram {
 public:
  static constexpr uint8_t kBuckets = 33;

  void add(uint32_t v);
  void reset();

  uint32_t count() const { return count_; }
  uint32_t max() const { return max_; }
  uint32_t bucket(uint8_t i) const { return i < kBuckets ? buckets_[i] : 0; }
  // p em 1..100. 0 se vazio.
  uint32_t percentile(uint8_t p) const;
  HistSummary summary() const;

  static uint8_t bucketOf(uint32_t v);
  static uint32_t bucketUpper(uint8_t i);  // maior valor que cabe no balde i

 private:
  uint32_t buckets_[kBuckets] = {};
  uint32_t count_ = 0;
  uint32_t max_ = 0;
};
