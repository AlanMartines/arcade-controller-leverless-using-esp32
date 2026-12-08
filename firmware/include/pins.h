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

// Fita de LEDs WS2812 por botão (um LED embaixo de cada botão, na ordem de
// kMap acima): acende o botão apertado.
constexpr int kLedStrip = 21;

// Display OLED SSD1306 128x64 I2C (endereço 0x3C). Detectado no boot: sem
// display ligado, nada acontece.
constexpr int kOledSda = 41;
constexpr int kOledScl = 42;

// Pulso de medição de latência (só com -D MEDIR_LATENCIA): fica em nível alto
// por ~100 us quando um relatório com mudança é entregue à USB.
constexpr int kLatencyPin = 47;

}  // namespace pins
