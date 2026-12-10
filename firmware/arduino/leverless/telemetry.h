// Telemetria: apertos e repiques por botão e velocidade do loop de leitura.
// Aparece na página do modo Wi-Fi e na tela de telemetria do menu do OLED.
// Por volta do loop custa poucas instruções (só contadores).
#pragma once

#include <stdint.h>

#include "config.h"
#include "latency_stats.h"

class Telemetry {
 public:
  // raw: máscara lida do GPIO; debounced: saída do Debouncer; nowUs: relógio.
  //  - aperto: o botão passou de solto para apertado depois do debounce;
  //  - repique: o sinal cru mudou e o debounce segurou (contato trepidando).
  //    Muitos repiques num botão indicam microswitch gasto ou mau contato.
  void update(uint32_t raw, uint32_t debounced, uint32_t nowUs);
  void reset();  // zera apertos, repiques e o histograma do laço

  uint32_t presses(uint8_t bit) const { return bit < kButtons ? presses_[bit] : 0; }
  uint32_t bounces(uint8_t bit) const { return bit < kButtons ? bounces_[bit] : 0; }

  // Da última janela completa de 1 s: voltas do loop e maior intervalo entre
  // duas voltas (µs). Zero até fechar a primeira janela.
  uint32_t loopsPerSecond() const { return loopsPerSecond_; }
  uint32_t maxGapUs() const { return maxGapUs_; }

  // Todos os intervalos entre voltas do laço desde o último reset() (µs):
  // p50/p99/máximo para a página e o OLED.
  const Log2Histogram& loopHistogram() const { return loopHist_; }

 private:
  static constexpr uint32_t kWindowUs = 1000000;

  uint32_t presses_[kButtons] = {};
  uint32_t bounces_[kButtons] = {};
  uint32_t lastRaw_ = 0, lastDebounced_ = 0;
  bool started_ = false;
  uint32_t lastUs_ = 0, windowStartUs_ = 0;
  uint32_t loops_ = 0, gapUs_ = 0;
  uint32_t loopsPerSecond_ = 0, maxGapUs_ = 0;
  Log2Histogram loopHist_;
};
