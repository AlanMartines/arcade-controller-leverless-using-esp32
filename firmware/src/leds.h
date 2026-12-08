// LED RGB de status da DevKit e fita WS2812 opcional (um LED por botão),
// pelo periférico RMT do ESP32-S3 (API do núcleo, sem biblioteca externa).
#pragma once

#include <stdint.h>

#include "config.h"

void ledsBegin();

// Modo configuração por Wi-Fi: o LED de status fica roxo.
void ledsSetWebMode(bool on);

// Chame a cada volta do loop; só transmite quando algo muda, e sem esperar
// (a transmissão da fita roda em segundo plano no RMT).
// `physical`: botões físicos segurados; `hotkeyLayer`: S1+S2 segurados.
void ledsUpdate(const Config& cfg, uint32_t physical, bool hotkeyLayer);
