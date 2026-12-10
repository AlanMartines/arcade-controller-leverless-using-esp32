// Gravação adiada e agrupada da configuração (R2-P1.7).
//
// Apagar/gravar a flash desliga o cache: o outro núcleo espera e as
// interrupções fora da IRAM param (dezenas a centenas de ms se a NVS
// precisar apagar setores). Por isso nada grava no meio do jogo: quem muda a
// configuração chama request(); o laço pergunta due() a cada volta e grava
// quando:
//   - nenhum botão físico está apertado, E
//   - passou kSaveQuietMs (1,5 s) desde a última mudança, E
//   - passou kSaveQuietMs desde o último botão apertado (noteInput, A-P2.5:
//     numa luta há voltas sem botão entre dois golpes; elas não bastam), E
//   - não há confirmação física em andamento (hold_confirm.h);
//   - ou na hora, com a USB suspensa (ninguém está jogando).
// Os botões passados aqui são os "quietos" (físicos sem os presos,
// stuck_input.h, A-P2.1): um fio em curto não impede a gravação.
// Na saída do menu e antes de reiniciar/padrão de fábrica o firmware grava
// direto (o jogador não está jogando) e chama done().
#pragma once

#include <stdint.h>

constexpr uint32_t kSaveQuietMs = 1500;
// Apagar o relatório de travamento (comando 11) usa a mesma quietude, com
// prazo: sem um momento quieto em 10 s, desiste (A-P3.20).
constexpr uint32_t kClearCrashDeadlineMs = 10000;

class SaveScheduler {
 public:
  void request(uint32_t nowMs) {
    pending_ = true;
    lastChangeMs_ = nowMs;
  }
  bool pending() const { return pending_; }

  // A cada volta, com os botões quietos: guarda o último instante com algum
  // botão apertado.
  void noteInput(uint32_t nowMs, uint32_t physicalHeld) {
    if (physicalHeld == 0) return;
    lastInputMs_ = nowMs;
    inputSeen_ = true;
  }

  bool due(uint32_t nowMs, uint32_t physicalHeld, bool confirmActive, bool usbSuspended) const {
    if (!pending_) return false;
    if (usbSuspended) return true;
    if (physicalHeld != 0 || confirmActive) return false;
    if (inputSeen_ && nowMs - lastInputMs_ < kSaveQuietMs) return false;
    return nowMs - lastChangeMs_ >= kSaveQuietMs;
  }

  void done() { pending_ = false; }

  // ms desde o último request() (para prazos: apagar o relatório de
  // travamento desiste depois de kClearCrashDeadlineMs, A-P3.20).
  uint32_t sinceRequestMs(uint32_t nowMs) const { return nowMs - lastChangeMs_; }

  // Quanto a última gravação parou o laço (µs): guarda o maior (telemetria,
  // relatório 10 "saveStallUs").
  void recordStall(uint32_t us) {
    if (us > maxStallUs_) maxStallUs_ = us;
  }
  uint32_t maxStallUs() const { return maxStallUs_; }
  void resetStall() { maxStallUs_ = 0; }

 private:
  bool pending_ = false;
  uint32_t lastChangeMs_ = 0;
  uint32_t lastInputMs_ = 0;
  bool inputSeen_ = false;
  uint32_t maxStallUs_ = 0;
};
