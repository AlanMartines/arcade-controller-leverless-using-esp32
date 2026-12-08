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

// --- fita WS2812 pelo RMT (10 MHz: 1 tique = 0,1 us) ---------------------
constexpr int kStripLeds = static_cast<int>(pins::kCount);
rmt_data_t gStrip[kStripLeds * 24];
bool gStripOk = false;
uint32_t gStripShown = 0xFFFFFFFF;
InputMode gStripMode = InputMode::Hid;

void setPixel(int i, uint8_t r, uint8_t g, uint8_t b) {
  const uint32_t grb = (uint32_t(g) << 16) | (uint32_t(r) << 8) | b;  // ordem WS2812
  for (int bit = 0; bit < 24; ++bit) {
    const bool one = grb & (1u << (23 - bit));
    rmt_data_t& d = gStrip[i * 24 + bit];
    d.level0 = 1;
    d.duration0 = one ? 8 : 4;  // 0,8 us / 0,4 us em nível alto
    d.level1 = 0;
    d.duration1 = one ? 4 : 8;
  }
}

Rgb gLastStatus = {1, 2, 3};

}  // namespace

void ledsBegin() {
  if (pins::kLedStrip >= 0) {
    gStripOk = rmtInit(pins::kLedStrip, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 10000000);
  }
}

void ledsSetWebMode(bool on) { gLedWebMode = on; }

void ledsUpdate(const Config& cfg, uint32_t physical, bool hotkeyLayer) {
  if (pins::kStatusLed >= 0) {
    const Rgb c = Rgb::forStatus(cfg, hotkeyLayer);
    if (!(c == gLastStatus)) {
      rgbLedWrite(pins::kStatusLed, c.r, c.g, c.b);  // raro: só quando muda
      gLastStatus = c;
    }
  }

  if (!gStripOk) return;
  if (physical == gStripShown && cfg.mode == gStripMode) return;
  if (!rmtTransmitCompleted(pins::kLedStrip)) return;  // tenta na próxima volta
  const Rgb idle = Rgb::forMode(cfg.mode);
  for (int i = 0; i < kStripLeds; ++i) {
    const bool on = physical & pins::kMap[i].button;
    if (on) setPixel(i, 90, 90, 90);
    else setPixel(i, idle.r, idle.g, idle.b);
  }
  if (rmtWriteAsync(pins::kLedStrip, gStrip, kStripLeds * 24)) {
    gStripShown = physical;
    gStripMode = cfg.mode;
  }
}
