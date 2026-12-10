// Histórico de entradas em notação numérica (teclado numérico, lado P1):
//
//   7 8 9        ex.: hadouken = 236 + soco  ->  "236+B3"
//   4 5 6             dash      = 6 5 6       ->  "66" (o 5 é omitido)
//   1 2 3
//
// Alimentado com a máscara que vai para o jogo (depois do SOCD), uma vez por
// varredura. Uma entrada nova nasce quando a direção muda ou quando algum
// botão (não direção) é apertado. O intervalo em ms até a entrada anterior é
// o que o controle sabe: ele não conhece o frame do jogo (1 frame ~ 16,7 ms
// a 60 Hz é só aproximação).
#pragma once

#include <stddef.h>
#include <stdint.h>

struct HistoryEntry {
  uint8_t dir = 5;       // 1..9
  uint32_t buttons = 0;  // botões (não direção) apertados nesta entrada
  uint32_t dtMs = 0;     // desde a entrada anterior (satura)
};

class InputHistory {
 public:
  static constexpr uint8_t kSize = 16;

  void update(uint32_t mask, uint32_t nowUs);
  void clear();

  uint8_t size() const { return count_; }
  // 0 = mais recente.
  const HistoryEntry& at(uint8_t i) const;
  // Muda a cada entrada nova (para redesenhar a tela).
  uint32_t revision() const { return revision_; }

 private:
  HistoryEntry entries_[kSize];
  uint8_t head_ = 0;  // próxima posição a escrever
  uint8_t count_ = 0;
  uint32_t prev_ = 0;
  uint32_t lastUs_ = 0;
  uint64_t sinceUs_ = 0;  // desde a última entrada (somado volta a volta)
  bool started_ = false;
  uint32_t revision_ = 0;
};

// Direção da máscara em notação numérica (1..9; 5 = neutro). Opostos
// juntos contam como neutro naquele eixo.
uint8_t numpadDirection(uint32_t mask);

// "6+B1+B2", "2", "5+L1". Devolve o tamanho escrito (0 se não couber).
size_t formatHistoryEntry(const HistoryEntry& e, char* out, size_t cap);

// Linha compacta com as entradas mais recentes à direita, cortando as mais
// antigas para caber em `cap - 1` letras: "236+B3 66". Entradas de neutro
// sem botão são omitidas (como na notação); um espaço separa grupos que
// tiveram mais de `gapMs` entre si.
size_t formatHistoryLine(const InputHistory& h, char* out, size_t cap, uint32_t gapMs = 500);
