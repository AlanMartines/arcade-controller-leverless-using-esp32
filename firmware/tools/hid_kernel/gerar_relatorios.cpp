// Imprime (JSON) os relatórios que o firmware monta para cada botão, usando o
// próprio lib/core (report.cpp, consoles.cpp, keyboard.cpp). O teste do kernel
// (test_hid_kernel.py) injeta estes bytes num dispositivo uhid.
//
//   g++ -std=gnu++17 -I firmware/lib/core/src firmware/tools/hid_kernel/gerar_relatorios.cpp \
//       firmware/lib/core/src/*.cpp -o gerar_relatorios && ./gerar_relatorios
//
// O relatório do modo HID vai como a src/usb_saida.cpp o envia (hid_gamepad_report_t
// da TinyUSB: x y z rz rx ry hat botões[4], little-endian), sem o byte de ID.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "buttons.h"
#include "consoles.h"
#include "keyboard.h"
#include "report.h"

namespace {

struct Nome {
  const char* nome;
  uint32_t mascara;
};

const Nome kBotoes[] = {
    {"UP", btn::UP}, {"DOWN", btn::DOWN}, {"LEFT", btn::LEFT}, {"RIGHT", btn::RIGHT},
    {"B1", btn::B1}, {"B2", btn::B2},     {"B3", btn::B3},     {"B4", btn::B4},
    {"L1", btn::L1}, {"R1", btn::R1},     {"L2", btn::L2},     {"R2", btn::R2},
    {"S1", btn::S1}, {"S2", btn::S2},     {"L3", btn::L3},     {"R3", btn::R3},
    {"A1", btn::A1},
};

// Diagonais (já limpas pelo SOCD: nada de opostos juntos).
const Nome kDiagonais[] = {
    {"UP+RIGHT", btn::UP | btn::RIGHT},
    {"DOWN+RIGHT", btn::DOWN | btn::RIGHT},
    {"DOWN+LEFT", btn::DOWN | btn::LEFT},
    {"UP+LEFT", btn::UP | btn::LEFT},
};

bool gPrimeiro = true;

void item(const char* nome, uint32_t mascara, const uint8_t* b, size_t n) {
  printf("%s\n    {\"nome\": \"%s\", \"mascara\": %u, \"bytes\": \"", gPrimeiro ? "" : ",", nome,
         (unsigned)mascara);
  for (size_t i = 0; i < n; i++) printf("%02x", b[i]);
  printf("\"}");
  gPrimeiro = false;
}

void gamepad(uint32_t m, HidLayout layout, uint8_t out[11]) {
  const GamepadReport r = buildReport(m, DpadMode::Dpad, layout);
  const int8_t eixos[6] = {r.x, r.y, r.z, r.rz, r.rx, r.ry};
  memcpy(out, eixos, 6);
  out[6] = r.hat;
  for (int i = 0; i < 4; i++) out[7 + i] = (uint8_t)(r.buttons >> (8 * i));
}

template <typename F>
void secao(const char* nome, size_t n, F montar, bool comCapture) {
  printf("%s  \"%s\": [", strcmp(nome, "hid_dinput") == 0 ? "" : ",\n", nome);
  gPrimeiro = true;
  uint8_t buf[64];
  montar(0u, buf);
  item("NEUTRO", 0, buf, n);
  for (const Nome& b : kBotoes) {
    montar(b.mascara, buf);
    item(b.nome, b.mascara, buf, n);
  }
  for (const Nome& b : kDiagonais) {
    montar(b.mascara, buf);
    item(b.nome, b.mascara, buf, n);
  }
  if (comCapture) {
    montar(btn::CAPTURE, buf);
    item("CAPTURE", btn::CAPTURE, buf, n);
  }
  printf("\n  ]");
}

}  // namespace

int main() {
  printf("{\n");
  secao("hid_dinput", 11, [](uint32_t m, uint8_t* o) { gamepad(m, HidLayout::DInput, o); }, false);
  secao("hid_android", 11, [](uint32_t m, uint8_t* o) { gamepad(m, HidLayout::Android, o); }, false);
  secao("switch", kSwitchReportSize,
        [](uint32_t m, uint8_t* o) { packSwitch(buildSwitchReport(m, DpadMode::Dpad), o); }, true);
  secao("teclado", kKeyboardReportSize, [](uint32_t m, uint8_t* o) { buildKeyboardReport(m, o); },
        false);
  printf("\n}\n");
  return 0;
}
