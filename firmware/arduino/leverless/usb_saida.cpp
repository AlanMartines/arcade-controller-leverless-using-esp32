// Só TinyUSB direto (a que vem no núcleo Arduino-ESP32): nada das classes
// USBHID/USBHIDGamepad. O XInput é um driver de classe próprio, registrado
// por usbd_app_driver_get_cb (símbolo fraco da TinyUSB), como no GP2040-CE.
// Os tud_*_cb que o núcleo já define com símbolo forte (montagem, suspensão)
// NÃO são redefinidos aqui: as transições são lidas com tud_mounted() e
// tud_suspended() a cada envio.
#include "usb_saida.h"

#include <Arduino.h>
#include <string.h>

#include "consoles.h"
#include "descritores.h"
#include "device/usbd_pvt.h"
#include "esp32-hal-tinyusb.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "keyboard.h"
#include "report.h"
#include "version.h"

static_assert(GAMEPAD_HAT_CENTERED == hat::CENTER && GAMEPAD_HAT_UP == hat::UP &&
                  GAMEPAD_HAT_UP_RIGHT == hat::UP_RIGHT &&
                  GAMEPAD_HAT_RIGHT == hat::RIGHT &&
                  GAMEPAD_HAT_DOWN_RIGHT == hat::DOWN_RIGHT &&
                  GAMEPAD_HAT_DOWN == hat::DOWN &&
                  GAMEPAD_HAT_DOWN_LEFT == hat::DOWN_LEFT &&
                  GAMEPAD_HAT_LEFT == hat::LEFT && GAMEPAD_HAT_UP_LEFT == hat::UP_LEFT,
              "valores de hat diferentes da TinyUSB");
static_assert(sizeof(hid_gamepad_report_t) == desc::kHidGamepadReportSize,
              "relatório HID de gamepad inesperado");

// ------------------------------------- descritores x TinyUSB x protocolo --
// include/descritores.h tem os bytes crus (lidos também pelo CI). Aqui o
// compilador confere que eles são exatamente o que as macros da TinyUSB e os
// tamanhos do protocolo 3 (feature.h) geram.
namespace {

#define FEATURE_BYTES(id, n)                                              \
  HID_REPORT_ID(id) HID_USAGE(id), HID_REPORT_COUNT(n),                   \
      HID_FEATURE(HID_DATA | HID_VARIABLE | HID_ABSOLUTE)

constexpr uint8_t kRefGamepad[] = {TUD_HID_REPORT_DESC_GAMEPAD(HID_REPORT_ID(feature::kIdGamepad))};
constexpr uint8_t kRefVendor[] = {
    HID_USAGE_PAGE_N(0xFF00, 2),
    HID_USAGE(0x01),
    HID_COLLECTION(HID_COLLECTION_APPLICATION),
    HID_LOGICAL_MIN(0x00),
    HID_LOGICAL_MAX_N(0xFF, 2),
    HID_REPORT_SIZE(8),
    FEATURE_BYTES(feature::kIdInfo, feature::kInfoSize),
    FEATURE_BYTES(feature::kIdProfile0 + 0, kProfileSize),
    FEATURE_BYTES(feature::kIdProfile0 + 1, kProfileSize),
    FEATURE_BYTES(feature::kIdProfile0 + 2, kProfileSize),
    FEATURE_BYTES(feature::kIdProfile0 + 3, kProfileSize),
    FEATURE_BYTES(feature::kIdCommand, feature::kCommandSize),
    FEATURE_BYTES(feature::kIdStats, feature::kStatsSize),
    HID_COLLECTION_END,
};
constexpr uint8_t kRefKeyboard[] = {TUD_HID_REPORT_DESC_KEYBOARD()};

static_assert(sizeof(kRefGamepad) == desc::kHidGamepadDescLen &&
                  desc::sameBytes(desc::kHidReportDesc, kRefGamepad, sizeof(kRefGamepad)),
              "descritores.h: gamepad diferente de TUD_HID_REPORT_DESC_GAMEPAD");
static_assert(sizeof(desc::kHidReportDesc) == sizeof(kRefGamepad) + sizeof(kRefVendor) &&
                  desc::sameBytes(desc::kHidReportDesc + sizeof(kRefGamepad), kRefVendor,
                                  sizeof(kRefVendor)),
              "descritores.h: relatórios de feature diferentes do protocolo (feature.h)");
static_assert(sizeof(desc::kKeyboardReportDesc) == sizeof(kRefKeyboard) &&
                  desc::sameBytes(desc::kKeyboardReportDesc, kRefKeyboard, sizeof(kRefKeyboard)),
              "descritores.h: teclado diferente de TUD_HID_REPORT_DESC_KEYBOARD");
static_assert(desc::kHidInfoSize == feature::kInfoSize && desc::kHidProfileSize == kProfileSize &&
                  desc::kHidCommandSize == feature::kCommandSize &&
                  desc::kHidStatsSize == feature::kStatsSize,
              "tamanhos de descritores.h diferentes de feature.h");
static_assert(desc::kSwitchInputSize == kSwitchReportSize, "relatório do Switch");
static_assert(desc::kKeyboardInputSize == kKeyboardReportSize, "relatório do teclado");
static_assert(feature::kIdCommand == 7 && feature::kIdStats == 8, "IDs do protocolo mudaram");
// CONFIG_TINYUSB_HID_BUFSIZE = 64, com o byte de ID.
static_assert(feature::kStatsSize < 64 && feature::kInfoSize < 64, "relatório não cabe no buffer");

InputMode gMode = InputMode::Hid;
bool gStarted = false;

uint16_t loadHidInterface(uint8_t* dst, uint8_t* itf) {
  const bool sw = gMode == InputMode::Switch;
  const bool kb = gMode == InputMode::Keyboard;
  const uint8_t str = tinyusb_add_string_descriptor(sw   ? "Leverless Switch"
                                                    : kb ? "Leverless Teclado"
                                                         : "Leverless HID");
  const uint8_t epIn = tinyusb_get_free_in_endpoint();
  TU_VERIFY(epIn != 0);
  if (sw) {
    const uint8_t epOut = tinyusb_get_free_out_endpoint();
    TU_VERIFY(epOut != 0);
    const uint8_t d[TUD_HID_INOUT_DESC_LEN] = {TUD_HID_INOUT_DESCRIPTOR(
        *itf, str, HID_ITF_PROTOCOL_NONE, sizeof(desc::kSwitchReportDesc), epOut,
        static_cast<uint8_t>(0x80 | epIn), 64, 1)};
    memcpy(dst, d, sizeof(d));
    *itf += 1;
    return sizeof(d);
  }
  // interface, string, protocolo (boot só no teclado), tamanho do descritor,
  // EP IN, tamanho, intervalo (1 ms)
  const uint8_t d[TUD_HID_DESC_LEN] = {TUD_HID_DESCRIPTOR(
      *itf, str,
      kb ? static_cast<uint8_t>(HID_ITF_PROTOCOL_KEYBOARD) : static_cast<uint8_t>(HID_ITF_PROTOCOL_NONE),
      kb ? sizeof(desc::kKeyboardReportDesc) : sizeof(desc::kHidReportDesc),
      static_cast<uint8_t>(0x80 | epIn), 16, 1)};
  memcpy(dst, d, sizeof(d));
  *itf += 1;
  return sizeof(d);
}

// ============================================================= XInput =====
// Interface de fabricante 0xFF/0x5D/0x01 do controle de Xbox 360. O Windows
// carrega o driver xusb22 por VID/PID (0x045E:0x028E, usado também pelo
// GP2040-CE só para compatibilidade); no Linux o xpad reconhece a classe.
constexpr uint16_t kXInputDescLen = 9 + 16 + 7 + 7;
constexpr size_t kXInputSubtypeOffset = 13;  // 5º byte do descritor de classe
uint8_t gXSubtype = 0x01;
uint8_t xEpIn = 0, xEpOut = 0;
CFG_TUSB_MEM_ALIGN uint8_t xInBuf[kXInputReportSize];
CFG_TUSB_MEM_ALIGN uint8_t xOutBuf[32];  // vibração/LED do host: ignorados

uint16_t loadXInputInterface(uint8_t* dst, uint8_t* itf) {
  const uint8_t in = tinyusb_get_free_in_endpoint();
  const uint8_t out = tinyusb_get_free_out_endpoint();
  TU_VERIFY(in != 0 && out != 0);
  const uint8_t epIn = static_cast<uint8_t>(0x80 | in);
  uint8_t d[kXInputDescLen] = {
      9, TUSB_DESC_INTERFACE, *itf, 0, 2, 0xFF, 0x5D, 0x01, 0,
      // descritor de classe do XInput (formato do controle original); o
      // 5º byte é o subtipo (0x01 gamepad, 0x03 arcade stick)
      0x10, 0x21, 0x10, 0x01, 0x01, 0x24, epIn, 0x14, 0x03, 0x00, 0x03, 0x13, out,
      0x00, 0x03, 0x00,
      7, TUSB_DESC_ENDPOINT, epIn, TUSB_XFER_INTERRUPT, 32, 0, 1,  // 1 ms
      7, TUSB_DESC_ENDPOINT, out, TUSB_XFER_INTERRUPT, 32, 0, 8,
  };
  d[kXInputSubtypeOffset] = gXSubtype;
  memcpy(dst, d, sizeof(d));
  *itf += 1;
  return sizeof(d);
}

void xInit() {}
bool xDeinit() { return true; }
void xReset(uint8_t) { xEpIn = xEpOut = 0; }

uint16_t xOpen(uint8_t rhport, tusb_desc_interface_t const* itf, uint16_t maxLen) {
  TU_VERIFY(itf->bInterfaceClass == 0xFF && itf->bInterfaceSubClass == 0x5D &&
                itf->bInterfaceProtocol == 0x01,
            0);
  uint16_t len = sizeof(tusb_desc_interface_t);
  const uint8_t* p = tu_desc_next(itf);
  uint8_t found = 0;
  while (found < itf->bNumEndpoints && len < maxLen) {
    if (tu_desc_type(p) == TUSB_DESC_ENDPOINT) {
      const auto* ep = reinterpret_cast<const tusb_desc_endpoint_t*>(p);
      TU_ASSERT(usbd_edpt_open(rhport, ep), 0);
      if (tu_edpt_dir(ep->bEndpointAddress) == TUSB_DIR_IN) {
        xEpIn = ep->bEndpointAddress;
      } else {
        xEpOut = ep->bEndpointAddress;
      }
      ++found;
    }
    len += tu_desc_len(p);
    p = tu_desc_next(p);
  }
  if (xEpOut) usbd_edpt_xfer(rhport, xEpOut, xOutBuf, sizeof(xOutBuf), false);
  return len;
}

bool xControl(uint8_t, uint8_t, tusb_control_request_t const*) {
  return false;  // nenhum pedido de controle próprio: STALL
}

bool xXfer(uint8_t rhport, uint8_t ep, xfer_result_t, uint32_t) {
  if (ep == xEpOut) usbd_edpt_xfer(rhport, xEpOut, xOutBuf, sizeof(xOutBuf), false);
  return true;
}

const usbd_class_driver_t kXInputDriver = {
    .name = "XINPUT",
    .init = xInit,
    .deinit = xDeinit,
    .reset = xReset,
    .open = xOpen,
    .control_xfer_cb = xControl,
    .xfer_cb = xXfer,
    .xfer_isr = nullptr,
    .sof = nullptr,
};

bool xinputSend(const uint8_t* data) {
  if (!tud_ready() || xEpIn == 0) return false;
  if (!usbd_edpt_claim(0, xEpIn)) return false;  // envio anterior pendente
  memcpy(xInBuf, data, kXInputReportSize);
  if (!usbd_edpt_xfer(0, xEpIn, xInBuf, kXInputReportSize, false)) {
    usbd_edpt_release(0, xEpIn);
    return false;
  }
  return true;
}

// ===================================================== configuração ======
portMUX_TYPE gCfgMux = portMUX_INITIALIZER_UNLOCKED;
feature::Endpoint gEp;

// ========================================================== latência ======
// Varredura -> conclusão da transferência IN (tud_hid_report_complete_cb).
// Limitação: a TinyUSB do núcleo chama essa callback na tarefa "usbd", não
// na interrupção (o gancho xfer_isr só existe para drivers de classe
// próprios; o HID é o da TinyUSB). A medida inclui o atraso até a tarefa
// usbd rodar (ela tem a maior prioridade, então é pequeno).
portMUX_TYPE gLatMux = portMUX_INITIALIZER_UNLOCKED;
Log2Histogram gLatPress, gLatRelease;
volatile bool gMeasuring = false;
volatile bool gLatPending = false;  // o relatório em voo leva uma mudança
volatile bool gLatIsPress = false;
volatile uint32_t gLatScanUs = 0;

// ====================================================== estado do envio ==
bool gWasMounted = false;
bool gHaveLast = false;  // false = reenviar mesmo sem mudança
GamepadReport gLastHid;
SwitchReport gLastSwitch;
XInputReport gLastX;
uint8_t gLastKb[kKeyboardReportSize] = {};
uint32_t gLastCleaned = 0;
bool gWakeAsked = false;

// Suspenso: pede ao host para acordar (se ele permitiu) quando o estado muda.
void wakeIfSuspended(bool changed) {
  if (!changed) return;
  if (!gWakeAsked) {
    tud_remote_wakeup();  // false se o host não habilitou: nada a fazer
    gWakeAsked = true;
  }
}

}  // namespace

// ---------------------------------------------------- símbolos da TinyUSB --

extern "C" usbd_class_driver_t const* usbd_app_driver_get_cb(uint8_t* count) {
  *count = gMode == InputMode::XInput ? 1 : 0;
  return &kXInputDriver;
}

uint8_t const* tud_hid_descriptor_report_cb(uint8_t) {
  switch (gMode) {
    case InputMode::Switch:
      return desc::kSwitchReportDesc;
    case InputMode::Keyboard:
      return desc::kKeyboardReportDesc;
    default:
      return desc::kHidReportDesc;
  }
}

uint16_t tud_hid_get_report_cb(uint8_t, uint8_t id, hid_report_type_t type, uint8_t* buf,
                               uint16_t len) {
  if (gMode != InputMode::Hid || type != HID_REPORT_TYPE_FEATURE) return 0;
  portENTER_CRITICAL(&gCfgMux);
  const uint16_t n = gEp.get(id, buf, len);
  portEXIT_CRITICAL(&gCfgMux);
  return n;
}

void tud_hid_set_report_cb(uint8_t, uint8_t id, hid_report_type_t type, uint8_t const* buf,
                           uint16_t len) {
  // No modo Switch chegam relatórios de saída do console e no Teclado os
  // LEDs (Caps Lock...): ignorados.
  if (gMode != InputMode::Hid || type != HID_REPORT_TYPE_FEATURE) return;
  portENTER_CRITICAL(&gCfgMux);
  gEp.set(id, buf, len);
  portEXIT_CRITICAL(&gCfgMux);
}

// O núcleo só define esta callback na biblioteca USBHID, que não é usada.
void tud_hid_report_complete_cb(uint8_t, uint8_t const*, uint16_t) {
  if (!gLatPending) return;
  gLatPending = false;
  if (!gMeasuring) return;
  const uint32_t dt = static_cast<uint32_t>(esp_timer_get_time()) - gLatScanUs;
  portENTER_CRITICAL(&gLatMux);
  (gLatIsPress ? gLatPress : gLatRelease).add(dt);
  portEXIT_CRITICAL(&gLatMux);
}

// ------------------------------------------------------------ interface ----

void usbBegin(const Config& c) {
  gMode = c.mode;
  gXSubtype = xinputSubtypeByte(static_cast<uint8_t>(c.xinputSubtype));
  tinyusb_device_config_t cfg = {};
  cfg.vid = kVidHid;
  cfg.pid = kPidHid;
  cfg.product_name = "Leverless ESP32-S3";
  cfg.manufacturer_name = "DIY";
  cfg.fw_version = (FW_VERSION_MAJOR << 8) | (FW_VERSION_MINOR << 4) | FW_VERSION_PATCH;
  cfg.usb_version = 0x0200;
  cfg.usb_class = 0;  // classe definida na interface
  cfg.usb_subclass = 0;
  cfg.usb_protocol = 0;
  // Remote wakeup implementado em usbSend (tud_remote_wakeup).
  cfg.usb_attributes = TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP;
  cfg.usb_power_ma = 500;
  cfg.webusb_enabled = false;
  cfg.webusb_url = "";

  // Número de série = MAC: dá para ligar dois controles no mesmo PC. No modo
  // Teclado ganha "K" no fim: mesmo VID/PID com outra interface, e o Windows
  // guarda o que já viu por VID/PID/série.
  static char serial[16];
  uint8_t mac[6];
  esp_efuse_mac_get_default(mac);
  snprintf(serial, sizeof(serial), "%02X%02X%02X%02X%02X%02X%s", mac[0], mac[1], mac[2],
           mac[3], mac[4], mac[5], c.mode == InputMode::Keyboard ? "K" : "");
  cfg.serial_number = serial;

  switch (c.mode) {
    case InputMode::Hid:
      tinyusb_enable_interface(USB_INTERFACE_HID, TUD_HID_DESC_LEN, loadHidInterface);
      break;
    case InputMode::Keyboard:
      cfg.product_name = "Leverless Teclado";
      tinyusb_enable_interface(USB_INTERFACE_HID, TUD_HID_DESC_LEN, loadHidInterface);
      break;
    case InputMode::Switch:
      cfg.vid = 0x0F0D;  // HORI: o Switch só aceita controles com fio que conhece
      cfg.pid = 0x0092;
      cfg.product_name = "Leverless Switch";
      cfg.fw_version = 0x0100;
      tinyusb_enable_interface(USB_INTERFACE_HID, TUD_HID_INOUT_DESC_LEN, loadHidInterface);
      break;
    case InputMode::XInput:
      cfg.vid = 0x045E;  // controle de Xbox 360: o Windows só usa o xusb22 com estes IDs
      cfg.pid = 0x028E;
      cfg.fw_version = 0x0114;
      cfg.usb_class = 0xFF;
      cfg.usb_subclass = 0xFF;
      cfg.usb_protocol = 0xFF;
      cfg.product_name = "Leverless XInput";
      tinyusb_enable_interface(USB_INTERFACE_CUSTOM, kXInputDescLen, loadXInputInterface);
      break;
  }
  ESP_ERROR_CHECK(tinyusb_init(&cfg));
  gStarted = true;
}

bool usbStarted() { return gStarted; }
bool usbMounted() { return gStarted && tud_mounted(); }
bool usbSuspended() { return gStarted && tud_suspended(); }

bool usbSend(uint32_t cleaned, const Config& cfg, uint32_t scanUs) {
  if (!gStarted) return false;
  // Nova montagem (cabo, reset do host, reenumeração): o host esqueceu o
  // estado; o próximo relatório sai mesmo sem mudança.
  const bool mounted = tud_mounted();
  if (mounted && !gWasMounted) gHaveLast = false;
  gWasMounted = mounted;
  if (!mounted) return false;
  const bool suspended = tud_suspended();
  if (!suspended) gWakeAsked = false;
  const DpadMode dpad = cfg.profile().dpad;

  switch (gMode) {
    case InputMode::Hid: {
      const GamepadReport r = buildReport(cleaned, dpad, cfg.hidLayout);
      const bool changed = !gHaveLast || r != gLastHid;
      if (suspended) {
        wakeIfSuspended(changed);
        return false;
      }
      if (!changed && !gMeasuring) return false;
      if (!tud_hid_ready()) return false;  // envio anterior pendente
      hid_gamepad_report_t hid = {};
      hid.x = r.x;
      hid.y = r.y;
      hid.z = r.z;
      hid.rz = r.rz;
      hid.rx = r.rx;
      hid.ry = r.ry;
      hid.hat = r.hat;
      hid.buttons = r.buttons;
      // Marca antes de enviar: a conclusão pode chegar antes de a chamada voltar.
      const bool measure = changed && gHaveLast && gMeasuring;
      if (measure) {
        gLatScanUs = scanUs;
        gLatIsPress = (cleaned & ~gLastCleaned) != 0;
        gLatPending = true;
      } else {
        gLatPending = false;
      }
      if (!tud_hid_report(feature::kIdGamepad, &hid, sizeof(hid))) {
        gLatPending = false;
        return false;
      }
      gLastHid = r;
      gLastCleaned = cleaned;
      gHaveLast = true;
      return true;
    }
    case InputMode::Switch: {
      const SwitchReport r = buildSwitchReport(cleaned, dpad);
      const bool changed = !gHaveLast || r != gLastSwitch;
      if (suspended) {
        wakeIfSuspended(changed);
        return false;
      }
      if (!changed || !tud_hid_ready()) return false;
      uint8_t buf[kSwitchReportSize];
      packSwitch(r, buf);
      if (!tud_hid_report(0, buf, sizeof(buf))) return false;
      gLastSwitch = r;
      gHaveLast = true;
      return true;
    }
    case InputMode::Keyboard: {
      uint8_t buf[kKeyboardReportSize];
      buildKeyboardReport(cleaned, buf);
      const bool changed = !gHaveLast || memcmp(buf, gLastKb, sizeof(buf)) != 0;
      if (suspended) {
        wakeIfSuspended(changed);
        return false;
      }
      if (!changed || !tud_hid_ready()) return false;
      if (!tud_hid_report(0, buf, sizeof(buf))) return false;
      memcpy(gLastKb, buf, sizeof(buf));
      gHaveLast = true;
      return true;
    }
    case InputMode::XInput: {
      const XInputReport r = buildXInputReport(cleaned, dpad);
      const bool changed = !gHaveLast || r != gLastX;
      if (suspended) {
        wakeIfSuspended(changed);
        return false;
      }
      if (!changed) return false;
      uint8_t buf[kXInputReportSize];
      packXInput(r, buf);
      if (!xinputSend(buf)) return false;
      gLastX = r;
      gHaveLast = true;
      return true;
    }
  }
  return false;
}

void usbDisconnectForRestart() {
  if (!gStarted) return;
  tud_disconnect();
  delay(100);
}

void usbEnterBootloader() {
  usbDisconnectForRestart();
  usb_persist_restart(RESTART_BOOTLOADER);
  esp_restart();  // só chega aqui se o pedido falhou
}

void usbPublishConfig(const Config& cfg) {
  portENTER_CRITICAL(&gCfgMux);
  gEp.publish(cfg);
  portEXIT_CRITICAL(&gCfgMux);
}

void usbSetFlags(uint8_t flags) {
  portENTER_CRITICAL(&gCfgMux);
  gEp.setFlags(flags);
  portEXIT_CRITICAL(&gCfgMux);
}

void usbSetStats(const feature::Stats& s) {
  portENTER_CRITICAL(&gCfgMux);
  gEp.setStats(s);
  portEXIT_CRITICAL(&gCfgMux);
}

void usbSetStatus(feature::Status s) {
  portENTER_CRITICAL(&gCfgMux);
  gEp.setStatus(s);
  portEXIT_CRITICAL(&gCfgMux);
}

feature::Command usbTakeCommand(Config& out) {
  portENTER_CRITICAL(&gCfgMux);
  const feature::Command c = gEp.take(out);
  portEXIT_CRITICAL(&gCfgMux);
  return c;
}

void usbSetMeasuring(bool on) {
  gMeasuring = on && gMode == InputMode::Hid;
  gLatPending = false;
}

bool usbMeasuring() { return gMeasuring; }

void usbLatency(HistSummary& press, HistSummary& release) {
  portENTER_CRITICAL(&gLatMux);
  press = gLatPress.summary();
  release = gLatRelease.summary();
  portEXIT_CRITICAL(&gLatMux);
}

void usbLatencyReset() {
  portENTER_CRITICAL(&gLatMux);
  gLatPress.reset();
  gLatRelease.reset();
  portEXIT_CRITICAL(&gLatMux);
}

uint16_t usbTaskStackFree() {
  static TaskHandle_t h = nullptr;
  if (!gStarted) return 0;
  if (h == nullptr) h = xTaskGetHandle("usbd");
  if (h == nullptr) return 0;
  const UBaseType_t w = uxTaskGetStackHighWaterMark(h);
  return static_cast<uint16_t>(w > 0xFFFF ? 0xFFFF : w);
}
