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
  static Rgb forColor(LedColor c, const LedState& s);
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

Rgb Rgb::forColor(LedColor c, const LedState& s) {
  switch (c) {
    case LedColor::Off:
      return kLedOff;
    case LedColor::Mode:
      return forMode(s.mode);
    case LedColor::NewMode:
      return forMode(s.bootComboMode);
    case LedColor::White:
      return kLedWhite;
    case LedColor::Red:
      return kLedRed;
    case LedColor::Blue:
      return kLedBlue;
    case LedColor::Magenta:
      return kLedMagenta;
  }
  return kLedOff;
}

// Sequência de piscadas em andamento (status_blink.h).
BlinkPlan gLedPlan;
bool gLedPlanOn = false;
uint32_t gLedPlanStartUs = 0;

Rgb gLedLastStatus = {1, 2, 3};

// ------------------------------------------------- LED (RMT, A-P3.27) ----
// WS2812 a 10 MHz (0,1 µs por tick): bit 1 = 0,8 µs alto + 0,4 µs baixo,
// bit 0 = 0,4 + 0,8 (os mesmos tempos do rgbLedWrite do núcleo). O buffer
// fica estático: o RMT lê dele enquanto transmite.
constexpr uint32_t kLedRmtHz = 10000000;
bool gLedOk = false;
rmt_data_t gLedBits[24];

// true se a cor foi entregue ao RMT (a anterior já tinha terminado).
bool ledWrite(const Rgb& c) {
  if (!gLedOk || !rmtTransmitCompleted(pins::kStatusLed)) return false;
  const uint8_t grb[3] = {c.g, c.r, c.b};  // ordem do WS2812
  uint8_t i = 0;
  for (uint8_t byte : grb) {
    for (int bit = 7; bit >= 0; --bit, ++i) {
      const bool one = (byte >> bit) & 1u;
      gLedBits[i].level0 = 1;
      gLedBits[i].duration0 = one ? 8 : 4;
      gLedBits[i].level1 = 0;
      gLedBits[i].duration1 = one ? 4 : 8;
    }
  }
  return rmtWriteAsync(pins::kStatusLed, gLedBits, RMT_SYMBOLS_OF(gLedBits));
}

// ------------------------------------------------------------- buzzer ----
uint32_t gBuzzLastHz = 0;
bool gBuzzOk = false;

void buzz(uint32_t hz) {
  if (!gBuzzOk || hz == gBuzzLastHz) return;
  ledcWriteTone(static_cast<uint8_t>(pins::kBuzzer), hz);
  gBuzzLastHz = hz;
}

}  // namespace

void ledsBegin() {
  // O RMT sobe aqui, no boot, e não na primeira cor (A-P3.27).
  if (pins::kStatusLed >= 0) {
    gLedOk = rmtInit(pins::kStatusLed, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, kLedRmtHz);
    if (!gLedOk) Serial.println("leverless: LED de status (RMT) não iniciou");
  }
  if (pins::kBuzzer >= 0) gBuzzOk = ledcAttach(static_cast<uint8_t>(pins::kBuzzer), kBuzzHighHz, 8);
}

void ledsShowPlan(const BlinkPlan& plan, uint32_t nowUs) {
  if (gLedPlanOn && samePlan(plan, gLedPlan) && (nowUs - gLedPlanStartUs) / 1000 < planDurationMs(gLedPlan))
    return;  // a mesma, ainda em andamento: segue sem cortar (A-P3.3)
  gLedPlan = plan;
  gLedPlanStartUs = nowUs;
  gLedPlanOn = planDurationMs(plan) > 0;
}

void ledsUpdate(const LedState& s, uint32_t nowUs) {
  bool planActive = false;
  BlinkColor planNow = BlinkColor::Off;
  if (gLedPlanOn) {
    const uint32_t ms = (nowUs - gLedPlanStartUs) / 1000;
    if (ms < planDurationMs(gLedPlan)) {
      planActive = true;
      planNow = colorAt(gLedPlan, ms);
    } else {
      gLedPlanOn = false;
    }
  }
  const LedDecision d = ledDecide(s, nowUs, planActive, planNow);
  const Rgb c = Rgb::forColor(d.color, s);
  if (pins::kStatusLed >= 0 && !(c == gLedLastStatus) && ledWrite(c)) gLedLastStatus = c;
  if (pins::kBuzzer >= 0) buzz(buzzerHz(s.lock, d.plan));
}
