// Entrada presa (R2-P2.20): fio em curto com o GND, microswitch colado ou
// ESD que deixou um GPIO "apertado". Só detecta e avisa (OLED, configurador
// e Wi-Fi); não tira nada do jogo.
//
//   SinceBoot  ativa desde o boot sem ser um combo de boot válido, por mais
//              de kStuckBootMs (soltou: o aviso some)
//   NoChange   ativa e sem nenhuma mudança há mais de kStuckIdleMs (10 min);
//              o aviso some na próxima mudança do botão
//
// Também aqui: IdleTicker, o relógio do "reaplicar os GPIOs dos botões ~1x/s
// num momento ocioso" (a contagem das divergências é do firmware).
#pragma once

#include <stdint.h>

enum class StuckReason : uint8_t {
  None = 0,
  SinceBoot = 1,
  NoChange = 2,
};

constexpr uint32_t kStuckBootMs = 5000;
constexpr uint32_t kStuckIdleMs = 10u * 60u * 1000u;

class StuckInputDetector {
 public:
  // `bootHeld`: botões físicos segurados no boot. `comboMask`: os que fazem
  // parte de um combo de boot aceito (não contam como presos).
  void begin(uint32_t bootHeld, uint32_t comboMask, uint32_t nowMs);
  // A cada varredura (barato: o relógio só é olhado a cada 250 ms).
  void update(uint32_t held, uint32_t nowMs);

  uint32_t mask() const { return bootStuck_ | idleStuck_; }
  StuckReason reason() const;

 private:
  static constexpr uint8_t kBits = 17;  // == kButtons (static_assert no .cpp)
  uint32_t prev_ = 0;
  uint32_t sinceBoot_ = 0;  // ainda segurados desde o boot
  uint32_t bootStuck_ = 0;
  uint32_t idleStuck_ = 0;
  uint32_t startMs_ = 0;
  uint32_t lastCheckMs_ = 0;
  uint32_t lastChangeMs_[kBits] = {};
  bool started_ = false;
};

// Verdadeiro no máximo uma vez a cada `periodMs`, e só quando `idle` (nenhum
// botão apertado, nada de USB em voo...). A primeira vez vale logo.
class IdleTicker {
 public:
  explicit IdleTicker(uint32_t periodMs = 1000) : periodMs_(periodMs) {}
  bool due(uint32_t nowMs, bool idle);

 private:
  uint32_t periodMs_;
  uint32_t lastMs_ = 0;
  bool started_ = false;
};
