// Leverless arcade controller — ESP32-S3-DevKitC-1, USB HID com fio.
// Versão para a Arduino IDE (2.x). ARQUIVO GERADO por arduino/gerar_sketch.py
// a partir de firmware/src/main.cpp: edite lá e gere de novo.
//
// Configuração na Arduino IDE:
//   - Gerenciador de placas: "esp32" da Espressif Systems, versão 3.x ou mais nova
//   - Placa: "ESP32S3 Dev Module"
//   - USB Mode: "USB-OTG (TinyUSB)"        <- obrigatório para virar controle
//   - USB CDC On Boot: "Disabled"
//   - Upload Mode: "UART0 / Hardware CDC"
//   - Porta: a da entrada USB-C marcada "UART" (ou "COM") da DevKit
// Depois de gravar, ligue o PC na entrada USB-C marcada "USB": é por ela que
// o controle aparece. O log sai pela "UART" a 115200.
//
// Pinos, combos de boot e modos SOCD: ver docs/pinout.md e README.md.

// Leverless arcade controller — ESP32-S3, USB HID com fio.
//
// Fluxo por varredura: GPIO cru -> debounce -> limpeza SOCD -> relatório HID.
// A lógica fica em lib/core (testada no PC com `pio test -e native`);
// aqui só fica o que depende do hardware.

#include <Arduino.h>
#include <Preferences.h>

#include "USB.h"
#include "USBHIDGamepad.h"
#include "buttons.h"
#include "config.h"
#include "debounce.h"
#include "pins.h"
#include "report.h"
#include "soc/gpio_reg.h"
#include "socd.h"

static_assert(HAT_CENTER == hat::CENTER && HAT_UP == hat::UP &&
                  HAT_UP_RIGHT == hat::UP_RIGHT && HAT_RIGHT == hat::RIGHT &&
                  HAT_DOWN_RIGHT == hat::DOWN_RIGHT && HAT_DOWN == hat::DOWN &&
                  HAT_DOWN_LEFT == hat::DOWN_LEFT && HAT_LEFT == hat::LEFT &&
                  HAT_UP_LEFT == hat::UP_LEFT,
              "valores de hat diferentes do USBHIDGamepad");

namespace {

constexpr uint32_t kDebounceUs = 3000;  // 0 desliga o debounce
constexpr const char* kPrefsNamespace = "leverless";

USBHIDGamepad gamepad;
Debouncer debouncer(kDebounceUs);
SocdCleaner socd;
Config config;
GamepadReport lastSent;
bool hasSent = false;

constexpr uint32_t buildGpioMask() {
  uint32_t m = 0;
  for (const auto& p : pins::kMap) m |= 1u << p.gpio;
  return m;
}
constexpr uint32_t kGpioMask = buildGpioMask();
static_assert([] {
  for (const auto& p : pins::kMap)
    if (p.gpio >= 32) return false;
  return true;
}(), "todos os botões precisam estar em GPIO 0-31 (leitura única de GPIO_IN_REG)");

// Uma leitura de registrador para todos os botões (ativos em nível baixo).
inline uint32_t readRaw() {
  const uint32_t pressedPins = ~REG_READ(GPIO_IN_REG) & kGpioMask;
  uint32_t buttons = 0;
  for (const auto& p : pins::kMap) {
    if (pressedPins & (1u << p.gpio)) buttons |= p.button;
  }
  return buttons;
}

void loadConfig() {
  Preferences prefs;
  prefs.begin(kPrefsNamespace, /*readOnly=*/true);
  Config stored;
  stored.socd = static_cast<SocdMode>(
      prefs.getUChar("socd", static_cast<uint8_t>(stored.socd)));
  stored.dpad = static_cast<DpadMode>(
      prefs.getUChar("dpad", static_cast<uint8_t>(stored.dpad)));
  prefs.end();
  if (isValid(stored)) config = stored;
}

void saveConfig() {
  Preferences prefs;
  prefs.begin(kPrefsNamespace, /*readOnly=*/false);
  prefs.putUChar("socd", static_cast<uint8_t>(config.socd));
  prefs.putUChar("dpad", static_cast<uint8_t>(config.dpad));
  prefs.end();
}

}  // namespace

void setup() {
  Serial.begin(115200);  // log pela porta "UART"

  for (const auto& p : pins::kMap) pinMode(p.gpio, INPUT_PULLUP);
  delay(5);  // pull-ups estabilizarem antes de ler os combos de boot

  loadConfig();
  if (applyBootCombo(readRaw(), config)) saveConfig();
  socd.setMode(config.socd);
  Serial.printf("leverless: socd=%u dpad=%u\n",
                static_cast<unsigned>(config.socd),
                static_cast<unsigned>(config.dpad));

  USB.manufacturerName("DIY");
  USB.productName("Leverless ESP32-S3");
  gamepad.begin();
  USB.begin();
}

void loop() {
  const uint32_t stable = debouncer.update(readRaw(), micros());
  const GamepadReport report = buildReport(socd.apply(stable), config.dpad);

  // Só envia quando algo muda; se o envio falhar (USB ainda não pronto),
  // tenta de novo na próxima volta.
  if (!hasSent || report != lastSent) {
    if (gamepad.send(report.x, report.y, report.z, report.rz, report.rx,
                     report.ry, report.hat, report.buttons)) {
      lastSent = report;
      hasSent = true;
    }
  }
}
