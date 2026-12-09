// Só TinyUSB direto (a que vem no núcleo Arduino-ESP32): nada das classes
// USBHID/USBHIDGamepad. O XInput é um driver de classe próprio, registrado
// por usbd_app_driver_get_cb (símbolo fraco da TinyUSB), como no GP2040-CE.
#include "usb_saida.h"

#include <Arduino.h>
#include <string.h>

#include "consoles.h"
#include "device/usbd_pvt.h"
#include "esp32-hal-tinyusb.h"
#include "esp_mac.h"
#include "freertos/FreeRTOS.h"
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
static_assert(sizeof(hid_gamepad_report_t) == 11, "relatório HID de gamepad inesperado");

namespace {

InputMode gMode = InputMode::Hid;

// ================================================================ HID =====
// Relatório 1: gamepad | X | Y | Z | Rz | Rx | Ry | hat | 32 botões |
// Relatórios de característica (feature) numa coleção de fabricante 0xFF00,
// lidos e gravados pela página docs/configurar/ via WebHID:
//   2  info:    [protocolo=2][versão x3][modo][trava][perfil ativo][nº perfis][giro]
//               (protocolo 1, do firmware 2.0, não tinha o giro)
//   3..6 perfil 1..4: [socd][dpad][remap x17]
//   7  comando: 1 = aplicar e salvar, 2 = salvar e reiniciar,
//               3 = padrão de fábrica e reiniciar
constexpr uint8_t kIdGamepad = 1;
constexpr uint8_t kIdInfo = 2;
constexpr uint8_t kIdProfile0 = 3;
constexpr uint8_t kIdCommand = kIdProfile0 + kProfiles;
constexpr uint8_t kInfoSize = 9;
constexpr uint8_t kProtocol = 2;

#define FEATURE_BYTES(id, n)                                              \
  HID_REPORT_ID(id) HID_USAGE(id), HID_REPORT_COUNT(n),                   \
      HID_FEATURE(HID_DATA | HID_VARIABLE | HID_ABSOLUTE)

const uint8_t kHidReportDesc[] = {
    TUD_HID_REPORT_DESC_GAMEPAD(HID_REPORT_ID(kIdGamepad)),
    HID_USAGE_PAGE_N(0xFF00, 2),
    HID_USAGE(0x01),
    HID_COLLECTION(HID_COLLECTION_APPLICATION),
    HID_LOGICAL_MIN(0x00),
    HID_LOGICAL_MAX_N(0xFF, 2),
    HID_REPORT_SIZE(8),
    FEATURE_BYTES(kIdInfo, kInfoSize),
    FEATURE_BYTES(kIdProfile0 + 0, kProfileSize),
    FEATURE_BYTES(kIdProfile0 + 1, kProfileSize),
    FEATURE_BYTES(kIdProfile0 + 2, kProfileSize),
    FEATURE_BYTES(kIdProfile0 + 3, kProfileSize),
    FEATURE_BYTES(kIdCommand, 1),
    HID_COLLECTION_END,
};
static_assert(kIdCommand == 7, "IDs dos relatórios de configuração mudaram");

// ============================================================= Switch =====
// Descritor do HORIPAD/Pokken (VID 0x0F0D, PID 0x0092), reconhecido pelo
// Switch como controle com fio. 8 bytes: botões(16) hat(4)+pad(4) LX LY RX RY fab.
const uint8_t kSwitchReportDesc[] = {
    0x05, 0x01, 0x09, 0x05, 0xA1, 0x01,                    // Gamepad
    0x15, 0x00, 0x25, 0x01, 0x35, 0x00, 0x45, 0x01,        // 0..1
    0x75, 0x01, 0x95, 0x10, 0x05, 0x09, 0x19, 0x01,        // 16 botões
    0x29, 0x10, 0x81, 0x02,                                //
    0x05, 0x01, 0x25, 0x07, 0x46, 0x3B, 0x01, 0x75, 0x04,  // hat 0..7
    0x95, 0x01, 0x65, 0x14, 0x09, 0x39, 0x81, 0x42,        //   (nulo = 8)
    0x65, 0x00, 0x95, 0x01, 0x81, 0x01,                    // 4 bits de enchimento
    0x26, 0xFF, 0x00, 0x46, 0xFF, 0x00, 0x09, 0x30,        // X Y Z Rz 0..255
    0x09, 0x31, 0x09, 0x32, 0x09, 0x35, 0x75, 0x08,        //
    0x95, 0x04, 0x81, 0x02,                                //
    0x06, 0x00, 0xFF, 0x09, 0x20, 0x95, 0x01, 0x81, 0x02,  // byte de fabricante
    0x0A, 0x21, 0x26, 0x95, 0x08, 0x91, 0x02,              // saída de 8 bytes
    0xC0,
};

uint16_t loadHidInterface(uint8_t* dst, uint8_t* itf) {
  const bool sw = gMode == InputMode::Switch;
  const uint8_t str = tinyusb_add_string_descriptor(sw ? "Leverless Switch" : "Leverless HID");
  const uint8_t epIn = tinyusb_get_free_in_endpoint();
  TU_VERIFY(epIn != 0);
  if (sw) {
    const uint8_t epOut = tinyusb_get_free_out_endpoint();
    TU_VERIFY(epOut != 0);
    const uint8_t desc[TUD_HID_INOUT_DESC_LEN] = {TUD_HID_INOUT_DESCRIPTOR(
        *itf, str, HID_ITF_PROTOCOL_NONE, sizeof(kSwitchReportDesc), epOut,
        static_cast<uint8_t>(0x80 | epIn), 64, 1)};
    memcpy(dst, desc, sizeof(desc));
    *itf += 1;
    return sizeof(desc);
  }
  const uint8_t desc[TUD_HID_DESC_LEN] = {
      // interface, string, protocolo, tamanho do descritor, EP IN, tamanho, intervalo (1 ms)
      TUD_HID_DESCRIPTOR(*itf, str, HID_ITF_PROTOCOL_NONE, sizeof(kHidReportDesc),
                         static_cast<uint8_t>(0x80 | epIn), 16, 1)};
  memcpy(dst, desc, sizeof(desc));
  *itf += 1;
  return sizeof(desc);
}

// ============================================================= XInput =====
// Interface de fabricante 0xFF/0x5D/0x01 do controle de Xbox 360. O Windows
// carrega o driver xusb22 por VID/PID (0x045E:0x028E, usado também pelo
// GP2040-CE só para compatibilidade); no Linux o xpad reconhece a classe.
constexpr uint16_t kXInputDescLen = 9 + 16 + 7 + 7;
uint8_t xEpIn = 0, xEpOut = 0;
CFG_TUSB_MEM_ALIGN uint8_t xInBuf[kXInputReportSize];
CFG_TUSB_MEM_ALIGN uint8_t xOutBuf[32];  // vibração/LED do host: ignorados

uint16_t loadXInputInterface(uint8_t* dst, uint8_t* itf) {
  const uint8_t in = tinyusb_get_free_in_endpoint();
  const uint8_t out = tinyusb_get_free_out_endpoint();
  TU_VERIFY(in != 0 && out != 0);
  const uint8_t epIn = static_cast<uint8_t>(0x80 | in);
  const uint8_t desc[kXInputDescLen] = {
      9, TUSB_DESC_INTERFACE, *itf, 0, 2, 0xFF, 0x5D, 0x01, 0,
      // descritor de classe do XInput (formato do controle original)
      0x10, 0x21, 0x10, 0x01, 0x01, 0x24, epIn, 0x14, 0x03, 0x00, 0x03, 0x13, out,
      0x00, 0x03, 0x00,
      7, TUSB_DESC_ENDPOINT, epIn, TUSB_XFER_INTERRUPT, 32, 0, 1,  // 1 ms
      7, TUSB_DESC_ENDPOINT, out, TUSB_XFER_INTERRUPT, 32, 0, 8,
  };
  memcpy(dst, desc, sizeof(desc));
  *itf += 1;
  return sizeof(desc);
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
Config gCfgShared;           // cópia da configuração em uso (para GET)
Config gCfgStaged;           // o que a página está escrevendo
bool gStaging = false;    // gCfgStaged tem mudanças ainda não aplicadas
volatile uint8_t gCommand = 0;

uint16_t getFeature(uint8_t id, uint8_t* buf, uint16_t len) {
  portENTER_CRITICAL(&gCfgMux);
  const Config c = gStaging ? gCfgStaged : gCfgShared;
  portEXIT_CRITICAL(&gCfgMux);
  if (id == kIdInfo && len >= kInfoSize) {
    const uint8_t info[kInfoSize] = {kProtocol,
                                     FW_VERSION_MAJOR,
                                     FW_VERSION_MINOR,
                                     FW_VERSION_PATCH,
                                     static_cast<uint8_t>(c.mode),
                                     static_cast<uint8_t>(c.lockMenu ? 1 : 0),
                                     c.active,
                                     kProfiles,
                                     c.rotation};
    memcpy(buf, info, kInfoSize);
    return kInfoSize;
  }
  if (id >= kIdProfile0 && id < kIdProfile0 + kProfiles && len >= kProfileSize) {
    encodeProfile(c.profiles[id - kIdProfile0], buf);
    return kProfileSize;
  }
  return 0;
}

void setFeature(uint8_t id, const uint8_t* buf, uint16_t len) {
  if (id == kIdCommand && len >= 1) {
    gCommand = buf[0];
    return;
  }
  portENTER_CRITICAL(&gCfgMux);
  if (!gStaging) gCfgStaged = gCfgShared;
  Config next = gCfgStaged;
  bool ok = false;
  if (id == kIdInfo && len >= kInfoSize) {
    next.mode = static_cast<InputMode>(buf[4]);
    next.lockMenu = buf[5] != 0;
    next.active = buf[6];
    next.rotation = buf[8];
    ok = isValid(next);
  } else if (id >= kIdProfile0 && id < kIdProfile0 + kProfiles) {
    ok = decodeProfile(buf, len, next.profiles[id - kIdProfile0]);
  }
  if (ok) {
    gCfgStaged = next;
    gStaging = true;
  }
  portEXIT_CRITICAL(&gCfgMux);
}

}  // namespace

// ---------------------------------------------------- símbolos da TinyUSB --

extern "C" usbd_class_driver_t const* usbd_app_driver_get_cb(uint8_t* count) {
  *count = gMode == InputMode::XInput ? 1 : 0;
  return &kXInputDriver;
}

uint8_t const* tud_hid_descriptor_report_cb(uint8_t) {
  return gMode == InputMode::Switch ? kSwitchReportDesc : kHidReportDesc;
}

uint16_t tud_hid_get_report_cb(uint8_t, uint8_t id, hid_report_type_t type, uint8_t* buf,
                               uint16_t len) {
  if (gMode != InputMode::Hid || type != HID_REPORT_TYPE_FEATURE) return 0;
  return getFeature(id, buf, len);
}

void tud_hid_set_report_cb(uint8_t, uint8_t id, hid_report_type_t type, uint8_t const* buf,
                           uint16_t len) {
  // No modo Switch chegam relatórios de saída do console: ignorados.
  if (gMode != InputMode::Hid || type != HID_REPORT_TYPE_FEATURE) return;
  setFeature(id, buf, len);
}

// ------------------------------------------------------------ interface ----

void usbBegin(InputMode mode) {
  gMode = mode;
  tinyusb_device_config_t cfg = {};
  cfg.vid = USB_VID;  // da variante da placa (0x303A, Espressif)
  cfg.pid = USB_PID;
  cfg.product_name = "Leverless ESP32-S3";
  cfg.manufacturer_name = "DIY";
  cfg.fw_version = (FW_VERSION_MAJOR << 8) | (FW_VERSION_MINOR << 4) | FW_VERSION_PATCH;
  cfg.usb_version = 0x0200;
  cfg.usb_class = 0;  // classe definida na interface
  cfg.usb_subclass = 0;
  cfg.usb_protocol = 0;
  cfg.usb_attributes = TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP;
  cfg.usb_power_ma = 500;
  cfg.webusb_enabled = false;
  cfg.webusb_url = "";

  // Número de série = MAC: dá para ligar dois controles no mesmo PC.
  static char serial[13];
  uint8_t mac[6];
  esp_efuse_mac_get_default(mac);
  snprintf(serial, sizeof(serial), "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2],
           mac[3], mac[4], mac[5]);
  cfg.serial_number = serial;

  switch (mode) {
    case InputMode::Hid:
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
}

bool usbSend(uint32_t cleaned, DpadMode dpad) {
  switch (gMode) {
    case InputMode::Hid: {
      static GamepadReport last;
      static bool sent = false;
      const GamepadReport r = buildReport(cleaned, dpad);
      if (sent && r == last) return false;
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
      if (!tud_hid_report(kIdGamepad, &hid, sizeof(hid))) return false;
      last = r;
      sent = true;
      return true;
    }
    case InputMode::Switch: {
      static SwitchReport last;
      static bool sent = false;
      const SwitchReport r = buildSwitchReport(cleaned, dpad);
      if (sent && r == last) return false;
      if (!tud_hid_ready()) return false;
      uint8_t buf[kSwitchReportSize];
      packSwitch(r, buf);
      if (!tud_hid_report(0, buf, sizeof(buf))) return false;
      last = r;
      sent = true;
      return true;
    }
    case InputMode::XInput: {
      static XInputReport last;
      static bool sent = false;
      const XInputReport r = buildXInputReport(cleaned, dpad);
      if (sent && r == last) return false;
      uint8_t buf[kXInputReportSize];
      packXInput(r, buf);
      if (!xinputSend(buf)) return false;
      last = r;
      sent = true;
      return true;
    }
  }
  return false;
}

void usbPublishConfig(const Config& cfg) {
  portENTER_CRITICAL(&gCfgMux);
  gCfgShared = cfg;
  portEXIT_CRITICAL(&gCfgMux);
}

bool usbTakeConfig(Config& out, bool& reboot) {
  const uint8_t cmd = gCommand;
  if (cmd == 0) return false;
  gCommand = 0;
  reboot = cmd != 1;
  portENTER_CRITICAL(&gCfgMux);
  if (cmd == 3) {
    gCfgStaged = Config{};
  } else if (!gStaging) {
    gCfgStaged = gCfgShared;
  }
  out = gCfgStaged;
  gStaging = false;
  portEXIT_CRITICAL(&gCfgMux);
  return cmd >= 1 && cmd <= 3;
}
