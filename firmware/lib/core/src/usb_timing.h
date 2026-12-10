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
//     O começo da amostra é a 1ª varredura que viu a mudança (ChangeClock,
//     A-P2.9), não a volta em que o endpoint ficou livre: com a medição
//     contínua, a espera pelo relatório em voo entra na conta.
//  2. ISR -> tarefa usbd (R2-P2.2, A-P3.17): tud_event_hook_cb roda dentro
//     da ISR e só recebe o tipo do evento, sem o endpoint (onHookXfer e
//     onHookSetup). No modo HID os únicos fins de transferência são do EP0
//     (controle, sempre depois de um SETUP) e do EP IN do gamepad. A amostra
//     "ISR -> usbd" só entra (onComplete) quando, desde a conclusão
//     anterior, houve exatamente um fim de transferência e nenhum SETUP: aí
//     ele é o do gamepad. As outras janelas são descartadas.
//     O pino "lido pelo host" (pins::kHostReadPin, A-P3.16) só inverte num
//     fim de transferência sem SETUP desde a última conclusão do gamepad:
//     as transferências do EP0 (configurador aberto) não geram bordas. A
//     1ª conclusão do gamepad depois de um pedido de controle também não.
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
  static constexpr uint8_t kPending = 4;  // envios medidos em voo (potência de 2)

  void reset();  // zera contadores e histogramas

  // Laço: tud_hid_report aceito. `measured` = leva uma mudança que deve ser
  // medida (aperto ou soltura); `scanUs` = hora da varredura que a viu
  // primeiro (ChangeClock).
  void onArmed(uint32_t scanUs, bool measured, bool isPress);
  // ISR (tud_event_hook_cb): fim de uma transferência qualquer. Devolve
  // true se o pino "lido pelo host" deve inverter (nenhum SETUP desde a
  // última conclusão do gamepad).
  bool onHookXfer(uint32_t nowUs);
  // ISR: SETUP recebido (pedido de controle no EP0).
  void onHookSetup();
  // Tarefa usbd: tud_hid_report_complete_cb. `sampleIsr`: guarda a amostra
  // ISR -> tarefa (só com a medição contínua).
  void onComplete(uint32_t nowUs, bool sampleIsr);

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
  uint32_t armSeq_ = 0, doneSeq_ = 0;
  uint32_t lost_ = 0;
  // Gancho da ISR (contadores que dão a volta) e o que a tarefa já viu.
  uint32_t hookXfers_ = 0, hookSetups_ = 0, hookLastXferUs_ = 0;
  uint32_t seenXfers_ = 0, seenSetups_ = 0;
  bool havePrevDone_ = false;
  uint32_t prevDoneUs_ = 0;
  uint32_t windowStartUs_ = 0, windowCount_ = 0, pollsPerSecond_ = 0;
};

// Hora da 1ª varredura que viu uma mudança ainda não entregue à USB (A-P2.9).
// Chame see() a cada volta em que o relatório poderia sair; sent() quando
// ele foi aceito (ou descartado, ex.: USB suspensa).
class ChangeClock {
 public:
  // `changed`: o relatório desta volta difere do último entregue. Devolve a
  // hora a usar como começo da amostra (a desta volta, se nada pendia).
  uint32_t see(bool changed, uint32_t scanUs);
  void sent() { pending_ = false; }
  bool pending() const { return pending_; }

 private:
  bool pending_ = false;
  uint32_t sinceUs_ = 0;
};
