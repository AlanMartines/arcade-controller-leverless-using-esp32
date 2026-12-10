#include "oled.h"

#include <Arduino.h>
#include <Wire.h>
#include <string.h>

#include "buttons.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "menu.h"
#include "pins.h"

namespace {

constexpr uint8_t kAddr = 0x3C;
constexpr int kW = 128, kH = 64;
constexpr uint32_t kOledI2cHz = 400000;
constexpr uint16_t kOledI2cTimeoutMs = 10;   // um quadro leva ~25 ms em 33 pedaços
constexpr uint8_t kOledMaxErrors = 3;        // erros seguidos até reiniciar o barramento
constexpr uint32_t kOledRetryMinMs = 500;    // espera entre tentativas (dobra até o máximo)
constexpr uint32_t kOledRetryMaxMs = 8000;
constexpr uint32_t kOledFlashUs = 1500000;
uint8_t gFb[kW * kH / 8];

// Fonte 5x7 (colunas, bit 0 em cima), só os caracteres usados.
constexpr char kGlyphs[] =
    " -./0123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZ>=?,!%()*+<_abcdefghijklmnopqrstuvwxyz";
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
    // ! % ( ) * + < _
    {0x00, 0x00, 0x5F, 0x00, 0x00}, {0x23, 0x13, 0x08, 0x64, 0x62},
    {0x00, 0x1C, 0x22, 0x41, 0x00}, {0x00, 0x41, 0x22, 0x1C, 0x00},
    {0x08, 0x2A, 0x1C, 0x2A, 0x08}, {0x08, 0x08, 0x3E, 0x08, 0x08},
    {0x08, 0x14, 0x22, 0x41, 0x00}, {0x40, 0x40, 0x40, 0x40, 0x40},
    // a..z (a senha aleatória do Wi-Fi tem minúsculas)
    {0x20, 0x54, 0x54, 0x54, 0x78}, {0x7F, 0x48, 0x44, 0x44, 0x38},
    {0x38, 0x44, 0x44, 0x44, 0x20}, {0x38, 0x44, 0x44, 0x48, 0x7F},
    {0x38, 0x54, 0x54, 0x54, 0x18}, {0x08, 0x7E, 0x09, 0x01, 0x02},
    {0x0C, 0x52, 0x52, 0x52, 0x3E}, {0x7F, 0x08, 0x04, 0x04, 0x78},
    {0x00, 0x44, 0x7D, 0x40, 0x00}, {0x20, 0x40, 0x44, 0x3D, 0x00},
    {0x7F, 0x10, 0x28, 0x44, 0x00}, {0x00, 0x41, 0x7F, 0x40, 0x00},
    {0x7C, 0x04, 0x18, 0x04, 0x78}, {0x7C, 0x08, 0x04, 0x04, 0x78},
    {0x38, 0x44, 0x44, 0x44, 0x38}, {0x7C, 0x14, 0x14, 0x14, 0x08},
    {0x08, 0x14, 0x14, 0x18, 0x7C}, {0x7C, 0x08, 0x04, 0x04, 0x08},
    {0x48, 0x54, 0x54, 0x54, 0x20}, {0x04, 0x3F, 0x44, 0x40, 0x20},
    {0x3C, 0x40, 0x40, 0x20, 0x7C}, {0x1C, 0x20, 0x40, 0x20, 0x1C},
    {0x3C, 0x40, 0x30, 0x40, 0x3C}, {0x44, 0x28, 0x10, 0x28, 0x44},
    {0x0C, 0x50, 0x50, 0x50, 0x3C}, {0x44, 0x64, 0x54, 0x4C, 0x44},
};
static_assert(sizeof(kFont) / sizeof(kFont[0]) == sizeof(kGlyphs) - 1, "fonte incompleta");

void pixel(int x, int y, bool on = true) {
  if (x < 0 || x >= kW || y < 0 || y >= kH) return;
  uint8_t& b = gFb[(y / 8) * kW + x];
  if (on) b |= 1u << (y % 8); else b &= ~(1u << (y % 8));
}

const uint8_t* glyph(char ch) {
  const char* g = ch ? strchr(kGlyphs, ch) : nullptr;
  return kFont[g ? static_cast<int>(g - kGlyphs) : 0];
}

// `inverse`: letra apagada (sobre uma faixa acesa). `scale` 1 ou 2.
void text(int x, int y, const char* s, bool inverse = false, int scale = 1) {
  for (; *s; ++s, x += 6 * scale) {
    const uint8_t* g = glyph(*s);
    for (int c = 0; c < 5; ++c)
      for (int r = 0; r < 7; ++r)
        if (g[c] & (1u << r))
          for (int dy = 0; dy < scale; ++dy)
            for (int dx = 0; dx < scale; ++dx) pixel(x + c * scale + dx, y + r * scale + dy, !inverse);
  }
}

// Faixa acesa com o texto apagado por cima (marcas como "BYPASS").
void tag(int x, int y, const char* s) {
  const int w = static_cast<int>(strlen(s)) * 6 + 1;
  for (int yy = y - 1; yy < y + 8; ++yy)
    for (int xx = x - 1; xx < x + w; ++xx) pixel(xx, yy);
  text(x, y, s, true);
}

int textRight(const char* s) { return kW - static_cast<int>(strlen(s)) * 6; }

// Círculo (cheio se apertado) com raio r.
void dot(int cx, int cy, int r, bool filled) {
  for (int y = -r; y <= r; ++y)
    for (int x = -r; x <= r; ++x) {
      const int d = x * x + y * y;
      if (filled ? d <= r * r : (d <= r * r && d > (r - 1) * (r - 1))) pixel(cx + x, cy + y);
    }
}

void rect(int x0, int y0, int x1, int y1, bool filled) {
  for (int y = y0; y <= y1; ++y)
    for (int x = x0; x <= x1; ++x)
      if (filled || y == y0 || y == y1 || x == x0 || x == x1) pixel(x, y);
}

// ------------------------------------------------------------- I2C ----

bool command(uint8_t c) {
  Wire.beginTransmission(kAddr);
  Wire.write(0x00);
  Wire.write(c);
  return Wire.endTransmission() == 0;
}

bool commands(const uint8_t* c, size_t n) {
  for (size_t i = 0; i < n; ++i)
    if (!command(c[i])) return false;
  return true;
}

bool flush() {
  const uint8_t setup[] = {0x21, 0, kW - 1, 0x22, 0, kH / 8 - 1};
  if (!commands(setup, sizeof(setup))) return false;
  for (size_t i = 0; i < sizeof(gFb); i += 32) {
    Wire.beginTransmission(kAddr);
    Wire.write(0x40);
    Wire.write(gFb + i, 32);
    if (Wire.endTransmission() != 0) return false;
  }
  return true;
}

constexpr uint8_t kOledInit[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D,
                                 0x14, 0x20, 0x00, 0xA1, 0xC8, 0xDA, 0x12, 0xD9, 0xF1,
                                 0xDB, 0x40, 0xA4, 0xA6, 0x2E, 0xAF};

void i2cStart() {
  Wire.begin(pins::kOledSda, pins::kOledScl, kOledI2cHz);
  Wire.setTimeOut(kOledI2cTimeoutMs);
}

// ---------------------------------------------------------- telas ----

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

// Versão arcade stick: alavanca + 8 botões Vewlix (mesma ordem do Hit Box:
// em cima B3 B4 R1 L1, embaixo B1 B2 R2 L2) e os auxiliares no canto.
constexpr Spot kStickButtons[] = {
    {btn::B3, 50, 47}, {btn::B4, 62, 44}, {btn::R1, 74, 44}, {btn::L1, 86, 45},
    {btn::B1, 48, 59}, {btn::B2, 60, 56}, {btn::R2, 72, 56}, {btn::L2, 84, 57},
    {btn::S1, 106, 44}, {btn::S2, 116, 44}, {btn::A1, 111, 52}, {btn::L3, 106, 60},
    {btn::R3, 116, 60},
};

struct Snapshot {
  OledGame game;
  bool menu = false;
  MenuView view{};
};

portMUX_TYPE gOledMux = portMUX_INITIALIZER_UNLOCKED;
Snapshot gOledShared;
volatile bool gOledDirty = true;
bool gOledPresent = false;
TaskHandle_t gOledTask = nullptr;
volatile uint8_t gOledContrast = 0x8F;
volatile bool gOledAsleep = false;
volatile uint8_t gOledShift = 0;
char gOledWeb[24] = "";    // nome da rede no modo configuração
char gOledWebPw[24] = "";  // senha mostrada (vazia = não mostra)
// Aviso ampliado
char gOledFlashTitle[12] = "", gOledFlashValue[12] = "";
volatile uint32_t gOledFlashUs = 0;
volatile bool gOledFlashOn = false;
// "Segure Start 2 s"
char gOledConfirmWhat[22] = "";
volatile uint32_t gOledHoldLeftMs = 0, gOledWindowLeftMs = 0;
volatile bool gOledConfirmOn = false;
volatile bool gOledMenuOpenFlag = false;  // com o menu aberto a tela não apaga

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

void drawCentered2x(int y, const char* s) {
  const int w = static_cast<int>(strlen(s)) * 12;
  text((kW - w) / 2, y, s, false, 2);
}

void drawFlash() {
  memset(gFb, 0, sizeof(gFb));
  rect(0, 0, kW - 1, kH - 1, false);
  drawCentered2x(12, gOledFlashTitle);
  drawCentered2x(36, gOledFlashValue);
}

void drawConfirm(uint32_t holdLeftMs, uint32_t windowLeftMs) {
  memset(gFb, 0, sizeof(gFb));
  text(0, 0, "CONFIRMAR NO CONTROLE");
  text(0, 12, gOledConfirmWhat);
  tag(1, 25, "SEGURE START 2 S");
  rect(0, 38, kW - 1, 46, false);
  const uint32_t done = holdLeftMs >= 2000 ? 0 : 2000 - holdLeftMs;
  const int fill = static_cast<int>(done * (kW - 4) / 2000);
  if (fill > 0) rect(2, 40, 2 + fill - 1, 44, true);
  char line[24];
  snprintf(line, sizeof(line), "PRAZO %lu S", static_cast<unsigned long>((windowLeftMs + 999) / 1000));
  text(0, 54, line);
}

// Cabeçalho das telas de jogo (3 linhas de texto, até y = 27).
void drawHeader(const OledGame& g, int ox) {
  char line[24];
  snprintf(line, sizeof(line), "%s  P%u", modeName(g.mode), g.active + 1u);
  text(ox, 0, line);
  if (g.bypass) {
    tag(textRight("BYPASS") - 1, 0, "BYPASS");
  } else if (g.noUsb) {
    tag(textRight("SEM USB") - 1, 0, "SEM USB");
  }
  snprintf(line, sizeof(line), "SOCD %s", socdName(g.socd));
  text(ox, 10, line);
  if (g.lock) text(textRight("TRAVA") - 1, 10, "TRAVA");
  if (g.warning && g.warning[0]) {
    tag(ox + 1, 20, g.warning);
  } else {
    snprintf(line, sizeof(line), "%s%s", dpadName(g.dpad), g.fourWay ? "  4 DIR" : "");
    text(ox, 20, line);
  }
}

void drawLeverless(const OledGame& g, int ox) {
  for (const auto& sp : kSpots) dot(sp.x + ox, sp.y, 4, g.physical & sp.button);
}

void drawStick(const OledGame& g, int ox) {
  // Alavanca: base em (18, 51); a bola anda 7 px na direção apertada.
  const int cx = 18 + ox, cy = 51;
  dot(cx, cy, 11, false);
  int dx = 0, dy = 0;
  if (g.oriented & btn::LEFT) dx -= 7;
  if (g.oriented & btn::RIGHT) dx += 7;
  if (g.oriented & btn::UP) dy -= 7;
  if (g.oriented & btn::DOWN) dy += 7;
  dot(cx + dx, cy + dy, 4, true);
  for (const auto& sp : kStickButtons) dot(sp.x + ox, sp.y, 4, g.oriented & sp.button);
}

void drawHistory(const OledGame& g, int ox) {
  // Abaixo do cabeçalho: a sequência compacta e as últimas entradas.
  for (uint8_t i = 0; i < kOledHistoryLines; ++i) text(ox, 30 + i * 9, g.history[i]);
  for (int x = 0; x < kW; x += 2) pixel(x, 28);
}

void drawGame(const OledGame& g, int ox) {
  memset(gFb, 0, sizeof(gFb));
  drawHeader(g, ox);
  switch (g.layout) {
    case OledLayout::Stick:
      drawStick(g, ox);
      break;
    case OledLayout::History:
      drawHistory(g, ox);
      break;
    case OledLayout::Leverless:
      drawLeverless(g, ox);
      break;
  }
}

void drawWeb(uint32_t physical) {
  memset(gFb, 0, sizeof(gFb));
  char line[32];
  text(0, 0, "CONFIG WIFI");
  text(0, 10, gOledWeb);
  if (gOledWebPw[0]) {
    snprintf(line, sizeof(line), "SENHA %s", gOledWebPw);
    text(0, 20, line);
  }
  text(0, 30, "192.168.4.1");
  for (const auto& sp : kSpots) dot(sp.x, sp.y, 4, physical & sp.button);
}

// ---------------------------------------------------------- tarefa ----

// Estado do painel do lado da tarefa.
struct Panel {
  bool ok = true;
  uint8_t errors = 0;
  uint32_t retryMs = kOledRetryMinMs;
  uint32_t nextRetryMs = 0;
  uint8_t contrast = 0;
  bool contrastSent = false;
  bool off = false;
};

void panelError(Panel& p, uint32_t nowMs) {
  if (++p.errors < kOledMaxErrors) return;
  p.ok = false;
  p.nextRetryMs = nowMs + p.retryMs;
}

// Reinicia o barramento e o display. true se voltou.
bool panelRecover(Panel& p, uint32_t nowMs) {
  Wire.end();
  i2cStart();
  if (commands(kOledInit, sizeof(kOledInit))) {
    p.ok = true;
    p.errors = 0;
    p.retryMs = kOledRetryMinMs;
    p.contrastSent = false;
    p.off = false;
    gOledDirty = true;
    return true;
  }
  p.nextRetryMs = nowMs + p.retryMs;
  p.retryMs = p.retryMs * 2 > kOledRetryMaxMs ? kOledRetryMaxMs : p.retryMs * 2;
  return false;
}

void task(void*) {
  Panel p;
  bool flashWasOn = false;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(16));  // ~60 quadros/s no máximo
    const uint32_t nowMs = static_cast<uint32_t>(esp_timer_get_time() / 1000);
    if (!p.ok) {
      if (static_cast<int32_t>(nowMs - p.nextRetryMs) < 0 || !panelRecover(p, nowMs)) continue;
    }
    const uint8_t contrast = gOledContrast;
    if (!p.contrastSent || contrast != p.contrast) {
      const uint8_t c[] = {0x81, contrast};
      if (!commands(c, sizeof(c))) {
        panelError(p, nowMs);
        continue;
      }
      p.contrast = contrast;
      p.contrastSent = true;
    }
    const bool asleep = gOledAsleep && !gOledConfirmOn && !gOledMenuOpenFlag;
    if (asleep != p.off) {
      if (!command(asleep ? 0xAE : 0xAF)) {
        panelError(p, nowMs);
        continue;
      }
      p.off = asleep;
      if (!asleep) gOledDirty = true;
    }
    if (asleep) continue;

    const bool flashOn =
        gOledFlashOn && static_cast<uint32_t>(esp_timer_get_time()) - gOledFlashUs < kOledFlashUs;
    if (flashOn != flashWasOn) gOledDirty = true;
    flashWasOn = flashOn;
    if (!flashOn) gOledFlashOn = false;
    if (!gOledDirty) continue;
    gOledDirty = false;

    portENTER_CRITICAL(&gOledMux);
    const Snapshot s = gOledShared;
    portEXIT_CRITICAL(&gOledMux);
    if (gOledConfirmOn) {
      drawConfirm(gOledHoldLeftMs, gOledWindowLeftMs);
    } else if (s.menu) {
      drawMenu(s.view);
    } else if (gOledWeb[0]) {
      drawWeb(s.game.physical);
    } else if (flashOn) {
      drawFlash();
    } else {
      drawGame(s.game, gOledShift);
    }
    if (flush()) {
      p.errors = 0;
    } else {
      gOledDirty = true;
      panelError(p, nowMs);
    }
  }
}

bool sameGame(const OledGame& a, const OledGame& b) {
  if (a.mode != b.mode || a.active != b.active || a.lock != b.lock || a.socd != b.socd ||
      a.dpad != b.dpad || a.fourWay != b.fourWay || a.bypass != b.bypass ||
      a.layout != b.layout || a.warning != b.warning || a.noUsb != b.noUsb || a.physical != b.physical ||
      a.oriented != b.oriented)
    return false;
  for (uint8_t i = 0; i < kOledHistoryLines; ++i)
    if (strcmp(a.history[i], b.history[i]) != 0) return false;
  return true;
}

}  // namespace

bool oledBegin(uint8_t contrast) {
  if (pins::kOledSda < 0 || pins::kOledScl < 0) return false;
  i2cStart();
  Wire.beginTransmission(kAddr);
  if (Wire.endTransmission() != 0) {
    Wire.end();
    return false;  // sem display
  }
  if (!commands(kOledInit, sizeof(kOledInit))) {
    Wire.end();
    return false;
  }
  gOledContrast = contrast;
  gOledPresent = true;
  xTaskCreatePinnedToCore(task, "oled", 4096, nullptr, 1, &gOledTask, 0);
  return true;
}

bool oledPresent() { return gOledPresent; }

void oledSetContrast(uint8_t contrast) { gOledContrast = contrast; }

void oledSetSleep(bool asleep, uint8_t shift) {
  if (!gOledPresent) return;
  if (shift != gOledShift) gOledDirty = true;
  gOledShift = shift;
  gOledAsleep = asleep;
}

void oledSetWebInfo(const char* ssid, const char* password) {
  size_t i = 0;
  for (; ssid[i] && i + 1 < sizeof(gOledWeb); ++i)
    gOledWeb[i] = (ssid[i] >= 'a' && ssid[i] <= 'z') ? ssid[i] - 'a' + 'A' : ssid[i];
  gOledWeb[i] = 0;
  if (password) {
    // Senha com letra que a fonte não tem (escolhida na página): não mostra
    // nada errado: quem escolheu sabe qual é.
    bool drawable = strlen(password) < sizeof(gOledWebPw);
    for (const char* c = password; drawable && *c; ++c) drawable = strchr(kGlyphs, *c) != nullptr;
    strncpy(gOledWebPw, drawable ? password : "(A ESCOLHIDA)", sizeof(gOledWebPw) - 1);
    gOledWebPw[sizeof(gOledWebPw) - 1] = 0;
  }
  gOledDirty = true;
}

void oledFlash(const char* title, const char* value) {
  if (!gOledPresent) return;
  portENTER_CRITICAL(&gOledMux);
  strncpy(gOledFlashTitle, title, sizeof(gOledFlashTitle) - 1);
  gOledFlashTitle[sizeof(gOledFlashTitle) - 1] = 0;
  strncpy(gOledFlashValue, value, sizeof(gOledFlashValue) - 1);
  gOledFlashValue[sizeof(gOledFlashValue) - 1] = 0;
  gOledFlashUs = static_cast<uint32_t>(esp_timer_get_time());
  gOledFlashOn = true;
  portEXIT_CRITICAL(&gOledMux);
  gOledDirty = true;
}

void oledConfirm(const char* what, uint32_t holdLeftMs, uint32_t windowLeftMs) {
  if (!gOledPresent) return;
  if (what == nullptr) {
    if (gOledConfirmOn) gOledDirty = true;
    gOledConfirmOn = false;
    return;
  }
  // Redesenha só quando a barra ou o prazo andam de verdade (~10 vezes/s).
  const uint32_t holdStep = holdLeftMs / 100, windowStep = windowLeftMs / 1000;
  if (gOledConfirmOn && holdStep == gOledHoldLeftMs / 100 && windowStep == gOledWindowLeftMs / 1000)
    return;
  portENTER_CRITICAL(&gOledMux);
  strncpy(gOledConfirmWhat, what, sizeof(gOledConfirmWhat) - 1);
  gOledConfirmWhat[sizeof(gOledConfirmWhat) - 1] = 0;
  portEXIT_CRITICAL(&gOledMux);
  gOledHoldLeftMs = holdLeftMs;
  gOledWindowLeftMs = windowLeftMs;
  gOledConfirmOn = true;
  gOledDirty = true;
}

void oledShowMenu(const MenuView& v) {
  if (!gOledPresent) return;
  portENTER_CRITICAL(&gOledMux);
  gOledShared.menu = true;
  gOledShared.view = v;
  portEXIT_CRITICAL(&gOledMux);
  gOledMenuOpenFlag = true;
  gOledDirty = true;
}

void oledHideMenu() {
  if (!gOledPresent) return;
  portENTER_CRITICAL(&gOledMux);
  gOledShared.menu = false;
  portEXIT_CRITICAL(&gOledMux);
  gOledMenuOpenFlag = false;
  gOledDirty = true;
}

void oledUpdate(const OledGame& g) {
  if (!gOledPresent) return;
  static OledGame last;
  static bool first = true;
  if (!first && sameGame(g, last)) return;
  first = false;
  last = g;
  portENTER_CRITICAL(&gOledMux);
  gOledShared.game = g;
  portEXIT_CRITICAL(&gOledMux);
  gOledDirty = true;
}

uint16_t oledStackFree() {
  if (gOledTask == nullptr) return 0;
  const UBaseType_t w = uxTaskGetStackHighWaterMark(gOledTask);
  return static_cast<uint16_t>(w > 0xFFFF ? 0xFFFF : w);
}
