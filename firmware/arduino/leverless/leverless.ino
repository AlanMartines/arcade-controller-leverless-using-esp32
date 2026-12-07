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

#include <Arduino.h>

#include "esp32-hal-tinyusb.h"

// Protótipos explícitos: sem eles o pré-processador do .ino insere os de
// setup()/loop() e dos callbacks da TinyUSB dentro de um namespace anônimo.
void setup();
void loop();
uint8_t const* tud_hid_descriptor_report_cb(uint8_t instance);
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type,
                               uint8_t* buffer, uint16_t reqlen);
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type,
                           uint8_t const* buffer, uint16_t bufsize);

// Leverless arcade controller — ESP32-S3, USB HID com fio.
//
// Fluxo por varredura: GPIO cru -> debounce -> limpeza SOCD -> relatório HID.
// A lógica fica em lib/core (testada no PC com `pio test -e native`);
// aqui só fica o que depende do hardware.
//
// Só APIs nativas do ESP-IDF e da TinyUSB que já vêm no núcleo Arduino:
// nada de biblioteca extra nem das classes USBHIDGamepad/Preferences.
//   - USB:   TinyUSB direto (descritor HID próprio + tud_hid_report)
//   - NVS:   nvs_open / nvs_get_u8 / nvs_set_u8
//   - GPIO:  gpio_config + leitura única de GPIO_IN_REG
//   - tempo: esp_timer_get_time
// Log pela classe Serial (porta "UART", 115200).

#include <Arduino.h>

#include "buttons.h"
#include "config.h"
#include "debounce.h"
#include "driver/gpio.h"
#include "esp32-hal-tinyusb.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "pins.h"
#include "report.h"
#include "soc/gpio_reg.h"
#include "socd.h"

static_assert(GAMEPAD_HAT_CENTERED == hat::CENTER && GAMEPAD_HAT_UP == hat::UP &&
                  GAMEPAD_HAT_UP_RIGHT == hat::UP_RIGHT &&
                  GAMEPAD_HAT_RIGHT == hat::RIGHT &&
                  GAMEPAD_HAT_DOWN_RIGHT == hat::DOWN_RIGHT &&
                  GAMEPAD_HAT_DOWN == hat::DOWN &&
                  GAMEPAD_HAT_DOWN_LEFT == hat::DOWN_LEFT &&
                  GAMEPAD_HAT_LEFT == hat::LEFT && GAMEPAD_HAT_UP_LEFT == hat::UP_LEFT,
              "valores de hat diferentes da TinyUSB");
static_assert(sizeof(hid_gamepad_report_t) == 11, "relatório HID de gamepad inesperado");

namespace {

constexpr uint32_t kDebounceUs = 3000;  // 0 desliga o debounce
constexpr const char* kNvsNamespace = "leverless";

Debouncer debouncer(kDebounceUs);
SocdCleaner socd;
Config config;
GamepadReport lastSent;
bool hasSent = false;

// ---------------------------------------------------------------- GPIO ----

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

void initGpio() {
  gpio_config_t io = {};
  io.pin_bit_mask = kGpioMask;
  io.mode = GPIO_MODE_INPUT;
  io.pull_up_en = GPIO_PULLUP_ENABLE;
  io.pull_down_en = GPIO_PULLDOWN_DISABLE;
  io.intr_type = GPIO_INTR_DISABLE;
  ESP_ERROR_CHECK(gpio_config(&io));
}

// Uma leitura de registrador para todos os botões (ativos em nível baixo).
inline uint32_t readRaw() {
  const uint32_t pressedPins = ~REG_READ(GPIO_IN_REG) & kGpioMask;
  uint32_t buttons = 0;
  for (const auto& p : pins::kMap) {
    if (pressedPins & (1u << p.gpio)) buttons |= p.button;
  }
  return buttons;
}

// ----------------------------------------------------------------- NVS ----

void loadConfig() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READONLY, &h) != ESP_OK) return;  // 1º boot
  Config stored;
  uint8_t v;
  if (nvs_get_u8(h, "socd", &v) == ESP_OK) stored.socd = static_cast<SocdMode>(v);
  if (nvs_get_u8(h, "dpad", &v) == ESP_OK) stored.dpad = static_cast<DpadMode>(v);
  nvs_close(h);
  if (isValid(stored)) config = stored;
}

void saveConfig() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return;
  nvs_set_u8(h, "socd", static_cast<uint8_t>(config.socd));
  nvs_set_u8(h, "dpad", static_cast<uint8_t>(config.dpad));
  nvs_commit(h);
  nvs_close(h);
}

// ------------------------------------------------------------ USB HID ----

// Um único relatório, sem report ID: | X | Y | Z | Rz | Rx | Ry | hat | 32 botões |
const uint8_t kHidReportDesc[] = {TUD_HID_REPORT_DESC_GAMEPAD()};

// Chamada pela pilha USB do núcleo ao montar o descritor de configuração.
uint16_t loadHidInterface(uint8_t* dst, uint8_t* itf) {
  const uint8_t str = tinyusb_add_string_descriptor("Leverless HID");
  const uint8_t epIn = tinyusb_get_free_in_endpoint();
  TU_VERIFY(epIn != 0);
  const uint8_t desc[TUD_HID_DESC_LEN] = {
      // interface, string, protocolo, tamanho do descritor, EP IN, tamanho, intervalo (1 ms)
      TUD_HID_DESCRIPTOR(*itf, str, HID_ITF_PROTOCOL_NONE, sizeof(kHidReportDesc),
                         static_cast<uint8_t>(0x80 | epIn), 16, 1)};
  *itf += 1;
  memcpy(dst, desc, sizeof(desc));
  return sizeof(desc);
}

void initUsb() {
  tinyusb_enable_interface(USB_INTERFACE_HID, TUD_HID_DESC_LEN, loadHidInterface);
  // Número de série = MAC, como o ESPUSB do núcleo: dá para ligar dois
  // controles no mesmo PC sem o Windows confundir os dois.
  static char serial[13];
  uint8_t mac[6];
  esp_efuse_mac_get_default(mac);
  snprintf(serial, sizeof(serial), "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2],
           mac[3], mac[4], mac[5]);
  tinyusb_device_config_t cfg = {};
  cfg.vid = USB_VID;  // da variante da placa (0x303A, Espressif)
  cfg.pid = USB_PID;
  cfg.product_name = "Leverless ESP32-S3";
  cfg.manufacturer_name = "DIY";
  cfg.serial_number = serial;
  cfg.fw_version = 0x0100;
  cfg.usb_version = 0x0200;
  cfg.usb_class = TUSB_CLASS_MISC;
  cfg.usb_subclass = MISC_SUBCLASS_COMMON;
  cfg.usb_protocol = MISC_PROTOCOL_IAD;
  cfg.usb_attributes = TUSB_DESC_CONFIG_ATT_SELF_POWERED;
  cfg.usb_power_ma = 500;
  cfg.webusb_enabled = false;
  cfg.webusb_url = "";
  ESP_ERROR_CHECK(tinyusb_init(&cfg));
}

bool sendReport(const GamepadReport& r) {
  if (!tud_hid_ready()) return false;  // não montado ou envio anterior pendente
  hid_gamepad_report_t hid = {};
  hid.x = r.x;
  hid.y = r.y;
  hid.z = r.z;
  hid.rz = r.rz;
  hid.rx = r.rx;
  hid.ry = r.ry;
  hid.hat = r.hat;
  hid.buttons = r.buttons;
  return tud_hid_report(0, &hid, sizeof(hid));
}

}  // namespace

// Callbacks obrigatórios da classe HID da TinyUSB.
uint8_t const* tud_hid_descriptor_report_cb(uint8_t) { return kHidReportDesc; }

uint16_t tud_hid_get_report_cb(uint8_t, uint8_t, hid_report_type_t, uint8_t*, uint16_t) {
  return 0;  // sem GET_REPORT: o host lê pelo endpoint IN
}

void tud_hid_set_report_cb(uint8_t, uint8_t, hid_report_type_t, uint8_t const*, uint16_t) {}

void setup() {
  Serial.begin(115200);  // log pela porta "UART"

  initGpio();
  esp_rom_delay_us(5000);  // pull-ups estabilizarem antes de ler os combos de boot

  loadConfig();
  if (applyBootCombo(readRaw(), config)) saveConfig();
  socd.setMode(config.socd);
  Serial.printf("leverless: socd=%u dpad=%u\n", static_cast<unsigned>(config.socd),
                static_cast<unsigned>(config.dpad));

  initUsb();
}

void loop() {
  const uint32_t now = static_cast<uint32_t>(esp_timer_get_time());
  const uint32_t stable = debouncer.update(readRaw(), now);
  const GamepadReport report = buildReport(socd.apply(stable), config.dpad);

  // Só envia quando algo muda; se o envio falhar (USB ainda não pronto ou
  // ocupado), tenta de novo na próxima volta.
  if (!hasSent || report != lastSent) {
    if (sendReport(report)) {
      lastSent = report;
      hasSent = true;
    }
  }
}
