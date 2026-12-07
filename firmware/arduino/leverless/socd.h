// Limpeza SOCD (Simultaneous Opposing Cardinal Directions).
// Num leverless dá para apertar Esquerda+Direita ao mesmo tempo; o jogo
// precisa receber uma direção válida. Este módulo resolve o conflito.
#pragma once

#include <stdint.h>

enum class SocdMode : uint8_t {
  // Esq+Dir = neutro, Cima+Baixo = Cima. Padrão "Hitbox", aceito em torneios.
  UpPriority = 0,
  // Esq+Dir = neutro, Cima+Baixo = neutro.
  Neutral = 1,
  // Nos dois eixos vale a última direção pressionada.
  // Proibido em vários torneios: use só para treino/jogos casuais.
  LastWin = 2,
};

class SocdCleaner {
 public:
  explicit SocdCleaner(SocdMode mode = SocdMode::UpPriority) : mode_(mode) {}

  void setMode(SocdMode mode) {
    mode_ = mode;
    lastHorizontal_ = 0;
    lastVertical_ = 0;
    prev_ = 0;
  }
  SocdMode mode() const { return mode_; }

  // Recebe a máscara crua (buttons.h) e devolve a máscara com as direções
  // resolvidas. Os bits que não são direção passam sem alteração.
  // Tem estado (LastWin precisa saber qual direção veio por último):
  // chame uma vez por varredura, sempre em ordem.
  uint32_t apply(uint32_t raw);

 private:
  SocdMode mode_;
  uint32_t lastHorizontal_ = 0;  // btn::LEFT ou btn::RIGHT
  uint32_t lastVertical_ = 0;    // btn::UP ou btn::DOWN
  uint32_t prev_ = 0;
};
