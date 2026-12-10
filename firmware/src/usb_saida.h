// Saída USB nos quatro modos (HID genérico, XInput, Switch e Teclado) e o
// canal de configuração pelo navegador (WebHID, só no modo HID; protocolo 3
// em lib/core/src/feature.h). Descritores HID em include/descritores.h.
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

// Monta os descritores do modo de cfg.mode (e o subtipo XInput) e liga a
// pilha USB.
void usbBegin(const Config& cfg);
bool usbStarted();

// Envia o estado dos botões (já limpos pelo SOCD). Só manda quando muda (ou
// sempre, com a medição contínua ligada no modo HID); reenvia tudo depois de
// cada nova montagem e pede remote wakeup se o host suspendeu e algo mudou.
// `scanUs`: quando a varredura leu os botões (para a latência).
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
void usbSetStatus(feature::Status s);
// Comando pendente (uma vez). Ver feature::Endpoint::take.
feature::Command usbTakeCommand(Config& out);

// --- Medição contínua e latência (só modo HID) ---------------------------
void usbSetMeasuring(bool on);
bool usbMeasuring();
// Varredura -> conclusão da transferência, separando aperto e soltura.
void usbLatency(HistSummary& press, HistSummary& release);
void usbLatencyReset();

// Menor pilha livre (bytes) da tarefa "usbd" do núcleo; 0 se não achar.
uint16_t usbTaskStackFree();
