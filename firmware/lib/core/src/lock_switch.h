// Chave física de trava (R2-P2.11), lógica pura (A-P2.4; antes em main.cpp).
//
//   - chave fechada força a trava (Config::lockMenu) só na RAM: a trava
//     gravada continua sendo a de software (forStorage);
//   - abrir a chave devolve a trava de software;
//   - debounce próprio de kLockSwitchDebounceUs (o da matriz pode ser 0);
//   - enforce(): a cada volta, venha a mudança de onde vier (atalho, menu,
//     configurador por cabo ou Wi-Fi), com a chave fechada a trava volta a
//     ficar ligada.
// O firmware lê o pino (ativo em nível baixo) e faz os avisos (OLED, LED, log).
#pragma once

#include <stdint.h>

#include "config.h"

constexpr uint32_t kLockSwitchDebounceUs = 20000;

class LockSwitch {
 public:
  enum class Event : uint8_t { None = 0, Closed = 1, Opened = 2 };

  // No boot (também no modo seguro, só na RAM), antes dos combos de boot:
  // chave fechada força a trava desde já.
  void boot(bool closed, Config& cfg);
  // A cada volta, com o nível cru da chave (true = fechada). Depois do
  // debounce, aplica a mudança em `cfg.lockMenu` e devolve o evento.
  Event poll(bool rawClosed, uint32_t nowUs, Config& cfg);
  // Chave fechada e trava desligada (alguém desligou): liga de novo. true se
  // mudou `cfg`.
  bool enforce(Config& cfg) const;
  // Config como vai para a flash (com a chave, a trava de software).
  Config forStorage(const Config& cfg) const;
  // Padrão de fábrica: grava a trava desligada (a chave volta a forçar no
  // próximo boot).
  void forgetForFactory() { closed_ = false; }

  bool closed() const { return closed_; }
  bool softLock() const { return softLock_; }

 private:
  void apply(bool closed, Config& cfg);

  bool closed_ = false;    // chave fechada (debounced)
  bool softLock_ = false;  // trava por software guardada enquanto a chave força
  bool rawLast_ = false;
  uint32_t rawSinceUs_ = 0;
};
