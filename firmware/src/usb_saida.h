// Saída USB em todos os modos (HID genérico, XInput, Switch, Teclado e os
// minis retrô) e o canal de configuração pelo navegador (WebHID, só no modo
// HID; protocolo 4 em lib/core/src/feature.h). Descritores HID em
// include/descritores.h.
#pragma once

#include <stdint.h>

#include "config.h"
#include "feature.h"
#include "latency_stats.h"

// VID/PID do modo HID (e do Teclado). Único lugar: mude aqui quando a
// Espressif conceder um PID próprio (docs/pedido-pid.md). Hoje é o par da
// variante da placa (303A:1001), o mesmo do USB-Serial/JTAG da ROM.
constexpr uint16_t kVidHid = 0x303A;
constexpr uint16_t kPidHid = 0x1001;

// XInput composto (XInput + interface de configuração, modo 10, R2-P2.6):
// só existe compilado com -D LV_XINPUT_COMPOSITO. Precisa de um VID que o
// xpad do Linux aceite (0x1209, pid.codes) e de um PID próprio, ainda não
// pedido (docs/pedido-pid.md): 0x0001 é o "Test PID" do pid.codes, só para
// testes, NUNCA para distribuir.
constexpr uint16_t kVidXInputComposite = 0x1209;
constexpr uint16_t kPidXInputComposite = 0x0001;

// Monta os descritores do modo de cfg.mode (subtipo e XInput completo, nome
// USB) e liga a pilha USB. Com -D USB_INIT_NUCLEO_0 a pilha é iniciada por
// uma tarefa no núcleo 0 (experimento do R2-P2.1; docs/latencia.md).
void usbBegin(const Config& c);
bool usbStarted();
// Modo enumerado de fato (fixado em usbBegin). As decisões "só HID" usam
// este, não config.mode, que pode ter mudado sem reiniciar (A-P3.19).
InputMode usbActiveMode();
// Subtipo e XInput completo enumerados (os de cfg em usbBegin), para saber
// se uma config nova pede enumerar de novo (achado 1 da revisão).
XInputSubtype usbActiveSubtype();
bool usbActiveXInputFull();
// O canal de configuração (relatórios de feature 2-11) existe: modo HID ou
// XInput composto (A-P3.6). Estatísticas, histórico e diagnóstico só são
// publicados com ele.
bool usbConfigChannel();

// Envia o estado dos botões (já limpos pelo SOCD). Só manda quando muda (ou
// sempre, com a medição contínua ou o teste de polling ligados no modo HID);
// reenvia tudo depois de cada nova montagem e pede remote wakeup se o host
// suspendeu e algo mudou. `scanUs`: quando a varredura leu os botões.
// Devolve true se um relatório novo foi entregue à USB nesta chamada.
bool usbSend(uint32_t cleaned, const Config& cfg, uint32_t scanUs);

bool usbMounted();
bool usbSuspended();

// Desconecta da USB e espera 100 ms (o host vê a saída na hora, em vez de
// esperar o tempo limite). Chame antes de TODO esp_restart.
void usbDisconnectForRestart();
// Entra no gravador da ROM pela USB nativa (usb_persist_restart). Não volta.
void usbEnterBootloader();

// --- Configuração pelo navegador (feature::Endpoint) ---------------------
void usbPublishConfig(const Config& cfg);
void usbSetFlags(uint8_t flags);       // feature::kFlag*
void usbSetStats(const feature::Stats& s);
void usbSetHistory(const feature::History& h);
void usbSetDiag(const feature::Diag& d);
void usbSetCoreDump(const feature::CoreDump& c);
void usbSetStatus(feature::Status s);
// Há um SET do comando (ID 7) ainda não tirado: barato, sem spinlock
// (A-P3.21). Só então chame usbTakeCommand.
bool usbCommandPending();
// Comando pendente (uma vez). Ver feature::Endpoint::take.
feature::Command usbTakeCommand(Config& out);

// --- Medição contínua, latência e polling (só modo HID) ------------------
void usbSetMeasuring(bool on);
bool usbMeasuring();
// Teste de polling (R2-P2.5): só HID, só RAM; alterna o LSB do eixo rz a
// cada relatório.
void usbSetPollingTest(bool on);
bool usbPollingTest();

struct UsbTimingInfo {
  HistSummary press, release;  // varredura -> conclusão (usb_timing.h)
  HistSummary pollInterval;    // intervalo entre conclusões seguidas
  HistSummary isrToTask;       // interrupção -> tarefa usbd
  uint32_t pollsPerSecond = 0;
  uint32_t lost = 0;           // envios medidos sem conclusão casada
};
void usbTiming(UsbTimingInfo& out);
// Zera os histogramas. A sequência só zera com nada em voo (no próximo envio).
void usbLatencyReset();

// Jogador (1..4) que o host do XInput mandou acender no LED; 0 = nenhum.
// `revision` muda a cada mensagem nova (para piscar uma vez).
uint8_t usbXInputPlayer(uint32_t& revision);

// Menor pilha livre (bytes) da tarefa "usbd" do núcleo; 0 se não achar.
uint16_t usbTaskStackFree();
