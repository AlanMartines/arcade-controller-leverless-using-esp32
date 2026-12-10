// Debounce "ansioso" (eager): a primeira mudança de um botão vale na hora,
// sem atraso; depois disso as mudanças daquele botão são ignoradas durante
// `holdoffUs` (Config::debounceUs), que é quando o contato mecânico ainda está
// trepidando. Resultado: latência zero de debounce e nenhum duplo acionamento.
// holdoff 0 = sem debounce (só para sensor Hall ou ótico).
//
// Confirmação opcional (Config::debounceConfirm, padrão desligada): antes de
// aceitar uma mudança, o Debouncer chama a função de leitura injetada, que no
// firmware espera ~30 µs e lê os pinos de novo; só vale o bit que repetiu o
// nível novo. Corta pulsos de ruído curtos (EMI, cabo longo) ao custo de
// ~30 µs só nas varreduras em que algo mudou. Vale para aperto e soltura.
#pragma once

#include <stdint.h>

class Debouncer {
 public:
  static constexpr int kMaxButtons = 32;
  // Segunda leitura dos pinos (máscara crua). `ctx` é repassado como veio.
  using ReadFn = uint32_t (*)(void* ctx);

  explicit Debouncer(uint32_t holdoffUs = 3000) : holdoffUs_(holdoffUs) {}

  void setHoldoff(uint32_t us) { holdoffUs_ = us; }
  uint32_t holdoff() const { return holdoffUs_; }

  // fn = nullptr desliga a confirmação.
  void setConfirm(ReadFn fn, void* ctx = nullptr) {
    confirm_ = fn;
    confirmCtx_ = ctx;
  }
  bool confirming() const { return confirm_ != nullptr; }

  // raw: máscara lida agora; nowUs: relógio em microssegundos (pode dar a
  // volta em uint32_t, a conta usa subtração sem sinal). Devolve a máscara
  // estável.
  uint32_t update(uint32_t raw, uint32_t nowUs);

  uint32_t state() const { return state_; }
  // Mudanças descartadas pela confirmação (pulsos curtos) desde o começo.
  uint32_t rejected() const { return rejected_; }

 private:
  uint32_t holdoffUs_;
  uint32_t state_ = 0;
  uint32_t lastChangeUs_[kMaxButtons] = {};
  uint32_t locked_ = 0;  // bit = 1: botão ainda dentro do holdoff
  ReadFn confirm_ = nullptr;
  void* confirmCtx_ = nullptr;
  uint32_t rejected_ = 0;
};
