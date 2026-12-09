#include "oled.h"

#include <Arduino.h>
#include <Wire.h>
#include <string.h>

#include "buttons.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "menu.h"
#include "pins.h"

namespace {

constexpr uint8_t kAddr = 0x3C;
constexpr int kW = 128, kH = 64;
uint8_t gFb[kW * kH / 8];

// Fonte 5x7 (colunas, bit 0 em cima), só os caracteres usados.
constexpr char kGlyphs[] = " -./0123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZ>=?,";
constexpr uint8_t kFont[][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, {0x08, 0x08, 0x08, 0x08, 0x08},
    {0x00, 0x60, 0x60, 0x00, 0x00}, {0x20, 0x10, 0x08, 0x04, 0x02},
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00},
    {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4B, 0x31},
    {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39},
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03},
    {0x36, 0x49, 0x49, 0x49, 0x36}, {0x06, 0x49, 0x49, 0x29, 0x1E},
    {0x00, 0x36, 0x36, 0x00, 0x00}, {0x7E, 0x11, 0x11, 0x11, 0x7E},
    {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22},
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, {0x7F, 0x49, 0x49, 0x49, 0x41},
    {0x7F, 0x09, 0x09, 0x09, 0x01}, {0x3E, 0x41, 0x49, 0x49, 0x7A},
    {0x7F, 0x08, 0x08, 0x08, 0x7F}, {0x00, 0x41, 0x7F, 0x41, 0x00},
    {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41},
    {0x7F, 0x40, 0x40, 0x40, 0x40}, {0x7F, 0x02, 0x0C, 0x02, 0x7F},
    {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E},
    {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E},
    {0x7F, 0x09, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31},
    {0x01, 0x01, 0x7F, 0x01, 0x01}, {0x3F, 0x40, 0x40, 0x40, 0x3F},
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F},
    {0x63, 0x14, 0x08, 0x14, 0x63}, {0x07, 0x08, 0x70, 0x08, 0x07},
    {0x61, 0x51, 0x49, 0x45, 0x43}, {0x00, 0x41, 0x22, 0x14, 0x08},
    {0x14, 0x14, 0x14, 0x14, 0x14}, {0x02, 0x01, 0x51, 0x09, 0x06},
    {0x00, 0x50, 0x30, 0x00, 0x00},
};
static_assert(sizeof(kFont) / sizeof(kFont[0]) == sizeof(kGlyphs) - 1, "fonte incompleta");

void pixel(int x, int y, bool on = true) {
  if (x < 0 || x >= kW || y < 0 || y >= kH) return;
  uint8_t& b = gFb[(y / 8) * kW + x];
  if (on) b |= 1u << (y % 8); else b &= ~(1u << (y % 8));
}

// `inverse`: letra apagada (sobre uma faixa acesa).
void text(int x, int y, const char* s, bool inverse = false) {
  for (; *s; ++s, x += 6) {
    const char* g = strchr(kGlyphs, *s);
    const int idx = g ? static_cast<int>(g - kGlyphs) : 0;
    for (int c = 0; c < 5; ++c)
      for (int r = 0; r < 7; ++r)
        if (kFont[idx][c] & (1u << r)) pixel(x + c, y + r, !inverse);
  }
}

// Círculo (cheio se apertado) com raio r.
void dot(int cx, int cy, int r, bool filled) {
  for (int y = -r; y <= r; ++y)
    for (int x = -r; x <= r; ++x) {
      const int d = x * x + y * y;
      if (filled ? d <= r * r : (d <= r * r && d > (r - 1) * (r - 1))) pixel(cx + x, cy + y);
    }
}

void command(uint8_t c) {
  Wire.beginTransmission(kAddr);
  Wire.write(0x00);
  Wire.write(c);
  Wire.endTransmission();
}

void flush() {
  const uint8_t setup[] = {0x21, 0, kW - 1, 0x22, 0, kH / 8 - 1};
  for (uint8_t c : setup) command(c);
  for (size_t i = 0; i < sizeof(gFb); i += 32) {
    Wire.beginTransmission(kAddr);
    Wire.write(0x40);
    Wire.write(gFb + i, 32);
    Wire.endTransmission();
  }
}

// Posição de cada botão no desenho do display (layout Hit Box, em escala).
struct Spot {
  uint32_t button;
  int8_t x, y;
};
constexpr Spot kSpots[] = {
    {btn::LEFT, 8, 50},   {btn::DOWN, 20, 50},  {btn::RIGHT, 31, 54}, {btn::UP, 44, 61},
    {btn::B3, 58, 48},    {btn::B4, 70, 44},    {btn::R1, 82, 44},    {btn::L1, 94, 44},
    {btn::B1, 56, 59},    {btn::B2, 68, 56},    {btn::R2, 80, 56},    {btn::L2, 92, 56},
    {btn::S1, 106, 44},   {btn::S2, 116, 44},   {btn::A1, 111, 52},   {btn::L3, 106, 60},
    {btn::R3, 116, 60},
};

struct Snapshot {
  Config cfg;
  uint32_t physical = 0;
  bool menu = false;
  MenuView view{};
};

portMUX_TYPE gOledMux = portMUX_INITIALIZER_UNLOCKED;
Snapshot gOledShared;
volatile bool gDirty = true;
bool gPresent = false;
char gOledWeb[24] = "";  // nome da rede no modo configuração (maiúsculas)

// Menu: 6 linhas de 10 px; a linha em destaque vai invertida.
void drawMenu(const MenuView& v) {
  memset(gFb, 0, sizeof(gFb));
  for (int i = 0; i < kMenuLines; ++i) {
    const int y = i * 10 + 1;
    const bool hl = i == v.highlight;
    if (hl)
      for (int yy = y - 1; yy < y + 8; ++yy)
        for (int x = 0; x < kW; ++x) pixel(x, yy);
    text(1, y, v.line[i], hl);
  }
  for (int x = 0; x < kW; x += 2) pixel(x, 9);  // linha pontilhada sob o título
}

void draw(const Config& cfg, uint32_t physical) {
  memset(gFb, 0, sizeof(gFb));
  char line[24];
  if (gOledWeb[0]) {
    text(0, 0, "CONFIG WIFI");
    text(0, 10, gOledWeb);
    text(0, 20, "192.168.4.1");
    for (const auto& sp : kSpots) dot(sp.x, sp.y, 4, physical & sp.button);
    return;
  }
  snprintf(line, sizeof(line), "%s  P%u", modeName(cfg.mode), cfg.active + 1u);
  text(0, 0, line);
  snprintf(line, sizeof(line), "SOCD %s", socdName(cfg.profile().socd));
  text(0, 10, line);
  text(0, 20, dpadName(cfg.profile().dpad));
  if (cfg.lockMenu) text(80, 20, "TRAVA");
  for (const auto& sp : kSpots) dot(sp.x, sp.y, 4, physical & sp.button);
}

void task(void*) {
  for (;;) {
    if (gDirty) {
      gDirty = false;
      portENTER_CRITICAL(&gOledMux);
      const Snapshot s = gOledShared;
      portEXIT_CRITICAL(&gOledMux);
      if (s.menu) drawMenu(s.view); else draw(s.cfg, s.physical);
      flush();
    }
    vTaskDelay(pdMS_TO_TICKS(16));  // ~60 quadros/s no máximo
  }
}

}  // namespace

bool oledBegin() {
  if (pins::kOledSda < 0 || pins::kOledScl < 0) return false;
  Wire.begin(pins::kOledSda, pins::kOledScl, 400000);
  Wire.beginTransmission(kAddr);
  if (Wire.endTransmission() != 0) {
    Wire.end();
    return false;  // sem display
  }
  const uint8_t init[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14,
                          0x20, 0x00, 0xA1, 0xC8, 0xDA, 0x12, 0x81, 0xCF, 0xD9, 0xF1,
                          0xDB, 0x40, 0xA4, 0xA6, 0x2E, 0xAF};
  for (uint8_t c : init) command(c);
  gPresent = true;
  xTaskCreatePinnedToCore(task, "oled", 4096, nullptr, 1, nullptr, 0);
  return true;
}

void oledSetWebInfo(const char* ssid) {
  size_t i = 0;
  for (; ssid[i] && i + 1 < sizeof(gOledWeb); ++i)
    gOledWeb[i] = (ssid[i] >= 'a' && ssid[i] <= 'z') ? ssid[i] - 'a' + 'A' : ssid[i];
  gOledWeb[i] = 0;
  gDirty = true;
}

void oledShowMenu(const MenuView& v) {
  if (!gPresent) return;
  portENTER_CRITICAL(&gOledMux);
  gOledShared.menu = true;
  gOledShared.view = v;
  portEXIT_CRITICAL(&gOledMux);
  gDirty = true;
}

void oledHideMenu() {
  if (!gPresent) return;
  portENTER_CRITICAL(&gOledMux);
  gOledShared.menu = false;
  portEXIT_CRITICAL(&gOledMux);
  gDirty = true;
}

void oledUpdate(const Config& cfg, uint32_t physical) {
  if (!gPresent) return;
  static uint32_t lastPhysical = 0xFFFFFFFF;
  static Config lastCfg;
  if (physical == lastPhysical && cfg == lastCfg) return;
  lastPhysical = physical;
  lastCfg = cfg;
  portENTER_CRITICAL(&gOledMux);
  gOledShared.cfg = cfg;
  gOledShared.physical = physical;
  portEXIT_CRITICAL(&gOledMux);
  gDirty = true;
}
