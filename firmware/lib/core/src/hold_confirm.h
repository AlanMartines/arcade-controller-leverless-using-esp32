// Confirmação física para comandos perigosos que chegam pelo PC (WebHID ou
// Wi-Fi): padrão de fábrica e entrar no gravador. O controle mostra
// "Segure Start 2 s" (OLED/LED) e só executa se o jogador segurar S2
// SOZINHO por kConfirmHoldUs dentro de kConfirmWindowUs. Assim um programa
// qualquer no PC não regrava nem apaga o controle sem alguém do lado.
#pragma once

#include <stdint.h>

constexpr uint32_t kConfirmHoldUs = 2000000;     // 2 s segurando S2
constexpr uint32_t kConfirmWindowUs = 10000000;  // prazo total: 10 s

class HoldConfirm {
 public:
  enum class Result : uint8_t { Idle, Waiting, Confirmed, Expired };

  // Começa a esperar. Se S2 já estiver segurado agora, precisa ser solto
  // antes (o aperto que estava em curso não vale).
  void start(uint32_t held, uint32_t nowUs);
  void cancel() { active_ = false; }
  bool active() const { return active_; }

  // `held`: botões físicos sem trepidação. Confirmed/Expired só uma vez;
  // depois volta a Idle.
  Result update(uint32_t held, uint32_t nowUs);

  // µs que faltam segurando (para a barra de progresso); 0 fora da espera.
  uint32_t remainingHoldUs(uint32_t nowUs) const;

 private:
  bool active_ = false;
  bool armed_ = false;    // S2 foi solto desde o início
  bool holding_ = false;
  uint32_t startUs_ = 0, holdStartUs_ = 0;
};
