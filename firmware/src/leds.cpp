#include "leds.h"

#include <Arduino.h>

#include "pins.h"

namespace {

struct Rgb {
  uint8_t r, g, b;
  bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }

  // Métodos estáticos (e não funções soltas): o pré-processador da Arduino
  // IDE não cria protótipos para eles antes de Rgb existir.
  static Rgb forMode(InputMode m);
  static Rgb forStatus(const Config& cfg, bool layer);
};

// Brilho baixo: o LED da DevKit fica dentro do case e não precisa ofuscar.
Rgb Rgb::forMode(InputMode m) {
  switch (m) {
    case InputMode::Hid:
      return {0, 0, 24};  // azul
    case InputMode::XInput:
      return {0, 24, 0};  // verde
    case InputMode::Switch:
      return {24, 0, 0};  // vermelho
  }
  return {0, 0, 0};
}

bool gLedWebMode = false;

Rgb Rgb::forStatus(const Config& cfg, bool layer) {
  if (gLedWebMode) return {16, 0, 24};     // roxo: modo configuração por Wi-Fi
  if (layer) return {24, 24, 24};          // branco: camada de atalhos
  if (cfg.lockMenu) return {24, 10, 0};    // laranja: Select/Start/Home travados
  return forMode(cfg.mode);
}

Rgb gLastStatus = {1, 2, 3};

}  // namespace

void ledsBegin() {}

void ledsSetWebMode(bool on) { gLedWebMode = on; }

void ledsUpdate(const Config& cfg, bool hotkeyLayer) {
  if (pins::kStatusLed < 0) return;
  const Rgb c = Rgb::forStatus(cfg, hotkeyLayer);
  if (!(c == gLastStatus)) {
    rgbLedWrite(pins::kStatusLed, c.r, c.g, c.b);  // raro: só quando muda
    gLastStatus = c;
  }
}
