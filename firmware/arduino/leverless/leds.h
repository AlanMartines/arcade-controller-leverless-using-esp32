// LED RGB de status da DevKit, pelo periférico RMT do ESP32-S3 (API do
// núcleo, sem biblioteca externa).
#pragma once

#include <stdint.h>

#include "config.h"

void ledsBegin();

// Modo configuração por Wi-Fi: o LED de status fica roxo.
void ledsSetWebMode(bool on);

// Chame a cada volta do loop; só escreve no LED quando a cor muda.
// `hotkeyLayer`: S1+S2 segurados ou menu do OLED aberto (LED branco).
void ledsUpdate(const Config& cfg, bool hotkeyLayer);
