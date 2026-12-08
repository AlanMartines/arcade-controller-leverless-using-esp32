// Saída USB nos três modos (HID genérico, XInput e Switch) e o canal de
// configuração pelo navegador (WebHID, só no modo HID).
#pragma once

#include <stdint.h>

#include "config.h"

// Monta os descritores do modo escolhido e liga a pilha USB.
void usbBegin(InputMode mode);

// Envia o estado dos botões já limpos pelo SOCD. Só manda quando muda;
// devolve true se um relatório novo foi entregue à USB nesta chamada.
bool usbSend(uint32_t cleaned, DpadMode dpad);

// --- Configuração pelo navegador -----------------------------------------
// Os relatórios de configuração chegam na tarefa da USB; o loop principal
// aplica quando for seguro. `usbPublishConfig` deixa a configuração atual
// visível para a página; `usbTakeConfig` entrega uma configuração nova
// recebida da página (true) e diz se é preciso reiniciar.
void usbPublishConfig(const Config& cfg);
bool usbTakeConfig(Config& out, bool& reboot);
