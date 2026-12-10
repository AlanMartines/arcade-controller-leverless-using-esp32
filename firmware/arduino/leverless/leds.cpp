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
  static Rgb forStatus(const LedState& s, uint32_t nowUs);
};

// Brilho baixo: o LED da DevKit fica dentro do case e não precisa ofuscar.
constexpr uint8_t kLedLevel = 24;
constexpr Rgb kLedOff = {0, 0, 0};
constexpr Rgb kLedWhite = {kLedLevel, kLedLevel, kLedLevel};
constexpr Rgb kLedBlue = {0, 0, kLedLevel};
constexpr Rgb kLedRed = {kLedLevel, 0, 0};
constexpr Rgb kLedMagenta = {kLedLevel, 0, kLedLevel};

Rgb Rgb::forMode(InputMode m) {
  switch (m) {
    case InputMode::Hid:
      return kLedBlue;
    case InputMode::XInput:
      return {0, kLedLevel, kLedLevel};  // ciano
    case InputMode::Switch:
      return {kLedLevel, kLedLevel, 0};  // amarelo
    case InputMode::Keyboard:
      return kLedMagenta;
  }
  return kLedOff;
}

bool gLedBypassBlink = false;
uint32_t gLedBypassStartUs = 0;
constexpr uint32_t kLedBypassStepUs = 200000;  // 200 ms aceso, 200 ms apagado
constexpr uint32_t kLedBypassBlinks = 3;

// Fase de uma piscada periódica: true na parte acesa.
bool ledBlinkOn(uint32_t nowUs, uint32_t periodUs, uint32_t onUs) { return nowUs % periodUs < onUs; }

Rgb Rgb::forStatus(const LedState& s, uint32_t nowUs) {
  if (s.safeMode) return ledBlinkOn(nowUs, 1000000, 500000) ? kLedRed : kLedBlue;  // alterna a cada 0,5 s
  if (gLedBypassBlink) {
    const uint32_t t = nowUs - gLedBypassStartUs;
    if (t < kLedBypassBlinks * 2 * kLedBypassStepUs) return (t / kLedBypassStepUs) % 2 == 0 ? kLedMagenta : kLedOff;
    gLedBypassBlink = false;
  }
  if (s.confirming) return ledBlinkOn(nowUs, 200000, 100000) ? kLedWhite : kLedOff;  // 5 Hz
  if (s.webMode) return ledBlinkOn(nowUs, 1000000, 500000) ? kLedWhite : kLedOff;     // 1 Hz
  if (s.layer) return kLedWhite;
  const Rgb mode = forMode(s.mode);
  if (!s.mounted) return ledBlinkOn(nowUs, 1000000, 500000) ? mode : kLedOff;       // 1 Hz
  if (s.lock) return ledBlinkOn(nowUs, 2000000, 1900000) ? mode : kLedOff;         // 100 ms apagado a cada 2 s
  return mode;
}

Rgb gLedLastStatus = {1, 2, 3};

}  // namespace

void ledsBegin() {}

void ledsBypassWarning(uint32_t nowUs) {
  gLedBypassBlink = true;
  gLedBypassStartUs = nowUs;
}

void ledsUpdate(const LedState& s, uint32_t nowUs) {
  if (pins::kStatusLed < 0) return;
  const Rgb c = Rgb::forStatus(s, nowUs);
  if (!(c == gLedLastStatus)) {
    rgbLedWrite(pins::kStatusLed, c.r, c.g, c.b);  // raro: só quando muda
    gLedLastStatus = c;
  }
}
