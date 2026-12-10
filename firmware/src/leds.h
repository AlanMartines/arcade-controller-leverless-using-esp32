// LED RGB de status da DevKit, pelo periférico RMT do ESP32-S3 (API do
// núcleo, sem biblioteca externa), e o buzzer opcional (pins::kBuzzer, LEDC).
// Paleta sem o par vermelho/verde e sem depender só de cor (piscadas). A
// tabela e a prioridade ficam em lib/core/src/status_led.h (testadas no PC,
// A-P3.31) e em docs/uso.md.
//
// A escrita no LED não bloqueia o laço (A-P3.27): o RMT é iniciado em
// ledsBegin e cada cor nova sai por rmtWriteAsync (~30 µs no fio, em
// paralelo). Se a anterior ainda não terminou, a cor nova sai na volta
// seguinte.
#pragma once

#include <stdint.h>

#include "status_blink.h"
#include "status_led.h"

void ledsBegin();

// Começa uma sequência de piscadas (status_blink.h). Substitui a anterior,
// menos se for a mesma ainda em andamento (não corta nem repete, A-P3.3).
void ledsShowPlan(const BlinkPlan& plan, uint32_t nowUs);

// Chame a cada volta do loop; só escreve no LED (e no buzzer) quando muda.
void ledsUpdate(const LedState& s, uint32_t nowUs);
