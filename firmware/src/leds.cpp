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
  static Rgb forStatus(const LedState& s, uint32_t nowUs, BlinkColor& planColor);
};

// Brilho baixo: o LED da DevKit fica dentro do case e não precisa ofuscar.
constexpr uint8_t kLedLevel = 24;
constexpr uint8_t kLedRetroLevel = 6;  // branco fraco dos minis retrô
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
    case InputMode::XInputComposite:
      return {0, kLedLevel, kLedLevel};  // ciano
    case InputMode::Switch:
      return {kLedLevel, kLedLevel, 0};  // amarelo
    case InputMode::Keyboard:
      return kLedMagenta;
    case InputMode::AstroCityMini:
    case InputMode::EgretII:
    case InputMode::NeoGeoMini:
    case InputMode::MegaDriveMini:
    case InputMode::PCEngineMini:
    case InputMode::PSClassic:
      return {kLedRetroLevel, kLedRetroLevel, kLedRetroLevel};
  }
  return kLedOff;
}

// Sequência de piscadas em andamento (status_blink.h).
BlinkPlan gLedPlan;
bool gLedPlanOn = false;
uint32_t gLedPlanStartUs = 0;

// Fase de uma piscada periódica: true na parte acesa.
bool ledBlinkOn(uint32_t nowUs, uint32_t periodUs, uint32_t onUs) { return nowUs % periodUs < onUs; }

Rgb Rgb::forStatus(const LedState& s, uint32_t nowUs, BlinkColor& planColor) {
  planColor = BlinkColor::Off;
  if (s.safeMode) return ledBlinkOn(nowUs, 1000000, 500000) ? kLedRed : kLedBlue;  // alterna a cada 0,5 s
  if (s.confirming) return ledBlinkOn(nowUs, 200000, 100000) ? kLedWhite : kLedOff;  // 5 Hz
  if (s.webMode) return ledBlinkOn(nowUs, 1000000, 500000) ? kLedWhite : kLedOff;     // 1 Hz
  if (s.layer) return kLedWhite;
  if (s.bootCombo) {
    const Rgb c = s.bootComboWhite ? kLedWhite : forMode(s.bootComboMode);
    return ledBlinkOn(nowUs, 250000, 125000) ? c : kLedOff;  // 4 Hz
  }
  const Rgb mode = forMode(s.mode);
  if (gLedPlanOn) {
    const uint32_t ms = (nowUs - gLedPlanStartUs) / 1000;
    if (ms < planDurationMs(gLedPlan)) {
      planColor = colorAt(gLedPlan, ms);
      switch (planColor) {
        case BlinkColor::Off:
          return kLedOff;
        case BlinkColor::Mode:
          return mode;
        case BlinkColor::White:
          return kLedWhite;
        case BlinkColor::Magenta:
          return kLedMagenta;
      }
      return kLedOff;
    }
    gLedPlanOn = false;
  }
  if (!s.mounted) return ledBlinkOn(nowUs, 1000000, 500000) ? mode : kLedOff;  // 1 Hz
  if (s.lock) return ledBlinkOn(nowUs, 2000000, 1900000) ? mode : kLedOff;    // 100 ms apagado a cada 2 s
  return mode;
}

Rgb gLedLastStatus = {1, 2, 3};

// ------------------------------------------------------------- buzzer ----
constexpr uint32_t kBuzzHighHz = 2000;  // cor do modo / magenta
constexpr uint32_t kBuzzLowHz = 1000;   // branco
uint32_t gBuzzLastHz = 0;
bool gBuzzOk = false;

void buzz(uint32_t hz) {
  if (!gBuzzOk || hz == gBuzzLastHz) return;
  ledcWriteTone(static_cast<uint8_t>(pins::kBuzzer), hz);
  gBuzzLastHz = hz;
}

}  // namespace

void ledsBegin() {
  if (pins::kBuzzer >= 0) gBuzzOk = ledcAttach(static_cast<uint8_t>(pins::kBuzzer), kBuzzHighHz, 8);
}

void ledsShowPlan(const BlinkPlan& plan, uint32_t nowUs) {
  gLedPlan = plan;
  gLedPlanStartUs = nowUs;
  gLedPlanOn = planDurationMs(plan) > 0;
}

bool ledsPlanActive(uint32_t nowUs) {
  return gLedPlanOn && (nowUs - gLedPlanStartUs) / 1000 < planDurationMs(gLedPlan);
}

void ledsUpdate(const LedState& s, uint32_t nowUs) {
  BlinkColor planColor = BlinkColor::Off;
  const Rgb c = Rgb::forStatus(s, nowUs, planColor);
  if (pins::kStatusLed >= 0 && !(c == gLedLastStatus)) {
    rgbLedWrite(pins::kStatusLed, c.r, c.g, c.b);  // raro: só quando muda
    gLedLastStatus = c;
  }
  if (pins::kBuzzer < 0) return;
  uint32_t hz = 0;
  if (!s.lock) {
    if (planColor == BlinkColor::Mode || planColor == BlinkColor::Magenta) hz = kBuzzHighHz;
    if (planColor == BlinkColor::White) hz = kBuzzLowHz;
  }
  buzz(hz);
}
