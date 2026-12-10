// Só TinyUSB direto (a que vem no núcleo Arduino-ESP32): nada das classes
// USBHID/USBHIDGamepad. O XInput (e a 2ª interface do NEOGEO mini) é um
// driver de classe próprio, registrado por usbd_app_driver_get_cb (símbolo
// fraco da TinyUSB), como no GP2040-CE. Os tud_*_cb que o núcleo já define
// com símbolo forte (montagem, suspensão) NÃO são redefinidos aqui: as
// transições são lidas com tud_mounted() e tud_suspended() a cada envio.
#include "usb_saida.h"

#include <Arduino.h>
#include <string.h>

#include "consoles.h"
#include "descritores.h"
#include "device/dcd.h"
#include "device/usbd_pvt.h"
#include "esp32-hal-tinyusb.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "keyboard.h"
#include "pins.h"
#include "report.h"
#include "soc/gpio_reg.h"
#include "usb_timing.h"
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
static_assert(pins::kHostReadPin < 0 || pins::kHostReadPin >= 32,
              "o pino 'lido pelo host' usa os registradores GPIO_OUT1 (pinos 32+)");

// ------------------------------------- descritores x TinyUSB x protocolo --
// include/descritores.h tem os bytes crus (lidos também pelo CI). Aqui o
// compilador confere que eles são exatamente o que as macros da TinyUSB e os
// tamanhos do protocolo 4 (feature.h) geram.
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
    FEATURE_BYTES(feature::kIdHistory, feature::kHistorySize),
    FEATURE_BYTES(feature::kIdDiag, feature::kDiagSize),
    FEATURE_BYTES(feature::kIdCoreDump, feature::kCoreDumpSize),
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
                  desc::kHidStatsSize == feature::kStatsSize &&
                  desc::kHidHistorySize == feature::kHistorySize &&
                  desc::kHidDiagSize == feature::kDiagSize &&
                  desc::kHidCoreDumpSize == feature::kCoreDumpSize,
              "tamanhos de descritores.h diferentes de feature.h");
static_assert(desc::kSwitchInputSize == kSwitchReportSize, "relatório do Switch");
static_assert(desc::kKeyboardInputSize == kKeyboardReportSize, "relatório do teclado");
static_assert(desc::kAstroInputSize == kAstroReportSize && desc::kEgretInputSize == kEgretReportSize &&
                  desc::kNeoGeoInputSize == kNeoGeoReportSize &&
                  desc::kMdMiniInputSize == kMdMiniReportSize &&
                  desc::kPcEngineInputSize == kPcEngineReportSize &&
                  desc::kPsClassicInputSize == kPsClassicReportSize,
              "relatórios dos minis retrô (descritores.h x consoles.h)");
static_assert(sizeof(desc::kAstroReportDesc) == 101 && sizeof(desc::kEgretReportDesc) == 49 &&
                  sizeof(desc::kNeoGeoReportDesc) == 150 && sizeof(desc::kMdMiniReportDesc) == 101 &&
                  sizeof(desc::kPcEngineReportDesc) == 94 && sizeof(desc::kPsClassicReportDesc) == 49,
              "descritores dos minis retrô com tamanho diferente do GP2040-CE");
static_assert(feature::kIdCommand == 7 && feature::kIdStats == 8 && feature::kIdHistory == 9 &&
                  feature::kIdDiag == 10 && feature::kIdCoreDump == 11,
              "IDs do protocolo mudaram");
// CONFIG_TINYUSB_HID_BUFSIZE = 64, com o byte de ID.
static_assert(feature::kMaxReportSize < 64 && feature::kStatsSize <= feature::kMaxReportSize &&
                  feature::kInfoSize <= feature::kMaxReportSize &&
                  feature::kHistorySize <= feature::kMaxReportSize &&
                  feature::kDiagSize <= feature::kMaxReportSize,
              "relatório não cabe no buffer");

// Só a coleção de fabricante (configuração), para a 2ª interface do XInput
// composto: sem o gamepad, para o jogo não ver dois controles.
constexpr const uint8_t* kVendorOnlyDesc = desc::kHidReportDesc + desc::kHidGamepadDescLen;
constexpr uint16_t kVendorOnlyDescLen = sizeof(desc::kHidReportDesc) - desc::kHidGamepadDescLen;

InputMode gMode = InputMode::Hid;
bool gStarted = false;
bool gXFull = false;  // XInput com as 4 interfaces do controle original
// Como vieram em usbBegin (needsReenumerate compara com eles).
XInputSubtype gEnumSubtype = XInputSubtype::Gamepad;
bool gEnumXFull = false;

// --------------------------------------------------- textos (strings) ----
// Na tabela do núcleo (tinyusb_add_string_descriptor). O XInput composto só
// acrescenta a string 0xEE por cima da callback do núcleo (A-P3.18).
uint8_t usbAddString(const char* s) { return tinyusb_add_string_descriptor(s); }

// bcdDevice em BCD de verdade (0xJJMN: major, minor, patch). Uma versão
// fora disso (minor ou patch >= 10) não compila (A-P3.22): antes, 2.16.0
// virava 0x0300, igual a 3.0.0. Ao chegar lá, mude a codificação (ex.:
// 0xJJMM sem o patch) de propósito.
constexpr uint16_t bcdDevice(unsigned major, unsigned minor, unsigned patch) {
  return static_cast<uint16_t>(((major / 10) << 12) | ((major % 10) << 8) | (minor << 4) | patch);
}
static_assert(FW_VERSION_MAJOR < 100 && FW_VERSION_MINOR < 10 && FW_VERSION_PATCH < 10,
              "bcdDevice (0xJJMN) não representa esta versão: mude a codificação em usb_saida.cpp");
static_assert(bcdDevice(2, 1, 0) == 0x0210 && bcdDevice(12, 3, 4) == 0x1234, "bcdDevice");

// ---------------------------------------------------------- minis retrô --
// VID/PID, textos e endpoints dos descritores do GP2040-CE (commit 8d1d58a,
// headers/drivers/*/*Descriptors.h). Intervalo em ms (full speed).
struct UsbRetroId {
  InputMode mode;
  uint16_t vid, pid, bcdDevice, bcdUsb;
  const char* manufacturer;
  const char* product;
  const uint8_t* reportDesc;
  uint16_t reportDescLen;
  uint8_t epSize, interval;
  bool hasOut;
  bool remoteWakeup;
};

constexpr UsbRetroId kUsbRetro[] = {
    {InputMode::AstroCityMini, 0x0CA3, 0x0027, 0x0207, 0x0200, "", "6B Controller",
     desc::kAstroReportDesc, sizeof(desc::kAstroReportDesc), 64, 10, true, false},
    {InputMode::EgretII, 0x0AE4, 0x0702, 0x0001, 0x0200, "", "TAITO USB Control Pad",
     desc::kEgretReportDesc, sizeof(desc::kEgretReportDesc), 64, 10, true, false},
    {InputMode::NeoGeoMini, 0x20BC, 0x5500, 0x0200, 0x0110, "JJ", "", desc::kNeoGeoReportDesc,
     sizeof(desc::kNeoGeoReportDesc), 32, 1, true, false},
    {InputMode::MegaDriveMini, 0x0CA3, 0x0024, 0x0207, 0x0200, "SEGA CORP.", "MEGA DRIVE mini GAMEPAD",
     desc::kMdMiniReportDesc, sizeof(desc::kMdMiniReportDesc), 64, 10, true, false},
    {InputMode::PCEngineMini, 0x0F0D, 0x0138, 0x0109, 0x0200, "HORI CO.,LTD.", "PCEngine PAD",
     desc::kPcEngineReportDesc, sizeof(desc::kPcEngineReportDesc), 64, 5, true, false},
    {InputMode::PSClassic, 0x054C, 0x0CDA, 0x0100, 0x0200, "Sony Interactive Entertainment",
     "Controller", desc::kPsClassicReportDesc, sizeof(desc::kPsClassicReportDesc), 64, 10, false, true},
};

const UsbRetroId* usbRetroFor(InputMode m) {
  for (const auto& r : kUsbRetro)
    if (r.mode == m) return &r;
  return nullptr;
}

// Interface HID 2 do NEOGEO mini (só IN, nunca usada): atendida pelo driver
// próprio, porque a TinyUSB do núcleo tem uma instância de HID só.
uint8_t gNeoAuxItf = 0xFF;
uint8_t gNeoAuxEp = 0;

uint16_t loadRetroInterface(uint8_t* dst, uint8_t* itf) {
  const UsbRetroId* r = usbRetroFor(gMode);
  TU_VERIFY(r != nullptr);
  const uint8_t epIn = tinyusb_get_free_in_endpoint();
  TU_VERIFY(epIn != 0);
  uint16_t n = 0;
  if (r->hasOut) {
    const uint8_t epOut = tinyusb_get_free_out_endpoint();
    TU_VERIFY(epOut != 0);
    const uint8_t d[TUD_HID_INOUT_DESC_LEN] = {TUD_HID_INOUT_DESCRIPTOR(
        *itf, 0, HID_ITF_PROTOCOL_NONE, r->reportDescLen, epOut, static_cast<uint8_t>(0x80 | epIn),
        r->epSize, r->interval)};
    memcpy(dst, d, sizeof(d));
    n = sizeof(d);
  } else {
    const uint8_t d[TUD_HID_DESC_LEN] = {TUD_HID_DESCRIPTOR(
        *itf, 0, HID_ITF_PROTOCOL_NONE, r->reportDescLen, static_cast<uint8_t>(0x80 | epIn), r->epSize,
        r->interval)};
    memcpy(dst, d, sizeof(d));
    n = sizeof(d);
  }
  *itf += 1;
  if (gMode == InputMode::NeoGeoMini) {
    const uint8_t aux = tinyusb_get_free_in_endpoint();
    TU_VERIFY(aux != 0);
    gNeoAuxItf = *itf;
    const uint8_t d[TUD_HID_DESC_LEN] = {TUD_HID_DESCRIPTOR(
        *itf, 0, HID_ITF_PROTOCOL_NONE, desc::kNeoGeoAuxDescLen, static_cast<uint8_t>(0x80 | aux), 32, 1)};
    memcpy(dst + n, d, sizeof(d));
    n += sizeof(d);
    *itf += 1;
  }
  return n;
}

uint16_t retroDescLen(InputMode m) {
  const UsbRetroId* r = usbRetroFor(m);
  if (r == nullptr) return 0;
  uint16_t n = r->hasOut ? TUD_HID_INOUT_DESC_LEN : TUD_HID_DESC_LEN;
  if (m == InputMode::NeoGeoMini) n += TUD_HID_DESC_LEN;
  return n;
}

uint16_t loadHidInterface(uint8_t* dst, uint8_t* itf) {
  const bool sw = gMode == InputMode::Switch;
  const bool kb = gMode == InputMode::Keyboard;
  const uint8_t str = usbAddString(sw   ? "Leverless Switch"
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
// Com "XInput completo" (R2-P2.7) vêm também as interfaces de áudio,
// plug-in e segurança do controle original (bytes do XInputDescriptors.h do
// GP2040-CE, MIT): o driver próprio só as reivindica e responde STALL ao
// XSM3 (adaptadores que exigem a autenticação continuam sem funcionar).
constexpr uint16_t kXInputDescLen = 9 + 16 + 7 + 7;
constexpr size_t kXInputSubtypeOffset = 13;  // 5º byte do descritor de classe
constexpr uint16_t kXAudioLen = 9 + 27 + 4 * 7;
constexpr uint16_t kXPluginLen = 9 + 9 + 7;
constexpr uint16_t kXSecurityLen = 9 + 6;
constexpr uint16_t kXInputFullLen = kXInputDescLen + kXAudioLen + kXPluginLen + kXSecurityLen;
uint8_t gXSubtype = 0x01;
uint8_t xEpIn = 0, xEpOut = 0;
CFG_TUSB_MEM_ALIGN uint8_t xInBuf[kXInputReportSize];
CFG_TUSB_MEM_ALIGN uint8_t xOutBuf[32];  // vibração (ignorada) e LED (jogador)
volatile uint8_t gXPlayer = 0;
volatile uint32_t gXPlayerRev = 0;

uint16_t writeXInputControl(uint8_t* dst, uint8_t itf) {
  const uint8_t in = tinyusb_get_free_in_endpoint();
  const uint8_t out = tinyusb_get_free_out_endpoint();
  TU_VERIFY(in != 0 && out != 0);
  const uint8_t epIn = static_cast<uint8_t>(0x80 | in);
  uint8_t d[kXInputDescLen] = {
      9, TUSB_DESC_INTERFACE, itf, 0, 2, 0xFF, 0x5D, 0x01, 0,
      // descritor de classe do XInput (formato do controle original); o
      // 5º byte é o subtipo (0x01 gamepad, 0x03 arcade stick)
      0x10, 0x21, 0x10, 0x01, 0x01, 0x24, epIn, 0x14, 0x03, 0x00, 0x03, 0x13, out,
      0x00, 0x03, 0x00,
      7, TUSB_DESC_ENDPOINT, epIn, TUSB_XFER_INTERRUPT, 32, 0, 1,  // 1 ms
      7, TUSB_DESC_ENDPOINT, out, TUSB_XFER_INTERRUPT, 32, 0, 8,
  };
  d[kXInputSubtypeOffset] = gXSubtype;
  memcpy(dst, d, sizeof(d));
  return sizeof(d);
}

// Interfaces 1..3 do controle original (áudio, plug-in, segurança).
uint16_t writeXInputExtras(uint8_t* dst, uint8_t itf, uint8_t secStr) {
  const uint8_t micIn = tinyusb_get_free_in_endpoint();
  const uint8_t audOut = tinyusb_get_free_out_endpoint();
  const uint8_t unkIn = tinyusb_get_free_in_endpoint();
  const uint8_t unkOut = tinyusb_get_free_out_endpoint();
  const uint8_t plugIn = tinyusb_get_free_in_endpoint();
  TU_VERIFY(micIn && audOut && unkIn && unkOut && plugIn);
  const uint8_t mi = static_cast<uint8_t>(0x80 | micIn), ui = static_cast<uint8_t>(0x80 | unkIn),
                pi = static_cast<uint8_t>(0x80 | plugIn);
  const uint8_t d[kXAudioLen + kXPluginLen + kXSecurityLen] = {
      // áudio
      9, TUSB_DESC_INTERFACE, itf, 0, 4, 0xFF, 0x5D, 0x03, 0,
      0x1B, 0x21, 0x00, 0x01, 0x01, 0x01, mi, 0x40, 0x01, audOut, 0x20, 0x16, ui, 0x00, 0x00,
      0x00, 0x00, 0x00, 0x00, 0x16, unkOut, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
      7, TUSB_DESC_ENDPOINT, mi, TUSB_XFER_INTERRUPT, 32, 0, 2,
      7, TUSB_DESC_ENDPOINT, audOut, TUSB_XFER_INTERRUPT, 32, 0, 4,
      7, TUSB_DESC_ENDPOINT, ui, TUSB_XFER_INTERRUPT, 32, 0, 64,
      7, TUSB_DESC_ENDPOINT, unkOut, TUSB_XFER_INTERRUPT, 32, 0, 16,
      // plug-in
      9, TUSB_DESC_INTERFACE, static_cast<uint8_t>(itf + 1), 0, 1, 0xFF, 0x5D, 0x02, 0,
      0x09, 0x21, 0x00, 0x01, 0x01, 0x22, pi, 0x03, 0x00,
      7, TUSB_DESC_ENDPOINT, pi, TUSB_XFER_INTERRUPT, 32, 0, 16,
      // segurança (XSM3): sem endpoints
      9, TUSB_DESC_INTERFACE, static_cast<uint8_t>(itf + 2), 0, 0, 0xFF, 0xFD, 0x13, secStr,
      0x06, 0x41, 0x00, 0x01, 0x01, 0x03,
  };
  memcpy(dst, d, sizeof(d));
  return sizeof(d);
}

uint16_t loadXInputInterface(uint8_t* dst, uint8_t* itf) {
  uint16_t n = writeXInputControl(dst, *itf);
  TU_VERIFY(n != 0);
  *itf += 1;
  if (gXFull) {
    const uint8_t sec = usbAddString(
        "Xbox Security Method 3, Version 1.00, \xa9 2005 Microsoft Corporation. All rights reserved.");
    const uint16_t m = writeXInputExtras(dst + n, *itf, sec);
    TU_VERIFY(m != 0);
    n += m;
    *itf += 3;
  }
  return n;
}

#if defined(LV_XINPUT_COMPOSITO)
// XInput (interface 0) + HID só com a coleção de configuração (interface 1).
uint16_t loadXInputComposite(uint8_t* dst, uint8_t* itf) {
  uint16_t n = writeXInputControl(dst, *itf);
  TU_VERIFY(n != 0);
  *itf += 1;
  const uint8_t epIn = tinyusb_get_free_in_endpoint();
  TU_VERIFY(epIn != 0);
  const uint8_t d[TUD_HID_DESC_LEN] = {TUD_HID_DESCRIPTOR(
      *itf, 0, HID_ITF_PROTOCOL_NONE, kVendorOnlyDescLen, static_cast<uint8_t>(0x80 | epIn), 16, 10)};
  memcpy(dst + n, d, sizeof(d));
  *itf += 1;
  return static_cast<uint16_t>(n + sizeof(d));
}

// MS OS 1.0 (string 0xEE "MSFT100" + pedido de fabricante): o Windows liga o
// xusb22 na interface 0 pela compatible ID "XUSB10" e o HID na interface 1
// pela classe. Mesmo arranjo do GP2040-CE (PR #1691).
constexpr uint8_t kMsVendorCode = 0x20;
const uint16_t kMsOsString[] = {(TUSB_DESC_STRING << 8) | 18, 'M', 'S', 'F', 'T', '1', '0', '0',
                                kMsVendorCode};
const uint8_t kMsCompatId[40] = {
    40, 0, 0, 0,  // dwLength
    0x00, 0x01,   // bcdVersion 1.00
    0x04, 0x00,   // wIndex 4 (compatible ID)
    1,            // bCount: só a interface 0 (o HID da 1 entra pela classe)
    0, 0, 0, 0, 0, 0, 0,
    // função: bFirstInterface 0, reservado 1, compatibleID (8), subCompatibleID (8), reservado (6)
    0, 0x01, 'X', 'U', 'S', 'B', '1', '0', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
#endif

void xInit() {}
bool xDeinit() { return true; }
void xReset(uint8_t) {
  xEpIn = xEpOut = 0;
  gNeoAuxEp = 0;
}

// Abre os endpoints da interface (até a próxima interface) e devolve o
// tamanho reivindicado.
uint16_t xOpenEndpoints(uint8_t rhport, tusb_desc_interface_t const* itf, uint16_t maxLen,
                        bool control) {
  uint16_t len = sizeof(tusb_desc_interface_t);
  const uint8_t* p = tu_desc_next(itf);
  while (len < maxLen && tu_desc_type(p) != TUSB_DESC_INTERFACE &&
         tu_desc_type(p) != TUSB_DESC_INTERFACE_ASSOCIATION) {
    if (tu_desc_type(p) == TUSB_DESC_ENDPOINT) {
      const auto* ep = reinterpret_cast<const tusb_desc_endpoint_t*>(p);
      TU_ASSERT(usbd_edpt_open(rhport, ep), 0);
      if (control) {
        if (tu_edpt_dir(ep->bEndpointAddress) == TUSB_DIR_IN) {
          xEpIn = ep->bEndpointAddress;
        } else {
          xEpOut = ep->bEndpointAddress;
        }
      } else if (tu_edpt_dir(ep->bEndpointAddress) == TUSB_DIR_IN && gMode == InputMode::NeoGeoMini) {
        gNeoAuxEp = ep->bEndpointAddress;
      }
    }
    len = static_cast<uint16_t>(len + tu_desc_len(p));
    p = tu_desc_next(p);
  }
  return len;
}

uint16_t xOpen(uint8_t rhport, tusb_desc_interface_t const* itf, uint16_t maxLen) {
  const uint8_t cls = itf->bInterfaceClass, sub = itf->bInterfaceSubClass,
                proto = itf->bInterfaceProtocol;
  if (gMode == InputMode::NeoGeoMini) {
    if (cls != TUSB_CLASS_HID || itf->bInterfaceNumber != gNeoAuxItf) return 0;
    return xOpenEndpoints(rhport, itf, maxLen, false);
  }
  if (cls == 0xFF && sub == 0x5D && proto == 0x01) {
    const uint16_t len = xOpenEndpoints(rhport, itf, maxLen, true);
    if (len && xEpOut) usbd_edpt_xfer(rhport, xEpOut, xOutBuf, sizeof(xOutBuf), false);
    return len;
  }
  // Áudio, plug-in e segurança do XInput completo: só reivindica.
  if (gXFull && ((cls == 0xFF && sub == 0x5D) || (cls == 0xFF && sub == 0xFD && proto == 0x13)))
    return xOpenEndpoints(rhport, itf, maxLen, false);
  return 0;
}

bool xControl(uint8_t rhport, uint8_t stage, tusb_control_request_t const* req) {
  if (gMode != InputMode::NeoGeoMini || tu_u16_low(req->wIndex) != gNeoAuxItf) return false;
  // 2ª interface do NEOGEO mini: só o descritor de relatório e o SET_IDLE.
  if (stage != CONTROL_STAGE_SETUP) return true;
  if (req->bmRequestType_bit.type == TUSB_REQ_TYPE_STANDARD &&
      req->bRequest == TUSB_REQ_GET_DESCRIPTOR && tu_u16_high(req->wValue) == HID_DESC_TYPE_REPORT) {
    return tud_control_xfer(rhport, req, const_cast<uint8_t*>(desc::kNeoGeoReportDesc),
                            desc::kNeoGeoAuxDescLen);
  }
  if (req->bmRequestType_bit.type == TUSB_REQ_TYPE_CLASS && req->bRequest == HID_REQ_CONTROL_SET_IDLE)
    return tud_control_status(rhport, req);
  return false;  // o resto (e o XSM3 do XInput completo): STALL
}

bool xXfer(uint8_t rhport, uint8_t ep, xfer_result_t, uint32_t xferred) {
  if (ep == xEpOut && xEpOut != 0) {
    const uint8_t p = xinputPlayerFromLed(xOutBuf, xferred);
    if (p != 0) {
      gXPlayer = p;
      gXPlayerRev = gXPlayerRev + 1;
    }
    usbd_edpt_xfer(rhport, xEpOut, xOutBuf, sizeof(xOutBuf), false);
  }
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

bool isXInputMode(InputMode m) {
  return m == InputMode::XInput || m == InputMode::XInputComposite;
}

// ===================================================== configuração ======
portMUX_TYPE gCfgMux = portMUX_INITIALIZER_UNLOCKED;
feature::Endpoint gEp;

// ========================================================== latência ======
// Toda a regra de medição fica em UsbTiming (lib/core/src/usb_timing.h,
// testada no PC, A-P3.17): sequência envio x conclusão (R2-P1.1), começo da
// amostra na 1ª varredura que viu a mudança (ChangeClock, A-P2.9), janela
// ISR -> usbd sem SETUP (R2-P2.2) e o pino "lido pelo host" (A-P3.16).
// Aqui só as chamadas, dentro de gLatMux.
portMUX_TYPE gLatMux = portMUX_INITIALIZER_UNLOCKED;
UsbTiming gTiming;
ChangeClock gChangeClock;  // só o laço usa
volatile bool gMeasuring = false;
volatile bool gPollingTest = false;
bool gPollPhase = false;
bool gTimingResetPending = false;
bool gHostReadLevel = false;

void timingResetLocked() {
  gTiming.reset();
  gTimingResetPending = false;
}

// Comando do configurador pendente (A-P3.21): o laço só toma o spinlock e
// monta uma Config quando há algo. Posto pela tarefa usbd no SET do
// comando, apagado pelo laço ao tirar o comando.
volatile bool gCmdPending = false;

// ====================================================== estado do envio ==
bool gWasMounted = false;
bool gHaveLast = false;  // false = reenviar mesmo sem mudança
GamepadReport gLastHid;
SwitchReport gLastSwitch;
XInputReport gLastX;
uint8_t gLastKb[kKeyboardReportSize] = {};
uint8_t gLastRetro[kRetroReportMax] = {};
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

#if defined(USB_INIT_NUCLEO_0)
// Experimento A/B do R2-P2.1: a interrupção da USB fica no núcleo de quem
// chama tinyusb_init (o DWC2 aloca com ESP_INTR_FLAG_LOWMED). Uma tarefa
// presa ao núcleo 0 inicia a pilha, avisa e se apaga. Só adote se o p99 e o
// máximo do laço e a latência medida melhorarem (docs/latencia.md).
struct UsbInitJob {
  tinyusb_device_config_t* cfg;
  TaskHandle_t caller;
  esp_err_t result;
};

void usbInitTask(void* arg) {
  auto* job = static_cast<UsbInitJob*>(arg);
  job->result = tinyusb_init(job->cfg);
  xTaskNotifyGive(job->caller);
  vTaskDelete(nullptr);
}
#endif

}  // namespace

// ---------------------------------------------------- símbolos da TinyUSB --

extern "C" usbd_class_driver_t const* usbd_app_driver_get_cb(uint8_t* count) {
  *count = (isXInputMode(gMode) || gMode == InputMode::NeoGeoMini) ? 1 : 0;
  return &kXInputDriver;
}

// Dentro da interrupção da USB (e às vezes na tarefa): poucas instruções,
// nenhum log.
void tud_event_hook_cb(uint8_t rhport, uint32_t eventid, bool in_isr) {
  (void)rhport;
  (void)in_isr;
  if (gMode != InputMode::Hid) return;  // medição e pino só no modo HID
  if (eventid == DCD_EVENT_XFER_COMPLETE) {
    const uint32_t now = static_cast<uint32_t>(esp_timer_get_time());
    portENTER_CRITICAL_SAFE(&gLatMux);
    const bool gamepad = gTiming.onHookXfer(now);
    portEXIT_CRITICAL_SAFE(&gLatMux);
    // A-P3.16: só o fim de transferência sem SETUP no meio (o do gamepad).
    if (pins::kHostReadPin >= 0 && gamepad) {
      gHostReadLevel = !gHostReadLevel;
      const uint32_t bit = 1u << ((pins::kHostReadPin - 32) & 31);
      REG_WRITE(gHostReadLevel ? GPIO_OUT1_W1TS_REG : GPIO_OUT1_W1TC_REG, bit);
    }
  } else if (eventid == DCD_EVENT_SETUP_RECEIVED) {
    portENTER_CRITICAL_SAFE(&gLatMux);
    gTiming.onHookSetup();
    portEXIT_CRITICAL_SAFE(&gLatMux);
  }
}

uint8_t const* tud_hid_descriptor_report_cb(uint8_t) {
  switch (gMode) {
    case InputMode::Switch:
      return desc::kSwitchReportDesc;
    case InputMode::Keyboard:
      return desc::kKeyboardReportDesc;
    case InputMode::XInputComposite:
      return kVendorOnlyDesc;
    case InputMode::Hid:
    case InputMode::XInput:
      return desc::kHidReportDesc;
    case InputMode::AstroCityMini:
    case InputMode::EgretII:
    case InputMode::NeoGeoMini:
    case InputMode::MegaDriveMini:
    case InputMode::PCEngineMini:
    case InputMode::PSClassic:
      break;
  }
  const UsbRetroId* r = usbRetroFor(gMode);
  return r ? r->reportDesc : desc::kHidReportDesc;
}

uint16_t tud_hid_get_report_cb(uint8_t, uint8_t id, hid_report_type_t type, uint8_t* buf, uint16_t len) {
  if (type != HID_REPORT_TYPE_FEATURE) return 0;
  // ID 0 (PS3, botão PS) só no modo HID; a configuração também no composto.
  if (gMode != InputMode::Hid && !(gMode == InputMode::XInputComposite && id != feature::kIdPs3))
    return 0;
  portENTER_CRITICAL(&gCfgMux);
  const uint16_t n = gEp.get(id, buf, len);
  portEXIT_CRITICAL(&gCfgMux);
  return n;
}

void tud_hid_set_report_cb(uint8_t, uint8_t id, hid_report_type_t type, uint8_t const* buf, uint16_t len) {
  // No modo Switch chegam relatórios de saída do console, no Teclado os LEDs
  // (Caps Lock...) e nos minis retrô o que o console mandar: ignorados.
  if (type != HID_REPORT_TYPE_FEATURE) return;
  if (gMode != InputMode::Hid && gMode != InputMode::XInputComposite) return;
  portENTER_CRITICAL(&gCfgMux);
  gEp.set(id, buf, len);
  portEXIT_CRITICAL(&gCfgMux);
  if (id == feature::kIdCommand) gCmdPending = true;  // o laço confere (A-P3.21)
}

// O núcleo só define esta callback na biblioteca USBHID, que não é usada.
void tud_hid_report_complete_cb(uint8_t, uint8_t const*, uint16_t) {
  if (gMode != InputMode::Hid) return;
  const uint32_t now = static_cast<uint32_t>(esp_timer_get_time());
  portENTER_CRITICAL(&gLatMux);
  gTiming.onComplete(now, gMeasuring);
  portEXIT_CRITICAL(&gLatMux);
}

#if defined(LV_XINPUT_COMPOSITO)
// Texto dos descritores (A-P3.18): o build composto liga com
// -Wl,--wrap=tud_descriptor_string_cb (platformio.ini). A TinyUSB chama
// esta, que só responde a string 0xEE do MS OS 1.0 e deixa todo o resto
// para a do núcleo (__real_), com a tabela inteira e o limite de 126 letras
// dela (antes: cópia própria cortada em 63 e sem os índices além de 11).
extern "C" uint16_t const* __real_tud_descriptor_string_cb(uint8_t index, uint16_t langid);  // NOLINT
extern "C" uint16_t const* __wrap_tud_descriptor_string_cb(uint8_t index, uint16_t langid) {  // NOLINT
  if (index == 0xEE && gMode == InputMode::XInputComposite) return kMsOsString;
  return __real_tud_descriptor_string_cb(index, langid);
}

// Pedido de fabricante do MS OS 1.0 (compatible ID). O núcleo declara a
// versão fraca em C.
extern "C" bool tinyusb_vendor_control_request_cb(uint8_t rhport, uint8_t stage, tusb_control_request_t const* request) {
  if (gMode != InputMode::XInputComposite || request->bRequest != kMsVendorCode ||
      request->wIndex != 0x0004)
    return false;
  if (stage != CONTROL_STAGE_SETUP) return true;
  return tud_control_xfer(rhport, request, const_cast<uint8_t*>(kMsCompatId),
                          static_cast<uint16_t>(sizeof(kMsCompatId) < request->wLength ? sizeof(kMsCompatId)
                                                                                       : request->wLength));
}
#endif

// ------------------------------------------------------------ interface ----

void usbBegin(const Config& c) {
  gMode = c.mode;
  gXFull = c.xinputFull && c.mode == InputMode::XInput;
  gEnumSubtype = c.xinputSubtype;
  gEnumXFull = c.xinputFull;
  gXSubtype = xinputSubtypeByte(static_cast<uint8_t>(c.xinputSubtype));
  static tinyusb_device_config_t cfg = {};
  cfg.vid = kVidHid;
  cfg.pid = kPidHid;
  cfg.product_name = "Leverless ESP32-S3";
  cfg.manufacturer_name = "DIY";
  cfg.fw_version = bcdDevice(FW_VERSION_MAJOR, FW_VERSION_MINOR, FW_VERSION_PATCH);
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
  (void)snprintf(serial, sizeof(serial), "%02X%02X%02X%02X%02X%02X%s", mac[0], mac[1], mac[2],
                 mac[3], mac[4], mac[5], c.mode == InputMode::Keyboard ? "K" : "");
  cfg.serial_number = serial;

  // Nome do produto (iProduct, R2-P3.8): vale nos modos do projeto; os minis
  // retrô mandam o texto do controle original.
  static char usbName[kUsbNameSize];
  memcpy(usbName, c.usbName, sizeof(usbName));
  usbName[sizeof(usbName) - 1] = 0;
  const bool customName = usbName[0] != 0;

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
      tinyusb_enable_interface(USB_INTERFACE_CUSTOM, gXFull ? kXInputFullLen : kXInputDescLen,
                               loadXInputInterface);
      break;
    case InputMode::XInputComposite:
#if defined(LV_XINPUT_COMPOSITO)
      // Por interface (classe 0): o Windows divide o composto e liga o
      // xusb22 pela compatible ID; o xpad aceita o VID 0x1209.
      cfg.vid = kVidXInputComposite;
      cfg.pid = kPidXInputComposite;
      cfg.fw_version = 0x0114;
      cfg.product_name = "Leverless XInput+CFG";
      tinyusb_enable_interface(USB_INTERFACE_CUSTOM, kXInputDescLen + TUD_HID_DESC_LEN,
                               loadXInputComposite);
      break;
#else
      // Recusado pela validação sem LV_XINPUT_COMPOSITO: nunca chega aqui.
      gMode = InputMode::Hid;
      tinyusb_enable_interface(USB_INTERFACE_HID, TUD_HID_DESC_LEN, loadHidInterface);
      break;
#endif
    case InputMode::AstroCityMini:
    case InputMode::EgretII:
    case InputMode::NeoGeoMini:
    case InputMode::MegaDriveMini:
    case InputMode::PCEngineMini:
    case InputMode::PSClassic: {
      const UsbRetroId* r = usbRetroFor(c.mode);
      cfg.vid = r->vid;
      cfg.pid = r->pid;
      cfg.fw_version = r->bcdDevice;
      cfg.usb_version = r->bcdUsb;
      cfg.manufacturer_name = r->manufacturer;
      cfg.product_name = r->product;
      cfg.usb_attributes = r->remoteWakeup ? TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP : 0;
      tinyusb_enable_interface(USB_INTERFACE_HID, retroDescLen(c.mode), loadRetroInterface);
      break;
    }
  }
  if (customName && !isRetroMode(c.mode)) cfg.product_name = usbName;

  if (pins::kHostReadPin >= 0) {
    pinMode(pins::kHostReadPin, OUTPUT);
    digitalWrite(pins::kHostReadPin, LOW);
  }
#if defined(USB_INIT_NUCLEO_0)
  UsbInitJob job = {&cfg, xTaskGetCurrentTaskHandle(), ESP_FAIL};
  xTaskCreatePinnedToCore(usbInitTask, "usbinit", 4096, &job, configMAX_PRIORITIES - 2, nullptr, 0);
  ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
  ESP_ERROR_CHECK(job.result);
#else
  ESP_ERROR_CHECK(tinyusb_init(&cfg));
#endif
  gStarted = true;
}

bool usbStarted() { return gStarted; }
bool usbMounted() { return gStarted && tud_mounted(); }
bool usbSuspended() { return gStarted && tud_suspended(); }

// Relatório já armado não pode ser trocado (R2-P3.3): a TinyUSB do núcleo
// só tem dcd_edpt_abort_xfer como símbolo fraco vazio (nm no
// libarduino_tinyusb.a: "W dcd_edpt_abort_xfer"), e a alternativa (STALL +
// CLEAR_STALL) aparece no barramento. Por isso uma mudança que chega logo
// depois de um envio espera a conclusão dele: o pior caso é de 2 intervalos
// de polling, inerente (docs/latencia.md). Confira com nm a cada troca de
// plataforma.
bool usbSend(uint32_t cleaned, const Config& cfg, uint32_t scanUs) {
  if (!gStarted) return false;
  // Nova montagem (cabo, reset do host, reenumeração): o host esqueceu o
  // estado; o próximo relatório sai mesmo sem mudança. Nada fica em voo
  // depois de um reset do barramento: a sequência da medição zera já.
  const bool mounted = tud_mounted();
  if (mounted && !gWasMounted) {
    gHaveLast = false;
    portENTER_CRITICAL(&gLatMux);
    timingResetLocked();
    portEXIT_CRITICAL(&gLatMux);
  }
  gWasMounted = mounted;
  if (!mounted) return false;
  const bool suspended = tud_suspended();
  if (!suspended) gWakeAsked = false;
  const DpadMode dpad = cfg.profile().dpad;

  switch (gMode) {
    case InputMode::Hid: {
      const GamepadReport base = buildReport(cleaned, dpad, cfg.hidLayout);
      const bool changed = !gHaveLast || base != gLastHid;
      if (suspended) {
        wakeIfSuspended(changed);
        gChangeClock.sent();  // não mede o tempo suspenso
        return false;
      }
      // A-P2.9: a amostra começa na 1ª varredura que viu a mudança, também
      // quando o endpoint ainda estava ocupado com o relatório anterior.
      const uint32_t changeUs = gChangeClock.see(changed, scanUs);
      const bool polling = gPollingTest;
      if (!changed && !gMeasuring && !polling) return false;
      if (!tud_hid_ready()) return false;  // envio anterior pendente
      GamepadReport r = base;
      if (polling) applyPollingTest(r, gPollPhase);
      hid_gamepad_report_t hid = {};
      hid.x = r.x;
      hid.y = r.y;
      hid.z = r.z;
      hid.rz = r.rz;
      hid.rx = r.rx;
      hid.ry = r.ry;
      hid.hat = r.hat;
      hid.buttons = r.buttons;
      const bool measure = changed && gHaveLast && gMeasuring;
      const bool isPress = (cleaned & ~gLastCleaned) != 0;
      portENTER_CRITICAL(&gLatMux);
      if (gTimingResetPending && gTiming.armSeq() == gTiming.doneSeq()) timingResetLocked();
      portEXIT_CRITICAL(&gLatMux);
      if (!tud_hid_report(feature::kIdGamepad, &hid, sizeof(hid))) return false;
      // Depois de aceito: se a conclusão chegar antes desta marca, a amostra
      // vira "perdida" (UsbTiming::lost), nunca uma amostra errada.
      portENTER_CRITICAL(&gLatMux);
      gTiming.onArmed(changeUs, measure, isPress);
      portEXIT_CRITICAL(&gLatMux);
      gChangeClock.sent();
      gPollPhase = !gPollPhase;
      gLastHid = base;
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
    case InputMode::XInput:
    case InputMode::XInputComposite: {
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
    case InputMode::AstroCityMini:
    case InputMode::EgretII:
    case InputMode::NeoGeoMini:
    case InputMode::MegaDriveMini:
    case InputMode::PCEngineMini:
    case InputMode::PSClassic: {
      uint8_t buf[kRetroReportMax];
      const uint8_t n = buildRetroReport(static_cast<uint8_t>(gMode), cleaned, buf);
      if (n == 0) return false;
      const bool changed = !gHaveLast || memcmp(buf, gLastRetro, n) != 0;
      if (suspended) {
        wakeIfSuspended(changed);
        return false;
      }
      if (!changed || !tud_hid_ready()) return false;
      if (!tud_hid_report(0, buf, n)) return false;
      memcpy(gLastRetro, buf, n);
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

void usbSetHistory(const feature::History& h) {
  portENTER_CRITICAL(&gCfgMux);
  gEp.setHistory(h);
  portEXIT_CRITICAL(&gCfgMux);
}

void usbSetDiag(const feature::Diag& d) {
  portENTER_CRITICAL(&gCfgMux);
  gEp.setDiag(d);
  portEXIT_CRITICAL(&gCfgMux);
}

void usbSetCoreDump(const feature::CoreDump& c) {
  portENTER_CRITICAL(&gCfgMux);
  gEp.setCoreDump(c);
  portEXIT_CRITICAL(&gCfgMux);
}

void usbSetStatus(feature::Status s) {
  portENTER_CRITICAL(&gCfgMux);
  gEp.setStatus(s);
  portEXIT_CRITICAL(&gCfgMux);
}

bool usbCommandPending() { return gCmdPending; }

feature::Command usbTakeCommand(Config& out) {
  gCmdPending = false;  // antes de tirar: um SET que chegue agora fica marcado
  portENTER_CRITICAL(&gCfgMux);
  const feature::Command c = gEp.take(out);
  portEXIT_CRITICAL(&gCfgMux);
  return c;
}

InputMode usbActiveMode() { return gMode; }
XInputSubtype usbActiveSubtype() { return gEnumSubtype; }
bool usbActiveXInputFull() { return gEnumXFull; }

bool usbConfigChannel() { return gStarted && (gMode == InputMode::Hid || gMode == InputMode::XInputComposite); }

void usbSetMeasuring(bool on) {
  const bool next = on && gMode == InputMode::Hid;
  if (next && !gMeasuring) {
    portENTER_CRITICAL(&gLatMux);
    gTimingResetPending = true;  // histogramas limpos para a medição nova
    portEXIT_CRITICAL(&gLatMux);
  }
  gMeasuring = next;
}

bool usbMeasuring() { return gMeasuring; }

void usbSetPollingTest(bool on) { gPollingTest = on && gMode == InputMode::Hid; }

bool usbPollingTest() { return gPollingTest; }

void usbTiming(UsbTimingInfo& out) {
  portENTER_CRITICAL(&gLatMux);
  out.press = gTiming.press().summary();
  out.release = gTiming.release().summary();
  out.pollInterval = gTiming.pollInterval().summary();
  out.isrToTask = gTiming.isrToTask().summary();
  out.pollsPerSecond = gTiming.pollsPerSecond();
  out.lost = gTiming.lost();
  portEXIT_CRITICAL(&gLatMux);
}

void usbLatencyReset() {
  portENTER_CRITICAL(&gLatMux);
  if (gTiming.armSeq() == gTiming.doneSeq()) {
    timingResetLocked();  // nada em voo: zera já
  } else {
    gTimingResetPending = true;  // zera no próximo envio, sem nada em voo
  }
  portEXIT_CRITICAL(&gLatMux);
}

uint8_t usbXInputPlayer(uint32_t& revision) {
  revision = gXPlayerRev;
  return gXPlayer;
}

uint16_t usbTaskStackFree() {
  static TaskHandle_t h = nullptr;
  if (!gStarted) return 0;
  if (h == nullptr) h = xTaskGetHandle("usbd");
  if (h == nullptr) return 0;
  const UBaseType_t w = uxTaskGetStackHighWaterMark(h);
  return static_cast<uint16_t>(w > 0xFFFF ? 0xFFFF : w);
}
