// Mapa de pinos — mantenha em sincronia com docs/pinout.md
#pragma once

#include <stdint.h>
#include "buttons.h"

namespace pins {

struct PinMap {
  uint8_t gpio;
  uint32_t button;  // máscara de bits de buttons.h
};

// Todos os GPIOs abaixo de 32: são lidos de uma vez só em GPIO_IN_REG.
constexpr PinMap kMap[] = {
    {4, btn::UP},   {5, btn::DOWN}, {6, btn::LEFT}, {7, btn::RIGHT},
    {15, btn::B1},  {16, btn::B2},  {17, btn::B3},  {18, btn::B4},
    {8, btn::R1},   {9, btn::R2},   {10, btn::L1},  {11, btn::L2},
    {12, btn::S1},  {13, btn::S2},  {14, btn::A1},  {1, btn::L3},
    {2, btn::R3},
};

constexpr size_t kCount = sizeof(kMap) / sizeof(kMap[0]);

// --- Extras opcionais (GPIOs livres da placa de expansão) -----------------
// Use -1 para desligar um recurso.

// LED RGB (WS2812) da própria DevKit: mostra o modo. YD-ESP32-S3: GPIO48.
constexpr int kStatusLed = 48;

// Display OLED SSD1306 128x64 I2C (endereço 0x3C). Detectado no boot: sem
// display ligado, nada acontece.
constexpr int kOledSda = 41;
constexpr int kOledScl = 42;

// Pino de medição de latência: inverte o nível (sem atraso) a cada relatório
// entregue à USB. Para osciloscópio/analisador lógico. -1 desliga.
constexpr int kLatencyPin = 47;

// Chave física de trava (modo torneio, R2-P2.11): SS12D00 entre o pino e o
// GND, com o pull-up interno. Fechada (nível baixo) = travado: força a trava
// e o atalho S1+S2+A1 não destrava. Debounce próprio de 20 ms. Aberta (ou sem
// chave): vale a trava por software. -1 desliga. Abaixo de 32 (GPIO_IN_REG).
constexpr int kLockSwitch = 21;

// Buzzer piezo passivo (R2-P2.15), por PWM (LEDC): toca as piscadas de
// estado em bipes; mudo com a trava. Sugestão: 39. -1 desliga.
constexpr int kBuzzer = -1;

// Saída serial para o overlay de stream jogando em console (R2-P2.47): só
// TX, UART1, 921600 baud, 8N1. A cada mudança da saída (depois do SOCD) vai
// um quadro de 6 bytes: 0xA5, máscara (uint32, little endian, bits de
// buttons.h) e o XOR dos 4 bytes da máscara. Sugestão: 40. -1 desliga.
constexpr int kOverlayUartTx = -1;

// Segundo pino de medição (R2-P2.3): inverte o nível na interrupção da USB
// a cada fim de transferência (o host leu um relatório). Precisa ser >= 32
// (escrita direta em GPIO_OUT1). Sugestão: 40 — o mesmo da UART do overlay:
// escolha um dos dois. -1 desliga.
constexpr int kHostReadPin = -1;

}  // namespace pins
