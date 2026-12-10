// Medição do caminho USB no modo HID, pura (sem relógio nem TinyUSB):
//
//  1. Varredura -> conclusão da transferência IN, casada por NÚMERO DE
//     SEQUÊNCIA (R2-P1.1). Na TinyUSB, usbd_process_event limpa BUSY/CLAIMED
//     do endpoint ANTES de chamar tud_hid_report_complete_cb; então o laço
//     pode armar o relatório N+1 antes de a callback do N rodar. Sem a
//     sequência, a callback do N consumia a marca do N+1 e registrava uns
//     poucos µs (amostra falsa no balde mais baixo, p50 puxado para baixo).
//     Agora cada envio aceito ganha um número (onArmed) e cada conclusão
//     também (onComplete, na mesma ordem): a amostra só entra se os números
//     baterem. Até kPending envios medidos podem estar "em voo".
//  2. ISR -> tarefa usbd (R2-P2.2): onIsrComplete é chamada no gancho
//     tud_event_hook_cb (dentro da ISR) a cada DCD_EVENT_XFER_COMPLETE do
//     endpoint IN do gamepad; a conclusão de mesma ordem na tarefa fecha a
//     amostra. Sem o gancho (núcleo sem tud_event_hook_cb) fica vazio.
//  3. Taxa real de polling (R2-P2.4): intervalo entre conclusões seguidas
//     (histograma) e conclusões por segundo. Só faz sentido com a medição
//     contínua ligada (um relatório armado a cada volta).
//
// Não é thread-safe: o firmware chama dentro de uma seção crítica (a ISR
// também). Zere com reset() a cada montagem (tud_mount_cb) e ao ligar a
// medição.
#pragma once

#include <stdint.h>

#include "latency_stats.h"

class UsbTiming {
 public:
  static constexpr uint8_t kPending = 4;   // envios medidos em voo (potência de 2)
  static constexpr uint8_t kIsrRing = 8;   // marcas da ISR guardadas (potência de 2)

  void reset();  // zera contadores e histogramas

  // Laço: tud_hid_report aceito. `measured` = leva uma mudança que deve ser
  // medida (aperto ou soltura); `scanUs` = hora da varredura que a viu.
  void onArmed(uint32_t scanUs, bool measured, bool isPress);
  // ISR: conclusão IN do endpoint do gamepad (hora da interrupção).
  void onIsrComplete(uint32_t nowUs);
  // Tarefa usbd: tud_hid_report_complete_cb.
  void onComplete(uint32_t nowUs);

  const Log2Histogram& press() const { return press_; }
  const Log2Histogram& release() const { return release_; }
  const Log2Histogram& pollInterval() const { return pollInterval_; }
  const Log2Histogram& isrToTask() const { return isrToTask_; }
  // Conclusões por segundo na última janela fechada (>= 1 s); 0 = nenhuma.
  uint32_t pollsPerSecond() const { return pollsPerSecond_; }

  uint32_t armSeq() const { return armSeq_; }
  uint32_t doneSeq() const { return doneSeq_; }
  uint32_t lost() const { return lost_; }  // envios medidos sem conclusão casada

 private:
  struct Pending {
    uint32_t seq;
    uint32_t scanUs;
    bool isPress;
  };
  Log2Histogram press_, release_, pollInterval_, isrToTask_;
  Pending pending_[kPending] = {};
  uint8_t head_ = 0, count_ = 0;  // fila circular de pending_
  uint32_t armSeq_ = 0, doneSeq_ = 0, isrSeq_ = 0;
  uint32_t isrUs_[kIsrRing] = {};
  uint32_t lost_ = 0;
  bool havePrevDone_ = false;
  uint32_t prevDoneUs_ = 0;
  uint32_t windowStartUs_ = 0, windowCount_ = 0, pollsPerSecond_ = 0;
};
