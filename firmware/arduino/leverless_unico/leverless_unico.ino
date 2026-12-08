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
// Pinos, combos de boot, atalhos e modos SOCD: ver docs/pinout.md e README.md.

#include <Arduino.h>

#include "device/usbd_pvt.h"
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
extern "C" usbd_class_driver_t const* usbd_app_driver_get_cb(uint8_t* driver_count);

// ==========================================================================
// lib/core/src/version.h
// ==========================================================================
// Versão do firmware. Mantenha igual a firmware/VERSION.

#define FW_VERSION_MAJOR 2
#define FW_VERSION_MINOR 0
#define FW_VERSION_PATCH 0
#define FW_VERSION_STRING "2.0.0"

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

// Os valores numéricos ficam gravados na flash: não renumere.
enum class SocdMode : uint8_t {
  // Esq+Dir = neutro, Cima+Baixo = Cima (Hit Box clássico).
  UpPriority = 0,
  // Esq+Dir = neutro, Cima+Baixo = neutro. PADRÃO: o mais seguro em torneio
  // (EVO e Combo Breaker proíbem enviar direções opostas juntas).
  Neutral = 1,
  // Nos dois eixos vale a última direção pressionada ("Second Input Priority").
  LastWin = 2,
  // Nos dois eixos vale a primeira direção pressionada ("First Input Priority").
  FirstWin = 3,
  // Sem limpeza: as direções opostas passam juntas. Só para jogos que fazem
  // a própria limpeza; ILEGAL na maioria dos torneios.
  Bypass = 4,
};

constexpr SocdMode kLastSocdMode = SocdMode::Bypass;

class SocdCleaner {
 public:
  explicit SocdCleaner(SocdMode mode = SocdMode::Neutral) : mode_(mode) {}

  void setMode(SocdMode mode) {
    mode_ = mode;
    lastHorizontal_ = 0;
    lastVertical_ = 0;
    firstHorizontal_ = 0;
    firstVertical_ = 0;
    prev_ = 0;
  }
  SocdMode mode() const { return mode_; }

  // Recebe a máscara crua (buttons.h) e devolve a máscara com as direções
  // resolvidas. Os bits que não são direção passam sem alteração.
  // Tem estado (LastWin/FirstWin precisam saber a ordem das direções):
  // chame uma vez por varredura, sempre em ordem.
  uint32_t apply(uint32_t raw);

 private:
  SocdMode mode_;
  uint32_t lastHorizontal_ = 0;  // btn::LEFT ou btn::RIGHT
  uint32_t lastVertical_ = 0;    // btn::UP ou btn::DOWN
  uint32_t firstHorizontal_ = 0;  // quem já estava segurado quando o oposto chegou
  uint32_t firstVertical_ = 0;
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
// Configuração do controle: modo de saída USB, trava dos botões de menu e
// 4 perfis (SOCD, D-pad e remapeamento de botões).
//
// Combos de boot — segure ao conectar o cabo USB:
//
//   B3 sozinho           Modo HID genérico / DirectInput (padrão, PC)
//   B2 sozinho           Modo XInput (controle de Xbox 360 no PC)
//   B1 sozinho           Modo Nintendo Switch (como um HORIPAD)
//   S1 (Select) + ←      D-pad (padrão)
//   S1 (Select) + ↓      Analógico esquerdo
//   S1 (Select) + →      Analógico direito
//   S2 (Start)  + ←      SOCD Neutro (padrão, legal em torneio)
//   S2 (Start)  + ↑      SOCD Cima prioritário (Hit Box clássico)
//   S2 (Start)  + →      SOCD Última direção vence
//   S2 (Start)  + ↓      SOCD Primeira direção vence
//   S2 (Start)  + A1     SOCD Bypass (sem limpeza; ilegal em torneio)
//   S1 + S2 + A1         Volta tudo ao padrão de fábrica
//
// Com o controle ligado, os atalhos ficam em hotkeys.h.
// D-pad e SOCD valem para o perfil ativo. Tudo fica salvo na flash (NVS).

#include <stddef.h>
#include <stdint.h>


// Os valores numéricos ficam gravados na flash: não renumere.
enum class InputMode : uint8_t {
  Hid = 0,     // HID genérico (DirectInput), com configuração pelo navegador
  XInput = 1,  // controle de Xbox 360 (PC)
  Switch = 2,  // Nintendo Switch (HORIPAD/Pokken)
};
constexpr InputMode kLastInputMode = InputMode::Switch;

constexpr uint8_t kProfiles = 4;
constexpr uint8_t kButtons = 17;       // botões físicos (bits 0..16 de buttons.h)
constexpr uint8_t kNoButton = 0xFF;    // remap: botão desligado

struct Profile {
  SocdMode socd = SocdMode::Neutral;
  DpadMode dpad = DpadMode::Dpad;
  // remap[i] = botão lógico enviado quando o botão físico i é apertado.
  // Um botão físico vira no máximo UM botão lógico: regra da EVO e do
  // Combo Breaker ("um mecanismo não pode acionar vários inputs").
  uint8_t remap[kButtons];

  Profile() {
    for (uint8_t i = 0; i < kButtons; ++i) remap[i] = i;
  }
  bool operator==(const Profile& o) const;
};

struct Config {
  InputMode mode = InputMode::Hid;
  bool lockMenu = false;  // trava S1/S2/A1 (Select/Start/Home) contra pausa acidental
  uint8_t active = 0;     // perfil ativo, 0..kProfiles-1
  Profile profiles[kProfiles];

  Profile& profile() { return profiles[active]; }
  const Profile& profile() const { return profiles[active]; }
  bool operator==(const Config& o) const;
  bool operator!=(const Config& o) const { return !(*this == o); }
};

// `held`: máscara crua dos botões segurados no boot. Altera `cfg` conforme a
// tabela acima e devolve true se algo mudou. Exige combinações exatas, para
// evitar trocas acidentais.
bool applyBootCombo(uint32_t held, Config& cfg);

// Valida valores lidos da flash ou recebidos do navegador.
bool isValid(const Profile& p);
bool isValid(const Config& cfg);

// Botões físicos -> botões lógicos, conforme o perfil.
uint32_t applyRemap(uint32_t physical, const Profile& p);

// Tira S1/S2/A1 quando a trava está ligada.
uint32_t applyLock(uint32_t logical, const Config& cfg);

// ------------------------------------------------- formato binário (v1) ----
// Usado na NVS e nos relatórios de configuração (WebHID).
//   global:  [versão=1][modo][trava][perfil ativo]
//   perfil:  [socd][dpad][remap x17]
constexpr uint8_t kFormatVersion = 1;
constexpr size_t kGlobalSize = 4;
constexpr size_t kProfileSize = 2 + kButtons;
constexpr size_t kConfigSize = kGlobalSize + kProfiles * kProfileSize;

void encodeProfile(const Profile& p, uint8_t* out);           // kProfileSize bytes
bool decodeProfile(const uint8_t* in, size_t len, Profile& p);  // false = inválido
size_t encodeConfig(const Config& cfg, uint8_t* out);         // kConfigSize bytes
bool decodeConfig(const uint8_t* in, size_t len, Config& cfg);

// ==========================================================================
// lib/core/src/hotkeys.h
// ==========================================================================
// Atalhos com o controle ligado (sem reconectar o cabo).
//
// Segure S1 (Select) + S2 (Start) e aperte:
//   ←  SOCD Neutro          ↑  SOCD Cima prioritário
//   →  SOCD Última vence    ↓  SOCD Primeira vence
//   B1 / B2 / B3 / B4       Perfil 1 / 2 / 3 / 4
//   R1                      Próximo modo de D-pad (D-pad, analógico esq., dir.)
//   A1 (Home)               Liga/desliga a trava de Select/Start/Home
//
// Enquanto S1+S2 estão segurados o controle não envia nada ao jogo, e cada
// botão usado no atalho só volta a valer depois de solto: nada "vaza" para o
// jogo. A mudança é salva na flash quando S1 ou S2 é solto.
// Os atalhos leem os botões físicos, antes do remapeamento e da trava.

#include <stdint.h>


enum class Action : uint8_t {
  None,
  SocdNeutral,
  SocdUp,
  SocdLast,
  SocdFirst,
  Profile1,
  Profile2,
  Profile3,
  Profile4,
  CycleDpad,
  ToggleLock,
};

class Hotkeys {
 public:
  // `held`: máscara física já sem trepidação. Devolve a máscara que segue
  // para o jogo e, em `action`, o atalho acionado nesta varredura (borda).
  uint32_t process(uint32_t held, Action& action);

  // true enquanto S1+S2 estão segurados.
  bool layerActive() const { return layer_; }

  // true uma única vez, quando a camada de atalhos é fechada depois de ter
  // mudado algo: é a hora de salvar na flash (o jogador não está jogando).
  bool takeSaveRequest();

  void markChanged() { changed_ = true; }

 private:
  uint32_t prev_ = 0;
  uint32_t suppressed_ = 0;
  bool layer_ = false;
  bool changed_ = false;
  bool saveRequest_ = false;
};

// Aplica o atalho na configuração; devolve true se algo mudou.
bool applyAction(Action a, Config& cfg);

// ==========================================================================
// lib/core/src/consoles.h
// ==========================================================================
// Relatórios dos modos XInput (Xbox 360 no PC) e Nintendo Switch (HORIPAD).
// Só montagem de bytes: o transporte USB fica em src/.
// Mapeamento dos botões igual ao do GP2040-CE, para quem já usa outro
// leverless não precisar reaprender.

#include <stddef.h>
#include <stdint.h>


// ------------------------------------------------------------ XInput ----
//   B1=A  B2=B  B3=X  B4=Y  L1=LB  R1=RB  L2=LT  R2=RT
//   S1=Back  S2=Start  L3/R3=analógicos  A1=Guide
namespace xbtn {
constexpr uint16_t DPAD_UP = 1u << 0, DPAD_DOWN = 1u << 1, DPAD_LEFT = 1u << 2,
                   DPAD_RIGHT = 1u << 3, START = 1u << 4, BACK = 1u << 5,
                   LS = 1u << 6, RS = 1u << 7, LB = 1u << 8, RB = 1u << 9,
                   GUIDE = 1u << 10, A = 1u << 12, B = 1u << 13, X = 1u << 14,
                   Y = 1u << 15;
}

struct XInputReport {
  uint16_t buttons = 0;
  uint8_t lt = 0, rt = 0;  // gatilhos: 0 ou 255
  int16_t lx = 0, ly = 0;  // ly positivo = para cima (convenção XInput)
  int16_t rx = 0, ry = 0;

  bool operator==(const XInputReport& o) const {
    return buttons == o.buttons && lt == o.lt && rt == o.rt && lx == o.lx &&
           ly == o.ly && rx == o.rx && ry == o.ry;
  }
  bool operator!=(const XInputReport& o) const { return !(*this == o); }
};

constexpr uint8_t kXInputReportSize = 20;

XInputReport buildXInputReport(uint32_t cleaned, DpadMode mode);
// Bytes no formato do controle de Xbox 360: [0x00][0x14][botões LE]...
void packXInput(const XInputReport& r, uint8_t* out);  // kXInputReportSize bytes

// ------------------------------------------------------------ Switch ----
//   B1=B  B2=A  B3=Y  B4=X  L1=L  R1=R  L2=ZL  R2=ZR
//   S1=−  S2=+  L3/R3=analógicos  A1=Home
namespace sbtn {
constexpr uint16_t Y = 1u << 0, B = 1u << 1, A = 1u << 2, X = 1u << 3, L = 1u << 4,
                   R = 1u << 5, ZL = 1u << 6, ZR = 1u << 7, MINUS = 1u << 8,
                   PLUS = 1u << 9, LSTICK = 1u << 10, RSTICK = 1u << 11,
                   HOME = 1u << 12, CAPTURE = 1u << 13;
constexpr uint8_t HAT_CENTER = 8;  // 0 = cima, sentido horário até 7
}

struct SwitchReport {
  uint16_t buttons = 0;
  uint8_t hat = sbtn::HAT_CENTER;
  uint8_t lx = 0x80, ly = 0x80, rx = 0x80, ry = 0x80;  // 0x00 = cima/esquerda

  bool operator==(const SwitchReport& o) const {
    return buttons == o.buttons && hat == o.hat && lx == o.lx && ly == o.ly &&
           rx == o.rx && ry == o.ry;
  }
  bool operator!=(const SwitchReport& o) const { return !(*this == o); }
};

constexpr uint8_t kSwitchReportSize = 8;

SwitchReport buildSwitchReport(uint32_t cleaned, DpadMode mode);
void packSwitch(const SwitchReport& r, uint8_t* out);  // kSwitchReportSize bytes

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

// --- Extras opcionais (GPIOs livres da placa de expansão) -----------------
// Use -1 para desligar um recurso.

// LED RGB (WS2812) da própria DevKit: mostra o modo. YD-ESP32-S3: GPIO48.
constexpr int kStatusLed = 48;

// Fita de LEDs WS2812 por botão (um LED embaixo de cada botão, na ordem de
// kMap acima): acende o botão apertado.
constexpr int kLedStrip = 21;

// Display OLED SSD1306 128x64 I2C (endereço 0x3C). Detectado no boot: sem
// display ligado, nada acontece.
constexpr int kOledSda = 41;
constexpr int kOledScl = 42;

// Pulso de medição de latência (só com -D MEDIR_LATENCIA): fica em nível alto
// por ~100 us quando um relatório com mudança é entregue à USB.
constexpr int kLatencyPin = 47;

}  // namespace pins

// ==========================================================================
// src/usb_saida.h
// ==========================================================================
// Saída USB nos três modos (HID genérico, XInput e Switch) e o canal de
// configuração pelo navegador (WebHID, só no modo HID).

#include <stdint.h>


// Monta os descritores do modo escolhido e liga a pilha USB.
void usbBegin(InputMode mode);

// Envia o estado dos botões já limpos pelo SOCD. Só manda quando muda;
// devolve true se um relatório novo foi entregue à USB nesta chamada.
bool usbSend(uint32_t cleaned, DpadMode dpad);

// --- Configuração pelo navegador -----------------------------------------
// Os relatórios de configuração chegam na tarefa da USB; o loop principal
// aplica quando for seguro. `usbPublishConfig` deixa a configuração atual
// visível para a página; `usbTakeConfig` entrega uma configuração nova
// recebida da página (true) e diz se é preciso reiniciar.
void usbPublishConfig(const Config& cfg);
bool usbTakeConfig(Config& out, bool& reboot);

// ==========================================================================
// src/leds.h
// ==========================================================================
// LED RGB de status da DevKit e fita WS2812 opcional (um LED por botão),
// pelo periférico RMT do ESP32-S3 (API do núcleo, sem biblioteca externa).

#include <stdint.h>


void ledsBegin();

// Chame a cada volta do loop; só transmite quando algo muda, e sem esperar
// (a transmissão da fita roda em segundo plano no RMT).
// `physical`: botões físicos segurados; `hotkeyLayer`: S1+S2 segurados.
void ledsUpdate(const Config& cfg, uint32_t physical, bool hotkeyLayer);

// ==========================================================================
// src/oled.h
// ==========================================================================
// Display OLED SSD1306 128x64 (I2C, 0x3C) opcional: mostra modo, SOCD,
// perfil, trava e os botões apertados. Roda numa tarefa de baixa prioridade
// no núcleo 0, longe do loop de leitura (núcleo 1): a transferência I2C de
// um quadro (~25 ms) nunca atrasa o controle.

#include <stdint.h>


// Procura o display; sem display, os outros oled* não fazem nada.
bool oledBegin();

// Copia o estado para a tarefa do display (barato: só copia e marca).
void oledUpdate(const Config& cfg, uint32_t physical);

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

// Lado do eixo que já estava segurado antes do oposto (0 = nenhum, ou os
// dois chegaram juntos).
void trackFirst(uint32_t raw, uint32_t prev, uint32_t a, uint32_t b,
                uint32_t& first) {
  const bool ha = raw & a;
  const bool hb = raw & b;
  if (ha && !hb) first = a;
  else if (hb && !ha) first = b;
  else if (!ha && !hb) first = 0;
  else if (!(prev & (a | b))) first = 0;  // os dois na mesma varredura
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
  trackFirst(raw, prev_, LEFT, RIGHT, firstHorizontal_);
  trackFirst(raw, prev_, UP, DOWN, firstVertical_);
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
    case SocdMode::FirstWin:
      horizontal = resolveAxis(raw, LEFT, RIGHT, firstHorizontal_);
      vertical = resolveAxis(raw, UP, DOWN, firstVertical_);
      break;
    case SocdMode::Bypass:
      return raw;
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

bool Profile::operator==(const Profile& o) const {
  if (socd != o.socd || dpad != o.dpad) return false;
  for (uint8_t i = 0; i < kButtons; ++i)
    if (remap[i] != o.remap[i]) return false;
  return true;
}

bool Config::operator==(const Config& o) const {
  if (mode != o.mode || lockMenu != o.lockMenu || active != o.active) return false;
  for (uint8_t i = 0; i < kProfiles; ++i)
    if (!(profiles[i] == o.profiles[i])) return false;
  return true;
}

bool applyBootCombo(uint32_t held, Config& cfg) {
  const Config before = cfg;

  if (held == (btn::S1 | btn::S2 | btn::A1)) {
    cfg = Config{};
    return cfg != before;
  }
  if (held == btn::B3) cfg.mode = InputMode::Hid;
  if (held == btn::B2) cfg.mode = InputMode::XInput;
  if (held == btn::B1) cfg.mode = InputMode::Switch;
  if (held == (btn::S2 | btn::A1)) cfg.profile().socd = SocdMode::Bypass;

  const uint32_t dir = held & btn::DIRECTIONS;
  const uint32_t rest = held & ~btn::DIRECTIONS;
  if (exactlyOne(dir) && (rest == btn::S1 || rest == btn::S2)) {
    Profile& p = cfg.profile();
    if (rest == btn::S1) {
      if (dir == btn::LEFT) p.dpad = DpadMode::Dpad;
      if (dir == btn::DOWN) p.dpad = DpadMode::LeftStick;
      if (dir == btn::RIGHT) p.dpad = DpadMode::RightStick;
    } else {
      if (dir == btn::LEFT) p.socd = SocdMode::Neutral;
      if (dir == btn::UP) p.socd = SocdMode::UpPriority;
      if (dir == btn::RIGHT) p.socd = SocdMode::LastWin;
      if (dir == btn::DOWN) p.socd = SocdMode::FirstWin;
    }
  }
  return cfg != before;
}

bool isValid(const Profile& p) {
  if (static_cast<uint8_t>(p.socd) > static_cast<uint8_t>(kLastSocdMode)) return false;
  if (static_cast<uint8_t>(p.dpad) > static_cast<uint8_t>(DpadMode::RightStick)) return false;
  for (uint8_t i = 0; i < kButtons; ++i)
    if (p.remap[i] >= kButtons && p.remap[i] != kNoButton) return false;
  return true;
}

bool isValid(const Config& cfg) {
  if (static_cast<uint8_t>(cfg.mode) > static_cast<uint8_t>(kLastInputMode)) return false;
  if (cfg.active >= kProfiles) return false;
  for (const auto& p : cfg.profiles)
    if (!isValid(p)) return false;
  return true;
}

uint32_t applyRemap(uint32_t physical, const Profile& p) {
  uint32_t logical = 0;
  for (uint8_t i = 0; i < kButtons; ++i) {
    if ((physical & (1u << i)) && p.remap[i] != kNoButton) logical |= 1u << p.remap[i];
  }
  return logical;
}

uint32_t applyLock(uint32_t logical, const Config& cfg) {
  return cfg.lockMenu ? logical & ~(btn::S1 | btn::S2 | btn::A1) : logical;
}

void encodeProfile(const Profile& p, uint8_t* out) {
  out[0] = static_cast<uint8_t>(p.socd);
  out[1] = static_cast<uint8_t>(p.dpad);
  for (uint8_t i = 0; i < kButtons; ++i) out[2 + i] = p.remap[i];
}

bool decodeProfile(const uint8_t* in, size_t len, Profile& p) {
  if (len < kProfileSize) return false;
  Profile tmp;
  tmp.socd = static_cast<SocdMode>(in[0]);
  tmp.dpad = static_cast<DpadMode>(in[1]);
  for (uint8_t i = 0; i < kButtons; ++i) tmp.remap[i] = in[2 + i];
  if (!isValid(tmp)) return false;
  p = tmp;
  return true;
}

size_t encodeConfig(const Config& cfg, uint8_t* out) {
  out[0] = kFormatVersion;
  out[1] = static_cast<uint8_t>(cfg.mode);
  out[2] = cfg.lockMenu ? 1 : 0;
  out[3] = cfg.active;
  for (uint8_t i = 0; i < kProfiles; ++i)
    encodeProfile(cfg.profiles[i], out + kGlobalSize + i * kProfileSize);
  return kConfigSize;
}

bool decodeConfig(const uint8_t* in, size_t len, Config& cfg) {
  if (len < kConfigSize || in[0] != kFormatVersion || in[2] > 1) return false;
  Config tmp;
  tmp.mode = static_cast<InputMode>(in[1]);
  tmp.lockMenu = in[2] == 1;
  tmp.active = in[3];
  for (uint8_t i = 0; i < kProfiles; ++i) {
    if (!decodeProfile(in + kGlobalSize + i * kProfileSize, kProfileSize, tmp.profiles[i]))
      return false;
  }
  if (!isValid(tmp)) return false;
  cfg = tmp;
  return true;
}

// ==========================================================================
// lib/core/src/hotkeys.cpp
// ==========================================================================
namespace {

struct Binding {
  uint32_t button;
  Action action;
};

constexpr Binding kBindings[] = {
    {btn::LEFT, Action::SocdNeutral}, {btn::UP, Action::SocdUp},
    {btn::RIGHT, Action::SocdLast},   {btn::DOWN, Action::SocdFirst},
    {btn::B1, Action::Profile1},      {btn::B2, Action::Profile2},
    {btn::B3, Action::Profile3},      {btn::B4, Action::Profile4},
    {btn::R1, Action::CycleDpad},     {btn::A1, Action::ToggleLock},
};

}  // namespace

uint32_t Hotkeys::process(uint32_t held, Action& action) {
  action = Action::None;
  const bool layer = (held & btn::S1) && (held & btn::S2);

  if (layer) {
    const uint32_t pressed = held & ~prev_;
    for (const auto& b : kBindings) {
      if (pressed & b.button) {
        action = b.action;
        break;  // um atalho por varredura
      }
    }
    suppressed_ = held;  // tudo o que está segurado fica fora do jogo
    layer_ = true;
    prev_ = held;
    return 0;
  }

  if (layer_) {  // acabou de sair da camada
    layer_ = false;
    if (changed_) {
      saveRequest_ = true;
      changed_ = false;
    }
  }
  suppressed_ &= held;  // botão solto volta a valer
  prev_ = held;
  return held & ~suppressed_;
}

bool Hotkeys::takeSaveRequest() {
  const bool r = saveRequest_;
  saveRequest_ = false;
  return r;
}

bool applyAction(Action a, Config& cfg) {
  const Config before = cfg;
  Profile& p = cfg.profile();
  switch (a) {
    case Action::None:
      break;
    case Action::SocdNeutral:
      p.socd = SocdMode::Neutral;
      break;
    case Action::SocdUp:
      p.socd = SocdMode::UpPriority;
      break;
    case Action::SocdLast:
      p.socd = SocdMode::LastWin;
      break;
    case Action::SocdFirst:
      p.socd = SocdMode::FirstWin;
      break;
    case Action::Profile1:
    case Action::Profile2:
    case Action::Profile3:
    case Action::Profile4:
      cfg.active = static_cast<uint8_t>(static_cast<uint8_t>(a) -
                                        static_cast<uint8_t>(Action::Profile1));
      break;
    case Action::CycleDpad:
      p.dpad = static_cast<DpadMode>((static_cast<uint8_t>(p.dpad) + 1) % 3);
      break;
    case Action::ToggleLock:
      cfg.lockMenu = !cfg.lockMenu;
      break;
  }
  return cfg != before;
}

// ==========================================================================
// lib/core/src/consoles.cpp
// ==========================================================================
namespace {

struct Map16 {
  uint32_t button;
  uint16_t bit;
};

constexpr Map16 kXInputMap[] = {
    {btn::B1, xbtn::A},      {btn::B2, xbtn::B},     {btn::B3, xbtn::X},
    {btn::B4, xbtn::Y},      {btn::L1, xbtn::LB},    {btn::R1, xbtn::RB},
    {btn::S1, xbtn::BACK},   {btn::S2, xbtn::START}, {btn::L3, xbtn::LS},
    {btn::R3, xbtn::RS},     {btn::A1, xbtn::GUIDE},
};

constexpr Map16 kSwitchMap[] = {
    {btn::B1, sbtn::B},      {btn::B2, sbtn::A},       {btn::B3, sbtn::Y},
    {btn::B4, sbtn::X},      {btn::L1, sbtn::L},       {btn::R1, sbtn::R},
    {btn::L2, sbtn::ZL},     {btn::R2, sbtn::ZR},      {btn::S1, sbtn::MINUS},
    {btn::S2, sbtn::PLUS},   {btn::L3, sbtn::LSTICK},  {btn::R3, sbtn::RSTICK},
    {btn::A1, sbtn::HOME},
};

template <size_t N>
uint16_t mapButtons(uint32_t cleaned, const Map16 (&map)[N]) {
  uint16_t out = 0;
  for (const auto& m : map)
    if (cleaned & m.button) out |= m.bit;
  return out;
}

// -1, 0 ou +1 (opostos juntos = 0, mesmo no modo Bypass: analógico não
// tem como representar os dois lados).
int axisDir(uint32_t cleaned, uint32_t negative, uint32_t positive) {
  const bool n = cleaned & negative;
  const bool p = cleaned & positive;
  if (n == p) return 0;
  return p ? 1 : -1;
}

int16_t toXAxis(int dir) { return dir > 0 ? 32767 : (dir < 0 ? -32768 : 0); }
uint8_t toSwitchAxis(int dir) { return dir > 0 ? 0xFF : (dir < 0 ? 0x00 : 0x80); }

}  // namespace

XInputReport buildXInputReport(uint32_t cleaned, DpadMode mode) {
  XInputReport r;
  r.buttons = mapButtons(cleaned, kXInputMap);
  r.lt = (cleaned & btn::L2) ? 255 : 0;
  r.rt = (cleaned & btn::R2) ? 255 : 0;

  const int h = axisDir(cleaned, btn::LEFT, btn::RIGHT);
  const int up = axisDir(cleaned, btn::DOWN, btn::UP);  // XInput: +Y = cima
  switch (mode) {
    case DpadMode::Dpad:
      // Bits independentes: no modo Bypass os opostos passam juntos, como pedido.
      if (cleaned & btn::UP) r.buttons |= xbtn::DPAD_UP;
      if (cleaned & btn::DOWN) r.buttons |= xbtn::DPAD_DOWN;
      if (cleaned & btn::LEFT) r.buttons |= xbtn::DPAD_LEFT;
      if (cleaned & btn::RIGHT) r.buttons |= xbtn::DPAD_RIGHT;
      break;
    case DpadMode::LeftStick:
      r.lx = toXAxis(h);
      r.ly = toXAxis(up);
      break;
    case DpadMode::RightStick:
      r.rx = toXAxis(h);
      r.ry = toXAxis(up);
      break;
  }
  return r;
}

void packXInput(const XInputReport& r, uint8_t* out) {
  for (uint8_t i = 0; i < kXInputReportSize; ++i) out[i] = 0;
  out[0] = 0x00;  // tipo de mensagem: entradas
  out[1] = kXInputReportSize;
  out[2] = r.buttons & 0xFF;
  out[3] = r.buttons >> 8;
  out[4] = r.lt;
  out[5] = r.rt;
  const int16_t axes[4] = {r.lx, r.ly, r.rx, r.ry};
  for (int i = 0; i < 4; ++i) {
    const uint16_t v = static_cast<uint16_t>(axes[i]);
    out[6 + 2 * i] = v & 0xFF;
    out[7 + 2 * i] = v >> 8;
  }
}

SwitchReport buildSwitchReport(uint32_t cleaned, DpadMode mode) {
  SwitchReport r;
  r.buttons = mapButtons(cleaned, kSwitchMap);

  const int h = axisDir(cleaned, btn::LEFT, btn::RIGHT);
  const int v = axisDir(cleaned, btn::UP, btn::DOWN);  // +1 = baixo
  switch (mode) {
    case DpadMode::Dpad: {
      const uint8_t hatValue = directionsToHat(cleaned);  // 0 = centro, 1 = cima...
      r.hat = hatValue == hat::CENTER ? sbtn::HAT_CENTER : hatValue - 1;
      break;
    }
    case DpadMode::LeftStick:
      r.lx = toSwitchAxis(h);
      r.ly = toSwitchAxis(v);
      break;
    case DpadMode::RightStick:
      r.rx = toSwitchAxis(h);
      r.ry = toSwitchAxis(v);
      break;
  }
  return r;
}

void packSwitch(const SwitchReport& r, uint8_t* out) {
  out[0] = r.buttons & 0xFF;
  out[1] = r.buttons >> 8;
  out[2] = r.hat;
  out[3] = r.lx;
  out[4] = r.ly;
  out[5] = r.rx;
  out[6] = r.ry;
  out[7] = 0;  // byte de fabricante
}

// ==========================================================================
// src/usb_saida.cpp
// ==========================================================================
// Só TinyUSB direto (a que vem no núcleo Arduino-ESP32): nada das classes
// USBHID/USBHIDGamepad. O XInput é um driver de classe próprio, registrado
// por usbd_app_driver_get_cb (símbolo fraco da TinyUSB), como no GP2040-CE.

#include <Arduino.h>
#include <string.h>

#include "device/usbd_pvt.h"
#include "esp32-hal-tinyusb.h"
#include "esp_mac.h"
#include "freertos/FreeRTOS.h"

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
//   2  info:    [protocolo=1][versão x3][modo][trava][perfil ativo][nº perfis]
//   3..6 perfil 1..4: [socd][dpad][remap x17]
//   7  comando: 1 = aplicar e salvar, 2 = salvar e reiniciar,
//               3 = padrão de fábrica e reiniciar
constexpr uint8_t kIdGamepad = 1;
constexpr uint8_t kIdInfo = 2;
constexpr uint8_t kIdProfile0 = 3;
constexpr uint8_t kIdCommand = kIdProfile0 + kProfiles;
constexpr uint8_t kInfoSize = 8;
constexpr uint8_t kProtocol = 1;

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
                                     kProfiles};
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

// ==========================================================================
// src/leds.cpp
// ==========================================================================
#include <Arduino.h>


namespace {

struct Rgb {
  uint8_t r, g, b;
  bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }

  // Métodos estáticos (e não funções soltas): o pré-processador da Arduino
  // IDE não cria protótipos para eles antes de Rgb existir.
  static Rgb forMode(InputMode m);
  static Rgb forStatus(const Config& cfg, bool layer);
};

// Brilho baixo: o LED da DevKit fica dentro do case e não precisa ofuscar.
Rgb Rgb::forMode(InputMode m) {
  switch (m) {
    case InputMode::Hid:
      return {0, 0, 24};  // azul
    case InputMode::XInput:
      return {0, 24, 0};  // verde
    case InputMode::Switch:
      return {24, 0, 0};  // vermelho
  }
  return {0, 0, 0};
}

Rgb Rgb::forStatus(const Config& cfg, bool layer) {
  if (layer) return {24, 24, 24};          // branco: camada de atalhos
  if (cfg.lockMenu) return {24, 10, 0};    // laranja: Select/Start/Home travados
  return forMode(cfg.mode);
}

// --- fita WS2812 pelo RMT (10 MHz: 1 tique = 0,1 us) ---------------------
constexpr int kStripLeds = static_cast<int>(pins::kCount);
rmt_data_t gStrip[kStripLeds * 24];
bool gStripOk = false;
uint32_t gStripShown = 0xFFFFFFFF;
InputMode gStripMode = InputMode::Hid;

void setPixel(int i, uint8_t r, uint8_t g, uint8_t b) {
  const uint32_t grb = (uint32_t(g) << 16) | (uint32_t(r) << 8) | b;  // ordem WS2812
  for (int bit = 0; bit < 24; ++bit) {
    const bool one = grb & (1u << (23 - bit));
    rmt_data_t& d = gStrip[i * 24 + bit];
    d.level0 = 1;
    d.duration0 = one ? 8 : 4;  // 0,8 us / 0,4 us em nível alto
    d.level1 = 0;
    d.duration1 = one ? 4 : 8;
  }
}

Rgb gLastStatus = {1, 2, 3};

}  // namespace

void ledsBegin() {
  if (pins::kLedStrip >= 0) {
    gStripOk = rmtInit(pins::kLedStrip, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 10000000);
  }
}

void ledsUpdate(const Config& cfg, uint32_t physical, bool hotkeyLayer) {
  if (pins::kStatusLed >= 0) {
    const Rgb c = Rgb::forStatus(cfg, hotkeyLayer);
    if (!(c == gLastStatus)) {
      rgbLedWrite(pins::kStatusLed, c.r, c.g, c.b);  // raro: só quando muda
      gLastStatus = c;
    }
  }

  if (!gStripOk) return;
  if (physical == gStripShown && cfg.mode == gStripMode) return;
  if (!rmtTransmitCompleted(pins::kLedStrip)) return;  // tenta na próxima volta
  const Rgb idle = Rgb::forMode(cfg.mode);
  for (int i = 0; i < kStripLeds; ++i) {
    const bool on = physical & pins::kMap[i].button;
    if (on) setPixel(i, 90, 90, 90);
    else setPixel(i, idle.r, idle.g, idle.b);
  }
  if (rmtWriteAsync(pins::kLedStrip, gStrip, kStripLeds * 24)) {
    gStripShown = physical;
    gStripMode = cfg.mode;
  }
}

// ==========================================================================
// src/oled.cpp
// ==========================================================================
#include <Arduino.h>
#include <Wire.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace {

constexpr uint8_t kAddr = 0x3C;
constexpr int kW = 128, kH = 64;
uint8_t gFb[kW * kH / 8];

// Fonte 5x7 (colunas, bit 0 em cima), só os caracteres usados.
constexpr char kGlyphs[] = " -./0123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZ";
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
    {0x61, 0x51, 0x49, 0x45, 0x43},
};
static_assert(sizeof(kFont) / sizeof(kFont[0]) == sizeof(kGlyphs) - 1, "fonte incompleta");

void pixel(int x, int y) {
  if (x >= 0 && x < kW && y >= 0 && y < kH) gFb[(y / 8) * kW + x] |= 1u << (y % 8);
}

void text(int x, int y, const char* s) {
  for (; *s; ++s, x += 6) {
    const char* g = strchr(kGlyphs, *s);
    const int idx = g ? static_cast<int>(g - kGlyphs) : 0;
    for (int c = 0; c < 5; ++c)
      for (int r = 0; r < 7; ++r)
        if (kFont[idx][c] & (1u << r)) pixel(x + c, y + r);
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

const char* socdName(SocdMode m) {
  switch (m) {
    case SocdMode::UpPriority: return "CIMA";
    case SocdMode::Neutral: return "NEUTRO";
    case SocdMode::LastWin: return "ULTIMA";
    case SocdMode::FirstWin: return "PRIMEIRA";
    case SocdMode::Bypass: return "BYPASS";
  }
  return "?";
}

const char* modeName(InputMode m) {
  switch (m) {
    case InputMode::Hid: return "HID";
    case InputMode::XInput: return "XINPUT";
    case InputMode::Switch: return "SWITCH";
  }
  return "?";
}

const char* dpadName(DpadMode m) {
  switch (m) {
    case DpadMode::Dpad: return "DPAD";
    case DpadMode::LeftStick: return "ANALOG E";
    case DpadMode::RightStick: return "ANALOG D";
  }
  return "?";
}

struct Snapshot {
  Config cfg;
  uint32_t physical = 0;
};

portMUX_TYPE gOledMux = portMUX_INITIALIZER_UNLOCKED;
Snapshot gOledShared;
volatile bool gDirty = true;
bool gPresent = false;

void draw(const Config& cfg, uint32_t physical) {
  memset(gFb, 0, sizeof(gFb));
  char line[24];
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
      draw(s.cfg, s.physical);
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

// ==========================================================================
// src/main.cpp
// ==========================================================================
// Leverless arcade controller — ESP32-S3, USB com fio.
//
// Fluxo por varredura:
//   GPIO cru -> debounce -> atalhos (S1+S2) -> remapeamento -> trava de menu
//   -> limpeza SOCD -> relatório USB (HID, XInput ou Switch)
// A lógica fica em lib/core (testada no PC com `pio test -e native`); aqui só
// fica o que depende do hardware.
//
// Só APIs nativas do ESP-IDF e da TinyUSB que já vêm no núcleo Arduino:
//   - USB:   TinyUSB direto (usb_saida.cpp; XInput com driver de classe próprio)
//   - NVS:   nvs_open / nvs_get_blob / nvs_set_blob
//   - GPIO:  gpio_config + leitura única de GPIO_IN_REG
//   - LEDs:  RMT do núcleo (rgbLedWrite / rmtWriteAsync)
//   - OLED:  Wire do núcleo, numa tarefa separada
//   - tempo: esp_timer_get_time
// Log pela classe Serial (porta "UART", 115200).
//
// Sem turbo nem macros de propósito: são proibidos pela EVO, Capcom Pro Tour,
// Tekken World Tour e Combo Breaker. Um botão físico aciona no máximo um
// botão do jogo.

#include <Arduino.h>

#include "driver/gpio.h"
#include "esp_timer.h"
#include "nvs.h"
#include "soc/gpio_reg.h"

namespace {

constexpr uint32_t kDebounceUs = 3000;  // 0 desliga o debounce
constexpr const char* kNvsNamespace = "leverless";

Debouncer debouncer(kDebounceUs);
SocdCleaner socd;
Hotkeys hotkeys;
Config config;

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
  uint8_t blob[kConfigSize];
  size_t len = sizeof(blob);
  if (nvs_get_blob(h, "cfg", blob, &len) == ESP_OK) {
    decodeConfig(blob, len, config);  // se inválido, fica o padrão
  } else {
    // Firmware 1.x guardava só SOCD e D-pad: leva para o perfil 1.
    Config migrated;
    uint8_t v;
    if (nvs_get_u8(h, "socd", &v) == ESP_OK)
      migrated.profiles[0].socd = static_cast<SocdMode>(v);
    if (nvs_get_u8(h, "dpad", &v) == ESP_OK)
      migrated.profiles[0].dpad = static_cast<DpadMode>(v);
    if (isValid(migrated)) config = migrated;
  }
  nvs_close(h);
}

void saveConfig() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return;
  uint8_t blob[kConfigSize];
  encodeConfig(config, blob);
  nvs_set_blob(h, "cfg", blob, sizeof(blob));
  nvs_erase_key(h, "socd");  // chaves do formato antigo
  nvs_erase_key(h, "dpad");
  nvs_commit(h);
  nvs_close(h);
}

void logConfig(const char* why) {
  const Profile& p = config.profile();
  Serial.printf("leverless %s: %s modo=%u perfil=%u socd=%u dpad=%u trava=%u\n",
                FW_VERSION_STRING, why, static_cast<unsigned>(config.mode),
                config.active + 1u, static_cast<unsigned>(p.socd),
                static_cast<unsigned>(p.dpad), config.lockMenu ? 1u : 0u);
}

// Chamado quando a configuração muda com o controle ligado.
void configChanged() {
  socd.setMode(config.profile().socd);
  usbPublishConfig(config);
}

// ------------------------------------------------------ medir latência ----
// Com -D MEDIR_LATENCIA: pulso no pino kLatencyPin a cada relatório com
// mudança (para osciloscópio ou LED + câmera) e estatística do loop no log.
#ifdef MEDIR_LATENCIA
uint32_t gLoops = 0, gMaxGapUs = 0, gLastLoopUs = 0, gLastLogUs = 0;
void latencyBegin() {
  pinMode(pins::kLatencyPin, OUTPUT);
  digitalWrite(pins::kLatencyPin, LOW);
}
void latencyLoop(uint32_t now, bool sent) {
  if (sent) {
    REG_WRITE(GPIO_OUT1_W1TS_REG, 1u << (pins::kLatencyPin - 32));
    esp_rom_delay_us(100);
    REG_WRITE(GPIO_OUT1_W1TC_REG, 1u << (pins::kLatencyPin - 32));
  }
  if (gLastLoopUs && now - gLastLoopUs > gMaxGapUs) gMaxGapUs = now - gLastLoopUs;
  gLastLoopUs = now;
  ++gLoops;
  if (now - gLastLogUs >= 5000000) {
    Serial.printf("latencia: %lu voltas/s, maior intervalo %lu us\n",
                  static_cast<unsigned long>(gLoops / 5), static_cast<unsigned long>(gMaxGapUs));
    gLoops = gMaxGapUs = 0;
    gLastLogUs = now;
  }
}
static_assert(pins::kLatencyPin >= 32, "o pulso usa os registradores GPIO_OUT1 (pinos 32+)");
#else
void latencyBegin() {}
void latencyLoop(uint32_t, bool) {}
#endif

}  // namespace

void setup() {
  Serial.begin(115200);  // log pela porta "UART"

  initGpio();
  esp_rom_delay_us(5000);  // pull-ups estabilizarem antes de ler os combos de boot

  loadConfig();
  if (applyBootCombo(readRaw(), config)) {
    saveConfig();
    logConfig("combo de boot salvo");
  } else {
    logConfig("boot");
  }
  socd.setMode(config.profile().socd);
  usbPublishConfig(config);

  ledsBegin();
  if (oledBegin()) Serial.println("leverless: display OLED encontrado");
  latencyBegin();

  usbBegin(config.mode);
}

void loop() {
  const uint32_t now = static_cast<uint32_t>(esp_timer_get_time());
  const uint32_t physical = debouncer.update(readRaw(), now);

  Action action;
  const uint32_t passed = hotkeys.process(physical, action);
  if (action != Action::None && applyAction(action, config)) {
    hotkeys.markChanged();
    configChanged();
  }
  // Salva só quando a camada de atalhos fecha: a escrita na flash leva alguns
  // milissegundos e nessa hora o jogador está soltando os botões.
  if (hotkeys.takeSaveRequest()) {
    saveConfig();
    logConfig("atalho salvo");
  }

  // Configuração vinda da página web (WebHID).
  Config fromWeb;
  bool reboot = false;
  if (usbTakeConfig(fromWeb, reboot)) {
    config = fromWeb;
    saveConfig();
    configChanged();
    logConfig("configuração web salva");
    if (reboot) {
      Serial.flush();
      esp_restart();  // modo USB novo só vale depois de enumerar de novo
    }
  }

  const Profile& p = config.profile();
  const uint32_t logical = applyLock(applyRemap(passed, p), config);
  const bool sent = usbSend(socd.apply(logical), p.dpad);

  ledsUpdate(config, physical, hotkeys.layerActive());
  oledUpdate(config, physical);
  latencyLoop(now, sent);
}
