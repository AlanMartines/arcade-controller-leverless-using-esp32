// Registro com tempo de cada mudança da saída, para o relatório 9 (treino
// de execução, docs/treino/, R2-P2.48). Diferente do InputHistory (notação
// para o OLED): aqui entra toda mudança da máscara (aperto e soltura) com o
// intervalo em µs, medido pelo firmware (a Gamepad API do navegador não tem
// timestamp confiável e o rAF limita a ~16 ms). Nada volta ao jogo.
#pragma once

#include <stdint.h>

#include "feature.h"

class InputLog {
 public:
  static constexpr uint8_t kSize = feature::kHistoryEntries;

  // A cada varredura, com a máscara que foi para o jogo. O intervalo é
  // somado volta a volta e satura (o relatório 9 corta em 16777215 µs).
  void update(uint32_t mask, uint32_t nowUs);
  void clear();

  uint8_t size() const { return count_; }
  uint16_t revision() const { return revision_; }
  // 0 = mais recente.
  uint32_t maskAt(uint8_t i) const;
  uint32_t dtAt(uint8_t i) const;

  // Preenche o relatório 9.
  void fill(feature::History& h) const;

 private:
  uint32_t mask_[kSize] = {};
  uint32_t dt_[kSize] = {};
  uint8_t head_ = 0;  // próxima posição a escrever
  uint8_t count_ = 0;
  uint16_t revision_ = 0;
  uint32_t prev_ = 0;
  uint32_t lastUs_ = 0;
  uint32_t sinceUs_ = 0;  // desde a última entrada (satura)
  bool started_ = false;
};
