// Leverless arcade controller — ESP32-S3-DevKitC-1, USB HID com fio.
// Versão para a Arduino IDE (2.x), tudo num arquivo só. ARQUIVO GERADO por arduino/gerar_sketch.py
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

// ==========================================================================
// lib/core/src/buttons.h
// ==========================================================================
// Botões como máscara de bits (1 = pressionado). Sem dependência de Arduino.

#include <stdint.h>

namespace btn {
constexpr uint32_t UP = 1u << 0;
constexpr uint32_t DOWN = 1u << 1;
constexpr uint32_t LEFT = 1u << 2;
constexpr uint32_t RIGHT = 1u << 3;
constexpr uint32_t B1 = 1u << 4;
constexpr uint32_t B2 = 1u << 5;
constexpr uint32_t B3 = 1u << 6;
constexpr uint32_t B4 = 1u << 7;
constexpr uint32_t L1 = 1u << 8;
constexpr uint32_t R1 = 1u << 9;
constexpr uint32_t L2 = 1u << 10;
constexpr uint32_t R2 = 1u << 11;
constexpr uint32_t S1 = 1u << 12;
constexpr uint32_t S2 = 1u << 13;
constexpr uint32_t L3 = 1u << 14;
constexpr uint32_t R3 = 1u << 15;
constexpr uint32_t A1 = 1u << 16;

constexpr uint32_t DIRECTIONS = UP | DOWN | LEFT | RIGHT;
}  // namespace btn

// ==========================================================================
// lib/core/src/socd.h
// ==========================================================================
// Limpeza SOCD (Simultaneous Opposing Cardinal Directions).
// Num leverless dá para apertar Esquerda+Direita ao mesmo tempo; o jogo
// precisa receber uma direção válida. Este módulo resolve o conflito.

#include <stdint.h>

enum class SocdMode : uint8_t {
  // Esq+Dir = neutro, Cima+Baixo = Cima. Padrão "Hitbox", aceito em torneios.
  UpPriority = 0,
  // Esq+Dir = neutro, Cima+Baixo = neutro.
  Neutral = 1,
  // Nos dois eixos vale a última direção pressionada.
  // Proibido em vários torneios: use só para treino/jogos casuais.
  LastWin = 2,
};

class SocdCleaner {
 public:
  explicit SocdCleaner(SocdMode mode = SocdMode::UpPriority) : mode_(mode) {}

  void setMode(SocdMode mode) {
    mode_ = mode;
    lastHorizontal_ = 0;
    lastVertical_ = 0;
    prev_ = 0;
  }
  SocdMode mode() const { return mode_; }

  // Recebe a máscara crua (buttons.h) e devolve a máscara com as direções
  // resolvidas. Os bits que não são direção passam sem alteração.
  // Tem estado (LastWin precisa saber qual direção veio por último):
  // chame uma vez por varredura, sempre em ordem.
  uint32_t apply(uint32_t raw);

 private:
  SocdMode mode_;
  uint32_t lastHorizontal_ = 0;  // btn::LEFT ou btn::RIGHT
  uint32_t lastVertical_ = 0;    // btn::UP ou btn::DOWN
  uint32_t prev_ = 0;
};

// ==========================================================================
// lib/core/src/debounce.h
// ==========================================================================
// Debounce "ansioso" (eager): a primeira mudança de um botão vale na hora,
// sem atraso; depois disso as mudanças daquele botão são ignoradas durante
// `holdoffUs`, que é quando o contato mecânico ainda está trepidando.
// Resultado: latência zero de debounce e nenhum duplo acionamento.

#include <stdint.h>

class Debouncer {
 public:
  static constexpr int kMaxButtons = 32;

  explicit Debouncer(uint32_t holdoffUs = 3000) : holdoffUs_(holdoffUs) {}

  void setHoldoff(uint32_t us) { holdoffUs_ = us; }

  // raw: máscara lida agora; nowUs: relógio em microssegundos (pode dar a
  // volta em uint32_t, a conta usa subtração sem sinal). Devolve a máscara
  // estável.
  uint32_t update(uint32_t raw, uint32_t nowUs);

  uint32_t state() const { return state_; }

 private:
  uint32_t holdoffUs_;
  uint32_t state_ = 0;
  uint32_t lastChangeUs_[kMaxButtons] = {};
  uint32_t locked_ = 0;  // bit = 1: botão ainda dentro do holdoff
};

// ==========================================================================
// lib/core/src/report.h
// ==========================================================================
// Converte a máscara de botões (já limpa pelo SOCD) no relatório HID de gamepad.

#include <stdint.h>

enum class DpadMode : uint8_t {
  Dpad = 0,        // direções no "hat" (D-pad) — padrão para jogos de luta
  LeftStick = 1,   // direções no analógico esquerdo (eixos X/Y)
  RightStick = 2,  // direções no analógico direito (eixos Z/Rz)
};

// Mesmos valores de hid_gamepad_hat_t da TinyUSB (GAMEPAD_HAT_*).
namespace hat {
constexpr uint8_t CENTER = 0, UP = 1, UP_RIGHT = 2, RIGHT = 3, DOWN_RIGHT = 4,
                  DOWN = 5, DOWN_LEFT = 6, LEFT = 7, UP_LEFT = 8;
}

struct GamepadReport {
  int8_t x = 0, y = 0;    // analógico esquerdo
  int8_t z = 0, rz = 0;   // analógico direito
  int8_t rx = 0, ry = 0;  // não usados (gatilhos analógicos)
  uint8_t hat = hat::CENTER;
  uint32_t buttons = 0;  // bit n = botão n+1 no Windows ("joy.cpl")

  bool operator==(const GamepadReport& o) const {
    return x == o.x && y == o.y && z == o.z && rz == o.rz && rx == o.rx &&
           ry == o.ry && hat == o.hat && buttons == o.buttons;
  }
  bool operator!=(const GamepadReport& o) const { return !(*this == o); }
};

// Ordem dos botões HID (estilo DirectInput/PS3, a mesma do GP2040-CE):
// 1=B3(□) 2=B1(✕) 3=B2(○) 4=B4(△) 5=L1 6=R1 7=L2 8=R2 9=S1 10=S2 11=L3 12=R3 13=A1
GamepadReport buildReport(uint32_t cleaned, DpadMode mode);

// Só as direções -> valor do hat. Espera entrada já limpa pelo SOCD;
// se ainda houver direções opostas juntas, trata cada eixo como neutro.
uint8_t directionsToHat(uint32_t cleaned);

// ==========================================================================
// lib/core/src/config.h
// ==========================================================================
// Configuração escolhida segurando botões ao conectar o cabo USB.
//
//   S1 (Select) + ←   D-pad (padrão)
//   S1 (Select) + ↓   Analógico esquerdo
//   S1 (Select) + →   Analógico direito
//   S2 (Start)  + ↑   SOCD Cima prioritário (padrão, Hitbox)
//   S2 (Start)  + ←   SOCD Neutro
//   S2 (Start)  + →   SOCD Última direção vence
//
// A escolha fica salva na flash e vale até ser trocada de novo.

#include <stdint.h>


struct Config {
  SocdMode socd = SocdMode::UpPriority;
  DpadMode dpad = DpadMode::Dpad;

  bool operator==(const Config& o) const {
    return socd == o.socd && dpad == o.dpad;
  }
};

// `held`: máscara crua dos botões segurados no boot. Altera `cfg` conforme a
// tabela acima e devolve true se algo mudou. Exige o modificador e exatamente
// uma direção, para evitar trocas acidentais.
bool applyBootCombo(uint32_t held, Config& cfg);

// Valida valores lidos da flash (podem estar corrompidos ou ser de outra versão).
bool isValid(const Config& cfg);

// ==========================================================================
// include/pins.h
// ==========================================================================
// Mapa de pinos — mantenha em sincronia com docs/pinout.md

#include <stdint.h>

namespace pins {

struct PinMap {
  uint8_t gpio;
  uint32_t button;  // máscara de bits de buttons.h
};

// Todos os GPIOs abaixo de 32: são lidos de uma vez só em GPIO_IN_REG.
constexpr PinMap kMap[] = {
    {4, btn::UP},   {5, btn::DOWN}, {6, btn::LEFT}, {7, btn::RIGHT},
    {15, btn::B1},  {16, btn::B2},  {17, btn::B3},  {18, btn::B4},
    {8, btn::R1},   {9, btn::R2},   {10, btn::L1},  {11, btn::L2},
    {12, btn::S1},  {13, btn::S2},  {14, btn::A1},  {1, btn::L3},
    {2, btn::R3},
};

constexpr size_t kCount = sizeof(kMap) / sizeof(kMap[0]);

}  // namespace pins

// ==========================================================================
// lib/core/src/socd.cpp
// ==========================================================================
namespace {

// Atualiza qual lado do eixo foi pressionado por último (borda de subida).
void trackLast(uint32_t raw, uint32_t prev, uint32_t a, uint32_t b,
               uint32_t& last) {
  const uint32_t pressed = raw & ~prev;
  if (pressed & a) last = a;
  if (pressed & b) last = b;
  // Se os dois chegaram na mesma varredura, nenhum é "último": neutro.
  if ((pressed & a) && (pressed & b)) last = 0;
}

uint32_t resolveAxis(uint32_t raw, uint32_t a, uint32_t b, uint32_t winner) {
  if ((raw & a) && (raw & b)) return winner;
  return raw & (a | b);
}

}  // namespace

uint32_t SocdCleaner::apply(uint32_t raw) {
  using namespace btn;
  trackLast(raw, prev_, LEFT, RIGHT, lastHorizontal_);
  trackLast(raw, prev_, UP, DOWN, lastVertical_);
  prev_ = raw;

  uint32_t horizontal = 0;
  uint32_t vertical = 0;
  switch (mode_) {
    case SocdMode::UpPriority:
      horizontal = resolveAxis(raw, LEFT, RIGHT, 0);
      vertical = resolveAxis(raw, UP, DOWN, UP);
      break;
    case SocdMode::Neutral:
      horizontal = resolveAxis(raw, LEFT, RIGHT, 0);
      vertical = resolveAxis(raw, UP, DOWN, 0);
      break;
    case SocdMode::LastWin:
      horizontal = resolveAxis(raw, LEFT, RIGHT, lastHorizontal_);
      vertical = resolveAxis(raw, UP, DOWN, lastVertical_);
      break;
  }
  return (raw & ~DIRECTIONS) | horizontal | vertical;
}

// ==========================================================================
// lib/core/src/debounce.cpp
// ==========================================================================
uint32_t Debouncer::update(uint32_t raw, uint32_t nowUs) {
  // Libera os botões cujo holdoff já acabou.
  for (uint32_t m = locked_; m != 0; m &= m - 1) {
    const int i = __builtin_ctz(m);
    if (static_cast<uint32_t>(nowUs - lastChangeUs_[i]) >= holdoffUs_) {
      locked_ &= ~(1u << i);
    }
  }

  const uint32_t changed = (raw ^ state_) & ~locked_;
  if (changed == 0) return state_;

  state_ ^= changed;
  if (holdoffUs_ > 0) {
    locked_ |= changed;
    for (uint32_t m = changed; m != 0; m &= m - 1) {
      lastChangeUs_[__builtin_ctz(m)] = nowUs;
    }
  }
  return state_;
}

// ==========================================================================
// lib/core/src/report.cpp
// ==========================================================================
namespace {

constexpr int8_t kAxisMax = 127;
constexpr int8_t kAxisMin = -127;

struct ButtonBit {
  uint32_t button;
  uint8_t hidBit;
};

constexpr ButtonBit kButtonOrder[] = {
    {btn::B3, 0}, {btn::B1, 1}, {btn::B2, 2},  {btn::B4, 3},  {btn::L1, 4},
    {btn::R1, 5}, {btn::L2, 6}, {btn::R2, 7},  {btn::S1, 8},  {btn::S2, 9},
    {btn::L3, 10}, {btn::R3, 11}, {btn::A1, 12},
};

// -1, 0 ou +1 num eixo (opostos juntos = 0).
int axis(uint32_t cleaned, uint32_t negative, uint32_t positive) {
  const bool n = cleaned & negative;
  const bool p = cleaned & positive;
  if (n == p) return 0;
  return p ? 1 : -1;
}

int8_t toAxis(int dir) {
  return dir > 0 ? kAxisMax : (dir < 0 ? kAxisMin : 0);
}

}  // namespace

uint8_t directionsToHat(uint32_t cleaned) {
  const int h = axis(cleaned, btn::LEFT, btn::RIGHT);
  const int v = axis(cleaned, btn::UP, btn::DOWN);  // +1 = baixo
  // Tabela [v+1][h+1]
  static constexpr uint8_t kTable[3][3] = {
      {hat::UP_LEFT, hat::UP, hat::UP_RIGHT},
      {hat::LEFT, hat::CENTER, hat::RIGHT},
      {hat::DOWN_LEFT, hat::DOWN, hat::DOWN_RIGHT},
  };
  return kTable[v + 1][h + 1];
}

GamepadReport buildReport(uint32_t cleaned, DpadMode mode) {
  GamepadReport r;
  for (const auto& b : kButtonOrder) {
    if (cleaned & b.button) r.buttons |= 1u << b.hidBit;
  }

  const int8_t ax = toAxis(axis(cleaned, btn::LEFT, btn::RIGHT));
  const int8_t ay = toAxis(axis(cleaned, btn::UP, btn::DOWN));  // cima = -127
  switch (mode) {
    case DpadMode::Dpad:
      r.hat = directionsToHat(cleaned);
      break;
    case DpadMode::LeftStick:
      r.x = ax;
      r.y = ay;
      break;
    case DpadMode::RightStick:
      r.z = ax;
      r.rz = ay;
      break;
  }
  return r;
}

// ==========================================================================
// lib/core/src/config.cpp
// ==========================================================================
namespace {
bool exactlyOne(uint32_t m) { return m != 0 && (m & (m - 1)) == 0; }
}  // namespace

bool applyBootCombo(uint32_t held, Config& cfg) {
  using namespace btn;
  const uint32_t dir = held & DIRECTIONS;
  const bool s1 = held & S1;
  const bool s2 = held & S2;
  if (s1 == s2 || !exactlyOne(dir)) return false;  // nenhum ou os dois modificadores

  const Config before = cfg;
  if (s1) {
    if (dir == LEFT) cfg.dpad = DpadMode::Dpad;
    if (dir == DOWN) cfg.dpad = DpadMode::LeftStick;
    if (dir == RIGHT) cfg.dpad = DpadMode::RightStick;
  } else {
    if (dir == UP) cfg.socd = SocdMode::UpPriority;
    if (dir == LEFT) cfg.socd = SocdMode::Neutral;
    if (dir == RIGHT) cfg.socd = SocdMode::LastWin;
  }
  return !(cfg == before);
}

bool isValid(const Config& cfg) {
  return static_cast<uint8_t>(cfg.socd) <= static_cast<uint8_t>(SocdMode::LastWin) &&
         static_cast<uint8_t>(cfg.dpad) <= static_cast<uint8_t>(DpadMode::RightStick);
}

// ==========================================================================
// src/main.cpp
// ==========================================================================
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

#include "driver/gpio.h"
#include "esp32-hal-tinyusb.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "soc/gpio_reg.h"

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
