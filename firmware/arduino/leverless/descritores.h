// Descritores de relatório HID (bytes crus), num lugar só.
//
// Lidos por:
//   - src/usb_saida.cpp (o firmware), que confere com static_assert que os
//     trechos copiados da TinyUSB batem com as macros dela;
//   - firmware/tools/conferir_descritores.py (CI), que lê cada array
//     `kNome[] = { 0x.., ... };` deste arquivo, decodifica e compara com o
//     snapshot guardado, e confere os tamanhos de relatório abaixo.
// Formato combinado com o script: um array por descritor, só literais
// hexadecimais 0xNN separados por vírgula, comentários com //. Nada de
// macros dentro das chaves.
//
// Tamanhos esperados (bytes de dados, SEM o byte de ID de relatório):
//   kHidReportDesc (modo HID, com IDs):
//     entrada ID 1 (gamepad) ........ 11  [X Y Z Rz Rx Ry][hat][32 botões]
//     feature ID 2 (info) ........... 24
//     feature ID 3..6 (perfis) ...... 20
//     feature ID 7 (comando) ........  4
//     feature ID 8 (estatísticas) ... 56
//   kSwitchReportDesc (modo Switch, sem ID):
//     entrada ........................ 8  [botões 16][hat 4 + 4][LX LY RX RY][fab]
//     saída .......................... 8  (do console; ignorada)
//   kKeyboardReportDesc (modo Teclado, sem ID, boot):
//     entrada ........................ 8  [modificadores][0][6 teclas]
//     saída (LEDs) ................... 1
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace desc {

// ------------------------------------------------------------ modo HID ----
// Gamepad = TUD_HID_REPORT_DESC_GAMEPAD(HID_REPORT_ID(1)) da TinyUSB, mais
// uma coleção de fabricante 0xFF00 com os relatórios de feature do
// configurador (lib/core/src/feature.h).
inline constexpr uint8_t kHidReportDesc[] = {
    0x05, 0x01,        // Usage Page (Generic Desktop)
    0x09, 0x05,        // Usage (Gamepad)
    0xA1, 0x01,        // Collection (Application)
    0x85, 0x01,        //   Report ID (1)
    0x05, 0x01,        //   Usage Page (Generic Desktop)
    0x09, 0x30,        //   Usage (X)
    0x09, 0x31,        //   Usage (Y)
    0x09, 0x32,        //   Usage (Z)
    0x09, 0x35,        //   Usage (Rz)
    0x09, 0x33,        //   Usage (Rx)
    0x09, 0x34,        //   Usage (Ry)
    0x15, 0x81,        //   Logical Minimum (-127)
    0x25, 0x7F,        //   Logical Maximum (127)
    0x95, 0x06,        //   Report Count (6)
    0x75, 0x08,        //   Report Size (8)
    0x81, 0x02,        //   Input (Data, Var, Abs)
    0x05, 0x01,        //   Usage Page (Generic Desktop)
    0x09, 0x39,        //   Usage (Hat switch)
    0x15, 0x01,        //   Logical Minimum (1)
    0x25, 0x08,        //   Logical Maximum (8)
    0x35, 0x00,        //   Physical Minimum (0)
    0x46, 0x3B, 0x01,  //   Physical Maximum (315)
    0x95, 0x01,        //   Report Count (1)
    0x75, 0x08,        //   Report Size (8)
    0x81, 0x02,        //   Input (Data, Var, Abs)
    0x05, 0x09,        //   Usage Page (Button)
    0x19, 0x01,        //   Usage Minimum (1)
    0x29, 0x20,        //   Usage Maximum (32)
    0x15, 0x00,        //   Logical Minimum (0)
    0x25, 0x01,        //   Logical Maximum (1)
    0x95, 0x20,        //   Report Count (32)
    0x75, 0x01,        //   Report Size (1)
    0x81, 0x02,        //   Input (Data, Var, Abs)
    0xC0,              // End Collection
    0x06, 0x00, 0xFF,  // Usage Page (Vendor 0xFF00)
    0x09, 0x01,        // Usage (1)
    0xA1, 0x01,        // Collection (Application)
    0x15, 0x00,        //   Logical Minimum (0)
    0x26, 0xFF, 0x00,  //   Logical Maximum (255)
    0x75, 0x08,        //   Report Size (8)
    0x85, 0x02,        //   Report ID (2)  info
    0x09, 0x02,        //   Usage (2)
    0x95, 0x18,        //   Report Count (24)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0x85, 0x03,        //   Report ID (3)  perfil 1
    0x09, 0x03,        //   Usage (3)
    0x95, 0x14,        //   Report Count (20)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0x85, 0x04,        //   Report ID (4)  perfil 2
    0x09, 0x04,        //   Usage (4)
    0x95, 0x14,        //   Report Count (20)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0x85, 0x05,        //   Report ID (5)  perfil 3
    0x09, 0x05,        //   Usage (5)
    0x95, 0x14,        //   Report Count (20)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0x85, 0x06,        //   Report ID (6)  perfil 4
    0x09, 0x06,        //   Usage (6)
    0x95, 0x14,        //   Report Count (20)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0x85, 0x07,        //   Report ID (7)  comando
    0x09, 0x07,        //   Usage (7)
    0x95, 0x04,        //   Report Count (4)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0x85, 0x08,        //   Report ID (8)  estatísticas
    0x09, 0x08,        //   Usage (8)
    0x95, 0x38,        //   Report Count (56)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0xC0,              // End Collection
};
// Onde começa a coleção de fabricante (o resto é o gamepad da TinyUSB).
inline constexpr size_t kHidGamepadDescLen = 68;

inline constexpr uint8_t kHidGamepadReportSize = 11;
inline constexpr uint8_t kHidInfoSize = 24;
inline constexpr uint8_t kHidProfileSize = 20;
inline constexpr uint8_t kHidCommandSize = 4;
inline constexpr uint8_t kHidStatsSize = 56;

// --------------------------------------------------------- modo Switch ----
// Descritor do HORIPAD/Pokken (VID 0x0F0D, PID 0x0092), reconhecido pelo
// Switch como controle com fio.
inline constexpr uint8_t kSwitchReportDesc[] = {
    0x05, 0x01,        // Usage Page (Generic Desktop)
    0x09, 0x05,        // Usage (Gamepad)
    0xA1, 0x01,        // Collection (Application)
    0x15, 0x00,        //   Logical Minimum (0)
    0x25, 0x01,        //   Logical Maximum (1)
    0x35, 0x00,        //   Physical Minimum (0)
    0x45, 0x01,        //   Physical Maximum (1)
    0x75, 0x01,        //   Report Size (1)
    0x95, 0x10,        //   Report Count (16)
    0x05, 0x09,        //   Usage Page (Button)
    0x19, 0x01,        //   Usage Minimum (1)
    0x29, 0x10,        //   Usage Maximum (16)
    0x81, 0x02,        //   Input (Data, Var, Abs)
    0x05, 0x01,        //   Usage Page (Generic Desktop)
    0x25, 0x07,        //   Logical Maximum (7)
    0x46, 0x3B, 0x01,  //   Physical Maximum (315)
    0x75, 0x04,        //   Report Size (4)
    0x95, 0x01,        //   Report Count (1)
    0x65, 0x14,        //   Unit (Degrees)
    0x09, 0x39,        //   Usage (Hat switch)
    0x81, 0x42,        //   Input (Data, Var, Abs, Null) - nulo = 8
    0x65, 0x00,        //   Unit (None)
    0x95, 0x01,        //   Report Count (1)
    0x81, 0x01,        //   Input (Const) - 4 bits de enchimento
    0x26, 0xFF, 0x00,  //   Logical Maximum (255)
    0x46, 0xFF, 0x00,  //   Physical Maximum (255)
    0x09, 0x30,        //   Usage (X)
    0x09, 0x31,        //   Usage (Y)
    0x09, 0x32,        //   Usage (Z)
    0x09, 0x35,        //   Usage (Rz)
    0x75, 0x08,        //   Report Size (8)
    0x95, 0x04,        //   Report Count (4)
    0x81, 0x02,        //   Input (Data, Var, Abs)
    0x06, 0x00, 0xFF,  //   Usage Page (Vendor 0xFF00)
    0x09, 0x20,        //   Usage (0x20)
    0x95, 0x01,        //   Report Count (1)
    0x81, 0x02,        //   Input (Data, Var, Abs) - byte de fabricante
    0x0A, 0x21, 0x26,  //   Usage (0x2621)
    0x95, 0x08,        //   Report Count (8)
    0x91, 0x02,        //   Output (Data, Var, Abs)
    0xC0,              // End Collection
};
inline constexpr uint8_t kSwitchInputSize = 8;
inline constexpr uint8_t kSwitchOutputSize = 8;

// -------------------------------------------------------- modo Teclado ----
// = TUD_HID_REPORT_DESC_KEYBOARD() da TinyUSB (teclado boot, sem ID).
inline constexpr uint8_t kKeyboardReportDesc[] = {
    0x05, 0x01,        // Usage Page (Generic Desktop)
    0x09, 0x06,        // Usage (Keyboard)
    0xA1, 0x01,        // Collection (Application)
    0x05, 0x07,        //   Usage Page (Keyboard)
    0x19, 0xE0,        //   Usage Minimum (224)
    0x29, 0xE7,        //   Usage Maximum (231)
    0x15, 0x00,        //   Logical Minimum (0)
    0x25, 0x01,        //   Logical Maximum (1)
    0x95, 0x08,        //   Report Count (8)
    0x75, 0x01,        //   Report Size (1)
    0x81, 0x02,        //   Input (Data, Var, Abs) - modificadores
    0x95, 0x01,        //   Report Count (1)
    0x75, 0x08,        //   Report Size (8)
    0x81, 0x01,        //   Input (Const) - reservado
    0x05, 0x08,        //   Usage Page (LEDs)
    0x19, 0x01,        //   Usage Minimum (1)
    0x29, 0x05,        //   Usage Maximum (5)
    0x95, 0x05,        //   Report Count (5)
    0x75, 0x01,        //   Report Size (1)
    0x91, 0x02,        //   Output (Data, Var, Abs)
    0x95, 0x01,        //   Report Count (1)
    0x75, 0x03,        //   Report Size (3)
    0x91, 0x01,        //   Output (Const)
    0x05, 0x07,        //   Usage Page (Keyboard)
    0x19, 0x00,        //   Usage Minimum (0)
    0x2A, 0xFF, 0x00,  //   Usage Maximum (255)
    0x15, 0x00,        //   Logical Minimum (0)
    0x26, 0xFF, 0x00,  //   Logical Maximum (255)
    0x95, 0x06,        //   Report Count (6)
    0x75, 0x08,        //   Report Size (8)
    0x81, 0x00,        //   Input (Data, Array, Abs) - 6 teclas
    0xC0,              // End Collection
};
inline constexpr uint8_t kKeyboardInputSize = 8;
inline constexpr uint8_t kKeyboardOutputSize = 1;

// Compara dois arrays em tempo de compilação (static_assert em usb_saida.cpp).
constexpr bool sameBytes(const uint8_t* a, const uint8_t* b, size_t n) {
  for (size_t i = 0; i < n; ++i)
    if (a[i] != b[i]) return false;
  return true;
}

}  // namespace desc
