// Leverless arcade controller — ESP32-S3-DevKitC-1, USB HID com fio.
// Versão para a Arduino IDE (2.x), tudo num arquivo só. ARQUIVO GERADO por arduino/gerar_sketch.py
// a partir de firmware/src/main.cpp: edite lá e gere de novo.
//
// Configuração na Arduino IDE:
//   - Gerenciador de placas: "esp32" da Espressif Systems, versão 4.0.0
//     (arduino-cli: esp32:esp32@4.0.0, o mesmo framework do espressif32 9.0.0
//     do PlatformIO; é a versão testada no CI)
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
// Escritos IGUAIS às definições (nomes de parâmetro inclusive, numa linha
// só): a Arduino IDE só deixa de gerar o protótipo dela quando o texto bate,
// e o dela sai errado para "T const*" e antes dos tipos do núcleo.
void setup();
void loop();
uint8_t const* tud_hid_descriptor_report_cb(uint8_t);
uint16_t tud_hid_get_report_cb(uint8_t, uint8_t id, hid_report_type_t type, uint8_t* buf, uint16_t len);
void tud_hid_set_report_cb(uint8_t, uint8_t id, hid_report_type_t type, uint8_t const* buf, uint16_t len);
void tud_hid_report_complete_cb(uint8_t, uint8_t const*, uint16_t);
void tud_event_hook_cb(uint8_t rhport, uint32_t eventid, bool in_isr);
extern "C" usbd_class_driver_t const* usbd_app_driver_get_cb(uint8_t* count);

// Includes de todos os módulos (ver gerar_sketch.py).
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include "device/dcd.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "soc/gpio_reg.h"
#include <Wire.h>
#include <math.h>
#include <unistd.h>
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "lwip/sockets.h"
#include "nvs.h"
#include "bootloader_random.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_app_desc.h"
#include "esp_arduino_version.h"
#include "esp_core_dump.h"
#include "esp_intr_alloc.h"
#include "esp_partition.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "soc/io_mux_reg.h"

// ==========================================================================
// lib/core/src/version.h
// ==========================================================================
// Versão do firmware. Mantenha igual a firmware/VERSION.

#define FW_VERSION_MAJOR 2
#define FW_VERSION_MINOR 1
#define FW_VERSION_PATCH 0
#define FW_VERSION_STRING "2.1.0"

// Identificação do commit (R2-P2.41): `git describe --tags --dirty --always`,
// até 24 letras, posto por firmware/tools/build_id.py (extra_script do
// PlatformIO) como -DFW_BUILD="...". Sem o script (testes nativos, Arduino
// IDE) fica "sem-git". Aparece no log, no relatório 10, no JSON do Wi-Fi e na
// tela Sobre: diferencia a release do build local que também se diz 2.1.0.
#ifndef FW_BUILD
#define FW_BUILD "sem-git"
#endif

// ==========================================================================
// lib/core/src/buttons.h
// ==========================================================================
// Botões como máscara de bits (1 = pressionado). Sem dependência de Arduino.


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
constexpr uint32_t ALL = (1u << 17) - 1;  // os 17 botões físicos

// Botão virtual (não existe fisicamente): Capture do Switch, gerado pela
// camada de atalhos S1+S2+R3 (hotkeys.h). Entra na máscara lógica depois do
// remapeamento; só o relatório do Switch o usa.
constexpr uint32_t CAPTURE = 1u << 17;
}  // namespace btn

// ==========================================================================
// lib/core/src/socd.h
// ==========================================================================
// Limpeza SOCD (Simultaneous Opposing Cardinal Directions).
// Num leverless dá para apertar Esquerda+Direita ao mesmo tempo; o jogo
// precisa receber uma direção válida. Este módulo resolve o conflito.


// Os valores numéricos ficam gravados na flash: não renumere.
//
// Regulamentos mudam por evento e por ano: nada de "legal em torneio"
// genérico. A tabela por jogo-alvo fica em ruleset.h (a mesma de
// docs/regras.json e docs/torneio.md). Resumo (dez/2026):
//   SF6 (CPT 2026 v2.00, Anexo C 4.2.3; vale nas Premiers: EVO, Combo
//     Breaker, EVO Japan...) .. só Neutro (o Bypass passaria pelo CPT, mas
//                               a EVO o proíbe); 4 direções proibido
//   Tekken 8 (TWT/EWC 2026) .... Cima prioritário
//   2XKO ....................... Neutro ou Cima prioritário
//   Fatal Fury CotW (SWC 2026) . Neutro ou Bypass (Cima prioritário não)
//   Outros SNK (SWC 2026) ...... Neutro, Bypass ou Cima prioritário
//   Outros jogos na EVO ........ tudo menos Bypass
// Na UI, o rótulo curto é "Neutro (padrão; veja docs/torneio.md)".
enum class SocdMode : uint8_t {
  // Esq+Dir = neutro, Cima+Baixo = Cima (Hit Box clássico).
  UpPriority = 0,
  // Esq+Dir = neutro, Cima+Baixo = neutro. PADRÃO de fábrica.
  Neutral = 1,
  // Nos dois eixos vale a última direção pressionada ("Second Input Priority").
  LastWin = 2,
  // Nos dois eixos vale a primeira direção pressionada ("First Input Priority").
  FirstWin = 3,
  // Sem limpeza: as direções opostas passam juntas. Só para jogos que fazem
  // a própria limpeza. Proibido na EVO. No modo Switch vira Neutro na saída
  // (effectiveSocd em config.h).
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
// lib/core/src/ruleset.h
// ==========================================================================
// Regras de torneio por jogo-alvo (campo `targetGame` do perfil, formato v4).
//
// Só serve para AVISAR (conformity.h, aviso SOCD_FORA_DA_REGRA): nada é
// bloqueado. Regulamentos mudam por evento e por ano; a tabela abaixo é a
// mesma de docs/regras.json (o teste firmware/test/test_r2 confere as duas) e
// de docs/torneio.md, onde ficam o trecho literal e a cópia arquivada.
//
// Fontes (acesso em dez/2026):
//   SF6 / CPT 2026 v2.00, Anexo C 4.2.3 ("both inputs must be maintained or
//     both inputs must be rejected"): só Neutro. O Bypass passaria pelo texto
//     do CPT, mas a regra geral da EVO o proíbe: não entra. 4 direções
//     descarta entradas de movimento de propósito ("functions ... to disable
//     input information"): não. https://sf.esports.capcom.com/cpt/rules/
//   Tekken 8 / TWT e EWC 2026: Cima prioritário obrigatório.
//     https://cdn.esportsworldcup.com/resources/uploads/TEKKEN_8_at_2026_Esports_World_Cup_Rulebook_96eb65d7f9.pdf
//   2XKO: Neutro ou Cima prioritário (Última e Primeira vence proibidas).
//     https://2xko.riotgames.com/en-us/news/announcements/2xko-competitive-permitted-peripherals/
//   Fatal Fury CotW / SNK SWC 2026: Neutro ou Bypass; Cima prioritário NÃO.
//   Outros jogos SNK / SWC 2026: Neutro, Bypass ou Cima prioritário.
//   SNK (os dois): 4 direções NÃO, pelo item 7 ("Any function other than the
//   above that invalidates input information must not be added").
//     https://www.snk-corp.co.jp/swc2026/rulebook_ver1_eng.pdf
//   Outros jogos na EVO: tudo menos Bypass. https://evo.gg/rules/



// Os valores numéricos ficam gravados na flash: não renumere.
enum class TargetGame : uint8_t {
  Free = 0,        // Livre (sem regra)
  SF6 = 1,         // Street Fighter 6 (CPT 2026)
  Tekken8 = 2,     // Tekken 8 (TWT/EWC 2026)
  TwoXKO = 3,      // 2XKO
  FatalFury = 4,   // Fatal Fury: City of the Wolves (SNK SWC 2026)
  EvoOther = 5,    // outros jogos na EVO
  SnkOther = 6,    // outros jogos SNK (SWC 2026)
};
constexpr TargetGame kLastTargetGame = TargetGame::SnkOther;
constexpr uint8_t kTargetGames = static_cast<uint8_t>(kLastTargetGame) + 1;

// Bit (1 << SocdMode) de cada modo SOCD.
 constexpr uint8_t socdBit(SocdMode m) { return static_cast<uint8_t>(1u << static_cast<uint8_t>(m)); }
constexpr uint8_t kAllSocd = socdBit(SocdMode::UpPriority) | socdBit(SocdMode::Neutral) |
                             socdBit(SocdMode::LastWin) | socdBit(SocdMode::FirstWin) |
                             socdBit(SocdMode::Bypass);

struct GameRule {
  TargetGame game;
  const char* name;      // nome curto (mesmo "nome" de docs/regras.json)
  uint8_t socdAllowed;   // máscara de socdBit()
  bool fourWayAllowed;   // modo 4 direções aceito
  const char* date;      // data da conferência (AAAA-MM)
};

// Na ordem do enum: kRules[i].game == TargetGame(i).
constexpr GameRule kRules[kTargetGames] = {
    {TargetGame::Free, "Livre", kAllSocd, true, "2026-12"},
    {TargetGame::SF6, "SF6 (CPT 2026)", socdBit(SocdMode::Neutral), false, "2026-12"},
    {TargetGame::Tekken8, "Tekken 8 (TWT/EWC 2026)", socdBit(SocdMode::UpPriority), true, "2026-12"},
    {TargetGame::TwoXKO, "2XKO", socdBit(SocdMode::Neutral) | socdBit(SocdMode::UpPriority), true,
     "2026-12"},
    {TargetGame::FatalFury, "Fatal Fury CotW (SWC 2026)",
     socdBit(SocdMode::Neutral) | socdBit(SocdMode::Bypass), false, "2026-12"},
    {TargetGame::EvoOther, "Outros jogos na EVO", kAllSocd & ~socdBit(SocdMode::Bypass), true,
     "2026-12"},
    {TargetGame::SnkOther, "Outros SNK (SWC 2026)",
     socdBit(SocdMode::Neutral) | socdBit(SocdMode::Bypass) | socdBit(SocdMode::UpPriority), false,
     "2026-12"},
};

constexpr bool rulesInOrder(uint8_t i = 0) {
  return i >= kTargetGames ||
         (static_cast<uint8_t>(kRules[i].game) == i && rulesInOrder(static_cast<uint8_t>(i + 1)));
}
static_assert(rulesInOrder(), "kRules fora da ordem do enum TargetGame");

 constexpr bool isValidTargetGame(uint8_t g) { return g < kTargetGames; }

// Regra do jogo; jogo desconhecido = Livre.
constexpr const GameRule& ruleFor(TargetGame g) {
  return isValidTargetGame(static_cast<uint8_t>(g)) ? kRules[static_cast<uint8_t>(g)] : kRules[0];
}

 constexpr bool socdAllowedBy(TargetGame g, SocdMode m) {
  return static_cast<uint8_t>(m) <= static_cast<uint8_t>(kLastSocdMode) &&
         (ruleFor(g).socdAllowed & socdBit(m)) != 0;
}

 constexpr bool fourWayAllowedBy(TargetGame g) { return ruleFor(g).fourWayAllowed; }

// Iguais às definições, para a Arduino IDE não gerar outros protótipos.
constexpr bool isValidTargetGame(uint8_t g);
constexpr const GameRule& ruleFor(TargetGame g);
constexpr bool socdAllowedBy(TargetGame g, SocdMode m);
constexpr bool fourWayAllowedBy(TargetGame g);

// ==========================================================================
// lib/core/src/debounce.h
// ==========================================================================
// Debounce "ansioso" (eager): a primeira mudança de um botão vale na hora,
// sem atraso; depois disso as mudanças daquele botão são ignoradas durante
// `holdoffUs` (Config::debounceUs), que é quando o contato mecânico ainda está
// trepidando. Resultado: latência zero de debounce e nenhum duplo acionamento.
// holdoff 0 = sem debounce (só para sensor Hall ou ótico).
//
// Confirmação opcional (Config::debounceConfirm, padrão desligada): antes de
// aceitar uma mudança, o Debouncer chama a função de leitura injetada, que no
// firmware espera ~30 µs e lê os pinos de novo; só vale o bit que repetiu o
// nível novo. Corta pulsos de ruído curtos (EMI, cabo longo) ao custo de
// ~30 µs só nas varreduras em que algo mudou. Vale para aperto e soltura.


class Debouncer {
 public:
  static constexpr int kMaxButtons = 32;
  // Segunda leitura dos pinos (máscara crua). `ctx` é repassado como veio.
  using ReadFn = uint32_t (*)(void* ctx);

  explicit Debouncer(uint32_t holdoffUs = 3000) : holdoffUs_(holdoffUs) {}

  void setHoldoff(uint32_t us) { holdoffUs_ = us; }
  uint32_t holdoff() const { return holdoffUs_; }

  // fn = nullptr desliga a confirmação.
  void setConfirm(ReadFn fn, void* ctx = nullptr) {
    confirm_ = fn;
    confirmCtx_ = ctx;
  }
  bool confirming() const { return confirm_ != nullptr; }

  // raw: máscara lida agora; nowUs: relógio em microssegundos (pode dar a
  // volta em uint32_t, a conta usa subtração sem sinal). Devolve a máscara
  // estável.
  uint32_t update(uint32_t raw, uint32_t nowUs);

  uint32_t state() const { return state_; }
  // Mudanças descartadas pela confirmação (pulsos curtos) desde o começo.
  uint32_t rejected() const { return rejected_; }

 private:
  uint32_t holdoffUs_;
  uint32_t state_ = 0;
  uint32_t lastChangeUs_[kMaxButtons] = {};
  uint32_t locked_ = 0;  // bit = 1: botão ainda dentro do holdoff
  ReadFn confirm_ = nullptr;
  void* confirmCtx_ = nullptr;
  uint32_t rejected_ = 0;
};

// ==========================================================================
// lib/core/src/report.h
// ==========================================================================
// Converte a máscara de botões (já limpa pelo SOCD) no relatório HID de gamepad.


enum class DpadMode : uint8_t {
  Dpad = 0,        // direções no "hat" (D-pad) — padrão para jogos de luta
  LeftStick = 1,   // direções no analógico esquerdo (eixos X/Y)
  RightStick = 2,  // direções no analógico direito (eixos Z/Rz)
};

// Ordem dos botões no relatório HID (campo hidLayout da configuração).
// Os valores numéricos ficam gravados na flash: não renumere.
enum class HidLayout : uint8_t {
  DInput = 0,   // PS3/DirectInput, a ordem do GP2040-CE (padrão)
  Android = 1,  // Android/Linux: segue o hid-input do Linux (BTN_SOUTH...)
};
constexpr HidLayout kLastHidLayout = HidLayout::Android;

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

// Ordem dos botões HID (número do botão no Windows, "joy.cpl"):
//
//  DInput (padrão; estilo DirectInput/PS3, a mesma do GP2040-CE):
//    1=B3(□) 2=B1(✕) 3=B2(○) 4=B4(△) 5=L1 6=R1 7=L2 8=R2 9=S1 10=S2
//    11=L3 12=R3 13=A1
//  Android (Android e Linux). O hid-input do Linux numa coleção Gamepad
//  transforma o botão n em BTN_GAMEPAD+n-1 (drivers/hid/hid-input.c), e o
//  Android lê esses códigos pelo Generic.kl:
//    1=B1 (BTN_SOUTH, BUTTON_A)   2=B2 (BTN_EAST, BUTTON_B)   3=nada (BTN_C)
//    4=B3 (BTN_NORTH, BUTTON_X)   5=B4 (BTN_WEST, BUTTON_Y)   6=nada (BTN_Z)
//    7=L1 (BTN_TL)  8=R1 (BTN_TR)  9=L2 (BTN_TL2)  10=R2 (BTN_TR2)
//    11=S1 (BTN_SELECT)  12=S2 (BTN_START)  13=A1 (BTN_MODE)
//    14=L3 (BTN_THUMBL)  15=R3 (BTN_THUMBR)
//  Com a ordem DInput, no Android o L3 vira SELECT e o R3 vira START.
GamepadReport buildReport(uint32_t cleaned, DpadMode mode,
                          HidLayout layout = HidLayout::DInput);
// Bit HID (0 = botão 1) de cada botão de buttons.h no layout; -1 = sem botão.
int hidButtonBit(uint32_t button, HidLayout layout);

// Só as direções -> valor do hat. Espera entrada já limpa pelo SOCD;
// se ainda houver direções opostas juntas, trata cada eixo como neutro.
uint8_t directionsToHat(uint32_t cleaned);

// Teste de polling (R2-P2.5, comando 8/9 do relatório 7; só HID, só RAM):
// alterna o bit menos significativo do eixo rz a cada relatório, para que
// evhz, Gamepadla e a Gamepad API vejam relatórios diferentes e contem a taxa
// real (o evdev e o navegador descartam relatórios repetidos). Mede a taxa
// de relatórios, não a latência. `phase` alterna a cada relatório enviado.
 inline void applyPollingTest(GamepadReport& r, bool phase) {
  r.rz = static_cast<int8_t>((r.rz & ~1) | (phase ? 1 : 0));
}

// Iguais às definições, para a Arduino IDE não gerar outros protótipos.
void applyPollingTest(GamepadReport& r, bool phase);
GamepadReport buildReport(uint32_t cleaned, DpadMode mode, HidLayout layout);

// ==========================================================================
// lib/core/src/config.h
// ==========================================================================
// Configuração do controle: modo de saída USB, trava (modo torneio), ajustes
// globais (debounce, tela, layout HID) e 4 perfis (SOCD, D-pad, 4 direções e
// remapeamento de botões).
//
// Combos de boot — segure ao conectar o cabo USB:
//
//   B3 sozinho           Modo HID genérico / DirectInput (padrão, PC)
//   B2 sozinho           Modo XInput (controle de Xbox 360 no PC)
//   B1 sozinho           Modo Nintendo Switch (como um HORIPAD)
//   R2 sozinho           Modo teclado (6KRO, mapa do GP2040-CE: keyboard.h)
//   S1 (Select) + ←      D-pad (padrão)                                *
//   S1 (Select) + ↓      Analógico esquerdo                            *
//   S1 (Select) + →      Analógico direito                             *
//   S2 (Start)  + ←      SOCD Neutro (padrão; veja docs/torneio.md)    *
//   S2 (Start)  + ↑      SOCD Cima prioritário (Hit Box clássico)      *
//   S2 (Start)  + →      SOCD Última direção vence                     *
//   S2 (Start)  + ↓      SOCD Primeira direção vence                   *
//   S2 (Start)  + A1     SOCD Bypass (sem limpeza; proibido na EVO)   *
//   S2 (Start) sozinho   Modo configuração por Wi-Fi (web_api.h)       *
//   S1 + S2 + A1         Volta tudo ao padrão de fábrica (e a senha)   *
//
// * Ignorados com a trava (modo torneio) ligada. Só as trocas de modo USB
//   (B1/B2/B3/R2) continuam valendo, e só se segurados por kLockedComboHoldUs
//   (1,5 s) depois do boot (boot_gate.h).
// Todo combo que grava ou apaga só vale se os botões forem soltos em até
// 5 s (boot_gate.h): fio em curto com o GND não grava a cada ligação.
// Os modos dos minis retrô (4..9) não têm combo: só configurador, menu e Wi-Fi.
//
// Com o controle ligado, os atalhos ficam em hotkeys.h.
// D-pad, SOCD e 4 direções valem para o perfil ativo. Tudo fica salvo na
// flash (NVS), com uma cópia A/B na partição spiffs (config_backup.h).



// Os valores numéricos ficam gravados na flash: não renumere.
enum class InputMode : uint8_t {
  Hid = 0,       // HID genérico (DirectInput), com configuração pelo navegador
  XInput = 1,    // controle de Xbox 360 (PC)
  Switch = 2,    // Nintendo Switch (HORIPAD/Pokken)
  Keyboard = 3,  // teclado 6KRO (boot protocol), mapa fixo (keyboard.h)
  // Minis retrô (relatórios iguais aos do GP2040-CE, consoles.h). Sem combo
  // de boot; VID/PID e descritores em include/descritores.h.
  AstroCityMini = 4,
  EgretII = 5,
  NeoGeoMini = 6,
  MegaDriveMini = 7,
  PCEngineMini = 8,
  PSClassic = 9,
  // Reservado: XInput composto (XInput + interface de configuração).
  // Só é aceito se o firmware for compilado com LV_XINPUT_COMPOSITO.
  XInputComposite = 10,
};
#if defined(LV_XINPUT_COMPOSITO)
constexpr InputMode kLastInputMode = InputMode::XInputComposite;
#else
constexpr InputMode kLastInputMode = InputMode::PSClassic;
#endif
// true nos modos dos minis retrô (4..9).
 constexpr bool isRetroMode(InputMode m) {
  return static_cast<uint8_t>(m) >= static_cast<uint8_t>(InputMode::AstroCityMini) &&
         static_cast<uint8_t>(m) <= static_cast<uint8_t>(InputMode::PSClassic);
}

constexpr uint8_t kProfiles = 4;
constexpr uint8_t kButtons = 17;       // botões físicos (bits 0..16 de buttons.h)
constexpr uint8_t kNoButton = 0xFF;    // remap: botão desligado
constexpr uint8_t kProfileNameSize = 12;  // com o zero final: até 11 letras
constexpr uint8_t kUsbNameSize = 20;      // com o zero final: até 19 letras

struct Profile {
  SocdMode socd = SocdMode::Neutral;
  DpadMode dpad = DpadMode::Dpad;
  // remap[i] = botão lógico enviado quando o botão físico i é apertado.
  // Um botão físico vira no máximo UM botão lógico: regra da EVO e do
  // Combo Breaker ("um mecanismo não pode acionar vários inputs").
  uint8_t remap[kButtons];
  // Modo 4 direções (filterFourWay em fourway.h): nunca sai diagonal.
  bool fourWay = false;
  // Perfil desativado: o atalho de troca e o menu pulam. O perfil ativo
  // nunca fica desativado (isValid recusa).
  bool enabled = true;
  // Jogo-alvo (ruleset.h): só muda o aviso SOCD_FORA_DA_REGRA.
  TargetGame targetGame = TargetGame::Free;
  // Botões lógicos (bits de buttons.h) em modo "alternar" (toggle.h):
  // acessibilidade. Ignorado com a trava (aviso TOGGLE_ATIVO). 0 = nenhum.
  uint32_t toggleMask = 0;
  // ASCII imprimível (0x20..0x7E), 1 a 11 letras, zero no fim e zeros depois.
  char name[kProfileNameSize];

  Profile();
  bool operator==(const Profile& o) const;
};

// Perfil de fábrica do índice i (0..kProfiles-1): nome "Perfil i+1".
Profile defaultProfile(uint8_t index);

// Nome válido: 1..(size-1) letras ASCII imprimíveis, zero no fim e só zeros
// depois dele. `allowEmpty` aceita tudo zero (nome USB vazio = padrão).
bool isValidName(const char* name, size_t size, bool allowEmpty);
// Copia `text` (até size-1 letras) para `name`, completando com zeros.
// false (e `name` intacto) se o resultado não for um nome válido.
bool setName(char* name, size_t size, const char* text, bool allowEmpty);

// Orientação das direções (0..7). Serve para alavanca montada de lado ou
// chicote com as cores trocadas. É do controle (montagem), não do perfil.
//   0..3: giro de 0/90/180/270° no sentido horário. Com 1, o que chega como
//         ↑ vira →, → vira ↓, ↓ vira ← e ← vira ↑.
//   4..7: espelho horizontal (← e → trocados) ANTES do mesmo giro de 0..3.
constexpr uint8_t kOrientations = 8;

// O que a tela mostra durante o jogo.
enum class OledLayout : uint8_t {
  Leverless = 0,  // botões na posição do leverless
  Stick = 1,      // alavanca + 8 botões Vewlix (versão arcade stick)
  History = 2,    // histórico de entradas (notação numérica, input_history.h)
};
constexpr OledLayout kLastOledLayout = OledLayout::History;

enum class XInputSubtype : uint8_t {
  Gamepad = 0,      // 0x01 (padrão)
  ArcadeStick = 1,  // 0x03
};
constexpr XInputSubtype kLastXInputSubtype = XInputSubtype::ArcadeStick;

constexpr uint16_t kDebounceDefaultUs = 3000;  // era kDebounceUs em main.cpp
constexpr uint16_t kDebounceMaxUs = 10000;     // 0 = sem debounce (só Hall/ótico)
constexpr uint8_t kOledContrastDefault = 0x8F;
constexpr uint8_t kOledSleepDefaultMin = 10;   // 0 = nunca apaga
constexpr uint8_t kOledSleepMaxMin = 120;

struct Config {
  Config();

  InputMode mode = InputMode::Hid;
  // Trava = modo torneio: S1/S2/A1 fora do jogo, atalhos desligados, combos
  // de boot perigosos ignorados, menu não abre. Ver hotkeys.h.
  bool lockMenu = false;
  uint8_t active = 0;       // perfil ativo, 0..kProfiles-1
  uint8_t orientation = 0;  // 0..kOrientations-1 (substitui o antigo "giro")
  uint16_t debounceUs = kDebounceDefaultUs;  // 0..kDebounceMaxUs
  bool debounceConfirm = false;  // confirma o nível novo numa 2ª leitura (~30 µs)
  HidLayout hidLayout = HidLayout::DInput;
  uint8_t oledContrast = kOledContrastDefault;
  uint8_t oledSleepMin = kOledSleepDefaultMin;  // 0..kOledSleepMaxMin
  OledLayout oledLayout = OledLayout::Leverless;
  XInputSubtype xinputSubtype = XInputSubtype::Gamepad;
  // iProduct do descritor USB (só depois de reiniciar). Vazio = nome padrão.
  // ASCII imprimível; o VID/PID não muda.
  char usbName[kUsbNameSize];
  // "Sem rádio": o modo configuração por Wi-Fi não sobe (OLED: SEM RADIO).
  bool wifiDisabled = false;
  // XInput com as 4 interfaces do controle original (para adaptadores).
  bool xinputFull = false;
  Profile profiles[kProfiles];

  Profile& profile() { return profiles[active]; }
  const Profile& profile() const { return profiles[active]; }
  bool operator==(const Config& o) const;
  bool operator!=(const Config& o) const { return !(*this == o); }
};

// `held`: máscara dos botões segurados no boot (já orientada). Altera `cfg`
// conforme a tabela acima e devolve true se algo mudou. Exige combinações
// exatas, para evitar trocas acidentais. Com cfg.lockMenu só valem os de modo
// USB (o Wi-Fi é isWebConfigCombo, em web_api.h, e também é ignorado).
bool applyBootCombo(uint32_t held, Config& cfg);

// Valida valores lidos da flash ou recebidos do navegador.
bool isValid(const Profile& p);
bool isValid(const Config& cfg);

// Regra do modo torneio para mudanças vindas de fora (WebHID e Wi-Fi): com
// `cur` travado, recusa trocar o modo USB e desligar a trava. Devolve true se
// `next` pode ser aplicado.
bool configChangeAllowed(const Config& cur, const Config& next);

// SOCD que vai de fato para a saída: no modo Switch o Bypass vira Neutro
// (como no GP2040-CE); a configuração gravada não muda.
SocdMode effectiveSocd(SocdMode m, InputMode mode);
 inline SocdMode effectiveSocd(const Config& c) { return effectiveSocd(c.profile().socd, c.mode); }
// true se o Bypass está ativo de verdade (aviso no boot e no OLED).
 inline bool bypassActive(const Config& c) { return effectiveSocd(c) == SocdMode::Bypass; }

// Botões físicos -> botões lógicos, conforme o perfil.
uint32_t applyRemap(uint32_t physical, const Profile& p);

// Tira S1/S2/A1 quando a trava está ligada.
uint32_t applyLock(uint32_t logical, const Config& cfg);

// Máscara do modo "alternar" que vale agora: 0 com a trava ligada.
 inline uint32_t effectiveToggleMask(const Config& cfg) {
  return cfg.lockMenu ? 0 : cfg.profile().toggleMask;
}

// Próximo perfil ativado a partir de `from` (exclusive), andando `dir`
// (+1 ou -1) e dando a volta. Devolve `from` se nenhum outro estiver ativado.
uint8_t nextEnabledProfile(const Config& cfg, uint8_t from, int dir);

// Aplica a orientação (0..7) às direções; os outros botões passam iguais.
uint32_t applyOrientation(uint32_t buttons, uint8_t orientation);

// ------------------------------------------------- formato binário (v4) ----
// Usado na NVS, na cópia A/B, na página do modo Wi-Fi e no backup. Little endian.
//   global (34 bytes):
//     [0] versão=4   [1] modo   [2] trava   [3] perfil ativo   [4] orientação
//     [5..6] debounceUs   [7] confirmação   [8] layout HID   [9] contraste
//     [10] apagar tela (min)   [11] layout da tela   [12] subtipo XInput
//     [13] opções: bit0 sem rádio (wifiDisabled), bit1 XInput completo
//          (xinputFull); os outros bits têm de ser 0
//     [14..33] nome USB (usbName, 20 bytes, zeros = nome padrão)
//   perfil (38 bytes, x4):
//     [0] socd  [1] dpad  [2..18] remap x17  [19] 4 direções
//     [20] ativado 0/1  [21] jogo-alvo (ruleset.h)  [22..25] toggleMask (u32)
//     [26..37] nome (12 bytes, ASCII, zero no fim)
// Lidos também (os campos novos ficam no padrão: nome "Perfil N", ativado,
// jogo Livre, sem alternar, nome USB vazio, com rádio, XInput simples):
//   v3 (firmware 2.1.x): global de 13 bytes ([0..12] como acima), perfil de
//      20 bytes ([0..19] como acima).
//   v2 (firmware 2.1): global [2][modo][trava][ativo][giro], perfil sem o
//      byte de 4 direções (19 bytes). O giro vira a orientação.
//   v1 (firmware 2.0): como o v2, sem o giro (orientação 0).
// Versão maior que kFormatVersion: não é lida e fica "somente leitura"
// (configIsReadOnly): o firmware sobe com o padrão e não grava por cima.
constexpr uint8_t kFormatVersion = 4;
constexpr size_t kGlobalSize = 34;
constexpr size_t kProfileSize = 26 + kProfileNameSize;  // 38
constexpr size_t kConfigSize = kGlobalSize + kProfiles * kProfileSize;  // 186

constexpr uint8_t kOptWifiDisabled = 1u << 0;
constexpr uint8_t kOptXInputFull = 1u << 1;
constexpr uint8_t kOptAll = kOptWifiDisabled | kOptXInputFull;

constexpr uint8_t kFormatVersionV3 = 3;
constexpr size_t kGlobalSizeV3 = 13;
constexpr size_t kProfileSizeV3 = 3 + kButtons;  // 20
constexpr size_t kConfigSizeV3 = kGlobalSizeV3 + kProfiles * kProfileSizeV3;  // 93
constexpr uint8_t kFormatVersionV2 = 2;
constexpr size_t kGlobalSizeV2 = 5;
constexpr size_t kProfileSizeV2 = 2 + kButtons;
constexpr size_t kConfigSizeV2 = kGlobalSizeV2 + kProfiles * kProfileSizeV2;
constexpr uint8_t kFormatVersionV1 = 1;
constexpr size_t kGlobalSizeV1 = 4;
constexpr size_t kConfigSizeV1 = kGlobalSizeV1 + kProfiles * kProfileSizeV2;

// Perfil no formato atual (kProfileSize bytes; também o relatório de feature).
void encodeProfile(const Profile& p, uint8_t* out);
// Aceita len >= kProfileSize (v4), len == kProfileSizeV3 (v3: sem os campos
// novos) ou len == kProfileSizeV2 (sem o byte de 4 direções). Nos formatos
// antigos os campos que faltam vêm de `p` (chame com defaultProfile(i) para
// ter o nome certo). false = inválido; `p` não muda.
bool decodeProfile(const uint8_t* in, size_t len, Profile& p);

size_t encodeConfig(const Config& cfg, uint8_t* out);  // kConfigSize bytes

// Estrito: true só se o bloco (v1 a v4) estiver inteiro e válido.
// Usado no que vem de fora (POST do Wi-Fi). Em falha, `cfg` não muda.
bool decodeConfig(const uint8_t* in, size_t len, Config& cfg);

enum class LoadStatus : uint8_t {
  Ok = 0,         // lido inteiro
  Recovered = 1,  // global ok, algum perfil inválido voltou ao padrão
  Empty = 2,      // nada gravado (len 0)
  Invalid = 3,    // global inválido ou bloco curto: padrão de fábrica
  Newer = 4,      // versão maior que a conhecida: padrão, NÃO gravar
};

struct LoadResult {
  LoadStatus status = LoadStatus::Empty;
  uint8_t version = 0;      // versão do bloco lido (0 = nenhum)
  uint8_t badProfiles = 0;  // bit i = perfil i voltou ao padrão
};

// Leitura da NVS, tolerante: recupera perfil a perfil. `cfg` sempre termina
// válido (padrão de fábrica no que não deu para ler).
LoadResult loadConfig(const uint8_t* in, size_t len, Config& cfg);

// true se o bloco gravado é de um firmware mais novo: não grave por cima.
bool configIsReadOnly(const uint8_t* in, size_t len);

// true se vale gravar `cfg`: o bloco gravado não é mais novo e é diferente
// (byte a byte) do que `cfg` gera. Evita desgaste da flash.
bool configNeedsWrite(const uint8_t* stored, size_t storedLen, const Config& cfg);

// Iguais às definições, para a Arduino IDE não gerar outros protótipos.
constexpr bool isRetroMode(InputMode m);
SocdMode effectiveSocd(const Config& c);
bool bypassActive(const Config& c);
uint32_t effectiveToggleMask(const Config& cfg);

// ==========================================================================
// lib/core/src/latency_stats.h
// ==========================================================================
// Histograma log2 (estrutura pura, sem relógio): intervalo do laço,
// tempo varredura -> conclusão USB (aperto e soltura separados) etc.
//
// Balde 0 = valor 0; balde i (1..32) = [2^(i-1), 2^i - 1]. Somar custa um
// __builtin_clz e um incremento: dá para chamar a cada volta do laço.
// Percentis devolvem o limite superior do balde (no máximo o maior valor
// visto): erro de até 2x para cima, nunca para baixo.


struct HistSummary {
  uint32_t p50 = 0, p99 = 0, max = 0;
  uint32_t count = 0;
};

class Log2Histogram {
 public:
  static constexpr uint8_t kBuckets = 33;

  void add(uint32_t v);
  void reset();

  uint32_t count() const { return count_; }
  uint32_t max() const { return max_; }
  uint32_t bucket(uint8_t i) const { return i < kBuckets ? buckets_[i] : 0; }
  // p em 1..100. 0 se vazio.
  uint32_t percentile(uint8_t p) const;
  HistSummary summary() const;

  static uint8_t bucketOf(uint32_t v);
  static uint32_t bucketUpper(uint8_t i);  // maior valor que cabe no balde i

 private:
  uint32_t buckets_[kBuckets] = {};
  uint32_t count_ = 0;
  uint32_t max_ = 0;
};

// ==========================================================================
// lib/core/src/usb_timing.h
// ==========================================================================
// Medição do caminho USB no modo HID, pura (sem relógio nem TinyUSB):
//
//  1. Varredura -> conclusão da transferência IN, casada por NÚMERO DE
//     SEQUÊNCIA (R2-P1.1). Na TinyUSB, usbd_process_event limpa BUSY/CLAIMED
//     do endpoint ANTES de chamar tud_hid_report_complete_cb; então o laço
//     pode armar o relatório N+1 antes de a callback do N rodar. Sem a
//     sequência, a callback do N consumia a marca do N+1 e registrava uns
//     poucos µs (amostra falsa no balde mais baixo, p50 puxado para baixo).
//     Agora cada envio aceito ganha um número (onArmed) e cada conclusão
//     também (onComplete, na mesma ordem): a amostra só entra se os números
//     baterem. Até kPending envios medidos podem estar "em voo".
//  2. ISR -> tarefa usbd (R2-P2.2): onIsrComplete é chamada no gancho
//     tud_event_hook_cb (dentro da ISR) a cada DCD_EVENT_XFER_COMPLETE do
//     endpoint IN do gamepad; a conclusão de mesma ordem na tarefa fecha a
//     amostra. Sem o gancho (núcleo sem tud_event_hook_cb) fica vazio.
//  3. Taxa real de polling (R2-P2.4): intervalo entre conclusões seguidas
//     (histograma) e conclusões por segundo. Só faz sentido com a medição
//     contínua ligada (um relatório armado a cada volta).
//
// Não é thread-safe: o firmware chama dentro de uma seção crítica (a ISR
// também). Zere com reset() a cada montagem (tud_mount_cb) e ao ligar a
// medição.



class UsbTiming {
 public:
  static constexpr uint8_t kPending = 4;   // envios medidos em voo (potência de 2)
  static constexpr uint8_t kIsrRing = 8;   // marcas da ISR guardadas (potência de 2)

  void reset();  // zera contadores e histogramas

  // Laço: tud_hid_report aceito. `measured` = leva uma mudança que deve ser
  // medida (aperto ou soltura); `scanUs` = hora da varredura que a viu.
  void onArmed(uint32_t scanUs, bool measured, bool isPress);
  // ISR: conclusão IN do endpoint do gamepad (hora da interrupção).
  void onIsrComplete(uint32_t nowUs);
  // Tarefa usbd: tud_hid_report_complete_cb.
  void onComplete(uint32_t nowUs);

  const Log2Histogram& press() const { return press_; }
  const Log2Histogram& release() const { return release_; }
  const Log2Histogram& pollInterval() const { return pollInterval_; }
  const Log2Histogram& isrToTask() const { return isrToTask_; }
  // Conclusões por segundo na última janela fechada (>= 1 s); 0 = nenhuma.
  uint32_t pollsPerSecond() const { return pollsPerSecond_; }

  uint32_t armSeq() const { return armSeq_; }
  uint32_t doneSeq() const { return doneSeq_; }
  uint32_t lost() const { return lost_; }  // envios medidos sem conclusão casada

 private:
  struct Pending {
    uint32_t seq;
    uint32_t scanUs;
    bool isPress;
  };
  Log2Histogram press_, release_, pollInterval_, isrToTask_;
  Pending pending_[kPending] = {};
  uint8_t head_ = 0, count_ = 0;  // fila circular de pending_
  uint32_t armSeq_ = 0, doneSeq_ = 0, isrSeq_ = 0;
  uint32_t isrUs_[kIsrRing] = {};
  uint32_t lost_ = 0;
  bool havePrevDone_ = false;
  uint32_t prevDoneUs_ = 0;
  uint32_t windowStartUs_ = 0, windowCount_ = 0, pollsPerSecond_ = 0;
};

// ==========================================================================
// lib/core/src/short_test.h
// ==========================================================================
// Autoteste da matriz de curtos entre as linhas dos botões (R2-P3.14).
//
// O firmware leva cada GPIO de botão, um por vez, a saída em nível baixo por
// ~50 µs e anota quais OUTRAS entradas caem junto (fell[i]). É seguro: os
// botões só ligam ao GND, então nada briga com o pino. Aqui só a
// interpretação, pura. Botão apertado durante o teste (já baixo antes) não
// dá para testar: entra em `untested`.


enum class ShortTestState : uint8_t {
  NeverRun = 0,
  Running = 1,
  Ok = 2,          // nenhum curto entre os testados
  Shorted = 3,     // achou pelo menos um par
  Untestable = 4,  // todos os pedidos estavam apertados
  Refused = 5,     // recusado (trava ligada ou fora do modo HID)
};

struct ShortTestResult {
  ShortTestState state = ShortTestState::NeverRun;
  uint32_t shorted = 0;    // botões que aparecem em algum par
  uint32_t untested = 0;   // pedidos, mas já estavam baixos (apertados)
  uint8_t pairs = 0;       // nº de pares distintos
  uint8_t firstA = 0xFF;   // primeiro par (menor a, depois menor b); 0xFF = nenhum
  uint8_t firstB = 0xFF;
};

constexpr uint8_t kShortTestPins = 17;

// `fell[i]`: entradas (bits de buttons.h) que leram nível baixo com o botão i
// levado a 0; só os i de `tested` são olhados. `baselineLow`: entradas que já
// estavam baixas antes do teste. Um curto de i com j conta uma vez só, visto
// de qualquer um dos lados.
ShortTestResult interpretShortTest(const uint32_t fell[kShortTestPins], uint32_t tested,
                                   uint32_t baselineLow);

// ==========================================================================
// lib/core/src/stuck_input.h
// ==========================================================================
// Entrada presa (R2-P2.20): fio em curto com o GND, microswitch colado ou
// ESD que deixou um GPIO "apertado". Só detecta e avisa (OLED, configurador
// e Wi-Fi); não tira nada do jogo.
//
//   SinceBoot  ativa desde o boot sem ser um combo de boot válido, por mais
//              de kStuckBootMs (soltou: o aviso some)
//   NoChange   ativa e sem nenhuma mudança há mais de kStuckIdleMs (10 min);
//              o aviso some na próxima mudança do botão
//
// Também aqui: IdleTicker, o relógio do "reaplicar os GPIOs dos botões ~1x/s
// num momento ocioso" (a contagem das divergências é do firmware).


enum class StuckReason : uint8_t {
  None = 0,
  SinceBoot = 1,
  NoChange = 2,
};

constexpr uint32_t kStuckBootMs = 5000;
constexpr uint32_t kStuckIdleMs = 10u * 60u * 1000u;

class StuckInputDetector {
 public:
  // `bootHeld`: botões físicos segurados no boot. `comboMask`: os que fazem
  // parte de um combo de boot aceito (não contam como presos).
  void begin(uint32_t bootHeld, uint32_t comboMask, uint32_t nowMs);
  // A cada varredura (barato: o relógio só é olhado a cada 250 ms).
  void update(uint32_t held, uint32_t nowMs);

  uint32_t mask() const { return bootStuck_ | idleStuck_; }
  StuckReason reason() const;

 private:
  static constexpr uint8_t kBits = 17;
  uint32_t prev_ = 0;
  uint32_t sinceBoot_ = 0;  // ainda segurados desde o boot
  uint32_t bootStuck_ = 0;
  uint32_t idleStuck_ = 0;
  uint32_t startMs_ = 0;
  uint32_t lastCheckMs_ = 0;
  uint32_t lastChangeMs_[kBits] = {};
  bool started_ = false;
};

// Verdadeiro no máximo uma vez a cada `periodMs`, e só quando `idle` (nenhum
// botão apertado, nada de USB em voo...). A primeira vez vale logo.
class IdleTicker {
 public:
  explicit IdleTicker(uint32_t periodMs = 1000) : periodMs_(periodMs) {}
  bool due(uint32_t nowMs, bool idle);

 private:
  uint32_t periodMs_;
  uint32_t lastMs_ = 0;
  bool started_ = false;
};

// ==========================================================================
// lib/core/src/toggle.h
// ==========================================================================
// Modo "alternar" para acessibilidade (R2-P3.30): cada botão lógico da
// máscara (Profile::toggleMask) muda de estado a cada aperto, em vez de
// valer só enquanto segurado. Aplicado depois do remapeamento e antes do
// SOCD. Desligado por padrão; com a trava a máscara efetiva é 0
// (effectiveToggleMask em config.h) e o aviso TOGGLE_ATIVO continua.
// Turbo e macro continuam fora do projeto.


class ToggleFilter {
 public:
  // `logical`: botões lógicos desta varredura. `mask`: os que alternam.
  // Mudar a máscara (outro perfil, trava) solta o que saiu dela.
  uint32_t apply(uint32_t logical, uint32_t mask) {
    latched_ &= mask;
    const uint32_t rising = logical & ~prev_ & mask;
    latched_ ^= rising;
    prev_ = logical;
    return (logical & ~mask) | latched_;
  }
  void reset() { latched_ = prev_ = 0; }
  uint32_t latched() const { return latched_; }

 private:
  uint32_t latched_ = 0;
  uint32_t prev_ = 0;
};

// ==========================================================================
// lib/core/src/save_scheduler.h
// ==========================================================================
// Gravação adiada e agrupada da configuração (R2-P1.7).
//
// Apagar/gravar a flash desliga o cache: o outro núcleo espera e as
// interrupções fora da IRAM param (dezenas a centenas de ms se a NVS
// precisar apagar setores). Por isso nada grava no meio do jogo: quem muda a
// configuração chama request(); o laço pergunta due() a cada volta e grava
// quando:
//   - nenhum botão físico está apertado, E
//   - passou kSaveQuietMs (1,5 s) desde a última mudança, E
//   - não há confirmação física em andamento (hold_confirm.h);
//   - ou na hora, com a USB suspensa (ninguém está jogando).
// Na saída do menu e antes de reiniciar/padrão de fábrica o firmware grava
// direto (o jogador não está jogando) e chama done().


constexpr uint32_t kSaveQuietMs = 1500;

class SaveScheduler {
 public:
  void request(uint32_t nowMs) {
    pending_ = true;
    lastChangeMs_ = nowMs;
  }
  bool pending() const { return pending_; }

  bool due(uint32_t nowMs, uint32_t physicalHeld, bool confirmActive, bool usbSuspended) const {
    if (!pending_) return false;
    if (usbSuspended) return true;
    if (physicalHeld != 0 || confirmActive) return false;
    return nowMs - lastChangeMs_ >= kSaveQuietMs;
  }

  void done() { pending_ = false; }

  // Quanto a última gravação parou o laço (µs): guarda o maior (telemetria,
  // relatório 10 "saveStallUs").
  void recordStall(uint32_t us) {
    if (us > maxStallUs_) maxStallUs_ = us;
  }
  uint32_t maxStallUs() const { return maxStallUs_; }
  void resetStall() { maxStallUs_ = 0; }

 private:
  bool pending_ = false;
  uint32_t lastChangeMs_ = 0;
  uint32_t maxStallUs_ = 0;
};

// ==========================================================================
// lib/core/src/boot_gate.h
// ==========================================================================
// Combos de boot com segurança (R2-P2.16 e R2-P2.20):
//
//   - todo combo que grava ou apaga (config.h) só vale se TODOS os botões
//     forem soltos em até kComboReleaseUs (5 s) depois do boot: um fio em
//     curto com o GND não grava a NVS a cada ligação;
//   - com a trava (modo torneio) ligada, as trocas de modo USB (B1/B2/B3/R2)
//     só valem se o combo for segurado por kLockedComboHoldUs (1,5 s) antes
//     de soltar (o LED pisca a cor do modo novo enquanto conta): um dedo
//     apoiado ao conectar no evento não tira o controle do ar;
//   - apertar um botão que não estava no combo cancela.
//
// O firmware chama begin() com o que estava segurado no boot e update() até
// sair de Waiting; com Apply, aplica applyBootCombo(combo(), cfg) e grava.


constexpr uint32_t kLockedComboHoldUs = 1500000;
constexpr uint32_t kComboReleaseUs = 5000000;

enum class BootGateResult : uint8_t {
  Waiting = 0,  // ainda segurando (ou soltando)
  Apply = 1,
  Ignore = 2,   // nada segurado, soltou cedo demais com a trava, passou de
                // 5 s ou apertou outro botão
};

class BootComboGate {
 public:
  void begin(uint32_t held, bool locked, uint32_t nowUs);
  BootGateResult update(uint32_t held, uint32_t nowUs);

  BootGateResult result() const { return result_; }
  uint32_t combo() const { return combo_; }
  // Com a trava: já segurou o bastante (o LED pode parar de contar).
  bool holdReached(uint32_t nowUs) const;

 private:
  uint32_t combo_ = 0;
  bool locked_ = false;
  bool releasing_ = false;
  uint32_t startUs_ = 0;
  uint32_t heldUs_ = 0;  // quanto o combo inteiro ficou segurado
  BootGateResult result_ = BootGateResult::Ignore;
};

// ==========================================================================
// lib/core/src/status_blink.h
// ==========================================================================
// Estado visível sem display (R2-P2.15): sequências de piscadas do LED (e,
// com o buzzer opcional, de bipes) que dizem o SOCD e o perfil.
//
//   ao ligar, ao ativar a trava, ao fechar a camada de atalhos depois de uma
//   mudança e no gesto de consulta (S1+A1 por 2 s, vale com a trava):
//     N piscadas na cor do modo USB (N = SOCD: 1 Neutro, 2 Cima prioritário,
//     3 Última vence, 4 Primeira vence) — com o Bypass ativo de verdade,
//     3 piscadas magenta, como antes —, pausa, M piscadas brancas
//     (M = perfil 1..4).
//   número do jogador do XInput (R2-P3.7): N piscadas brancas (countPlan).
//
// Pura: o firmware pergunta a cor em cada instante (sem bloquear o laço). O
// buzzer usa o mesmo plano: Mode/Magenta = bipe agudo, White = bipe grave
// (sugestão), e fica mudo com a trava.



enum class BlinkColor : uint8_t {
  Off = 0,
  Mode = 1,     // cor do modo USB (leds.cpp)
  White = 2,
  Magenta = 3,  // Bypass
};

struct BlinkPlan {
  uint8_t first = 0;  // piscadas do 1º grupo
  BlinkColor firstColor = BlinkColor::Mode;
  uint8_t second = 0;  // piscadas brancas do 2º grupo (0 = sem 2º grupo)
};

constexpr uint32_t kBlinkOnMs = 150;
constexpr uint32_t kBlinkOffMs = 150;
constexpr uint32_t kBlinkPauseMs = 600;  // entre os grupos

// `socd`: o SOCD que vai de fato para a saída (effectiveSocd em config.h).
// `profile`: índice 0..3 do perfil ativo.
BlinkPlan statusPlan(SocdMode socd, uint8_t profile);
// N piscadas brancas (ex.: jogador do XInput, 1..4).
BlinkPlan countPlan(uint8_t n);

// Nº de piscadas do SOCD no 1º grupo (Bypass: 3, em magenta).
uint8_t socdBlinkCount(SocdMode socd);

uint32_t planDurationMs(const BlinkPlan& p);
// Cor no instante `elapsedMs` desde o início; Off nas pausas e depois do fim.
BlinkColor colorAt(const BlinkPlan& p, uint32_t elapsedMs);

// Igual à definição, para a Arduino IDE não gerar outro protótipo.
BlinkColor colorAt(const BlinkPlan& p, uint32_t t);

// ==========================================================================
// lib/core/src/config_backup.h
// ==========================================================================
// Cópia A/B da configuração na partição `spiffs` (R2-P1.8).
//
// O núcleo Arduino (initArduino, esp32-hal-misc.c) apaga a NVS inteira se
// nvs_flash_init() devolver NO_FREE_PAGES ou NEW_VERSION_FOUND: somem
// perfis e mapeamento. A partição spiffs (1,5 MB na default_8MB.csv) não é
// usada pelo firmware nem tocada pelo gravador web. Guardamos nela o mesmo
// bloco `cfg` da NVS (encodeConfig), alternando entre dois setores de 4 KB:
//
//   setor A: offset 0     setor B: offset 4096
//   cabeçalho (14 bytes, little endian):
//     [0..3] "LVCF"   [4..7] seq (u32)   [8..9] len (u16)
//     [10..13] CRC-32 (IEEE 802.3, o do zlib) de [4..9] + carga
//   [14..14+len) carga = bloco da config (sem a senha do Wi-Fi)
//
// Escrita só depois de um nvs_commit OK, no setor que NÃO tem a cópia mais
// nova, com seq = mais nova + 1. No boot, sem `cfg` na NVS e com cópia
// válida: restaura, loga e marca "config restaurada" (relatórios 8 e 10).
// O padrão de fábrica apaga os dois setores. Aqui só a codificação e a
// escolha; o acesso à flash (esp_partition_*) é do firmware.



namespace cfgbackup {

constexpr uint32_t kSlotSize = 4096;
constexpr uint32_t kSlotOffset[2] = {0, 4096};
constexpr size_t kHeaderSize = 14;
constexpr size_t kMaxPayload = kSlotSize - kHeaderSize;
constexpr uint8_t kMagic[4] = {'L', 'V', 'C', 'F'};

// CRC-32 IEEE (polinômio refletido 0xEDB88320), encadeável: crc32(b, n2,
// crc32(a, n1)) == crc32(a+b). Mesmo valor de zlib.crc32 e esp_rom_crc32_le.
uint32_t crc32(const uint8_t* data, size_t len, uint32_t crc = 0);

// Monta o setor em `out` (cabeçalho + carga). Devolve kHeaderSize + len, ou
// 0 se len > kMaxPayload ou não couber em `cap`.
size_t encodeSlot(const uint8_t* payload, size_t len, uint32_t seq, uint8_t* out, size_t cap);

struct SlotInfo {
  bool valid = false;
  uint32_t seq = 0;
  uint16_t len = 0;
  const uint8_t* payload = nullptr;  // aponta para dentro do setor lido
};

// `slot`: bytes lidos da flash (`avail` deles, até kSlotSize). Setor apagado
// (0xFF), magic errado, len grande demais ou CRC errado = inválido.
SlotInfo decodeSlot(const uint8_t* slot, size_t avail);

// Índice (0 = A, 1 = B) da cópia válida mais nova (seq maior, com volta do
// contador), ou -1 se nenhuma.
int newestSlot(const SlotInfo& a, const SlotInfo& b);

struct WritePlan {
  uint8_t slot;  // 0 = A, 1 = B
  uint32_t seq;
};
// Onde e com que número gravar a próxima cópia.
WritePlan planWrite(const SlotInfo& a, const SlotInfo& b);

// false se a cópia mais nova já tem exatamente esta carga (não grava à toa).
bool needsWrite(const SlotInfo& a, const SlotInfo& b, const uint8_t* payload, size_t len);

// Restaura: a cópia mais nova cuja carga decodifica (decodeConfig, estrito);
// se ela não decodificar, tenta a outra. Devolve o índice usado ou -1 (aí
// `out` não muda).
int restore(const SlotInfo& a, const SlotInfo& b, Config& out);

}  // namespace cfgbackup

// ==========================================================================
// lib/core/src/conformity.h
// ==========================================================================
// Validador de conformidade do perfil: só AVISA (não bloqueia nada).
// Regras da EVO e do Combo Breaker ("um mecanismo não pode acionar vários
// inputs" já é garantido pelo remap). Aqui o contrário: vários mecanismos no
// mesmo input, que alguns regulamentos proíbem, e funções que o CPT proíbe.
//
//   bit 0 DIRECAO_DUPLICADA   duas entradas físicas mandam o mesmo direcional
//   bit 1 ATAQUE_DUPLICADO    duas entradas físicas mandam o mesmo botão de
//                             ataque (B1..B4, L1, R1, L2, R2, L3, R3). O
//                             validador não enxerga o mapeamento feito no jogo.
//   bit 2 DIRECAO_E_ALAVANCA  reservado (versão com alavanca + botões de
//                             direção); nunca gerado por enquanto
//   bit 3 MODO_4_DIRECOES     modo 4 direções ligado: descarta diagonais de
//                             propósito (proibido no SF6/CPT, Anexo C 4.2.3)
//   bit 4 SOCD_FORA_DA_REGRA  o SOCD do perfil não está entre os permitidos
//                             pelo jogo-alvo (ruleset.h)
//   bit 5 TOGGLE_ATIVO        há botão em modo "alternar" (toggle.h); com a
//                             trava ele é ignorado, mas o aviso continua
// O byte de avisos não mudou de tamanho: bits 6 e 7 ficam em 0.



namespace conformity {
constexpr uint8_t kDuplicateDirection = 1u << 0;
constexpr uint8_t kDuplicateAttack = 1u << 1;
constexpr uint8_t kDirectionAndLever = 1u << 2;  // reservado
constexpr uint8_t kFourWay = 1u << 3;
constexpr uint8_t kSocdOutOfRule = 1u << 4;
constexpr uint8_t kToggleActive = 1u << 5;
constexpr uint8_t kLast = kToggleActive;  // maior bit conhecido
}  // namespace conformity

struct ConformityReport {
  uint8_t flags = 0;          // conformity::k*
  uint32_t directions = 0;    // botões lógicos de direção repetidos (buttons.h)
  uint32_t attacks = 0;       // botões lógicos de ataque repetidos
};

ConformityReport checkConformity(const Profile& p);
 inline uint8_t conformityFlags(const Profile& p) { return checkConformity(p).flags; }

// Nome do aviso (o do código, como no JSON e na página): "DIRECAO_DUPLICADA"...
// `bit` é um dos conformity::k*; nullptr se não for um aviso conhecido.
const char* conformityCode(uint8_t bit);

// Texto curto para o OLED (até 13 letras): o aviso mais grave, ou "" se nenhum.
const char* conformityShortText(uint8_t flags);

// Igual à definição, para a Arduino IDE não gerar outro protótipo.
uint8_t conformityFlags(const Profile& p);

// ==========================================================================
// lib/core/src/fourway.h
// ==========================================================================
// Modo 4 direções (perfil.fourWay): a cardinal apertada por último vence e
// diagonal nunca sai. Para jogos de alavanca de 4 direções (Pac-Man, puzzle)
// e para quem quer um D-pad "sem diagonal".
//
// Ordem no laço: orientação -> remapeamento -> trava -> filterFourWay -> SOCD.
// Tem estado (ordem dos apertos): chame uma vez por varredura e zere com
// reset() ao trocar de perfil.


class FourWayFilter {
 public:
  // Devolve `mask` com no máximo uma direção; os outros bits passam iguais.
  uint32_t apply(uint32_t mask);
  void reset();

 private:
  uint32_t prev_ = 0;     // direções da varredura anterior
  uint32_t current_ = 0;  // direção que está saindo (0 = nenhuma)
  uint32_t order_[4] = {};  // pilha das direções seguradas, mais recente no fim
  uint8_t count_ = 0;
};

// ==========================================================================
// lib/core/src/hold_confirm.h
// ==========================================================================
// Confirmação física para comandos perigosos que chegam pelo PC (WebHID ou
// Wi-Fi): padrão de fábrica e entrar no gravador. O controle mostra
// "Segure Start 2 s" (OLED/LED) e só executa se o jogador segurar S2
// SOZINHO por kConfirmHoldUs dentro de kConfirmWindowUs. Assim um programa
// qualquer no PC não regrava nem apaga o controle sem alguém do lado.


constexpr uint32_t kConfirmHoldUs = 2000000;     // 2 s segurando S2
constexpr uint32_t kConfirmWindowUs = 10000000;  // prazo total: 10 s

class HoldConfirm {
 public:
  enum class Result : uint8_t { Idle, Waiting, Confirmed, Expired };

  // Começa a esperar. Se S2 já estiver segurado agora, precisa ser solto
  // antes (o aperto que estava em curso não vale).
  void start(uint32_t held, uint32_t nowUs);
  void cancel() { active_ = false; }
  bool active() const { return active_; }

  // `held`: botões físicos sem trepidação. Confirmed/Expired só uma vez;
  // depois volta a Idle.
  Result update(uint32_t held, uint32_t nowUs);

  // µs que faltam segurando (para a barra de progresso); 0 fora da espera.
  uint32_t remainingHoldUs(uint32_t nowUs) const;

 private:
  bool active_ = false;
  bool armed_ = false;    // S2 foi solto desde o início
  bool holding_ = false;
  uint32_t startUs_ = 0, holdStartUs_ = 0;
};

// ==========================================================================
// lib/core/src/input_history.h
// ==========================================================================
// Histórico de entradas em notação numérica (teclado numérico, lado P1):
//
//   7 8 9        ex.: hadouken = 236 + soco  ->  "236+B3"
//   4 5 6             dash      = 6 5 6       ->  "66" (o 5 é omitido)
//   1 2 3
//
// Alimentado com a máscara que vai para o jogo (depois do SOCD), uma vez por
// varredura. Uma entrada nova nasce quando a direção muda ou quando algum
// botão (não direção) é apertado. O intervalo em ms até a entrada anterior é
// o que o controle sabe: ele não conhece o frame do jogo (1 frame ~ 16,7 ms
// a 60 Hz é só aproximação).


struct HistoryEntry {
  uint8_t dir = 5;       // 1..9
  uint32_t buttons = 0;  // botões (não direção) apertados nesta entrada
  uint32_t dtMs = 0;     // desde a entrada anterior (satura)
};

class InputHistory {
 public:
  static constexpr uint8_t kSize = 16;

  void update(uint32_t mask, uint32_t nowUs);
  void clear();

  uint8_t size() const { return count_; }
  // 0 = mais recente.
  const HistoryEntry& at(uint8_t i) const;
  // Muda a cada entrada nova (para redesenhar a tela).
  uint32_t revision() const { return revision_; }

 private:
  HistoryEntry entries_[kSize];
  uint8_t head_ = 0;  // próxima posição a escrever
  uint8_t count_ = 0;
  uint32_t prev_ = 0;
  uint32_t lastUs_ = 0;
  bool started_ = false;
  uint32_t revision_ = 0;
};

// Direção da máscara em notação numérica (1..9; 5 = neutro). Opostos
// juntos contam como neutro naquele eixo.
uint8_t numpadDirection(uint32_t mask);

// "6+B1+B2", "2", "5+L1". Devolve o tamanho escrito (0 se não couber).
size_t formatHistoryEntry(const HistoryEntry& e, char* out, size_t cap);

// Linha compacta com as entradas mais recentes à direita, cortando as mais
// antigas para caber em `cap - 1` letras: "236+B3 66". Entradas de neutro
// sem botão são omitidas (como na notação); um espaço separa grupos que
// tiveram mais de `gapMs` entre si.
size_t formatHistoryLine(const InputHistory& h, char* out, size_t cap, uint32_t gapMs = 500);

// Igual à definição, para a Arduino IDE não gerar outro protótipo.
size_t formatHistoryLine(const InputHistory& h, char* out, size_t cap, uint32_t gapMs);

// ==========================================================================
// lib/core/src/keyboard.h
// ==========================================================================
// Modo teclado (InputMode::Keyboard): relatório de teclado "boot" de 8 bytes
// (6KRO), aceito por BIOS, consoles com teclado e qualquer sistema.
// Combo de boot: segure R2 ao conectar o cabo.
//
// Mapa fixo, igual ao padrão do GP2040-CE (configs/Pico/BoardConfig.h,
// KEY_DPAD_* e KEY_BUTTON_*, commit 8d1d58a de dez/2026):
//
//   botão   tecla            uso HID     |  botão   tecla       uso HID
//   ↑       seta p/ cima     0x52        |  R1      Espaço      0x2C
//   ↓       seta p/ baixo    0x51        |  L1      C           0x06
//   ←       seta p/ esquerda 0x50        |  S1      5           0x22
//   →       seta p/ direita  0x4F        |  S2      1           0x1E
//   B1      Shift esquerdo   (modific.)  |  L3      =           0x2E
//   B2      Z                0x1D        |  R3      -           0x2D
//   R2      X                0x1B        |  A1      9           0x26
//   L2      V                0x19        |
//   B3      Ctrl esquerdo    (modific.)  |
//   B4      Alt esquerdo     (modific.)  |
//
// Shift, Ctrl e Alt vão no byte de modificadores e não contam no limite de 6.
// Com mais de 6 teclas comuns apertadas, o relatório leva ErrorRollOver
// (0x01 nas 6 posições), como manda a especificação HID (boot keyboard).
// As direções chegam já limpas pelo SOCD.


constexpr uint8_t kKeyboardReportSize = 8;  // [modificadores][0][6 teclas]

// Código de uso HID (página 0x07) de cada botão (bit de buttons.h). Valores
// 0xE0..0xE7 são modificadores.
extern const uint8_t kKeyboardMap[17];

namespace hidkey {
constexpr uint8_t ERROR_ROLLOVER = 0x01;
constexpr uint8_t CONTROL_LEFT = 0xE0, SHIFT_LEFT = 0xE1, ALT_LEFT = 0xE2;
}  // namespace hidkey

void buildKeyboardReport(uint32_t cleaned, uint8_t out[kKeyboardReportSize]);

// ==========================================================================
// lib/core/src/safe_mode.h
// ==========================================================================
// Modo seguro: decisão pura (o firmware guarda o contador em RTC_NOINIT_ATTR,
// que sobrevive a reset mas não a falta de energia, e traduz
// esp_reset_reason() para ResetKind).
//
// Regra: 3 resets seguidos por pânico, watchdog ou brownout => modo seguro
// (Config{} só na RAM, modo HID, sem OLED nem Wi-Fi, nunca grava; LED pisca
// vermelho/azul). Qualquer outro motivo de reset zera o contador. Ligar na
// energia (desconectar e reconectar o cabo) também zera: é a saída do modo
// seguro. Depois de kSafeModeStableUs rodando normal, o firmware chama
// safeModeMarkStable (pânicos espaçados não se somam). No modo seguro NÃO
// chame safeModeMarkStable: ele só sai pela energia.


enum class ResetKind : uint8_t {
  PowerOn = 0,   // ESP_RST_POWERON (e RTC com lixo)
  Software = 1,  // ESP_RST_SW (esp_restart)
  Panic = 2,     // ESP_RST_PANIC
  Watchdog = 3,  // ESP_RST_INT_WDT, ESP_RST_TASK_WDT, ESP_RST_WDT
  Brownout = 4,  // ESP_RST_BROWNOUT
  Other = 5,     // externo, deep sleep, USB, desconhecido...
};

constexpr uint32_t kSafeModeMagic = 0x4C565346u;  // "LVSF"
constexpr uint8_t kSafeModeCrashes = 3;
constexpr uint32_t kSafeModeStableUs = 30000000;  // 30 s rodando = estável

// Fica na RAM do RTC (RTC_NOINIT_ATTR). `check` protege contra lixo.
struct SafeModeCounter {
  uint32_t magic;
  uint8_t crashes;
  uint8_t check;  // ~crashes
};

// Atualiza o contador conforme o motivo do reset e devolve true se o
// controle deve subir no modo seguro.
bool safeModeDecide(ResetKind kind, SafeModeCounter& c);

// Zera o contador (o firmware rodou kSafeModeStableUs sem cair).
void safeModeMarkStable(SafeModeCounter& c);

// Nome curto para log e JSON: "energia", "software", "panico"...
const char* resetKindName(ResetKind kind);

// ==========================================================================
// lib/core/src/screen_saver.h
// ==========================================================================
// Protetor de tela do OLED (lógica de tempo; o desenho fica em src/oled.cpp).
//  - apaga depois de Config::oledSleepMin minutos sem mudança nos botões
//    (0 = nunca) ou enquanto o USB está suspenso;
//  - o aperto que acorda a tela vai para o jogo normalmente (nada é engolido);
//  - a origem do desenho anda 0..3 px a cada acordar e a cada minuto, para
//    não marcar o OLED.


class ScreenSaver {
 public:
  static constexpr uint32_t kShiftEveryUs = 60000000;  // 1 min
  static constexpr uint8_t kMaxShift = 4;               // 0..3 px

  // `buttons`: máscara física (qualquer mudança conta como atividade).
  void update(uint32_t buttons, bool usbSuspended, uint8_t sleepMin, uint32_t nowUs);

  bool asleep() const { return asleep_; }
  uint8_t shift() const { return shift_; }  // deslocamento horizontal em px
  // Muda quando acorda, dorme ou desloca (para redesenhar).
  uint32_t revision() const { return revision_; }

 private:
  bool started_ = false;
  bool asleep_ = false;
  uint32_t prev_ = 0;
  uint32_t lastActivityUs_ = 0, lastShiftUs_ = 0;
  uint8_t shift_ = 0;
  uint32_t revision_ = 0;
};

// ==========================================================================
// lib/core/src/hotkeys.h
// ==========================================================================
// Atalhos com o controle ligado (sem reconectar o cabo).
//
// Segure S1 (Select) + S2 (Start) e aperte:
//   ←  SOCD Neutro          ↑  SOCD Cima prioritário
//   →  SOCD Última vence    ↓  SOCD Primeira vence
//   B1 / B2 / B3 / B4       Perfil 1 / 2 / 3 / 4 (perfil desativado: nada)
//   R1                      Próximo modo de D-pad (D-pad, analógico esq., dir.)
//   A1 (Home)               Liga a trava (modo torneio)
//   R3                      Capture (só no modo Switch; segurado = Capture segurado)
//
// Enquanto S1+S2 estão segurados o controle não envia nada ao jogo (a não
// ser o Capture), e cada botão usado no atalho só volta a valer depois de
// solto: nada "vaza" para o jogo. A mudança é salva na flash quando S1 ou S2
// é solto. Os atalhos leem os botões físicos, antes do remapeamento e da trava.
// Segurar S1+S2 sozinhos por 2 s abre o menu do OLED (menu.h), se houver tela.
//
// Trava ligada (modo torneio): a camada não faz NADA — S1+S2 não troca SOCD,
// perfil nem zera a saída; os botões passam (S1/S2/A1 saem depois, em
// applyLock). A única saída é segurar S1+S2+A1 por kUnlockHoldUs (2 s):
// gera Action::Unlock uma vez. Depois de ligar a trava pela camada, é preciso
// soltar o combo antes de a contagem para destravar começar.
//
// Consulta do estado (com ou sem a trava): segurar S1+A1 (sem S2) por
// kStatusHoldUs (2 s) gera Action::ShowStatus uma vez: o LED pisca o SOCD e
// o perfil (status_blink.h). Não conflita com S1+S2+A1 (apertar S2 zera a
// contagem). Os botões continuam indo para o jogo como sempre (com a trava,
// S1/A1 já saem em applyLock).



constexpr uint32_t kUnlockHoldUs = 2000000;
constexpr uint32_t kStatusHoldUs = 2000000;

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
  ToggleLock,  // na camada: só liga (com a trava ligada a camada não roda)
  Unlock,      // S1+S2+A1 segurados por 2 s com a trava ligada
  ShowStatus,  // S1+A1 segurados por 2 s: piscar SOCD e perfil
};

class Hotkeys {
 public:
  // `held`: máscara física já sem trepidação (orientada). `cfg`: trava e modo
  // USB atuais. Devolve a máscara que segue para o jogo e, em `action`, o
  // atalho acionado nesta varredura (borda).
  uint32_t process(uint32_t held, uint32_t nowUs, const Config& cfg, Action& action);

  // true enquanto S1+S2 estão segurados (e a trava está desligada).
  bool layerActive() const { return layer_; }

  // true enquanto o Capture (camada + R3, modo Switch) está segurado: some
  // btn::CAPTURE à máscara lógica, depois do remapeamento e da trava.
  bool captureHeld() const { return capture_; }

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
  bool capture_ = false;
  // destravar
  bool unlockArmed_ = false;  // o combo foi solto desde que a trava ligou
  bool unlockHolding_ = false;
  uint32_t unlockStartUs_ = 0;
  // consulta (S1+A1)
  bool statusHolding_ = false;
  bool statusFired_ = false;
  uint32_t statusStartUs_ = 0;

  void trackStatus(uint32_t held, uint32_t nowUs, Action& action);
};

// Aplica o atalho na configuração; devolve true se algo mudou. Trocar para
// um perfil desativado não faz nada. ShowStatus não muda a configuração.
bool applyAction(Action a, Config& cfg);

// ==========================================================================
// lib/core/src/menu.h
// ==========================================================================
// Menu no display OLED, navegado pelos próprios botões.
//
// Abrir: segure S1 (Select) + S2 (Start), sem outro botão, por 2 segundos.
//        Com a trava (modo torneio) ligada, o menu não abre. Sem display
//        (oledBegin() falhou) o firmware não chama o menu: nada abre.
// No menu:  ↑ ↓  escolhe o item      ← →  muda o valor
//           B1   confirma / entra    B2   volta (no menu principal: sai)
// Enquanto o menu está aberto o jogo recebe tudo solto. Ao sair, os botões
// ainda segurados só voltam a valer depois de soltos (nada vaza para o jogo)
// e a configuração é salva uma vez só. Sem nenhum botão por 60 s, o menu
// fecha sozinho.
//
// Os botões chegam já com a orientação aplicada (alavanca de lado ou
// espelhada): ↑ é sempre o ↑ de quem joga.
//
// Telas: principal (valores com ← →), perfis ativados, remapeamento,
// histórico de entradas (B1 limpa), telemetria (← → percorre os 17 botões
// com nome e GPIO; B1 zera), autoteste de curtos (B1 repete), Sobre (versão,
// build, elf) e as confirmações de Wi-Fi e fábrica.
// Por perfil (o ativo): SOCD, direções, 4 direções, jogo-alvo, alternar (só
// limpar: a máscara é por botão, montada no configurador) e o remapeamento.
// Nome do perfil e nome USB só aparecem (editar, só no configurador).
//
// Trava: o menu não abre com ela. Se ela ligar de fora com o menu aberto
// (chave física, configurador), o menu fecha na varredura seguinte. TRAVA,
// MODO WIFI e FABRICA não fazem nada com a trava ligada (a TRAVA ligada pelo
// próprio menu ainda pode ser desligada antes de sair).



constexpr uint32_t kMenuHoldUs = 2000000;         // S1+S2 até abrir
constexpr uint32_t kMenuIdleUs = 60000000;        // fecha sozinho sem uso
constexpr uint32_t kMenuRepeatDelayUs = 400000;   // ↑↓←→ segurados repetem
constexpr uint32_t kMenuRepeatUs = 120000;
constexpr uint8_t kMenuLines = 6;                 // 64 px / 10 px por linha
constexpr uint8_t kMenuCols = 21;                 // 128 px / 6 px por letra

// O que o menu pede ao firmware (uma vez, na varredura em que fecha).
enum class MenuCommand : uint8_t {
  None,
  Closed,          // fechou: salve se a configuração mudou
  WebMode,         // fechou pedindo o modo configuração por Wi-Fi
  Factory,         // fechou pedindo o padrão de fábrica
  ResetTelemetry,  // continua aberto: zere os contadores
  ClearHistory,    // continua aberto: limpe o histórico de entradas
  ShortTest,       // continua aberto: rode o autoteste de curtos (sem botão apertado)
};

// Números da tela de telemetria (o menu só mostra).
struct MenuInfo {
  const char* version = "";
  uint32_t loopsPerSecond = 0;
  uint32_t maxGapUs = 0;
  uint32_t loopP99Us = 0;             // Telemetry::loopHistogram().percentile(99)
  const uint32_t* presses = nullptr;  // kButtons valores, ou nullptr
  const uint32_t* bounces = nullptr;
  const int8_t* gpio = nullptr;       // GPIO de cada botão (-1 = sem pino), ou nullptr
  const InputHistory* history = nullptr;
  const char* build = "";             // git describe (FW_BUILD)
  const char* elf = "";               // elf_sha256 em hex (16 letras)
  const ShortTestResult* shortTest = nullptr;  // último autoteste, ou nullptr
  bool shortTestPending = false;      // pedido, esperando soltar os botões
};

// Texto pronto para o display: só maiúsculas, dígitos e alguns sinais.
struct MenuView {
  char line[kMenuLines][kMenuCols + 1];
  int8_t highlight;  // linha em destaque (invertida), -1 = nenhuma
};

class Menu {
 public:
  // `held`: botões físicos sem trepidação, já girados. Devolve a máscara que
  // segue para os atalhos e o jogo (0 com o menu aberto). Pode mudar `cfg`.
  uint32_t process(uint32_t held, uint32_t nowUs, Config& cfg, MenuCommand& cmd);

  bool isOpen() const { return open_; }
  // Fecha já (ex.: a chave de trava fechou). `cmd` vira Closed se estava aberto.
  void forceClose(uint32_t held, MenuCommand& cmd);
  // Muda a cada mudança de tela, cursor ou valor: redesenhe quando mudar.
  uint32_t revision() const { return revision_; }
  // true nas telas de telemetria e de histórico (os números mudam sozinhos):
  // redesenhe a cada ~250 ms.
  bool showsTelemetry() const {
    return open_ && (screen_ == Screen::Telemetry || screen_ == Screen::History ||
                     screen_ == Screen::ShortTest);
  }

  void render(const Config& cfg, const MenuInfo& info, MenuView& v) const;

 private:
  enum class Screen : uint8_t {
    Main,
    Profiles,
    Remap,
    History,
    Telemetry,
    ShortTest,
    About,
    ConfirmWeb,
    ConfirmFactory,
  };

  void openMenu(uint32_t held, uint32_t nowUs, const Config& cfg);
  void close(uint32_t held, MenuCommand reason, MenuCommand& cmd);
  void handleMain(uint32_t ev, Config& cfg, uint32_t held, MenuCommand& cmd);
  void handleRemap(uint32_t ev, Config& cfg);
  void handleProfiles(uint32_t ev, Config& cfg);

  bool open_ = false;
  bool holding_ = false;
  uint32_t holdStartUs_ = 0;
  uint32_t suppressed_ = 0;  // segurados ao fechar: fora do jogo até soltar
  uint32_t ignore_ = 0;      // segurados ao abrir: fora do menu até soltar
  uint32_t prev_ = 0;
  uint32_t repeatStartUs_ = 0, lastRepeatUs_ = 0;
  uint32_t lastInputUs_ = 0;
  Screen screen_ = Screen::Main;
  uint8_t cursor_ = 0;       // item do menu principal
  uint8_t remapCursor_ = 0;  // botão físico na tela de remapeamento
  uint8_t telemetryCursor_ = 0;  // botão mostrado na telemetria
  uint8_t profilesCursor_ = 0;   // perfil na tela de perfis ativados
  InputMode openMode_ = InputMode::Hid;
  XInputSubtype openSubtype_ = XInputSubtype::Gamepad;
  bool openXinputFull_ = false;
  bool lockByMenu_ = false;  // a trava ligada agora foi ligada por este menu
  uint32_t revision_ = 0;
};

// Nomes curtos (maiúsculas, sem acento) usados no display.
const char* socdName(SocdMode m);
const char* modeName(InputMode m);
const char* dpadName(DpadMode m);
const char* buttonName(uint8_t bit);  // bit de buttons.h; "--" se fora
const char* orientationName(uint8_t o);  // "0", "90"... "E 270" (E = espelhado)
const char* targetGameName(TargetGame g);  // "LIVRE", "SF6"... (até 11 letras)

// ==========================================================================
// lib/core/src/consoles.h
// ==========================================================================
// Relatórios dos modos XInput (Xbox 360 no PC) e Nintendo Switch (HORIPAD).
// Só montagem de bytes: o transporte USB fica em src/.
// Mapeamento dos botões igual ao do GP2040-CE, para quem já usa outro
// leverless não precisar reaprender.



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
// Byte de subtipo no descritor de classe do XInput (XInputSubtype da config):
// 0x01 = gamepad, 0x03 = arcade stick (valores do XInputDescriptors.h do GP2040-CE).
uint8_t xinputSubtypeByte(uint8_t subtype);
// Bytes no formato do controle de Xbox 360: [0x00][0x14][botões LE]...
void packXInput(const XInputReport& r, uint8_t* out);  // kXInputReportSize bytes

// ------------------------------------------------------------ Switch ----
//   B1=B  B2=A  B3=Y  B4=X  L1=L  R1=R  L2=ZL  R2=ZR
//   S1=−  S2=+  L3/R3=analógicos  A1=Home
//   Capture = btn::CAPTURE (camada S1+S2 + R3, só no modo Switch: hotkeys.h)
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

// ------------------------------------------------- XInput: nº do jogador ----
// O host manda, no endpoint OUT do XInput, a mensagem de LED [0x01][0x03][p]:
//   p = 0x02..0x05  pisca e acende o quadrante 1..4
//   p = 0x06..0x09  acende o quadrante 1..4
// Devolve o jogador (1..4) ou 0 se a mensagem não for de LED/jogador (outros
// padrões, vibração [0x00][0x08]..., tamanho curto). A vibração é ignorada.
uint8_t xinputPlayerFromLed(const uint8_t* buf, size_t len);

// ------------------------------------------------------- minis retrô ----
// Mesmos bytes do GP2040-CE (MIT), drivers de src/drivers/{astro,egret,
// neogeo,mdmini,pcengine,psclassic} no commit
// 8d1d58a56f28c4009c78b92fa98048a19efd8521 (dez/2026). `cleaned` é a
// máscara depois do SOCD (buttons.h). O D-pad vira o que cada console
// espera (eixos ou hat); direções opostas juntas (só no Bypass) = centro,
// como no GP2040-CE (no Mega Drive mini, igual a ele, ganha → e ↓).
// Mapeamento dos botões (nomes do GP2040-CE, os mesmos deste projeto):
//   Astro City mini: B1=A B2=B B3=D B4=E R1=F R2=C S1=Crédito S2=Start
//   Egret II mini:   o mesmo + A1=Menu
//   NEOGEO mini:     B3=A B1=B B4=C B2=D S1=Select S2=Start A1=Options
//                    L1 L2 R1 R2
//   Mega Drive mini: B1=A B2=B B3=X B4=Y R1=Z R2=C S2=Start S1=Mode
//   PC Engine mini:  B1=I B2=II S1=Select S2=Run
//   PlayStation Classic: B1=✕ B2=○ B3=□ B4=△ L1 R1 L2 R2 S1=Select S2=Start
constexpr uint8_t kAstroReportSize = 8;     // [1][7F][7F][x][y][botões LE][0]
constexpr uint8_t kEgretReportSize = 4;     // [botões LE][x][y]
constexpr uint8_t kNeoGeoReportSize = 21;   // [botões LE][hat][80 x4][0 x14]
constexpr uint8_t kMdMiniReportSize = 8;    // como o Astro
constexpr uint8_t kPcEngineReportSize = 8;  // [botões LE][hat][80 x4][0]
constexpr uint8_t kPsClassicReportSize = 2; // [botões LE] (D-pad nos bits 10..13)
constexpr uint8_t kRetroReportMax = kNeoGeoReportSize;

// Tamanho do relatório do modo (0 se não for modo retrô; o modo é o valor
// numérico de InputMode, 4..9).
uint8_t retroReportSize(uint8_t inputMode);
// Monta o relatório do modo em `out` (retroReportSize bytes). Devolve o
// tamanho, ou 0 se o modo não for retrô.
uint8_t buildRetroReport(uint8_t inputMode, uint32_t cleaned, uint8_t* out);

// ==========================================================================
// lib/core/src/telemetry.h
// ==========================================================================
// Telemetria: apertos e repiques por botão e velocidade do loop de leitura.
// Aparece na página do modo Wi-Fi e na tela de telemetria do menu do OLED.
// Por volta do loop custa poucas instruções (só contadores).



class Telemetry {
 public:
  // raw: máscara lida do GPIO; debounced: saída do Debouncer; nowUs: relógio.
  //  - aperto: o botão passou de solto para apertado depois do debounce;
  //  - repique: o sinal cru mudou e o debounce segurou (contato trepidando).
  //    Muitos repiques num botão indicam microswitch gasto ou mau contato.
  void update(uint32_t raw, uint32_t debounced, uint32_t nowUs);
  void reset();  // zera apertos, repiques e o histograma do laço

  uint32_t presses(uint8_t bit) const { return bit < kButtons ? presses_[bit] : 0; }
  uint32_t bounces(uint8_t bit) const { return bit < kButtons ? bounces_[bit] : 0; }

  // Da última janela completa de 1 s: voltas do loop e maior intervalo entre
  // duas voltas (µs). Zero até fechar a primeira janela.
  uint32_t loopsPerSecond() const { return loopsPerSecond_; }
  uint32_t maxGapUs() const { return maxGapUs_; }

  // Todos os intervalos entre voltas do laço desde o último reset() (µs):
  // p50/p99/máximo para a página e o OLED.
  const Log2Histogram& loopHistogram() const { return loopHist_; }

 private:
  static constexpr uint32_t kWindowUs = 1000000;

  uint32_t presses_[kButtons] = {};
  uint32_t bounces_[kButtons] = {};
  uint32_t lastRaw_ = 0, lastDebounced_ = 0;
  bool started_ = false;
  uint32_t lastUs_ = 0, windowStartUs_ = 0;
  uint32_t loops_ = 0, gapUs_ = 0;
  uint32_t loopsPerSecond_ = 0, maxGapUs_ = 0;
  Log2Histogram loopHist_;
};

// ==========================================================================
// lib/core/src/feature.h
// ==========================================================================
// Relatórios de característica (feature) do modo HID, lidos e gravados pela
// página docs/configurar/ via WebHID. Protocolo 4. Só bytes e regras: o
// transporte (tud_hid_get/set_report_cb) e a trava de concorrência
// (portENTER_CRITICAL) ficam em src/usb_saida.cpp.
//
// Todos numa coleção de fabricante 0xFF00. Números em little endian. Nenhum
// passa de 63 bytes: CONFIG_TINYUSB_HID_BUFSIZE do núcleo é 64, com o ID.
//
//   ID 0  (sem ID; só GET de feature, wValue 0x0300) 8 bytes fixos
//     {0x21,0x26,0x01,0x07,0,0,0,0}: o PS3 pede isso para liberar o botão PS
//     (A1) em pads HID genéricos, como o GP2040-CE v0.7.0. Não está no
//     descritor e a página não usa.
//   ID 2  info (44 bytes, GET e SET)
//     [0] protocolo=4   [1..3] versão do firmware (maior, menor, correção)
//     [4] modo USB   [5] trava   [6] perfil ativo   [7] nº de perfis (4)
//     [8] orientação 0..7   [9..10] debounce µs   [11] confirmação 0/1
//     [12] layout HID   [13] contraste   [14] apagar tela (min, 0 = nunca)
//     [15] layout da tela   [16] subtipo XInput
//     [17] estado (kFlag*)   [18] situação do último comando (Status)
//     [19] opções (config.h kOpt*: bit0 sem rádio, bit1 XInput completo)
//     [20..23] avisos de conformidade de cada perfil (conformity.h)
//     [24..43] nome USB (20 bytes ASCII, zeros = padrão; vale depois de reiniciar)
//     No SET valem [4..6], [8..16], [19] e [24..43]; [0] tem de ser 4.
//   ID 3..6  perfil 1..4 (38 bytes, GET e SET): o perfil do formato v4
//     (config.h): [0] socd [1] dpad [2..18] remap [19] 4 direções
//     [20] ativado [21] jogo-alvo [22..25] toggleMask [26..37] nome
//   ID 7  comando (4 bytes)
//     SET: ['L','V', 4, comando]   GET: ['L','V', 4, situação]
//     comandos: 1 aplicar e salvar, 2 salvar e reiniciar, 3 padrão de fábrica,
//     4 entrar no gravador (bootloader USB), 5 medição contínua liga,
//     6 medição contínua desliga, 7 zerar telemetria, 8 teste de polling
//     liga, 9 teste de polling desliga, 10 autoteste de curtos,
//     11 apagar o relatório de travamento (core dump; o firmware apaga num
//        momento quieto, sem botão apertado: fica "aceito" até lá).
//     3 e 4 só executam depois de o jogador segurar S2 por 2 s (hold_confirm.h).
//     Trava ligada: 2, 3, 4, 8, 10 e 11 são recusados (situação 2 = travado); no
//     SET da info, trocar o modo USB ou desligar a trava também.
//     Teste de polling (8/9): só no modo HID e só na RAM; alterna o bit menos
//     significativo do eixo rz a cada relatório (report.h), para Gamepadla,
//     evhz e a Gamepad API verem relatórios diferentes. Mede a taxa de
//     relatórios, não a latência.
//   ID 8  estatísticas (63 bytes, só GET; a página lê a ~16 Hz)
//     [0] protocolo=4   [1] estado (kStat*)   [2..5] voltas do laço por segundo
//     [6..7] laço p50 µs  [8..9] p99  [10..11] máx   [12..15] amostras
//     [16..21] latência do aperto p50/p99/máx µs   [22..25] amostras
//     [26..31] latência da soltura p50/p99/máx µs  [32..35] amostras
//     [36..39] menor heap livre (bytes)
//     [40..47] menor pilha livre (bytes, u16) das tarefas: laço, USB, OLED, Wi-Fi
//     [48..51] ligado há (s)   [52..53] pulsos curtos rejeitados (u16)
//     [54..55] pollings por segundo (conclusões IN, u16; 0 = sem medida)
//     [56..57] p99 do intervalo entre conclusões (µs)
//     [58..59] ISR -> tarefa usbd p50 (µs)   [60..61] p99 (µs)   [62] reservado
//     Valores u16 saturam em 65535. A latência e o polling só valem com a
//     medição contínua ligada (kStatLatencyValid / kStatPollingValid).
//   ID 9  histórico para treino (63 bytes, só GET; a página lê a ~16 Hz)
//     [0..1] revisão (nº de eventos registrados, dá a volta em 65536)
//     [2] entradas válidas (0..10)
//     [3..62] 10 entradas de 6 bytes, a mais recente primeiro:
//       [0..2] máscara que foi para o jogo (u24: bits de buttons.h, com o
//              Capture no bit 17)  [3..5] µs desde a entrada anterior (u24,
//              satura em 16777215)
//     Uma entrada nova a cada mudança da máscara (aperto OU soltura). Se a
//     revisão andou mais que 10 entre duas leituras, a página perdeu eventos.
//   ID 10 diagnóstico (63 bytes, só GET)
//     [0] protocolo=4   [1] estado (kDiag*)
//     [2..5] entrada presa: botões físicos (u32)   [6] motivo (StuckReason)
//     [7] autoteste de curtos: ShortTestState
//     [8..11] botões em curto (u32)   [12..15] botões não testados (u32,
//     estavam apertados)   [16] nº de pares em curto   [17..18] primeiro par
//     (bits 0..16; 0xFF = nenhum)   [19] reservado
//     [20..23] maior pausa de gravação na flash, saveStallUs (u32)
//     [24..27] divergências ao reaplicar os GPIOs dos botões (u32)
//     [28..35] 8 primeiros bytes do app_elf_sha256 (16 hex)
//     [36..59] build id (git describe, até 24 letras ASCII, zeros no fim)
//     [60..62] reservado
//   ID 11 relatório de travamento (core dump, 56 bytes, só GET)
//     [0] presente 0/1   [1] nº de endereços do backtrace (0..8)
//     [2..17] tarefa (16 bytes ASCII, zeros no fim)   [18..21] PC (u32)
//     [22..53] endereços (u32 x8)   [54..55] reservado
//     Só é apagado pelo comando 11 (ou POST no Wi-Fi), depois de a página
//     copiar o relatório.



namespace feature {

constexpr uint8_t kProtocol = 4;

constexpr uint8_t kIdGamepad = 1;
constexpr uint8_t kIdInfo = 2;
constexpr uint8_t kIdProfile0 = 3;
constexpr uint8_t kIdCommand = kIdProfile0 + kProfiles;  // 7
constexpr uint8_t kIdStats = kIdCommand + 1;             // 8
constexpr uint8_t kIdHistory = kIdStats + 1;             // 9
constexpr uint8_t kIdDiag = kIdHistory + 1;              // 10
constexpr uint8_t kIdCoreDump = kIdDiag + 1;             // 11
constexpr uint8_t kIdPs3 = 0;  // GET de feature sem ID (PS3)

constexpr uint8_t kInfoSize = 44;
constexpr uint8_t kCommandSize = 4;
constexpr uint8_t kStatsSize = 63;
constexpr uint8_t kHistorySize = 63;
constexpr uint8_t kDiagSize = 63;
constexpr uint8_t kCoreDumpSize = 56;
constexpr uint8_t kPs3Size = 8;
constexpr uint8_t kPs3Magic[kPs3Size] = {0x21, 0x26, 0x01, 0x07, 0, 0, 0, 0};
constexpr uint8_t kMaxReportSize = 63;  // 64 do buffer da TinyUSB menos o ID

constexpr uint8_t kHistoryEntries = 10;
constexpr uint8_t kBuildIdSize = 24;
constexpr uint8_t kElfShaSize = 8;
constexpr uint8_t kCoreDumpTaskSize = 16;
constexpr uint8_t kCoreDumpAddrs = 8;
constexpr uint8_t kMagic0 = 'L', kMagic1 = 'V';

// Tamanho do relatório (sem o byte de ID) para o descritor; 0 = ID desconhecido.
uint8_t reportSize(uint8_t id);

enum class Command : uint8_t {
  None = 0,
  Apply = 1,       // aplicar e salvar
  SaveReboot = 2,  // salvar e reiniciar
  Factory = 3,     // padrão de fábrica e reiniciar (confirmação física)
  Bootloader = 4,  // entrar no gravador USB (confirmação física)
  MeasureOn = 5,   // medição contínua de latência liga
  MeasureOff = 6,
  ResetStats = 7,  // zera apertos, repiques e histogramas
  PollingTestOn = 8,   // teste de polling (só HID, só RAM)
  PollingTestOff = 9,
  ShortTest = 10,      // autoteste da matriz de curtos (resultado no ID 10)
  ClearCrash = 11,     // apaga o core dump depois de copiado (recusado com a trava)
};
constexpr Command kLastCommand = Command::ClearCrash;

enum class Status : uint8_t {
  Idle = 0,
  Accepted = 1,        // comando aceito (ou dados guardados)
  Locked = 2,          // recusado: trava (modo torneio) ligada
  WaitingConfirm = 3,  // segure S2 por 2 s no controle
  ConfirmExpired = 4,  // ninguém confirmou em 10 s
  BadCommand = 5,      // comando desconhecido
  BadMagic = 6,        // sem 'L','V' ou protocolo diferente de 4
  Invalid = 7,         // dados fora da faixa
  Done = 8,            // executado
};

// [17] da info
constexpr uint8_t kFlagReadOnly = 1u << 0;   // config gravada é de firmware mais novo
constexpr uint8_t kFlagSafeMode = 1u << 1;   // subiu no modo seguro
constexpr uint8_t kFlagOled = 1u << 2;       // tela presente
constexpr uint8_t kFlagBypass = 1u << 3;     // Bypass ativo de verdade
constexpr uint8_t kFlagMeasuring = 1u << 4;  // medição contínua ligada
constexpr uint8_t kFlagLockSwitch = 1u << 5;  // trava forçada pela chave física
constexpr uint8_t kFlagPollingTest = 1u << 6;  // teste de polling ligado
constexpr uint8_t kFlagConfigRestored = 1u << 7;  // config veio da cópia A/B

// [1] das estatísticas
constexpr uint8_t kStatMeasuring = 1u << 0;
constexpr uint8_t kStatSafeMode = 1u << 1;
constexpr uint8_t kStatLatencyValid = 1u << 2;  // modo HID: latência medida
constexpr uint8_t kStatPollingTest = 1u << 3;   // teste de polling ligado
constexpr uint8_t kStatConfigRestored = 1u << 4;
constexpr uint8_t kStatCoreDump = 1u << 5;      // há relatório de travamento
constexpr uint8_t kStatStuckInput = 1u << 6;    // entrada presa (ID 10)
constexpr uint8_t kStatPollingValid = 1u << 7;  // [54..61] medidos

// [1] do diagnóstico
constexpr uint8_t kDiagCoreDump = 1u << 0;
constexpr uint8_t kDiagConfigRestored = 1u << 1;
constexpr uint8_t kDiagLockSwitch = 1u << 2;
constexpr uint8_t kDiagWifiDisabled = 1u << 3;

struct Stats {
  uint8_t flags = 0;
  uint32_t loopsPerSecond = 0;
  HistSummary loop, press, release;
  uint32_t minFreeHeap = 0;
  uint16_t stackFree[4] = {};  // laço, USB, OLED, Wi-Fi
  uint32_t uptimeS = 0;
  uint32_t rejected = 0;
  uint32_t pollsPerSecond = 0;  // usb_timing.h
  uint32_t pollIntervalP99Us = 0;
  uint32_t isrToTaskP50Us = 0, isrToTaskP99Us = 0;
};

struct History {
  uint16_t revision = 0;
  uint8_t count = 0;                    // 0..kHistoryEntries
  uint32_t mask[kHistoryEntries] = {};  // [0] = mais recente
  uint32_t dtUs[kHistoryEntries] = {};
};

struct Diag {
  uint8_t flags = 0;  // kDiag*
  uint32_t stuckMask = 0;
  StuckReason stuckReason = StuckReason::None;
  ShortTestResult shortTest;
  uint32_t saveStallUs = 0;
  uint32_t gpioDivergences = 0;
  uint8_t elfSha[kElfShaSize] = {};
  char buildId[kBuildIdSize + 1] = {};  // texto; só os 24 primeiros vão
};

struct CoreDump {
  bool present = false;
  uint8_t addrCount = 0;  // 0..kCoreDumpAddrs
  char task[kCoreDumpTaskSize + 1] = {};
  uint32_t pc = 0;
  uint32_t addrs[kCoreDumpAddrs] = {};
};

size_t encodeInfo(const Config& c, uint8_t flags, Status st, uint8_t* out);  // kInfoSize
// Aplica os campos graváveis da info sobre `base` em `next`. Accepted,
// BadMagic (protocolo errado) ou Invalid. Não olha a trava.
Status decodeInfo(const uint8_t* in, size_t len, const Config& base, Config& next);

size_t encodeCommand(Command cmd, uint8_t* out);        // SET (a página manda)
size_t encodeCommandReply(Status st, uint8_t* out);     // GET
// Accepted e `cmd`, ou BadMagic / BadCommand.
Status parseCommand(const uint8_t* in, size_t len, Command& cmd);
bool commandBlockedByLock(Command cmd);  // 2, 3, 4, 8, 10 e 11
bool commandNeedsConfirm(Command cmd);   // 3 e 4

size_t encodeStats(const Stats& s, uint8_t* out);        // kStatsSize
size_t encodeHistory(const History& h, uint8_t* out);    // kHistorySize
size_t encodeDiag(const Diag& d, uint8_t* out);          // kDiagSize
size_t encodeCoreDump(const CoreDump& c, uint8_t* out);  // kCoreDumpSize

// Estado dos relatórios entre a página e o laço. Não é thread-safe: o
// firmware chama tudo dentro da mesma seção crítica.
class Endpoint {
 public:
  void publish(const Config& c) { shared_ = c; }  // configuração em uso
  void setFlags(uint8_t f) { flags_ = f; }
  void setStats(const Stats& s) { stats_ = s; }
  void setHistory(const History& h) { history_ = h; }
  void setDiag(const Diag& d) { diag_ = d; }
  void setCoreDump(const CoreDump& c) { coreDump_ = c; }
  void setStatus(Status s) { status_ = s; }
  Status status() const { return status_; }

  // tud_hid_get_report_cb (só FEATURE). Bytes escritos, 0 = ID desconhecido.
  // Info e perfis vêm da configuração publicada (em uso), não da em edição.
  // ID 0 devolve os 8 bytes do PS3 (kPs3Magic).
  uint16_t get(uint8_t id, uint8_t* buf, uint16_t len) const;
  // tud_hid_set_report_cb (só FEATURE).
  void set(uint8_t id, const uint8_t* buf, uint16_t len);

  // Comando pendente, uma vez. Apply/SaveReboot: `out` = configuração a
  // aplicar (a da página ou, se nada mudou, a publicada). Factory: Config{}.
  // Os outros não mexem em `out`. Se a trava ligou depois de a página
  // escrever, a mudança proibida é descartada (situação Locked, devolve None).
  Command take(Config& out);

 private:
  Config shared_, staged_;
  bool staging_ = false;
  Command pending_ = Command::None;
  Status status_ = Status::Idle;
  uint8_t flags_ = 0;
  Stats stats_;
  History history_;
  Diag diag_;
  CoreDump coreDump_;
};

}  // namespace feature

// ==========================================================================
// lib/core/src/input_log.h
// ==========================================================================
// Registro com tempo de cada mudança da saída, para o relatório 9 (treino
// de execução, docs/treino/, R2-P2.48). Diferente do InputHistory (notação
// para o OLED): aqui entra toda mudança da máscara (aperto e soltura) com o
// intervalo em µs, medido pelo firmware (a Gamepad API do navegador não tem
// timestamp confiável e o rAF limita a ~16 ms). Nada volta ao jogo.



class InputLog {
 public:
  static constexpr uint8_t kSize = feature::kHistoryEntries;

  // A cada varredura, com a máscara que foi para o jogo.
  void update(uint32_t mask, uint32_t nowUs);
  void clear();

  uint8_t size() const { return count_; }
  uint16_t revision() const { return revision_; }
  // 0 = mais recente.
  uint32_t maskAt(uint8_t i) const;
  uint32_t dtAt(uint8_t i) const;

  // Preenche o relatório 9.
  void fill(feature::History& h) const;

 private:
  uint32_t mask_[kSize] = {};
  uint32_t dt_[kSize] = {};
  uint8_t head_ = 0;  // próxima posição a escrever
  uint8_t count_ = 0;
  uint16_t revision_ = 0;
  uint32_t prev_ = 0;
  uint32_t lastUs_ = 0;
  bool started_ = false;
};

// ==========================================================================
// lib/core/src/web_api.h
// ==========================================================================
// Partes puras do modo configuração por Wi-Fi (testadas no PC): combo de
// boot, senha da rede, regras de Host/Origin e da senha padrão, resposta DNS
// do portal cativo e os JSON da página (estado, info e backup).
//
// Modo configuração: segure S2 (Start) SOZINHO ao conectar o cabo (ignorado
// com a trava ligada). O controle não vira controle: cria a rede
// "Leverless-XXXX" e serve a página em http://192.168.4.1. O Wi-Fi só existe
// nesse modo; jogando, o rádio fica desligado.
//
// Senha padrão (kDefaultWifiPassword): enquanto ela valer, a API só aceita
// GET (página e estado) e POST /api/senha: a página obriga a trocar primeiro.
// Com OLED, a primeira entrada no modo Wi-Fi gera uma senha aleatória
// (makeWifiPassword) e mostra na tela.



constexpr const char* kDefaultWifiPassword = "leverless";
constexpr size_t kWifiPasswordMin = 8;   // limites do WPA2-PSK
constexpr size_t kWifiPasswordMax = 63;

// true se os botões segurados no boot pedem o modo configuração (S2
// sozinho), a trava (modo torneio) está desligada e o rádio não foi
// desativado (Config::wifiDisabled, "sem rádio": o OLED mostra SEM RADIO).
bool isWebConfigCombo(uint32_t held, const Config& cfg);

// 8 a 63 caracteres ASCII imprimíveis (WPA2-PSK em texto).
bool isValidWifiPassword(const char* s, size_t len);

bool isDefaultWifiPassword(const char* s);

// Senha aleatória de kRandomPasswordLen letras de um alfabeto sem letras
// ambíguas (sem 0/O, 1/l/I). `rnd` devolve 32 bits aleatórios (esp_random no
// firmware). `out` precisa de kRandomPasswordLen + 1 bytes.
constexpr size_t kRandomPasswordLen = 10;
void makeWifiPassword(char* out, uint32_t (*rnd)());

// ------------------------------------------------- regras da API (HTTP) ----
constexpr const char* kWebIpText = "192.168.4.1";

// Host aceito: "192.168.4.1" ou "192.168.4.1:80", ou o nome do portal
// (`portalHost`, pode ser nullptr) com ou sem ":80"; nome sem diferenciar
// maiúsculas. Barra DNS rebinding (outro nome apontando para o controle).
bool isAllowedHost(const char* host, const char* portalHost);

// Origin dos POST: ausente (nullptr ou "") é aceito (não é navegador, ou o
// cabeçalho X-Leverless já exige CORS); senão tem de ser "http://" + um Host
// aceito. "null" e qualquer outro site são recusados.
bool isAllowedOrigin(const char* origin, const char* portalHost);

enum class WebVerdict : uint8_t {
  Allow = 0,
  BadHost = 1,          // 421/403: Host de fora
  BadOrigin = 2,        // 403: POST de outro site
  NeedNewPassword = 3,  // 403: troque a senha padrão primeiro
};

// Decide um pedido: método (POST ou não), caminho (sem query), Host, Origin
// e se a senha ainda é a padrão. Com a senha padrão só passam os GET (menos
// /api/config e /api/backup.json) e POST /api/senha.
WebVerdict webCheckRequest(bool isPost, const char* path, const char* host, const char* origin,
                           const char* portalHost, bool defaultPassword);

// Portal cativo: transforma a consulta DNS em `buf` (len bytes) na resposta,
// no mesmo buffer. Consulta do tipo A recebe `ip`; os outros tipos recebem
// resposta sem registro. Devolve o tamanho da resposta, ou 0 para ignorar
// (pacote inválido, que não é consulta, ou que não cabe em `cap`).
size_t dnsAnswer(uint8_t* buf, size_t len, size_t cap, const uint8_t ip[4]);

struct WebStatus {
  uint8_t mode = 0, active = 0;
  bool lock = false;
  uint8_t socd = 0;           // gravado no perfil
  bool bypass = false;        // Bypass ativo de verdade (effectiveSocd)
  uint8_t conformity = 0;     // avisos do perfil ativo (conformity.h)
  bool safeMode = false;      // subiu no modo seguro
  bool readOnly = false;      // config gravada é de firmware mais novo
  bool measuring = false;     // medição contínua de latência ligada
  const char* resetReason = nullptr;  // resetKindName(); nullptr = não informado
  uint32_t physical = 0;  // botões físicos (depois do debounce)
  uint32_t logical = 0;   // depois do remapeamento e da trava
  uint32_t output = 0;    // o que iria para o jogo (depois do SOCD)
  uint32_t uptimeS = 0;
  int16_t tempDeciC = INT16_MIN;  // INT16_MIN = sem leitura
  uint32_t loopsPerSecond = 0, maxGapUs = 0;
  HistSummary loop, latPress, latRelease;  // µs
  uint32_t minFreeHeap = 0;
  uint16_t stackFree[4] = {};  // laço, USB, OLED, Wi-Fi (bytes)
  uint32_t rejected = 0;       // pulsos curtos cortados pela confirmação
  uint8_t stations = 0;
  uint32_t presses[kButtons] = {};
  uint32_t bounces[kButtons] = {};
  // protocolo 4 / formato v4
  const char* profileName = nullptr;  // nome do perfil ativo
  uint8_t targetGame = 0;             // jogo-alvo do perfil ativo (ruleset.h)
  bool lockSwitch = false;            // trava forçada pela chave física
  bool pollingTest = false;           // teste de polling ligado
  bool configRestored = false;        // config veio da cópia A/B
  uint32_t pollsPerSecond = 0, pollIntervalP99Us = 0;  // usb_timing.h
  HistSummary isrToTask;
  uint32_t saveStallUs = 0;       // maior pausa de gravação
  uint32_t gpioDivergences = 0;   // ao reaplicar os GPIOs
  uint32_t stuckMask = 0;         // entrada presa (stuck_input.h)
  StuckReason stuckReason = StuckReason::None;
  ShortTestResult shortTest;
  bool coreDump = false;          // há relatório de travamento
  const char* coreDumpTask = nullptr;
  uint32_t coreDumpPc = 0;
  uint8_t coreDumpAddrCount = 0;
  const uint32_t* coreDumpAddrs = nullptr;  // coreDumpAddrCount valores
  const char* elfSha = nullptr;   // 16 letras hex, ou nullptr
  const char* buildId = nullptr;  // git describe, ou nullptr
};

// JSON de /api/estado. Devolve o tamanho escrito, ou 0 se não couber.
size_t formatStatusJson(char* out, size_t cap, const WebStatus& s);

// JSON de GET /api/backup.json (Content-Disposition: attachment):
//   {"formato":4,"versao":"2.1.0","blob":"04...","config":{...legível...}}
// "blob" é o bloco binário (encodeConfig) em hexadecimal: é o que a página
// manda de volta em POST /api/config para restaurar. "config" é só para
// gente ler. 0 se não couber (kBackupJsonMax basta).
constexpr size_t kBackupJsonMax = 2048;
size_t formatBackupJson(char* out, size_t cap, const Config& c, const char* version);

// Lê o "blob" de um JSON de backup (o colado na página) para `blob`.
// Devolve o tamanho em bytes, ou 0 se não achar/for inválido.
size_t parseBackupBlob(const char* json, size_t len, uint8_t* blob, size_t cap);

// JSON de /api/info: versão, nome da rede e o GPIO de cada botão (índice =
// bit de buttons.h; -1 = sem pino). 0 se não couber.
size_t formatInfoJson(char* out, size_t cap, const char* version, const char* ssid,
                      const int8_t gpioByBit[kButtons]);

// ==========================================================================
// include/pins.h
// ==========================================================================
// Mapa de pinos — mantenha em sincronia com docs/pinout.md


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

// Display OLED SSD1306 128x64 I2C (endereço 0x3C). Detectado no boot: sem
// display ligado, nada acontece.
constexpr int kOledSda = 41;
constexpr int kOledScl = 42;

// Pino de medição de latência: inverte o nível (sem atraso) a cada relatório
// entregue à USB. Para osciloscópio/analisador lógico. -1 desliga.
constexpr int kLatencyPin = 47;

// Chave física de trava (modo torneio, R2-P2.11): SS12D00 entre o pino e o
// GND, com o pull-up interno. Fechada (nível baixo) = travado: força a trava
// e o atalho S1+S2+A1 não destrava. Debounce próprio de 20 ms. Aberta (ou sem
// chave): vale a trava por software. -1 desliga. Abaixo de 32 (GPIO_IN_REG).
constexpr int kLockSwitch = 21;

// Buzzer piezo passivo (R2-P2.15), por PWM (LEDC): toca as piscadas de
// estado em bipes; mudo com a trava. Sugestão: 39. -1 desliga.
constexpr int kBuzzer = -1;

// Saída serial para o overlay de stream jogando em console (R2-P2.47): só
// TX, UART1, 921600 baud, 8N1. A cada mudança da saída (depois do SOCD) vai
// um quadro de 6 bytes: 0xA5, máscara (uint32, little endian, bits de
// buttons.h) e o XOR dos 4 bytes da máscara. Sugestão: 40. -1 desliga.
constexpr int kOverlayUartTx = -1;

// Segundo pino de medição (R2-P2.3): inverte o nível na interrupção da USB
// a cada fim de transferência (o host leu um relatório). Precisa ser >= 32
// (escrita direta em GPIO_OUT1). Sugestão: 40 — o mesmo da UART do overlay:
// escolha um dos dois. -1 desliga.
constexpr int kHostReadPin = -1;

}  // namespace pins

// ==========================================================================
// include/descritores.h
// ==========================================================================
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
//     feature ID 2 (info) ........... 44
//     feature ID 3..6 (perfis) ...... 38
//     feature ID 7 (comando) ........  4
//     feature ID 8 (estatísticas) ... 63
//     feature ID 9 (histórico) ...... 63
//     feature ID 10 (diagnóstico) ... 63
//     feature ID 11 (travamento) .... 56
//     (o ID 0 do PS3 não vai no descritor: feature.h)
//   kSwitchReportDesc (modo Switch, sem ID):
//     entrada ........................ 8  [botões 16][hat 4 + 4][LX LY RX RY][fab]
//     saída .......................... 8  (do console; ignorada)
//   kKeyboardReportDesc (modo Teclado, sem ID, boot):
//     entrada ........................ 8  [modificadores][0][6 teclas]
//     saída (LEDs) ................... 1
//   Minis retrô (sem ID; bytes do GP2040-CE, MIT, commit
//   8d1d58a56f28c4009c78b92fa98048a19efd8521; relatórios em consoles.h):
//     kAstroReportDesc  (Astro City mini) ....... entrada 8, saída 4
//     kEgretReportDesc  (Egret II mini) ......... entrada 4
//     kNeoGeoReportDesc (NEOGEO mini) ........... entrada 21, saída 4
//     kMdMiniReportDesc (Mega Drive mini) ....... entrada 8, saída 4
//     kPcEngineReportDesc (PC Engine mini) ...... entrada 8, feature/saída 8
//     kPsClassicReportDesc (PlayStation Classic)  entrada 2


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
    0x95, 0x2C,        //   Report Count (44)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0x85, 0x03,        //   Report ID (3)  perfil 1
    0x09, 0x03,        //   Usage (3)
    0x95, 0x26,        //   Report Count (38)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0x85, 0x04,        //   Report ID (4)  perfil 2
    0x09, 0x04,        //   Usage (4)
    0x95, 0x26,        //   Report Count (38)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0x85, 0x05,        //   Report ID (5)  perfil 3
    0x09, 0x05,        //   Usage (5)
    0x95, 0x26,        //   Report Count (38)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0x85, 0x06,        //   Report ID (6)  perfil 4
    0x09, 0x06,        //   Usage (6)
    0x95, 0x26,        //   Report Count (38)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0x85, 0x07,        //   Report ID (7)  comando
    0x09, 0x07,        //   Usage (7)
    0x95, 0x04,        //   Report Count (4)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0x85, 0x08,        //   Report ID (8)  estatísticas
    0x09, 0x08,        //   Usage (8)
    0x95, 0x3F,        //   Report Count (63)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0x85, 0x09,        //   Report ID (9)  histórico
    0x09, 0x09,        //   Usage (9)
    0x95, 0x3F,        //   Report Count (63)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0x85, 0x0A,        //   Report ID (10) diagnóstico
    0x09, 0x0A,        //   Usage (10)
    0x95, 0x3F,        //   Report Count (63)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0x85, 0x0B,        //   Report ID (11) travamento
    0x09, 0x0B,        //   Usage (11)
    0x95, 0x38,        //   Report Count (56)
    0xB1, 0x02,        //   Feature (Data, Var, Abs)
    0xC0,              // End Collection
};
// Onde começa a coleção de fabricante (o resto é o gamepad da TinyUSB).
inline constexpr size_t kHidGamepadDescLen = 68;

inline constexpr uint8_t kHidGamepadReportSize = 11;
inline constexpr uint8_t kHidInfoSize = 44;
inline constexpr uint8_t kHidProfileSize = 38;
inline constexpr uint8_t kHidCommandSize = 4;
inline constexpr uint8_t kHidStatsSize = 63;
inline constexpr uint8_t kHidHistorySize = 63;
inline constexpr uint8_t kHidDiagSize = 63;
inline constexpr uint8_t kHidCoreDumpSize = 56;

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

// --------------------------------------------------------- minis retrô ----
// Cópias exatas dos descritores do GP2040-CE (MIT; headers/drivers/*/
// *Descriptors.h no commit 8d1d58a56f28c4009c78b92fa98048a19efd8521). Cada
// console só aceita o próprio VID/PID e o próprio relatório: nada aqui pode
// mudar. VID/PID, textos e endpoints em src/usb_saida.cpp (kRetro).
// Nenhum foi testado no console por este projeto.
// astro_report_descriptor (101 bytes)
inline constexpr uint8_t kAstroReportDesc[] = {
    0x05, 0x01,        // Usage Page (Generic Desktop Ctrls)
    0x09, 0x04,        // Usage (Joystick)
    0xA1, 0x01,        // Collection (Application)
    0xA1, 0x02,        //   Collection (Logical)
    0x75, 0x08,        //     Report Size (8)
    0x95, 0x05,        //     Report Count (5)
    0x15, 0x00,        //     Logical Minimum (0)
    0x26, 0xFF, 0x00,  //     Logical Maximum (255)
    0x35, 0x00,        //     Physical Minimum (0)
    0x46, 0xFF, 0x00,  //     Physical Maximum (255)
    0x09, 0x30,        //     Usage (X)
    0x09, 0x30,        //     Usage (X)
    0x09, 0x30,        //     Usage (X)
    0x09, 0x30,        //     Usage (X)
    0x09, 0x31,        //     Usage (Y)
    0x81, 0x02,        //     Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x75, 0x04,        //     Report Size (4)
    0x95, 0x01,        //     Report Count (1)
    0x25, 0x07,        //     Logical Maximum (7)
    0x46, 0x3B, 0x01,  //     Physical Maximum (315)
    0x65, 0x14,        //     Unit (System: English Rotation, Length: Centimeter)
    0x09, 0x00,        //     Usage (Undefined)
    0x81, 0x42,        //     Input (Data,Var,Abs,No Wrap,Linear,Preferred State,Null State)
    0x65, 0x00,        //     Unit (None)
    0x75, 0x01,        //     Report Size (1)
    0x95, 0x0A,        //     Report Count (10)
    0x25, 0x01,        //     Logical Maximum (1)
    0x45, 0x01,        //     Physical Maximum (1)
    0x05, 0x09,        //     Usage Page (Button)
    0x19, 0x01,        //     Usage Minimum (0x01)
    0x29, 0x0A,        //     Usage Maximum (0x0A)
    0x81, 0x02,        //     Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x06, 0x00, 0xFF,  //     Usage Page (Vendor Defined 0xFF00)
    0x75, 0x01,        //     Report Size (1)
    0x95, 0x0A,        //     Report Count (10)
    0x25, 0x01,        //     Logical Maximum (1)
    0x45, 0x01,        //     Physical Maximum (1)
    0x09, 0x01,        //     Usage (0x01)
    0x81, 0x02,        //     Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0xC0,              //   End Collection
    0xA1, 0x02,        //   Collection (Logical)
    0x75, 0x08,        //     Report Size (8)
    0x95, 0x04,        //     Report Count (4)
    0x46, 0xFF, 0x00,  //     Physical Maximum (255)
    0x26, 0xFF, 0x00,  //     Logical Maximum (255)
    0x09, 0x02,        //     Usage (0x02)
    0x91, 0x02,        //     Output (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)
    0xC0,              //   End Collection
    0xC0,              // End Collection
};
// egret_report_descriptor (49 bytes)
inline constexpr uint8_t kEgretReportDesc[] = {
    0x05, 0x01,        // Usage Page (Generic Desktop Ctrls)
    0x09, 0x04,        // Usage (Joystick)
    0xA1, 0x01,        // Collection (Application)
    0x15, 0x00,        //   Logical Minimum (0)
    0x25, 0x01,        //   Logical Maximum (1)
    0x35, 0x00,        //   Physical Minimum (0)
    0x45, 0x01,        //   Physical Maximum (1)
    0x75, 0x01,        //   Report Size (1)
    0x95, 0x0C,        //   Report Count (12)
    0x05, 0x09,        //   Usage Page (Button)
    0x19, 0x01,        //   Usage Minimum (0x01)
    0x29, 0x0C,        //   Usage Maximum (0x0C)
    0x81, 0x02,        //   Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x95, 0x04,        //   Report Count (4)
    0x81, 0x01,        //   Input (Const,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x05, 0x01,        //   Usage Page (Generic Desktop Ctrls)
    0x26, 0xFF, 0x00,  //   Logical Maximum (255)
    0x46, 0xFF, 0x00,  //   Physical Maximum (255)
    0x09, 0x30,        //   Usage (X)
    0x09, 0x31,        //   Usage (Y)
    0x75, 0x08,        //   Report Size (8)
    0x95, 0x02,        //   Report Count (2)
    0x81, 0x02,        //   Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0xC0,              // End Collection
};
// neogeo_report_descriptor (150 bytes)
inline constexpr uint8_t kNeoGeoReportDesc[] = {
    0x05, 0x01,        // Usage Page (Generic Desktop Ctrls)
    0x09, 0x05,        // Usage (Game Pad)
    0xA1, 0x01,        // Collection (Application)
    0x15, 0x00,        //   Logical Minimum (0)
    0x25, 0x01,        //   Logical Maximum (1)
    0x35, 0x00,        //   Physical Minimum (0)
    0x45, 0x01,        //   Physical Maximum (1)
    0x75, 0x01,        //   Report Size (1)
    0x95, 0x0F,        //   Report Count (15)
    0x05, 0x09,        //   Usage Page (Button)
    0x19, 0x01,        //   Usage Minimum (0x01)
    0x29, 0x0F,        //   Usage Maximum (0x0F)
    0x81, 0x02,        //   Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x95, 0x01,        //   Report Count (1)
    0x81, 0x01,        //   Input (Const,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x05, 0x01,        //   Usage Page (Generic Desktop Ctrls)
    0x25, 0x07,        //   Logical Maximum (7)
    0x46, 0x3B, 0x01,  //   Physical Maximum (315)
    0x75, 0x04,        //   Report Size (4)
    0x95, 0x01,        //   Report Count (1)
    0x65, 0x14,        //   Unit (System: English Rotation, Length: Centimeter)
    0x09, 0x39,        //   Usage (Hat switch)
    0x81, 0x42,        //   Input (Data,Var,Abs,No Wrap,Linear,Preferred State,Null State)
    0x65, 0x00,        //   Unit (None)
    0x95, 0x01,        //   Report Count (1)
    0x81, 0x01,        //   Input (Const,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x26, 0xFF, 0x00,  //   Logical Maximum (255)
    0x46, 0xFF, 0x00,  //   Physical Maximum (255)
    0x09, 0x30,        //   Usage (X)
    0x09, 0x31,        //   Usage (Y)
    0x09, 0x32,        //   Usage (Z)
    0x09, 0x35,        //   Usage (Rz)
    0x75, 0x08,        //   Report Size (8)
    0x95, 0x04,        //   Report Count (4)
    0x81, 0x02,        //   Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x05, 0x02,        //   Usage Page (Sim Ctrls)
    0x15, 0x00,        //   Logical Minimum (0)
    0x26, 0xFF, 0x00,  //   Logical Maximum (255)
    0x09, 0xC5,        //   Usage (Brake)
    0x09, 0xC4,        //   Usage (Accelerator)
    0x95, 0x02,        //   Report Count (2)
    0x75, 0x08,        //   Report Size (8)
    0x81, 0x02,        //   Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x06, 0x00, 0xFF,  //   Usage Page (Vendor Defined 0xFF00)
    0x26, 0xFF, 0x03,  //   Logical Maximum (1023)
    0x46, 0xFF, 0x03,  //   Physical Maximum (1023)
    0x09, 0x20,        //   Usage (0x20)
    0x09, 0x21,        //   Usage (0x21)
    0x09, 0x22,        //   Usage (0x22)
    0x09, 0x23,        //   Usage (0x23)
    0x09, 0x24,        //   Usage (0x24)
    0x09, 0x25,        //   Usage (0x25)
    0x75, 0x10,        //   Report Size (16)
    0x95, 0x06,        //   Report Count (6)
    0x81, 0x02,        //   Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x05, 0x08,        //   Usage Page (LEDs)
    0x09, 0x43,        //   Usage (Slow Blink On Time)
    0x15, 0x00,        //   Logical Minimum (0)
    0x26, 0xFF, 0x00,  //   Logical Maximum (255)
    0x35, 0x00,        //   Physical Minimum (0)
    0x46, 0xFF, 0x00,  //   Physical Maximum (255)
    0x75, 0x08,        //   Report Size (8)
    0x95, 0x01,        //   Report Count (1)
    0x91, 0x82,        //   Output (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position,Volatile)
    0x09, 0x44,        //   Usage (Slow Blink Off Time)
    0x91, 0x82,        //   Output (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position,Volatile)
    0x09, 0x45,        //   Usage (Fast Blink On Time)
    0x91, 0x82,        //   Output (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position,Volatile)
    0x09, 0x46,        //   Usage (Fast Blink Off Time)
    0x91, 0x82,        //   Output (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position,Volatile)
    0xC0,              // End Collection
};
// mdmini_report_descriptor (101 bytes)
inline constexpr uint8_t kMdMiniReportDesc[] = {
    0x05, 0x01,        // Usage Page (Generic Desktop Ctrls)
    0x09, 0x04,        // Usage (Joystick)
    0xA1, 0x01,        // Collection (Application)
    0xA1, 0x02,        //   Collection (Logical)
    0x75, 0x08,        //     Report Size (8)
    0x95, 0x05,        //     Report Count (5)
    0x15, 0x00,        //     Logical Minimum (0)
    0x26, 0xFF, 0x00,  //     Logical Maximum (255)
    0x35, 0x00,        //     Physical Minimum (0)
    0x46, 0xFF, 0x00,  //     Physical Maximum (255)
    0x09, 0x30,        //     Usage (X)
    0x09, 0x30,        //     Usage (X)
    0x09, 0x30,        //     Usage (X)
    0x09, 0x30,        //     Usage (X)
    0x09, 0x31,        //     Usage (Y)
    0x81, 0x02,        //     Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x75, 0x04,        //     Report Size (4)
    0x95, 0x01,        //     Report Count (1)
    0x25, 0x07,        //     Logical Maximum (7)
    0x46, 0x3B, 0x01,  //     Physical Maximum (315)
    0x65, 0x14,        //     Unit (System: English Rotation, Length: Centimeter)
    0x09, 0x00,        //     Usage (Undefined)
    0x81, 0x42,        //     Input (Data,Var,Abs,No Wrap,Linear,Preferred State,Null State)
    0x65, 0x00,        //     Unit (None)
    0x75, 0x01,        //     Report Size (1)
    0x95, 0x0A,        //     Report Count (10)
    0x25, 0x01,        //     Logical Maximum (1)
    0x45, 0x01,        //     Physical Maximum (1)
    0x05, 0x09,        //     Usage Page (Button)
    0x19, 0x01,        //     Usage Minimum (0x01)
    0x29, 0x0A,        //     Usage Maximum (0x0A)
    0x81, 0x02,        //     Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x06, 0x00, 0xFF,  //     Usage Page (Vendor Defined 0xFF00)
    0x75, 0x01,        //     Report Size (1)
    0x95, 0x0A,        //     Report Count (10)
    0x25, 0x01,        //     Logical Maximum (1)
    0x45, 0x01,        //     Physical Maximum (1)
    0x09, 0x01,        //     Usage (0x01)
    0x81, 0x02,        //     Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0xC0,              //   End Collection
    0xA1, 0x02,        //   Collection (Logical)
    0x75, 0x08,        //     Report Size (8)
    0x95, 0x04,        //     Report Count (4)
    0x46, 0xFF, 0x00,  //     Physical Maximum (255)
    0x26, 0xFF, 0x00,  //     Logical Maximum (255)
    0x09, 0x02,        //     Usage (0x02)
    0x91, 0x02,        //     Output (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)
    0xC0,              //   End Collection
    0xC0,              // End Collection
};
// pcengine_report_descriptor (94 bytes)
inline constexpr uint8_t kPcEngineReportDesc[] = {
    0x05, 0x01,        // Usage Page (Generic Desktop Ctrls)
    0x09, 0x05,        // Usage (Game Pad)
    0xA1, 0x01,        // Collection (Application)
    0x15, 0x00,        //   Logical Minimum (0)
    0x25, 0x01,        //   Logical Maximum (1)
    0x35, 0x00,        //   Physical Minimum (0)
    0x45, 0x01,        //   Physical Maximum (1)
    0x75, 0x01,        //   Report Size (1)
    0x95, 0x0E,        //   Report Count (14)
    0x05, 0x09,        //   Usage Page (Button)
    0x19, 0x01,        //   Usage Minimum (0x01)
    0x29, 0x0E,        //   Usage Maximum (0x0E)
    0x81, 0x02,        //   Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x95, 0x02,        //   Report Count (2)
    0x81, 0x01,        //   Input (Const,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x05, 0x01,        //   Usage Page (Generic Desktop Ctrls)
    0x25, 0x07,        //   Logical Maximum (7)
    0x46, 0x3B, 0x01,  //   Physical Maximum (315)
    0x75, 0x04,        //   Report Size (4)
    0x95, 0x01,        //   Report Count (1)
    0x65, 0x14,        //   Unit (System: English Rotation, Length: Centimeter)
    0x09, 0x39,        //   Usage (Hat switch)
    0x81, 0x42,        //   Input (Data,Var,Abs,No Wrap,Linear,Preferred State,Null State)
    0x65, 0x00,        //   Unit (None)
    0x95, 0x01,        //   Report Count (1)
    0x81, 0x01,        //   Input (Const,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x26, 0xFF, 0x00,  //   Logical Maximum (255)
    0x46, 0xFF, 0x00,  //   Physical Maximum (255)
    0x09, 0x30,        //   Usage (X)
    0x09, 0x31,        //   Usage (Y)
    0x09, 0x32,        //   Usage (Z)
    0x09, 0x35,        //   Usage (Rz)
    0x75, 0x08,        //   Report Size (8)
    0x95, 0x04,        //   Report Count (4)
    0x81, 0x02,        //   Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x75, 0x08,        //   Report Size (8)
    0x95, 0x01,        //   Report Count (1)
    0x81, 0x01,        //   Input (Const,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x0A, 0x4F, 0x48,  //   Usage (0x484F)
    0x75, 0x08,        //   Report Size (8)
    0x95, 0x08,        //   Report Count (8)
    0xB1, 0x02,        //   Feature (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)
    0x0A, 0x4F, 0x48,  //   Usage (0x484F)
    0x91, 0x02,        //   Output (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)
    0xC0,              // End Collection
};
// psclassic_report_descriptor (49 bytes)
inline constexpr uint8_t kPsClassicReportDesc[] = {
    0x05, 0x01,        // Usage Page (Generic Desktop Ctrls)
    0x09, 0x05,        // Usage (Game Pad)
    0xA1, 0x01,        // Collection (Application)
    0x15, 0x00,        //   Logical Minimum (0)
    0x25, 0x01,        //   Logical Maximum (1)
    0x75, 0x01,        //   Report Size (1)
    0x95, 0x0A,        //   Report Count (10)
    0x05, 0x09,        //   Usage Page (Button)
    0x19, 0x01,        //   Usage Minimum (0x01)
    0x29, 0x0A,        //   Usage Maximum (0x0A)
    0x81, 0x02,        //   Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x05, 0x01,        //   Usage Page (Generic Desktop Ctrls)
    0x09, 0x30,        //   Usage (X)
    0x09, 0x31,        //   Usage (Y)
    0x15, 0x00,        //   Logical Minimum (0)
    0x25, 0x02,        //   Logical Maximum (2)
    0x35, 0x00,        //   Physical Minimum (0)
    0x45, 0x02,        //   Physical Maximum (2)
    0x75, 0x02,        //   Report Size (2)
    0x95, 0x02,        //   Report Count (2)
    0x81, 0x02,        //   Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x75, 0x01,        //   Report Size (1)
    0x95, 0x02,        //   Report Count (2)
    0x81, 0x01,        //   Input (Const,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0xC0,              // End Collection
};

inline constexpr uint8_t kAstroInputSize = 8;
inline constexpr uint8_t kEgretInputSize = 4;
inline constexpr uint8_t kNeoGeoInputSize = 21;
inline constexpr uint8_t kMdMiniInputSize = 8;
inline constexpr uint8_t kPcEngineInputSize = 8;
inline constexpr uint8_t kPsClassicInputSize = 2;
// O NEOGEO mini declara uma 2ª interface HID com wDescriptorLength 101 e o
// GP2040-CE responde com o mesmo descritor (o host lê só os 101 primeiros).
inline constexpr uint16_t kNeoGeoAuxDescLen = 101;

// Compara dois arrays em tempo de compilação (static_assert em usb_saida.cpp).
 constexpr bool sameBytes(const uint8_t* a, const uint8_t* b, size_t n) {
  for (size_t i = 0; i < n; ++i)
    if (a[i] != b[i]) return false;
  return true;
}

}  // namespace desc

// ==========================================================================
// src/usb_saida.h
// ==========================================================================
// Saída USB em todos os modos (HID genérico, XInput, Switch, Teclado e os
// minis retrô) e o canal de configuração pelo navegador (WebHID, só no modo
// HID; protocolo 4 em lib/core/src/feature.h). Descritores HID em
// include/descritores.h.



// VID/PID do modo HID (e do Teclado). Único lugar: mude aqui quando a
// Espressif conceder um PID próprio (docs/pedido-pid.md). Hoje é o par da
// variante da placa (303A:1001), o mesmo do USB-Serial/JTAG da ROM.
constexpr uint16_t kVidHid = 0x303A;
constexpr uint16_t kPidHid = 0x1001;

// XInput composto (XInput + interface de configuração, modo 10, R2-P2.6):
// só existe compilado com -D LV_XINPUT_COMPOSITO. Precisa de um VID que o
// xpad do Linux aceite (0x1209, pid.codes) e de um PID próprio, ainda não
// pedido (docs/pedido-pid.md): 0x0001 é o "Test PID" do pid.codes, só para
// testes, NUNCA para distribuir.
constexpr uint16_t kVidXInputComposite = 0x1209;
constexpr uint16_t kPidXInputComposite = 0x0001;

// Monta os descritores do modo de cfg.mode (subtipo e XInput completo, nome
// USB) e liga a pilha USB. Com -D USB_INIT_NUCLEO_0 a pilha é iniciada por
// uma tarefa no núcleo 0 (experimento do R2-P2.1; docs/latencia.md).
void usbBegin(const Config& c);
bool usbStarted();

// Envia o estado dos botões (já limpos pelo SOCD). Só manda quando muda (ou
// sempre, com a medição contínua ou o teste de polling ligados no modo HID);
// reenvia tudo depois de cada nova montagem e pede remote wakeup se o host
// suspendeu e algo mudou. `scanUs`: quando a varredura leu os botões.
// Devolve true se um relatório novo foi entregue à USB nesta chamada.
bool usbSend(uint32_t cleaned, const Config& cfg, uint32_t scanUs);

bool usbMounted();
bool usbSuspended();

// Desconecta da USB e espera 100 ms (o host vê a saída na hora, em vez de
// esperar o tempo limite). Chame antes de TODO esp_restart.
void usbDisconnectForRestart();
// Entra no gravador da ROM pela USB nativa (usb_persist_restart). Não volta.
void usbEnterBootloader();

// --- Configuração pelo navegador (feature::Endpoint) ---------------------
void usbPublishConfig(const Config& cfg);
void usbSetFlags(uint8_t flags);       // feature::kFlag*
void usbSetStats(const feature::Stats& s);
void usbSetHistory(const feature::History& h);
void usbSetDiag(const feature::Diag& d);
void usbSetCoreDump(const feature::CoreDump& c);
void usbSetStatus(feature::Status s);
// Comando pendente (uma vez). Ver feature::Endpoint::take.
feature::Command usbTakeCommand(Config& out);

// --- Medição contínua, latência e polling (só modo HID) ------------------
void usbSetMeasuring(bool on);
bool usbMeasuring();
// Teste de polling (R2-P2.5): só HID, só RAM; alterna o LSB do eixo rz a
// cada relatório.
void usbSetPollingTest(bool on);
bool usbPollingTest();

struct UsbTimingInfo {
  HistSummary press, release;  // varredura -> conclusão (usb_timing.h)
  HistSummary pollInterval;    // intervalo entre conclusões seguidas
  HistSummary isrToTask;       // interrupção -> tarefa usbd
  uint32_t pollsPerSecond = 0;
  uint32_t lost = 0;           // envios medidos sem conclusão casada
};
void usbTiming(UsbTimingInfo& out);
// Zera os histogramas. A sequência só zera com nada em voo (no próximo envio).
void usbLatencyReset();

// Jogador (1..4) que o host do XInput mandou acender no LED; 0 = nenhum.
// `revision` muda a cada mensagem nova (para piscar uma vez).
uint8_t usbXInputPlayer(uint32_t& revision);

// Menor pilha livre (bytes) da tarefa "usbd" do núcleo; 0 se não achar.
uint16_t usbTaskStackFree();

// ==========================================================================
// src/leds.h
// ==========================================================================
// LED RGB de status da DevKit, pelo periférico RMT do ESP32-S3 (API do
// núcleo, sem biblioteca externa), e o buzzer opcional (pins::kBuzzer, LEDC).
// Paleta sem o par vermelho/verde e sem depender só de cor (piscadas).
// Tabela em docs/uso.md:
//
//   azul / ciano / amarelo / magenta  modo HID / XInput / Switch / Teclado
//   branco fraco                      minis retrô (Astro, Egret, NEOGEO...)
//   cor do modo piscando devagar      esperando o USB montar (cabo só de carga?)
//   cor do modo com piscada curta     trava (modo torneio) ligada (a cada 2 s)
//   branco fixo                       camada de atalhos ou menu aberto
//   branco piscando devagar           modo configuração por Wi-Fi
//   branco piscando rápido            "Segure Start 2 s" (confirmação física)
//   cor do modo novo piscando rápido  combo de boot esperando soltar (branco:
//                                     padrão de fábrica)
//   N piscadas + M brancas            estado (status_blink.h): SOCD e perfil;
//                                     Bypass = 3 magenta
//   N piscadas brancas                jogador do XInput (1..4)
//   vermelho/azul alternando          modo seguro
//
// Prioridade (a primeira que vale): modo seguro, "Segure Start", Wi-Fi,
// camada/menu, combo de boot, piscadas de estado, esperando o USB, trava,
// cor do modo. O buzzer toca só as piscadas de estado (agudo na cor do modo
// ou magenta, grave no branco) e fica mudo com a trava.



struct LedState {
  InputMode mode = InputMode::Hid;
  bool lock = false;
  bool layer = false;       // camada de atalhos ou menu do OLED aberto
  bool webMode = false;     // modo configuração por Wi-Fi
  bool safeMode = false;
  bool mounted = true;      // USB montado (no Wi-Fi não importa)
  bool confirming = false;  // esperando o jogador segurar Start
  bool bootCombo = false;   // combo de boot esperando soltar (boot_gate.h)
  bool bootComboWhite = false;  // ...e é o padrão de fábrica
  InputMode bootComboMode = InputMode::Hid;  // cor do modo novo
};

void ledsBegin();

// Começa uma sequência de piscadas (status_blink.h). Substitui a anterior.
void ledsShowPlan(const BlinkPlan& plan, uint32_t nowUs);
bool ledsPlanActive(uint32_t nowUs);

// Chame a cada volta do loop; só escreve no LED (e no buzzer) quando muda.
void ledsUpdate(const LedState& s, uint32_t nowUs);

// ==========================================================================
// src/oled.h
// ==========================================================================
// Display OLED SSD1306 128x64 (I2C, 0x3C) opcional: mostra modo, SOCD,
// jogo-alvo, perfil (número e nome), trava, avisos e os botões apertados
// (layouts Leverless, Stick e Histórico), o menu de ajustes (menu.h), avisos
// ampliados dos atalhos, a tela "Segure Start 2 s", a tela Sobre (versão,
// build e elf_sha256, no gesto de consulta S1+A1) e o modo Wi-Fi (rede e
// senha).
//
// Cabeçalho da tela de jogo (3 linhas de 21 letras):
//   1ª  modo USB              à direita: BYPASS > SEM USB > SEM RADIO > P1..P4
//                                        (jogador do XInput)
//   2ª  SOCD e jogo-alvo      à direita: TRAVA
//   3ª  entrada presa ("PRESO UP IO4") > aviso de conformidade > "P1 NOME"
//       com o modo das direções à direita (AN.E/AN.D e 4D) Roda numa tarefa de baixa
// prioridade no núcleo 0, longe do loop de leitura (núcleo 1): a
// transferência I2C de um quadro (~25 ms) nunca atrasa o controle.
//
// I2C com tempo limite curto; depois de alguns erros seguidos o barramento é
// reiniciado (Wire.end/begin + init do display), com tentativas espaçadas.



// Procura o display; sem display, os outros oled* não fazem nada.
bool oledBegin(uint8_t contrast);
bool oledPresent();

void oledSetContrast(uint8_t contrast);

// Protetor de tela: apaga o painel (`asleep`) e desloca o desenho `shift` px.
void oledSetSleep(bool asleep, uint8_t shift);

// Modo configuração por Wi-Fi: nome da rede, senha (nullptr = não mostra) e
// o endereço da página.
void oledSetWebInfo(const char* ssid, const char* password);

// Tela de jogo. Copiada para a tarefa do display só quando muda; o texto
// (inclusive o do histórico) é formatado lá, fora do laço de leitura
// (R2-P3.2). Histórico: linha 0 = sequência compacta (formatHistoryLine),
// 1..3 = as últimas entradas com o intervalo em ms (a mais recente primeiro).
constexpr uint8_t kOledHistoryLines = 4;
struct OledGame {
  InputMode mode = InputMode::Hid;
  uint8_t active = 0;
  bool lock = false;
  SocdMode socd = SocdMode::Neutral;  // o que vai para a saída (effectiveSocd)
  DpadMode dpad = DpadMode::Dpad;
  bool fourWay = false;
  bool bypass = false;  // marca "BYPASS"
  OledLayout layout = OledLayout::Leverless;
  const char* warning = "";  // conformityShortText (texto estático)
  uint32_t physical = 0;     // Leverless: posição física dos botões
  uint32_t oriented = 0;     // Stick: direções já orientadas
  bool noUsb = false;        // USB não montou em ~3 s (cabo só de carga?)
  bool wifiDisabled = false;  // "SEM RADIO" (Config::wifiDisabled)
  uint8_t xinputPlayer = 0;  // 1..4: jogador que o host do XInput deu; 0 = nenhum
  TargetGame targetGame = TargetGame::Free;
  char profileName[kProfileNameSize] = {};
  char stuck[22] = {};       // texto da entrada presa; vazio = nenhuma
  InputHistory history;      // só no layout Histórico (cópia)
};
void oledUpdate(const OledGame& g);

// Aviso ampliado (2x) por ~1,5 s ao aplicar um atalho: título e valor
// (até 10 letras cada).
void oledFlash(const char* title, const char* value);

// Tela Sobre / estado (gesto de consulta S1+A1 por 2 s): 6 linhas prontas,
// mostradas por kOledAboutMs. Some antes se o menu abrir.
constexpr uint8_t kOledAboutLines = 6;
constexpr uint32_t kOledAboutMs = 5000;
struct OledAbout {
  char line[kOledAboutLines][22] = {};
};
void oledShowAbout(const OledAbout& a);

// Tela "Segure Start 2 s" (confirmação física). `what` = nullptr esconde.
void oledConfirm(const char* what, uint32_t holdLeftMs, uint32_t windowLeftMs);

// Menu (menu.h): mostra a tela pronta no lugar do estado, até oledHideMenu.
struct MenuView;
void oledShowMenu(const MenuView& v);
void oledHideMenu();

// Menor pilha livre da tarefa do display (bytes); 0 sem display.
uint16_t oledStackFree();

// ==========================================================================
// src/web_page.h
// ==========================================================================
// Página do modo configuração por Wi-Fi, compactada com gzip.
// ARQUIVO GERADO por firmware/tools/gerar_pagina.py a partir de
// firmware/web/: edite lá e gere de novo.


struct WebAsset {
  const char* path;
  const char* type;
  const uint8_t* data;
  size_t len;
};

// index.html: 13072 bytes, 3908 compactado
const uint8_t kWebAsset0[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x03, 0xb5, 0x5b, 0xcd, 0x8f, 0x1b, 0xc7, 0x95, 0xbf, 0xfb, 0xaf,
    0xa8, 0xed, 0x8b, 0x47, 0xce, 0x90, 0x1c, 0x72, 0x24, 0x59, 0x92, 0x67, 0x08, 0x8c, 0x46, 0x72, 0xec, 0x44, 0xb6, 0x06,
    0x9e, 0x89, 0x37, 0xbb, 0x17, 0xa5, 0xd8, 0x5d, 0x24, 0x4b, 0xee, 0xee, 0x6a, 0x55, 0x55, 0x53, 0x23, 0x9d, 0x72, 0xca,
    0x39, 0xd8, 0xbd, 0xe5, 0x26, 0x04, 0x48, 0x10, 0x03, 0x06, 0x02, 0x08, 0xc6, 0xde, 0xcd, 0xff, 0xc4, 0x7f, 0x49, 0x7e,
    0xaf, 0xaa, 0xbf, 0x49, 0x0e, 0x7b, 0x14, 0xaf, 0x61, 0xb1, 0xbf, 0xde, 0x7b, 0xf5, 0xea, 0xd5, 0xfb, 0xae, 0x9a, 0x93,
    0xff, 0x78, 0xf2, 0xfc, 0xfc, 0xea, 0xbf, 0x2e, 0x9e, 0xb2, 0xa5, 0x4d, 0xe2, 0xe9, 0x47, 0x27, 0x74, 0x61, 0x31, 0x4f,
    0x17, 0xa7, 0x41, 0x66, 0x07, 0x8f, 0xbf, 0x09, 0xe8, 0x9d, 0xe0, 0xd1, 0xf4, 0x23, 0xc6, 0x4e, 0x12, 0x61, 0x39, 0x0b,
    0x97, 0x5c, 0x1b, 0x61, 0x4f, 0x83, 0xdc, 0xce, 0x07, 0x0f, 0x82, 0xfa, 0x43, 0xca, 0x13, 0x71, 0x1a, 0xac, 0xa4, 0x78,
    0x9d, 0x29, 0x6d, 0x03, 0x16, 0xaa, 0xd4, 0x8a, 0x14, 0x80, 0xaf, 0x65, 0x64, 0x97, 0xa7, 0x91, 0x58, 0xc9, 0x50, 0x0c,
    0xdc, 0xc3, 0x21, 0x93, 0xa9, 0xb4, 0x92, 0xc7, 0x03, 0x13, 0xf2, 0x58, 0x9c, 0x8e, 0x1b, 0x64, 0x96, 0xd6, 0x66, 0x03,
    0xf1, 0x2a, 0x97, 0xab, 0xd3, 0xe0, 0xdc, 0x93, 0x18, 0x5c, 0x8a, 0x30, 0xd7, 0xd2, 0xbe, 0x19, 0x5c, 0xa8, 0x58, 0x86,
    0x6f, 0x1a, 0xb4, 0x35, 0x41, 0x6a, 0x31, 0xb0, 0x3a, 0x37, 0x56, 0x44, 0x03, 0xfb, 0x26, 0x13, 0x66, 0x30, 0x57, 0x9a,
    0x7d, 0x6c, 0x42, 0x2d, 0x33, 0xfb, 0xf1, 0x67, 0xac, 0xf5, 0x8d, 0x7d, 0x9c, 0xaa, 0x54, 0x7c, 0xec, 0x07, 0xb4, 0xd2,
    0xc6, 0x62, 0xfa, 0x4c, 0xac, 0x84, 0x8e, 0x85, 0x31, 0x27, 0x23, 0xff, 0x82, 0x3e, 0xc5, 0x32, 0xfd, 0x8e, 0x69, 0x11,
    0x9f, 0x06, 0x12, 0x83, 0x05, 0x6c, 0xa9, 0xc5, 0xfc, 0x34, 0x88, 0xb8, 0xe5, 0x8f, 0x0e, 0x83, 0x0e, 0x84, 0xb1, 0x6f,
    0x80, 0xbe, 0x14, 0xc2, 0x96, 0x70, 0x23, 0x61, 0xac, 0x8c, 0xd5, 0x30, 0x34, 0xc6, 0x03, 0x7b, 0x66, 0x18, 0xb1, 0x70,
    0x1a, 0x24, 0x2a, 0xca, 0x63, 0x11, 0x30, 0xa3, 0x43, 0x80, 0xf2, 0x2c, 0x1b, 0xbe, 0x04, 0xd8, 0xc9, 0xc8, 0x03, 0x41,
    0xe2, 0x23, 0x2f, 0xf2, 0x93, 0x99, 0x8a, 0xde, 0x78, 0xc9, 0x70, 0x99, 0xb2, 0x30, 0xe6, 0xc6, 0x60, 0x5d, 0xf8, 0x42,
    0xa6, 0xdc, 0x91, 0xc5, 0x97, 0x8c, 0xc9, 0x08, 0xef, 0x20, 0x71, 0x1e, 0x07, 0x25, 0xc8, 0x9c, 0xcb, 0x6b, 0x0e, 0x5e,
    0x64, 0x14, 0x89, 0x94, 0x11, 0xd3, 0x03, 0x5b, 0x01, 0x4d, 0x9f, 0x1a, 0x88, 0xf9, 0x25, 0x4f, 0x45, 0xcc, 0x59, 0x24,
    0x58, 0xac, 0x40, 0x0f, 0x40, 0x98, 0x0b, 0x9e, 0xd2, 0xf5, 0x5f, 0x15, 0x9b, 0x11, 0x3e, 0x4b, 0x45, 0xc2, 0xf8, 0x4c,
    0x0b, 0xc6, 0x35, 0x2d, 0x87, 0x32, 0x43, 0x76, 0xc1, 0x35, 0x67, 0xf4, 0x3d, 0xfc, 0x2e, 0xcf, 0x0e, 0xe9, 0x2b, 0x67,
    0x9f, 0x7c, 0x42, 0x4b, 0xf6, 0x68, 0x34, 0x1a, 0x3f, 0x9c, 0x0c, 0xc7, 0xf7, 0x1f, 0x0c, 0xef, 0x0e, 0xc7, 0x9f, 0x7c,
    0xc2, 0x52, 0x05, 0x8d, 0x58, 0x89, 0x05, 0x8f, 0xb0, 0x18, 0x07, 0xe7, 0x4b, 0xad, 0x12, 0x71, 0xc8, 0x2e, 0xf9, 0x9c,
    0x6b, 0xf9, 0xf3, 0x1f, 0xff, 0x76, 0x67, 0x78, 0x32, 0xca, 0x8a, 0x39, 0xd0, 0x6c, 0x85, 0xf6, 0x0f, 0xf4, 0x38, 0xae,
    0x97, 0x84, 0x3d, 0xbd, 0xbc, 0x38, 0x9e, 0x0c, 0x2e, 0x8f, 0x21, 0x93, 0x71, 0x05, 0x91, 0x95, 0x13, 0x35, 0xf9, 0x0c,
    0x82, 0x33, 0x19, 0xaf, 0x67, 0x49, 0xb3, 0x08, 0xa6, 0xdf, 0xe0, 0x17, 0x02, 0xc5, 0x87, 0x29, 0x84, 0x6f, 0xb5, 0x4a,
    0x17, 0x4e, 0x50, 0xfe, 0x2b, 0xc6, 0xc7, 0x47, 0xf7, 0x76, 0xca, 0x7e, 0xfa, 0x3f, 0x36, 0x97, 0x3a, 0x79, 0xcd, 0x31,
    0x53, 0x4f, 0x8a, 0x00, 0x31, 0xbe, 0xe1, 0xaa, 0x04, 0x75, 0x74, 0x00, 0x58, 0x7f, 0xcf, 0x84, 0x9e, 0xcb, 0x78, 0xc0,
    0x6d, 0x4e, 0x22, 0x2d, 0x40, 0xaa, 0x29, 0x55, 0x0b, 0x03, 0xdd, 0x11, 0xd7, 0xa0, 0x53, 0x32, 0x0c, 0xbd, 0x80, 0x40,
    0x02, 0xa6, 0x15, 0xd4, 0x1e, 0x8a, 0x03, 0x7c, 0x13, 0x54, 0xbc, 0x13, 0x74, 0x68, 0x79, 0x0a, 0x88, 0xe9, 0x79, 0x75,
    0xef, 0x58, 0xa8, 0x09, 0xe7, 0xb1, 0xa3, 0x0c, 0xbb, 0xc1, 0x72, 0x9a, 0x8a, 0x72, 0xf9, 0x0c, 0x26, 0xf2, 0xb8, 0x10,
    0xec, 0xa8, 0x94, 0xac, 0x7f, 0x34, 0x20, 0x28, 0x95, 0xe7, 0x3f, 0x1c, 0x18, 0x91, 0x2e, 0x79, 0x85, 0x1e, 0x72, 0x60,
    0xab, 0xa0, 0x5e, 0x84, 0x49, 0xc5, 0x95, 0x03, 0xbc, 0x0a, 0xa6, 0x97, 0x74, 0x2d, 0x15, 0x05, 0xb4, 0x27, 0x9d, 0xb9,
    0x3a, 0xb8, 0x41, 0xc6, 0x23, 0xdd, 0x98, 0x30, 0x5f, 0x49, 0xa3, 0x36, 0x54, 0xd1, 0x81, 0x5e, 0x78, 0xc8, 0xe9, 0x99,
    0xd7, 0x3c, 0xa8, 0x38, 0x68, 0xe7, 0x86, 0x33, 0xce, 0xdc, 0x77, 0x46, 0xa4, 0x48, 0x1d, 0xff, 0x10, 0x97, 0xea, 0xf0,
    0x87, 0x21, 0xbb, 0xd2, 0xea, 0x55, 0x2e, 0x18, 0x94, 0x99, 0xe5, 0x09, 0x20, 0x73, 0x82, 0x83, 0x1a, 0xc6, 0x72, 0x26,
    0x34, 0xd7, 0x40, 0x86, 0x14, 0xe7, 0x72, 0x91, 0x6b, 0xbe, 0xfe, 0x3b, 0xb0, 0x87, 0xed, 0x45, 0x29, 0xd8, 0x4a, 0x95,
    0xe5, 0x41, 0x9b, 0x9d, 0xaf, 0xe9, 0xd5, 0xf4, 0x89, 0x60, 0x0f, 0x40, 0xe3, 0xfe, 0x31, 0x83, 0x44, 0x78, 0x68, 0x85,
    0x16, 0xe6, 0x10, 0xfc, 0xc0, 0x14, 0x42, 0x78, 0x1c, 0x35, 0x64, 0xdf, 0x42, 0xd2, 0xcc, 0x0d, 0x6a, 0xa5, 0x26, 0x71,
    0x64, 0x7a, 0xfd, 0xfe, 0x5a, 0x82, 0x97, 0x95, 0x78, 0xcb, 0x88, 0x37, 0xc0, 0x11, 0x27, 0x29, 0x16, 0x5b, 0x30, 0x18,
    0x3b, 0x90, 0x9e, 0x57, 0x93, 0xc1, 0x4c, 0xe7, 0xeb, 0x77, 0x33, 0x2d, 0x43, 0x4c, 0x14, 0xb6, 0x5c, 0x4d, 0xb7, 0xc5,
    0x28, 0x3c, 0x58, 0xe2, 0x84, 0x4a, 0x37, 0x9d, 0xa5, 0x82, 0xe3, 0x59, 0xf2, 0x6a, 0xa5, 0x00, 0x2c, 0xd3, 0x2c, 0xb7,
    0xf5, 0x12, 0x04, 0x85, 0x9b, 0xc9, 0x00, 0xfd, 0x5a, 0xe9, 0x28, 0x60, 0x89, 0x4c, 0x63, 0x91, 0x2e, 0xe0, 0x85, 0x83,
    0x07, 0x78, 0xe2, 0xd7, 0xe5, 0xd3, 0xfd, 0xe3, 0x80, 0xf1, 0xdc, 0xaa, 0x50, 0x25, 0x59, 0x2c, 0x2c, 0x90, 0x52, 0xf1,
    0x7a, 0x50, 0x23, 0xc2, 0x56, 0xf9, 0x20, 0xe6, 0x33, 0xf2, 0x72, 0x5f, 0xab, 0x55, 0xc1, 0x69, 0x29, 0xb8, 0x81, 0x56,
    0x36, 0x8f, 0x15, 0x49, 0x73, 0xc5, 0x9d, 0x76, 0x34, 0xb9, 0x9a, 0xe5, 0xd6, 0x42, 0xd9, 0x3c, 0x2f, 0x30, 0xd4, 0x44,
    0xda, 0x6a, 0x0a, 0x33, 0xc8, 0x5a, 0x81, 0x58, 0x98, 0x63, 0xcd, 0xb5, 0x54, 0xf5, 0x52, 0xc0, 0x28, 0x21, 0xf8, 0x82,
    0xd8, 0x95, 0x7b, 0xf0, 0x83, 0x9e, 0x8c, 0x3c, 0xc1, 0x4a, 0x44, 0x23, 0x12, 0x4d, 0x47, 0x05, 0x13, 0xb3, 0xe8, 0x08,
    0x6b, 0xab, 0xc1, 0xd5, 0x86, 0x0a, 0xc3, 0xf5, 0x46, 0xd1, 0xb5, 0x91, 0xfd, 0x66, 0xb1, 0x82, 0x4b, 0x0c, 0xa6, 0x8f,
    0x95, 0x5d, 0xff, 0x88, 0xb0, 0x82, 0xe9, 0xd0, 0x8b, 0x96, 0x59, 0x98, 0xd5, 0xa2, 0x74, 0x02, 0x96, 0xc6, 0xaf, 0x8d,
    0xad, 0x7a, 0x41, 0xe1, 0xf2, 0xb1, 0xba, 0x3e, 0x0d, 0x06, 0x93, 0x09, 0x1b, 0xdc, 0x7f, 0xc0, 0x26, 0x93, 0x23, 0x36,
    0xbe, 0x77, 0xbf, 0x64, 0x58, 0x26, 0x8b, 0xf6, 0x2a, 0x14, 0xe3, 0x6d, 0x2c, 0x01, 0x24, 0xaa, 0x84, 0x8f, 0x22, 0xab,
    0x45, 0xd3, 0x57, 0x94, 0x4a, 0x23, 0x16, 0x02, 0xb2, 0x6e, 0x2e, 0x50, 0x2c, 0x0b, 0xd7, 0x59, 0x9a, 0x6a, 0xa2, 0xe0,
    0x13, 0x29, 0xc2, 0x0b, 0xac, 0xc8, 0xb4, 0x76, 0x9f, 0x4d, 0xf7, 0xca, 0x33, 0x72, 0x33, 0xe4, 0xa0, 0xca, 0xbb, 0xca,
    0xf7, 0x81, 0xde, 0x7e, 0xe2, 0x14, 0x76, 0x76, 0xd1, 0x36, 0x5c, 0x12, 0x87, 0xca, 0x19, 0x11, 0x1e, 0xbc, 0x61, 0x2b,
    0xf6, 0x52, 0x2d, 0x14, 0x3b, 0x88, 0x44, 0xa6, 0xa4, 0x61, 0x91, 0x82, 0xbb, 0x48, 0x30, 0x38, 0xd2, 0x0d, 0xd8, 0xe3,
    0x21, 0x59, 0x20, 0x08, 0x43, 0x37, 0x05, 0x7d, 0xbb, 0x7c, 0x7e, 0xfe, 0xe4, 0xce, 0x16, 0x96, 0x6a, 0xaf, 0xb8, 0xdb,
    0x0d, 0xd0, 0x02, 0x7a, 0x2f, 0xf0, 0x35, 0x07, 0xd5, 0x55, 0x87, 0x83, 0xa6, 0x3d, 0xbb, 0x18, 0x9a, 0xad, 0xdf, 0x51,
    0x28, 0x66, 0x66, 0xfd, 0xbe, 0x76, 0x3a, 0x8f, 0x00, 0x5e, 0xc5, 0x13, 0x03, 0x4f, 0x41, 0x11, 0x42, 0xbe, 0x05, 0x34,
    0xc5, 0xdb, 0xdf, 0x5d, 0x3e, 0x1e, 0xfe, 0x12, 0xca, 0x67, 0x05, 0xb4, 0x67, 0x7a, 0x85, 0x5f, 0x24, 0x4d, 0x50, 0x8f,
    0x96, 0xde, 0x45, 0xd5, 0xaa, 0x7b, 0xb0, 0x7a, 0x55, 0x22, 0xb9, 0x9a, 0x9e, 0x44, 0xb6, 0x22, 0x13, 0xcb, 0x85, 0x5b,
    0xcb, 0x67, 0xee, 0xca, 0x96, 0xeb, 0x77, 0x27, 0xa3, 0xc8, 0x02, 0x24, 0x72, 0x8a, 0x5b, 0x7e, 0xfe, 0xf9, 0x8f, 0xff,
    0x8b, 0xf7, 0x11, 0x04, 0x4a, 0x04, 0x76, 0x93, 0xb3, 0x22, 0xc9, 0x88, 0xab, 0x04, 0xaa, 0x81, 0x79, 0x43, 0x74, 0x20,
    0x1a, 0x2e, 0x65, 0xd6, 0xa2, 0xea, 0xa1, 0xfa, 0xd2, 0x5c, 0xa9, 0xd8, 0x85, 0xb5, 0x67, 0x42, 0x12, 0x45, 0xe3, 0x3c,
    0xbf, 0x11, 0x0b, 0x78, 0x0e, 0xd5, 0x22, 0x5b, 0x02, 0xf6, 0x25, 0x1c, 0xf3, 0x10, 0x53, 0xfb, 0x12, 0x89, 0xa4, 0x5e,
    0xf1, 0x58, 0x11, 0xab, 0x31, 0x42, 0x86, 0x62, 0xd9, 0xbd, 0x23, 0x36, 0x62, 0xd9, 0xc3, 0x87, 0xf8, 0x4d, 0xd6, 0xef,
    0xae, 0x87, 0xec, 0xe0, 0xa7, 0x1f, 0xcd, 0x9d, 0xb6, 0x64, 0x1c, 0x72, 0xdf, 0xa1, 0x10, 0x86, 0x31, 0xe3, 0xaf, 0x44,
    0x0a, 0xd6, 0xe9, 0x1e, 0xc1, 0x6a, 0xa5, 0x45, 0x8b, 0xa0, 0x07, 0xe9, 0x4b, 0x30, 0x93, 0xf1, 0x92, 0xe6, 0xea, 0x49,
    0xba, 0x27, 0x4f, 0x93, 0x1d, 0xf8, 0x39, 0x8c, 0x98, 0x25, 0x75, 0x1b, 0xb1, 0xff, 0x94, 0x83, 0xcf, 0x65, 0x9b, 0xf7,
    0x12, 0xb9, 0xef, 0x60, 0x5a, 0xbc, 0x84, 0xec, 0xa1, 0x08, 0xc0, 0xb9, 0xc8, 0x63, 0xa3, 0x0c, 0x43, 0x3a, 0x6e, 0x71,
    0xa9, 0xbf, 0xb4, 0x06, 0x68, 0x22, 0xf4, 0x1f, 0x04, 0x45, 0x45, 0x30, 0x5d, 0xff, 0x25, 0xb6, 0x32, 0x21, 0x13, 0x97,
    0xe9, 0xfa, 0x87, 0x50, 0xaa, 0x0e, 0x61, 0x07, 0xd4, 0x97, 0xe6, 0x82, 0xdc, 0x42, 0x48, 0x16, 0xf4, 0x15, 0x97, 0x24,
    0x27, 0xee, 0xb2, 0x0b, 0xc5, 0xdc, 0x07, 0x4a, 0x15, 0xe6, 0x30, 0x93, 0xe5, 0x96, 0xe5, 0xad, 0x31, 0x7b, 0x8f, 0x95,
    0x91, 0xcf, 0xfc, 0xf5, 0xc5, 0x97, 0xcf, 0x49, 0x2c, 0x95, 0x37, 0xe8, 0x8a, 0xc6, 0x83, 0xed, 0x21, 0x3a, 0x7d, 0x9c,
    0xcb, 0x38, 0x6a, 0xe1, 0xcd, 0xe8, 0xcd, 0x7e, 0xc4, 0xa7, 0xcf, 0x3e, 0x67, 0x66, 0xc9, 0x27, 0xf7, 0xee, 0xb7, 0xb0,
    0x45, 0x3c, 0xdf, 0x81, 0x8b, 0x87, 0xbd, 0x6e, 0x91, 0x9c, 0x88, 0x77, 0x8b, 0x67, 0xb0, 0x10, 0xbb, 0xfe, 0x3e, 0x0d,
    0x25, 0x79, 0x5b, 0x58, 0x8a, 0x8a, 0x91, 0x8c, 0x2c, 0xc8, 0x05, 0xc3, 0xb1, 0x39, 0x3f, 0x68, 0x28, 0xc7, 0x49, 0x44,
    0x24, 0x31, 0x73, 0xaa, 0x01, 0xc8, 0x5d, 0xba, 0x8f, 0x5f, 0x7c, 0xf9, 0xe4, 0x90, 0x7c, 0xa0, 0x62, 0x0d, 0xe1, 0x68,
    0xe7, 0x20, 0x90, 0x7c, 0xe4, 0xa4, 0x2e, 0xba, 0x95, 0x02, 0x45, 0xa8, 0x06, 0x65, 0x6c, 0x1a, 0xb3, 0x34, 0x79, 0x92,
    0x70, 0xfd, 0xa6, 0x99, 0x2e, 0x3b, 0x34, 0x8a, 0x7b, 0x67, 0x14, 0x8d, 0x30, 0xa4, 0x80, 0xf4, 0x33, 0x89, 0x00, 0xe2,
    0x1d, 0x05, 0xc2, 0x22, 0x18, 0x82, 0xa3, 0xf5, 0xa8, 0x0d, 0x62, 0x3b, 0x26, 0x5b, 0x60, 0xfb, 0xf9, 0x7e, 0x95, 0x4b,
    0xaf, 0xe6, 0x05, 0xc5, 0x34, 0x4f, 0x0a, 0x8a, 0x28, 0x60, 0x23, 0x64, 0x70, 0x09, 0x52, 0xab, 0x50, 0x2b, 0xf3, 0x5a,
    0xda, 0x70, 0xc9, 0x16, 0xdc, 0x58, 0xc5, 0x54, 0x0e, 0xdb, 0xd3, 0x48, 0xb9, 0x78, 0xcc, 0xe6, 0x5a, 0xe5, 0xd7, 0xad,
    0x14, 0x94, 0xaa, 0x4e, 0x3e, 0x43, 0x06, 0x59, 0x7a, 0x68, 0x0a, 0xeb, 0xcd, 0xb0, 0x4c, 0x00, 0xae, 0xfc, 0x3b, 0xb1,
    0x1a, 0xff, 0x96, 0x15, 0x67, 0x2e, 0x67, 0xf2, 0x09, 0x07, 0xcd, 0xc8, 0x2e, 0xe9, 0xab, 0xd3, 0xb8, 0xf2, 0xa1, 0x1d,
    0xa4, 0x55, 0x2d, 0x95, 0x0d, 0x80, 0x72, 0x46, 0x54, 0x28, 0xf9, 0x3b, 0x0f, 0x32, 0xa2, 0x31, 0x47, 0xb6, 0xac, 0xf8,
    0x6b, 0x8e, 0xa8, 0x12, 0xad, 0x72, 0x99, 0x52, 0xe6, 0x80, 0x2c, 0x2b, 0xd4, 0x52, 0x9b, 0xdc, 0xdc, 0x9a, 0x52, 0x9e,
    0x96, 0x79, 0x20, 0x21, 0xbf, 0xa5, 0x0c, 0xbd, 0x4c, 0x4f, 0xfd, 0xfb, 0x1e, 0x29, 0xa1, 0xc7, 0x9a, 0xfe, 0xb7, 0x4b,
    0xef, 0xeb, 0xf1, 0xab, 0x84, 0xb0, 0xa9, 0x34, 0xa3, 0x8e, 0xd6, 0x9c, 0x2c, 0x8f, 0x6b, 0xa9, 0x20, 0xd1, 0xb5, 0x14,
    0xc3, 0x51, 0xcb, 0x9c, 0x95, 0xf7, 0x94, 0x8f, 0x7b, 0x6f, 0x86, 0x10, 0x7a, 0xbc, 0xcf, 0x14, 0x2a, 0x12, 0x5e, 0x3f,
    0xbe, 0x5d, 0x7f, 0x4f, 0x21, 0x3e, 0xa2, 0xbc, 0x64, 0x2e, 0xa1, 0x29, 0x20, 0x56, 0xe8, 0x87, 0xa1, 0x32, 0x20, 0x44,
    0xce, 0xc3, 0x93, 0x21, 0xbb, 0x44, 0x68, 0x12, 0xcc, 0x2a, 0xb2, 0x09, 0xfc, 0x3f, 0x2b, 0x73, 0x46, 0xc4, 0x1e, 0x14,
    0xd5, 0xdf, 0x60, 0xce, 0x86, 0x7b, 0x43, 0x60, 0x45, 0x32, 0xb3, 0xbd, 0x6a, 0x41, 0xd0, 0x71, 0x72, 0x6f, 0x88, 0xb4,
    0xe2, 0xe8, 0xd6, 0x62, 0xd5, 0x0a, 0x2f, 0x2a, 0x39, 0x40, 0x13, 0xe8, 0x19, 0x46, 0x5d, 0x51, 0xdc, 0x2a, 0xe0, 0x3a,
    0xcf, 0x6e, 0x8c, 0xdc, 0x2f, 0xd7, 0xf6, 0x7e, 0xca, 0xa7, 0x00, 0x34, 0x47, 0x97, 0xbf, 0x95, 0xa5, 0x61, 0x43, 0x67,
    0x1a, 0x4b, 0x56, 0xc3, 0x5d, 0x91, 0xaa, 0x92, 0xf7, 0x79, 0x8f, 0x49, 0x90, 0x9c, 0xeb, 0x4f, 0xcd, 0x85, 0x23, 0x5d,
    0x15, 0xd7, 0x16, 0xb9, 0x17, 0xef, 0x0c, 0x34, 0xa0, 0xf7, 0x8e, 0xb9, 0xd7, 0x60, 0x95, 0x12, 0x6c, 0x28, 0xb9, 0x4a,
    0xe3, 0x37, 0xcc, 0xc0, 0x2b, 0xc5, 0x48, 0x7a, 0xc3, 0xef, 0xa8, 0x73, 0x12, 0x1b, 0xe1, 0x34, 0xbb, 0xa0, 0xb2, 0xcd,
    0x63, 0x14, 0xcb, 0xd0, 0x34, 0x90, 0xc6, 0x8a, 0x84, 0x2a, 0x93, 0x5c, 0x0f, 0x9a, 0x53, 0xbc, 0xe5, 0xca, 0x78, 0x0a,
    0x57, 0x35, 0x81, 0xe9, 0xb9, 0x7b, 0xd3, 0x2d, 0x81, 0xba, 0x23, 0xbb, 0x72, 0xb2, 0xf7, 0xc8, 0x70, 0x0d, 0x72, 0x41,
    0xa3, 0x4a, 0x43, 0x46, 0x1b, 0x35, 0xbc, 0x07, 0x91, 0x69, 0x0e, 0x7f, 0xe6, 0xde, 0x30, 0x0a, 0xcb, 0xe5, 0x12, 0x6c,
    0xf2, 0xd2, 0x76, 0x72, 0xb5, 0x9e, 0x34, 0xd9, 0xe9, 0xad, 0x28, 0x75, 0x8c, 0xda, 0x48, 0x92, 0xab, 0xd2, 0xd8, 0xc7,
    0x91, 0x6e, 0x07, 0xa3, 0x6c, 0x35, 0x50, 0x4d, 0x1a, 0xa3, 0x9e, 0xb0, 0xa2, 0x91, 0x3f, 0x77, 0x7a, 0x45, 0x05, 0x05,
    0xea, 0xb5, 0x34, 0x3a, 0x06, 0xed, 0xe2, 0x84, 0x46, 0x4a, 0xb9, 0x1a, 0x18, 0x1e, 0xaf, 0xea, 0x19, 0x20, 0x98, 0x84,
    0x9b, 0x1d, 0x36, 0xc0, 0x5d, 0x3a, 0xb0, 0xa9, 0x6b, 0xa3, 0x39, 0x94, 0xaa, 0x16, 0x69, 0x26, 0xe8, 0x30, 0x83, 0x82,
    0x10, 0x32, 0x8d, 0xa8, 0x95, 0xa2, 0xbb, 0x3a, 0xaf, 0xc3, 0x27, 0x05, 0x51, 0x44, 0xa3, 0x22, 0x94, 0x16, 0x14, 0x9b,
    0x4a, 0x60, 0x10, 0xa2, 0x43, 0xdf, 0x02, 0xf0, 0xb0, 0x24, 0x35, 0x7a, 0xd5, 0x5c, 0x1e, 0x4f, 0xf9, 0xe6, 0x91, 0xb8,
    0x75, 0x55, 0xed, 0x85, 0xeb, 0x6e, 0x31, 0xf7, 0x74, 0xf3, 0x70, 0x05, 0xc2, 0x87, 0x8e, 0xa7, 0xb4, 0x84, 0x66, 0xf8,
    0x54, 0xeb, 0xb9, 0xbf, 0x77, 0x6b, 0x00, 0x00, 0x78, 0x53, 0xa9, 0x05, 0x9e, 0x7e, 0x24, 0x5f, 0x7f, 0x13, 0x0f, 0x4d,
    0x22, 0x0d, 0x10, 0x00, 0xa9, 0xcc, 0xd5, 0x53, 0xd0, 0x84, 0x1c, 0x8a, 0x76, 0x54, 0x9b, 0x98, 0x3a, 0x42, 0x91, 0x07,
    0x45, 0xe2, 0xf1, 0xc9, 0xc8, 0x03, 0xdd, 0x88, 0x39, 0x6e, 0x60, 0x8e, 0x91, 0xe6, 0x49, 0x0a, 0x45, 0x0f, 0x8f, 0x7e,
    0xfa, 0x27, 0x3b, 0x58, 0x2a, 0xbd, 0x7e, 0x07, 0x83, 0xb8, 0xd3, 0x8b, 0xd0, 0xa4, 0x41, 0x68, 0x52, 0x12, 0x1a, 0x3f,
    0x00, 0xa5, 0x5e, 0xe8, 0xc7, 0x0d, 0xf4, 0xe3, 0x12, 0x7d, 0xf2, 0x69, 0x5f, 0xf4, 0xbb, 0x0d, 0xf4, 0xbb, 0xd4, 0x08,
    0x86, 0xe7, 0x5b, 0x82, 0xc2, 0xcf, 0x7f, 0xfa, 0x33, 0xfe, 0xfd, 0x4f, 0x2f, 0x1a, 0xf7, 0x1a, 0x34, 0xee, 0x6d, 0xd2,
    0x40, 0x02, 0xb6, 0xa8, 0xa4, 0xd3, 0x8b, 0xe0, 0xfd, 0x06, 0xc1, 0xfb, 0x37, 0x10, 0xec, 0x2f, 0xa5, 0x4f, 0x1b, 0x14,
    0x3f, 0xbd, 0x81, 0xe2, 0x4e, 0xc1, 0xf5, 0xd6, 0xe6, 0x96, 0x3b, 0x40, 0x8e, 0xd2, 0x68, 0xc5, 0x39, 0xb7, 0x57, 0x3a,
    0x60, 0x17, 0x5d, 0x66, 0xea, 0x3a, 0xe8, 0xb6, 0x3c, 0x3c, 0xd4, 0xd4, 0x39, 0x5b, 0x76, 0xe0, 0x92, 0x65, 0xab, 0x74,
    0x2a, 0x9c, 0x3e, 0x95, 0x4d, 0x8c, 0xe6, 0xc8, 0xed, 0xec, 0xdd, 0x7b, 0x59, 0xca, 0x51, 0x06, 0xc5, 0x78, 0xad, 0xb4,
    0xa5, 0xeb, 0x9e, 0xf0, 0xf2, 0xaa, 0x39, 0xa0, 0xab, 0xef, 0x5d, 0xc7, 0xa2, 0x4a, 0xd3, 0x9d, 0xe3, 0x4a, 0xf2, 0x88,
    0x12, 0x7c, 0xaa, 0x20, 0x53, 0xdf, 0xb3, 0x34, 0x04, 0xea, 0x32, 0x6a, 0xfe, 0x2a, 0x97, 0x43, 0xf6, 0xb5, 0x4b, 0xe3,
    0x5d, 0x13, 0xeb, 0x91, 0xab, 0xc6, 0x51, 0x7a, 0x5e, 0x8e, 0xd9, 0xaf, 0xd8, 0xe5, 0x04, 0x3f, 0x67, 0x63, 0x07, 0x3a,
    0x61, 0x66, 0xb8, 0x99, 0x3b, 0x38, 0x6e, 0xc3, 0x25, 0x5f, 0x89, 0x3d, 0x4d, 0x62, 0x02, 0x3c, 0x77, 0x70, 0x05, 0xbb,
    0xae, 0x83, 0xe2, 0x30, 0x1f, 0xb1, 0xe2, 0x86, 0x3d, 0x7b, 0x7e, 0xfe, 0x5b, 0x5f, 0x44, 0x78, 0x6e, 0x18, 0x62, 0xcb,
    0xfa, 0x1d, 0x9b, 0x0b, 0x7c, 0x8e, 0xf8, 0x67, 0x7e, 0x8b, 0xa2, 0x04, 0x76, 0xdd, 0x1c, 0x4c, 0xc6, 0xc9, 0x4a, 0x6f,
    0xe1, 0xcd, 0x31, 0x32, 0xe8, 0x04, 0x96, 0x16, 0x77, 0x3e, 0x4a, 0xf5, 0xaf, 0x51, 0x30, 0x50, 0x1a, 0xba, 0x26, 0xca,
    0x13, 0x31, 0x53, 0x79, 0x1a, 0x8a, 0xc3, 0x32, 0xff, 0x3b, 0xf4, 0x35, 0xba, 0x28, 0x7c, 0xfa, 0x46, 0x85, 0x72, 0x43,
    0x94, 0xd8, 0xe1, 0x4d, 0xa3, 0x62, 0x88, 0x7a, 0x30, 0x57, 0xdb, 0x1e, 0xb2, 0x23, 0x88, 0x60, 0x7c, 0x84, 0xff, 0xee,
    0x6c, 0x7a, 0xd2, 0x56, 0x03, 0xb9, 0xa4, 0xf0, 0x82, 0xb6, 0x25, 0xbc, 0xee, 0xa2, 0xe8, 0x99, 0x09, 0xed, 0x9a, 0xc8,
    0xce, 0x85, 0x26, 0xfc, 0x1a, 0x0e, 0x91, 0x88, 0x05, 0x0c, 0xd9, 0x5f, 0x06, 0xa7, 0x76, 0x0f, 0xb7, 0x8e, 0x06, 0xd4,
    0xc8, 0x63, 0x20, 0xb7, 0x08, 0xdb, 0xfc, 0x76, 0x0d, 0xa8, 0x87, 0x09, 0x55, 0xcc, 0xb8, 0x05, 0x81, 0xb3, 0xde, 0x6b,
    0x4e, 0x15, 0xa0, 0x0f, 0xe9, 0xb8, 0xd3, 0x54, 0xb4, 0x71, 0x36, 0xf9, 0xe9, 0x7b, 0x16, 0xfb, 0x0e, 0x12, 0x3b, 0x08,
    0x69, 0x23, 0x8c, 0xe9, 0x7c, 0xfd, 0x43, 0xb4, 0xcb, 0xcc, 0x76, 0x8a, 0x38, 0xe6, 0x6f, 0x54, 0x6e, 0xbf, 0x90, 0x11,
    0xc5, 0xab, 0x48, 0x24, 0x2c, 0x6a, 0x24, 0xf4, 0xa8, 0x77, 0x51, 0xe6, 0x6e, 0x15, 0x71, 0x23, 0x5c, 0x79, 0x12, 0x2f,
    0x96, 0x44, 0xa3, 0x05, 0xb4, 0x25, 0x60, 0x4d, 0x2f, 0x2e, 0x8f, 0xd9, 0x88, 0x3d, 0x41, 0x24, 0x0c, 0xed, 0x97, 0x24,
    0x99, 0xed, 0x1e, 0x70, 0x4b, 0xc4, 0x9a, 0x9e, 0xa5, 0x91, 0x56, 0x32, 0x02, 0xfa, 0x33, 0x99, 0xe6, 0xd7, 0x3b, 0x5c,
    0xe7, 0x86, 0xab, 0xbb, 0x61, 0xad, 0x3a, 0xb2, 0x30, 0xf9, 0xcc, 0xca, 0x0c, 0xaa, 0x7d, 0x85, 0x5f, 0x9a, 0xfc, 0xef,
    0x0b, 0x0e, 0x6f, 0x9e, 0xff, 0xb5, 0x5b, 0xe1, 0x17, 0x15, 0xf6, 0x5e, 0x19, 0xfc, 0x1a, 0xe9, 0x63, 0xc6, 0xa3, 0x5b,
    0xcc, 0x1c, 0xaa, 0x84, 0x12, 0xc1, 0x58, 0x19, 0x7e, 0xf7, 0x0b, 0x4c, 0xfb, 0x06, 0x15, 0x2d, 0xe6, 0x52, 0xec, 0x9f,
    0xa8, 0xbd, 0x0a, 0xea, 0xe1, 0xcf, 0x4b, 0xf0, 0xa9, 0x97, 0x18, 0x2b, 0xf1, 0xd9, 0xc1, 0x5d, 0x18, 0x92, 0x45, 0xf6,
    0xc5, 0x43, 0x61, 0x6e, 0xab, 0x9b, 0xce, 0x07, 0x72, 0x57, 0xcc, 0x9d, 0x97, 0xb7, 0xae, 0x3d, 0x0e, 0x37, 0xb3, 0xc7,
    0xee, 0xe1, 0x39, 0xa3, 0x17, 0x35, 0x7e, 0x31, 0x0d, 0xcd, 0xd3, 0x85, 0xe8, 0x58, 0xfe, 0xe4, 0xde, 0xbd, 0xe0, 0x43,
    0x94, 0xc5, 0x57, 0x15, 0x55, 0x2d, 0xe1, 0xb9, 0x62, 0x3c, 0x5b, 0xbf, 0x37, 0x08, 0x7c, 0x32, 0x25, 0x27, 0x75, 0x0a,
    0x63, 0x85, 0xb7, 0xbc, 0xd3, 0x87, 0x59, 0x4f, 0xef, 0x05, 0x30, 0x6f, 0x76, 0x54, 0x93, 0x7f, 0xc3, 0x37, 0x6d, 0xb5,
    0xfd, 0x2b, 0xd7, 0xaf, 0xb9, 0x2a, 0x76, 0xcf, 0x69, 0x67, 0x60, 0x9f, 0xc2, 0x3b, 0x7e, 0x3d, 0x72, 0x0f, 0x6d, 0x6f,
    0x1c, 0x47, 0xf8, 0xe5, 0xf4, 0xfd, 0xa6, 0x44, 0x74, 0x29, 0x0d, 0x72, 0x0e, 0x49, 0x0d, 0xed, 0x2f, 0x70, 0x4b, 0xe5,
    0x5d, 0xe8, 0x4a, 0x6c, 0xb7, 0x8f, 0x89, 0x44, 0xfc, 0x97, 0xf7, 0x1c, 0xa9, 0x4a, 0xc4, 0xef, 0xcc, 0x8c, 0x72, 0xf0,
    0x44, 0xb0, 0xd4, 0xb7, 0x0f, 0x0f, 0x50, 0x5a, 0xfe, 0x83, 0x8d, 0x1f, 0xc2, 0x51, 0x93, 0x1a, 0x7e, 0x06, 0x56, 0xdf,
    0xa2, 0xd6, 0x3f, 0x2d, 0xb7, 0x4e, 0xf7, 0xa9, 0x05, 0x11, 0x45, 0xdc, 0x9a, 0x95, 0xfa, 0x40, 0x25, 0x7c, 0x6b, 0xb7,
    0x73, 0xfc, 0xb0, 0xbb, 0xdb, 0xa9, 0xe6, 0xf3, 0x60, 0x5b, 0xfd, 0xff, 0x6f, 0x7a, 0x05, 0x23, 0x92, 0x17, 0x90, 0x9c,
    0xdc, 0xef, 0x0f, 0x00, 0xf9, 0x8d, 0x03, 0x9c, 0x5e, 0x22, 0x96, 0xa0, 0x92, 0xc0, 0x3d, 0x3b, 0xa8, 0x36, 0x9a, 0x7c,
    0xfb, 0x1e, 0x6b, 0x41, 0xe7, 0x31, 0x68, 0x85, 0xf3, 0x99, 0xd4, 0x3b, 0xdd, 0x42, 0xb7, 0x2b, 0xbc, 0xa3, 0x89, 0x55,
    0x86, 0xd5, 0x72, 0xc3, 0xbb, 0xc8, 0x14, 0x8e, 0x5c, 0xff, 0xd6, 0xa5, 0x48, 0x65, 0x3c, 0xfb, 0x82, 0xc7, 0x31, 0xf5,
    0x33, 0xd7, 0xef, 0xb1, 0xfe, 0x21, 0x1d, 0x00, 0x71, 0xeb, 0x45, 0x8b, 0x25, 0x58, 0xd7, 0x75, 0x41, 0xb1, 0x28, 0x1c,
    0x16, 0xbb, 0x74, 0xc2, 0xb5, 0xf0, 0x65, 0x28, 0x3b, 0x79, 0x56, 0xdd, 0xa0, 0xab, 0x3b, 0x74, 0x1d, 0xe5, 0xf0, 0x47,
    0x2b, 0xca, 0x22, 0xb4, 0xae, 0xc6, 0x6b, 0x83, 0x12, 0x91, 0xb4, 0xd4, 0x48, 0x6c, 0x6e, 0x8c, 0x7a, 0xe8, 0x8d, 0x7d,
    0xd1, 0x92, 0x58, 0xa5, 0xad, 0xad, 0x36, 0xdf, 0x6d, 0x0b, 0x71, 0x52, 0xb1, 0x62, 0x20, 0xaf, 0xba, 0x07, 0x63, 0xca,
    0xac, 0xc6, 0x85, 0xca, 0x6e, 0xd1, 0xd0, 0x8e, 0x7e, 0xee, 0xd6, 0xcd, 0xf1, 0xad, 0x75, 0xf3, 0xf6, 0x35, 0x09, 0x15,
    0xeb, 0xae, 0xf1, 0xb2, 0x47, 0x2b, 0x4b, 0xb8, 0xe9, 0x99, 0xbf, 0xd9, 0xa9, 0x70, 0xdb, 0x64, 0x44, 0x1e, 0xf1, 0xcc,
    0x35, 0x41, 0x7e, 0x83, 0xbb, 0x41, 0xa3, 0x07, 0xb2, 0xa3, 0x7c, 0x27, 0x84, 0x17, 0xbe, 0x6d, 0xd2, 0xbf, 0x8d, 0x40,
    0xfb, 0xbc, 0x3b, 0xe8, 0x19, 0x15, 0x46, 0x1f, 0xde, 0x91, 0x88, 0xe0, 0x6d, 0x60, 0x15, 0x55, 0xeb, 0x81, 0x19, 0x0e,
    0xb5, 0xc6, 0xb2, 0xec, 0x99, 0x85, 0xc7, 0xbb, 0xb9, 0xfd, 0x30, 0x7d, 0x32, 0xd8, 0x99, 0xc7, 0xec, 0xee, 0x38, 0x44,
    0x2e, 0x97, 0xe3, 0xf1, 0xfa, 0xfd, 0x82, 0x1c, 0xb3, 0x30, 0xaf, 0x72, 0xa1, 0x69, 0x51, 0x6e, 0xd7, 0x6f, 0x88, 0x26,
    0x2d, 0x32, 0xd4, 0x5c, 0x91, 0x56, 0xfd, 0x7f, 0x95, 0xbf, 0xaf, 0x72, 0x8e, 0x7a, 0xec, 0x05, 0x8d, 0xe2, 0xba, 0xa5,
    0xfb, 0x54, 0xce, 0xc3, 0x07, 0xd3, 0xbb, 0x8d, 0xae, 0x0f, 0x3b, 0xa0, 0x73, 0x37, 0x91, 0xe4, 0x0b, 0x95, 0x72, 0x69,
    0x7a, 0x56, 0xc4, 0xbb, 0x4e, 0xc9, 0x34, 0xd6, 0x2a, 0xf3, 0x1b, 0x89, 0x6d, 0xff, 0x51, 0xbc, 0xeb, 0xfa, 0x8f, 0x62,
    0xcf, 0x71, 0x8b, 0x4c, 0xf6, 0x89, 0xc0, 0xa3, 0x0e, 0xb6, 0x37, 0x02, 0x98, 0xbb, 0x13, 0x51, 0x57, 0x0e, 0x1e, 0xa9,
    0xa8, 0xd2, 0x85, 0xab, 0xd0, 0x75, 0xb9, 0x29, 0xb0, 0xd3, 0x0c, 0x5b, 0x3d, 0xe0, 0x58, 0x82, 0x91, 0x41, 0x39, 0xc5,
    0x5b, 0xb6, 0x9e, 0x0b, 0xf4, 0x42, 0x18, 0x48, 0xd6, 0xdc, 0x23, 0xf3, 0xd4, 0x36, 0x8f, 0xe0, 0xec, 0x3d, 0x59, 0x55,
    0x34, 0x33, 0x50, 0x2c, 0xb9, 0x4c, 0xc9, 0x79, 0x03, 0x17, 0x67, 0xa8, 0xa8, 0xe6, 0x43, 0xf6, 0x95, 0xdb, 0x13, 0xa1,
    0x66, 0x01, 0xb2, 0x9e, 0xd4, 0xaa, 0x47, 0xa8, 0xa7, 0x42, 0x33, 0x2a, 0xd0, 0x86, 0x49, 0x44, 0x65, 0x85, 0x46, 0x4c,
    0x31, 0xd2, 0xf7, 0x9d, 0xe9, 0x28, 0x95, 0xd2, 0x0b, 0x9e, 0xca, 0xb7, 0x6e, 0xff, 0xd0, 0xd2, 0xc9, 0x2c, 0x44, 0xad,
    0x98, 0xaf, 0x10, 0xb8, 0xe6, 0xb4, 0xeb, 0x36, 0xdc, 0x76, 0x5a, 0x8e, 0x6a, 0xf8, 0x9d, 0x87, 0xe5, 0xfa, 0x97, 0xf3,
    0xee, 0xe8, 0x89, 0xdb, 0x8b, 0xa8, 0x8f, 0xa0, 0x20, 0x16, 0xf2, 0x18, 0x39, 0x7b, 0x4a, 0x1d, 0xfa, 0xcd, 0x32, 0x7e,
    0xcb, 0x76, 0x9f, 0x3f, 0xc1, 0xd2, 0x67, 0xd3, 0x6f, 0x2e, 0x8d, 0x4b, 0xcc, 0xfc, 0xae, 0x1f, 0x9b, 0xaf, 0x7f, 0xa0,
    0xe7, 0x8d, 0xfd, 0x3c, 0x91, 0xae, 0x24, 0xf4, 0xe5, 0x29, 0x5d, 0x36, 0x77, 0x03, 0x0b, 0xe6, 0xb0, 0x9c, 0x15, 0x9b,
    0xfd, 0x36, 0xfb, 0x0a, 0x36, 0x6f, 0xbd, 0xcf, 0x27, 0x23, 0xc8, 0x45, 0x46, 0x14, 0x50, 0x6f, 0xab, 0x80, 0x0d, 0xd4,
    0xe9, 0xb7, 0x74, 0xa2, 0x43, 0xd3, 0x86, 0x7d, 0x43, 0xd8, 0xc8, 0x54, 0xe9, 0xd0, 0x4d, 0xbc, 0x67, 0xfb, 0xef, 0xa3,
    0x7d, 0x9b, 0x36, 0x4d, 0x7e, 0xa9, 0x51, 0x5f, 0x6f, 0x4c, 0x6e, 0x3b, 0xab, 0xd6, 0x38, 0x2b, 0xe8, 0x61, 0xa7, 0x97,
    0xee, 0x4a, 0xea, 0x59, 0xb6, 0x9e, 0xb6, 0x6c, 0x89, 0x34, 0xc6, 0x88, 0x84, 0x71, 0x3b, 0x14, 0xb7, 0xdf, 0xff, 0xac,
    0x31, 0x91, 0xac, 0x15, 0xb7, 0x5e, 0xe3, 0x78, 0xd9, 0x1d, 0xbf, 0xc9, 0x2e, 0xcb, 0x7d, 0x98, 0x4e, 0x57, 0x6b, 0xff,
    0x1e, 0x8c, 0x47, 0x15, 0x5a, 0xef, 0xea, 0x88, 0x79, 0x54, 0x67, 0x4b, 0x41, 0xbb, 0x2f, 0xd6, 0xd8, 0xc2, 0xf3, 0x67,
    0x85, 0xa1, 0xc1, 0xee, 0xba, 0x7d, 0x93, 0x75, 0x63, 0x6d, 0xf8, 0x6e, 0xa9, 0x14, 0x07, 0xac, 0x79, 0x26, 0x47, 0x9e,
    0xf4, 0xf0, 0xa5, 0x21, 0x31, 0x46, 0xea, 0x75, 0x1a, 0x2b, 0x4e, 0xfd, 0x95, 0xb2, 0x80, 0x1a, 0xb4, 0x01, 0x2a, 0x86,
    0x90, 0x4c, 0x6b, 0x62, 0x88, 0xae, 0xc5, 0x59, 0xe6, 0x93, 0x11, 0xdf, 0xbe, 0x6c, 0x7e, 0x2f, 0xee, 0x03, 0xb7, 0xf0,
    0xca, 0x8d, 0xbb, 0x6a, 0x90, 0xdd, 0xeb, 0xb4, 0xbd, 0x9e, 0x8f, 0x3d, 0x8d, 0xb8, 0x41, 0xa2, 0x9d, 0x83, 0xb4, 0x77,
    0x3b, 0x09, 0x21, 0xaa, 0xf6, 0x38, 0x8f, 0x83, 0x7e, 0x5b, 0x9b, 0xdd, 0x78, 0xda, 0xb6, 0x65, 0xe8, 0x9b, 0x16, 0x8b,
    0x0f, 0x11, 0x41, 0x89, 0x38, 0x3d, 0x2f, 0xee, 0xaa, 0x93, 0xe3, 0xcc, 0x33, 0xba, 0x67, 0x83, 0xb9, 0xd0, 0x9c, 0xde,
    0x27, 0x39, 0xfd, 0x79, 0xd0, 0xdb, 0x9e, 0xa4, 0x33, 0x5c, 0x6a, 0x3a, 0xdc, 0x8c, 0x4b, 0xe7, 0x4c, 0xf3, 0xf6, 0xa3,
    0xc2, 0x80, 0xf3, 0x85, 0xd3, 0xf3, 0xba, 0xe7, 0xec, 0x8e, 0x9e, 0x39, 0x3f, 0x45, 0x35, 0x5b, 0xea, 0xf6, 0x95, 0xe8,
    0xb1, 0x2a, 0x81, 0x0e, 0x99, 0x13, 0x92, 0xa6, 0xe6, 0x73, 0x71, 0xc8, 0x3b, 0x72, 0x27, 0x45, 0xea, 0x72, 0x69, 0x7c,
    0x44, 0x8d, 0x8b, 0x9c, 0xce, 0x9b, 0x50, 0xd6, 0x23, 0x9a, 0x07, 0x0c, 0xb1, 0x3c, 0xe0, 0xff, 0xc6, 0x33, 0x01, 0x3b,
    0xfc, 0x9a, 0xbc, 0x71, 0xdd, 0xda, 0xd3, 0xf2, 0x42, 0x60, 0xc5, 0x74, 0xb4, 0x3b, 0x97, 0xac, 0x7b, 0x7a, 0xb7, 0x39,
    0x77, 0x27, 0x9a, 0xfb, 0x6d, 0x38, 0x97, 0xb1, 0xad, 0xc0, 0x99, 0x5e, 0x6c, 0x1e, 0x8d, 0xee, 0xe7, 0xd2, 0xfc, 0xfc,
    0x6e, 0x7d, 0xd2, 0x97, 0x1e, 0xe8, 0x2f, 0x2a, 0xe8, 0x2f, 0x2d, 0x7c, 0x60, 0xc3, 0xca, 0xbb, 0xbf, 0x7f, 0xf9, 0x17,
    0x67, 0xce, 0xd5, 0x8f, 0x10, 0x33, 0x00, 0x00,
};

// app.js: 27203 bytes, 8695 compactado
const uint8_t kWebAsset1[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x03, 0x9d, 0x7c, 0x5d, 0x73, 0xdc, 0x46, 0x76, 0xf6, 0xbd, 0x7e,
    0x45, 0x7b, 0x4a, 0xd9, 0xc5, 0xd8, 0xc3, 0xe1, 0x87, 0x6c, 0xad, 0x2d, 0xae, 0xed, 0xa2, 0x24, 0x7a, 0xad, 0x8a, 0x24,
    0xb2, 0x44, 0xda, 0xd9, 0xb7, 0x68, 0x86, 0x6a, 0xce, 0x60, 0x38, 0xb0, 0x30, 0x00, 0x16, 0xc0, 0xf0, 0xc3, 0x34, 0x53,
    0x7b, 0xb5, 0xd7, 0x79, 0xf3, 0xe6, 0x0f, 0xb8, 0x52, 0x95, 0x54, 0x72, 0x95, 0xaa, 0xad, 0xd4, 0x7b, 0xbf, 0xfa, 0x27,
    0xfe, 0x25, 0x79, 0x9e, 0x73, 0xba, 0x81, 0xc6, 0xcc, 0x90, 0x92, 0xed, 0x2a, 0x8b, 0x83, 0xee, 0xd3, 0xdd, 0xa7, 0xcf,
    0xf7, 0x39, 0xdd, 0x40, 0x32, 0x2b, 0xf2, 0xb2, 0x36, 0x1f, 0x1a, 0x5b, 0x99, 0x7d, 0x33, 0x29, 0xf3, 0x99, 0xe9, 0xad,
    0x17, 0x65, 0x5e, 0xe7, 0xa3, 0x3c, 0xcd, 0x87, 0xdf, 0x57, 0xbd, 0xed, 0x7b, 0x89, 0xc2, 0x5c, 0x9b, 0x27, 0x7b, 0x2f,
    0xbe, 0x79, 0x79, 0x30, 0x30, 0x71, 0x85, 0xce, 0x69, 0x5c, 0x3e, 0x1b, 0x27, 0xf9, 0xcc, 0x0e, 0xcc, 0xa8, 0x4c, 0x6c,
    0x79, 0x38, 0x30, 0x75, 0x69, 0xc7, 0xf3, 0x1f, 0x92, 0x72, 0xdf, 0x9e, 0x25, 0x99, 0x35, 0x37, 0x7e, 0xbe, 0x3a, 0xbe,
    0xac, 0xf3, 0x6a, 0x61, 0xb2, 0x59, 0x9e, 0xd5, 0xb6, 0x7c, 0x82, 0x7f, 0xcb, 0x3c, 0x8d, 0x5b, 0xe0, 0x91, 0x6b, 0x51,
    0x70, 0x3c, 0x55, 0xb5, 0x79, 0xf6, 0xf2, 0x70, 0xf7, 0xd5, 0xb7, 0x3b, 0xcf, 0xf7, 0x4e, 0x5e, 0x1c, 0x98, 0xcf, 0xcd,
    0xc3, 0x8d, 0x6d, 0xb3, 0xbe, 0x6e, 0xea, 0x38, 0x8d, 0x67, 0x71, 0x8d, 0xc5, 0xcd, 0x3f, 0x6d, 0x3e, 0x34, 0xe7, 0xf1,
    0x0f, 0x71, 0x65, 0x30, 0xbb, 0xa9, 0xe2, 0xb3, 0x79, 0x36, 0xce, 0xdd, 0xe0, 0xe7, 0x3b, 0x2f, 0xff, 0x80, 0x41, 0x5d,
    0xa4, 0xa3, 0xbe, 0x9f, 0x7b, 0xf7, 0x25, 0x3a, 0x15, 0xe6, 0xf3, 0xcf, 0x4d, 0x2f, 0xce, 0x9a, 0x55, 0x0f, 0xff, 0x88,
    0x9e, 0x6b, 0x3e, 0xc4, 0xa3, 0xda, 0x8e, 0xf3, 0x47, 0xe6, 0xa8, 0xf7, 0xc4, 0x3f, 0x0c, 0x7b, 0x03, 0xc3, 0x27, 0x3e,
    0xc6, 0xe3, 0x61, 0xef, 0x78, 0x70, 0xaf, 0x8a, 0x67, 0xaf, 0xe2, 0xaa, 0xc8, 0xab, 0xda, 0x12, 0xf4, 0x20, 0x9e, 0x99,
    0xd2, 0x3d, 0x9b, 0x71, 0x6e, 0x9a, 0x8d, 0x99, 0x5d, 0xec, 0xd7, 0x26, 0xd9, 0xd8, 0x02, 0xa9, 0xfa, 0xed, 0x4f, 0x26,
    0x4d, 0xce, 0x30, 0xa3, 0x89, 0xcd, 0x79, 0x3e, 0x7a, 0xfb, 0x5f, 0xae, 0x11, 0x04, 0x2c, 0xe3, 0x71, 0x6c, 0xc6, 0xd8,
    0xe5, 0x97, 0xbd, 0xc1, 0xbd, 0xde, 0xcb, 0xdc, 0xd8, 0xac, 0xba, 0x88, 0x4b, 0xa5, 0x54, 0x3d, 0x8d, 0xfd, 0x94, 0x69,
    0x5c, 0x0e, 0xcd, 0xb3, 0xca, 0x24, 0xb5, 0xa9, 0xea, 0x24, 0x4d, 0x4d, 0x9e, 0x0d, 0x00, 0x3b, 0x36, 0xb6, 0x8c, 0xcd,
    0x55, 0x3e, 0xc7, 0x33, 0xfa, 0x2a, 0x93, 0xc5, 0xf5, 0x45, 0x5e, 0xbe, 0xf9, 0x92, 0xc8, 0x66, 0x36, 0xff, 0xca, 0xa6,
    0xf9, 0x9c, 0x98, 0xbe, 0x7c, 0xfb, 0x6f, 0x82, 0x1e, 0xe9, 0x96, 0x98, 0x89, 0x4d, 0x6d, 0x89, 0xc7, 0x99, 0x69, 0x71,
    0x7e, 0x64, 0xae, 0x37, 0x6e, 0x74, 0xc7, 0xf3, 0x74, 0x6c, 0xb2, 0xbc, 0x06, 0x72, 0x76, 0x34, 0x5d, 0xc0, 0x42, 0xc1,
    0x30, 0x7b, 0x9c, 0x9d, 0x27, 0x42, 0x04, 0x3c, 0x1b, 0x79, 0xe0, 0x60, 0x3e, 0x54, 0x71, 0x36, 0xae, 0x08, 0x62, 0xd3,
    0x3a, 0x2e, 0xb3, 0x06, 0xc8, 0x3d, 0x7a, 0xb0, 0x3a, 0x3f, 0x3b, 0x4b, 0x63, 0x01, 0xac, 0x6c, 0x7a, 0x2e, 0xb4, 0x3f,
    0xe0, 0x0f, 0x23, 0xeb, 0x4d, 0xe2, 0x32, 0x01, 0x0f, 0xcc, 0x8b, 0x1c, 0x74, 0xfb, 0xe6, 0xe0, 0x31, 0x30, 0x42, 0xd7,
    0xb9, 0x25, 0x61, 0x73, 0x53, 0xd9, 0xa4, 0x04, 0xdd, 0xaa, 0x3a, 0x86, 0x94, 0x39, 0x56, 0x1d, 0xd8, 0xf3, 0x78, 0x2c,
    0x44, 0x39, 0xc7, 0xd8, 0x49, 0x02, 0x9e, 0x99, 0x1d, 0x50, 0xe4, 0x42, 0x86, 0x03, 0x0c, 0x23, 0x8b, 0x22, 0x4d, 0x20,
    0x42, 0x17, 0xd3, 0x38, 0x13, 0xb2, 0xa5, 0x31, 0x06, 0x61, 0x8b, 0x49, 0x25, 0x00, 0xc2, 0xe4, 0x71, 0x82, 0xb5, 0xe3,
    0xac, 0x8e, 0x89, 0xd1, 0x5e, 0x43, 0x20, 0x73, 0x36, 0xb7, 0xe5, 0x18, 0x63, 0x6c, 0x7a, 0x96, 0x9b, 0x06, 0x88, 0x7c,
    0x97, 0xed, 0x3b, 0x2c, 0x0e, 0x3b, 0xe4, 0x02, 0xb7, 0x72, 0xf0, 0xd8, 0x54, 0x39, 0xc4, 0x78, 0x9a, 0x64, 0x67, 0x1c,
    0xa8, 0x23, 0x95, 0xc7, 0x17, 0x53, 0x5b, 0x9b, 0x0b, 0xa8, 0x26, 0xa8, 0x56, 0x0f, 0x1d, 0xdb, 0x84, 0x0c, 0x2d, 0xdf,
    0x2a, 0xf7, 0xe8, 0x18, 0xf4, 0x12, 0xac, 0xa9, 0xb8, 0xd7, 0x86, 0x17, 0xd0, 0xca, 0x73, 0x27, 0xbd, 0x65, 0x3c, 0x9a,
    0x57, 0xf2, 0xdb, 0x1a, 0x69, 0x36, 0x11, 0x09, 0x04, 0x6a, 0x97, 0x59, 0x9c, 0xe4, 0xfd, 0x50, 0x1e, 0x2d, 0xe5, 0xd4,
    0x9a, 0xea, 0xed, 0x5f, 0x49, 0x4a, 0x36, 0x81, 0xc8, 0x81, 0x40, 0x50, 0x58, 0x20, 0x5e, 0x07, 0x9b, 0xe6, 0x23, 0x73,
    0xb0, 0x85, 0x7f, 0x76, 0x36, 0x45, 0xf9, 0xb6, 0x4c, 0x35, 0xa4, 0xb8, 0x96, 0xf1, 0x64, 0x5e, 0x11, 0x0d, 0x8a, 0x48,
    0x9a, 0x8f, 0xde, 0x98, 0xa8, 0xce, 0xe7, 0x60, 0xf1, 0x8c, 0xdb, 0x23, 0x3d, 0xfb, 0x06, 0x84, 0xcd, 0x33, 0x88, 0x6e,
    0x8d, 0x3f, 0xe9, 0x95, 0xa9, 0xd1, 0x8d, 0x96, 0xc9, 0x84, 0x02, 0xbb, 0x28, 0x59, 0xd3, 0x1c, 0x82, 0xd7, 0x59, 0x6d,
    0xe2, 0x57, 0x13, 0xdd, 0xcb, 0xa6, 0x76, 0xbf, 0x4c, 0x66, 0x71, 0x52, 0xca, 0x56, 0x31, 0xee, 0x4f, 0x73, 0xf0, 0xd4,
    0x48, 0x8f, 0x29, 0xec, 0xb8, 0x24, 0xb5, 0xc6, 0x4e, 0xab, 0x0a, 0x07, 0x6a, 0x22, 0x3b, 0x4a, 0x66, 0xb6, 0x2f, 0xdc,
    0x19, 0x4d, 0x6d, 0x76, 0x16, 0xcb, 0xca, 0xe3, 0x78, 0x62, 0xe7, 0x69, 0xed, 0x55, 0x06, 0xe3, 0xab, 0x0a, 0x3f, 0xc6,
    0x66, 0x92, 0x94, 0x30, 0x0d, 0x91, 0x3d, 0xcd, 0xcf, 0xe3, 0xbe, 0x2c, 0x0d, 0x34, 0xec, 0x57, 0x36, 0xb9, 0xb4, 0x6a,
    0x1f, 0xca, 0x32, 0xf9, 0xde, 0x9a, 0xbc, 0x32, 0x23, 0x0b, 0x53, 0x07, 0xc9, 0xb1, 0xe5, 0x08, 0x24, 0xaf, 0x4c, 0x34,
    0x8e, 0x4f, 0xf3, 0x79, 0x36, 0x8a, 0xcd, 0x06, 0xd0, 0xda, 0xdc, 0xc0, 0x7f, 0x03, 0xda, 0x30, 0xab, 0xcf, 0x5b, 0x78,
    0xca, 0x20, 0x08, 0x64, 0xf6, 0xcc, 0xd8, 0x11, 0xa8, 0x84, 0x8d, 0x14, 0x71, 0x39, 0x49, 0x52, 0xb3, 0x49, 0x88, 0x4d,
    0x08, 0x24, 0xb8, 0x56, 0x0d, 0x44, 0x64, 0x6d, 0xfd, 0xf6, 0x3f, 0xcd, 0xe6, 0x67, 0x7d, 0x21, 0xf6, 0x57, 0xc9, 0xa5,
    0xa0, 0x8d, 0xc5, 0xde, 0xc4, 0x44, 0x32, 0x4e, 0xc7, 0xdd, 0x15, 0xeb, 0xdc, 0x2f, 0x59, 0x8d, 0xca, 0x18, 0x02, 0xae,
    0x4d, 0xb2, 0xaa, 0xe5, 0xaa, 0x17, 0x49, 0x3d, 0xcd, 0xe7, 0x35, 0x56, 0xe6, 0xd2, 0x15, 0x96, 0x2e, 0x73, 0x2c, 0x1d,
    0x63, 0x6d, 0x02, 0xca, 0xe2, 0x50, 0x51, 0xb7, 0xfa, 0xbc, 0x90, 0xd6, 0xcf, 0xfa, 0x2d, 0xf5, 0x5f, 0xcd, 0x93, 0x19,
    0x49, 0xf0, 0x4d, 0x45, 0xf2, 0x99, 0x4f, 0x81, 0xf2, 0xc3, 0x07, 0xa0, 0x42, 0x69, 0x61, 0x21, 0x61, 0x08, 0x07, 0xc1,
    0xc6, 0x84, 0xdc, 0x04, 0xfc, 0x94, 0xd3, 0x10, 0x6c, 0xea, 0xe0, 0x2a, 0x52, 0xc1, 0x23, 0xd1, 0x4e, 0xbe, 0xf7, 0x46,
    0x4d, 0x2a, 0x79, 0x09, 0xd6, 0x8e, 0x44, 0x3e, 0xbf, 0xa5, 0xbe, 0x83, 0xa3, 0x45, 0xf9, 0xf6, 0xaf, 0x97, 0xe0, 0x22,
    0x5d, 0x80, 0x21, 0xd7, 0x31, 0xb6, 0x84, 0x0d, 0xcb, 0xba, 0x26, 0x60, 0xdf, 0xf3, 0x50, 0xf9, 0x3c, 0x16, 0xc1, 0xf3,
    0x4a, 0x4f, 0xea, 0x65, 0xf0, 0x53, 0xa6, 0x86, 0x60, 0x88, 0xf6, 0x53, 0x7f, 0xcb, 0x05, 0xed, 0x8f, 0x4b, 0x95, 0xae,
    0x5d, 0xf9, 0xeb, 0x54, 0x8e, 0x0f, 0xad, 0xe9, 0xab, 0x68, 0xd9, 0xf3, 0x05, 0xeb, 0xa0, 0x7a, 0x55, 0xc6, 0x49, 0x96,
    0x8c, 0x12, 0x18, 0xa1, 0x9c, 0x9b, 0x14, 0xd5, 0xcb, 0xf2, 0x72, 0x66, 0xd3, 0xa1, 0xd9, 0xa7, 0x05, 0x9a, 0xc4, 0xa4,
    0x03, 0xa1, 0xb1, 0xa9, 0xb7, 0x3f, 0xd1, 0x8b, 0xae, 0x32, 0x1b, 0xc0, 0xa8, 0x24, 0x4c, 0x59, 0xd3, 0x66, 0x24, 0x99,
    0x9b, 0x44, 0xd1, 0x34, 0xff, 0x07, 0xb8, 0x8f, 0x6c, 0x66, 0x46, 0x69, 0x5e, 0x39, 0xeb, 0x55, 0xd8, 0x33, 0xc5, 0x7f,
    0x62, 0x4f, 0xcb, 0x64, 0x64, 0xf7, 0xe3, 0x12, 0x1e, 0x52, 0xdd, 0xd4, 0xb7, 0x79, 0x8a, 0x99, 0xa0, 0x7b, 0x40, 0x06,
    0xb6, 0xb3, 0x51, 0x14, 0x60, 0xf3, 0xf6, 0x27, 0x81, 0xfe, 0xd2, 0xec, 0x53, 0x0a, 0xc1, 0x99, 0x32, 0x9e, 0xd9, 0x22,
    0x16, 0x0d, 0x86, 0x40, 0xb7, 0xda, 0xe5, 0xb5, 0xaa, 0x8a, 0x65, 0xac, 0xc5, 0x7a, 0x14, 0x79, 0x11, 0x4d, 0xb8, 0xc4,
    0xb8, 0x36, 0x31, 0xac, 0xee, 0x95, 0xda, 0x38, 0x30, 0x7c, 0x02, 0x56, 0xe7, 0xe5, 0x95, 0xd7, 0xb2, 0x0a, 0x2b, 0xa8,
    0xb0, 0xf9, 0x35, 0x2a, 0xb1, 0xd4, 0xca, 0x93, 0x05, 0x05, 0xbc, 0xa0, 0x83, 0x3b, 0x05, 0x49, 0xa1, 0x09, 0xce, 0xf1,
    0xba, 0x5d, 0x1d, 0x88, 0x45, 0xe2, 0x9e, 0x76, 0xce, 0xa0, 0x93, 0x8d, 0x85, 0x22, 0xa1, 0x4c, 0x74, 0xb0, 0xd5, 0xf7,
    0xf6, 0x29, 0x34, 0x64, 0x88, 0x66, 0x66, 0x4e, 0x97, 0x36, 0x60, 0x4b, 0x0c, 0xbd, 0x76, 0x52, 0x55, 0x60, 0x0c, 0x44,
    0x0c, 0x72, 0x08, 0xb0, 0x78, 0x14, 0x0f, 0xd5, 0x01, 0x5f, 0x38, 0x2b, 0xd4, 0xce, 0xb8, 0x64, 0xa8, 0xbc, 0x55, 0x1a,
    0x88, 0x42, 0x81, 0x37, 0x3a, 0xed, 0x1e, 0xa0, 0xca, 0x8b, 0x04, 0x0c, 0x81, 0xef, 0x14, 0x32, 0x4c, 0x21, 0x79, 0x71,
    0xa6, 0x22, 0x0e, 0x25, 0x29, 0xe3, 0x33, 0x67, 0xa4, 0x1f, 0xdb, 0xd1, 0x1b, 0xa8, 0x57, 0xd3, 0x36, 0x34, 0x08, 0x33,
    0x60, 0x76, 0x2c, 0x5d, 0x5f, 0x9a, 0x88, 0x7c, 0xcf, 0x0c, 0xbd, 0x00, 0x45, 0x3c, 0x88, 0x2b, 0x28, 0x29, 0x6e, 0x70,
    0x9a, 0xdb, 0x31, 0x05, 0xfc, 0xc9, 0x34, 0x86, 0xe1, 0x45, 0x5c, 0x40, 0x72, 0x62, 0x30, 0x1e, 0x0e, 0xc4, 0xa7, 0xe5,
    0x61, 0xec, 0x40, 0x14, 0x4e, 0x65, 0xa0, 0xd7, 0x61, 0x37, 0x4d, 0x92, 0x9d, 0xbf, 0xfd, 0x29, 0x4d, 0xc6, 0xad, 0xac,
    0x3f, 0xcb, 0xe0, 0x64, 0x93, 0xb1, 0x51, 0xf0, 0x46, 0xe8, 0xe1, 0x21, 0x80, 0xaf, 0x0f, 0x92, 0x76, 0xe8, 0xcb, 0xed,
    0xdb, 0xff, 0x78, 0xfb, 0x3f, 0x50, 0xac, 0xa6, 0xcb, 0x56, 0x1a, 0x33, 0x89, 0xf2, 0xa1, 0x3d, 0x61, 0xfb, 0xd8, 0xb1,
    0xd0, 0x9e, 0x27, 0x55, 0x2e, 0x62, 0x96, 0x72, 0x06, 0xfd, 0xc5, 0xd9, 0xb1, 0xc4, 0xe6, 0x8d, 0xf9, 0xf9, 0xcf, 0xff,
    0x6a, 0xae, 0xb7, 0x04, 0x03, 0x27, 0x29, 0xcb, 0x7d, 0x98, 0x45, 0xad, 0xe5, 0x4e, 0x9d, 0x68, 0xc0, 0xe0, 0x8c, 0xa7,
    0xd5, 0x67, 0x0c, 0x00, 0x38, 0xa7, 0x80, 0xf4, 0x25, 0xe7, 0xb1, 0x37, 0x70, 0x4d, 0x8f, 0x0b, 0xe1, 0x2c, 0x02, 0xc4,
    0x1d, 0xa2, 0xa3, 0xf6, 0x7c, 0x66, 0xbe, 0xeb, 0xd1, 0x70, 0x95, 0x6f, 0x7f, 0x42, 0xc7, 0x77, 0x3d, 0x75, 0xb8, 0x0c,
    0x82, 0x9d, 0x6d, 0x31, 0xff, 0x90, 0xac, 0x7d, 0x95, 0x98, 0x4c, 0x9c, 0x71, 0x7e, 0x4a, 0x23, 0x9c, 0xd0, 0x7c, 0xc2,
    0xa0, 0x71, 0xf3, 0x13, 0xfb, 0x43, 0x5c, 0x0e, 0x0c, 0x7c, 0x21, 0xe2, 0x29, 0x68, 0xce, 0x9c, 0xda, 0x22, 0x66, 0x9f,
    0x81, 0x99, 0x04, 0x33, 0x09, 0xe4, 0x14, 0xa4, 0x2b, 0x61, 0xed, 0x53, 0xb4, 0xc0, 0xb7, 0x88, 0xbc, 0xfd, 0x03, 0x04,
    0x08, 0x8b, 0x83, 0xc5, 0xa5, 0xf5, 0x4b, 0xc3, 0xb1, 0x0f, 0x54, 0xa7, 0x75, 0x55, 0x09, 0x5c, 0x2e, 0xf2, 0xec, 0xb7,
    0x0c, 0xfd, 0x28, 0x95, 0x36, 0xbb, 0x9a, 0xe5, 0xd4, 0x02, 0xb0, 0x98, 0x41, 0x30, 0x98, 0xaf, 0x8b, 0x53, 0x4c, 0x9d,
    0xe9, 0x17, 0x2c, 0xf2, 0xd2, 0x4b, 0xae, 0xae, 0x0f, 0x85, 0x34, 0xf0, 0x69, 0xae, 0xd5, 0x9e, 0xa6, 0x6a, 0x31, 0x84,
    0x78, 0x4f, 0xe3, 0x8a, 0x7f, 0xad, 0xb7, 0x6b, 0x21, 0x61, 0x75, 0xe3, 0x85, 0x98, 0x2f, 0x28, 0xa1, 0x04, 0x5e, 0x0e,
    0xb8, 0xb1, 0x5d, 0x5d, 0x82, 0xd3, 0x3a, 0x01, 0x5f, 0x50, 0x0a, 0x32, 0xc0, 0x85, 0x54, 0x04, 0x8a, 0x92, 0x96, 0x62,
    0x07, 0xe6, 0x78, 0xe4, 0x16, 0xda, 0x97, 0x16, 0x98, 0x13, 0x6d, 0x0a, 0x15, 0x81, 0x4c, 0x50, 0x89, 0x6f, 0x80, 0x68,
    0xc7, 0x17, 0x45, 0x9e, 0x04, 0x93, 0xc9, 0x6b, 0xb2, 0x6b, 0x1f, 0xe2, 0x0e, 0xd5, 0xe3, 0xd4, 0x87, 0xc2, 0x3e, 0x06,
    0x02, 0xda, 0xe6, 0x63, 0xf0, 0x28, 0x4e, 0x2e, 0x73, 0xf3, 0xea, 0x07, 0x0d, 0x08, 0xdc, 0x00, 0xc3, 0xd1, 0x54, 0xf5,
    0xe8, 0xd5, 0x0f, 0xc6, 0x5e, 0x26, 0x95, 0x7a, 0x3d, 0x3b, 0xaf, 0x73, 0x99, 0x77, 0x67, 0x14, 0x27, 0xb5, 0x4a, 0xbe,
    0x6f, 0x02, 0x89, 0xc6, 0xd0, 0x9b, 0x6d, 0x70, 0x18, 0xf8, 0xc1, 0xc6, 0x71, 0x72, 0xd8, 0x45, 0x44, 0x60, 0x20, 0xc7,
    0x9f, 0x10, 0x66, 0xd3, 0xce, 0x20, 0xcb, 0xb0, 0xb0, 0x2f, 0xaa, 0x18, 0x07, 0x71, 0x3a, 0x59, 0x93, 0x95, 0xca, 0x18,
    0x4a, 0x8e, 0x49, 0xc6, 0xdb, 0xc2, 0x0c, 0x9d, 0xc0, 0x54, 0xd3, 0xfc, 0xa2, 0xa2, 0xe3, 0x85, 0x25, 0x89, 0x69, 0xf5,
    0x2d, 0xb8, 0x3f, 0xf3, 0x81, 0xe1, 0x28, 0x2f, 0x18, 0x65, 0xee, 0xc0, 0xf4, 0xce, 0x63, 0x95, 0x5c, 0x69, 0x18, 0x9a,
    0xa7, 0x71, 0x91, 0x27, 0xd4, 0x43, 0xf0, 0x9a, 0x91, 0x7d, 0x36, 0x87, 0xa7, 0x84, 0x89, 0x9b, 0xc3, 0xf6, 0x15, 0x1a,
    0xf7, 0xc2, 0x5c, 0x97, 0x2e, 0xa1, 0x29, 0x34, 0x32, 0x9e, 0xd0, 0xf7, 0xc1, 0xe6, 0xaa, 0x87, 0xa9, 0xb1, 0x5c, 0xcd,
    0xf4, 0xc3, 0x8f, 0xbb, 0x72, 0x3e, 0x46, 0x8c, 0x30, 0xfa, 0x95, 0x1e, 0x32, 0x4f, 0xe8, 0x5b, 0x76, 0xa4, 0x45, 0x68,
    0x90, 0xc2, 0xc6, 0xfe, 0xb5, 0x4c, 0xc4, 0xb1, 0x48, 0xe8, 0x29, 0x4e, 0xe4, 0x4b, 0x23, 0x2b, 0x1a, 0xa1, 0xc2, 0x23,
    0x83, 0x54, 0x47, 0xc5, 0xe9, 0x9c, 0x4e, 0x69, 0xa8, 0xce, 0xd5, 0x3a, 0xe1, 0x1d, 0xe1, 0xd7, 0x14, 0x33, 0x31, 0x7f,
    0x94, 0x71, 0x57, 0x44, 0x4c, 0xe2, 0xb1, 0x47, 0xfc, 0xa5, 0x5a, 0x80, 0xbc, 0x25, 0x16, 0xeb, 0xd4, 0xa2, 0xe4, 0x84,
    0x49, 0x18, 0xc2, 0xf8, 0x43, 0x78, 0xd5, 0xc1, 0x09, 0xd6, 0xdf, 0x41, 0x22, 0x0f, 0xae, 0x92, 0x99, 0x04, 0x11, 0x19,
    0x5c, 0xdb, 0x7c, 0x66, 0x4e, 0xf3, 0x9a, 0x18, 0x81, 0x1f, 0x09, 0xb5, 0x03, 0xfe, 0xaf, 0x6c, 0xf2, 0xbf, 0x1d, 0x84,
    0x29, 0x45, 0xed, 0x83, 0x5c, 0x45, 0x8d, 0xde, 0x59, 0x7d, 0x13, 0x73, 0xea, 0x2a, 0x87, 0xd8, 0x58, 0xf1, 0x38, 0xa7,
    0xf3, 0xba, 0x66, 0x22, 0x56, 0x81, 0x81, 0xa9, 0x8a, 0xfc, 0xb4, 0x49, 0x7f, 0xa6, 0x62, 0xca, 0x66, 0x49, 0xe6, 0x13,
    0xa0, 0xb6, 0xe1, 0x78, 0xc0, 0x3f, 0x07, 0x1e, 0x12, 0xbf, 0xa5, 0xab, 0xf2, 0x90, 0x6d, 0x03, 0x20, 0x2b, 0x0f, 0xd6,
    0x74, 0x4b, 0x0e, 0x75, 0xe3, 0x73, 0xda, 0xaf, 0x0f, 0x5f, 0x3c, 0x3f, 0x91, 0x94, 0xf7, 0xfa, 0x1e, 0xb1, 0xb5, 0x30,
    0xb7, 0x50, 0xd1, 0xa4, 0x49, 0x0e, 0xe1, 0x3a, 0x10, 0x76, 0xc0, 0x79, 0xc1, 0x76, 0x5c, 0x38, 0x4d, 0xc5, 0xaf, 0x8c,
    0x1e, 0x85, 0x36, 0x23, 0x87, 0xd3, 0x32, 0xe2, 0xaa, 0x87, 0xe6, 0x2b, 0x3c, 0xab, 0x23, 0x80, 0xbb, 0x93, 0x8e, 0x0f,
    0x3f, 0x9c, 0xd6, 0x75, 0xf1, 0x68, 0x7d, 0x7d, 0xf3, 0xb3, 0xad, 0xe1, 0xe6, 0xc3, 0x4f, 0x87, 0x1f, 0x0f, 0x37, 0x3f,
    0xfc, 0x90, 0xc2, 0x4a, 0x02, 0x9d, 0x96, 0x90, 0x60, 0xd0, 0x30, 0x7a, 0x32, 0x45, 0x76, 0x03, 0x31, 0x3a, 0xb0, 0x13,
    0x5b, 0x26, 0x3f, 0xff, 0xf9, 0xdf, 0x25, 0x8a, 0x65, 0x08, 0x01, 0x6c, 0x5e, 0x2a, 0x22, 0xc0, 0xdf, 0x65, 0xde, 0x12,
    0x4e, 0xf9, 0x5c, 0x1b, 0xf2, 0x08, 0xf8, 0xde, 0x40, 0x23, 0x8f, 0xc3, 0x16, 0xbe, 0x89, 0x10, 0x7a, 0x8c, 0x20, 0xcf,
    0xad, 0xc4, 0x8a, 0xd2, 0x7d, 0x11, 0x74, 0xb9, 0x44, 0x01, 0x41, 0x8e, 0xcd, 0x1f, 0xa9, 0x71, 0xf2, 0x1b, 0xd7, 0xd4,
    0x19, 0xa6, 0xb2, 0xea, 0x64, 0x00, 0x4d, 0xe0, 0xf1, 0x3a, 0x65, 0x10, 0x83, 0x8d, 0x57, 0xaf, 0x69, 0x65, 0x24, 0x55,
    0x80, 0xd8, 0x89, 0x9d, 0x95, 0xfc, 0x46, 0x2c, 0x2c, 0x82, 0x64, 0xa0, 0x28, 0xa1, 0x8f, 0x2c, 0x85, 0x7c, 0x8c, 0x58,
    0xbc, 0x23, 0xce, 0xfd, 0x65, 0x91, 0x28, 0x12, 0x57, 0x1f, 0x41, 0xa9, 0xf1, 0x13, 0x79, 0xab, 0x44, 0x0f, 0x99, 0xef,
    0x21, 0x3c, 0x2e, 0xfd, 0xf6, 0x1d, 0xa2, 0x01, 0x71, 0xce, 0xc5, 0x1b, 0xf6, 0x9e, 0xd3, 0x22, 0xab, 0x4c, 0x52, 0x56,
    0x20, 0xe6, 0x39, 0x55, 0xb0, 0xf7, 0xb8, 0x69, 0xf2, 0xa2, 0x8e, 0x46, 0xda, 0x66, 0x48, 0x74, 0x4f, 0xc2, 0xdb, 0x31,
    0xe7, 0x95, 0xd4, 0xf4, 0x2c, 0x27, 0xbe, 0xb9, 0xa0, 0x7c, 0x06, 0x8d, 0x46, 0x5e, 0x24, 0x86, 0x43, 0x62, 0xb8, 0x81,
    0x66, 0x7d, 0x34, 0xc3, 0x07, 0x7b, 0x4f, 0x9e, 0xf6, 0x31, 0x98, 0x4b, 0x3b, 0x82, 0xbc, 0x74, 0x61, 0x90, 0x94, 0x11,
    0xdc, 0xae, 0x65, 0x0a, 0x91, 0x95, 0x66, 0xa7, 0x87, 0x3e, 0x7c, 0xd5, 0x0c, 0xd1, 0x7b, 0x2b, 0x62, 0x0a, 0xcd, 0x9f,
    0x5d, 0xb0, 0xc2, 0x31, 0x2f, 0xc6, 0x16, 0xe6, 0x03, 0xd8, 0xa8, 0x03, 0x43, 0x7e, 0x22, 0x74, 0x88, 0xe9, 0xdb, 0x61,
    0xe9, 0xb5, 0x4a, 0x74, 0x85, 0x1d, 0xa9, 0x91, 0x47, 0xe3, 0x37, 0x05, 0xe3, 0xb4, 0x1e, 0xf3, 0xaf, 0x59, 0x21, 0x54,
    0x4a, 0x0a, 0xf9, 0x0d, 0x4a, 0x22, 0x0b, 0x8d, 0x49, 0x26, 0x9a, 0x20, 0x12, 0xe4, 0x55, 0x6c, 0x91, 0x4b, 0x15, 0x4c,
    0xd7, 0x63, 0xac, 0x4f, 0x22, 0xa4, 0x88, 0x0b, 0x49, 0xc2, 0x3c, 0x67, 0x8c, 0x84, 0x1d, 0x23, 0x28, 0x32, 0xc5, 0x27,
    0x1b, 0x66, 0xdd, 0x14, 0x9f, 0x7d, 0x86, 0x7f, 0x67, 0xf6, 0xd2, 0x44, 0x7f, 0xfb, 0x9f, 0x0a, 0x9b, 0x86, 0xb6, 0xdb,
    0x42, 0x80, 0x2f, 0x68, 0xdb, 0x27, 0xf0, 0xc0, 0xd2, 0x84, 0x9e, 0x22, 0x49, 0xa7, 0xb2, 0x44, 0xd8, 0x07, 0x97, 0xc0,
    0x5c, 0x39, 0xe5, 0xdc, 0xeb, 0xde, 0x63, 0xaf, 0xab, 0xbb, 0xef, 0x8b, 0x96, 0x7c, 0x0f, 0x0b, 0xc6, 0xf0, 0x1a, 0x03,
    0x0f, 0xa6, 0xb4, 0x38, 0xc5, 0x3c, 0x25, 0xfb, 0xd9, 0xc3, 0x62, 0x54, 0x6f, 0xa0, 0x62, 0xc1, 0x89, 0xad, 0xb8, 0x13,
    0x09, 0x0d, 0xd0, 0x7c, 0x46, 0xc3, 0x3b, 0xb2, 0x8a, 0x3b, 0xa3, 0x30, 0xac, 0x99, 0xd2, 0xaa, 0x5e, 0x94, 0x49, 0x2d,
    0x4b, 0x43, 0x03, 0x1c, 0xde, 0xf7, 0xce, 0x8a, 0x84, 0x80, 0x7f, 0xd8, 0x7f, 0xb6, 0xc7, 0xb9, 0x1b, 0xd2, 0x8f, 0x1d,
    0x6d, 0x1d, 0x23, 0x99, 0x0d, 0xc2, 0x90, 0xc6, 0xd9, 0xe8, 0x4a, 0x78, 0xed, 0x1d, 0x2a, 0x39, 0x23, 0x3c, 0x9b, 0xc5,
    0xb6, 0xe2, 0x30, 0x72, 0x96, 0xc0, 0x5f, 0x3f, 0x7b, 0x2a, 0xcc, 0xd5, 0x08, 0xd9, 0xe9, 0x5a, 0xf5, 0xa6, 0xc6, 0x7e,
    0xc3, 0x60, 0x84, 0x2c, 0x64, 0x8c, 0xca, 0xc0, 0x48, 0x04, 0x73, 0x5f, 0x64, 0x50, 0x33, 0x03, 0x4d, 0x6b, 0x95, 0x2b,
    0x2a, 0xc3, 0xb2, 0xe9, 0x82, 0xd1, 0xb1, 0xc3, 0xeb, 0x05, 0x22, 0xa1, 0x06, 0x0e, 0x76, 0x17, 0xb6, 0xc4, 0x9b, 0x60,
    0x60, 0x44, 0xef, 0x09, 0x7d, 0xc0, 0xef, 0x64, 0x54, 0xe6, 0x15, 0x30, 0x19, 0x4d, 0x69, 0xde, 0x2c, 0x84, 0x56, 0xd2,
    0xa6, 0xb8, 0x84, 0x5d, 0x45, 0x62, 0x06, 0x2c, 0xa0, 0x1a, 0x42, 0xb2, 0xc7, 0x7e, 0x21, 0x51, 0x8c, 0x3c, 0xc0, 0xa9,
    0x5d, 0x5c, 0x34, 0x48, 0x17, 0x45, 0x23, 0x22, 0x3f, 0x5b, 0x8a, 0x08, 0x51, 0x4b, 0x47, 0x68, 0xa7, 0xe6, 0xf7, 0x82,
    0xd0, 0xe1, 0xd0, 0x33, 0x71, 0x6d, 0x94, 0x94, 0xa3, 0x39, 0x2b, 0x78, 0x3e, 0x0c, 0x08, 0xc1, 0xdc, 0x9e, 0x24, 0xb6,
    0x91, 0x02, 0x15, 0xd3, 0x09, 0x03, 0xbb, 0xe5, 0xb7, 0x74, 0x91, 0x94, 0xa2, 0x8a, 0xf3, 0xd1, 0x74, 0x68, 0x5e, 0x81,
    0x3b, 0xf4, 0x9a, 0xe4, 0xa6, 0xd3, 0x70, 0xf5, 0x93, 0xec, 0x92, 0xaa, 0x0c, 0xa6, 0x60, 0x20, 0x46, 0x05, 0x65, 0xf4,
    0x05, 0xa9, 0xca, 0xc7, 0xb6, 0x6c, 0xa2, 0x17, 0xa2, 0x3c, 0xcf, 0x9c, 0x41, 0x6b, 0xd0, 0x09, 0xfc, 0x36, 0xd1, 0x7e,
    0x12, 0xf8, 0x63, 0x31, 0xd6, 0x05, 0xab, 0xc0, 0x0d, 0x88, 0x98, 0xec, 0xe2, 0xaa, 0xe7, 0xe3, 0x82, 0x4e, 0x4f, 0xeb,
    0xd5, 0x83, 0xf1, 0xe4, 0x3d, 0xc9, 0xe1, 0x4c, 0x28, 0xed, 0xb8, 0xab, 0x76, 0xa1, 0x35, 0xf3, 0x75, 0x2d, 0x4c, 0xc8,
    0xa8, 0xdb, 0x49, 0x1e, 0x05, 0x89, 0x1c, 0xd1, 0x10, 0x1f, 0x0e, 0x39, 0x0c, 0x34, 0xd1, 0x91, 0x97, 0x09, 0x96, 0x74,
    0x32, 0xff, 0x14, 0x44, 0x02, 0x00, 0x85, 0x41, 0x9b, 0xf9, 0x1b, 0xf3, 0xe5, 0x1b, 0x62, 0x90, 0x98, 0x43, 0x73, 0xc8,
    0x26, 0xb7, 0x0f, 0x82, 0x43, 0x23, 0x3e, 0xdb, 0xf8, 0xdb, 0x7f, 0x9b, 0x68, 0x44, 0x3a, 0x31, 0x79, 0xa3, 0x3a, 0xe7,
    0x5b, 0x6d, 0xf7, 0xe6, 0xa7, 0xe8, 0x67, 0xdb, 0x83, 0xb6, 0x6d, 0xeb, 0x77, 0xae, 0xed, 0x63, 0x0a, 0x61, 0xc2, 0xda,
    0x80, 0xf9, 0xf9, 0x2f, 0xff, 0x8c, 0xff, 0xff, 0x85, 0x4b, 0x7d, 0xb2, 0xd4, 0x2a, 0x02, 0x5d, 0xb6, 0xeb, 0x71, 0xec,
    0xc3, 0x3b, 0xa1, 0x9a, 0x65, 0x7f, 0x77, 0x27, 0x98, 0xc3, 0x44, 0x0b, 0x80, 0xa2, 0xf2, 0xab, 0x8a, 0x70, 0x00, 0x00,
    0x6d, 0xed, 0x61, 0x08, 0x94, 0x67, 0x8f, 0xda, 0xb2, 0xa8, 0xc6, 0x00, 0xae, 0x36, 0xe6, 0xd3, 0x72, 0x31, 0xed, 0x4d,
    0x1c, 0xcf, 0xc2, 0x1d, 0x84, 0x8a, 0x95, 0x3b, 0x06, 0xa7, 0x48, 0x77, 0x7f, 0x51, 0xfd, 0x4e, 0x31, 0x80, 0xa7, 0x3a,
    0x8f, 0x1d, 0x06, 0x98, 0xec, 0xf4, 0x4a, 0xe5, 0x4f, 0x54, 0xf3, 0xd1, 0xc2, 0x74, 0xbf, 0xad, 0xcc, 0xf3, 0xbd, 0x27,
    0x7f, 0xef, 0x7a, 0x19, 0x53, 0x49, 0xb5, 0x03, 0x01, 0xb3, 0x84, 0x21, 0xa1, 0x5b, 0xe6, 0xf4, 0xd8, 0x5a, 0xa6, 0x49,
    0x45, 0xef, 0xa9, 0x2b, 0x89, 0x0d, 0xbc, 0x66, 0x34, 0x05, 0x31, 0x6e, 0x0d, 0x9b, 0x06, 0x5d, 0x7d, 0xd9, 0x2c, 0x00,
    0x17, 0xab, 0x38, 0x08, 0xea, 0x68, 0x7d, 0x2f, 0xb2, 0x90, 0x1a, 0x8d, 0x4e, 0xf8, 0x93, 0x86, 0xc6, 0x9a, 0x2d, 0xf2,
    0x00, 0x5e, 0x03, 0x92, 0x33, 0x67, 0xd9, 0x3d, 0x57, 0xd1, 0x81, 0xdb, 0x80, 0x37, 0xaf, 0xbf, 0x4e, 0x10, 0x2f, 0xf6,
    0x68, 0x05, 0x9d, 0xee, 0xc2, 0x2d, 0xc7, 0xf4, 0x45, 0xd5, 0xfc, 0xb4, 0x4e, 0x0a, 0x22, 0xf9, 0xc7, 0x67, 0x59, 0x31,
    0xc7, 0x1e, 0xae, 0x0a, 0xca, 0xf0, 0x65, 0xc2, 0x27, 0x64, 0xa2, 0x45, 0x1a, 0x8b, 0xf6, 0x7c, 0x35, 0x87, 0x62, 0x3b,
    0x98, 0xe8, 0x63, 0xf5, 0x40, 0x08, 0x08, 0x62, 0x31, 0xdb, 0x42, 0x24, 0xab, 0x4a, 0x7c, 0xa0, 0x3b, 0xf3, 0x4d, 0x62,
    0xba, 0xa8, 0x8b, 0x6d, 0x17, 0x59, 0xa6, 0x3e, 0x3b, 0x82, 0xbd, 0xe3, 0x06, 0x3f, 0x47, 0xf0, 0x01, 0x2f, 0xda, 0xe2,
    0x0b, 0x07, 0xca, 0x1d, 0xfe, 0x81, 0xce, 0x59, 0x49, 0x45, 0xa7, 0x96, 0xb0, 0x76, 0x9d, 0x88, 0x1b, 0x54, 0x44, 0xb4,
    0xe5, 0xaa, 0xa7, 0x55, 0xcc, 0x6f, 0xaa, 0x53, 0xa7, 0xa1, 0x99, 0xc4, 0x05, 0xbe, 0x5e, 0xe8, 0xab, 0x88, 0xdb, 0xc8,
    0x7f, 0x8a, 0xfa, 0x0a, 0xab, 0xb9, 0x38, 0xab, 0xdf, 0x6b, 0xb3, 0x6f, 0xd1, 0x46, 0x4d, 0x7a, 0x21, 0xaf, 0x0b, 0xc9,
    0x2e, 0x56, 0x29, 0x2a, 0xe3, 0xab, 0x5f, 0x1c, 0xe6, 0xd9, 0xe5, 0x8c, 0xe4, 0xd3, 0xb6, 0xe8, 0x29, 0xfe, 0x87, 0x62,
    0xf6, 0x35, 0x4d, 0xa1, 0x44, 0xaf, 0x35, 0x52, 0xc9, 0xc6, 0x2a, 0x0e, 0x4d, 0x83, 0x21, 0xb9, 0x3f, 0x09, 0xe8, 0xca,
    0x68, 0xec, 0xca, 0x91, 0xc6, 0x7a, 0x17, 0x4a, 0x59, 0x2a, 0x5c, 0x91, 0xc2, 0x17, 0x22, 0xdc, 0x86, 0x7d, 0xed, 0xa2,
    0xf7, 0x52, 0xf6, 0xbb, 0x50, 0x34, 0xed, 0x3b, 0x1b, 0xa5, 0x32, 0xb8, 0x9b, 0x49, 0xd6, 0x8b, 0xb6, 0xef, 0xf3, 0xb3,
    0x7c, 0x47, 0x0d, 0xdc, 0xa1, 0x2d, 0xcf, 0xe0, 0x24, 0x18, 0x03, 0x71, 0x4f, 0x85, 0x1d, 0x87, 0x16, 0xab, 0x62, 0x0e,
    0x8d, 0x44, 0x82, 0xd2, 0x49, 0xfb, 0xf4, 0x3c, 0x9e, 0xc8, 0x61, 0xcf, 0x88, 0x71, 0xf2, 0x58, 0x4c, 0x52, 0x72, 0x36,
    0x6d, 0x9b, 0xfe, 0x34, 0xb7, 0x35, 0x4b, 0x94, 0xbd, 0x8f, 0xd7, 0x2e, 0xec, 0x95, 0x89, 0x32, 0x1e, 0x4a, 0xd8, 0xb3,
    0x1c, 0x2e, 0x4d, 0xa4, 0xa4, 0xf0, 0x11, 0x82, 0xa6, 0xcf, 0x0c, 0x46, 0xe4, 0x87, 0x37, 0x03, 0xa2, 0xe7, 0xd0, 0xea,
    0x56, 0xd9, 0x9d, 0xe7, 0x63, 0x2a, 0x5e, 0xee, 0xfb, 0xd1, 0x3b, 0x42, 0xa5, 0xc2, 0xcd, 0x71, 0xcf, 0x9d, 0x23, 0xb8,
    0xc0, 0xba, 0x6e, 0x77, 0xa4, 0x9c, 0x40, 0xb4, 0x46, 0x9a, 0xbf, 0x00, 0x1b, 0xd5, 0x75, 0x43, 0xd0, 0x32, 0x4c, 0x33,
    0xce, 0x47, 0xd5, 0xba, 0x1b, 0x3b, 0x9c, 0x8d, 0x7d, 0xba, 0x40, 0xd7, 0x50, 0x25, 0x14, 0x2a, 0xc6, 0x81, 0x98, 0xa3,
    0x3c, 0xb3, 0x59, 0x02, 0x9f, 0x6a, 0x10, 0x35, 0x09, 0xc4, 0x84, 0x2e, 0x9a, 0x7e, 0x5c, 0x7d, 0x18, 0xa3, 0xce, 0x43,
    0x71, 0xb7, 0xf8, 0xa1, 0xa6, 0x4a, 0x8e, 0x91, 0x80, 0xf8, 0x24, 0xa9, 0x54, 0x58, 0xf7, 0xa7, 0x57, 0x55, 0x20, 0x02,
    0xe8, 0x72, 0x67, 0x55, 0x2c, 0x2e, 0x8f, 0x25, 0xec, 0xd5, 0x93, 0x28, 0x2a, 0xc9, 0xa1, 0x1f, 0x9e, 0x8c, 0x81, 0x28,
    0x02, 0x5f, 0x49, 0x50, 0x58, 0x1c, 0xf3, 0x51, 0x2f, 0x74, 0xe0, 0x4c, 0x90, 0xc0, 0x8a, 0x05, 0xe4, 0xb1, 0xa7, 0xe7,
    0x55, 0xaa, 0x62, 0x4b, 0x95, 0x36, 0xb1, 0x2d, 0x5a, 0x0e, 0x2b, 0x85, 0xbb, 0x52, 0x02, 0x73, 0xb6, 0x55, 0xa2, 0x70,
    0x57, 0x56, 0x73, 0x05, 0x38, 0x69, 0x49, 0x2e, 0x15, 0xd8, 0x27, 0x61, 0xa7, 0xae, 0x4b, 0x53, 0xfe, 0xd2, 0xf9, 0xd9,
    0xa6, 0x59, 0xb3, 0xfc, 0x47, 0x52, 0xee, 0xae, 0xe3, 0xa0, 0x59, 0xeb, 0x89, 0xa5, 0x58, 0x58, 0xab, 0x56, 0x9c, 0x09,
    0x7e, 0xdc, 0xce, 0x28, 0x07, 0x67, 0x24, 0xe0, 0xee, 0x65, 0x52, 0x6b, 0xac, 0x5f, 0x3a, 0xa5, 0x5a, 0xa8, 0x40, 0x4b,
    0xe0, 0x7f, 0xea, 0xe8, 0xe0, 0xaa, 0xcf, 0xb0, 0x64, 0x4e, 0x4d, 0x06, 0x7a, 0x84, 0x36, 0xcf, 0x8a, 0x74, 0x7e, 0x76,
    0xc6, 0x8a, 0x15, 0x23, 0x2b, 0x51, 0xa5, 0xcd, 0x0d, 0xe6, 0xab, 0xf3, 0x3a, 0x38, 0x70, 0xa8, 0xdb, 0x10, 0x1f, 0xb6,
    0x7b, 0xe8, 0xd6, 0x75, 0x58, 0x68, 0xb4, 0xc7, 0x4a, 0x73, 0xb0, 0x3a, 0x4c, 0x98, 0x24, 0xca, 0xae, 0xee, 0x4b, 0x8b,
    0x18, 0xa6, 0x43, 0xbd, 0x20, 0xdf, 0xad, 0x61, 0x61, 0xf4, 0x78, 0x3a, 0xe2, 0x19, 0xef, 0xc0, 0x1c, 0xfe, 0x71, 0xe0,
    0xce, 0xb1, 0x9b, 0x13, 0xe0, 0x97, 0x7b, 0x2f, 0x76, 0x79, 0xac, 0x7c, 0xd4, 0xfb, 0xf9, 0x2f, 0xff, 0x97, 0x69, 0xf3,
    0xcf, 0x7f, 0xf9, 0x7f, 0xfa, 0xe7, 0x9f, 0xf5, 0xcf, 0xbf, 0x48, 0x65, 0x75, 0x53, 0xfe, 0xdd, 0x92, 0x7f, 0x1f, 0xc8,
    0xbf, 0x1f, 0xf3, 0xdf, 0xe7, 0xd2, 0xfe, 0x4a, 0xfe, 0x7d, 0x2e, 0xbd, 0xaf, 0xe4, 0x5f, 0xb8, 0xba, 0xe8, 0x00, 0x81,
    0xd8, 0x88, 0xa6, 0x0d, 0x8f, 0x5b, 0x78, 0x24, 0x71, 0xe4, 0xe9, 0xb9, 0x4c, 0xf0, 0x4a, 0xfe, 0x85, 0x27, 0x8c, 0xbe,
    0x86, 0x05, 0xe9, 0xf7, 0x8e, 0x1b, 0x8c, 0xbe, 0x79, 0xb1, 0xfb, 0x6a, 0x4f, 0x71, 0x62, 0xb0, 0x23, 0x45, 0x4b, 0x86,
    0x38, 0xfc, 0xd1, 0x86, 0x34, 0x7c, 0xf2, 0xc6, 0xef, 0x64, 0x2e, 0x19, 0xbf, 0x9a, 0xec, 0x93, 0x69, 0x42, 0xeb, 0xd2,
    0x53, 0xcf, 0x71, 0xe2, 0x1c, 0x8b, 0x0c, 0x86, 0xdd, 0x39, 0x69, 0x5c, 0x04, 0xab, 0x8c, 0xd2, 0xa2, 0x6e, 0xe1, 0xc4,
    0xd5, 0x1f, 0xa4, 0x49, 0x67, 0x6a, 0x71, 0x7a, 0xb1, 0xf3, 0xea, 0xc9, 0x8e, 0xa2, 0x24, 0x01, 0x45, 0x67, 0x71, 0xef,
    0x09, 0xd9, 0x08, 0x2b, 0x7e, 0x22, 0xb6, 0x3b, 0xc0, 0x60, 0xe4, 0x9c, 0x57, 0x3b, 0xdd, 0xde, 0xab, 0xa7, 0xbb, 0x2f,
    0x4e, 0x98, 0x18, 0x72, 0xca, 0x4d, 0x78, 0x9e, 0x81, 0xd9, 0x1a, 0x98, 0x07, 0x03, 0xf3, 0x71, 0x03, 0x73, 0x1f, 0x5d,
    0x51, 0x32, 0xee, 0x9b, 0xcf, 0xbf, 0xa0, 0x8d, 0x98, 0x4b, 0xb1, 0x0b, 0x26, 0x65, 0x97, 0x19, 0x5d, 0x56, 0x3f, 0xbe,
    0x7a, 0x36, 0x66, 0xb7, 0x07, 0x9f, 0xcc, 0xc8, 0xed, 0xe8, 0x5c, 0xe0, 0xcf, 0x87, 0x75, 0x8e, 0x48, 0xc2, 0xa6, 0xf1,
    0x41, 0x5d, 0x42, 0x31, 0xa3, 0xdd, 0x97, 0xe6, 0x4b, 0x39, 0xde, 0x37, 0xcc, 0x67, 0xeb, 0xb5, 0xc7, 0xaf, 0x7a, 0x18,
    0x99, 0x32, 0x2e, 0x9f, 0x9c, 0xd1, 0xeb, 0xc1, 0xf8, 0x6f, 0x1b, 0xde, 0x2b, 0x88, 0x67, 0x26, 0x1e, 0x27, 0x6f, 0xff,
    0xe3, 0xed, 0xbf, 0xe5, 0xd2, 0x7f, 0xca, 0x58, 0xd5, 0x03, 0xa0, 0x3f, 0xd7, 0x33, 0x26, 0x3d, 0xa5, 0x6f, 0xeb, 0xef,
    0x02, 0x4b, 0x05, 0x18, 0xe7, 0x1e, 0x5a, 0x9a, 0x26, 0x96, 0x59, 0x1e, 0x9a, 0x36, 0xf4, 0x19, 0x16, 0x80, 0xb9, 0x79,
    0xd9, 0x01, 0x42, 0xca, 0xa4, 0x40, 0x47, 0xc7, 0xda, 0x90, 0x64, 0x93, 0x76, 0x9a, 0x09, 0x88, 0x2c, 0x71, 0x2b, 0xb6,
    0x5d, 0x41, 0x53, 0x66, 0xd8, 0x36, 0x73, 0xd7, 0xcb, 0x9a, 0x85, 0x68, 0xc4, 0x7f, 0x80, 0xc4, 0x32, 0x88, 0x32, 0xcc,
    0xf5, 0xbd, 0xfb, 0xa4, 0xc9, 0x90, 0x9d, 0xbc, 0x5c, 0xc1, 0x38, 0xef, 0x73, 0x05, 0xdd, 0x76, 0x5d, 0x23, 0xa4, 0x7c,
    0xd5, 0x73, 0xb8, 0xeb, 0xa1, 0x9a, 0xc7, 0xa8, 0x27, 0xd5, 0xf7, 0x9e, 0x4e, 0x05, 0xa2, 0xdc, 0xb4, 0x0b, 0xa6, 0x00,
    0xb3, 0xb2, 0x1a, 0x12, 0xc4, 0xac, 0x6a, 0xe7, 0x87, 0x71, 0x46, 0x16, 0x1c, 0x23, 0x71, 0x4e, 0xc7, 0x65, 0x9c, 0x45,
    0xc3, 0xe1, 0x50, 0x20, 0x86, 0x30, 0x84, 0x51, 0x74, 0x29, 0x3c, 0xd8, 0x3b, 0x65, 0x42, 0x3a, 0x64, 0x49, 0xed, 0x2c,
    0x8b, 0x1a, 0x0e, 0x22, 0x86, 0x40, 0x78, 0xea, 0x98, 0x18, 0xf5, 0xd2, 0xa4, 0xd7, 0x1f, 0x98, 0x6b, 0x13, 0x60, 0xfc,
    0xc8, 0x5c, 0x9a, 0x9b, 0x7e, 0x5f, 0x50, 0xb1, 0xd5, 0x55, 0x36, 0x32, 0x0d, 0x42, 0xbc, 0x4e, 0x11, 0x8d, 0x2c, 0x24,
    0x75, 0x9a, 0xd3, 0xd6, 0x95, 0x05, 0xfe, 0x50, 0xba, 0xb1, 0xcb, 0x9e, 0x94, 0x50, 0x46, 0x12, 0xd6, 0xaf, 0xe7, 0x48,
    0x85, 0xeb, 0xb5, 0xaa, 0xc6, 0x62, 0xb3, 0x5e, 0x5f, 0xef, 0x71, 0x30, 0x19, 0x06, 0x9c, 0xbd, 0xb0, 0xac, 0x1c, 0xc6,
    0x08, 0x1d, 0xdb, 0xa9, 0xae, 0x0d, 0x0f, 0xe1, 0x73, 0x7a, 0xdd, 0xfd, 0xbd, 0x83, 0x43, 0x4d, 0xdc, 0x11, 0x98, 0x21,
    0xa3, 0xbb, 0x46, 0x44, 0xb6, 0xf6, 0xdc, 0x57, 0x7f, 0x7a, 0x80, 0xd8, 0x74, 0xb7, 0x3f, 0x88, 0xec, 0xda, 0x21, 0xc3,
    0xb4, 0x47, 0x8a, 0xc4, 0x0d, 0x2b, 0x29, 0xe3, 0xab, 0x47, 0x8a, 0x19, 0x36, 0xb1, 0x7d, 0x2f, 0x99, 0x98, 0xe8, 0x83,
    0x72, 0x98, 0xbf, 0xe9, 0xc3, 0xd4, 0x95, 0xf9, 0x85, 0x5c, 0x3a, 0x90, 0x33, 0xc3, 0x28, 0xbe, 0x54, 0x7f, 0x1a, 0x95,
    0x43, 0x90, 0xb9, 0x9e, 0x23, 0xc2, 0x54, 0xdc, 0x4a, 0xe1, 0x5f, 0x24, 0x24, 0x28, 0x63, 0x71, 0xc4, 0x65, 0x87, 0x2f,
    0xcd, 0x48, 0x3f, 0x4e, 0x38, 0xcc, 0x6d, 0x72, 0xb9, 0x75, 0x77, 0xe6, 0xbf, 0x3e, 0x64, 0xe6, 0x16, 0x69, 0x5f, 0xdf,
    0xb8, 0x99, 0x40, 0x73, 0xd7, 0xdf, 0x73, 0xe8, 0xad, 0xb7, 0x87, 0xe4, 0xf6, 0xf6, 0x41, 0x9d, 0x33, 0xf6, 0x5e, 0x8b,
    0x99, 0x40, 0x0e, 0xa1, 0x65, 0xb3, 0xa8, 0x6f, 0x7e, 0xfc, 0xd1, 0xbc, 0xfe, 0xfa, 0xf0, 0x70, 0xdf, 0xdc, 0xbf, 0x56,
    0xd4, 0x6e, 0x5e, 0xaf, 0xe0, 0x22, 0xac, 0xb8, 0x44, 0xcc, 0x67, 0xd1, 0xed, 0x9c, 0xe9, 0xad, 0xdb, 0x22, 0x59, 0xd7,
    0xb4, 0xb0, 0x47, 0xfe, 0x8c, 0x58, 0x29, 0x92, 0x54, 0x70, 0x4d, 0x2e, 0x4e, 0xf4, 0x1a, 0xf2, 0x7a, 0xf2, 0xc9, 0x15,
    0x9e, 0x8f, 0x37, 0x1e, 0xb4, 0x93, 0x0a, 0x6e, 0xcd, 0xc4, 0x9e, 0xac, 0xef, 0xbd, 0x6b, 0x55, 0xbf, 0x45, 0xb6, 0x29,
    0x10, 0xb7, 0x75, 0x07, 0x6f, 0x3d, 0x15, 0x3c, 0x6e, 0x37, 0xaf, 0x5b, 0x8a, 0xed, 0x0f, 0xc7, 0xf1, 0x28, 0x1f, 0x27,
    0x72, 0x60, 0xe2, 0x08, 0xe1, 0x31, 0x84, 0x9b, 0xb6, 0x57, 0x8f, 0xe7, 0xbc, 0x07, 0x12, 0xf5, 0xbb, 0xca, 0xd8, 0x5e,
    0x99, 0xd2, 0xa2, 0x48, 0xc4, 0x12, 0x0d, 0xf7, 0xda, 0x58, 0x0f, 0x71, 0x65, 0xaa, 0x82, 0x99, 0x54, 0x58, 0x13, 0x51,
    0xc4, 0x86, 0x1a, 0xa4, 0xf1, 0x6d, 0x7a, 0x58, 0x97, 0xe4, 0x69, 0x0d, 0x0c, 0x78, 0x30, 0x39, 0xa6, 0x46, 0x1f, 0xe9,
    0x24, 0x5c, 0xe6, 0x28, 0x39, 0x36, 0x5f, 0xc0, 0x86, 0xc1, 0x88, 0xbe, 0x7e, 0xb6, 0x77, 0xff, 0xda, 0xb5, 0xdd, 0xbc,
    0xa6, 0x39, 0xfd, 0xf9, 0xcf, 0xe2, 0x30, 0x37, 0xf4, 0x9f, 0x63, 0x45, 0x40, 0xec, 0xf0, 0xbd, 0xf7, 0xb3, 0x01, 0xf5,
    0x78, 0x85, 0x0d, 0x38, 0x77, 0x36, 0xe0, 0x7e, 0xd4, 0x6b, 0x0b, 0x41, 0xbd, 0xbe, 0xc7, 0xaf, 0x2e, 0x03, 0x11, 0xa4,
    0x76, 0x74, 0x89, 0xc5, 0x6a, 0x5e, 0x1e, 0x55, 0xad, 0x28, 0x4c, 0xb1, 0xf7, 0x17, 0xb6, 0x9e, 0x0e, 0x27, 0x69, 0x0e,
    0xfe, 0x54, 0x66, 0xdd, 0x3c, 0x78, 0x88, 0x44, 0xce, 0xbb, 0x8f, 0x59, 0xb7, 0x1f, 0x00, 0x7f, 0xa7, 0x00, 0x00, 0x7c,
    0xb8, 0xd1, 0xae, 0x35, 0x05, 0x09, 0x80, 0xf2, 0x94, 0xce, 0x6e, 0x3a, 0x30, 0xb3, 0x3e, 0x28, 0x30, 0xd3, 0x36, 0xd6,
    0xe9, 0xd1, 0x3a, 0x43, 0x24, 0x85, 0xc1, 0x18, 0x84, 0x2e, 0x2a, 0x0e, 0x43, 0xab, 0x45, 0xec, 0x20, 0x42, 0x4d, 0xbd,
    0x25, 0xb2, 0x5e, 0x73, 0x3f, 0xb0, 0x8d, 0xec, 0xf5, 0x9a, 0x8b, 0x68, 0x62, 0xc2, 0xed, 0x30, 0xb3, 0xf9, 0x49, 0xad,
    0x0e, 0xa6, 0xd2, 0xf5, 0xd0, 0x72, 0xe8, 0x1a, 0xb0, 0xc4, 0xfe, 0x50, 0xee, 0x8f, 0x3c, 0x96, 0x4a, 0x6e, 0xd4, 0x85,
    0xef, 0x0f, 0xbf, 0xcf, 0x93, 0x2c, 0x22, 0x83, 0xfa, 0xc4, 0x8a, 0x93, 0x73, 0x3d, 0x3b, 0xf4, 0x1e, 0x0b, 0x9a, 0xb3,
    0x3f, 0xdc, 0xf9, 0xe6, 0x70, 0xef, 0x70, 0xf7, 0xe0, 0x70, 0x77, 0x38, 0x9a, 0x97, 0x6a, 0x4f, 0x14, 0x85, 0x42, 0xfc,
    0x95, 0x1d, 0xfa, 0x7b, 0x33, 0x27, 0x6c, 0xf8, 0x72, 0xa1, 0x41, 0xf9, 0xae, 0x22, 0xb7, 0x3f, 0x7c, 0xbc, 0x77, 0xb8,
    0xb7, 0x7b, 0x00, 0x19, 0xf1, 0x6b, 0x23, 0xeb, 0xef, 0x71, 0xed, 0x45, 0x3c, 0x65, 0xa9, 0x0e, 0x86, 0x2d, 0x5f, 0xe1,
    0x9b, 0x40, 0x24, 0xc6, 0x49, 0x98, 0xbf, 0x8f, 0x19, 0xb2, 0x9a, 0x74, 0x6c, 0xba, 0x5f, 0xb3, 0xfb, 0xfe, 0xb5, 0xdf,
    0x06, 0x94, 0x0c, 0x30, 0xb7, 0xef, 0x2a, 0x7f, 0x03, 0xa4, 0x41, 0x4e, 0x12, 0x60, 0x51, 0xb7, 0x2a, 0xde, 0x19, 0xd9,
    0x95, 0x71, 0x91, 0x38, 0xd2, 0xc6, 0x97, 0xc7, 0x4a, 0x2b, 0xef, 0xb8, 0xfb, 0x8d, 0x0b, 0x8f, 0xe2, 0xa1, 0x26, 0x16,
    0x70, 0x9d, 0x43, 0xa9, 0x8c, 0xab, 0xb8, 0x6a, 0x9d, 0xb9, 0xb7, 0xec, 0x85, 0x29, 0x92, 0xf1, 0x50, 0xbb, 0x4f, 0x2a,
    0x05, 0x66, 0xeb, 0x12, 0x68, 0x3c, 0x64, 0xf3, 0xc9, 0x48, 0x76, 0x40, 0x2b, 0xc4, 0xe0, 0x85, 0x6a, 0x06, 0xd4, 0x5f,
    0xdf, 0xbf, 0xf6, 0xdd, 0xf0, 0xe0, 0x5f, 0x25, 0x97, 0xf1, 0x38, 0xda, 0xec, 0xdf, 0x98, 0xbf, 0xfd, 0xf7, 0x93, 0xd7,
    0x32, 0xa3, 0x96, 0xae, 0x57, 0xcc, 0xa9, 0x1d, 0x27, 0x94, 0x1e, 0x04, 0x4b, 0x51, 0xdb, 0xd0, 0xf7, 0x5a, 0xec, 0x45,
    0x2e, 0x15, 0x78, 0xd6, 0xb9, 0x11, 0x58, 0xea, 0x9e, 0xf0, 0x7b, 0x69, 0xca, 0xd4, 0xfc, 0xe6, 0x37, 0x26, 0x1d, 0x66,
    0xb4, 0x0a, 0xf7, 0xaf, 0x39, 0x67, 0x3a, 0x2c, 0x3e, 0xd9, 0x00, 0x32, 0xeb, 0xa6, 0x79, 0xfe, 0xec, 0xb3, 0xce, 0xf3,
    0xcc, 0x5e, 0xf6, 0x5b, 0xb3, 0x21, 0x73, 0x4b, 0x3d, 0x7c, 0x19, 0x5d, 0x36, 0x33, 0x26, 0x6d, 0x67, 0x6f, 0xdb, 0x30,
    0xe5, 0xe3, 0xee, 0x24, 0x5a, 0x4d, 0x5f, 0x31, 0x8d, 0x74, 0xb8, 0x79, 0x8e, 0x5c, 0x98, 0x79, 0x1c, 0xca, 0x6a, 0x14,
    0xc0, 0xd0, 0xce, 0x79, 0xea, 0x84, 0x8d, 0x0d, 0x85, 0xfa, 0x8d, 0x38, 0xaf, 0xab, 0x38, 0xb7, 0x18, 0xb4, 0xa5, 0xf9,
    0x25, 0x2c, 0x74, 0xc2, 0x16, 0x80, 0x7e, 0x72, 0xa3, 0xef, 0x46, 0x31, 0x67, 0x59, 0x46, 0x7b, 0x96, 0x33, 0xe2, 0x3f,
    0xd1, 0x13, 0x1e, 0x80, 0xb7, 0xeb, 0xf8, 0x32, 0xfe, 0x2d, 0xab, 0xf8, 0xee, 0x13, 0x50, 0x1a, 0xdc, 0x0b, 0x96, 0xa2,
    0xd1, 0xbe, 0x6d, 0x10, 0xba, 0x4e, 0xc6, 0x3c, 0xe2, 0x3c, 0x8b, 0xb3, 0x51, 0x62, 0xc3, 0x61, 0xa7, 0x73, 0x04, 0x79,
    0x2b, 0x30, 0x94, 0xf6, 0x2e, 0x6a, 0x71, 0x3a, 0x59, 0x01, 0x88, 0xd6, 0x93, 0x6a, 0x6a, 0xb7, 0x3e, 0x79, 0x18, 0x40,
    0x3b, 0xdb, 0xc6, 0xf3, 0x5a, 0xe1, 0x92, 0x14, 0x50, 0x4e, 0xe4, 0x19, 0xfc, 0x36, 0x3d, 0x4a, 0x79, 0xd0, 0x78, 0xd3,
    0x7b, 0xed, 0xec, 0x16, 0x79, 0x2d, 0xed, 0x6b, 0xf0, 0xab, 0x36, 0x5d, 0x56, 0x33, 0xdf, 0xbf, 0xe3, 0x52, 0xa6, 0x78,
    0xa8, 0x37, 0x15, 0x3e, 0x32, 0x9b, 0x5a, 0xac, 0x81, 0x91, 0xb8, 0x87, 0x3d, 0xb3, 0xfa, 0x72, 0x22, 0x97, 0x4a, 0xb9,
    0xe0, 0xdf, 0xfe, 0x3f, 0x44, 0x14, 0x16, 0x85, 0xad, 0x5c, 0xbb, 0xe9, 0x85, 0x51, 0x51, 0x79, 0x95, 0x84, 0x41, 0x5c,
    0xed, 0x70, 0x92, 0x97, 0xbb, 0x08, 0x47, 0x22, 0x78, 0xa1, 0x45, 0x27, 0x6b, 0x0b, 0xd9, 0x8f, 0x3b, 0x24, 0x80, 0xe8,
    0xf8, 0xad, 0x96, 0xda, 0xe1, 0x4f, 0x0a, 0xa4, 0x07, 0xee, 0x76, 0x14, 0xa7, 0x69, 0x75, 0xb4, 0x75, 0xbc, 0x82, 0x2d,
    0xb6, 0xe8, 0x07, 0x20, 0x0f, 0x56, 0x81, 0x94, 0x1e, 0x64, 0x29, 0xa8, 0x2f, 0xe7, 0xc9, 0x8c, 0x07, 0x13, 0x05, 0xfd,
    0xf6, 0x27, 0x54, 0x54, 0xfe, 0x24, 0x7a, 0x1f, 0x9a, 0x8d, 0xe1, 0x56, 0x5f, 0x72, 0x19, 0xde, 0x55, 0xe1, 0x91, 0xfc,
    0xa6, 0x3f, 0xc0, 0x60, 0xa6, 0xcd, 0x9b, 0x4f, 0x9f, 0xf8, 0x53, 0x0e, 0xf1, 0xab, 0x6e, 0x67, 0x73, 0x89, 0xa5, 0x16,
    0x7c, 0x17, 0xb6, 0xea, 0x7f, 0xbb, 0xc0, 0x2a, 0x68, 0xe1, 0xb2, 0xc1, 0xa3, 0xb7, 0xcb, 0x68, 0x05, 0x17, 0x67, 0xd5,
    0xd9, 0x5a, 0xd3, 0xb5, 0xc0, 0xc6, 0x0f, 0x60, 0xf7, 0xd8, 0xd7, 0x7f, 0x17, 0xa0, 0x82, 0x35, 0x28, 0xa6, 0x2e, 0x87,
    0x52, 0x3c, 0x98, 0x3c, 0x9f, 0xc8, 0x3d, 0x30, 0x4c, 0x64, 0x61, 0x8b, 0xe6, 0xd5, 0x34, 0x92, 0x50, 0x96, 0x4d, 0xbd,
    0x7e, 0x83, 0x70, 0x25, 0x37, 0x29, 0xe2, 0x93, 0x14, 0xfa, 0x39, 0x2f, 0x6d, 0x17, 0x58, 0xfb, 0x9e, 0x6b, 0x57, 0x30,
    0x48, 0x63, 0xd3, 0x13, 0xa9, 0x7a, 0xf0, 0x06, 0x4f, 0x77, 0x58, 0xdb, 0x1c, 0x0c, 0x91, 0xc0, 0xfb, 0x64, 0xc4, 0x52,
    0x77, 0x07, 0x58, 0xda, 0xa5, 0x02, 0x1e, 0x00, 0x9f, 0x5e, 0xf1, 0xd8, 0xb6, 0x03, 0xa7, 0x4d, 0xe1, 0x84, 0x24, 0xc9,
    0x89, 0x3b, 0x74, 0xeb, 0x4e, 0x19, 0x5c, 0x79, 0x09, 0x06, 0xc8, 0xdd, 0xc8, 0xb1, 0x3d, 0x61, 0xd1, 0xce, 0x2a, 0x7b,
    0x3a, 0x4d, 0x30, 0x8c, 0xac, 0x4a, 0x49, 0x44, 0x12, 0xcc, 0x26, 0x7d, 0x4b, 0x41, 0xc6, 0x6d, 0x63, 0x03, 0x5f, 0x3e,
    0xa0, 0x97, 0x96, 0x5e, 0x2a, 0xd5, 0x02, 0xb8, 0x98, 0x38, 0xe8, 0x57, 0xbf, 0x89, 0xa6, 0x1d, 0x89, 0xe4, 0xa0, 0x68,
    0x99, 0x42, 0xd2, 0x2c, 0x9b, 0x61, 0x55, 0x37, 0x72, 0x3c, 0x37, 0xf9, 0x84, 0x42, 0xc6, 0x24, 0x56, 0xcc, 0xd6, 0xd1,
    0x71, 0x67, 0x64, 0x70, 0xb7, 0x6c, 0xd1, 0x18, 0x58, 0x5f, 0x0c, 0x3a, 0xb2, 0xc7, 0x12, 0x52, 0x59, 0x0d, 0x8e, 0xfa,
    0x8d, 0xcc, 0x0b, 0xab, 0x28, 0x64, 0xa9, 0xdb, 0xd3, 0x8f, 0x3e, 0x69, 0x82, 0x5c, 0xda, 0x94, 0x27, 0xe4, 0xb4, 0xf6,
    0x63, 0x8b, 0xbf, 0x71, 0x3d, 0x7c, 0x23, 0x82, 0xeb, 0xf8, 0xcb, 0x5c, 0x79, 0x25, 0x8c, 0x83, 0xa0, 0x35, 0x61, 0x7a,
    0xdd, 0xc0, 0xb0, 0xf8, 0x28, 0x94, 0x70, 0xd1, 0x48, 0x7b, 0x66, 0xd6, 0xa5, 0x8b, 0xd8, 0x40, 0x9e, 0x99, 0xac, 0x8d,
    0x54, 0x64, 0x86, 0xd3, 0x64, 0x3c, 0x8e, 0x33, 0x4c, 0xfc, 0x41, 0x47, 0xc6, 0x04, 0x30, 0xd4, 0x1c, 0x7f, 0xe3, 0x0a,
    0x90, 0x8f, 0xf3, 0x3c, 0x8d, 0x6d, 0xe6, 0x67, 0x5e, 0x19, 0x0e, 0x05, 0x08, 0x20, 0xdc, 0xd6, 0x0d, 0x85, 0x8c, 0x08,
    0xd6, 0x65, 0x08, 0x2e, 0x11, 0x2c, 0x01, 0x35, 0x3e, 0xdb, 0x5e, 0x48, 0xc2, 0xf6, 0x45, 0x71, 0xf3, 0xce, 0xa4, 0x8c,
    0xfa, 0xe1, 0x74, 0x2a, 0x1e, 0xd0, 0x49, 0xcd, 0x03, 0x12, 0xc9, 0xbf, 0x43, 0x6d, 0xe4, 0x31, 0x0d, 0x9c, 0xcc, 0x23,
    0x57, 0x58, 0x51, 0x97, 0x03, 0x26, 0xa6, 0x93, 0xa6, 0x29, 0x70, 0x2e, 0x37, 0x2d, 0x6b, 0x5a, 0x2c, 0xd7, 0x64, 0x51,
    0xe0, 0x7a, 0x6e, 0x53, 0xd8, 0x37, 0xf2, 0xc7, 0x25, 0xcb, 0x77, 0x81, 0x35, 0x35, 0x93, 0xa5, 0xdc, 0xd5, 0xb2, 0x98,
    0x65, 0x25, 0xfc, 0x23, 0x45, 0xea, 0xf2, 0xea, 0x1d, 0x29, 0xac, 0xe2, 0xf9, 0x8e, 0x14, 0xf6, 0x97, 0x64, 0x91, 0xdd,
    0x58, 0xd5, 0x27, 0x8e, 0xdf, 0x57, 0x79, 0x16, 0x79, 0x3d, 0xd7, 0xa2, 0x53, 0xbf, 0x2d, 0x18, 0x31, 0x85, 0x8a, 0x2f,
    0xa5, 0x66, 0x58, 0xeb, 0x83, 0xbc, 0xc6, 0xa2, 0xba, 0x14, 0x54, 0xa8, 0x6e, 0x80, 0x23, 0x8f, 0xd4, 0xae, 0x5d, 0xeb,
    0x47, 0x1f, 0x85, 0x13, 0x4a, 0x38, 0xfa, 0xe0, 0xd6, 0x69, 0x83, 0x37, 0x60, 0x44, 0xf1, 0xcb, 0x79, 0x2c, 0x62, 0xc5,
    0x83, 0x05, 0xa4, 0x09, 0xf9, 0x1c, 0x0a, 0xd6, 0x50, 0x6f, 0xe0, 0x2b, 0x63, 0x5f, 0xca, 0x89, 0x1a, 0xf4, 0x2e, 0x7c,
    0xcd, 0x47, 0xc6, 0xb9, 0xc4, 0x2d, 0xbe, 0x7c, 0x4a, 0x86, 0x44, 0x23, 0x97, 0x59, 0xf0, 0x6a, 0xe5, 0xd7, 0xf1, 0x65,
    0xb4, 0x3f, 0x5c, 0x4c, 0xa2, 0x47, 0xad, 0xe2, 0xfa, 0xb3, 0x63, 0x0e, 0x94, 0x71, 0x2c, 0xf3, 0x41, 0xb8, 0xa4, 0x9a,
    0x87, 0xbf, 0x32, 0x6b, 0x84, 0xc6, 0xbe, 0x88, 0x84, 0x3e, 0xb2, 0xb3, 0x99, 0x21, 0x1e, 0x27, 0x2e, 0x01, 0xd0, 0x09,
    0x5e, 0xce, 0x67, 0xa7, 0x48, 0xca, 0x19, 0xe5, 0xb0, 0xa7, 0xf4, 0xb2, 0x22, 0x45, 0x8f, 0x0d, 0x3f, 0x4a, 0x43, 0x8f,
    0xdd, 0x85, 0xb1, 0x58, 0x47, 0x83, 0x99, 0xea, 0xc8, 0x4d, 0x1b, 0xf5, 0x8f, 0x83, 0xc2, 0x5e, 0xc1, 0x73, 0x35, 0xc8,
    0x46, 0xa9, 0x25, 0xe3, 0x2a, 0x72, 0xca, 0x26, 0xd5, 0xdf, 0x95, 0xd5, 0xb6, 0xfd, 0xe1, 0x8b, 0xbd, 0xa7, 0x7b, 0x2e,
    0xd9, 0x3f, 0x91, 0x3c, 0x14, 0xeb, 0x50, 0x72, 0xf6, 0x0a, 0x4e, 0x09, 0xcb, 0xf7, 0x9a, 0xa3, 0xef, 0x5f, 0xcf, 0x20,
    0x34, 0x03, 0xe3, 0xca, 0xa0, 0xb3, 0xbe, 0xcf, 0xa9, 0x9b, 0xf8, 0xe6, 0xb6, 0xf9, 0x5f, 0xed, 0xfe, 0xe1, 0xd5, 0x8e,
    0x5b, 0xa0, 0x5c, 0x31, 0xbb, 0x06, 0x4a, 0xe5, 0x30, 0x19, 0x87, 0x0b, 0xf0, 0xb9, 0x59, 0xa3, 0xca, 0x47, 0xe3, 0xd5,
    0xd3, 0xb7, 0xf5, 0x5f, 0x5d, 0xa0, 0x5a, 0xb1, 0x00, 0x47, 0xdf, 0xbf, 0xae, 0xc2, 0xd9, 0xab, 0x66, 0xea, 0xc2, 0xc7,
    0xcd, 0x2b, 0x71, 0xdf, 0x7f, 0xb5, 0x7b, 0xb0, 0x7b, 0xe8, 0x90, 0x2f, 0x7c, 0x88, 0x16, 0x4c, 0xff, 0x3a, 0x88, 0xf5,
    0x8a, 0x6e, 0xac, 0xf7, 0x48, 0xe3, 0x40, 0x5d, 0xbd, 0x18, 0xf2, 0xaf, 0x84, 0x80, 0x0d, 0x12, 0x49, 0xbf, 0xbf, 0x58,
    0x99, 0xe1, 0x4b, 0x1e, 0x5e, 0x21, 0x1d, 0xeb, 0x20, 0x80, 0x6b, 0x95, 0xa3, 0x6f, 0x6b, 0x26, 0xbd, 0x58, 0x46, 0xba,
    0x8b, 0xe6, 0x38, 0xa8, 0x6b, 0x9b, 0x3b, 0x60, 0xbe, 0x76, 0x23, 0x25, 0xbb, 0xc0, 0x70, 0x7b, 0x49, 0xe6, 0x5f, 0x67,
    0xc3, 0x29, 0x89, 0x8d, 0x5d, 0x6f, 0x42, 0x2d, 0x67, 0x28, 0xc3, 0xd8, 0xa3, 0xf5, 0x20, 0x5a, 0xcc, 0xef, 0x5a, 0x72,
    0x59, 0x69, 0x3b, 0x90, 0xbf, 0x00, 0xb5, 0xb0, 0xd7, 0x8f, 0xbd, 0xa5, 0xdb, 0x9d, 0x78, 0x76, 0x01, 0x1a, 0xf1, 0x17,
    0x5b, 0x42, 0xbd, 0x10, 0x7f, 0x1c, 0xe6, 0x03, 0xfb, 0x52, 0xf7, 0x17, 0x8e, 0x81, 0x4d, 0x09, 0x5d, 0xb5, 0x30, 0x25,
    0x50, 0xa2, 0xe4, 0x58, 0xe2, 0x90, 0x9b, 0xc5, 0x46, 0xb7, 0x24, 0xb3, 0x65, 0x49, 0x95, 0xe1, 0x0b, 0xc0, 0xcb, 0x5e,
    0x7b, 0x27, 0xb9, 0xd7, 0xbf, 0xe9, 0xbf, 0x66, 0x4d, 0x32, 0x08, 0x20, 0xf2, 0x82, 0x11, 0x84, 0x43, 0x98, 0xe8, 0xe6,
    0x22, 0x23, 0x52, 0x3b, 0xca, 0x8b, 0x85, 0x68, 0x53, 0x10, 0x8c, 0x9c, 0x2d, 0x40, 0xaf, 0x9a, 0x00, 0x10, 0x14, 0xbf,
    0x43, 0x0e, 0x06, 0x78, 0x2d, 0x02, 0x37, 0x68, 0x8a, 0x0c, 0xad, 0xc0, 0xa3, 0xb1, 0x2f, 0x0d, 0x22, 0xef, 0x8f, 0xc6,
    0x7d, 0x17, 0xf0, 0xac, 0xb9, 0xca, 0x69, 0xc8, 0x59, 0x9a, 0xbb, 0x61, 0x73, 0x3e, 0x13, 0x5a, 0xc3, 0x0f, 0x44, 0x88,
    0x9a, 0xae, 0x95, 0xf3, 0x2c, 0x65, 0x59, 0x9d, 0xdb, 0xf2, 0xbd, 0x46, 0x52, 0xe5, 0x1c, 0xc0, 0x85, 0xe1, 0x2d, 0x15,
    0xda, 0x94, 0xa9, 0x68, 0x33, 0xa6, 0xc5, 0x28, 0xce, 0x45, 0x97, 0x32, 0x61, 0x25, 0xf6, 0x1d, 0xa1, 0x40, 0x39, 0x93,
    0x93, 0xd7, 0xa8, 0x80, 0xd6, 0xe9, 0xe4, 0xb7, 0x84, 0x76, 0x49, 0x13, 0xd4, 0x31, 0x90, 0x13, 0x15, 0xed, 0xb7, 0x31,
    0x96, 0xcc, 0xd9, 0xf3, 0x07, 0x19, 0x8d, 0xb9, 0x06, 0xa2, 0x1d, 0x93, 0xdd, 0x6a, 0x5c, 0x19, 0x23, 0x93, 0x96, 0xb0,
    0x45, 0x2d, 0xe1, 0x51, 0x60, 0x27, 0x8e, 0x57, 0x0b, 0x90, 0xb3, 0x77, 0x81, 0xfc, 0x28, 0x80, 0xd4, 0x66, 0x17, 0x78,
    0xb5, 0xbd, 0x2c, 0x5b, 0x1d, 0x9b, 0xc7, 0x42, 0x96, 0xa0, 0x20, 0x16, 0xe8, 0xa4, 0xe0, 0x8d, 0xb4, 0x3a, 0xe1, 0x6b,
    0x35, 0x49, 0x36, 0x4a, 0xe7, 0x10, 0x69, 0x1a, 0xcd, 0x46, 0xd0, 0xf9, 0x1a, 0x84, 0xc8, 0x7a, 0x51, 0xe6, 0xc9, 0x69,
    0x22, 0x92, 0xfe, 0x3a, 0xf0, 0xa2, 0x2c, 0xa1, 0xf2, 0xda, 0xef, 0xcd, 0xf6, 0xbd, 0x62, 0x28, 0x47, 0xe5, 0x2d, 0x47,
    0xf4, 0xb8, 0xe6, 0x5a, 0x60, 0x8e, 0x2e, 0x8f, 0xc5, 0xd7, 0xba, 0x9f, 0x52, 0x05, 0x20, 0x5d, 0xb7, 0x25, 0x54, 0x09,
    0x36, 0x5d, 0x97, 0x6e, 0xd3, 0x32, 0x19, 0x0d, 0x71, 0x7e, 0x11, 0x6c, 0xd9, 0xf9, 0x5e, 0xb7, 0xd6, 0x11, 0x52, 0x54,
    0xf4, 0x3f, 0xcb, 0xc6, 0xf1, 0xa5, 0x59, 0x33, 0x9b, 0xc7, 0x77, 0x27, 0xad, 0x91, 0x8c, 0xfe, 0xbd, 0xd9, 0xdc, 0x22,
    0x02, 0x3a, 0x15, 0xac, 0xc5, 0xe6, 0xc7, 0xdd, 0xc7, 0x4f, 0xfa, 0x94, 0x5d, 0x41, 0x55, 0x98, 0x82, 0xf4, 0x76, 0x53,
    0xb6, 0xbc, 0x54, 0x34, 0x97, 0x2b, 0x01, 0x62, 0x99, 0xb5, 0x44, 0xde, 0x6c, 0xfd, 0x57, 0x96, 0xc9, 0x1d, 0x20, 0x6b,
    0xca, 0xef, 0x59, 0xe1, 0x9e, 0xae, 0xa8, 0x70, 0x4b, 0xb1, 0xa3, 0xcd, 0xaf, 0xeb, 0xf1, 0x5d, 0xeb, 0x8e, 0xdb, 0x75,
    0xab, 0x38, 0xbd, 0x03, 0xb2, 0x92, 0x10, 0x82, 0xd0, 0xf8, 0xd5, 0x64, 0x1d, 0x72, 0x8b, 0x11, 0xa3, 0x1a, 0x1f, 0xa6,
    0xdd, 0x7c, 0xe5, 0xa2, 0x46, 0xd3, 0xe9, 0xbc, 0xe6, 0x41, 0x60, 0x99, 0xd8, 0xb5, 0xd4, 0x9e, 0xc6, 0xa9, 0x06, 0x74,
    0xfe, 0xd5, 0x5d, 0x29, 0x9a, 0x60, 0xc4, 0x22, 0xf1, 0x06, 0xe6, 0x7b, 0xa1, 0x1c, 0x67, 0xb2, 0xe3, 0x71, 0x14, 0x38,
    0xd8, 0xac, 0x71, 0x97, 0xdf, 0xab, 0xbb, 0x5c, 0x01, 0xa3, 0x96, 0xd9, 0x57, 0x4b, 0x9b, 0x01, 0xfb, 0xc3, 0x03, 0xc4,
    0x06, 0x8f, 0xf7, 0x0e, 0x77, 0xf6, 0xc2, 0x91, 0xbb, 0xbc, 0x2d, 0x42, 0x69, 0x89, 0x33, 0xe8, 0x91, 0x7b, 0x5b, 0x93,
    0xc2, 0xe2, 0x98, 0xb7, 0xa0, 0xc6, 0x4e, 0xf0, 0x92, 0xe3, 0x56, 0xf7, 0x38, 0x91, 0x57, 0xbe, 0xae, 0xcb, 0xde, 0x0e,
    0xcb, 0x1c, 0x69, 0xfd, 0xde, 0x6c, 0x95, 0xe3, 0x6d, 0xc7, 0xd9, 0xab, 0x82, 0xa1, 0xfd, 0x88, 0x77, 0x34, 0x4f, 0xf3,
    0x4b, 0x0d, 0xed, 0x31, 0xd7, 0x5d, 0x1c, 0x60, 0xf7, 0xdd, 0x1c, 0x68, 0xdf, 0x8b, 0xf6, 0x3c, 0xe0, 0x98, 0xf7, 0xa0,
    0xc6, 0x1d, 0xe6, 0xad, 0x18, 0xfa, 0x3b, 0x2e, 0xd4, 0x74, 0xce, 0x27, 0x48, 0xc3, 0x6f, 0x7d, 0x69, 0x82, 0xbe, 0x1f,
    0x79, 0x8d, 0xe9, 0xf7, 0xbf, 0xa7, 0x72, 0x3c, 0x0a, 0xdb, 0x7f, 0x63, 0xfe, 0xc9, 0x77, 0xf4, 0xcd, 0x17, 0x5f, 0x7c,
    0xc1, 0xd8, 0xf7, 0x76, 0x6a, 0xd6, 0xe3, 0xad, 0x77, 0x4a, 0x75, 0x3d, 0xf6, 0x87, 0x3a, 0xe0, 0x90, 0x3c, 0x6f, 0xf9,
    0x06, 0xac, 0xda, 0x39, 0x95, 0xaa, 0xa7, 0x20, 0x0b, 0x0f, 0xbf, 0xc7, 0x5b, 0xbe, 0x7c, 0xaa, 0xd6, 0x27, 0x3c, 0x15,
    0xba, 0x59, 0x99, 0xcc, 0xaa, 0x9f, 0x08, 0x4e, 0x1c, 0x57, 0x12, 0x47, 0xe2, 0xa2, 0x59, 0x1c, 0x24, 0x82, 0x85, 0x38,
    0xa5, 0x85, 0x88, 0xc6, 0x53, 0x8c, 0xdd, 0x8d, 0x37, 0x5f, 0x88, 0xaa, 0xfd, 0x04, 0x8e, 0xe1, 0x81, 0xfb, 0xe8, 0x44,
    0xc7, 0x4b, 0x60, 0x6c, 0x77, 0xe1, 0x61, 0x61, 0x57, 0x42, 0xb0, 0x5d, 0x21, 0xf4, 0xa2, 0xd7, 0xc9, 0x98, 0x17, 0xc5,
    0x72, 0x39, 0x1e, 0x0b, 0x31, 0x5b, 0xe8, 0xed, 0xd8, 0x6f, 0x1a, 0x91, 0xae, 0x01, 0xff, 0xd3, 0x3c, 0x2e, 0xaf, 0x34,
    0x01, 0xc9, 0xcb, 0x9d, 0x34, 0x6d, 0x4d, 0x49, 0xdf, 0x34, 0xaa, 0x13, 0xa2, 0xa1, 0x1a, 0x16, 0x28, 0x57, 0x47, 0xd4,
    0xfb, 0xc7, 0x5d, 0x87, 0x31, 0x7a, 0xe7, 0x72, 0x4e, 0x9b, 0xfa, 0x66, 0x14, 0xec, 0xc2, 0xc7, 0xb3, 0x1d, 0x09, 0x54,
    0x01, 0x74, 0x2b, 0x8f, 0x16, 0xd6, 0xed, 0xaf, 0x52, 0xef, 0x25, 0x71, 0x08, 0x0e, 0xa0, 0x03, 0x24, 0xdf, 0x10, 0x49,
    0x77, 0xff, 0x86, 0x15, 0x82, 0x37, 0x4b, 0xd4, 0x47, 0x48, 0x73, 0xf4, 0x66, 0x61, 0x6b, 0x32, 0x4a, 0x6f, 0xc8, 0xb8,
    0x41, 0x2d, 0xfe, 0x0a, 0xdf, 0x08, 0xd6, 0xc9, 0xbc, 0x3a, 0x0d, 0x58, 0xca, 0x00, 0xc9, 0x37, 0x7b, 0x95, 0xc9, 0x0b,
    0x32, 0x8b, 0xba, 0xa9, 0x59, 0x51, 0xb5, 0x2a, 0xc7, 0x09, 0x22, 0x2b, 0x9f, 0x02, 0x2e, 0x25, 0x39, 0xde, 0xd2, 0xd0,
    0x7f, 0xf7, 0x17, 0xd3, 0x97, 0x20, 0xc9, 0xcd, 0x24, 0xaf, 0x58, 0x4a, 0x6c, 0x19, 0xa1, 0x10, 0x93, 0xa8, 0x0d, 0x8d,
    0xfb, 0x61, 0x9b, 0x87, 0xee, 0x37, 0xba, 0xb1, 0x42, 0xea, 0x9b, 0x08, 0x5f, 0xa1, 0xba, 0x2b, 0xf8, 0x7c, 0x80, 0x08,
    0xc0, 0xb3, 0xaf, 0x18, 0xb2, 0xa0, 0xbb, 0xfe, 0x34, 0x78, 0x21, 0xb2, 0x95, 0xcb, 0x2f, 0x2b, 0x6a, 0x35, 0xfe, 0xd2,
    0x5b, 0xa0, 0xf4, 0xa3, 0xa6, 0x46, 0x13, 0x5c, 0x42, 0x50, 0x75, 0xe4, 0x99, 0xde, 0x9a, 0x5e, 0x07, 0x08, 0x27, 0x1f,
    0x49, 0x81, 0x40, 0xaf, 0x02, 0xb0, 0x14, 0xd2, 0x1e, 0xca, 0xb9, 0x4c, 0x6f, 0x19, 0x1f, 0x56, 0x3e, 0xda, 0x39, 0xd1,
    0x33, 0x81, 0xfd, 0xab, 0xa2, 0xe6, 0x60, 0x93, 0xa8, 0xba, 0x6b, 0x45, 0x23, 0x09, 0x92, 0x25, 0xcc, 0xd4, 0x0b, 0x7d,
    0x4d, 0x29, 0xa3, 0xd9, 0x7c, 0x8b, 0xe5, 0x52, 0xca, 0xe9, 0xde, 0xc7, 0x45, 0xb0, 0x8c, 0xc8, 0x49, 0x23, 0xce, 0x40,
    0x2c, 0x55, 0xc3, 0x1b, 0xdb, 0xbb, 0xac, 0x70, 0x47, 0xe2, 0x6e, 0x12, 0x9d, 0xe4, 0x98, 0x9a, 0x07, 0x25, 0x86, 0x7e,
    0xe6, 0xe7, 0xf1, 0xa2, 0x4f, 0x72, 0x40, 0xfe, 0xd2, 0x54, 0xf3, 0x01, 0x85, 0xe6, 0x8e, 0x52, 0xa0, 0xe8, 0xfc, 0xf2,
    0x01, 0x57, 0x6e, 0x70, 0x6a, 0x4f, 0xd8, 0xd7, 0xff, 0x51, 0x85, 0xf6, 0xbb, 0x61, 0xf4, 0xdd, 0xb8, 0xcf, 0x7f, 0x2f,
    0x3e, 0xea, 0xdf, 0x5f, 0x1f, 0xc6, 0x97, 0xf1, 0x28, 0x92, 0x81, 0xae, 0x82, 0x35, 0x93, 0xb4, 0xc4, 0x2f, 0xe3, 0x28,
    0xbd, 0x24, 0x3d, 0xb3, 0x23, 0x86, 0x92, 0x4b, 0x42, 0xe2, 0x83, 0x5e, 0x89, 0x93, 0x78, 0x38, 0xef, 0x55, 0xa1, 0xc9,
    0x3e, 0x35, 0xfd, 0xe4, 0x70, 0xf4, 0xde, 0x8f, 0xae, 0xc5, 0xbd, 0x4a, 0x65, 0x6e, 0x16, 0x77, 0x2e, 0xeb, 0x7a, 0x93,
    0x6f, 0x6e, 0x8e, 0x66, 0x47, 0x5b, 0xc7, 0x72, 0x10, 0xa8, 0xbc, 0x47, 0x4a, 0xda, 0xc1, 0xf8, 0x03, 0xf8, 0x2e, 0x09,
    0x46, 0x93, 0x8c, 0xdc, 0x5f, 0x1d, 0x5c, 0x79, 0x32, 0x0e, 0x4c, 0x8f, 0x42, 0x42, 0x72, 0xae, 0x06, 0x64, 0x65, 0x00,
    0x0d, 0xf1, 0xf8, 0x94, 0x77, 0xaa, 0x7b, 0xbc, 0x9a, 0xd5, 0xa4, 0x62, 0x6e, 0xbd, 0x96, 0x38, 0x01, 0x37, 0xe2, 0xd4,
    0x97, 0xd2, 0x43, 0xda, 0x29, 0x39, 0xc6, 0x31, 0x23, 0x1b, 0xdf, 0x3e, 0x94, 0x3b, 0xf3, 0x95, 0x04, 0x61, 0xb5, 0x4d,
    0xd2, 0xca, 0x4f, 0x8c, 0x47, 0x9e, 0x71, 0xd7, 0x43, 0xb9, 0x4c, 0xef, 0xa5, 0xb9, 0x19, 0xd6, 0xc8, 0xf2, 0xcd, 0xb2,
    0xc2, 0xe9, 0xe5, 0xd7, 0x28, 0x3e, 0x97, 0x03, 0xf4, 0xf3, 0x61, 0x51, 0xca, 0x1d, 0xdf, 0xa7, 0x7a, 0xc9, 0x3b, 0xc8,
    0xad, 0x28, 0x19, 0x2a, 0xf4, 0xf2, 0x99, 0x8c, 0x56, 0x8e, 0x59, 0x91, 0xf3, 0xe6, 0x7b, 0x51, 0xba, 0xd1, 0xde, 0x14,
    0x1e, 0x43, 0x82, 0x0c, 0xf4, 0x6c, 0x4e, 0xae, 0x02, 0x11, 0x70, 0x98, 0xc6, 0xd9, 0x19, 0x82, 0x73, 0x98, 0x94, 0x0f,
    0xf6, 0xdd, 0x31, 0xcd, 0xb7, 0x9c, 0xc9, 0xca, 0xf4, 0xc4, 0xed, 0xb6, 0x89, 0x40, 0x8d, 0xe6, 0x83, 0x1e, 0x41, 0x0d,
    0xb3, 0x55, 0x5b, 0x27, 0x58, 0xfa, 0x51, 0x17, 0xa7, 0xb6, 0x0b, 0x45, 0x48, 0xd9, 0x81, 0xd6, 0x85, 0xd5, 0xd2, 0xc8,
    0xa5, 0xb5, 0x85, 0xfb, 0x4c, 0x6e, 0x86, 0x86, 0x22, 0xdc, 0xe7, 0x6a, 0xd3, 0x24, 0xbc, 0x96, 0x6e, 0xec, 0x47, 0xeb,
    0x94, 0x7c, 0xd2, 0xba, 0x65, 0x5b, 0x0d, 0xf5, 0x13, 0x2e, 0x17, 0x91, 0xc9, 0x61, 0xff, 0x45, 0x1a, 0xb1, 0xd6, 0xce,
    0xf4, 0x70, 0x96, 0x90, 0xa4, 0x3c, 0x66, 0x0b, 0x09, 0xe1, 0xaa, 0x57, 0xfd, 0xb6, 0x2a, 0xac, 0x17, 0x23, 0x6e, 0x19,
    0x21, 0x3c, 0xb8, 0x83, 0xae, 0xcd, 0xb7, 0x6b, 0xe4, 0x14, 0x06, 0x69, 0x3e, 0x01, 0xc3, 0x32, 0xf1, 0x1d, 0x3e, 0x5b,
    0x4d, 0x23, 0x0b, 0xb6, 0x64, 0x8c, 0x48, 0x34, 0x7f, 0x0c, 0x35, 0x40, 0x89, 0x1a, 0x7a, 0xbb, 0x8b, 0x21, 0x8d, 0xc9,
    0xa3, 0x59, 0x79, 0x92, 0xcf, 0x66, 0xf0, 0x30, 0xb4, 0xd3, 0xc5, 0x55, 0xaf, 0x1f, 0xd6, 0xb8, 0x1d, 0x78, 0xe3, 0x3e,
    0x96, 0x1d, 0x88, 0xac, 0xfb, 0x9e, 0x85, 0x7e, 0xbd, 0x47, 0x2d, 0x85, 0xf8, 0x5f, 0x57, 0xed, 0x7f, 0xaf, 0xfb, 0x80,
    0xe2, 0x70, 0x52, 0x8d, 0x42, 0xbd, 0x19, 0x5c, 0xbc, 0xde, 0xd6, 0xe5, 0x50, 0x73, 0xbf, 0xbb, 0x8e, 0x1a, 0x3a, 0x06,
    0xb3, 0x48, 0x11, 0xc1, 0xbd, 0x3f, 0x2e, 0xb7, 0x63, 0xf9, 0x3b, 0xfe, 0x36, 0x1f, 0xc5, 0xef, 0xe4, 0x7d, 0x30, 0xb3,
    0xf0, 0xfb, 0x36, 0xce, 0x86, 0x9c, 0x74, 0x2e, 0xf9, 0x89, 0xac, 0x1e, 0x52, 0xd6, 0x79, 0x41, 0xc8, 0xbe, 0xde, 0x7e,
    0x8f, 0x96, 0x76, 0xea, 0x2e, 0x19, 0x3a, 0x22, 0x86, 0x75, 0xcf, 0x6e, 0xb6, 0x86, 0xa9, 0x24, 0x23, 0xd3, 0x97, 0x19,
    0x88, 0xc5, 0xc0, 0xe8, 0x4b, 0x63, 0x32, 0x46, 0xbe, 0xda, 0x70, 0xa3, 0x07, 0xe0, 0xfe, 0x43, 0x48, 0x99, 0x7e, 0xf4,
    0x04, 0x32, 0xa5, 0xdf, 0x97, 0x29, 0x97, 0x9d, 0xef, 0xed, 0x5b, 0x6f, 0xbe, 0xd5, 0xf1, 0x8b, 0x08, 0xd6, 0x7e, 0x72,
    0xe3, 0x76, 0xb2, 0x2d, 0x88, 0x63, 0xf0, 0x6e, 0xef, 0xbb, 0x6d, 0x6c, 0xa5, 0x31, 0x9d, 0x0f, 0x41, 0x5c, 0x48, 0x27,
    0xe2, 0xb7, 0xfe, 0x8f, 0x47, 0xdf, 0x5d, 0x6e, 0x6d, 0xac, 0x7d, 0x77, 0xf9, 0xbb, 0xf8, 0xf8, 0xfa, 0xd3, 0xc1, 0xc3,
    0x07, 0x37, 0xf7, 0xdd, 0x0d, 0xc8, 0xaa, 0xbf, 0x8c, 0xb5, 0x4e, 0x31, 0x68, 0x2e, 0x81, 0x0a, 0xce, 0xab, 0x8c, 0xe3,
    0x2d, 0x46, 0xcf, 0x8f, 0xaf, 0xe8, 0xf5, 0x20, 0xa2, 0xeb, 0x88, 0x66, 0x93, 0xac, 0xd7, 0xef, 0x84, 0x48, 0x5e, 0x96,
    0x79, 0xc5, 0xe3, 0xee, 0xe5, 0xf7, 0xde, 0x34, 0xe7, 0xd9, 0x1f, 0xc8, 0x01, 0x8e, 0x2e, 0xd8, 0x06, 0x7b, 0x77, 0xf3,
    0x20, 0x98, 0xee, 0x6e, 0x99, 0x5d, 0xb2, 0x05, 0x34, 0x23, 0x79, 0x7b, 0x65, 0x18, 0x93, 0x41, 0x41, 0x59, 0x57, 0x6c,
    0xa5, 0x38, 0xd8, 0x7b, 0x03, 0xd7, 0x38, 0x27, 0x07, 0xdb, 0xa0, 0x13, 0x4c, 0x10, 0x5c, 0x65, 0x24, 0x97, 0x6e, 0xc1,
    0x5f, 0x06, 0xdc, 0x89, 0xf7, 0xb2, 0x45, 0x5b, 0xb0, 0x65, 0xc1, 0xe9, 0xeb, 0x32, 0x69, 0x82, 0xb3, 0xdd, 0x45, 0x6b,
    0xb1, 0x7c, 0x52, 0x1a, 0xda, 0x0d, 0xfd, 0xee, 0xc4, 0x0a, 0xeb, 0xc1, 0xc4, 0x40, 0x5e, 0x2e, 0x58, 0xeb, 0x9c, 0x1b,
    0x07, 0x95, 0x72, 0x45, 0x95, 0xba, 0xc8, 0x6f, 0x8d, 0x09, 0x30, 0x14, 0xb1, 0xfd, 0x66, 0x05, 0x51, 0x58, 0x71, 0x0a,
    0xbb, 0xf0, 0x52, 0x69, 0xd4, 0xdc, 0xa0, 0x74, 0xef, 0x22, 0x48, 0x79, 0xb8, 0xf3, 0x45, 0x8a, 0x5e, 0xbf, 0xdf, 0x9e,
    0x4c, 0x0b, 0x3b, 0x54, 0x6c, 0x1c, 0x5b, 0x55, 0x54, 0x5b, 0x2c, 0xd7, 0x75, 0x34, 0x1d, 0xdb, 0x0a, 0xd2, 0xf4, 0xdc,
    0x07, 0x23, 0x64, 0xd2, 0x77, 0x6f, 0xd2, 0x71, 0xb5, 0x65, 0x46, 0x96, 0xef, 0xcb, 0xe7, 0x17, 0x82, 0xcc, 0x64, 0xce,
    0x62, 0x73, 0x06, 0x71, 0x38, 0x93, 0xf7, 0x9f, 0xe7, 0x55, 0x5c, 0xee, 0x9c, 0xc5, 0xbc, 0xf0, 0xe8, 0x98, 0xba, 0xbe,
    0x6d, 0x2e, 0xce, 0xbf, 0xeb, 0x3b, 0x45, 0x9d, 0xeb, 0x71, 0x4f, 0xb4, 0x9e, 0xec, 0x4f, 0xf3, 0x2c, 0xfe, 0x31, 0xd9,
    0xb7, 0xe3, 0xa0, 0x8b, 0xd1, 0xf3, 0xba, 0x7e, 0x60, 0xe1, 0xbb, 0xf5, 0xb6, 0x7d, 0xd5, 0x9d, 0x7a, 0xfd, 0x2a, 0x95,
    0xf7, 0x72, 0xe1, 0x37, 0x1c, 0x9b, 0xba, 0xd7, 0xc0, 0xe8, 0xeb, 0x33, 0xee, 0xfb, 0x11, 0xee, 0x08, 0x4e, 0x76, 0xd0,
    0x3d, 0xde, 0x6a, 0xb6, 0xb5, 0x7d, 0x2f, 0x78, 0xd1, 0xa1, 0xfb, 0xb1, 0xc7, 0xc8, 0xdd, 0xe8, 0xe5, 0x6f, 0x11, 0x92,
    0xe5, 0xd3, 0x4f, 0xc6, 0xf4, 0x41, 0xdd, 0xd6, 0xbb, 0x77, 0xf7, 0x56, 0x84, 0x32, 0x2e, 0x5a, 0xf6, 0xc0, 0xec, 0xbf,
    0xd5, 0xf5, 0xf6, 0xdd, 0x11, 0xb9, 0x2b, 0x1b, 0x8d, 0x97, 0x6f, 0x12, 0xc9, 0xc5, 0x03, 0xf6, 0xe8, 0x35, 0x4a, 0xb9,
    0x81, 0xb0, 0x1a, 0x48, 0xfb, 0x3c, 0x96, 0xc1, 0x95, 0x6c, 0xe9, 0x95, 0x7b, 0xd9, 0xdb, 0xf7, 0x96, 0xcd, 0xd2, 0x7b,
    0x1d, 0xc7, 0xdf, 0x66, 0xbb, 0x3a, 0x43, 0xfc, 0xf7, 0x1b, 0x6f, 0xb3, 0x5e, 0xe1, 0x2d, 0x05, 0x3e, 0xeb, 0x07, 0x3d,
    0x56, 0x14, 0x0e, 0x4f, 0x63, 0xc4, 0xbb, 0xf1, 0x5c, 0xde, 0x2d, 0x63, 0xf9, 0x30, 0x76, 0xf5, 0x43, 0x2a, 0x48, 0x7b,
    0x0a, 0x29, 0xae, 0x66, 0x85, 0xa7, 0xe1, 0x75, 0x36, 0xca, 0xe6, 0xb7, 0x81, 0xf1, 0xbe, 0x91, 0xfa, 0x5b, 0x98, 0x17,
    0x2f, 0xaf, 0x5a, 0xcd, 0x4f, 0x67, 0x7c, 0xc7, 0xcc, 0x25, 0x0c, 0xcb, 0x87, 0xa1, 0x2b, 0x2a, 0x9c, 0xa9, 0xbe, 0xda,
    0xd8, 0x14, 0x38, 0x57, 0x65, 0xcd, 0xee, 0x00, 0x7f, 0x31, 0x7d, 0x38, 0x3a, 0x5e, 0x95, 0x4d, 0xdf, 0x1e, 0xf9, 0xb6,
    0xdf, 0xb3, 0xea, 0xf9, 0x63, 0xa4, 0x30, 0xfb, 0xbc, 0xa3, 0xfc, 0xda, 0x49, 0x45, 0x57, 0x14, 0x89, 0x9a, 0xd2, 0x12,
    0xf3, 0xd9, 0x37, 0xab, 0xa6, 0xd2, 0x22, 0xd8, 0x62, 0x21, 0xf7, 0x5c, 0x9c, 0x79, 0x5b, 0x8d, 0xe2, 0xb7, 0x4a, 0x7b,
    0x30, 0xc0, 0x6b, 0x9b, 0xb0, 0xb9, 0xcd, 0xcd, 0x04, 0xdf, 0xdf, 0x97, 0xa2, 0xc2, 0xd1, 0x9b, 0xb6, 0xf6, 0x3d, 0x4c,
    0x90, 0x63, 0xd5, 0xf1, 0x19, 0xc0, 0xce, 0x69, 0xb8, 0xcf, 0x31, 0x6c, 0x6d, 0x53, 0xcc, 0x2e, 0xf3, 0x1d, 0x7e, 0x94,
    0x6a, 0xa2, 0x1f, 0x31, 0xcc, 0x1d, 0x4f, 0x8c, 0x7e, 0x2d, 0x52, 0xd1, 0x7c, 0x67, 0x4d, 0x60, 0x55, 0x01, 0xf8, 0xe6,
    0xee, 0x12, 0xd9, 0xbb, 0x8b, 0xd8, 0xa6, 0xd9, 0x44, 0x58, 0x53, 0xdb, 0x5e, 0x38, 0x6e, 0xd7, 0x93, 0xa9, 0x6e, 0x79,
    0xed, 0x9d, 0x64, 0xed, 0x14, 0xde, 0x34, 0x50, 0x5a, 0xac, 0xce, 0xdd, 0xb9, 0xce, 0x7b, 0xad, 0xb1, 0x78, 0x22, 0xe1,
    0x2e, 0xbb, 0x2e, 0x94, 0x98, 0x6f, 0x5d, 0xa7, 0xad, 0x36, 0xbf, 0x47, 0xbd, 0x5f, 0x2e, 0xcf, 0xad, 0x3e, 0x5b, 0xf7,
    0x37, 0xd1, 0x56, 0x14, 0xaf, 0xd5, 0x2f, 0xdd, 0x91, 0xb4, 0x2d, 0x7c, 0xff, 0x6b, 0x65, 0xd4, 0xb7, 0xb8, 0x4d, 0x7f,
    0x08, 0xff, 0xb9, 0x59, 0xb5, 0xea, 0x6a, 0x59, 0x59, 0x28, 0x9d, 0xbf, 0x87, 0x6c, 0x2c, 0xae, 0xda, 0xde, 0xe6, 0xfd,
    0x3c, 0xb8, 0xaa, 0xb3, 0x54, 0x8f, 0xef, 0xdf, 0x4a, 0x6e, 0x57, 0x8e, 0xff, 0x15, 0x4b, 0x73, 0x64, 0x67, 0xd5, 0xb0,
    0xb2, 0x7f, 0xfb, 0x82, 0xae, 0xba, 0xff, 0x2b, 0x16, 0xe4, 0xc8, 0xce, 0x82, 0xe1, 0x41, 0xc1, 0xed, 0x0b, 0x2e, 0x1f,
    0x16, 0xfc, 0x8a, 0xb5, 0x17, 0x26, 0x51, 0x2e, 0xdf, 0x7a, 0x0c, 0x71, 0xbb, 0x70, 0x6b, 0xaa, 0xbb, 0xd6, 0xdc, 0xe3,
    0x79, 0x0f, 0x8b, 0xaf, 0xd7, 0x0b, 0xc2, 0x4b, 0x24, 0x6d, 0xf1, 0xb4, 0xf3, 0x6a, 0xba, 0x66, 0x80, 0x09, 0xaf, 0xab,
    0xba, 0x9b, 0x40, 0x47, 0x2d, 0xad, 0x9a, 0x15, 0xdd, 0x6d, 0x8c, 0x81, 0x69, 0x1a, 0x9b, 0xdb, 0x30, 0x5e, 0x43, 0x18,
    0x45, 0xad, 0xba, 0x68, 0xb3, 0xca, 0x9d, 0xac, 0xaa, 0x4f, 0x06, 0x67, 0x7d, 0x4b, 0x45, 0xca, 0xdb, 0xdd, 0x4f, 0xf7,
    0x53, 0x78, 0xa1, 0x0b, 0x6a, 0x5f, 0x44, 0x7f, 0x2f, 0x8a, 0xad, 0x3c, 0x12, 0x15, 0x72, 0x69, 0x8f, 0x7e, 0x08, 0xcb,
    0x77, 0xac, 0x2a, 0xa4, 0x7a, 0x4f, 0x4e, 0x1f, 0x7b, 0xe7, 0x92, 0x0a, 0xe2, 0xc0, 0x5d, 0xc8, 0x73, 0xf7, 0x80, 0x4e,
    0x21, 0x40, 0x07, 0xf2, 0xb2, 0xc7, 0x9a, 0x4f, 0x08, 0xef, 0x88, 0x1a, 0x82, 0x3c, 0x58, 0x07, 0xca, 0x97, 0x76, 0xde,
    0x83, 0x24, 0xdd, 0x60, 0x5f, 0x47, 0xf1, 0xcb, 0xbf, 0x2e, 0xb4, 0xf2, 0x19, 0x4b, 0x70, 0x63, 0xf6, 0x97, 0xcd, 0xd8,
    0x8e, 0x74, 0x69, 0x43, 0xd8, 0x50, 0x07, 0x33, 0xeb, 0x37, 0x03, 0x7b, 0x6d, 0x45, 0x87, 0xd4, 0xeb, 0xa6, 0x0f, 0xef,
    0xa2, 0xf5, 0xe1, 0xc2, 0x85, 0xe0, 0x55, 0x29, 0xc8, 0xed, 0x73, 0x2c, 0x26, 0x50, 0xce, 0x06, 0xda, 0xe4, 0x97, 0x93,
    0x51, 0x06, 0xb9, 0xfd, 0xba, 0xdf, 0x52, 0x3d, 0x64, 0xc8, 0xd9, 0xec, 0xd0, 0xbd, 0xac, 0xff, 0x5e, 0x62, 0x2b, 0xa7,
    0x2c, 0x6d, 0x1a, 0xb7, 0xf0, 0xd5, 0x5a, 0x49, 0xb9, 0xba, 0x18, 0xf8, 0xc9, 0x97, 0x90, 0xe8, 0x7c, 0x1a, 0xb6, 0x51,
    0xa4, 0x26, 0xe1, 0xd9, 0xbe, 0xf7, 0xbf, 0xe0, 0xb7, 0x04, 0xe4, 0x01, 0x5f, 0x00, 0x00,
};

// estilo.css: 4968 bytes, 1699 compactado
const uint8_t kWebAsset2[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x03, 0xa5, 0x58, 0xcd, 0x6e, 0xe3, 0x36, 0x10, 0xbe, 0xfb, 0x29,
    0xd8, 0x04, 0x0b, 0xd8, 0x5d, 0x4b, 0x90, 0xe4, 0x9f, 0x24, 0x32, 0x5a, 0xa0, 0xb7, 0xf6, 0xda, 0xa2, 0x87, 0x62, 0xd1,
    0xc3, 0x48, 0xa2, 0x6c, 0x62, 0x29, 0x51, 0xa5, 0x28, 0x27, 0x6e, 0x91, 0x17, 0xe9, 0xa9, 0xcf, 0xd6, 0x27, 0xe9, 0x0c,
    0x29, 0xc9, 0x92, 0x6c, 0x67, 0x37, 0x28, 0x02, 0xc8, 0xf6, 0x88, 0x33, 0x1c, 0x7e, 0xf3, 0xcd, 0x0f, 0x13, 0x6b, 0xa5,
    0x0c, 0xfb, 0x6b, 0xe6, 0x79, 0x79, 0x53, 0x66, 0xca, 0x0b, 0x63, 0x76, 0xcf, 0x79, 0x1e, 0xe6, 0x9b, 0x5d, 0x2f, 0x8b,
    0x50, 0x96, 0x3e, 0x65, 0x41, 0x06, 0x24, 0x33, 0xfc, 0xc5, 0x28, 0x94, 0x84, 0x10, 0x05, 0x51, 0x4a, 0x92, 0xba, 0x81,
    0x23, 0x47, 0xc9, 0x1a, 0x36, 0x9b, 0xed, 0x23, 0x49, 0x2a, 0x10, 0x25, 0x97, 0x31, 0xd3, 0xfb, 0x04, 0xe6, 0xd1, 0x66,
    0xb3, 0x64, 0xe7, 0x47, 0xe0, 0x3f, 0x45, 0x0b, 0x5a, 0x94, 0x28, 0x9d, 0x41, 0xb7, 0x66, 0xbb, 0x64, 0xab, 0x68, 0xc9,
    0xd6, 0x6b, 0x5a, 0x10, 0xba, 0x05, 0x19, 0xaf, 0x0d, 0xfc, 0xd1, 0x90, 0xe9, 0x74, 0xb3, 0x0a, 0x56, 0x81, 0xdd, 0x0c,
    0x04, 0x69, 0xdd, 0x6f, 0x93, 0xf5, 0x36, 0x0d, 0x77, 0xb3, 0x54, 0x49, 0xa5, 0xbd, 0x3a, 0x3d, 0xf0, 0x02, 0x17, 0x4a,
    0xb1, 0x3f, 0x98, 0xdd, 0xec, 0x75, 0xf6, 0x2d, 0xfb, 0x8b, 0x25, 0xea, 0xc5, 0xab, 0xc5, 0x9f, 0xa2, 0xdc, 0xc7, 0x8c,
    0x36, 0xe3, 0x1a, 0xf7, 0x7c, 0xd9, 0xb1, 0xd7, 0x59, 0xa2, 0xb2, 0x13, 0x1e, 0xba, 0x00, 0xbd, 0x17, 0x65, 0xcc, 0xd0,
    0x70, 0xae, 0x4a, 0xe3, 0xe5, 0x50, 0x08, 0x79, 0x8a, 0x59, 0x7d, 0xaa, 0x0d, 0x2f, 0xbc, 0x46, 0x2c, 0x99, 0x07, 0x55,
    0x25, 0xb9, 0xe7, 0x24, 0x4b, 0x76, 0xf7, 0x0b, 0xdf, 0x2b, 0xce, 0x7e, 0xfd, 0xe9, 0x6e, 0xc9, 0x7e, 0x56, 0x89, 0x32,
    0x6a, 0xc9, 0x7e, 0xe4, 0xf2, 0xc8, 0x8d, 0x48, 0x61, 0xc9, 0x7e, 0xd0, 0x02, 0xe4, 0x92, 0xd5, 0x50, 0xd6, 0x5e, 0xcd,
    0xb5, 0xc8, 0x77, 0x33, 0x89, 0x48, 0x78, 0x07, 0x4e, 0x7e, 0xc5, 0x2c, 0xf4, 0x37, 0xad, 0xc7, 0x31, 0x3b, 0x82, 0x9e,
    0xb7, 0x68, 0xe2, 0x69, 0x13, 0x48, 0x3f, 0xef, 0xb5, 0x42, 0xbc, 0x11, 0x11, 0xc8, 0xd0, 0x8c, 0xb7, 0xa7, 0x4f, 0x5e,
    0x9a, 0x39, 0x97, 0x52, 0x54, 0x35, 0x67, 0x60, 0xd8, 0x26, 0xf8, 0xc0, 0x82, 0x0f, 0xcb, 0x56, 0xb9, 0x0d, 0xd9, 0xe2,
    0x42, 0x14, 0x2d, 0x58, 0x18, 0x04, 0x1f, 0x16, 0x2c, 0x17, 0x2f, 0x3c, 0x23, 0x3c, 0xfc, 0x0a, 0xf0, 0xa8, 0x80, 0xa8,
    0x14, 0xf0, 0xe2, 0x3d, 0x8b, 0xcc, 0x1c, 0x62, 0xf6, 0xb0, 0x0d, 0x2a, 0xc4, 0xa3, 0x87, 0x81, 0x41, 0x63, 0xd4, 0x8e,
    0x55, 0x90, 0x65, 0x16, 0xb4, 0x70, 0x5b, 0xbd, 0xb0, 0x30, 0xc2, 0xc7, 0xda, 0x2e, 0x7c, 0x9d, 0x1d, 0x42, 0x6b, 0xa1,
    0x83, 0x8d, 0x59, 0xd8, 0x10, 0x63, 0x84, 0x3e, 0x95, 0x50, 0x54, 0xf3, 0xd0, 0x8f, 0x36, 0x9a, 0x90, 0x5a, 0x1f, 0x9f,
    0x97, 0x78, 0xde, 0x07, 0xfc, 0xb1, 0xb0, 0x9a, 0xd1, 0x50, 0x93, 0xfe, 0xfc, 0x2d, 0xbe, 0x1b, 0x99, 0x08, 0xfd, 0xd0,
    0x8a, 0x70, 0xf5, 0x0a, 0x57, 0x67, 0xa2, 0xae, 0x24, 0x60, 0x3c, 0x72, 0xc9, 0x71, 0x77, 0xc0, 0xe0, 0x96, 0x9e, 0xc0,
    0x38, 0xd4, 0xb8, 0x1b, 0x02, 0xc3, 0xf5, 0x8e, 0xed, 0xa1, 0x42, 0x73, 0xfe, 0xe6, 0xc2, 0x54, 0x6b, 0xc8, 0xaf, 0x9b,
    0x64, 0xb8, 0xb1, 0x1f, 0xe1, 0x0b, 0xda, 0x7d, 0xc7, 0x46, 0x71, 0xb0, 0x1c, 0xb6, 0x8e, 0xfa, 0x29, 0x68, 0x03, 0x8a,
    0xf8, 0x33, 0x88, 0x89, 0x5b, 0xe5, 0x78, 0x8d, 0xcb, 0x1c, 0x9d, 0x70, 0x1b, 0xc4, 0xa6, 0x56, 0x52, 0x64, 0xed, 0x02,
    0xcb, 0xe9, 0xfe, 0xbd, 0x47, 0x11, 0x6c, 0xd0, 0x5b, 0xc2, 0x70, 0x88, 0xeb, 0x9a, 0x70, 0xdd, 0x9e, 0xb1, 0xf7, 0x8c,
    0xaa, 0x9c, 0xd8, 0x7a, 0x40, 0xbc, 0xcf, 0xc8, 0x83, 0xab, 0x2e, 0x16, 0xb8, 0x7e, 0x40, 0x28, 0x3a, 0xe7, 0xf9, 0x78,
    0xeb, 0xfe, 0x78, 0x68, 0x07, 0x8e, 0xa2, 0xbe, 0x30, 0xd3, 0x65, 0xd5, 0xa2, 0xc5, 0xeb, 0xb9, 0x35, 0xb5, 0x0d, 0x9c,
    0x52, 0xa9, 0x0c, 0xdc, 0xda, 0x7a, 0x00, 0x30, 0xa5, 0xb1, 0x83, 0x38, 0x55, 0x19, 0x47, 0x85, 0xf1, 0x3b, 0xeb, 0xd6,
    0x88, 0xd4, 0x94, 0xe6, 0x61, 0xf4, 0x80, 0xa4, 0xe8, 0x1f, 0x98, 0xe9, 0xeb, 0xc5, 0x00, 0x17, 0x22, 0x45, 0xe4, 0x34,
    0xc7, 0xf8, 0x75, 0xc0, 0xa4, 0xb8, 0x87, 0x56, 0x92, 0xb6, 0x6b, 0x29, 0x4c, 0x34, 0xdf, 0xb1, 0x0e, 0x0e, 0xc7, 0xdf,
    0x9e, 0x37, 0x89, 0x54, 0xe9, 0xe7, 0xb1, 0x62, 0x2a, 0x74, 0x6a, 0xf5, 0x73, 0x21, 0xb1, 0x40, 0xdd, 0xe7, 0x79, 0xbe,
    0x63, 0x35, 0xbe, 0xfb, 0x4c, 0x65, 0x06, 0x02, 0xe0, 0x69, 0xd0, 0x09, 0xba, 0x34, 0x09, 0xaf, 0x99, 0xf0, 0x55, 0xd9,
    0x5b, 0xb9, 0x00, 0xb6, 0x33, 0x78, 0xf1, 0xe2, 0x8a, 0x1d, 0x5b, 0xd0, 0xd0, 0xd4, 0x58, 0xc7, 0x4a, 0x17, 0x53, 0x4f,
    0x56, 0x7e, 0x34, 0xb6, 0x41, 0xe5, 0x63, 0x8c, 0xfd, 0xd6, 0xdf, 0x10, 0x58, 0xf4, 0xc2, 0x83, 0x32, 0x3d, 0x50, 0x10,
    0x0b, 0x91, 0x65, 0x92, 0x23, 0x30, 0x0a, 0xb9, 0x03, 0xb8, 0x34, 0x81, 0x9a, 0x53, 0x61, 0x72, 0x79, 0xa4, 0x41, 0xee,
    0x46, 0x27, 0xe9, 0xc2, 0x5d, 0x29, 0x41, 0x59, 0xe6, 0xf1, 0x23, 0xae, 0xc2, 0x30, 0x94, 0xaa, 0xe4, 0xb7, 0xb0, 0xf8,
    0xd8, 0xfb, 0x32, 0x00, 0x76, 0x44, 0xb0, 0x87, 0x96, 0x60, 0x92, 0xef, 0x79, 0x69, 0x8f, 0x2c, 0x45, 0x8d, 0x6e, 0x9b,
    0x93, 0xe4, 0x9d, 0xed, 0x33, 0x15, 0xae, 0x93, 0x7a, 0x4c, 0x32, 0x62, 0xca, 0xad, 0x2c, 0xee, 0x76, 0x91, 0xe2, 0x0b,
    0x95, 0xa4, 0xc3, 0xa2, 0xaf, 0x25, 0xeb, 0x4d, 0x57, 0x3b, 0xa0, 0x50, 0x88, 0x3f, 0x79, 0x4a, 0x7a, 0x9d, 0x8f, 0xbd,
    0x31, 0x51, 0xda, 0xe2, 0xde, 0xb2, 0xac, 0x0d, 0x51, 0xeb, 0x56, 0xc7, 0xc8, 0xf6, 0xe7, 0x84, 0xcf, 0x1b, 0x22, 0x2d,
    0x5a, 0x2e, 0xeb, 0x5c, 0xe9, 0x22, 0x76, 0x5f, 0x25, 0x18, 0xfe, 0xdb, 0x9c, 0xba, 0x5f, 0x5b, 0x32, 0xbb, 0xfd, 0x7d,
    0x6c, 0x6e, 0xe2, 0x7a, 0x41, 0x1a, 0x53, 0xab, 0x5b, 0x0f, 0x58, 0xa4, 0x6c, 0xff, 0x73, 0x45, 0x6a, 0x35, 0x29, 0x52,
    0x1d, 0xb7, 0x50, 0xc3, 0x70, 0x9b, 0x0c, 0xfd, 0x91, 0xf6, 0x5a, 0x64, 0x3b, 0xfb, 0xc4, 0xce, 0x54, 0x54, 0xe4, 0x92,
    0x87, 0x08, 0x37, 0x45, 0x89, 0x5e, 0x6b, 0x5e, 0x71, 0x30, 0x73, 0x4a, 0x32, 0x2f, 0x17, 0x66, 0x49, 0x95, 0x08, 0xbb,
    0xc9, 0x3c, 0xdc, 0x60, 0x77, 0xc0, 0x94, 0xce, 0xf5, 0x62, 0x31, 0xaa, 0xc8, 0x6d, 0x15, 0x1e, 0xf4, 0x8b, 0x6e, 0xcb,
    0x4c, 0x1c, 0x7b, 0x07, 0x3d, 0xc9, 0x73, 0x73, 0xe9, 0x65, 0x57, 0x4a, 0x5b, 0x4a, 0xb4, 0xab, 0xba, 0x52, 0xdf, 0x1b,
    0x32, 0xd3, 0xd2, 0xf3, 0x18, 0xbd, 0x45, 0x0b, 0xa7, 0x94, 0xdd, 0xec, 0x62, 0xd8, 0x82, 0x36, 0x7d, 0x2b, 0x19, 0x95,
    0x46, 0x2b, 0x41, 0x7b, 0x82, 0x12, 0xa8, 0x6c, 0x0a, 0x6c, 0xef, 0x29, 0x46, 0x0e, 0x92, 0x46, 0x82, 0x26, 0x41, 0xed,
    0x36, 0x80, 0x84, 0x4b, 0x38, 0x1f, 0x0e, 0x1d, 0x91, 0x80, 0xdd, 0x3b, 0x66, 0xdd, 0xb7, 0xdd, 0xb8, 0x76, 0x5d, 0xa9,
    0x9b, 0x67, 0x33, 0x26, 0x8b, 0x4b, 0x73, 0xf0, 0xd2, 0x83, 0x90, 0xd9, 0xbc, 0xfc, 0xb8, 0x5a, 0x2c, 0x59, 0xff, 0xea,
    0x30, 0x79, 0x85, 0x7b, 0xba, 0xac, 0x27, 0x76, 0x63, 0xb4, 0xec, 0x28, 0x34, 0xb4, 0x75, 0x18, 0x28, 0x67, 0x93, 0xd5,
    0x84, 0xee, 0x30, 0xfd, 0x5c, 0x1b, 0xc7, 0xcf, 0x95, 0xc3, 0xbb, 0x9f, 0x9f, 0x8c, 0x51, 0xc5, 0xed, 0xbe, 0xf7, 0x3e,
    0x90, 0x8c, 0xf6, 0x75, 0x23, 0x0a, 0xe7, 0xcd, 0xbb, 0x9a, 0xd4, 0xc4, 0xc0, 0xf7, 0x2c, 0xce, 0x85, 0xc6, 0x62, 0x62,
    0xd1, 0x88, 0xe3, 0x84, 0x63, 0x5e, 0x71, 0x6b, 0x14, 0x0b, 0x58, 0x89, 0x8a, 0x77, 0xff, 0xfe, 0xfd, 0x0f, 0xbb, 0xb3,
    0xba, 0x34, 0x57, 0xfd, 0x7f, 0xd2, 0x47, 0xd1, 0x15, 0xd2, 0x3f, 0x38, 0xd6, 0x3b, 0xf0, 0x68, 0x33, 0x49, 0x7e, 0x5e,
    0x16, 0x20, 0x7a, 0x7a, 0x99, 0xd0, 0x3c, 0x35, 0x42, 0x95, 0x96, 0x1a, 0xb8, 0x5b, 0x6f, 0x26, 0x1a, 0x8c, 0x33, 0x93,
    0x93, 0x5b, 0x83, 0x3e, 0x72, 0x17, 0xa7, 0x94, 0xb6, 0x2e, 0x0d, 0x0d, 0x69, 0xf5, 0x7c, 0x63, 0x50, 0x1a, 0x19, 0x5b,
    0x3b, 0x63, 0x58, 0xf8, 0x50, 0x71, 0x89, 0x85, 0xac, 0x6a, 0xba, 0x3c, 0xa2, 0xb2, 0x76, 0xc0, 0xb0, 0x99, 0x8b, 0x05,
    0x9f, 0xcc, 0xa9, 0xe2, 0xdf, 0xdd, 0x55, 0x50, 0xd7, 0xcf, 0x18, 0xee, 0xbb, 0xdf, 0xc7, 0x72, 0x0c, 0x6e, 0xc2, 0xf5,
    0x54, 0x4a, 0x1c, 0x23, 0x19, 0x7d, 0x82, 0xe6, 0x94, 0x18, 0x03, 0x92, 0xb9, 0xc2, 0xee, 0x8f, 0x28, 0xd6, 0xd5, 0x48,
    0x3b, 0x1e, 0x7d, 0x71, 0xce, 0x1a, 0x54, 0x44, 0xd7, 0x72, 0x5e, 0x67, 0x19, 0x37, 0x20, 0x64, 0x3d, 0x9a, 0xfa, 0xb6,
    0xb4, 0x8f, 0x3d, 0x51, 0x53, 0xa0, 0xf4, 0x44, 0xd4, 0x68, 0x74, 0x4d, 0x84, 0x6b, 0x9b, 0xdc, 0x0d, 0xa2, 0x61, 0x85,
    0x3f, 0xc0, 0x8d, 0x00, 0x3e, 0x6b, 0x0a, 0x17, 0x3d, 0x27, 0x73, 0xe8, 0xd5, 0x00, 0xf4, 0xc6, 0xae, 0x83, 0xd9, 0x37,
    0x99, 0x90, 0xfe, 0xa2, 0xbe, 0x05, 0xa5, 0x8a, 0xd7, 0xef, 0xdd, 0x1f, 0xf5, 0x30, 0x51, 0xed, 0x0c, 0x3b, 0x09, 0xe9,
    0xe5, 0x19, 0x07, 0xd1, 0x18, 0x94, 0xec, 0x49, 0x2c, 0x1e, 0x87, 0xb1, 0x08, 0x76, 0x6f, 0x37, 0xa2, 0x36, 0x91, 0x5d,
    0x38, 0x2e, 0x50, 0xee, 0x7c, 0xf3, 0x6b, 0x9e, 0xa2, 0x3e, 0x96, 0x8a, 0x69, 0x67, 0x6b, 0x15, 0xaf, 0xdc, 0x92, 0xbe,
    0x48, 0x87, 0xde, 0x78, 0x85, 0xc7, 0xdd, 0x7f, 0x85, 0xe1, 0x81, 0xdb, 0xb7, 0x6c, 0x8f, 0x5b, 0xac, 0x35, 0x1f, 0x63,
    0x34, 0x20, 0x91, 0x9c, 0xca, 0x96, 0xaa, 0x20, 0x15, 0xe6, 0x64, 0xf1, 0x3b, 0x1f, 0x37, 0xe3, 0x39, 0x34, 0xd2, 0x0c,
    0x54, 0x72, 0x95, 0x36, 0xb5, 0x87, 0x03, 0xb9, 0x40, 0x45, 0xbc, 0x22, 0xda, 0xcc, 0x9a, 0x4a, 0x2d, 0x35, 0xa6, 0xc2,
    0x2e, 0x75, 0x2e, 0x4c, 0x38, 0x2a, 0x4f, 0xc4, 0xb3, 0xc9, 0x3a, 0x72, 0xb1, 0x31, 0x6e, 0xd8, 0x3b, 0xb7, 0xd8, 0xfb,
    0x28, 0xd9, 0xa6, 0x09, 0x46, 0xb2, 0x7d, 0xe7, 0xa9, 0x3c, 0xaf, 0x39, 0x72, 0x22, 0x72, 0x93, 0xf6, 0x27, 0x2a, 0xe1,
    0x9e, 0x28, 0x8f, 0x48, 0xe5, 0x0c, 0xb3, 0x58, 0x37, 0xdc, 0x52, 0xf4, 0xdc, 0xd4, 0xae, 0x60, 0xc8, 0xbe, 0x11, 0x45,
    0xa5, 0xf0, 0xf2, 0x54, 0x9a, 0xdd, 0x79, 0xd3, 0xe8, 0x2d, 0x3c, 0xaf, 0x15, 0x90, 0xf1, 0x1d, 0xb5, 0x4f, 0x85, 0xe1,
    0x52, 0x1c, 0x97, 0xf6, 0xce, 0xa1, 0x51, 0x2b, 0x1d, 0xaa, 0x6d, 0x5b, 0xb5, 0x41, 0xe1, 0xb9, 0x6c, 0xbb, 0xdd, 0x85,
    0xbf, 0x11, 0x5e, 0xa1, 0x4a, 0x55, 0x63, 0x2c, 0x11, 0xd8, 0xfe, 0xeb, 0xa4, 0x39, 0x3f, 0x3a, 0x8b, 0xd0, 0x27, 0xd7,
    0x8d, 0x49, 0xd0, 0xf6, 0xd5, 0x8c, 0xa7, 0x4a, 0x83, 0xab, 0xca, 0xfd, 0xdc, 0x9c, 0x83, 0x78, 0x81, 0xc9, 0x3d, 0x78,
    0x7a, 0x37, 0x0c, 0xda, 0x3b, 0xf7, 0xe5, 0x25, 0xd2, 0xde, 0xc1, 0xbf, 0x3e, 0xf5, 0xa8, 0x7a, 0x48, 0x8e, 0xe1, 0x18,
    0x97, 0x42, 0x57, 0x73, 0xa7, 0x73, 0x55, 0xe8, 0x3b, 0x9c, 0xdf, 0xd5, 0x85, 0x5b, 0xf3, 0x31, 0x36, 0x4d, 0x73, 0x1a,
    0xe2, 0xd1, 0x1f, 0xd8, 0x36, 0xaa, 0xe9, 0x84, 0xf6, 0x70, 0xd9, 0xdd, 0xec, 0xdd, 0xc0, 0xe2, 0x36, 0x98, 0x8a, 0x9b,
    0x0a, 0xd3, 0x38, 0x05, 0x9a, 0x98, 0x46, 0x07, 0x7b, 0x13, 0x82, 0x09, 0x68, 0x4f, 0x4f, 0x4f, 0x23, 0x78, 0x03, 0xfb,
    0x2f, 0x06, 0x4a, 0x56, 0x57, 0x2a, 0x8f, 0x78, 0x02, 0x91, 0x82, 0xec, 0xe6, 0xa0, 0xee, 0xaa, 0x84, 0xbe, 0xe3, 0x7b,
    0xa8, 0xce, 0x33, 0xca, 0xe1, 0x8d, 0x19, 0xe5, 0x75, 0xf6, 0x1f, 0x4d, 0x22, 0x58, 0xa2, 0x48, 0x13, 0x00, 0x00,
};

// protocolo.js: 26197 bytes, 6541 compactado
const uint8_t kWebAsset3[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x03, 0xa5, 0x3c, 0xd9, 0x72, 0xdb, 0x48, 0x92, 0xef, 0xfc, 0x8a,
    0x32, 0xc3, 0xe1, 0x00, 0xda, 0x10, 0xc4, 0x4b, 0xb4, 0x0e, 0xdb, 0x0a, 0x5a, 0x92, 0xdd, 0x9a, 0x96, 0x4d, 0xad, 0x44,
    0xab, 0x67, 0x87, 0xcd, 0xa6, 0x41, 0xb2, 0x48, 0x42, 0x26, 0x01, 0x1a, 0x00, 0x65, 0xaa, 0xd5, 0xda, 0x7f, 0x99, 0xd8,
    0x87, 0x8d, 0x7d, 0xd8, 0xa7, 0xf9, 0x04, 0xff, 0xd8, 0x66, 0x66, 0x1d, 0x28, 0x80, 0xa0, 0xe4, 0xf6, 0x38, 0x6c, 0x92,
    0xa8, 0x23, 0x2b, 0x2b, 0x33, 0x2b, 0xaf, 0x4a, 0x98, 0xaf, 0x16, 0x61, 0x94, 0xb0, 0x61, 0x18, 0xc4, 0x09, 0x3b, 0xbf,
    0x68, 0x77, 0xda, 0x47, 0xed, 0xb3, 0x36, 0x7b, 0xc5, 0x1a, 0x07, 0x25, 0x6e, 0xf6, 0xbd, 0x6d, 0x5f, 0xbc, 0x6f, 0x75,
    0x8a, 0x7a, 0x3e, 0xf4, 0xdf, 0xc0, 0xb4, 0x93, 0x4b, 0xe8, 0xaa, 0xbe, 0x58, 0xeb, 0x3b, 0x3f, 0xb9, 0x78, 0x7b, 0x7a,
    0x59, 0x30, 0xed, 0xf2, 0xe4, 0x3d, 0x4e, 0x6c, 0x21, 0xc8, 0xca, 0x6a, 0x3c, 0xce, 0x75, 0x9f, 0x1e, 0x43, 0xfb, 0x5d,
    0x69, 0x11, 0xd7, 0xf7, 0x59, 0xc5, 0x61, 0x13, 0x6f, 0xce, 0x17, 0xde, 0x68, 0x9f, 0x55, 0x1d, 0xe6, 0x07, 0xe3, 0x70,
    0x9f, 0xd5, 0x1c, 0xb6, 0xe0, 0xd1, 0xd8, 0x9f, 0xed, 0xb3, 0xba, 0x03, 0x93, 0xe6, 0x5e, 0x30, 0x82, 0xe6, 0x17, 0x0e,
    0xe3, 0x71, 0xe2, 0x25, 0x7e, 0x9c, 0xf8, 0x43, 0x2f, 0xde, 0x67, 0xbb, 0x0e, 0x9b, 0xc2, 0x43, 0x18, 0xf9, 0x43, 0xe8,
    0xde, 0x73, 0xd8, 0xc8, 0xf7, 0x26, 0x41, 0x88, 0xdd, 0xf0, 0x5c, 0xad, 0x38, 0xa5, 0x24, 0xf2, 0x6e, 0x00, 0x7c, 0x90,
    0xe0, 0x73, 0xd5, 0x29, 0xdd, 0xe7, 0x50, 0xe9, 0xb4, 0xde, 0x13, 0x2e, 0x62, 0xdd, 0x46, 0xc3, 0x58, 0x78, 0x57, 0xfd,
    0xbe, 0x02, 0x34, 0x6b, 0x15, 0xfd, 0x54, 0x03, 0x48, 0x7b, 0x06, 0x56, 0x8d, 0x3c, 0x56, 0xcd, 0x7a, 0x06, 0x2d, 0x78,
    0x2c, 0x65, 0xf0, 0xc2, 0x7e, 0x13, 0xaf, 0x9d, 0xa6, 0x49, 0x83, 0x2a, 0x82, 0x0e, 0xc6, 0xfe, 0x04, 0x7e, 0xef, 0x36,
    0xd5, 0x03, 0xe2, 0xb0, 0x57, 0xd7, 0x4f, 0x80, 0xc3, 0xae, 0x1e, 0x78, 0x55, 0x85, 0x27, 0xd8, 0x6b, 0x10, 0xce, 0xf9,
    0xb9, 0xc4, 0xbe, 0x0a, 0x24, 0xc4, 0xe7, 0x8f, 0xf1, 0x40, 0x20, 0xaf, 0x11, 0x3a, 0x09, 0x60, 0xed, 0x11, 0xe2, 0x09,
    0xf4, 0x61, 0x83, 0xa5, 0x3f, 0x83, 0x55, 0x6b, 0x0d, 0x22, 0x8d, 0xa0, 0xc9, 0xbb, 0xb3, 0xf6, 0x9b, 0xd6, 0x19, 0x90,
    0xa5, 0xde, 0xc8, 0x36, 0xf5, 0xaf, 0xea, 0x28, 0x08, 0xf5, 0x1c, 0x0d, 0x8f, 0xde, 0x0b, 0x7e, 0x7a, 0x8b, 0x19, 0x10,
    0x20, 0x22, 0x3e, 0xc6, 0xde, 0xec, 0xc6, 0x8b, 0x2e, 0xb8, 0x1f, 0xf8, 0x43, 0x1f, 0xdb, 0x00, 0x9f, 0xb1, 0x37, 0x00,
    0x04, 0x3c, 0xe2, 0xe9, 0x04, 0xf7, 0x3f, 0x0a, 0x23, 0x22, 0xdf, 0x9c, 0x8f, 0xfc, 0xe8, 0xcc, 0x9f, 0x40, 0xd7, 0x8e,
    0x7c, 0x3a, 0xe6, 0xf1, 0x8c, 0x1a, 0x80, 0x02, 0x7f, 0xf0, 0x08, 0x21, 0xbc, 0x00, 0x6e, 0x02, 0xa1, 0xf9, 0x79, 0x38,
    0x9b, 0xf9, 0xc1, 0x44, 0x8c, 0x07, 0x26, 0x99, 0x8d, 0x7a, 0x1a, 0x30, 0xc8, 0x5b, 0x26, 0x21, 0xf5, 0x89, 0x9d, 0x7a,
    0x0b, 0x6f, 0xe2, 0x45, 0x9d, 0x47, 0xe4, 0x01, 0xf6, 0xd2, 0xef, 0x5c, 0xb4, 0xae, 0x5a, 0xc7, 0x6d, 0x14, 0xec, 0x2e,
    0xa0, 0x0d, 0xd8, 0x02, 0x8e, 0xb0, 0x10, 0x42, 0xa9, 0x56, 0x7b, 0x05, 0x33, 0x8e, 0xda, 0x1f, 0xde, 0x9e, 0xc2, 0x19,
    0xba, 0xc0, 0x29, 0x38, 0x3e, 0x3f, 0xe8, 0xf2, 0xb4, 0x43, 0x24, 0x0a, 0x87, 0x7e, 0x18, 0x87, 0x24, 0xf5, 0xde, 0x90,
    0xfb, 0x84, 0x85, 0x14, 0x86, 0x91, 0x90, 0x7b, 0x6f, 0xb2, 0xf4, 0xa2, 0x91, 0x90, 0x2c, 0x80, 0x04, 0x50, 0xfc, 0x28,
    0x5c, 0x22, 0x99, 0x4a, 0x23, 0x1e, 0x03, 0xb4, 0x29, 0x1f, 0xfa, 0xd8, 0x89, 0x94, 0xf2, 0x26, 0x42, 0xa0, 0xf0, 0xdc,
    0xdc, 0x78, 0x33, 0x5f, 0x1d, 0x92, 0x15, 0x1f, 0x2e, 0x13, 0x82, 0xb8, 0xbb, 0xbe, 0xc5, 0x93, 0xcb, 0x0e, 0xec, 0x8e,
    0xd0, 0x89, 0x43, 0x24, 0x05, 0x3f, 0x03, 0x4c, 0x96, 0x91, 0x47, 0xb8, 0xcc, 0xc3, 0x51, 0x78, 0xc9, 0x27, 0xcb, 0x48,
    0xa0, 0x93, 0xf0, 0x99, 0x47, 0x3c, 0x1a, 0xdc, 0x2e, 0xbc, 0x58, 0x1c, 0x39, 0x64, 0x10, 0xe1, 0x57, 0x6d, 0x4a, 0xdc,
    0x8f, 0xa6, 0xde, 0x0d, 0x90, 0xb9, 0x5e, 0xcb, 0x72, 0x03, 0x30, 0x03, 0xb4, 0x85, 0x90, 0x5e, 0xe0, 0x19, 0x59, 0xa2,
    0xe4, 0xa1, 0x70, 0x6e, 0x40, 0x4b, 0x10, 0x29, 0x85, 0xbf, 0x86, 0xce, 0xcc, 0x4b, 0x78, 0x00, 0x02, 0x75, 0x85, 0x9b,
    0x15, 0x88, 0x65, 0x17, 0xdc, 0x55, 0x87, 0x22, 0xb3, 0x5e, 0x33, 0x7b, 0xe0, 0x00, 0xcf, 0x12, 0x17, 0xc7, 0xe0, 0x3c,
    0xe2, 0xb1, 0x47, 0x78, 0xb2, 0x85, 0x80, 0x71, 0x25, 0xe9, 0x58, 0x88, 0xe4, 0xf1, 0x69, 0xeb, 0x1d, 0xe2, 0x98, 0x01,
    0x57, 0x2d, 0x5a, 0xb3, 0x96, 0x25, 0x0d, 0xc0, 0x8f, 0xf9, 0xfc, 0xc2, 0x1b, 0xf9, 0xc8, 0x14, 0x96, 0x87, 0xdb, 0x3e,
    0x3f, 0x12, 0x5a, 0xf6, 0xce, 0x18, 0x06, 0x70, 0x57, 0x7e, 0xb0, 0x58, 0x26, 0x47, 0xe1, 0x7c, 0x31, 0xe3, 0xb8, 0x54,
    0x6d, 0x6d, 0x66, 0xeb, 0xea, 0xf4, 0x52, 0x88, 0x6a, 0xf9, 0xf8, 0xf4, 0xe2, 0xe4, 0xa8, 0xd5, 0xee, 0x1f, 0x7f, 0x3c,
    0x3f, 0x3b, 0x3d, 0x6a, 0x1d, 0xb7, 0xca, 0x0e, 0x2b, 0xb7, 0x3a, 0xad, 0xff, 0xf8, 0x78, 0xa2, 0xdb, 0xda, 0xd8, 0xa6,
    0x06, 0x9e, 0xf4, 0x5b, 0x67, 0x20, 0xea, 0x1f, 0x8e, 0x68, 0xe4, 0xfb, 0xf6, 0x71, 0xbb, 0xdf, 0xe8, 0x53, 0x27, 0x20,
    0x53, 0x76, 0x4a, 0xe5, 0xcb, 0xf6, 0xd1, 0x71, 0x1f, 0xac, 0x43, 0xab, 0x7f, 0xdc, 0xea, 0x5f, 0x9c, 0xbc, 0xbb, 0xa0,
    0x81, 0x9d, 0xf6, 0xbb, 0x77, 0x67, 0x30, 0xb7, 0x73, 0x7a, 0xd5, 0x2e, 0xe7, 0x25, 0x1d, 0xa1, 0x08, 0x74, 0xa6, 0xfe,
    0x08, 0x47, 0x8b, 0x2d, 0xe0, 0xaf, 0xf8, 0xab, 0x9f, 0x0c, 0xa7, 0xf8, 0x2b, 0xe1, 0xc3, 0x19, 0x88, 0x27, 0xfe, 0xf4,
    0xe2, 0x24, 0x0a, 0xfb, 0x43, 0x3f, 0xb9, 0xed, 0xcf, 0x41, 0x59, 0x60, 0x13, 0x9f, 0x44, 0x3c, 0xe9, 0xfb, 0xbe, 0x6e,
    0x08, 0x78, 0x38, 0xe1, 0xa1, 0x7c, 0x2c, 0x95, 0xe7, 0x7c, 0xe2, 0xf5, 0x47, 0x91, 0x7f, 0xc3, 0xf5, 0x88, 0xc5, 0xb0,
    0xcf, 0x83, 0x89, 0x1f, 0x18, 0x2d, 0x71, 0x1f, 0xd6, 0x88, 0x63, 0x7f, 0x58, 0x88, 0x62, 0xff, 0x7d, 0xeb, 0xef, 0x80,
    0x25, 0x61, 0xeb, 0xce, 0x60, 0x6e, 0x32, 0x65, 0x5b, 0xac, 0x9a, 0x3f, 0xb6, 0xb0, 0x7f, 0x62, 0xca, 0xd0, 0x9f, 0x7b,
    0x74, 0x6a, 0x03, 0xbe, 0x4c, 0x22, 0xc1, 0x9b, 0xe5, 0x2c, 0xa1, 0x56, 0x34, 0x56, 0x91, 0x3f, 0xe7, 0x7e, 0x24, 0x54,
    0x9b, 0x3a, 0x29, 0x8d, 0x75, 0x5e, 0x7d, 0xec, 0xb4, 0x3b, 0x20, 0xe7, 0x27, 0x04, 0x33, 0x58, 0x06, 0x43, 0x01, 0x34,
    0x0a, 0xe5, 0x81, 0x07, 0xa8, 0xe1, 0x67, 0x82, 0x38, 0x5c, 0x46, 0x89, 0xd0, 0x00, 0x81, 0x17, 0x76, 0x50, 0xae, 0x6e,
    0xf8, 0x8c, 0xc4, 0x28, 0x82, 0xb3, 0x1d, 0xd3, 0xd9, 0xde, 0x59, 0x5b, 0xe0, 0xfc, 0xe2, 0xe4, 0xb2, 0x25, 0x80, 0xf3,
    0x60, 0xba, 0x9c, 0x13, 0x74, 0x50, 0x1b, 0x23, 0xfe, 0x26, 0x0c, 0x13, 0xa1, 0x98, 0xf9, 0xfc, 0xfd, 0x12, 0x96, 0xc3,
    0xa5, 0xd7, 0xa5, 0x49, 0x5b, 0xfb, 0x6e, 0xf9, 0xe3, 0x39, 0x89, 0x4a, 0xfb, 0xd7, 0x0f, 0xf8, 0x7d, 0x76, 0xf2, 0xb6,
    0x83, 0xdf, 0x17, 0xa7, 0xef, 0x7e, 0xa6, 0x1f, 0x6f, 0xaa, 0xf4, 0x59, 0xa3, 0xcf, 0x3a, 0x7d, 0x36, 0x68, 0x20, 0xb5,
    0x5f, 0xd0, 0xe7, 0x19, 0xf5, 0x5e, 0xd0, 0xe7, 0x25, 0xb5, 0x5c, 0xd2, 0xef, 0x33, 0x1a, 0x7f, 0x41, 0x9f, 0xad, 0xea,
    0x1a, 0x7f, 0xce, 0x5a, 0xff, 0xd9, 0xfe, 0xd8, 0xe9, 0xff, 0x4c, 0x6e, 0x42, 0xb7, 0xd4, 0xdd, 0x02, 0xb4, 0xcd, 0x7f,
    0xf0, 0x17, 0x28, 0x54, 0x51, 0x9a, 0x19, 0x14, 0x21, 0x9c, 0xef, 0x17, 0xa4, 0xa2, 0xf7, 0x94, 0x96, 0x86, 0x7f, 0xb5,
    0x9e, 0xc3, 0x18, 0xdb, 0xde, 0x66, 0x15, 0x76, 0x7e, 0x59, 0xdf, 0x3e, 0x3e, 0x45, 0x39, 0x5c, 0x87, 0x56, 0x21, 0x80,
    0x02, 0x54, 0x21, 0x1c, 0xe8, 0xaa, 0x36, 0x24, 0x3c, 0x80, 0x56, 0x65, 0xad, 0x60, 0x14, 0x85, 0xfe, 0x68, 0xfb, 0xcc,
    0x0f, 0x96, 0xab, 0x52, 0x1e, 0xfb, 0xce, 0xc9, 0xd1, 0x59, 0xeb, 0xb2, 0xff, 0xf1, 0x12, 0x55, 0x6c, 0xb7, 0xb2, 0xda,
    0x41, 0x5c, 0x57, 0x3b, 0x55, 0xfa, 0xac, 0xe0, 0x67, 0x63, 0x8c, 0x9f, 0x9c, 0x5a, 0xaa, 0x23, 0xfa, 0x4d, 0xed, 0x9c,
    0x46, 0x56, 0x9a, 0xf8, 0x59, 0x1b, 0x52, 0xef, 0x1e, 0x7d, 0x0e, 0xa8, 0x85, 0x7a, 0xab, 0x9c, 0x7e, 0x8b, 0x4f, 0x9a,
    0x5b, 0x6b, 0x6e, 0xc0, 0xe0, 0xa8, 0x7d, 0x7c, 0x42, 0x9c, 0x6c, 0x45, 0x51, 0xf8, 0xf5, 0xe3, 0x82, 0xa8, 0x8d, 0x3f,
    0x8f, 0xc3, 0xaf, 0x81, 0x7e, 0x38, 0xe3, 0xe3, 0x44, 0x3f, 0x5c, 0xf8, 0x93, 0x29, 0x3d, 0x5d, 0x4e, 0xfd, 0x71, 0xa2,
    0xba, 0x7e, 0xe1, 0xb7, 0xff, 0xc0, 0xef, 0xa3, 0x10, 0x74, 0x66, 0x38, 0x13, 0xcd, 0xa5, 0x72, 0x6b, 0x66, 0x8e, 0x38,
    0xa2, 0x69, 0x0b, 0xb0, 0x6a, 0xb2, 0xe1, 0x4a, 0x7e, 0xff, 0x9d, 0xc4, 0xc8, 0x9f, 0xf8, 0xc9, 0x8e, 0xfe, 0x45, 0xb2,
    0x70, 0xf2, 0x65, 0xe9, 0xcd, 0x48, 0xf1, 0x00, 0x1d, 0x63, 0xdd, 0xb7, 0x87, 0xf2, 0xa0, 0xb4, 0xad, 0x50, 0x45, 0xc2,
    0x8b, 0x54, 0xad, 0x42, 0xa3, 0xc9, 0xc6, 0x71, 0x85, 0xfd, 0xc9, 0xac, 0x2a, 0x7b, 0xf9, 0x12, 0x98, 0x64, 0xa7, 0xbf,
    0x77, 0xec, 0x03, 0x64, 0xd6, 0x9b, 0xaa, 0xeb, 0x5e, 0x00, 0xe1, 0xce, 0x80, 0x89, 0x17, 0xf5, 0x2c, 0x99, 0x48, 0x9f,
    0x91, 0xac, 0x97, 0xee, 0x98, 0x3f, 0x12, 0xc7, 0x1b, 0x0c, 0xe2, 0x3e, 0x08, 0xa8, 0x7f, 0x13, 0xe1, 0x3e, 0xe2, 0x70,
    0x38, 0xea, 0x83, 0xdb, 0x37, 0xf7, 0x13, 0xb0, 0x09, 0x70, 0xa6, 0xbb, 0x15, 0x25, 0x7e, 0x64, 0xe5, 0x1d, 0x06, 0x7b,
    0x40, 0xfd, 0x05, 0x1e, 0x0b, 0x1f, 0x86, 0x1c, 0x46, 0x24, 0xd1, 0x92, 0xcb, 0x89, 0xd8, 0x04, 0x26, 0x62, 0x44, 0x87,
    0xb5, 0xca, 0xee, 0x1d, 0xb9, 0x4e, 0x55, 0xaf, 0x73, 0xf9, 0xb6, 0xc9, 0xac, 0xa3, 0xf3, 0x0e, 0x78, 0x68, 0xb5, 0xa6,
    0x5d, 0xb8, 0x60, 0xb5, 0x68, 0x91, 0xb1, 0x37, 0x8b, 0x1f, 0x5b, 0xa5, 0xa6, 0x57, 0xe9, 0xf0, 0xcf, 0x9f, 0x79, 0x00,
    0x56, 0xc7, 0xea, 0xfc, 0xda, 0xd9, 0x3e, 0xf9, 0xf5, 0xe8, 0x81, 0xe5, 0x2a, 0x7f, 0x65, 0x4f, 0x95, 0x74, 0xb5, 0xba,
    0x5e, 0xad, 0xf6, 0xf7, 0x5f, 0xda, 0x1b, 0x49, 0xf7, 0x83, 0x14, 0x6b, 0x68, 0xe8, 0x6f, 0xbd, 0xc4, 0x9b, 0xb1, 0xb7,
    0xcb, 0xe8, 0x96, 0x1d, 0x85, 0xc9, 0xaf, 0xcc, 0xba, 0x7c, 0x70, 0x3b, 0xd5, 0x0d, 0x5c, 0xfa, 0x1e, 0x02, 0xee, 0xe8,
    0x45, 0xdb, 0xa8, 0xf3, 0x63, 0x76, 0x1d, 0x4e, 0xe0, 0x33, 0xf0, 0xd8, 0xc9, 0x55, 0xfb, 0x11, 0xe1, 0xf8, 0xc1, 0x7d,
    0x36, 0xf3, 0x4b, 0x5e, 0x7e, 0xf8, 0xe5, 0xb1, 0x2d, 0x8a, 0x45, 0x7f, 0x60, 0x97, 0x79, 0xb5, 0xf1, 0xb7, 0xf6, 0x3b,
    0x65, 0x16, 0xc5, 0xd1, 0xd8, 0x6c, 0x17, 0xd1, 0xce, 0x9c, 0x74, 0xd4, 0xd9, 0x41, 0xba, 0xf4, 0xc1, 0xdf, 0x0f, 0x73,
    0xa2, 0x2d, 0xd1, 0xa5, 0xd6, 0x4d, 0xb8, 0x91, 0x8f, 0x24, 0x68, 0x23, 0xc8, 0x60, 0x00, 0x5b, 0x97, 0x60, 0x0d, 0xb1,
    0xf2, 0x63, 0x10, 0x0b, 0xa5, 0xf4, 0x87, 0xf1, 0x2b, 0x92, 0xca, 0x7f, 0x17, 0x66, 0x2a, 0x74, 0xa9, 0x90, 0xfd, 0x30,
    0xb0, 0x54, 0x9c, 0x40, 0x8e, 0x7e, 0x00, 0x98, 0x56, 0xc4, 0x42, 0x2a, 0xee, 0xc8, 0x1b, 0xdf, 0xd7, 0xfe, 0x13, 0x04,
    0x2b, 0x89, 0x2f, 0xc9, 0x0a, 0xa1, 0x25, 0x38, 0xc3, 0xde, 0xd0, 0x13, 0x11, 0xc8, 0x88, 0x0f, 0x42, 0x70, 0x6f, 0x78,
    0x7f, 0x49, 0x71, 0x26, 0xfc, 0x41, 0xdf, 0xfd, 0x36, 0x5c, 0x26, 0xfd, 0xa9, 0x54, 0x81, 0xe1, 0x8c, 0x8f, 0xfa, 0x43,
    0x34, 0x29, 0x1e, 0xc5, 0x68, 0xb5, 0x9d, 0x1d, 0xa7, 0x44, 0x8d, 0x22, 0x52, 0x43, 0x4f, 0x0e, 0xbd, 0xf0, 0x8a, 0x1c,
    0x2a, 0xa6, 0x93, 0x54, 0x08, 0x97, 0xb2, 0x1f, 0x2f, 0x07, 0x89, 0xbf, 0x10, 0xe2, 0xac, 0x8d, 0xc3, 0x59, 0xe7, 0xe4,
    0xe2, 0x43, 0xeb, 0x42, 0x0a, 0xb2, 0xb0, 0x06, 0x2a, 0x8b, 0x61, 0x67, 0x44, 0x79, 0x0c, 0x08, 0x26, 0x7e, 0x18, 0xc8,
    0xb8, 0xfe, 0xdc, 0x1b, 0x45, 0x5e, 0x68, 0xf9, 0x68, 0x57, 0x6c, 0x88, 0x42, 0xc0, 0x07, 0x5d, 0x46, 0x01, 0x3a, 0xe4,
    0x8a, 0x6a, 0x23, 0x0a, 0xd0, 0x1f, 0x10, 0xbd, 0x88, 0xcf, 0xbd, 0xc5, 0x3e, 0x03, 0x53, 0xea, 0xdd, 0xba, 0xe3, 0x28,
    0x9c, 0x5b, 0x77, 0x4c, 0x9c, 0xa1, 0xfd, 0x34, 0x93, 0x72, 0xef, 0x30, 0xab, 0xef, 0xb0, 0xcf, 0x36, 0x7b, 0xf5, 0x1a,
    0x3e, 0x9d, 0x12, 0x12, 0x91, 0x4e, 0xa5, 0x50, 0x10, 0x06, 0xff, 0x30, 0x4a, 0x9c, 0x25, 0x3c, 0x0a, 0x30, 0xfc, 0xd5,
    0xd6, 0xe9, 0x93, 0x88, 0xf1, 0xd9, 0xd3, 0x3b, 0x9f, 0x3d, 0x67, 0xd5, 0xfb, 0x4f, 0xb8, 0xfb, 0xfb, 0xb5, 0x5d, 0x89,
    0x90, 0x44, 0xee, 0xca, 0xdc, 0x50, 0x49, 0x70, 0xb1, 0xa2, 0xd9, 0x2d, 0xb1, 0x97, 0xcc, 0xac, 0x64, 0x99, 0x59, 0xc9,
    0x31, 0xb3, 0x4e, 0xbc, 0xd4, 0x4d, 0xb4, 0x4a, 0x34, 0xd7, 0x50, 0x4a, 0x26, 0x97, 0x2b, 0xeb, 0x5c, 0xae, 0xac, 0x76,
    0xc7, 0xb2, 0x35, 0xc3, 0xe6, 0x3c, 0x97, 0x2b, 0xeb, 0x5c, 0x96, 0x19, 0x0e, 0xc0, 0x62, 0x00, 0x12, 0x5d, 0x26, 0x57,
    0xb6, 0x1f, 0x89, 0x50, 0x49, 0x6e, 0x41, 0x4e, 0x19, 0xea, 0x78, 0x49, 0x22, 0x45, 0x1c, 0x8e, 0x37, 0x72, 0x46, 0xe6,
    0xb1, 0x24, 0x67, 0x7c, 0xe2, 0x4c, 0x56, 0x28, 0x6c, 0x9b, 0x62, 0xc1, 0x7b, 0x29, 0x65, 0x3e, 0x04, 0xcd, 0x10, 0x96,
    0xa3, 0x80, 0xdd, 0x60, 0x18, 0xbe, 0xa2, 0x29, 0x1f, 0x96, 0xf3, 0x01, 0x8f, 0x5c, 0x3f, 0x3e, 0x85, 0xee, 0x09, 0x8f,
    0xac, 0x1b, 0x9b, 0x3d, 0x7b, 0xc6, 0x6e, 0xd8, 0x6b, 0x10, 0x29, 0xf1, 0xeb, 0xe5, 0x2b, 0x1c, 0xad, 0x84, 0xd5, 0x9f,
    0x63, 0xe0, 0x00, 0x71, 0xcc, 0x0c, 0x21, 0xc5, 0x04, 0x64, 0xfb, 0xf7, 0xee, 0x6f, 0xab, 0x5a, 0x65, 0xeb, 0xb7, 0xd5,
    0x0b, 0xde, 0xfb, 0xe9, 0xe9, 0xb6, 0x8b, 0xf1, 0x2d, 0xf4, 0xe5, 0x34, 0x30, 0x52, 0x42, 0x44, 0xaa, 0xe9, 0xd4, 0xe4,
    0x76, 0xc1, 0xc3, 0x31, 0x8b, 0xd9, 0xab, 0x57, 0xaf, 0x20, 0xda, 0x4a, 0x22, 0x88, 0x66, 0xcb, 0xb8, 0x6e, 0xac, 0x34,
    0x39, 0x20, 0x52, 0xcd, 0x34, 0xbc, 0xc4, 0x04, 0x98, 0x9b, 0x26, 0x8e, 0xb0, 0x33, 0xc5, 0xaa, 0x78, 0xd9, 0x8f, 0xf1,
    0xe0, 0xaf, 0xaf, 0x9c, 0x2e, 0x04, 0xd3, 0x37, 0xaf, 0x92, 0x3b, 0x93, 0x62, 0x1d, 0x6b, 0x61, 0x88, 0xef, 0x93, 0x27,
    0x0b, 0x9a, 0x2e, 0x38, 0x60, 0x2d, 0x5c, 0x3c, 0x9e, 0x60, 0xff, 0xec, 0x6c, 0x2b, 0x9e, 0x55, 0x30, 0xc5, 0xd4, 0x2a,
    0xb1, 0x5b, 0xb8, 0xb9, 0x73, 0x2b, 0xb0, 0x1d, 0x84, 0x20, 0x78, 0x5e, 0x80, 0xe8, 0x96, 0x84, 0x7c, 0xf8, 0x31, 0x7d,
    0x03, 0x14, 0x3a, 0xd0, 0x04, 0x43, 0xfe, 0x56, 0xdb, 0xc1, 0x99, 0xfa, 0x44, 0xc3, 0x44, 0xd5, 0xcd, 0x6f, 0x78, 0x74,
    0x6b, 0x59, 0x11, 0x51, 0x25, 0xa2, 0x61, 0x69, 0x2e, 0xf4, 0xcf, 0x3f, 0x35, 0x82, 0x91, 0x93, 0x4e, 0x07, 0x9d, 0x64,
    0xe3, 0x1a, 0x25, 0x8d, 0xa7, 0xd4, 0x08, 0x6b, 0xf8, 0x19, 0xfb, 0xd3, 0x5a, 0xc2, 0xd1, 0x76, 0x3b, 0x47, 0x01, 0xa5,
    0x39, 0x9c, 0x8c, 0x4e, 0xa4, 0x85, 0x52, 0xe1, 0x81, 0x71, 0xf8, 0x60, 0x6f, 0x56, 0x20, 0x22, 0xd3, 0x62, 0x0d, 0x33,
    0x2c, 0x18, 0xe2, 0x52, 0xed, 0xc1, 0x35, 0x1f, 0x26, 0x2e, 0x26, 0x52, 0x7c, 0x1e, 0x5b, 0x08, 0x5c, 0xed, 0xbf, 0xfb,
    0x19, 0x4e, 0x45, 0x8f, 0x88, 0xa0, 0x10, 0x1a, 0x76, 0x3f, 0x83, 0x8b, 0x32, 0xcf, 0xec, 0x74, 0xe8, 0x92, 0x06, 0x5a,
    0xdf, 0xa7, 0xee, 0x5f, 0xd3, 0x33, 0xeb, 0x3c, 0xd3, 0x63, 0xb5, 0x3a, 0x78, 0x00, 0x5e, 0x4e, 0x41, 0xac, 0x8f, 0xcc,
    0x08, 0xb8, 0x35, 0x74, 0x95, 0xc6, 0xb1, 0xd7, 0xc5, 0x63, 0xe8, 0x0a, 0xb5, 0x42, 0x74, 0x57, 0x0f, 0x59, 0x01, 0x91,
    0x8a, 0xc5, 0xec, 0x17, 0x14, 0x32, 0xc5, 0x9b, 0x40, 0xab, 0xfe, 0xee, 0x90, 0xb8, 0x1f, 0xf6, 0x94, 0x10, 0x14, 0x72,
    0xc6, 0x9b, 0x2f, 0x42, 0xd0, 0x32, 0x22, 0xe5, 0x17, 0x0b, 0xe6, 0x88, 0x03, 0x1a, 0x2d, 0xfd, 0x00, 0x04, 0xbb, 0x90,
    0x39, 0xb0, 0x22, 0x88, 0x44, 0x86, 0x3b, 0x4f, 0xd6, 0xd8, 0xe3, 0x82, 0x18, 0xe3, 0x90, 0x9e, 0xb4, 0x4f, 0x07, 0x25,
    0x7f, 0xcc, 0xac, 0x27, 0x1b, 0xe9, 0x62, 0x8b, 0x25, 0xdd, 0xc5, 0x32, 0x9e, 0x5a, 0x65, 0xd5, 0x5c, 0x86, 0x79, 0x7a,
    0xcb, 0xe3, 0x30, 0x3a, 0xf1, 0x86, 0x53, 0xcb, 0x5a, 0x28, 0xe5, 0x7a, 0x97, 0x02, 0xcd, 0xca, 0x61, 0x06, 0xda, 0x27,
    0x39, 0x1f, 0x0c, 0xdd, 0x3d, 0x75, 0x7f, 0x52, 0xd8, 0x3c, 0x2a, 0xe5, 0x9b, 0xe1, 0xa8, 0x09, 0x08, 0xeb, 0x5e, 0xc2,
    0xd3, 0x44, 0x10, 0xb4, 0x07, 0xff, 0x9d, 0x78, 0xfa, 0x64, 0x23, 0x53, 0x36, 0x80, 0x97, 0xc3, 0xee, 0xd5, 0x30, 0x5c,
    0x43, 0x9e, 0x19, 0x1a, 0x8f, 0xbc, 0xd4, 0x4c, 0xe4, 0x10, 0x70, 0x5b, 0xf3, 0x78, 0x82, 0xe9, 0x5a, 0x38, 0x06, 0xc6,
    0xf9, 0x92, 0xbc, 0xc3, 0xe4, 0xd5, 0x24, 0xb0, 0x02, 0xfe, 0x95, 0x9d, 0xc0, 0xd8, 0x08, 0x07, 0xdb, 0x6a, 0x74, 0x06,
    0xd4, 0x30, 0x1c, 0xf9, 0x63, 0x4c, 0xbd, 0x77, 0xa0, 0x33, 0xb4, 0x62, 0xb0, 0xec, 0xde, 0x3c, 0x95, 0x89, 0x01, 0xc8,
    0x03, 0x42, 0xf9, 0x08, 0xfb, 0xdc, 0x15, 0xb2, 0x8b, 0xfd, 0x07, 0x25, 0x60, 0x0c, 0xb3, 0xe0, 0x1c, 0x30, 0x72, 0x7a,
    0x0e, 0xe0, 0xeb, 0x65, 0xaa, 0xb1, 0x51, 0x99, 0xc0, 0x33, 0x8c, 0x24, 0xaf, 0x89, 0xf9, 0xcf, 0x9f, 0xdb, 0x6c, 0xd0,
    0xf5, 0x7b, 0x30, 0x36, 0x76, 0x87, 0x53, 0x2f, 0x3a, 0x0a, 0x47, 0xbc, 0x95, 0x80, 0x71, 0xd4, 0xbb, 0x1c, 0x64, 0xd0,
    0x1a, 0xf1, 0x1c, 0x62, 0x83, 0x14, 0xa7, 0xb1, 0x3f, 0x07, 0x38, 0x03, 0xd7, 0x0f, 0x46, 0x7c, 0xd5, 0x1e, 0x5b, 0x15,
    0xc9, 0x0a, 0x6c, 0x7f, 0x89, 0x0e, 0x98, 0x84, 0x18, 0x2c, 0x67, 0x33, 0xd1, 0x33, 0x70, 0xc1, 0x13, 0xf0, 0x08, 0x7b,
    0x18, 0x64, 0xbb, 0x98, 0xbb, 0xb6, 0x2c, 0x61, 0x79, 0x57, 0xec, 0xc9, 0x2b, 0x74, 0xdb, 0x72, 0xd3, 0xc4, 0x52, 0x78,
    0x1c, 0x2e, 0xc9, 0x24, 0x91, 0xe5, 0x3f, 0x92, 0x98, 0x5b, 0xae, 0xeb, 0x1a, 0x30, 0xc1, 0xe1, 0x40, 0xb0, 0xe9, 0x5e,
    0x32, 0x06, 0x8a, 0x1d, 0x02, 0x98, 0x7d, 0x09, 0x56, 0x79, 0x01, 0xcb, 0x7a, 0x0d, 0x4d, 0xe0, 0x00, 0x5c, 0x17, 0xc2,
    0xc2, 0x1a, 0x74, 0xc3, 0x1e, 0xa6, 0x20, 0xe0, 0x1b, 0x3d, 0xb3, 0x1e, 0xfa, 0x9e, 0xbb, 0x76, 0xda, 0x52, 0xa3, 0x96,
    0x6a, 0xd3, 0x68, 0xaa, 0x53, 0x53, 0xad, 0x01, 0xa8, 0xbf, 0x7e, 0xfd, 0x1a, 0x98, 0xa0, 0x60, 0xd7, 0x1a, 0x19, 0xd8,
    0xdf, 0x0d, 0xfa, 0xa0, 0x40, 0x8f, 0x4b, 0x26, 0x08, 0x13, 0x2f, 0xac, 0xe9, 0x46, 0xc9, 0x40, 0x33, 0x2d, 0xb4, 0x13,
    0x80, 0x02, 0xfa, 0xf0, 0xc4, 0xea, 0x2a, 0x23, 0xab, 0xcc, 0x2a, 0x50, 0x4e, 0x1a, 0x3c, 0xa7, 0xc0, 0xaa, 0x1e, 0x82,
    0x8f, 0x41, 0x0e, 0x5c, 0x6a, 0xc8, 0x8c, 0xa6, 0xd4, 0x70, 0x95, 0xd2, 0xd3, 0xcb, 0x9e, 0x51, 0x2e, 0x07, 0xfc, 0x2f,
    0xa3, 0x0d, 0xc8, 0x01, 0x3b, 0xdc, 0xd0, 0x83, 0x44, 0x2c, 0xee, 0x7a, 0x8d, 0xd4, 0x94, 0x7d, 0x3d, 0xbd, 0x87, 0x9c,
    0x24, 0x0a, 0x75, 0xe3, 0xe4, 0xbc, 0x1f, 0x38, 0x5d, 0xb5, 0x66, 0x4e, 0x9a, 0xf3, 0xd4, 0x34, 0x84, 0x5a, 0xd2, 0x13,
    0x78, 0xa4, 0x83, 0x06, 0x21, 0xa8, 0xf2, 0x04, 0xa1, 0x4c, 0xa6, 0xe4, 0xc4, 0x03, 0xb5, 0xa1, 0xeb, 0xaa, 0xfe, 0x50,
    0x67, 0x0d, 0x01, 0x27, 0xd3, 0x28, 0xfc, 0x2a, 0x74, 0x46, 0x59, 0xc2, 0x03, 0x23, 0x86, 0xa7, 0xd3, 0x0b, 0xa6, 0x21,
    0x76, 0x60, 0x3e, 0xdd, 0x4e, 0x85, 0x73, 0x01, 0x28, 0xe5, 0x7c, 0xd8, 0x83, 0x52, 0x56, 0xb3, 0x00, 0xf7, 0x54, 0x74,
    0x33, 0xa0, 0xc4, 0x8f, 0x08, 0x70, 0x06, 0x94, 0x73, 0x5a, 0x8f, 0x65, 0x8c, 0xc3, 0x02, 0x31, 0x58, 0x0d, 0x84, 0x4e,
    0xc7, 0x55, 0x36, 0x53, 0xaa, 0x74, 0x60, 0xb8, 0x9a, 0xe6, 0x06, 0x35, 0x71, 0xba, 0xd5, 0xbd, 0x1e, 0x03, 0xfe, 0xd9,
    0xac, 0x60, 0x4b, 0x7e, 0x70, 0xf3, 0xed, 0x9f, 0x68, 0x0f, 0x70, 0x27, 0x05, 0xfe, 0x1a, 0x13, 0xd3, 0xd1, 0xb8, 0x56,
    0x71, 0xab, 0x99, 0x15, 0x5f, 0x65, 0xc8, 0x96, 0x2e, 0x58, 0xab, 0x7c, 0xe7, 0x82, 0xa9, 0x8b, 0x0b, 0x2b, 0xad, 0x2b,
    0x2f, 0x63, 0xfb, 0x4d, 0x14, 0x14, 0x20, 0x40, 0x4e, 0x7c, 0x24, 0x0d, 0x04, 0x04, 0xc0, 0x06, 0xd5, 0x45, 0x76, 0x59,
    0xea, 0x82, 0x03, 0x51, 0xb4, 0x7c, 0x01, 0x73, 0x74, 0x68, 0x28, 0x76, 0x41, 0xfb, 0xce, 0x44, 0x88, 0xd0, 0x8e, 0xcc,
    0x4a, 0xa3, 0x44, 0xd0, 0x49, 0x28, 0x90, 0xb5, 0x9a, 0x2d, 0xc2, 0x45, 0x62, 0x8c, 0x20, 0xd4, 0x93, 0x9c, 0x4f, 0xfd,
    0x38, 0x41, 0xe4, 0x39, 0x58, 0xa4, 0x52, 0x15, 0x2e, 0x90, 0x11, 0xc7, 0x48, 0x20, 0xf4, 0x3a, 0x50, 0xe9, 0x99, 0x8e,
    0xd7, 0xa1, 0xbc, 0xc8, 0x72, 0xd5, 0x25, 0x16, 0x9e, 0x7a, 0xd2, 0x52, 0xeb, 0xae, 0x97, 0x1e, 0x9b, 0xbd, 0xe3, 0xa2,
    0x19, 0x0f, 0x28, 0xb1, 0x23, 0xf2, 0x4a, 0x4d, 0x97, 0x67, 0x83, 0x12, 0x13, 0xee, 0x6b, 0xaa, 0xc4, 0x64, 0x91, 0x83,
    0x03, 0xae, 0x18, 0x06, 0xc0, 0x8e, 0xf6, 0x3e, 0xb5, 0x72, 0xd2, 0xe6, 0x7f, 0xe8, 0xa6, 0x11, 0xb0, 0x63, 0x7a, 0xa1,
    0xcb, 0x58, 0x2b, 0x9d, 0x6c, 0x2b, 0xea, 0x2a, 0xa7, 0x54, 0xe4, 0xaf, 0x1a, 0xd0, 0xd3, 0xd0, 0x98, 0x96, 0xc8, 0x44,
    0xc6, 0xba, 0x25, 0x8d, 0x8a, 0x75, 0x93, 0x98, 0xe7, 0xa4, 0xee, 0xab, 0x0c, 0x89, 0x9d, 0x92, 0x62, 0x07, 0x90, 0x63,
    0xa3, 0xaa, 0x4b, 0x7d, 0x35, 0xc7, 0x8c, 0xc1, 0x6c, 0xbc, 0xd5, 0x78, 0xd8, 0x4b, 0xcb, 0x81, 0xd3, 0xe6, 0xc3, 0x51,
    0x15, 0x02, 0xcf, 0x41, 0xf1, 0xfd, 0x64, 0x9e, 0xb9, 0xef, 0xd7, 0x9d, 0x92, 0x8d, 0x83, 0x5b, 0x08, 0x6f, 0xb3, 0xac,
    0xa4, 0x26, 0x90, 0xc3, 0x38, 0xf1, 0x80, 0x90, 0xe0, 0xb5, 0xa7, 0x7c, 0x05, 0x62, 0x8a, 0xde, 0xfd, 0x3c, 0xc3, 0x05,
    0x1c, 0x75, 0x84, 0x6f, 0x48, 0x53, 0x54, 0x74, 0xfa, 0x0a, 0xb6, 0x36, 0xf7, 0x92, 0x30, 0xa6, 0xdb, 0xe5, 0xc6, 0x3e,
    0xeb, 0xa6, 0xf2, 0xa1, 0xf6, 0xe2, 0x18, 0xdb, 0x80, 0x03, 0x55, 0xcf, 0x0c, 0xba, 0xaa, 0x3b, 0x69, 0x05, 0x84, 0x93,
    0xd1, 0x6b, 0x3d, 0xa7, 0x54, 0xcb, 0x8e, 0xad, 0xd1, 0x8d, 0x94, 0xa9, 0xbf, 0x01, 0x5e, 0x35, 0x3b, 0xa6, 0x4a, 0xb7,
    0x4d, 0xd9, 0x31, 0x98, 0x5f, 0xa0, 0x63, 0xaa, 0xb0, 0xed, 0xde, 0xf4, 0x52, 0xcd, 0x7f, 0x03, 0x2a, 0x4c, 0x95, 0xe9,
    0x50, 0x26, 0x81, 0x1c, 0x1e, 0x90, 0xc4, 0xd2, 0xa1, 0x3c, 0xc0, 0x02, 0xf4, 0x32, 0xf2, 0xbe, 0xfd, 0xcf, 0xb7, 0xff,
    0x0e, 0x81, 0xd6, 0x6c, 0x39, 0x67, 0x28, 0x83, 0x5f, 0xbd, 0x88, 0xb3, 0xb9, 0xe7, 0xc7, 0xa0, 0x10, 0x6e, 0xc2, 0x03,
    0x50, 0x2a, 0x4b, 0x50, 0x01, 0x7f, 0x70, 0xe6, 0xb1, 0xc5, 0xb7, 0x7f, 0x4e, 0xfc, 0xc0, 0x2b, 0x0b, 0x43, 0x90, 0xad,
    0x05, 0x10, 0x49, 0x40, 0xbb, 0xb4, 0x2f, 0xe1, 0x4b, 0xb4, 0x10, 0xf0, 0xda, 0x52, 0x69, 0x5d, 0x82, 0x69, 0x82, 0xba,
    0x60, 0x9d, 0x1c, 0x36, 0x99, 0x85, 0x03, 0x6f, 0x46, 0x2e, 0xa9, 0x90, 0x20, 0x74, 0x20, 0x8d, 0x3d, 0x1e, 0xac, 0x1b,
    0x4d, 0xf2, 0x5e, 0x4d, 0xe5, 0x94, 0x5b, 0xb0, 0xd8, 0xf2, 0x49, 0x6d, 0x4f, 0xca, 0x1e, 0x63, 0x6d, 0x8b, 0x12, 0x2f,
    0xc2, 0xb4, 0x76, 0x5f, 0x08, 0x1b, 0xf0, 0x20, 0x58, 0xa5, 0xfb, 0xbc, 0xd4, 0x18, 0x0c, 0x01, 0xd7, 0x6c, 0x22, 0x2d,
    0xaf, 0xa7, 0x87, 0x8e, 0xce, 0x8b, 0x0a, 0xc3, 0x29, 0x93, 0x6a, 0x84, 0x89, 0x54, 0xd8, 0x32, 0xb3, 0x36, 0xe8, 0xe2,
    0xbd, 0x80, 0x99, 0x5c, 0x23, 0x0c, 0x6b, 0x28, 0xd6, 0xdd, 0x46, 0x8f, 0xd1, 0x85, 0x8a, 0xdc, 0xc8, 0x0d, 0xcd, 0xad,
    0x89, 0xd0, 0x31, 0x9d, 0x02, 0x9b, 0xa8, 0x7f, 0xff, 0x1e, 0x04, 0x20, 0x24, 0x02, 0x0a, 0x52, 0x01, 0xde, 0x99, 0xcc,
    0xde, 0xa0, 0xbb, 0x23, 0x5d, 0xcc, 0xa6, 0x74, 0x2f, 0x0b, 0xf3, 0x7c, 0x44, 0x4b, 0xb9, 0x31, 0x33, 0xd9, 0x37, 0xe8,
    0xee, 0xf6, 0x64, 0x02, 0xd7, 0xc8, 0xf7, 0x0d, 0xba, 0x7b, 0xbd, 0x82, 0x7c, 0x1f, 0x90, 0xaa, 0xd2, 0xcb, 0xa5, 0xfc,
    0xa0, 0x0d, 0xe9, 0x97, 0x4f, 0xfb, 0x41, 0x33, 0x50, 0x32, 0x35, 0x63, 0x82, 0x32, 0x0d, 0xc3, 0xa1, 0x00, 0x1f, 0xfa,
    0x19, 0xfb, 0x2f, 0x2b, 0x6f, 0x7a, 0xfe, 0x2c, 0x36, 0x30, 0x7f, 0x59, 0x06, 0xbe, 0xc3, 0x21, 0xa0, 0xfb, 0xe1, 0x86,
    0xe1, 0x10, 0xa0, 0x82, 0xfd, 0x4e, 0x6f, 0xe0, 0xe3, 0xe5, 0x9b, 0x87, 0xfc, 0x00, 0xe2, 0x93, 0x91, 0xe9, 0x7c, 0x23,
    0x92, 0x15, 0x7a, 0xdf, 0xb9, 0x5d, 0xdb, 0x4e, 0x69, 0x2d, 0x09, 0xba, 0x61, 0x4a, 0x8e, 0x2c, 0xc2, 0x5f, 0x10, 0xd9,
    0x55, 0xc3, 0x73, 0x28, 0x8a, 0x11, 0x55, 0x62, 0x43, 0x06, 0x85, 0x4a, 0x7b, 0x63, 0x42, 0x50, 0x9c, 0x76, 0x69, 0x19,
    0xf4, 0x91, 0x4f, 0xcd, 0x8c, 0x88, 0x1f, 0x0b, 0x9c, 0xe8, 0x94, 0x98, 0x60, 0x72, 0x31, 0xa2, 0xd1, 0x93, 0x6d, 0xb4,
    0x47, 0xda, 0x89, 0xc9, 0x65, 0xa5, 0xbe, 0x9f, 0x99, 0xd2, 0x30, 0x0d, 0x8b, 0x53, 0x5d, 0x12, 0x9b, 0xd3, 0x60, 0x1c,
    0x22, 0xc9, 0x29, 0xc8, 0x46, 0x73, 0x71, 0xff, 0xa8, 0x9f, 0x81, 0x95, 0x83, 0xa9, 0x97, 0xa1, 0xcb, 0x2c, 0x29, 0x4a,
    0xb2, 0x08, 0x8e, 0x7b, 0xc3, 0xa3, 0x18, 0xce, 0x2e, 0xe8, 0x24, 0xbc, 0xad, 0xc3, 0xbf, 0x3d, 0xfb, 0x7b, 0xfc, 0x10,
    0x45, 0xe7, 0x9c, 0x47, 0x52, 0xfa, 0x6e, 0x8f, 0x84, 0xfd, 0x3b, 0x1e, 0x49, 0xe9, 0x07, 0x3c, 0x12, 0x41, 0x38, 0x17,
    0xeb, 0x55, 0x46, 0xb4, 0xe1, 0x8a, 0x6a, 0x8a, 0xc1, 0xac, 0x90, 0x06, 0x13, 0x8d, 0x86, 0xe7, 0xe2, 0x94, 0x80, 0x52,
    0xda, 0x0d, 0xc1, 0xf4, 0x13, 0xa2, 0x0a, 0x06, 0x02, 0x18, 0x37, 0xe2, 0x3f, 0xe2, 0xd8, 0xd4, 0x1a, 0xdf, 0xef, 0x88,
    0x10, 0xc7, 0x07, 0x6b, 0xb1, 0xdb, 0xcb, 0x7c, 0xc0, 0x80, 0x6c, 0xa6, 0xaa, 0x1c, 0x2f, 0xb5, 0x35, 0xe0, 0x92, 0xa3,
    0xb9, 0xd2, 0x3c, 0xcf, 0x05, 0x6a, 0x34, 0xe0, 0xb5, 0x51, 0x79, 0x7b, 0xc8, 0xca, 0xeb, 0x06, 0x99, 0x7d, 0x01, 0x3b,
    0x8b, 0x04, 0x53, 0xd6, 0xf8, 0x00, 0x4b, 0x7c, 0xe0, 0x28, 0xf0, 0x09, 0x74, 0x58, 0x47, 0x49, 0x34, 0x7b, 0xfe, 0x76,
    0xc7, 0x2e, 0x83, 0x21, 0xfe, 0xa4, 0x67, 0x7b, 0x41, 0xe2, 0x4f, 0x42, 0x88, 0x7c, 0xa3, 0x30, 0x09, 0x87, 0xe1, 0x2c,
    0x64, 0x4f, 0xef, 0x70, 0x39, 0x38, 0xb3, 0xa9, 0x7d, 0x0f, 0xb5, 0xf9, 0xff, 0x84, 0x4a, 0x44, 0x8f, 0x15, 0xe1, 0x9e,
    0xa1, 0x52, 0x07, 0xd9, 0x2c, 0x3d, 0x49, 0xf4, 0x03, 0x9b, 0xcf, 0x5c, 0x05, 0x3c, 0x16, 0x2a, 0x35, 0x90, 0x1d, 0xeb,
    0x9a, 0x51, 0x5f, 0x46, 0x89, 0xb3, 0x01, 0x7b, 0xc3, 0x0d, 0x54, 0x7b, 0xf7, 0x2e, 0x7e, 0xd7, 0xe4, 0x77, 0xbd, 0x77,
    0x0f, 0xa8, 0x07, 0xe7, 0xf2, 0xfa, 0x06, 0x4d, 0x8f, 0x28, 0xb6, 0x95, 0xe6, 0x16, 0x1f, 0x95, 0x60, 0x51, 0x03, 0x9a,
    0x20, 0xef, 0xc6, 0x8f, 0xc3, 0x78, 0x63, 0xe8, 0x5a, 0x21, 0xf9, 0x00, 0xa9, 0x13, 0xaa, 0x6a, 0xdf, 0x30, 0xdf, 0x0d,
    0xd3, 0x7c, 0xef, 0xac, 0x9b, 0xef, 0x66, 0xce, 0x7c, 0x93, 0xc9, 0xcb, 0x1b, 0xd1, 0x3d, 0x69, 0x44, 0xc1, 0xc0, 0x49,
    0x2b, 0x5a, 0x2a, 0xb4, 0xa2, 0x60, 0xec, 0x8a, 0xcd, 0x28, 0x15, 0x1a, 0xad, 0xdb, 0xd1, 0x6a, 0x7d, 0x83, 0x21, 0x6d,
    0x28, 0xb3, 0x6b, 0x18, 0xd2, 0x9d, 0x62, 0x43, 0x8a, 0x1b, 0xc8, 0x6a, 0x79, 0xe2, 0xa0, 0x34, 0x4e, 0x28, 0x9f, 0x65,
    0xa6, 0xdb, 0x9d, 0x52, 0xb1, 0xd9, 0xd9, 0x2b, 0x34, 0x3b, 0xec, 0x21, 0xb3, 0xb3, 0xb7, 0xd9, 0xec, 0xe0, 0x3d, 0xf3,
    0xfd, 0x83, 0x3a, 0xf9, 0x48, 0x14, 0x5a, 0x5b, 0x81, 0x91, 0x22, 0x4d, 0x75, 0xb0, 0x60, 0x70, 0xb7, 0xb2, 0x6a, 0x50,
    0xc5, 0x14, 0xd6, 0x52, 0x1b, 0x3a, 0x38, 0xe8, 0xd9, 0x8f, 0x9c, 0xff, 0x0b, 0x1e, 0x2f, 0x42, 0x90, 0xa8, 0x42, 0x1d,
    0x20, 0x5c, 0x76, 0x5a, 0x1e, 0xf5, 0x96, 0x3e, 0xf1, 0xb8, 0x9a, 0x68, 0xa8, 0xaa, 0x86, 0x9d, 0xa6, 0x68, 0xa8, 0xad,
    0xe9, 0x04, 0xf3, 0x20, 0x45, 0x72, 0x35, 0xb4, 0xe8, 0x70, 0x3e, 0xe7, 0x78, 0xe2, 0x87, 0x21, 0x3b, 0xbb, 0x6a, 0x18,
    0x26, 0x0a, 0xe5, 0xfe, 0x11, 0xac, 0x4f, 0x8c, 0x82, 0xf3, 0x8d, 0x98, 0x9b, 0x55, 0xe9, 0x19, 0xf4, 0x37, 0x20, 0x47,
    0xe3, 0xbf, 0xfd, 0x9f, 0x9c, 0xa0, 0x8d, 0x67, 0x9c, 0x9e, 0xf9, 0x91, 0x34, 0x81, 0xc7, 0x5e, 0xe2, 0x5d, 0xf9, 0xfc,
    0x2b, 0xac, 0x38, 0x58, 0x8e, 0xc7, 0x3c, 0x72, 0x20, 0x58, 0xc4, 0x18, 0xac, 0x3d, 0x1e, 0x83, 0xa6, 0x56, 0x4f, 0x67,
    0x84, 0x8d, 0x9e, 0xbd, 0xac, 0x36, 0x31, 0x6f, 0x20, 0x12, 0x9a, 0x23, 0x77, 0xc2, 0x13, 0x64, 0x63, 0xb5, 0x89, 0x16,
    0x1f, 0xa3, 0x0d, 0x3d, 0x70, 0x26, 0x12, 0xab, 0xb9, 0x81, 0xf5, 0xda, 0xda, 0x40, 0x2c, 0x6a, 0x4f, 0x47, 0x5a, 0xa0,
    0xe3, 0x76, 0x2a, 0xfb, 0xb8, 0x8e, 0x85, 0x12, 0xb9, 0xd8, 0xdb, 0x93, 0x0f, 0x98, 0x20, 0xb5, 0xe9, 0xa2, 0x36, 0x6d,
    0x68, 0xa0, 0xc7, 0xb3, 0x8f, 0x6b, 0xd1, 0x63, 0x53, 0xe4, 0xb0, 0xb4, 0x5e, 0x32, 0xb4, 0x0c, 0x1c, 0x9a, 0x9b, 0x70,
    0x96, 0x78, 0x71, 0x3f, 0x16, 0xe3, 0x11, 0xd6, 0xcc, 0xc3, 0xca, 0x6b, 0x44, 0xc0, 0x6a, 0xda, 0x58, 0x5d, 0xce, 0xa9,
    0x60, 0x93, 0x1a, 0xaa, 0xd8, 0x12, 0xc3, 0x14, 0x0a, 0xa4, 0xa8, 0xa9, 0x86, 0x4d, 0x53, 0xee, 0x2d, 0xc4, 0xb1, 0x45,
    0x28, 0x75, 0x68, 0x2a, 0x2d, 0xfc, 0xd9, 0xd4, 0x13, 0x6d, 0xdd, 0x06, 0xa8, 0xa6, 0x06, 0x84, 0x8f, 0xf8, 0x16, 0x42,
    0xa3, 0xd9, 0x23, 0x53, 0xb8, 0x24, 0x58, 0x58, 0xd3, 0x3e, 0x0a, 0xd5, 0xf2, 0x0d, 0xf4, 0xcc, 0x23, 0x7e, 0x0d, 0x91,
    0x9a, 0x47, 0x35, 0x40, 0xb8, 0xa5, 0x9d, 0x1a, 0x42, 0x13, 0x25, 0xcc, 0x84, 0x28, 0x35, 0xe2, 0x26, 0x65, 0x63, 0x1f,
    0xc8, 0x41, 0x2a, 0x8a, 0x3a, 0x10, 0xaa, 0x1f, 0x47, 0xa8, 0x08, 0x46, 0x7d, 0xa0, 0x5a, 0xda, 0xb3, 0x9b, 0xe9, 0x31,
    0xe6, 0x34, 0x2b, 0xf6, 0x86, 0xa3, 0x6a, 0x08, 0xe6, 0xcf, 0xea, 0x35, 0x83, 0x8d, 0x52, 0xa9, 0x5f, 0x44, 0xc8, 0x0a,
    0x1f, 0x36, 0x7f, 0xfb, 0x17, 0xb6, 0x8b, 0xda, 0x57, 0xc3, 0xd0, 0x60, 0x9d, 0xae, 0x97, 0x4c, 0x5d, 0xa0, 0x12, 0x05,
    0x78, 0x4e, 0x16, 0x8e, 0x7a, 0xa1, 0x41, 0x4f, 0x90, 0xa5, 0xdd, 0x18, 0xee, 0x77, 0x7b, 0xc5, 0xb7, 0x1c, 0x81, 0x74,
    0x5d, 0xd5, 0x50, 0x71, 0x93, 0x03, 0x96, 0xc0, 0x8b, 0x61, 0x13, 0xc0, 0xb4, 0x65, 0xad, 0x81, 0x79, 0xb4, 0x3a, 0x4a,
    0x06, 0x78, 0xb2, 0x3e, 0xc6, 0x42, 0x89, 0x20, 0x85, 0xe8, 0x69, 0xea, 0x9e, 0x8c, 0xdc, 0x00, 0x5f, 0xc0, 0xfc, 0x78,
    0xca, 0xc6, 0x0a, 0x4b, 0xa0, 0xc3, 0x29, 0x8d, 0xd9, 0x63, 0x64, 0x3c, 0x4e, 0xdf, 0x17, 0xd9, 0x48, 0x48, 0xe3, 0x9d,
    0x92, 0xef, 0x39, 0xdd, 0x34, 0xfc, 0xdb, 0xbf, 0xc4, 0xf8, 0x82, 0xbc, 0x27, 0xbd, 0x09, 0x42, 0x77, 0x32, 0xda, 0x56,
    0xd6, 0x41, 0x99, 0xd6, 0x55, 0x9e, 0x93, 0xfa, 0xf5, 0x68, 0x79, 0x7f, 0x83, 0x6d, 0x99, 0x3b, 0x9c, 0x0d, 0xe7, 0x67,
    0x81, 0x65, 0xf6, 0xfd, 0x94, 0xba, 0x32, 0x4b, 0x69, 0xeb, 0x9e, 0xd0, 0xb0, 0xb1, 0x25, 0xe3, 0xcd, 0x8d, 0x3b, 0xc3,
    0xdc, 0xa3, 0xb5, 0x27, 0xd9, 0x88, 0x35, 0x04, 0x24, 0x6a, 0xe0, 0x85, 0xfd, 0x44, 0x8c, 0x4a, 0x3b, 0xaa, 0x04, 0x1b,
    0x5c, 0x9f, 0x58, 0x1b, 0x3e, 0x78, 0xea, 0x7b, 0xda, 0x6d, 0xc0, 0xa7, 0x81, 0xf4, 0x19, 0xd0, 0x06, 0xd1, 0x0b, 0x29,
    0x60, 0xd5, 0x01, 0xc9, 0x95, 0xe0, 0xb3, 0xc4, 0x11, 0xa4, 0x9e, 0x4d, 0x16, 0x3e, 0xa6, 0xa1, 0xc1, 0x57, 0x99, 0xd0,
    0xeb, 0x07, 0x46, 0x37, 0x9c, 0xb0, 0x12, 0x9f, 0x8d, 0xfb, 0xf1, 0xd4, 0xab, 0xed, 0x34, 0xf7, 0x11, 0xae, 0xf7, 0x33,
    0x5f, 0x65, 0x5c, 0x8e, 0x5d, 0x24, 0x23, 0xba, 0x1c, 0xf2, 0x6d, 0x9b, 0x4d, 0xb7, 0x51, 0x44, 0xcd, 0xdc, 0x8d, 0x14,
    0xde, 0x86, 0x61, 0x82, 0x80, 0xfa, 0x24, 0xff, 0xf7, 0xc5, 0x55, 0xd5, 0xe3, 0xa7, 0x31, 0x7d, 0xdb, 0x65, 0xa3, 0x14,
    0xa5, 0x2f, 0x32, 0xe4, 0x2d, 0xd5, 0xcc, 0xa3, 0x03, 0x49, 0x19, 0x9f, 0x74, 0x54, 0x7a, 0x3a, 0x29, 0x1c, 0x43, 0xa9,
    0xd3, 0xb7, 0x6e, 0x77, 0xc4, 0x4d, 0xcc, 0x22, 0xa5, 0x15, 0x65, 0xc0, 0x82, 0xb1, 0x27, 0xea, 0x75, 0x16, 0x43, 0x0a,
    0x3b, 0x38, 0x88, 0x0b, 0x26, 0xf4, 0xb1, 0x78, 0xb1, 0x97, 0x56, 0x6e, 0x89, 0x91, 0x59, 0x01, 0x04, 0x65, 0x58, 0xdd,
    0xcd, 0xc9, 0x9c, 0x18, 0x97, 0x11, 0xba, 0x42, 0x3d, 0x81, 0x62, 0xb7, 0x6b, 0x4a, 0x64, 0x8a, 0x9b, 0x28, 0xb4, 0x52,
    0xa8, 0x6d, 0xe0, 0x86, 0x5c, 0xa7, 0x98, 0x1d, 0x60, 0xc9, 0x14, 0x13, 0x68, 0x5b, 0x4a, 0xea, 0xd0, 0xdb, 0x33, 0xf6,
    0x57, 0x58, 0x6f, 0x14, 0x64, 0x0b, 0x8d, 0x74, 0xc6, 0x1e, 0x6d, 0x12, 0x29, 0x94, 0x6c, 0xad, 0xd1, 0x94, 0xaf, 0x84,
    0x39, 0xbc, 0xa1, 0xe1, 0x9f, 0x2a, 0xab, 0xa7, 0x77, 0x37, 0x6e, 0x12, 0x0a, 0xb4, 0xd1, 0xd6, 0xb8, 0x0b, 0x6f, 0x74,
    0x09, 0xe8, 0x26, 0x16, 0x08, 0x5a, 0xb9, 0x52, 0xb6, 0xef, 0x3f, 0xad, 0x27, 0xd0, 0x13, 0xf4, 0xcc, 0x0d, 0x79, 0x48,
    0x8a, 0x83, 0xdc, 0x05, 0x66, 0xbc, 0x64, 0xb9, 0x44, 0xe2, 0xe2, 0x13, 0x56, 0x48, 0x04, 0x54, 0xd9, 0x54, 0x86, 0x8d,
    0x13, 0x36, 0x16, 0xf6, 0xd8, 0x40, 0x01, 0xfc, 0x4e, 0xb5, 0xee, 0x08, 0x35, 0x2e, 0xd6, 0x1c, 0xc8, 0xfd, 0x8b, 0x52,
    0x02, 0x2e, 0x6c, 0xb3, 0x84, 0xc9, 0x8b, 0x01, 0x72, 0x84, 0xc6, 0x8d, 0xc0, 0xa0, 0x5b, 0x2a, 0x9f, 0x61, 0xa9, 0xc4,
    0x8c, 0xc7, 0x31, 0x3b, 0xb9, 0x3c, 0xaf, 0xd7, 0xb6, 0x2e, 0xeb, 0xfb, 0x6c, 0xa3, 0x54, 0x42, 0x70, 0x08, 0x61, 0xd1,
    0x68, 0x39, 0x5f, 0xd8, 0x65, 0xa7, 0xa4, 0x03, 0xa5, 0x7d, 0x88, 0x8b, 0xf2, 0x31, 0x78, 0xf9, 0xb0, 0x7c, 0xaf, 0xde,
    0x7b, 0x53, 0xbd, 0x42, 0xf9, 0xa9, 0x4e, 0xf3, 0x3c, 0xab, 0x11, 0xd0, 0xa6, 0xfa, 0x3f, 0xc1, 0x02, 0x4a, 0x78, 0x9e,
    0xde, 0x25, 0x52, 0x52, 0xcc, 0x5e, 0x14, 0x89, 0xa7, 0x77, 0x8b, 0xa1, 0x78, 0x40, 0x13, 0x4f, 0x80, 0x80, 0x42, 0xee,
    0x75, 0x08, 0xd2, 0x59, 0x66, 0xc8, 0x24, 0xe8, 0xf3, 0x46, 0xa3, 0xa8, 0x06, 0xd6, 0x19, 0x10, 0x5d, 0x25, 0x3c, 0x88,
    0xbd, 0x2d, 0x70, 0x10, 0xeb, 0xb5, 0xb8, 0xbe, 0x05, 0xeb, 0x6d, 0xe9, 0x5e, 0xb6, 0xb5, 0x18, 0xfb, 0xde, 0x11, 0xdb,
    0xe2, 0x3a, 0xa4, 0x23, 0x84, 0x9e, 0xde, 0x75, 0x17, 0x43, 0xca, 0x34, 0x20, 0xec, 0x5e, 0x16, 0xb8, 0x7a, 0xfc, 0x2d,
    0x28, 0x3f, 0xe6, 0x04, 0xbf, 0x13, 0x6f, 0x1f, 0xa2, 0x1c, 0x8a, 0x20, 0xe2, 0x67, 0x1f, 0x4d, 0x41, 0x45, 0x5c, 0x09,
    0x16, 0x5e, 0x6e, 0x0a, 0xed, 0x21, 0x5f, 0x5b, 0xdc, 0xac, 0x3a, 0x42, 0xf5, 0x66, 0x63, 0xde, 0xaa, 0xc7, 0xbb, 0x28,
    0xd3, 0xe2, 0xfa, 0xde, 0x5a, 0x61, 0x72, 0xb6, 0xf6, 0x02, 0xc4, 0x61, 0xc5, 0xb6, 0x18, 0xd0, 0x1d, 0xa4, 0x61, 0x95,
    0x5a, 0x26, 0x88, 0x5b, 0xe9, 0xf6, 0x4f, 0x1e, 0x95, 0x17, 0xd0, 0x83, 0xf6, 0x7c, 0x4e, 0xf6, 0xbc, 0x94, 0xbe, 0x2e,
    0xd2, 0xd5, 0xc8, 0xf7, 0xd2, 0xeb, 0x8c, 0x81, 0x9f, 0x64, 0xcb, 0x4e, 0xa0, 0x41, 0x57, 0xe4, 0x49, 0xd0, 0xcf, 0x64,
    0xa1, 0x28, 0x74, 0xd9, 0x36, 0xc0, 0xfd, 0x13, 0xeb, 0xe4, 0xe0, 0xd9, 0x17, 0x35, 0x22, 0xb8, 0xd8, 0x54, 0x2c, 0x86,
    0x3f, 0x6f, 0xc4, 0x4f, 0x84, 0x25, 0xc8, 0xf3, 0x4a, 0x12, 0x48, 0x1e, 0x58, 0x2f, 0xa1, 0xfb, 0x87, 0xa6, 0x4c, 0x6d,
    0xe3, 0xb3, 0x2a, 0xbc, 0xc3, 0xdf, 0x2f, 0x5f, 0xe1, 0xbd, 0xf6, 0x5d, 0x69, 0x4a, 0xef, 0x87, 0x50, 0xf5, 0xb6, 0xf8,
    0x5b, 0x31, 0x5f, 0x4c, 0xe9, 0x75, 0x71, 0xec, 0x16, 0xc3, 0xf7, 0x0d, 0x71, 0xc1, 0x6e, 0xf6, 0x7d, 0x15, 0x63, 0x86,
    0x39, 0xf2, 0xbe, 0x84, 0xd2, 0x1b, 0x73, 0x8d, 0x4c, 0x77, 0xe5, 0xb0, 0x5b, 0x4a, 0xb9, 0x29, 0x4c, 0xab, 0x40, 0xe5,
    0x6e, 0xbc, 0x4b, 0xd9, 0x09, 0x74, 0x53, 0x77, 0x49, 0x57, 0xda, 0x98, 0x7e, 0x16, 0xcd, 0x35, 0xdd, 0x5c, 0x87, 0xe6,
    0x03, 0xc2, 0x73, 0x85, 0x3b, 0x68, 0x36, 0x64, 0xee, 0x68, 0x85, 0x7b, 0xd8, 0xa2, 0xc7, 0x2d, 0xca, 0x25, 0x09, 0x14,
    0x6f, 0x33, 0x83, 0x6e, 0xd7, 0x07, 0xa9, 0x04, 0x2e, 0x15, 0x78, 0x08, 0x2a, 0xeb, 0x24, 0xb5, 0x6e, 0xaa, 0x49, 0xaa,
    0x19, 0xa3, 0x1a, 0xaa, 0x29, 0x1d, 0xb5, 0xab, 0x35, 0xc5, 0x7c, 0x43, 0xed, 0x5a, 0x42, 0xe6, 0x2f, 0x88, 0x7d, 0x4c,
    0x34, 0x59, 0xd4, 0x30, 0xe1, 0x73, 0x07, 0x53, 0x27, 0x3c, 0xc6, 0xa8, 0x7d, 0x11, 0xfa, 0xc6, 0xd5, 0xd3, 0x7c, 0x39,
    0x0a, 0x97, 0xb0, 0x09, 0xea, 0x66, 0xbf, 0xcb, 0xfe, 0x83, 0x0d, 0xf9, 0x4f, 0x71, 0xef, 0x2d, 0x9d, 0x48, 0xc4, 0x4d,
    0x4c, 0x57, 0x72, 0x04, 0x3a, 0x9c, 0xa9, 0x15, 0xbb, 0x7e, 0xef, 0xf9, 0xf3, 0x34, 0xfd, 0x28, 0x5b, 0x0d, 0xa4, 0xd3,
    0x74, 0x4a, 0xfc, 0x46, 0x49, 0xba, 0x25, 0x5d, 0x25, 0x12, 0x5b, 0xb1, 0x98, 0x2e, 0xdf, 0xd2, 0x96, 0x43, 0x8e, 0x31,
    0x57, 0x3d, 0x28, 0xac, 0xe2, 0x53, 0xb9, 0x34, 0x51, 0xfa, 0x41, 0x22, 0x8c, 0xce, 0x73, 0x2a, 0xd1, 0x23, 0xd8, 0xaa,
    0x78, 0xa2, 0xed, 0x4a, 0x83, 0xcc, 0xa8, 0x18, 0x51, 0xd6, 0x40, 0x8a, 0xb3, 0x43, 0x92, 0x9c, 0x96, 0x53, 0xe3, 0x6e,
    0xfc, 0x60, 0xc9, 0x25, 0x17, 0x09, 0xa8, 0xc2, 0x06, 0x4f, 0x12, 0xc1, 0x55, 0x87, 0x29, 0x01, 0x29, 0xa1, 0x11, 0x46,
    0x83, 0x32, 0x72, 0x11, 0x9f, 0x90, 0x29, 0x12, 0x2f, 0x1e, 0x74, 0x8d, 0x32, 0x91, 0x1e, 0xea, 0x55, 0xd9, 0x8c, 0x37,
    0x7a, 0x92, 0x8e, 0x16, 0x81, 0x7e, 0x96, 0xbe, 0x22, 0x24, 0xb3, 0x9a, 0x74, 0xd9, 0x2c, 0xfb, 0xd4, 0x8b, 0x42, 0x87,
    0xac, 0xa6, 0xbb, 0x8a, 0xca, 0x55, 0x76, 0x65, 0x6f, 0xc9, 0x22, 0x34, 0xdc, 0xdc, 0x3b, 0x16, 0xe0, 0x6a, 0x0c, 0x67,
    0xcb, 0x11, 0x08, 0x91, 0xa8, 0x83, 0xc1, 0x62, 0xa0, 0x0a, 0xdb, 0x57, 0x75, 0x3c, 0x46, 0xf1, 0xc9, 0x21, 0xab, 0xd7,
    0xe4, 0xfd, 0x75, 0x11, 0x77, 0x5b, 0x94, 0x98, 0x42, 0xee, 0x8e, 0x67, 0xde, 0x44, 0x54, 0xce, 0x8a, 0xd7, 0x37, 0xd7,
    0x79, 0x4b, 0x23, 0x1e, 0xe6, 0xac, 0x7c, 0xdd, 0x1a, 0xdf, 0x60, 0xc5, 0xe4, 0x28, 0xbe, 0x03, 0x3c, 0xf2, 0x87, 0x5c,
    0xb8, 0xd4, 0x18, 0x84, 0x0f, 0xc3, 0x79, 0x47, 0xd4, 0x57, 0x0a, 0x6f, 0x2c, 0x15, 0xf6, 0x80, 0xae, 0xb5, 0x16, 0xbe,
    0x71, 0x9d, 0x9e, 0xbf, 0x77, 0x08, 0x74, 0xc2, 0x9e, 0xa0, 0xf6, 0x30, 0x83, 0x68, 0x14, 0x1e, 0x88, 0x35, 0xcc, 0x32,
    0x54, 0x51, 0x48, 0x22, 0xdb, 0xa9, 0x5e, 0xa8, 0xb4, 0x56, 0x27, 0x2f, 0x7b, 0x73, 0xed, 0xaa, 0xb0, 0x5d, 0xf6, 0x8a,
    0xca, 0x9c, 0x4c, 0x55, 0xbc, 0xbe, 0x16, 0xd3, 0x5b, 0xc2, 0x92, 0x5c, 0x31, 0x9c, 0x9c, 0x00, 0x9b, 0x05, 0xaa, 0x96,
    0x94, 0x26, 0x68, 0x39, 0x09, 0x8a, 0xb5, 0xc3, 0x1c, 0xdd, 0xf4, 0xe8, 0x8a, 0x7c, 0x02, 0xcb, 0x73, 0x98, 0x51, 0x99,
    0x36, 0xe3, 0x51, 0x5a, 0xd8, 0xac, 0xb5, 0x03, 0x34, 0x6d, 0xff, 0x7e, 0x73, 0x68, 0xfd, 0x36, 0x7a, 0x6e, 0xff, 0xe6,
    0x9a, 0x5f, 0xd6, 0xe1, 0xfe, 0x96, 0xd5, 0xad, 0x6c, 0xed, 0xb5, 0xb6, 0xfe, 0xe1, 0x6d, 0xfd, 0xe1, 0x6e, 0xf5, 0x9e,
    0xdb, 0xf6, 0x21, 0xb4, 0xfe, 0xf6, 0x3c, 0xd7, 0x7a, 0xf8, 0x74, 0xdb, 0xc5, 0x57, 0xb3, 0x2d, 0xe9, 0xba, 0xc5, 0x36,
    0xe0, 0xec, 0xcf, 0x2d, 0xc3, 0xed, 0x99, 0xe3, 0xc6, 0xee, 0x30, 0x2f, 0xd1, 0x15, 0xd5, 0xe4, 0xd6, 0x1c, 0x95, 0xb3,
    0xc3, 0xf4, 0x53, 0x2d, 0xf3, 0x84, 0x1a, 0x9a, 0x18, 0xbe, 0xcf, 0xe6, 0x78, 0x85, 0x78, 0x48, 0x5f, 0x6e, 0x0c, 0xa2,
    0x91, 0x58, 0x65, 0xb7, 0x8c, 0x6e, 0x95, 0x70, 0xb2, 0xb5, 0x9f, 0xbd, 0x82, 0xad, 0xc0, 0x1e, 0x2d, 0x4f, 0xdb, 0xd7,
    0x5b, 0xd9, 0x32, 0x50, 0x4e, 0xfd, 0x0a, 0xcf, 0xdc, 0x93, 0xdb, 0x5c, 0x35, 0x5d, 0x91, 0x26, 0xac, 0x1b, 0x2a, 0x70,
    0xe5, 0x06, 0x78, 0xbb, 0x83, 0x21, 0xe8, 0x2d, 0xfd, 0xd4, 0xf3, 0x65, 0xcf, 0x4b, 0xd9, 0xae, 0x2c, 0x42, 0x55, 0x2d,
    0xe7, 0xc2, 0x06, 0x94, 0x5f, 0x41, 0x2b, 0x1b, 0x0d, 0x06, 0x10, 0x63, 0xd4, 0x2b, 0x5a, 0xc4, 0x68, 0x10, 0x47, 0x72,
    0x95, 0x6d, 0x52, 0xab, 0x14, 0x61, 0x2e, 0x22, 0x05, 0x6f, 0x65, 0x99, 0x73, 0x9c, 0x0c, 0x50, 0x3b, 0x77, 0xbf, 0x85,
    0x25, 0x55, 0x34, 0x1a, 0xf6, 0xa0, 0x68, 0xf7, 0x85, 0x49, 0x44, 0xa8, 0x0d, 0xb7, 0xb3, 0x20, 0xe4, 0x96, 0xe0, 0x04,
    0x8f, 0xc1, 0x73, 0x1b, 0x69, 0xfc, 0xb7, 0xe4, 0x76, 0xbf, 0x6c, 0xe8, 0xaf, 0x9a, 0xd3, 0xbf, 0x98, 0xba, 0x55, 0x9e,
    0xd9, 0x05, 0xc9, 0x20, 0x88, 0x9c, 0x7a, 0x29, 0x60, 0x91, 0x86, 0x3e, 0x5f, 0xf2, 0x7d, 0x5f, 0xd4, 0xed, 0x23, 0x55,
    0xcb, 0x07, 0x5f, 0xf4, 0x32, 0x52, 0x74, 0x40, 0xa3, 0xbf, 0x54, 0xbf, 0xbf, 0xd8, 0x39, 0x8e, 0xc0, 0x24, 0xe4, 0xa2,
    0x31, 0x0b, 0x5a, 0xd2, 0x21, 0xaa, 0x2c, 0x08, 0x20, 0x7c, 0x31, 0x9a, 0xef, 0x55, 0x47, 0xa5, 0xe8, 0xcc, 0x05, 0x61,
    0x87, 0xcf, 0x17, 0xa1, 0x35, 0xa5, 0xd7, 0x67, 0x46, 0x51, 0xf8, 0x11, 0x35, 0x61, 0xb5, 0xd9, 0x6c, 0xbe, 0x50, 0xc6,
    0xe5, 0x89, 0xe0, 0xfe, 0xd4, 0x0d, 0x0a, 0xeb, 0x38, 0xc7, 0x78, 0x2c, 0x97, 0xe2, 0x5c, 0x6a, 0xee, 0xa1, 0x37, 0x04,
    0xbe, 0xcf, 0x32, 0x66, 0xdb, 0x1a, 0xae, 0x26, 0x0b, 0x04, 0x82, 0xc8, 0x70, 0x77, 0x07, 0xc2, 0xaa, 0xb1, 0x35, 0x75,
    0x17, 0x3b, 0xa0, 0xe6, 0x9f, 0x43, 0x43, 0x63, 0x4f, 0xb5, 0xec, 0xed, 0x89, 0x96, 0x4a, 0x55, 0xb6, 0xe0, 0xcb, 0x1c,
    0x7a, 0xbe, 0xb7, 0x92, 0xf3, 0xb3, 0x93, 0x14, 0x18, 0x3d, 0x09, 0xc1, 0x18, 0x39, 0x20, 0x4a, 0xe7, 0x11, 0x8a, 0x51,
    0x08, 0x8c, 0xb6, 0x10, 0x8f, 0x9f, 0xe8, 0x35, 0x28, 0x1b, 0xd0, 0xc4, 0x77, 0x5d, 0x28, 0x13, 0x69, 0x8e, 0x80, 0x95,
    0xcc, 0x11, 0xc5, 0x09, 0x22, 0x9d, 0x5b, 0x30, 0x32, 0xe1, 0xe6, 0x2d, 0x87, 0xa3, 0x1c, 0xea, 0xd5, 0x86, 0xf8, 0xb0,
    0x26, 0xe2, 0x43, 0x5b, 0x46, 0x06, 0x9b, 0xe2, 0x02, 0x5c, 0x23, 0xd6, 0x26, 0x5f, 0xbd, 0xdb, 0xf1, 0xc4, 0x7c, 0xb7,
    0x03, 0x19, 0xb5, 0xfd, 0x3b, 0xe9, 0x3d, 0x6f, 0x6b, 0xdc, 0xbb, 0xab, 0xdd, 0xdb, 0x3f, 0x3d, 0xdd, 0xf6, 0xd5, 0xdb,
    0x2a, 0xb9, 0xdc, 0x1e, 0x5f, 0x81, 0xf7, 0x81, 0xef, 0xd0, 0x17, 0x17, 0x98, 0xe5, 0xb3, 0xf9, 0x18, 0x39, 0x26, 0xe0,
    0xbb, 0x6f, 0xbb, 0xee, 0xf6, 0xc4, 0xa6, 0x7b, 0x53, 0xd0, 0x72, 0xd6, 0x54, 0xbc, 0x98, 0xe3, 0x45, 0x31, 0x3f, 0x0d,
    0x12, 0x94, 0x24, 0xd8, 0x5c, 0xe1, 0x16, 0x26, 0xf8, 0x3f, 0x86, 0xbc, 0xf1, 0x86, 0x9f, 0x97, 0x0b, 0x34, 0x8c, 0x22,
    0xf6, 0x4b, 0x0f, 0xf2, 0x9d, 0xa8, 0xbf, 0x8b, 0x29, 0x72, 0x9a, 0xb0, 0x7b, 0xb4, 0x86, 0x1a, 0x99, 0xbf, 0x5d, 0xb6,
    0x3f, 0xb8, 0x62, 0x9b, 0xfe, 0xf8, 0x16, 0xe2, 0x76, 0x59, 0xab, 0xb2, 0xcf, 0x74, 0x05, 0x99, 0x80, 0x07, 0x56, 0x63,
    0x16, 0x0e, 0xd2, 0x8c, 0xcf, 0x7a, 0x89, 0x9a, 0xad, 0xfe, 0xf3, 0x0b, 0xcc, 0x63, 0xe1, 0x52, 0xf2, 0xff, 0x90, 0x89,
    0x61, 0xc9, 0x7b, 0x87, 0x84, 0x1b, 0xf6, 0x50, 0xb8, 0x03, 0xd0, 0xc7, 0x12, 0x7f, 0x0a, 0xdc, 0x95, 0xdf, 0x76, 0x7d,
    0x50, 0x4a, 0xa2, 0x5b, 0x78, 0xb8, 0x06, 0x9c, 0x09, 0x53, 0x22, 0x87, 0x1c, 0x04, 0x80, 0xd8, 0x10, 0x29, 0x97, 0x2b,
    0x18, 0x0d, 0x45, 0xf4, 0xcf, 0x02, 0xbc, 0x14, 0xff, 0xf6, 0xbf, 0x34, 0xb1, 0xac, 0x6f, 0xff, 0xae, 0x8d, 0x37, 0x24,
    0xae, 0x5d, 0xdc, 0x53, 0xe6, 0x35, 0x1e, 0x7d, 0x16, 0xd7, 0xab, 0xb7, 0x84, 0xa4, 0x88, 0x39, 0xaa, 0xdc, 0x81, 0xa0,
    0x5d, 0xbb, 0xaa, 0x5a, 0x88, 0x20, 0xcd, 0x54, 0x24, 0xbf, 0x25, 0xc8, 0x51, 0x4e, 0x59, 0xf1, 0x97, 0x0a, 0x6c, 0xae,
    0xe5, 0x8d, 0xb9, 0xbc, 0xa3, 0xbb, 0x16, 0x26, 0x5f, 0x5f, 0xd0, 0x5d, 0xab, 0x7b, 0x73, 0xf3, 0x8e, 0xee, 0x1a, 0x4e,
    0x98, 0x28, 0x9d, 0x39, 0x3c, 0x94, 0xf5, 0x35, 0xea, 0xae, 0x19, 0x96, 0xce, 0xbe, 0xd1, 0x71, 0xad, 0xde, 0xe8, 0x28,
    0x1d, 0xb2, 0x6b, 0xf3, 0x42, 0x3a, 0xad, 0x89, 0xb3, 0x88, 0x91, 0xb9, 0xc2, 0x5a, 0x51, 0x11, 0xbd, 0xe9, 0xbd, 0x40,
    0x58, 0xd3, 0xd6, 0xb5, 0xe3, 0x45, 0x35, 0x0c, 0x28, 0xe0, 0xa2, 0x18, 0x00, 0x02, 0x9c, 0x9a, 0x78, 0x7a, 0xa8, 0xe4,
    0x67, 0x40, 0x82, 0x51, 0x78, 0x92, 0xa8, 0xba, 0x21, 0x53, 0x62, 0x22, 0x59, 0xbe, 0x9c, 0x33, 0x39, 0x6d, 0x84, 0x89,
    0x55, 0xb2, 0x2e, 0x51, 0x38, 0xe3, 0xc5, 0x2a, 0x80, 0xca, 0xe9, 0x8e, 0xc3, 0x0b, 0x0c, 0xe4, 0x01, 0x93, 0x10, 0x5c,
    0x7b, 0xfe, 0x15, 0x48, 0x30, 0x7a, 0xfc, 0xcd, 0x02, 0x1c, 0xa9, 0x2f, 0x85, 0xc4, 0x83, 0x71, 0x2f, 0xa4, 0x1b, 0xf4,
    0xd5, 0x90, 0xba, 0xf3, 0xd2, 0x75, 0xc3, 0xf4, 0xc6, 0x01, 0xd5, 0x6c, 0xc9, 0x8a, 0x57, 0x7f, 0x84, 0xf9, 0x4f, 0x37,
    0x06, 0x6f, 0x97, 0x5b, 0x18, 0xf7, 0x8a, 0xe2, 0x10, 0xa4, 0xa9, 0x6a, 0xad, 0x08, 0xbc, 0xd6, 0xdc, 0x6e, 0xd3, 0xc7,
    0x4d, 0x4b, 0x56, 0x8d, 0x73, 0x93, 0x3b, 0xec, 0x43, 0x94, 0xe2, 0xff, 0x07, 0x88, 0xa8, 0x94, 0x63, 0x37, 0x4b, 0x00,
    0x00,
};

// textos.js: 8234 bytes, 3046 compactado
const uint8_t kWebAsset4[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x03, 0x9d, 0x58, 0xdd, 0x72, 0xdb, 0xc6, 0x15, 0xbe, 0xd7, 0x53,
    0x6c, 0x78, 0x91, 0x80, 0xa9, 0x04, 0xc9, 0xb2, 0xeb, 0xa6, 0x52, 0x95, 0x0c, 0x4d, 0x52, 0xaa, 0xc6, 0x92, 0xa8, 0x8a,
    0xb2, 0x9d, 0x19, 0x59, 0x55, 0x96, 0xc0, 0x92, 0xdc, 0x08, 0xd8, 0x45, 0x81, 0x85, 0x28, 0xda, 0xf1, 0x4c, 0x9f, 0xa3,
    0x77, 0x99, 0xce, 0x34, 0xd3, 0x8b, 0x5e, 0x65, 0x7a, 0xd3, 0x5b, 0xbd, 0x49, 0x9f, 0xa4, 0xdf, 0x39, 0x0b, 0x80, 0xa4,
    0xa4, 0x26, 0x4e, 0x66, 0x3c, 0x16, 0xb0, 0x7b, 0xfe, 0x7f, 0xbe, 0x73, 0x40, 0x75, 0x9b, 0xd9, 0xdc, 0x89, 0xc8, 0x9a,
    0xc2, 0x89, 0xc3, 0xde, 0xe1, 0xe0, 0xb8, 0x33, 0x14, 0x7b, 0xe2, 0xa2, 0x95, 0xb9, 0xd6, 0xba, 0x68, 0x29, 0xd3, 0xba,
    0xdc, 0x5d, 0x53, 0xcb, 0x44, 0xdd, 0xc1, 0xf1, 0xab, 0x13, 0xa2, 0x79, 0xbf, 0x96, 0xda, 0xd8, 0x6e, 0xed, 0x80, 0xf8,
    0x8f, 0x87, 0x3d, 0xb1, 0x29, 0x7a, 0x3a, 0x57, 0x91, 0x3b, 0x34, 0x59, 0xe9, 0x44, 0x70, 0xda, 0x5d, 0x27, 0x86, 0xb1,
    0x9e, 0x94, 0xf9, 0xdd, 0xf7, 0x37, 0x2a, 0x69, 0x93, 0xbc, 0x9f, 0x21, 0x94, 0xa3, 0x44, 0xb5, 0x5b, 0x97, 0xeb, 0x2c,
    0xf9, 0x09, 0x49, 0xfe, 0xba, 0xa2, 0xfa, 0x7a, 0x64, 0x6f, 0xc5, 0xd3, 0xe7, 0x5b, 0xc2, 0x58, 0x71, 0xda, 0x65, 0x59,
    0x0f, 0xae, 0xac, 0xe1, 0xab, 0x8a, 0x7d, 0x9b, 0xd8, 0x4f, 0xb4, 0x71, 0xca, 0xc4, 0x56, 0x0c, 0x67, 0xda, 0x45, 0x53,
    0x62, 0xbb, 0x7f, 0x54, 0x91, 0x3f, 0x25, 0xf2, 0x73, 0x15, 0x25, 0x12, 0x57, 0x41, 0xa1, 0x9c, 0x2c, 0x84, 0x12, 0x8e,
    0x0e, 0x0a, 0x81, 0xa3, 0x83, 0xd3, 0xed, 0xad, 0x67, 0x5b, 0x1b, 0xdd, 0x3e, 0xeb, 0x7e, 0xa9, 0xe6, 0x23, 0x2b, 0xf3,
    0x58, 0x04, 0x32, 0xcf, 0xed, 0xac, 0x10, 0xd2, 0xc4, 0x0b, 0x12, 0x71, 0xad, 0xe6, 0x45, 0x63, 0xc8, 0x33, 0x92, 0xdc,
    0x29, 0x5c, 0x6e, 0x45, 0x57, 0xbb, 0xb9, 0x38, 0xd6, 0x46, 0x93, 0x8c, 0xfb, 0x47, 0x15, 0xf9, 0x6f, 0x89, 0xbc, 0x3f,
    0xc9, 0x15, 0xf2, 0x71, 0xd8, 0x10, 0xaf, 0x1e, 0x54, 0xa4, 0xcf, 0xd9, 0xc5, 0xfe, 0xe0, 0xa0, 0x3f, 0x10, 0x69, 0x45,
    0xb8, 0xfc, 0x5a, 0x91, 0xfd, 0x8e, 0xc8, 0x8e, 0xd5, 0x44, 0x8a, 0x5e, 0xae, 0x6f, 0x14, 0x8b, 0x10, 0xc1, 0x81, 0x32,
    0xaa, 0xd0, 0x05, 0xbf, 0xb1, 0x4f, 0x3f, 0x43, 0x51, 0x09, 0xfb, 0x82, 0x84, 0x9d, 0x76, 0x45, 0xdf, 0x4c, 0xb4, 0x51,
    0xac, 0x47, 0x04, 0xe7, 0x65, 0x3e, 0xb2, 0x07, 0xb9, 0x1c, 0xdf, 0x6e, 0x3c, 0x79, 0xce, 0x67, 0x2c, 0xf1, 0x63, 0xc8,
    0x2a, 0xb1, 0xbf, 0x67, 0xb1, 0x89, 0x9c, 0x0f, 0x9d, 0x74, 0x1a, 0x99, 0xec, 0x22, 0xee, 0x85, 0x8e, 0x58, 0xcc, 0x23,
    0xc7, 0x15, 0x5b, 0xb7, 0xcc, 0x5d, 0x53, 0x82, 0x55, 0x81, 0xe1, 0x4e, 0x34, 0x77, 0x4b, 0x45, 0xb4, 0xa8, 0x99, 0x15,
    0x0a, 0xae, 0x93, 0x45, 0x79, 0xac, 0x56, 0x05, 0x53, 0x2c, 0x97, 0xc6, 0x72, 0xf2, 0x57, 0xc4, 0xfc, 0xc2, 0x2c, 0x33,
    0xcf, 0xc7, 0xa5, 0x7a, 0xa1, 0xe3, 0x23, 0xf3, 0xcd, 0xb4, 0x8f, 0x25, 0xfd, 0x91, 0x2c, 0xaf, 0xc8, 0x7f, 0x24, 0xb7,
    0x0f, 0xd3, 0xb8, 0xa2, 0xe5, 0x57, 0xa4, 0xad, 0xb0, 0x51, 0xcc, 0x19, 0xeb, 0xea, 0x54, 0x8a, 0x2c, 0xd7, 0x36, 0xd7,
    0xee, 0xee, 0x7b, 0xfc, 0x25, 0xa6, 0x57, 0x59, 0x7d, 0x34, 0xaf, 0x89, 0x39, 0x85, 0x27, 0xaa, 0x44, 0x1c, 0xd9, 0x61,
    0x7a, 0x92, 0x49, 0x7d, 0xcb, 0xe9, 0xbb, 0xfb, 0x5b, 0xe2, 0x48, 0xda, 0x8d, 0x32, 0x91, 0x22, 0xa2, 0x23, 0x09, 0xa4,
    0x9a, 0x69, 0x53, 0xd4, 0x64, 0x9c, 0xc3, 0xd3, 0x5c, 0xa7, 0x4a, 0xe7, 0x4b, 0x74, 0xfb, 0x3a, 0xbf, 0x47, 0xc8, 0x79,
    0x7c, 0x31, 0xcf, 0x60, 0x2f, 0xc1, 0x40, 0x2a, 0x12, 0x9d, 0x66, 0xea, 0x9d, 0xe4, 0x82, 0xae, 0xcf, 0x01, 0x42, 0x51,
    0xa2, 0xa4, 0xd1, 0x66, 0xc2, 0x15, 0xfc, 0xad, 0x9d, 0xf8, 0x2a, 0x3c, 0xd2, 0x37, 0xb9, 0xf2, 0x7c, 0xb9, 0x9a, 0xe4,
    0x9e, 0x6b, 0x3f, 0x57, 0x8a, 0x79, 0xf2, 0xb2, 0x82, 0x37, 0xa2, 0x67, 0xb7, 0x86, 0xfb, 0xcf, 0x45, 0xd0, 0x3d, 0x3d,
    0x17, 0xdb, 0x5b, 0xdb, 0xcf, 0x99, 0xf8, 0xde, 0x49, 0x45, 0xbc, 0xed, 0x4b, 0xf0, 0xfa, 0x5a, 0x19, 0xf1, 0x05, 0x1a,
    0xe9, 0xcd, 0xf9, 0x66, 0xff, 0x4d, 0x77, 0xc1, 0xf5, 0xff, 0xae, 0x2a, 0x76, 0xf6, 0x7e, 0xfb, 0xeb, 0x97, 0x03, 0xa2,
    0xe5, 0xbf, 0xd5, 0x05, 0x7b, 0xbb, 0x2f, 0x9d, 0x4c, 0xc4, 0x7e, 0x99, 0xcf, 0x45, 0xd7, 0xba, 0x37, 0x22, 0x18, 0x2e,
    0x8b, 0xfe, 0x89, 0xdb, 0x4a, 0x08, 0x97, 0xf1, 0x80, 0xf2, 0x53, 0x08, 0x7a, 0x2f, 0x84, 0x91, 0xa2, 0xff, 0x9a, 0x95,
    0x0d, 0xdc, 0x54, 0xe5, 0x62, 0x22, 0x53, 0x05, 0x8c, 0x74, 0x7c, 0x5a, 0x71, 0x3d, 0x5f, 0xe2, 0x1a, 0x9e, 0xbc, 0xbc,
    0xa7, 0xd5, 0xf3, 0xdd, 0x3b, 0x07, 0x67, 0x96, 0x5b, 0x3d, 0xd2, 0xb1, 0x25, 0xe6, 0xfa, 0x59, 0x64, 0x2a, 0x91, 0x3e,
    0xde, 0x84, 0xd4, 0x24, 0x7c, 0x43, 0x26, 0x37, 0x5c, 0x2d, 0x23, 0x69, 0x8c, 0x8a, 0xc5, 0x68, 0x2e, 0x20, 0x50, 0x38,
    0x99, 0x4f, 0xd0, 0x5b, 0x64, 0xce, 0x67, 0x05, 0xa7, 0x83, 0x64, 0xf6, 0x0e, 0xcf, 0xfa, 0xdd, 0xce, 0xe0, 0xaa, 0xf7,
    0xea, 0xf4, 0xe8, 0xb0, 0xdb, 0xe9, 0x75, 0x48, 0x78, 0x5c, 0xd2, 0x00, 0x30, 0x28, 0xb5, 0x18, 0x0f, 0xe3, 0xbb, 0x7f,
    0xa1, 0x7c, 0xf1, 0x90, 0x02, 0xe8, 0x65, 0x2a, 0xa4, 0x80, 0x43, 0x28, 0xb8, 0x18, 0x93, 0xec, 0xee, 0x87, 0xbb, 0xbf,
    0x63, 0x64, 0x34, 0xd6, 0x20, 0xd1, 0x14, 0x62, 0x4c, 0x0f, 0x3c, 0xc1, 0x03, 0xf8, 0xb3, 0xd6, 0x72, 0x33, 0x98, 0x39,
    0x9d, 0x93, 0x90, 0x44, 0x68, 0x02, 0xa1, 0x42, 0x14, 0x18, 0x43, 0x6c, 0x56, 0x01, 0x7b, 0x58, 0x54, 0xc4, 0xcd, 0x12,
    0x54, 0x46, 0x23, 0x5e, 0x2c, 0x88, 0x66, 0x0b, 0xcb, 0x81, 0xad, 0x9d, 0xf3, 0xce, 0x9f, 0x5e, 0xf5, 0x1b, 0x53, 0x07,
    0x6c, 0xaa, 0x05, 0x48, 0x8f, 0xac, 0xbb, 0xfb, 0xb7, 0xaa, 0x2d, 0xb5, 0x8d, 0xa5, 0x96, 0x2d, 0xb5, 0x10, 0x26, 0xff,
    0x52, 0xaa, 0x5f, 0x64, 0xe6, 0xa8, 0x74, 0x0e, 0x23, 0xff, 0x9e, 0x9d, 0xd2, 0x39, 0x19, 0x5d, 0xff, 0xa4, 0x91, 0x75,
    0x40, 0xfb, 0x57, 0x9d, 0xa3, 0xce, 0xeb, 0xce, 0x49, 0xd7, 0x47, 0xb4, 0x89, 0x95, 0xb1, 0x0b, 0x7b, 0x15, 0x15, 0x8b,
    0x4c, 0xe4, 0x8d, 0x34, 0x11, 0x1e, 0x6a, 0x73, 0x9d, 0x4a, 0x33, 0x4e, 0xe0, 0x22, 0x2c, 0xf8, 0x07, 0xa6, 0x69, 0x63,
    0x16, 0x69, 0x4c, 0xd4, 0x8d, 0xca, 0x49, 0xe5, 0xf1, 0xa0, 0x37, 0xb8, 0x7a, 0x76, 0xc5, 0x9a, 0x07, 0xfd, 0x21, 0xe9,
    0x23, 0x90, 0x12, 0xcf, 0xea, 0x14, 0x91, 0xae, 0x44, 0x4f, 0x78, 0xba, 0x2f, 0xc7, 0x00, 0xfd, 0xb6, 0x89, 0x76, 0xdb,
    0x11, 0xb1, 0x2a, 0x80, 0x55, 0x37, 0xb2, 0x49, 0x3a, 0x07, 0xe4, 0xd9, 0xc6, 0x4c, 0xce, 0x09, 0x21, 0x95, 0x58, 0xcd,
    0x4c, 0xc3, 0xa7, 0x1d, 0x54, 0x14, 0xb4, 0xb9, 0x14, 0x55, 0x62, 0x39, 0x06, 0xc3, 0x41, 0xb7, 0x77, 0xb5, 0x3f, 0x38,
    0xeb, 0x5c, 0xf5, 0x3a, 0x57, 0x67, 0xfd, 0x83, 0x33, 0x8e, 0x01, 0xf4, 0xe1, 0x5c, 0x18, 0x8a, 0xc2, 0xdd, 0x3f, 0x91,
    0x1c, 0xca, 0xc9, 0x63, 0xb5, 0x2b, 0x64, 0xa4, 0xb4, 0x93, 0x8c, 0x08, 0xc4, 0x81, 0x0c, 0x1b, 0x0b, 0xa4, 0x9a, 0x42,
    0xf5, 0xe3, 0x95, 0x0c, 0x8e, 0x48, 0x65, 0x8e, 0x81, 0xec, 0x7c, 0x70, 0x70, 0x70, 0x84, 0xe8, 0x9f, 0x1f, 0xbe, 0xe6,
    0x0a, 0x99, 0xde, 0x7d, 0xcf, 0x01, 0x87, 0x56, 0x20, 0x13, 0x07, 0x46, 0x26, 0x4e, 0xe5, 0x46, 0xe6, 0x22, 0x70, 0x76,
    0x32, 0x01, 0x2e, 0xed, 0xfa, 0x2d, 0x0c, 0x76, 0x2c, 0xd9, 0x83, 0xf0, 0x1a, 0x67, 0x29, 0x10, 0xb2, 0x8a, 0x3b, 0x59,
    0xa2, 0x8d, 0xf0, 0x4c, 0x1c, 0x18, 0x30, 0x4e, 0x15, 0x2a, 0x82, 0xcc, 0x62, 0xfa, 0xca, 0x20, 0xb6, 0x24, 0x53, 0xf9,
    0x58, 0x27, 0x0c, 0xbe, 0xfc, 0x24, 0xde, 0x6f, 0x7d, 0xe0, 0xe1, 0x90, 0x5b, 0xbc, 0x29, 0x7e, 0x6d, 0xc8, 0x4e, 0x6c,
    0xaa, 0x56, 0x49, 0x77, 0xc4, 0xfb, 0x27, 0xf7, 0xe9, 0xfd, 0x19, 0x98, 0xea, 0x8c, 0x79, 0x34, 0x58, 0xbc, 0xf9, 0xb2,
    0xe1, 0x94, 0xc4, 0x15, 0x9d, 0xcf, 0x3c, 0x91, 0xf5, 0xea, 0x17, 0x46, 0x99, 0xf1, 0x98, 0x71, 0x5f, 0x61, 0xf7, 0xe4,
    0xdb, 0x63, 0x0a, 0x4d, 0xfd, 0x6a, 0x29, 0x22, 0xc0, 0x27, 0xa8, 0x45, 0x45, 0xdc, 0xd8, 0x52, 0x3c, 0xc5, 0xe4, 0x78,
    0xa7, 0x0a, 0xa6, 0xd0, 0x31, 0x6f, 0x88, 0x45, 0x39, 0xd2, 0x25, 0x08, 0x09, 0x13, 0x9a, 0x35, 0xd6, 0x97, 0x79, 0x26,
    0xe3, 0x9c, 0xfe, 0x16, 0x77, 0x3f, 0x52, 0x91, 0xa7, 0x2a, 0xbd, 0xfb, 0x31, 0xd7, 0x32, 0xa4, 0x70, 0x0e, 0xe5, 0xd8,
    0x47, 0x6f, 0x87, 0xe3, 0x56, 0x29, 0x4a, 0x80, 0x79, 0x51, 0x2e, 0x8b, 0x29, 0x6a, 0xec, 0xa9, 0xc0, 0x48, 0xe3, 0x9a,
    0xa2, 0x84, 0xd8, 0x19, 0xd7, 0x7b, 0x81, 0xbc, 0x3b, 0x5c, 0x62, 0x49, 0x99, 0x32, 0x63, 0xac, 0xc6, 0xb2, 0x4c, 0x1c,
    0x2c, 0x72, 0x0e, 0xd3, 0x88, 0xc9, 0xa1, 0xc8, 0x02, 0xad, 0xad, 0x49, 0xe6, 0xa1, 0x1f, 0x6b, 0x29, 0xb2, 0xa2, 0x8e,
    0x50, 0x50, 0xb0, 0x8d, 0xf7, 0x94, 0xfb, 0xa6, 0x22, 0xdd, 0x88, 0x9c, 0xa4, 0x9a, 0x44, 0xa5, 0x97, 0xa9, 0x40, 0x21,
    0xa4, 0x33, 0x89, 0x59, 0x96, 0x4a, 0x2e, 0xbd, 0x9b, 0xd5, 0x78, 0x98, 0x86, 0x09, 0x9e, 0x81, 0x0f, 0xdf, 0x07, 0x22,
    0xc2, 0x04, 0x0e, 0x45, 0xc7, 0x95, 0x32, 0xd1, 0xef, 0xd0, 0x2e, 0x8d, 0x0c, 0x76, 0xf8, 0x9c, 0xf0, 0xc3, 0xd9, 0x1c,
    0xc6, 0x37, 0xb6, 0x22, 0x6a, 0x4a, 0x8c, 0x73, 0x8e, 0x9d, 0x51, 0x33, 0x38, 0x5f, 0xb3, 0x3c, 0x88, 0xca, 0xcc, 0x9a,
    0xcf, 0x50, 0xfe, 0xd8, 0x0b, 0x20, 0x19, 0x3d, 0x4f, 0xf7, 0x69, 0x28, 0x5e, 0x65, 0xb1, 0xc4, 0x09, 0x11, 0x2f, 0xb4,
    0xc1, 0xe5, 0x11, 0x0f, 0x6a, 0x9e, 0xb0, 0xd4, 0x3d, 0xd5, 0xdc, 0xa6, 0xfa, 0x80, 0x1f, 0x4b, 0x88, 0x60, 0x33, 0x5b,
    0xd0, 0xa6, 0x4f, 0xd7, 0x00, 0xcb, 0xa5, 0x79, 0xbf, 0x8c, 0x12, 0x3c, 0xcd, 0x3c, 0x52, 0x21, 0x1c, 0x58, 0x4e, 0xa8,
    0x37, 0x0a, 0xf4, 0x40, 0x6e, 0x94, 0xb6, 0x45, 0xdb, 0x67, 0x74, 0x49, 0x91, 0x35, 0x88, 0x56, 0x06, 0xd9, 0x64, 0x6e,
    0x83, 0x60, 0x5e, 0x8d, 0x28, 0x0d, 0xef, 0x0e, 0x08, 0xc4, 0x12, 0x9c, 0x90, 0x02, 0x4a, 0x70, 0x0a, 0x7b, 0x20, 0xb8,
    0x44, 0x6b, 0x52, 0xd2, 0x48, 0x36, 0xdc, 0xc9, 0x15, 0xac, 0x2c, 0x09, 0x95, 0x1e, 0xcd, 0xde, 0xd8, 0x6a, 0xb1, 0x20,
    0x11, 0xf8, 0x17, 0xdd, 0xfd, 0x98, 0x91, 0x95, 0xca, 0x17, 0xb3, 0x34, 0x77, 0x3f, 0xc0, 0x23, 0x5e, 0xb7, 0x4c, 0xa4,
    0x33, 0x80, 0x7b, 0x51, 0xa6, 0xa8, 0x5b, 0x90, 0x8e, 0xb1, 0x9a, 0x4d, 0xdb, 0x21, 0x86, 0xbb, 0xef, 0x7e, 0x82, 0xf9,
    0xe4, 0xc6, 0x27, 0x6d, 0x58, 0x67, 0x0a, 0xb9, 0x51, 0xac, 0x82, 0x13, 0xc8, 0x29, 0xa3, 0x98, 0x8f, 0x30, 0x09, 0xca,
    0x0c, 0xe6, 0x64, 0x73, 0xe0, 0xc8, 0x94, 0xab, 0x85, 0x80, 0x5a, 0x89, 0x19, 0xcd, 0x4a, 0x8d, 0x9d, 0xcf, 0x4c, 0x3c,
    0x79, 0xa3, 0x86, 0xb1, 0x82, 0x6b, 0x59, 0xde, 0xf8, 0x64, 0x51, 0x73, 0xc9, 0xee, 0x14, 0xaf, 0xbc, 0xe5, 0x70, 0x55,
    0xf1, 0x48, 0x8f, 0xfc, 0x59, 0xf5, 0x20, 0x8e, 0x06, 0xdd, 0x97, 0x04, 0x4a, 0x4d, 0x15, 0xc2, 0x1e, 0x00, 0xdb, 0x58,
    0xe1, 0x3a, 0xa6, 0xd2, 0x1b, 0x31, 0x78, 0x79, 0xe2, 0x4c, 0x12, 0x82, 0x81, 0x82, 0xc4, 0xe5, 0xec, 0xcd, 0x91, 0x8d,
    0xae, 0x17, 0xbb, 0x40, 0xc1, 0x8b, 0xfe, 0xfd, 0x42, 0x03, 0x76, 0xb1, 0x1a, 0x7f, 0x4b, 0x60, 0x17, 0x25, 0xb6, 0x50,
    0x71, 0x28, 0x06, 0x19, 0x16, 0x2c, 0x4d, 0xc9, 0x41, 0x06, 0x13, 0x88, 0x0a, 0xfd, 0x3e, 0x02, 0xd8, 0xe1, 0x35, 0xde,
    0x4f, 0x0d, 0x51, 0x1d, 0x00, 0xa7, 0x44, 0x00, 0x9c, 0x5a, 0x0a, 0x2c, 0x35, 0x04, 0x10, 0x95, 0x26, 0xb2, 0x8e, 0xb0,
    0xf5, 0xb0, 0x86, 0x90, 0x11, 0xde, 0x95, 0x88, 0x09, 0x0f, 0x8f, 0x55, 0xce, 0x06, 0x57, 0x67, 0xa8, 0x21, 0x0e, 0x1a,
    0x07, 0x79, 0x99, 0xbd, 0xb6, 0x81, 0xd7, 0x49, 0x09, 0x1c, 0x75, 0x34, 0xe2, 0xe0, 0x38, 0x72, 0x4f, 0xc3, 0x05, 0x60,
    0x67, 0x4b, 0x52, 0x32, 0x55, 0x09, 0x62, 0x8e, 0xf4, 0x23, 0x36, 0x16, 0xf9, 0xdc, 0xb0, 0xa6, 0x61, 0xe6, 0xf5, 0x92,
    0x8a, 0x3f, 0x2d, 0x63, 0x8c, 0x04, 0x1a, 0x17, 0xdc, 0xf7, 0x90, 0xf1, 0x64, 0x8b, 0xb6, 0x7e, 0x12, 0x80, 0xba, 0x9d,
    0x4a, 0x33, 0xa1, 0xfc, 0xa3, 0xdb, 0xb9, 0x09, 0xab, 0xcb, 0x3a, 0x87, 0x54, 0xb1, 0x0c, 0xa3, 0x83, 0x07, 0xc8, 0xe9,
    0x0d, 0x02, 0xc0, 0xfc, 0xc7, 0x6f, 0xea, 0xd2, 0xc3, 0x44, 0x55, 0xc0, 0x4a, 0x4c, 0x4a, 0x7c, 0x50, 0x81, 0xae, 0xa4,
    0xc5, 0x39, 0x91, 0x8e, 0x90, 0xd2, 0x52, 0xec, 0x32, 0x8d, 0x3c, 0xf3, 0x32, 0x83, 0xfe, 0x2b, 0xc1, 0x89, 0xa2, 0x2a,
    0x31, 0x73, 0x62, 0x95, 0xd1, 0xda, 0x23, 0x33, 0x39, 0x29, 0x17, 0x08, 0xf3, 0x08, 0x8e, 0x7a, 0x97, 0x29, 0x6e, 0x09,
    0x7d, 0x14, 0x94, 0x1e, 0x31, 0x28, 0x96, 0xd7, 0x18, 0x97, 0x3c, 0xec, 0xe8, 0xd7, 0x0d, 0xd6, 0x35, 0xa7, 0x04, 0x6b,
    0x38, 0x81, 0x7b, 0xaf, 0x68, 0x9d, 0x38, 0x8d, 0x50, 0x10, 0xa6, 0x70, 0xc9, 0xf1, 0x96, 0x65, 0xf5, 0xcd, 0x69, 0x4a,
    0xda, 0x59, 0x72, 0xcc, 0x0c, 0x8e, 0xb0, 0xa1, 0x65, 0x04, 0xa3, 0xcf, 0xd4, 0x44, 0x9c, 0x13, 0x5c, 0x43, 0x99, 0xfd,
    0xef, 0x5f, 0xff, 0x41, 0x34, 0xb8, 0xa5, 0xaf, 0x06, 0x7a, 0xab, 0x88, 0x38, 0xf6, 0x46, 0x99, 0x29, 0x5c, 0x8f, 0xe8,
    0x9b, 0x8a, 0x17, 0x10, 0x94, 0x49, 0xb3, 0x23, 0xb1, 0x6c, 0x8c, 0x91, 0x29, 0xfd, 0x08, 0x33, 0x52, 0x6e, 0xa6, 0x60,
    0x51, 0xb5, 0x05, 0xd5, 0x52, 0x78, 0xc3, 0x5f, 0x66, 0xaf, 0xe6, 0xec, 0x2a, 0x53, 0x35, 0x6d, 0x89, 0x81, 0x37, 0x7f,
    0x86, 0xf1, 0x58, 0x95, 0xbe, 0x5b, 0x1c, 0x41, 0x08, 0x16, 0x82, 0x6a, 0x53, 0x68, 0x8a, 0x09, 0x69, 0xa1, 0x2a, 0xb1,
    0xed, 0x1d, 0x51, 0xd8, 0x84, 0xe0, 0xb6, 0xa4, 0xd5, 0x80, 0x1c, 0xa7, 0x01, 0xc4, 0xd3, 0x81, 0x12, 0x10, 0xd9, 0x12,
    0x25, 0x46, 0x6b, 0x0a, 0x49, 0x22, 0xb8, 0x59, 0xac, 0x0c, 0x5c, 0x7d, 0x28, 0x9b, 0x82, 0x4a, 0x1d, 0x82, 0x90, 0x64,
    0x45, 0x21, 0xa5, 0x90, 0xcd, 0xdd, 0x94, 0x60, 0x82, 0x52, 0x82, 0xf0, 0x08, 0x39, 0x91, 0xba, 0x09, 0x21, 0x7f, 0x5b,
    0x00, 0x3f, 0xcb, 0x82, 0xe7, 0xb7, 0xe4, 0x7a, 0x92, 0x55, 0xe7, 0xf3, 0x20, 0xe7, 0x1d, 0x29, 0x57, 0xe3, 0x12, 0x5d,
    0xea, 0xbb, 0x99, 0x9a, 0x93, 0x74, 0xfa, 0x02, 0x37, 0xd2, 0x9e, 0x93, 0x63, 0x40, 0x6c, 0x92, 0x25, 0x4e, 0xc8, 0x37,
    0xd7, 0x9c, 0x20, 0x24, 0xdc, 0x83, 0xe2, 0xa4, 0xb2, 0x9b, 0xa4, 0xf0, 0x21, 0x2f, 0x06, 0xe9, 0x99, 0x8c, 0x35, 0xd7,
    0xf4, 0xb0, 0x7f, 0x2c, 0xce, 0x3a, 0xbd, 0xc3, 0x01, 0x0d, 0x42, 0x5e, 0xa1, 0xde, 0xe8, 0x8d, 0x7d, 0xed, 0x47, 0x61,
    0x61, 0x47, 0xf4, 0xd9, 0x87, 0x41, 0x0f, 0x78, 0x92, 0x23, 0x2b, 0x5e, 0x0d, 0x5f, 0x2c, 0x50, 0xda, 0x0f, 0x88, 0x93,
    0x41, 0xcd, 0xef, 0x19, 0x79, 0xa9, 0xf4, 0x73, 0x8d, 0xc7, 0xba, 0x08, 0x68, 0x62, 0xb3, 0x07, 0xcc, 0x4d, 0xfb, 0x4b,
    0x23, 0x43, 0x55, 0x93, 0x00, 0x50, 0xab, 0xab, 0x4d, 0xa6, 0xeb, 0x1f, 0xd9, 0x7a, 0xee, 0x93, 0xb8, 0xa1, 0x50, 0xaf,
    0x6d, 0xe4, 0xc1, 0x54, 0xdd, 0x3a, 0x5e, 0x73, 0x23, 0x89, 0x7d, 0x5a, 0xc8, 0x91, 0xd4, 0xb7, 0x76, 0x5d, 0x7c, 0x8b,
    0xe0, 0x15, 0xc8, 0x40, 0x84, 0xa9, 0xc4, 0xd2, 0x98, 0x89, 0xb7, 0x18, 0x5a, 0xc0, 0x4d, 0x19, 0xfa, 0x8f, 0xca, 0x5b,
    0x57, 0xaf, 0x7b, 0x04, 0xf6, 0xf6, 0x16, 0x85, 0x94, 0xd8, 0xd9, 0xba, 0xe7, 0xe5, 0x48, 0x45, 0x55, 0xd3, 0x34, 0x0b,
    0x89, 0xe7, 0x86, 0x1d, 0x1f, 0x9a, 0xdf, 0x0d, 0xc7, 0x68, 0x13, 0xde, 0xe0, 0x55, 0x11, 0xd9, 0x04, 0xdf, 0x75, 0x87,
    0x08, 0x69, 0x2a, 0x83, 0x51, 0x59, 0xa0, 0x7d, 0xf6, 0xc4, 0x24, 0xb1, 0x23, 0x99, 0x9c, 0x4f, 0x75, 0x11, 0x22, 0x75,
    0xfe, 0x07, 0x83, 0xaf, 0x44, 0xfd, 0x18, 0x16, 0x4a, 0xe6, 0x80, 0xe2, 0x1d, 0xd1, 0x6a, 0x31, 0x5c, 0x8d, 0x55, 0xae,
    0x69, 0xfc, 0xae, 0x30, 0x1a, 0x79, 0x83, 0x62, 0xc0, 0x78, 0x02, 0x67, 0xd0, 0xbc, 0x84, 0x09, 0x00, 0xab, 0x94, 0x13,
    0x4c, 0xfa, 0xef, 0xbe, 0x13, 0x17, 0x0f, 0xcf, 0x2f, 0xdb, 0x90, 0x7b, 0x81, 0xff, 0xdf, 0xaf, 0xf9, 0x5f, 0x37, 0x33,
    0x15, 0xd3, 0xc8, 0xdf, 0xa3, 0x7d, 0x44, 0xbc, 0x3a, 0x3b, 0x1a, 0xb2, 0xf2, 0x53, 0xb4, 0x47, 0x5a, 0x78, 0x83, 0xdb,
    0x21, 0x16, 0xef, 0xa0, 0x45, 0x12, 0x5a, 0xed, 0xdd, 0x35, 0x3d, 0xc6, 0xa6, 0xe0, 0x99, 0x3e, 0xfd, 0xb4, 0xfe, 0x05,
    0x35, 0x04, 0xe6, 0x24, 0x25, 0x30, 0xaf, 0xba, 0x0a, 0xb1, 0x73, 0x46, 0x2a, 0xd8, 0x5a, 0x17, 0xdb, 0xed, 0xd0, 0xd9,
    0x23, 0xc2, 0xdf, 0x2e, 0xca, 0x3f, 0x68, 0xb7, 0xdb, 0x68, 0x05, 0xac, 0x65, 0x46, 0xfc, 0x1c, 0xe5, 0x6e, 0x6d, 0x21,
    0x8c, 0x1b, 0x3a, 0xcc, 0xf1, 0x49, 0x10, 0x2c, 0x45, 0x03, 0xca, 0x17, 0x6f, 0x17, 0x5b, 0x70, 0x09, 0x1e, 0xd3, 0xaf,
    0xb8, 0x0f, 0xc4, 0xd4, 0xfa, 0x42, 0xae, 0xba, 0xe2, 0x0d, 0x32, 0x17, 0x30, 0x21, 0x42, 0x47, 0x7f, 0x29, 0xd2, 0xca,
    0xb4, 0x76, 0xd7, 0x3e, 0x3c, 0x48, 0x60, 0x84, 0xd5, 0x27, 0x3f, 0x0f, 0xc8, 0xf7, 0x75, 0x11, 0x86, 0x61, 0xac, 0xb9,
    0x82, 0x72, 0x5a, 0x82, 0x9a, 0x10, 0x5e, 0xc3, 0x40, 0xa2, 0x10, 0x7b, 0x7b, 0x7b, 0x2c, 0x09, 0x72, 0x9f, 0x40, 0xe8,
    0x56, 0xa3, 0x3a, 0xe0, 0x11, 0xcd, 0x12, 0xf0, 0x19, 0x03, 0xd6, 0xbd, 0x2f, 0xc1, 0x4d, 0x53, 0x25, 0xf0, 0x22, 0x00,
    0x15, 0x63, 0x71, 0x4f, 0x38, 0x05, 0x3a, 0xbe, 0x60, 0xce, 0xcb, 0x26, 0x68, 0xf5, 0xc1, 0xc5, 0xf5, 0x65, 0x08, 0x1c,
    0x4f, 0xf0, 0xd5, 0x14, 0x6c, 0xbe, 0x7d, 0x1f, 0xbc, 0x8d, 0xdb, 0x6f, 0x3f, 0x6c, 0xc2, 0xc8, 0xe0, 0x6a, 0x5d, 0x18,
    0x56, 0x50, 0xc5, 0x8c, 0x14, 0x5e, 0x9c, 0x94, 0xe9, 0x48, 0xe5, 0x81, 0x69, 0x5f, 0x8a, 0xaf, 0xe0, 0x74, 0xab, 0xdd,
    0x26, 0x6f, 0x2b, 0x99, 0x2c, 0x71, 0x97, 0xea, 0xf7, 0x61, 0x00, 0x10, 0x62, 0x85, 0x31, 0x08, 0x5e, 0x95, 0x60, 0x34,
    0x50, 0x77, 0x2d, 0x1c, 0x8f, 0x6d, 0x04, 0xd7, 0x55, 0x12, 0xda, 0x99, 0x51, 0x79, 0xcf, 0x46, 0x25, 0x0d, 0xc4, 0x26,
    0x6f, 0xb4, 0xb9, 0x53, 0xd5, 0x5e, 0x5c, 0xd6, 0x47, 0x80, 0xe9, 0x3d, 0xb1, 0xf9, 0xf6, 0xf3, 0xb7, 0x9f, 0x07, 0x17,
    0x7f, 0xfe, 0xfc, 0xf2, 0x37, 0x6d, 0x7a, 0xfc, 0xee, 0x1b, 0xbc, 0x7c, 0x83, 0x97, 0x6f, 0x36, 0x27, 0xbb, 0x6b, 0x09,
    0x3e, 0xf2, 0x4a, 0x1a, 0x99, 0x54, 0x93, 0x88, 0x20, 0x07, 0x89, 0x0e, 0x53, 0xbc, 0x63, 0xd9, 0x55, 0xb7, 0x2a, 0x0a,
    0xbc, 0x1d, 0xbb, 0x22, 0xdd, 0x7d, 0xe4, 0xb8, 0x8e, 0x5d, 0x8a, 0xa2, 0x8c, 0xd5, 0xad, 0xf8, 0xb2, 0x92, 0xd7, 0xae,
    0x2c, 0x0a, 0xb3, 0xb2, 0x98, 0x06, 0xb0, 0x3d, 0x8c, 0x72, 0x85, 0xd1, 0x48, 0x5d, 0x7f, 0x02, 0x68, 0xf2, 0xec, 0x55,
    0x3d, 0x7a, 0x96, 0x75, 0x51, 0x09, 0x69, 0xb7, 0x9b, 0x72, 0x34, 0x50, 0xb8, 0x60, 0xee, 0x27, 0x8a, 0x7c, 0x0e, 0xd2,
    0x8b, 0x27, 0x97, 0xe2, 0x13, 0xe4, 0xbf, 0x04, 0xf9, 0x58, 0xd3, 0x92, 0x8b, 0x38, 0xd3, 0x4f, 0xa1, 0xe8, 0x1a, 0x2a,
    0xb0, 0x08, 0x1a, 0xa8, 0x7d, 0x4c, 0x48, 0x6a, 0xb0, 0x22, 0x39, 0xb0, 0x41, 0xd4, 0xa3, 0x8c, 0x7c, 0xb8, 0x83, 0x3f,
    0xdb, 0x08, 0xdd, 0xb2, 0xd5, 0x06, 0x12, 0x9a, 0xe8, 0xc0, 0x6d, 0x9a, 0xf0, 0x87, 0x64, 0x20, 0xe5, 0x8e, 0x9c, 0xae,
    0x2e, 0xff, 0xe0, 0x53, 0x15, 0x26, 0xca, 0x4c, 0xdc, 0xf4, 0x57, 0x78, 0xce, 0x0e, 0x23, 0xb3, 0x55, 0x8d, 0x75, 0xa7,
    0x3a, 0x89, 0x73, 0x65, 0x02, 0x54, 0xb0, 0x97, 0xd5, 0x7e, 0xac, 0x5a, 0x68, 0x23, 0x2c, 0xdf, 0xe9, 0xfc, 0x54, 0x4e,
    0xb4, 0x91, 0x41, 0x2e, 0xf5, 0xbb, 0x75, 0xe1, 0x9b, 0x67, 0xea, 0xd2, 0xa4, 0x6f, 0x28, 0x37, 0x74, 0x1a, 0xc6, 0x55,
    0xb1, 0x54, 0xf1, 0x0b, 0x7d, 0xff, 0x3c, 0x68, 0x23, 0xfe, 0xb3, 0x43, 0x5d, 0xba, 0xf1, 0xe2, 0xac, 0xe5, 0xc1, 0x87,
    0x69, 0x3e, 0xa9, 0x68, 0xea, 0xc6, 0xd8, 0x5d, 0xee, 0x26, 0x95, 0x50, 0x3b, 0xb1, 0x1e, 0x6c, 0x84, 0xf9, 0x7c, 0xc8,
    0xe8, 0x6d, 0xf3, 0x4e, 0x92, 0x04, 0xad, 0x0b, 0xac, 0x43, 0x72, 0xc3, 0x5d, 0xb6, 0xda, 0x8b, 0x42, 0x56, 0x94, 0x54,
    0x6f, 0xe1, 0x05, 0x9c, 0x26, 0x0a, 0x7c, 0xb3, 0x85, 0xee, 0xd2, 0x6b, 0x54, 0xb0, 0x7b, 0xb5, 0x11, 0x94, 0x61, 0xff,
    0x7f, 0xa1, 0xce, 0x8d, 0xdc, 0xba, 0x32, 0xb1, 0x1f, 0xa5, 0xfa, 0xcc, 0x93, 0x2e, 0x0c, 0xc0, 0x25, 0x2e, 0x3a, 0x0e,
    0x5d, 0x8d, 0x2d, 0x43, 0x05, 0x2d, 0x00, 0x85, 0xdc, 0x48, 0x24, 0x26, 0x54, 0xeb, 0x57, 0x1b, 0x04, 0xc8, 0x91, 0x1f,
    0x65, 0x4e, 0x8f, 0x08, 0x57, 0x8c, 0x71, 0xda, 0x25, 0xd4, 0xce, 0xca, 0x90, 0xe2, 0x0f, 0x6b, 0xff, 0x03, 0x3b, 0x33,
    0x9e, 0xe8, 0x59, 0x1b, 0x00, 0x00,
};

// controle.js: 1669 bytes, 531 compactado
const uint8_t kWebAsset5[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x03, 0x85, 0x52, 0x4d, 0x8f, 0xda, 0x30, 0x10, 0xbd, 0xe7, 0x57,
    0x8c, 0x72, 0xa8, 0x82, 0x64, 0x82, 0xf3, 0x41, 0x80, 0xb2, 0x5b, 0x89, 0xad, 0xf6, 0x16, 0x15, 0x09, 0x76, 0x0f, 0x55,
    0xb4, 0x87, 0xd4, 0x98, 0x6c, 0x24, 0xb0, 0x91, 0x63, 0x4a, 0x50, 0xb5, 0xd7, 0x9e, 0xfb, 0xf1, 0x0f, 0xfb, 0x4b, 0x3a,
    0x36, 0x04, 0xb2, 0xb0, 0xd2, 0x4a, 0xd1, 0x8c, 0xdf, 0xcc, 0x9b, 0xf1, 0xcb, 0x78, 0x78, 0xbd, 0x91, 0x4a, 0x03, 0x93,
    0xa2, 0xd2, 0x90, 0x4e, 0xbe, 0x4e, 0x1f, 0x1f, 0xe0, 0x16, 0x32, 0x27, 0x1b, 0x44, 0x04, 0xba, 0x49, 0xec, 0xf7, 0x09,
    0x44, 0xf4, 0x89, 0x40, 0x16, 0x8e, 0x08, 0x50, 0x02, 0x61, 0x6c, 0x00, 0x6d, 0x9d, 0xfb, 0x7d, 0x43, 0xea, 0x06, 0x81,
    0x71, 0x26, 0xe4, 0x64, 0x43, 0x13, 0x88, 0x82, 0x86, 0x11, 0x1c, 0x72, 0xdd, 0x60, 0xd4, 0x50, 0x20, 0x1b, 0x51, 0x73,
    0xa6, 0x67, 0xca, 0x80, 0x40, 0xbb, 0x45, 0x30, 0xe8, 0xb7, 0x03, 0xc8, 0x88, 0x93, 0x8b, 0x40, 0x32, 0xba, 0xea, 0x1a,
    0xc4, 0xf4, 0x22, 0xe6, 0x64, 0x31, 0x5e, 0x12, 0x0f, 0x1b, 0xc6, 0x20, 0x6c, 0xa3, 0x20, 0x4a, 0x5e, 0xc1, 0x64, 0xf8,
    0x0a, 0xd2, 0xf8, 0x0c, 0x9d, 0xa7, 0xb1, 0xc3, 0xdb, 0xd3, 0x9a, 0x4d, 0x1f, 0x1e, 0xd3, 0xe9, 0xdc, 0x8c, 0xcb, 0xfd,
    0xf7, 0xf3, 0xb7, 0x4b, 0x00, 0xdd, 0xdf, 0x83, 0xfb, 0x75, 0x70, 0x7f, 0x8c, 0xbb, 0x0b, 0xac, 0x0d, 0xad, 0x8d, 0xac,
    0x8d, 0x8d, 0x4d, 0x6d, 0x7c, 0x66, 0x6d, 0x6a, 0xb3, 0x33, 0x6b, 0xe7, 0x36, 0x32, 0xb7, 0xe7, 0xd4, 0xf2, 0x67, 0xd6,
    0x4e, 0x02, 0xf7, 0x2c, 0x61, 0xb9, 0x15, 0x4c, 0x97, 0x52, 0xc0, 0x5a, 0x0a, 0x9d, 0xab, 0xcf, 0x68, 0x95, 0x5c, 0x71,
    0xaf, 0xfa, 0x5e, 0x74, 0xe0, 0x87, 0x73, 0x50, 0x28, 0x2a, 0x14, 0xe7, 0x3e, 0x6b, 0xbd, 0xf9, 0xd8, 0xeb, 0xed, 0x76,
    0x3b, 0x7f, 0x17, 0xf9, 0x52, 0x15, 0xbd, 0x90, 0x52, 0xda, 0x43, 0xa6, 0x3b, 0x3e, 0x12, 0x59, 0xa9, 0xd8, 0x76, 0x25,
    0x0d, 0xfd, 0xb0, 0x03, 0xfe, 0x3a, 0xdf, 0x78, 0x5e, 0x56, 0x13, 0xd8, 0x13, 0x58, 0xe0, 0x2c, 0xca, 0x0e, 0xdc, 0x7e,
    0x3a, 0x35, 0x2e, 0x90, 0xb8, 0x90, 0x6c, 0xbb, 0xe6, 0x42, 0xfb, 0x4c, 0xf1, 0x5c, 0xf3, 0xfb, 0x15, 0x37, 0xe8, 0xcb,
    0xdc, 0x13, 0x15, 0x8a, 0x2d, 0xdc, 0xce, 0xa9, 0xf9, 0xbb, 0x64, 0x73, 0xfd, 0x8a, 0xdb, 0x0a, 0xbf, 0xe2, 0x7a, 0xa2,
    0xb5, 0x2a, 0xbf, 0x6d, 0x35, 0xf7, 0x5c, 0x56, 0xe3, 0x9f, 0xd7, 0x6f, 0x25, 0xf6, 0x98, 0xe8, 0xee, 0xdf, 0xc8, 0x28,
    0x4c, 0x2c, 0xa0, 0x07, 0x21, 0x74, 0x81, 0xfa, 0xc3, 0x93, 0x0c, 0x5d, 0xbf, 0xab, 0x43, 0xf3, 0x5a, 0x1b, 0x15, 0xba,
    0xbe, 0xe8, 0xd9, 0xa8, 0xb8, 0x4a, 0x9c, 0x54, 0x60, 0xc6, 0x54, 0x9b, 0x77, 0xc0, 0x86, 0x78, 0xd3, 0x71, 0x3b, 0xb2,
    0x12, 0xdf, 0xac, 0xf0, 0xf3, 0xcd, 0x86, 0x8b, 0x85, 0xc7, 0x08, 0xca, 0x40, 0x36, 0xce, 0xbe, 0x09, 0x15, 0x08, 0x15,
    0xd7, 0x5b, 0x25, 0x80, 0x8d, 0x9d, 0x97, 0x33, 0xf2, 0x96, 0x65, 0x55, 0x32, 0x49, 0xa0, 0xca, 0xcb, 0x45, 0xde, 0x8c,
    0xff, 0xf8, 0x50, 0xfe, 0x52, 0xaa, 0xfb, 0x9c, 0x3d, 0x7b, 0xa6, 0xe5, 0xe9, 0x6d, 0x7c, 0xb6, 0xca, 0xab, 0x2a, 0x2d,
    0x2b, 0xed, 0x6b, 0x59, 0x14, 0xb8, 0x0e, 0xae, 0x14, 0xa8, 0xf0, 0x4e, 0xe2, 0x6a, 0xe4, 0xe2, 0xd8, 0x11, 0x3e, 0x80,
    0x17, 0xc0, 0xcd, 0x0d, 0xd6, 0x75, 0xec, 0xfc, 0xae, 0xab, 0xec, 0x95, 0xad, 0x42, 0x8b, 0x2f, 0xea, 0x8c, 0xd4, 0x17,
    0xfc, 0x9c, 0xff, 0x47, 0x7d, 0x34, 0x75, 0x43, 0x04, 0x00, 0x00,
};

const WebAsset kWebAssets[] = {
    {"/", "text/html; charset=utf-8", kWebAsset0, sizeof(kWebAsset0)},
    {"/app.js", "text/javascript; charset=utf-8", kWebAsset1, sizeof(kWebAsset1)},
    {"/estilo.css", "text/css; charset=utf-8", kWebAsset2, sizeof(kWebAsset2)},
    {"/protocolo.js", "text/javascript; charset=utf-8", kWebAsset3, sizeof(kWebAsset3)},
    {"/textos.js", "text/javascript; charset=utf-8", kWebAsset4, sizeof(kWebAsset4)},
    {"/controle.js", "text/javascript; charset=utf-8", kWebAsset5, sizeof(kWebAsset5)},
};

// ==========================================================================
// src/web_mode.h
// ==========================================================================
// Modo configuração por Wi-Fi: rede própria do controle + página embutida
// (firmware/web/, compactada em web_page.h) em http://192.168.4.1.
//
// Só liga quando S2 está segurado sozinho no boot (ignorado com a trava
// ligada ou com o ajuste "Wi-Fi desativado", Config::wifiDisabled) ou pelo
// menu do OLED. Potência de transmissão reduzida a 8,5 dBm
// (esp_wifi_set_max_tx_power(34), R2-P2.19): a página fica a poucos metros e
// os picos de corrente numa porta fraca caem. Nesse modo a USB de controle não é iniciada
// (nada vai para o jogo) e o Wi-Fi desliga sozinho, reiniciando no modo
// normal, depois de kWebIdleMinutes sem uso.
//
// Rede: WPA2/WPA3 (WIFI_AUTH_WPA2_WPA3_PSK), um aparelho por vez.
// Senha: a gravada na NVS; sem senha gravada, a padrão "leverless" — ou, com
// OLED, uma aleatória de 10 letras gerada na primeira entrada, gravada e
// mostrada na tela. Enquanto a senha for a padrão, a API só aceita GET de
// estado/info/página e POST /api/senha (403 nos outros): troque primeiro.
//
// Todo pedido passa por webCheckRequest (web_api.h): Host tem de ser
// 192.168.4.1 (com ou sem :80) — GET com outro Host é redirecionado (portal
// cativo), POST recebe 403 — e o Origin dos POST, se vier, tem de ser o do
// próprio controle. Os POST exigem também o cabeçalho "X-Leverless: 1".
// Corpo lido com tempo limite de 3 s, no máximo 3 tentativas (depois 408).
//
// API:
//   GET  /                 página
//   GET  /api/info         versão, rede, GPIOs (JSON)
//   GET  /api/estado       telemetria e estado (JSON, até 3072 bytes; inclui
//                          entrada presa, autoteste, travamento, elf_sha256
//                          e build — web_api.h)
//   GET  /api/config       configuração (binário, formato v4 de config.h)
//   GET  /api/backup.json  backup (JSON, Content-Disposition: attachment)
//   POST /api/config       grava a configuração (186 bytes v4; aceita v1..v3).
//                          Trava ligada: trocar o modo USB ou desligar a
//                          trava => 403 "travado"
//   POST /api/senha        nova senha da rede (texto, 8 a 63 ASCII; vale no
//                          próximo boot)
//   POST /api/zerar        zera os contadores
//   POST /api/autoteste    autoteste de curtos entre os botões (R2-P3.14):
//                          202; o resultado sai em /api/estado ("autoteste").
//                          Trava ligada => 403
//   POST /api/travamento/apagar  apaga o relatório de travamento (core dump),
//                          depois de a página copiar o resumo: 204
//   POST /api/sair         reinicia no modo normal
//   POST /api/fabrica      padrão de fábrica (inclui a senha): 202 e o
//                          controle pede "Segure Start 2 s"; trava ligada => 403
// Só configuração: o firmware NÃO é atualizado por aqui, de propósito.
// Qualquer outro endereço redireciona para a página (portal cativo).



constexpr uint32_t kWebIdleMinutes = 10;

enum class WebCommand : uint8_t { None, ResetCounters, Factory, Restart, ShortTest, ClearCrash };

// Liga a rede e o servidor. `password` precisa ser válida (web_api.h).
// Devolve false se algo falhar; aí o controle segue no modo normal.
bool webBegin(const Config& cfg, const char* password);

// Nome da rede criada ("Leverless-XXXX"), para o log e o OLED.
const char* webSsid();

// Chamados pelo loop principal (núcleo 1); o servidor roda no núcleo 0.
void webPublish(const Config& cfg, const WebStatus& status);
bool webTakeConfig(Config& out);
WebCommand webTakeCommand();

// true depois de kWebIdleMinutes sem nenhum pedido HTTP.
bool webIdleExpired(uint32_t nowUs);

// Senha da rede guardada na NVS ("wifi_pw"). Devolve true se havia uma
// gravada; senão `out` recebe a padrão.
bool webLoadPassword(char* out, size_t cap);
bool webSavePassword(const char* pw);
void webErasePassword();

// Menor pilha livre (bytes) da tarefa do servidor HTTP; 0 se não achar.
uint16_t webTaskStackFree();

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
  // nenhum segurado, ou os dois chegaram na mesma varredura
  else if ((!ha && !hb) || !(prev & (a | b))) first = 0;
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

  uint32_t changed = (raw ^ state_) & ~locked_;
  if (changed == 0) return state_;

  if (confirm_ != nullptr) {
    // Só vale o bit que ainda está no nível novo na segunda leitura.
    const uint32_t again = confirm_(confirmCtx_);
    const uint32_t kept = changed & ~(again ^ raw);
    rejected_ += static_cast<uint32_t>(__builtin_popcount(changed & ~kept));
    changed = kept;
    if (changed == 0) return state_;
  }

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

constexpr uint8_t kMapped = 13;

constexpr ButtonBit kDInputOrder[kMapped] = {
    {btn::B3, 0}, {btn::B1, 1}, {btn::B2, 2},  {btn::B4, 3},  {btn::L1, 4},
    {btn::R1, 5}, {btn::L2, 6}, {btn::R2, 7},  {btn::S1, 8},  {btn::S2, 9},
    {btn::L3, 10}, {btn::R3, 11}, {btn::A1, 12},
};

// Fonte: Linux drivers/hid/hid-input.c (HID_UP_BUTTON numa coleção
// HID_GD_GAMEPAD: code = BTN_GAMEPAD + n - 1) e Android
// frameworks/base/data/keyboards/Generic.kl (key 304 BUTTON_A ... 318 BUTTON_THUMBR).
constexpr ButtonBit kAndroidOrder[kMapped] = {
    {btn::B1, 0},  {btn::B2, 1},  {btn::B3, 3},  {btn::B4, 4},  {btn::L1, 6},
    {btn::R1, 7},  {btn::L2, 8},  {btn::R2, 9},  {btn::S1, 10}, {btn::S2, 11},
    {btn::A1, 12}, {btn::L3, 13}, {btn::R3, 14},
};

 const ButtonBit* orderFor(HidLayout layout) {
  return layout == HidLayout::Android ? kAndroidOrder : kDInputOrder;
}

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

 int hidButtonBit(uint32_t button, HidLayout layout) {
  const ButtonBit* order = orderFor(layout);
  for (uint8_t i = 0; i < kMapped; ++i)
    if (order[i].button == button) return order[i].hidBit;
  return -1;
}

 GamepadReport buildReport(uint32_t cleaned, DpadMode mode, HidLayout layout) {
  GamepadReport r;
  const ButtonBit* order = orderFor(layout);
  for (uint8_t i = 0; i < kMapped; ++i) {
    if (cleaned & order[i].button) r.buttons |= 1u << order[i].hidBit;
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

 bool sameRemap(const uint8_t* a, const uint8_t* b) {
  for (uint8_t i = 0; i < kButtons; ++i)
    if (a[i] != b[i]) return false;
  return true;
}

 bool sameName(const char* a, const char* b, size_t n) { return memcmp(a, b, n) == 0; }

 uint32_t get32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 |
         static_cast<uint32_t>(p[2]) << 16 | static_cast<uint32_t>(p[3]) << 24;
}

// Lê o bloco global (sem os perfis) de qualquer versão conhecida. false se
// algum valor for inválido. `global` recebe o tamanho do bloco global e
// `profileSize` o de cada perfil. Os perfis de `out` ficam no padrão.
 bool decodeGlobal(const uint8_t* in, size_t len, Config& out, size_t& global,
                  size_t& profileSize) {
  if (in == nullptr || len < 1) return false;
  size_t need;
  switch (in[0]) {
    case kFormatVersion:
      global = kGlobalSize;
      profileSize = kProfileSize;
      need = kConfigSize;
      break;
    case kFormatVersionV3:
      global = kGlobalSizeV3;
      profileSize = kProfileSizeV3;
      need = kConfigSizeV3;
      break;
    case kFormatVersionV2:
      global = kGlobalSizeV2;
      profileSize = kProfileSizeV2;
      need = kConfigSizeV2;
      break;
    case kFormatVersionV1:
      global = kGlobalSizeV1;
      profileSize = kProfileSizeV2;
      need = kConfigSizeV1;
      break;
    default:
      return false;
  }
  if (len < need) return false;
  if (in[2] > 1) return false;
  Config tmp;
  tmp.mode = static_cast<InputMode>(in[1]);
  tmp.lockMenu = in[2] == 1;
  tmp.active = in[3];
  if (in[0] >= kFormatVersionV2) tmp.orientation = in[4];  // v2: giro 0..3
  if (in[0] >= kFormatVersionV3) {
    tmp.debounceUs = static_cast<uint16_t>(in[5] | (in[6] << 8));
    if (in[7] > 1) return false;
    tmp.debounceConfirm = in[7] == 1;
    tmp.hidLayout = static_cast<HidLayout>(in[8]);
    tmp.oledContrast = in[9];
    tmp.oledSleepMin = in[10];
    tmp.oledLayout = static_cast<OledLayout>(in[11]);
    tmp.xinputSubtype = static_cast<XInputSubtype>(in[12]);
  }
  if (in[0] == kFormatVersion) {
    if (in[13] & ~kOptAll) return false;
    tmp.wifiDisabled = (in[13] & kOptWifiDisabled) != 0;
    tmp.xinputFull = (in[13] & kOptXInputFull) != 0;
    memcpy(tmp.usbName, in + 14, kUsbNameSize);
  }
  // Valida só o global: perfis padrão são sempre válidos.
  if (!isValid(tmp)) return false;
  if (in[0] == kFormatVersionV2 && tmp.orientation >= 4) return false;
  out = tmp;
  return true;
}

}  // namespace

Profile::Profile() {
  for (uint8_t i = 0; i < kButtons; ++i) remap[i] = i;
  memset(name, 0, sizeof(name));
  memcpy(name, "Perfil", 6);
}

 Profile defaultProfile(uint8_t index) {
  Profile p;
  p.name[6] = ' ';
  p.name[7] = static_cast<char>('1' + (index % 9));
  return p;
}

Config::Config() {
  memset(usbName, 0, sizeof(usbName));
  for (uint8_t i = 0; i < kProfiles; ++i) profiles[i] = defaultProfile(i);
}

 bool isValidName(const char* name, size_t size, bool allowEmpty) {
  if (name == nullptr || size == 0) return false;
  size_t n = 0;
  while (n < size && name[n] != 0) {
    const unsigned char c = static_cast<unsigned char>(name[n]);
    if (c < 0x20 || c > 0x7E) return false;
    ++n;
  }
  if (n >= size) return false;  // sem o zero final
  if (n == 0 && !allowEmpty) return false;
  for (size_t i = n; i < size; ++i)
    if (name[i] != 0) return false;
  return true;
}

 bool setName(char* name, size_t size, const char* text, bool allowEmpty) {
  if (name == nullptr || size == 0 || text == nullptr) return false;
  char tmp[32];
  if (size > sizeof(tmp)) return false;
  memset(tmp, 0, sizeof(tmp));
  size_t n = 0;
  while (n < size - 1 && text[n] != 0) {
    tmp[n] = text[n];
    ++n;
  }
  if (text[n] != 0) return false;  // não cabe
  if (!isValidName(tmp, size, allowEmpty)) return false;
  memcpy(name, tmp, size);
  return true;
}

bool Profile::operator==(const Profile& o) const {
  return socd == o.socd && dpad == o.dpad && fourWay == o.fourWay && enabled == o.enabled &&
         targetGame == o.targetGame && toggleMask == o.toggleMask &&
         sameRemap(remap, o.remap) && sameName(name, o.name, kProfileNameSize);
}

bool Config::operator==(const Config& o) const {
  if (mode != o.mode || lockMenu != o.lockMenu || active != o.active ||
      orientation != o.orientation || debounceUs != o.debounceUs ||
      debounceConfirm != o.debounceConfirm || hidLayout != o.hidLayout ||
      oledContrast != o.oledContrast || oledSleepMin != o.oledSleepMin ||
      oledLayout != o.oledLayout || xinputSubtype != o.xinputSubtype ||
      wifiDisabled != o.wifiDisabled || xinputFull != o.xinputFull ||
      !sameName(usbName, o.usbName, kUsbNameSize))
    return false;
  for (uint8_t i = 0; i < kProfiles; ++i)
    if (!(profiles[i] == o.profiles[i])) return false;
  return true;
}

 bool applyBootCombo(uint32_t held, Config& cfg) {
  const Config before = cfg;
  const bool locked = cfg.lockMenu;

  if (held == (btn::S1 | btn::S2 | btn::A1)) {
    if (!locked) cfg = Config{};
    return cfg != before;
  }
  if (held == btn::B3) cfg.mode = InputMode::Hid;
  if (held == btn::B2) cfg.mode = InputMode::XInput;
  if (held == btn::B1) cfg.mode = InputMode::Switch;
  if (held == btn::R2) cfg.mode = InputMode::Keyboard;
  if (held == (btn::S2 | btn::A1) && !locked) cfg.profile().socd = SocdMode::Bypass;

  const uint32_t dir = held & btn::DIRECTIONS;
  const uint32_t rest = held & ~btn::DIRECTIONS;
  if (!locked && exactlyOne(dir) && (rest == btn::S1 || rest == btn::S2)) {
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
  if (!isValidTargetGame(static_cast<uint8_t>(p.targetGame))) return false;
  if (p.toggleMask & ~btn::ALL) return false;
  return isValidName(p.name, kProfileNameSize, false);
}

 bool isValid(const Config& cfg) {
  if (static_cast<uint8_t>(cfg.mode) > static_cast<uint8_t>(kLastInputMode)) return false;
  if (cfg.active >= kProfiles) return false;
  if (cfg.orientation >= kOrientations) return false;
  if (cfg.debounceUs > kDebounceMaxUs) return false;
  if (static_cast<uint8_t>(cfg.hidLayout) > static_cast<uint8_t>(kLastHidLayout)) return false;
  if (cfg.oledSleepMin > kOledSleepMaxMin) return false;
  if (static_cast<uint8_t>(cfg.oledLayout) > static_cast<uint8_t>(kLastOledLayout)) return false;
  if (static_cast<uint8_t>(cfg.xinputSubtype) > static_cast<uint8_t>(kLastXInputSubtype))
    return false;
  if (!isValidName(cfg.usbName, kUsbNameSize, true)) return false;
  for (const auto& p : cfg.profiles)
    if (!isValid(p)) return false;
  return cfg.profiles[cfg.active].enabled;  // o ativo nunca fica desativado
}

 uint8_t nextEnabledProfile(const Config& cfg, uint8_t from, int dir) {
  if (from >= kProfiles) return 0;
  const int step = dir < 0 ? kProfiles - 1 : 1;
  uint8_t i = from;
  for (uint8_t n = 1; n < kProfiles; ++n) {
    i = static_cast<uint8_t>((i + step) % kProfiles);
    if (cfg.profiles[i].enabled) return i;
  }
  return from;
}

 bool configChangeAllowed(const Config& cur, const Config& next) {
  if (!cur.lockMenu) return true;
  return next.lockMenu && next.mode == cur.mode;
}

 SocdMode effectiveSocd(SocdMode m, InputMode mode) {
  return (mode == InputMode::Switch && m == SocdMode::Bypass) ? SocdMode::Neutral : m;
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

 uint32_t applyOrientation(uint32_t buttons, uint8_t orientation) {
  const uint32_t out = buttons & ~btn::DIRECTIONS;
  uint32_t dir = buttons & btn::DIRECTIONS;
  orientation %= kOrientations;
  if (orientation >= 4) {  // espelho horizontal antes do giro
    const uint32_t lr = dir & (btn::LEFT | btn::RIGHT);
    dir &= ~(btn::LEFT | btn::RIGHT);
    if (lr & btn::LEFT) dir |= btn::RIGHT;
    if (lr & btn::RIGHT) dir |= btn::LEFT;
  }
  for (uint8_t i = 0; i < orientation % 4; ++i) {
    uint32_t next = 0;  // um passo de 90° no sentido horário
    if (dir & btn::UP) next |= btn::RIGHT;
    if (dir & btn::RIGHT) next |= btn::DOWN;
    if (dir & btn::DOWN) next |= btn::LEFT;
    if (dir & btn::LEFT) next |= btn::UP;
    dir = next;
  }
  return out | dir;
}

 void encodeProfile(const Profile& p, uint8_t* out) {
  out[0] = static_cast<uint8_t>(p.socd);
  out[1] = static_cast<uint8_t>(p.dpad);
  for (uint8_t i = 0; i < kButtons; ++i) out[2 + i] = p.remap[i];
  out[19] = p.fourWay ? 1 : 0;
  out[20] = p.enabled ? 1 : 0;
  out[21] = static_cast<uint8_t>(p.targetGame);
  for (int i = 0; i < 4; ++i) out[22 + i] = static_cast<uint8_t>(p.toggleMask >> (8 * i));
  memcpy(out + 26, p.name, kProfileNameSize);
}

 bool decodeProfile(const uint8_t* in, size_t len, Profile& p) {
  if (in == nullptr) return false;
  if (len != kProfileSizeV2 && len != kProfileSizeV3 && len < kProfileSize) return false;
  Profile tmp = p;  // campos que o formato antigo não tem
  tmp.socd = static_cast<SocdMode>(in[0]);
  tmp.dpad = static_cast<DpadMode>(in[1]);
  for (uint8_t i = 0; i < kButtons; ++i) tmp.remap[i] = in[2 + i];
  tmp.fourWay = false;
  if (len >= kProfileSizeV3) {
    if (in[19] > 1) return false;
    tmp.fourWay = in[19] == 1;
  }
  if (len >= kProfileSize) {
    if (in[20] > 1) return false;
    tmp.enabled = in[20] == 1;
    tmp.targetGame = static_cast<TargetGame>(in[21]);
    tmp.toggleMask = get32(in + 22);
    memcpy(tmp.name, in + 26, kProfileNameSize);
  }
  if (!isValid(tmp)) return false;
  p = tmp;
  return true;
}

 size_t encodeConfig(const Config& cfg, uint8_t* out) {
  out[0] = kFormatVersion;
  out[1] = static_cast<uint8_t>(cfg.mode);
  out[2] = cfg.lockMenu ? 1 : 0;
  out[3] = cfg.active;
  out[4] = cfg.orientation;
  out[5] = static_cast<uint8_t>(cfg.debounceUs & 0xFF);
  out[6] = static_cast<uint8_t>(cfg.debounceUs >> 8);
  out[7] = cfg.debounceConfirm ? 1 : 0;
  out[8] = static_cast<uint8_t>(cfg.hidLayout);
  out[9] = cfg.oledContrast;
  out[10] = cfg.oledSleepMin;
  out[11] = static_cast<uint8_t>(cfg.oledLayout);
  out[12] = static_cast<uint8_t>(cfg.xinputSubtype);
  out[13] = static_cast<uint8_t>((cfg.wifiDisabled ? kOptWifiDisabled : 0) |
                                 (cfg.xinputFull ? kOptXInputFull : 0));
  memcpy(out + 14, cfg.usbName, kUsbNameSize);
  for (uint8_t i = 0; i < kProfiles; ++i)
    encodeProfile(cfg.profiles[i], out + kGlobalSize + static_cast<size_t>(i) * kProfileSize);
  return kConfigSize;
}

 bool decodeConfig(const uint8_t* in, size_t len, Config& cfg) {
  Config tmp;
  size_t global = 0, profileSize = 0;
  if (!decodeGlobal(in, len, tmp, global, profileSize)) return false;
  for (uint8_t i = 0; i < kProfiles; ++i) {
    if (!decodeProfile(in + global + static_cast<size_t>(i) * profileSize, profileSize, tmp.profiles[i])) return false;
  }
  if (!isValid(tmp)) return false;  // ex.: perfil ativo desativado
  cfg = tmp;
  return true;
}

 LoadResult loadConfig(const uint8_t* in, size_t len, Config& cfg) {
  LoadResult r;
  cfg = Config{};
  if (in == nullptr || len == 0) return r;  // Empty
  r.version = in[0];
  if (configIsReadOnly(in, len)) {
    r.status = LoadStatus::Newer;
    return r;
  }
  Config tmp;
  size_t global = 0, profileSize = 0;
  if (!decodeGlobal(in, len, tmp, global, profileSize)) {
    r.status = LoadStatus::Invalid;
    return r;
  }
  for (uint8_t i = 0; i < kProfiles; ++i) {
    if (!decodeProfile(in + global + static_cast<size_t>(i) * profileSize, profileSize, tmp.profiles[i])) {
      tmp.profiles[i] = defaultProfile(i);
      r.badProfiles |= static_cast<uint8_t>(1u << i);
    }
  }
  if (!tmp.profiles[tmp.active].enabled) {  // não deveria acontecer: reativa
    tmp.profiles[tmp.active].enabled = true;
    r.badProfiles |= static_cast<uint8_t>(1u << tmp.active);
  }
  cfg = tmp;
  r.status = r.badProfiles ? LoadStatus::Recovered : LoadStatus::Ok;
  return r;
}

 bool configIsReadOnly(const uint8_t* in, size_t len) {
  return in != nullptr && len > 0 && in[0] > kFormatVersion && in[0] != 0xFF;
}

 bool configNeedsWrite(const uint8_t* stored, size_t storedLen, const Config& cfg) {
  if (configIsReadOnly(stored, storedLen)) return false;
  if (stored == nullptr || storedLen != kConfigSize) return true;
  uint8_t blob[kConfigSize];
  encodeConfig(cfg, blob);
  for (size_t i = 0; i < kConfigSize; ++i)
    if (blob[i] != stored[i]) return true;
  return false;
}

// ==========================================================================
// lib/core/src/latency_stats.cpp
// ==========================================================================
uint8_t Log2Histogram::bucketOf(uint32_t v) {
  return v == 0 ? 0 : static_cast<uint8_t>(32 - __builtin_clz(v));
}

uint32_t Log2Histogram::bucketUpper(uint8_t i) {
  if (i == 0) return 0;
  if (i >= 32) return 0xFFFFFFFFu;
  return (1u << i) - 1;
}

void Log2Histogram::add(uint32_t v) {
  ++buckets_[bucketOf(v)];
  if (count_ != 0xFFFFFFFFu) ++count_;
  if (v > max_) max_ = v;
}

void Log2Histogram::reset() {
  for (auto& b : buckets_) b = 0;
  count_ = max_ = 0;
}

uint32_t Log2Histogram::percentile(uint8_t p) const {
  if (count_ == 0) return 0;
  if (p > 100) p = 100;
  if (p == 0) p = 1;
  // Posição (1..count) da amostra do percentil, arredondando para cima.
  const uint64_t rank = (static_cast<uint64_t>(count_) * p + 99) / 100;
  uint64_t acc = 0;
  for (uint8_t i = 0; i < kBuckets; ++i) {
    acc += buckets_[i];
    if (acc >= rank) {
      const uint32_t up = bucketUpper(i);
      return up < max_ ? up : max_;
    }
  }
  return max_;
}

HistSummary Log2Histogram::summary() const {
  HistSummary s;
  s.p50 = percentile(50);
  s.p99 = percentile(99);
  s.max = max_;
  s.count = count_;
  return s;
}

// ==========================================================================
// lib/core/src/conformity.cpp
// ==========================================================================
namespace {
constexpr uint32_t kAttacks = btn::B1 | btn::B2 | btn::B3 | btn::B4 | btn::L1 | btn::R1 |
                              btn::L2 | btn::R2 | btn::L3 | btn::R3;
}  // namespace

 ConformityReport checkConformity(const Profile& p) {
  ConformityReport r;
  uint32_t seen = 0, twice = 0;
  for (uint8_t i = 0; i < kButtons; ++i) {
    const uint8_t t = p.remap[i];
    if (t >= kButtons) continue;  // desligado (ou inválido)
    const uint32_t bit = 1u << t;
    if (seen & bit) twice |= bit;
    seen |= bit;
  }
  r.directions = twice & btn::DIRECTIONS;
  r.attacks = twice & kAttacks;
  if (r.directions) r.flags |= conformity::kDuplicateDirection;
  if (r.attacks) r.flags |= conformity::kDuplicateAttack;
  if (p.fourWay) r.flags |= conformity::kFourWay;
  if (!socdAllowedBy(p.targetGame, p.socd)) r.flags |= conformity::kSocdOutOfRule;
  if (p.toggleMask != 0) r.flags |= conformity::kToggleActive;
  return r;
}

 const char* conformityCode(uint8_t bit) {
  switch (bit) {
    case conformity::kDuplicateDirection: return "DIRECAO_DUPLICADA";
    case conformity::kDuplicateAttack: return "ATAQUE_DUPLICADO";
    case conformity::kDirectionAndLever: return "DIRECAO_E_ALAVANCA";
    case conformity::kFourWay: return "MODO_4_DIRECOES";
    case conformity::kSocdOutOfRule: return "SOCD_FORA_DA_REGRA";
    case conformity::kToggleActive: return "TOGGLE_ATIVO";
    default: return nullptr;
  }
}

 const char* conformityShortText(uint8_t flags) {
  if (flags & conformity::kSocdOutOfRule) return "SOCD x REGRA";
  if (flags & conformity::kDuplicateDirection) return "DIR DUPLICADA";
  if (flags & conformity::kDuplicateAttack) return "ATQ DUPLICADO";
  if (flags & conformity::kFourWay) return "4 DIRECOES";
  if (flags & conformity::kToggleActive) return "ALTERNAR";
  if (flags & conformity::kDirectionAndLever) return "DIR+ALAVANCA";
  return "";
}

// ==========================================================================
// lib/core/src/fourway.cpp
// ==========================================================================
namespace {
// Ordem de desempate quando duas direções chegam na mesma varredura: a última
// da lista vence (fica no topo da pilha).
constexpr uint32_t kTieOrder[4] = {btn::RIGHT, btn::LEFT, btn::DOWN, btn::UP};
}  // namespace

uint32_t FourWayFilter::apply(uint32_t mask) {
  const uint32_t dir = mask & btn::DIRECTIONS;

  // Tira da pilha o que foi solto.
  uint8_t n = 0;
  for (uint8_t i = 0; i < count_; ++i)
    if (dir & order_[i]) order_[n++] = order_[i];
  count_ = n;

  // Empilha o que acabou de ser apertado.
  const uint32_t pressed = dir & ~prev_;
  for (uint32_t d : kTieOrder)
    if ((pressed & d) && count_ < 4) order_[count_++] = d;

  prev_ = dir;
  current_ = count_ ? order_[count_ - 1] : 0;
  return (mask & ~btn::DIRECTIONS) | current_;
}

void FourWayFilter::reset() {
  prev_ = current_ = 0;
  count_ = 0;
}

// ==========================================================================
// lib/core/src/hold_confirm.cpp
// ==========================================================================
void HoldConfirm::start(uint32_t held, uint32_t nowUs) {
  active_ = true;
  armed_ = !(held & btn::S2);
  holding_ = false;
  startUs_ = nowUs;
}

HoldConfirm::Result HoldConfirm::update(uint32_t held, uint32_t nowUs) {
  if (!active_) return Result::Idle;
  if (nowUs - startUs_ >= kConfirmWindowUs) {
    active_ = false;
    return Result::Expired;
  }
  const bool s2Alone = held == btn::S2;
  if (!(held & btn::S2)) armed_ = true;
  if (!armed_ || !s2Alone) {
    holding_ = false;
    return Result::Waiting;
  }
  if (!holding_) {
    holding_ = true;
    holdStartUs_ = nowUs;
  } else if (nowUs - holdStartUs_ >= kConfirmHoldUs) {
    active_ = false;
    return Result::Confirmed;
  }
  return Result::Waiting;
}

uint32_t HoldConfirm::remainingHoldUs(uint32_t nowUs) const {
  if (!active_) return 0;
  if (!holding_) return kConfirmHoldUs;
  const uint32_t held = nowUs - holdStartUs_;
  return held >= kConfirmHoldUs ? 0 : kConfirmHoldUs - held;
}

// ==========================================================================
// lib/core/src/input_history.cpp
// ==========================================================================
namespace {
constexpr const char* kNames[17] = {
    "U", "D", "L", "R", "B1", "B2", "B3", "B4", "L1",
    "R1", "L2", "R2", "S1", "S2", "L3", "R3", "A1",
};
}  // namespace

 uint8_t numpadDirection(uint32_t mask) {
  int h = 0, v = 0;
  if ((mask & btn::LEFT) && !(mask & btn::RIGHT)) h = -1;
  if ((mask & btn::RIGHT) && !(mask & btn::LEFT)) h = 1;
  if ((mask & btn::UP) && !(mask & btn::DOWN)) v = 1;
  if ((mask & btn::DOWN) && !(mask & btn::UP)) v = -1;
  return static_cast<uint8_t>(5 + h + 3 * v);
}

void InputHistory::update(uint32_t mask, uint32_t nowUs) {
  mask &= btn::ALL;
  if (!started_) {
    started_ = true;
    lastUs_ = nowUs;
    prev_ = 0;  // o que já está segurado no começo conta como aperto
  }
  const uint8_t dir = numpadDirection(mask);
  const uint32_t pressed = mask & ~prev_ & ~btn::DIRECTIONS;
  const bool dirChanged = dir != numpadDirection(prev_);
  prev_ = mask;
  if (!dirChanged && !pressed) return;

  HistoryEntry& e = entries_[head_];
  e.dir = dir;
  e.buttons = pressed;
  e.dtMs = (nowUs - lastUs_) / 1000;
  lastUs_ = nowUs;
  head_ = static_cast<uint8_t>((head_ + 1) % kSize);
  if (count_ < kSize) ++count_;
  ++revision_;
}

void InputHistory::clear() {
  head_ = count_ = 0;
  started_ = false;
  ++revision_;
}

const HistoryEntry& InputHistory::at(uint8_t i) const {
  static const HistoryEntry kEmpty;
  if (i >= count_) return kEmpty;
  return entries_[(head_ + kSize - 1 - i) % kSize];
}

 size_t formatHistoryEntry(const HistoryEntry& e, char* out, size_t cap) {
  if (out == nullptr || cap == 0) return 0;
  size_t n = 0;
  auto put = [&](const char* s) {
    const size_t l = strlen(s);
    if (n + l + 1 > cap) return false;
    memcpy(out + n, s, l);
    n += l;
    return true;
  };
  const char d[2] = {static_cast<char>('0' + (e.dir <= 9 ? e.dir : 5)), 0};
  bool ok = put(d);
  for (uint8_t i = 4; ok && i < 17; ++i) {
    if (e.buttons & (1u << i)) ok = put("+") && put(kNames[i]);
  }
  if (!ok) {
    out[0] = 0;
    return 0;
  }
  out[n] = 0;
  return n;
}

 size_t formatHistoryLine(const InputHistory& h, char* out, size_t cap, uint32_t gapMs) {
  if (out == nullptr || cap == 0) return 0;
  out[0] = 0;
  // Monta da mais recente para a mais antiga, da direita para a esquerda.
  char tmp[128];
  size_t start = sizeof(tmp) - 1;
  tmp[start] = 0;
  const size_t room = cap - 1 < sizeof(tmp) - 1 ? cap - 1 : sizeof(tmp) - 1;
  bool pendingGap = false;
  for (uint8_t i = 0; i < h.size(); ++i) {
    const HistoryEntry& e = h.at(i);
    const bool skip = e.dir == 5 && e.buttons == 0;
    if (!skip) {
      char tok[64];
      size_t l = formatHistoryEntry(e, tok, sizeof(tok));
      const size_t extra = pendingGap ? 1 : 0;
      const size_t used = sizeof(tmp) - 1 - start;
      if (l == 0 || used + l + extra > room) break;
      if (extra) tmp[--start] = ' ';
      start -= l;
      memcpy(tmp + start, tok, l);
      pendingGap = false;
    }
    if (e.dtMs > gapMs && start < sizeof(tmp) - 1) pendingGap = true;
  }
  const size_t len = sizeof(tmp) - 1 - start;
  memcpy(out, tmp + start, len + 1);
  return len;
}

// ==========================================================================
// lib/core/src/keyboard.cpp
// ==========================================================================
// Ordem dos bits de buttons.h: UP DOWN LEFT RIGHT B1 B2 B3 B4 L1 R1 L2 R2 S1 S2 L3 R3 A1
const uint8_t kKeyboardMap[17] = {
    0x52,                // UP     seta p/ cima
    0x51,                // DOWN   seta p/ baixo
    0x50,                // LEFT   seta p/ esquerda
    0x4F,                // RIGHT  seta p/ direita
    hidkey::SHIFT_LEFT,  // B1
    0x1D,                // B2     Z
    hidkey::CONTROL_LEFT,  // B3
    hidkey::ALT_LEFT,    // B4
    0x06,                // L1     C
    0x2C,                // R1     Espaço
    0x19,                // L2     V
    0x1B,                // R2     X
    0x22,                // S1     5
    0x1E,                // S2     1
    0x2E,                // L3     =
    0x2D,                // R3     -
    0x26,                // A1     9
};

 void buildKeyboardReport(uint32_t cleaned, uint8_t out[kKeyboardReportSize]) {
  for (uint8_t i = 0; i < kKeyboardReportSize; ++i) out[i] = 0;
  uint8_t n = 0;
  bool overflow = false;
  for (uint8_t i = 0; i < 17; ++i) {
    if (!(cleaned & (1u << i))) continue;
    const uint8_t k = kKeyboardMap[i];
    if (k >= 0xE0 && k <= 0xE7) {
      out[0] |= static_cast<uint8_t>(1u << (k - 0xE0));
    } else if (n < 6) {
      out[2 + n++] = k;
    } else {
      overflow = true;
    }
  }
  if (overflow)
    for (uint8_t i = 0; i < 6; ++i) out[2 + i] = hidkey::ERROR_ROLLOVER;
}

// ==========================================================================
// lib/core/src/safe_mode.cpp
// ==========================================================================
namespace {
 bool intact(const SafeModeCounter& c) {
  return c.magic == kSafeModeMagic && c.check == static_cast<uint8_t>(~c.crashes);
}
 void store(SafeModeCounter& c, uint8_t crashes) {
  c.magic = kSafeModeMagic;
  c.crashes = crashes;
  c.check = static_cast<uint8_t>(~crashes);
}
}  // namespace

 bool safeModeDecide(ResetKind kind, SafeModeCounter& c) {
  if (kind == ResetKind::PowerOn || !intact(c)) {
    store(c, 0);
    // Um brownout pode chegar com a RAM do RTC ainda intacta; se não, conta 1.
    if (kind == ResetKind::Brownout) store(c, 1);
    return false;
  }
  switch (kind) {
    case ResetKind::Panic:
    case ResetKind::Watchdog:
    case ResetKind::Brownout:
      store(c, c.crashes < 0xFF ? static_cast<uint8_t>(c.crashes + 1) : c.crashes);
      break;
    default:
      store(c, 0);
      break;
  }
  return c.crashes >= kSafeModeCrashes;
}

 void safeModeMarkStable(SafeModeCounter& c) { store(c, 0); }

 const char* resetKindName(ResetKind kind) {
  switch (kind) {
    case ResetKind::PowerOn: return "energia";
    case ResetKind::Software: return "software";
    case ResetKind::Panic: return "panico";
    case ResetKind::Watchdog: return "watchdog";
    case ResetKind::Brownout: return "brownout";
    case ResetKind::Other: return "outro";
  }
  return "outro";
}

// ==========================================================================
// lib/core/src/screen_saver.cpp
// ==========================================================================
void ScreenSaver::update(uint32_t buttons, bool usbSuspended, uint8_t sleepMin, uint32_t nowUs) {
  if (!started_) {
    started_ = true;
    prev_ = buttons;
    lastActivityUs_ = lastShiftUs_ = nowUs;
  }
  const bool activity = buttons != prev_;
  prev_ = buttons;
  if (activity) lastActivityUs_ = nowUs;

  const uint64_t idleLimit = static_cast<uint64_t>(sleepMin) * 60000000ull;
  const bool idle = sleepMin != 0 && static_cast<uint64_t>(nowUs - lastActivityUs_) >= idleLimit;
  const bool sleep = usbSuspended || idle;

  if (sleep != asleep_) {
    asleep_ = sleep;
    if (!sleep) {  // acordou: anda a origem
      shift_ = static_cast<uint8_t>((shift_ + 1) % kMaxShift);
      lastShiftUs_ = nowUs;
    }
    ++revision_;
    return;
  }
  if (!asleep_ && nowUs - lastShiftUs_ >= kShiftEveryUs) {
    shift_ = static_cast<uint8_t>((shift_ + 1) % kMaxShift);
    lastShiftUs_ = nowUs;
    ++revision_;
  }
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

constexpr uint32_t kUnlockCombo = btn::S1 | btn::S2 | btn::A1;
constexpr uint32_t kStatusCombo = btn::S1 | btn::A1;

}  // namespace

void Hotkeys::trackStatus(uint32_t held, uint32_t nowUs, Action& action) {
  const bool combo = (held & kUnlockCombo) == kStatusCombo;  // S1+A1, sem S2
  if (!combo) {
    statusHolding_ = statusFired_ = false;
    return;
  }
  if (!statusHolding_) {
    statusHolding_ = true;
    statusStartUs_ = nowUs;
    return;
  }
  if (!statusFired_ && nowUs - statusStartUs_ >= kStatusHoldUs && action == Action::None) {
    statusFired_ = true;  // uma vez por aperto
    action = Action::ShowStatus;
  }
}

uint32_t Hotkeys::process(uint32_t held, uint32_t nowUs, const Config& cfg, Action& action) {
  action = Action::None;
  capture_ = false;

  if (cfg.lockMenu) {
    // Modo torneio: a camada não existe. Só conta o tempo de S1+S2+A1.
    // (Se a trava acabou de ser ligada pela camada, espera soltar S1 ou S2
    // para pedir o salvamento.)
    if (layer_ && !((held & btn::S1) && (held & btn::S2))) {
      layer_ = false;
      if (changed_) {
        saveRequest_ = true;
        changed_ = false;
      }
    }
    const bool combo = (held & kUnlockCombo) == kUnlockCombo;
    if (!combo) {
      unlockArmed_ = true;
      unlockHolding_ = false;
    } else if (unlockArmed_) {
      if (!unlockHolding_) {
        unlockHolding_ = true;
        unlockStartUs_ = nowUs;
      } else if (nowUs - unlockStartUs_ >= kUnlockHoldUs) {
        action = Action::Unlock;
        unlockArmed_ = unlockHolding_ = false;
        // O que está segurado fica fora do jogo até soltar; ao soltar S1 ou
        // S2 (já destravado), a camada fecha e pede para salvar.
        suppressed_ = held;
      }
    }
    trackStatus(held, nowUs, action);
    suppressed_ &= held;
    prev_ = held;
    return held & ~suppressed_;
  }
  unlockArmed_ = false;  // ao ligar a trava, o combo precisa ser solto antes
  unlockHolding_ = false;

  const bool layer = (held & btn::S1) && (held & btn::S2);
  if (layer) {
    statusHolding_ = false;  // com S2 não é a consulta
    const uint32_t pressed = held & ~prev_;
    for (const auto& b : kBindings) {
      if (pressed & b.button) {
        action = b.action;
        break;  // um atalho por varredura
      }
    }
    capture_ = cfg.mode == InputMode::Switch && (held & btn::R3);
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
  trackStatus(held, nowUs, action);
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
    case Action::Profile4: {
      const uint8_t i = static_cast<uint8_t>(static_cast<uint8_t>(a) -
                                             static_cast<uint8_t>(Action::Profile1));
      if (cfg.profiles[i].enabled) cfg.active = i;  // desativado: pula
      break;
    }
    case Action::CycleDpad:
      p.dpad = static_cast<DpadMode>((static_cast<uint8_t>(p.dpad) + 1) % 3);
      break;
    case Action::ToggleLock:
      cfg.lockMenu = true;  // desligar só por Action::Unlock
      break;
    case Action::Unlock:
      cfg.lockMenu = false;
      break;
    case Action::ShowStatus:
      break;
  }
  return cfg != before;
}

// ==========================================================================
// lib/core/src/menu.cpp
// ==========================================================================
namespace {

enum Item : uint8_t {
  // do perfil ativo
  kProfile,
  kSocd,
  kDpad,
  kFourWay,
  kGame,
  kToggle,
  // globais
  kOrientation,
  kLock,
  kUsb,
  kHidLayout,
  kXinput,
  kXinputFull,
  kDebounce,
  kConfirm,
  kContrast,
  kSleep,
  kScreen,
  kNoRadio,
  // telas e ações
  kProfileList,
  kRemap,
  kHistory,
  kTelemetry,
  kShortTest,
  kAbout,
  kWifi,
  kFactory,
  kExit,
  kItems,
};

constexpr uint8_t kLastValueItem = kNoRadio;

constexpr const char* kLabels[kItems] = {
    "PERFIL",     "SOCD",      "DIRECOES",   "4 DIRECOES", "JOGO",       "ALTERNAR",
    "ORIENTACAO", "TRAVA",     "MODO USB",   "LAYOUT HID", "XINPUT",     "XINPUT COMPLETO",
    "DEBOUNCE",   "CONFIRMA",  "CONTRASTE",  "APAGA TELA", "TELA",       "SEM RADIO",
    "PERFIS ATIVADOS", "REMAPEAR", "HISTORICO", "TELEMETRIA", "AUTOTESTE", "SOBRE",
    "MODO WIFI",  "FABRICA",   "SAIR",
};

constexpr const char* kButtonNames[kButtons] = {
    "UP", "DOWN", "LEFT", "RIGHT", "B1", "B2", "B3", "B4", "L1",
    "R1", "L2", "R2", "S1", "S2", "L3", "R3", "A1",
};

constexpr const char* kOrientationNames[kOrientations] = {"0",   "90",   "180",   "270",
                                                          "E 0", "E 90", "E 180", "E 270"};

// Valores oferecidos no menu (a página aceita qualquer um dentro da faixa).
constexpr uint16_t kDebounceSteps[] = {0, 500, 1000, 2000, 3000, 4000, 5000, 7000, 10000};
constexpr uint16_t kContrastSteps[] = {0x0F, 0x2F, 0x4F, 0x6F, 0x8F, 0xAF, 0xCF, 0xEF, 0xFF};
constexpr uint16_t kSleepSteps[] = {0, 1, 2, 5, 10, 15, 30, 60, 120};

constexpr uint8_t kItemRows = kMenuLines - 1;  // a 1ª linha é o título

 bool hasValue(uint8_t item) { return item <= kLastValueItem; }

// Avança `v` em `d` (+1/-1) dentro de 0..n-1, dando a volta.
 uint8_t step(uint8_t v, int d, uint8_t n) {
  return static_cast<uint8_t>((v + n + d) % n);
}

// Próximo valor da lista (crescente) acima/abaixo de `v`, dando a volta.
// Serve também quando `v` não está na lista (veio da página).
template <size_t N>
uint16_t stepList(uint16_t v, int d, const uint16_t (&list)[N]) {
  if (d > 0) {
    for (size_t i = 0; i < N; ++i)
      if (list[i] > v) return list[i];
    return list[0];
  }
  for (size_t i = N; i-- > 0;)
    if (list[i] < v) return list[i];
  return list[N - 1];
}

// Evento desta varredura, um por vez, nesta ordem de prioridade.
 uint32_t firstEvent(uint32_t ev) {
  constexpr uint32_t kOrder[] = {btn::UP, btn::DOWN, btn::LEFT, btn::RIGHT, btn::B1, btn::B2};
  for (uint32_t b : kOrder)
    if (ev & b) return b;
  return ev & (~ev + 1);  // outro botão: o de bit mais baixo
}

// Copia até kMenuCols letras (o resto é cortado).
 void setLine(MenuView& v, uint8_t row, const char* s) {
  size_t n = 0;
  for (; s && s[n] && n < kMenuCols; ++n) v.line[row][n] = s[n];
  v.line[row][n] = 0;
}

// printf numa linha; o que passar de kMenuCols letras é cortado.
__attribute__((format(printf, 3, 4))) void lineF(MenuView& v, uint8_t row, const char* fmt, ...) {
  char tmp[64];
  va_list ap;
  va_start(ap, fmt);
  (void)vsnprintf(tmp, sizeof(tmp), fmt, ap);  // cortar é o esperado
  va_end(ap);
  setLine(v, row, tmp);
}

// Rótulo à esquerda e valor encostado à direita (kMenuCols letras). Com
// rótulo de até 10 e valor de até 11 letras é o mesmo que "%-10s%11s".
 void labelValue(MenuView& v, uint8_t row, const char* label, const char* value) {
  const size_t nl = strlen(label), nv = strlen(value);
  const size_t gap = nl + nv < kMenuCols ? kMenuCols - nl - nv : 1;
  lineF(v, row, "%s%*s%s", label, static_cast<int>(gap), "", value);
}

// Copia `in` em maiúsculas (a fonte do display não tem minúsculas).
template <size_t N>
void upperCopy(const char* in, size_t inSize, char (&out)[N]) {
  memset(out, 0, N);
  for (size_t i = 0; i + 1 < N && i < inSize && in[i]; ++i) {
    const char c = in[i];
    out[i] = (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
  }
}

// Nome do perfil em maiúsculas (até 11 letras).
void upperName(const Profile& p, char (&out)[kProfileNameSize]) {
  upperCopy(p.name, sizeof(p.name), out);
}

// Primeira linha da janela de `rows` itens que mostra `cursor` no meio.
 uint8_t windowStart(uint8_t cursor, uint8_t total, uint8_t rows) {
  if (total <= rows) return 0;
  int first = cursor - rows / 2;
  if (first < 0) first = 0;
  if (first > total - rows) first = total - rows;
  return static_cast<uint8_t>(first);
}

 const char* yesNo(bool b) { return b ? "SIM" : "NAO"; }

 const char* valueText(uint8_t item, const Config& cfg, char* buf, size_t len) {
  const Profile& p = cfg.profile();
  switch (item) {
    case kProfile: {
      // "P1 NOME" (nome em maiúsculas, cortado para caber em 11 letras)
      char name[kProfileNameSize];
      upperName(p, name);
      (void)snprintf(buf, len, "P%u %.8s", cfg.active + 1u, name);
      return buf;
    }
    case kGame: return targetGameName(p.targetGame);
    case kToggle: {
      const int n = __builtin_popcount(p.toggleMask);
      if (n == 0) return "NENHUM";
      (void)snprintf(buf, len, "%d, B1 LIMPA", n);
      return buf;
    }
    case kSocd: return socdName(p.socd);
    case kDpad: return dpadName(p.dpad);
    case kFourWay: return yesNo(p.fourWay);
    case kOrientation: return orientationName(cfg.orientation);
    case kLock: return yesNo(cfg.lockMenu);
    case kUsb: return modeName(cfg.mode);
    case kHidLayout: return cfg.hidLayout == HidLayout::Android ? "ANDROID" : "PS3/DINPUT";
    case kXinput: return cfg.xinputSubtype == XInputSubtype::ArcadeStick ? "STICK" : "GAMEPAD";
    case kXinputFull: return yesNo(cfg.xinputFull);
    case kNoRadio: return yesNo(cfg.wifiDisabled);
    case kDebounce:
      if (cfg.debounceUs == 0) return "DESLIGADO";
      (void)snprintf(buf, len, "%u.%uMS", cfg.debounceUs / 1000u, (cfg.debounceUs % 1000u) / 100u);
      return buf;
    case kConfirm: return yesNo(cfg.debounceConfirm);
    case kContrast:
      (void)snprintf(buf, len, "%u", cfg.oledContrast);
      return buf;
    case kSleep:
      if (cfg.oledSleepMin == 0) return "NUNCA";
      (void)snprintf(buf, len, "%u MIN", cfg.oledSleepMin);
      return buf;
    case kScreen:
      switch (cfg.oledLayout) {
        case OledLayout::Leverless: return "LEVERLESS";
        case OledLayout::Stick: return "STICK";
        case OledLayout::History: return "HISTORICO";
      }
      return "?";
    default: return "";
  }
}

template <typename E>
 E stepEnum(E v, int d, E last) {
  return static_cast<E>(step(static_cast<uint8_t>(v), d, static_cast<uint8_t>(last) + 1));
}

 void changeValue(uint8_t item, int d, Config& cfg) {
  Profile& p = cfg.profile();
  switch (item) {
    case kProfile:
      cfg.active = nextEnabledProfile(cfg, cfg.active, d);  // pula desativados
      break;
    case kSocd:
      p.socd = stepEnum(p.socd, d, kLastSocdMode);
      break;
    case kDpad:
      p.dpad = stepEnum(p.dpad, d, DpadMode::RightStick);
      break;
    case kFourWay:
      p.fourWay = !p.fourWay;
      break;
    case kGame:
      p.targetGame = stepEnum(p.targetGame, d, kLastTargetGame);
      break;
    case kToggle:
      p.toggleMask = 0;  // só limpa: a máscara é montada no configurador
      break;
    case kOrientation:
      cfg.orientation = step(cfg.orientation, d, kOrientations);
      break;
    case kUsb:
      cfg.mode = stepEnum(cfg.mode, d, kLastInputMode);
      break;
    case kHidLayout:
      cfg.hidLayout = stepEnum(cfg.hidLayout, d, kLastHidLayout);
      break;
    case kXinput:
      cfg.xinputSubtype = stepEnum(cfg.xinputSubtype, d, kLastXInputSubtype);
      break;
    case kXinputFull:
      cfg.xinputFull = !cfg.xinputFull;
      break;
    case kNoRadio:
      cfg.wifiDisabled = !cfg.wifiDisabled;
      break;
    case kDebounce:
      cfg.debounceUs = stepList(cfg.debounceUs, d, kDebounceSteps);
      break;
    case kConfirm:
      cfg.debounceConfirm = !cfg.debounceConfirm;
      break;
    case kContrast:
      cfg.oledContrast = static_cast<uint8_t>(stepList(cfg.oledContrast, d, kContrastSteps));
      break;
    case kSleep:
      cfg.oledSleepMin = static_cast<uint8_t>(stepList(cfg.oledSleepMin, d, kSleepSteps));
      break;
    case kScreen:
      cfg.oledLayout = stepEnum(cfg.oledLayout, d, kLastOledLayout);
      break;
    default:
      break;
  }
}

// Destino do remapeamento: os 17 botões e, depois, "desligado".
 uint8_t stepTarget(uint8_t t, int d) {
  const uint8_t idx = t == kNoButton ? kButtons : t;
  const uint8_t next = step(idx, d, kButtons + 1);
  return next == kButtons ? kNoButton : next;
}

}  // namespace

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
    case InputMode::Keyboard: return "TECLADO";
    case InputMode::AstroCityMini: return "ASTRO MINI";
    case InputMode::EgretII: return "EGRET II";
    case InputMode::NeoGeoMini: return "NEOGEO MINI";
    case InputMode::MegaDriveMini: return "MD MINI";
    case InputMode::PCEngineMini: return "PCE MINI";
    case InputMode::PSClassic: return "PS CLASSIC";
    case InputMode::XInputComposite: return "XINPUT+CFG";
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

 const char* targetGameName(TargetGame g) {
  switch (g) {
    case TargetGame::Free: return "LIVRE";
    case TargetGame::SF6: return "SF6";
    case TargetGame::Tekken8: return "TEKKEN 8";
    case TargetGame::TwoXKO: return "2XKO";
    case TargetGame::FatalFury: return "FATAL FURY";
    case TargetGame::EvoOther: return "OUTROS EVO";
    case TargetGame::SnkOther: return "OUTROS SNK";
  }
  return "?";
}

 const char* buttonName(uint8_t bit) { return bit < kButtons ? kButtonNames[bit] : "--"; }

 const char* orientationName(uint8_t o) { return o < kOrientations ? kOrientationNames[o] : "?"; }

uint32_t Menu::process(uint32_t held, uint32_t nowUs, Config& cfg, MenuCommand& cmd) {
  cmd = MenuCommand::None;
  if (!open_) {
    if (held == (btn::S1 | btn::S2) && !cfg.lockMenu) {
      if (!holding_) {
        holding_ = true;
        holdStartUs_ = nowUs;
      } else if (nowUs - holdStartUs_ >= kMenuHoldUs) {
        openMenu(held, nowUs, cfg);
        return 0;
      }
    } else {
      holding_ = false;
    }
    suppressed_ &= held;  // botão solto volta a valer
    return held & ~suppressed_;
  }

  // A trava ligou de fora (chave física, configurador): fecha já.
  if (cfg.lockMenu && !lockByMenu_) {
    close(held, MenuCommand::Closed, cmd);
    return 0;
  }

  ignore_ &= held;
  const uint32_t live = held & ~ignore_;
  const uint32_t pressed = live & ~prev_;
  prev_ = live;
  uint32_t ev = pressed;
  const uint32_t dir = live & btn::DIRECTIONS;
  if (pressed & btn::DIRECTIONS) {
    repeatStartUs_ = lastRepeatUs_ = nowUs;
  } else if (dir && (dir & (dir - 1)) == 0 && nowUs - repeatStartUs_ >= kMenuRepeatDelayUs &&
             nowUs - lastRepeatUs_ >= kMenuRepeatUs) {
    ev |= dir;  // direção segurada repete
    lastRepeatUs_ = nowUs;
  }

  if (!ev) {
    if (nowUs - lastInputUs_ >= kMenuIdleUs) close(held, MenuCommand::Closed, cmd);
    return 0;
  }
  lastInputUs_ = nowUs;
  ++revision_;
  ev = firstEvent(ev);

  switch (screen_) {
    case Screen::Main:
      handleMain(ev, cfg, held, cmd);
      break;
    case Screen::Profiles:
      handleProfiles(ev, cfg);
      break;
    case Screen::Remap:
      handleRemap(ev, cfg);
      break;
    case Screen::ShortTest:
      if (ev == btn::B1) cmd = MenuCommand::ShortTest;  // repete
      if (ev == btn::B2) screen_ = Screen::Main;
      break;
    case Screen::About:
      if (ev == btn::B2 || ev == btn::B1) screen_ = Screen::Main;
      break;
    case Screen::History:
      if (ev == btn::B1) cmd = MenuCommand::ClearHistory;
      if (ev == btn::B2) screen_ = Screen::Main;
      break;
    case Screen::Telemetry:
      if (ev == btn::LEFT || ev == btn::RIGHT)
        telemetryCursor_ = step(telemetryCursor_, ev == btn::LEFT ? -1 : +1, kButtons);
      if (ev == btn::B1) cmd = MenuCommand::ResetTelemetry;
      if (ev == btn::B2) screen_ = Screen::Main;
      break;
    case Screen::ConfirmWeb:
    case Screen::ConfirmFactory:
      if (ev == btn::B1 && !cfg.lockMenu)
        close(held, screen_ == Screen::ConfirmWeb ? MenuCommand::WebMode : MenuCommand::Factory, cmd);
      if (ev == btn::B2 || cfg.lockMenu) screen_ = Screen::Main;
      break;
  }
  return 0;
}

void Menu::forceClose(uint32_t held, MenuCommand& cmd) {
  cmd = MenuCommand::None;
  if (open_) close(held, MenuCommand::Closed, cmd);
}

void Menu::openMenu(uint32_t held, uint32_t nowUs, const Config& cfg) {
  open_ = true;
  holding_ = false;
  ignore_ = held;  // S1+S2 que abriram o menu não contam até soltar
  prev_ = 0;
  screen_ = Screen::Main;
  cursor_ = 0;
  openMode_ = cfg.mode;
  openSubtype_ = cfg.xinputSubtype;
  openXinputFull_ = cfg.xinputFull;
  lockByMenu_ = false;
  lastInputUs_ = nowUs;
  ++revision_;
}

void Menu::close(uint32_t held, MenuCommand reason, MenuCommand& cmd) {
  open_ = false;
  holding_ = false;
  lockByMenu_ = false;
  suppressed_ = held;  // nada do que está segurado vaza para o jogo
  screen_ = Screen::Main;
  cmd = reason;
  ++revision_;
}

void Menu::handleMain(uint32_t ev, Config& cfg, uint32_t held, MenuCommand& cmd) {
  if (ev == btn::UP) {
    cursor_ = step(cursor_, -1, kItems);
  } else if (ev == btn::DOWN) {
    cursor_ = step(cursor_, +1, kItems);
  } else if (cursor_ == kLock && (ev == btn::LEFT || ev == btn::RIGHT || ev == btn::B1)) {
    // Ligada de fora não desliga por aqui; ligada por este menu, sim.
    if (cfg.lockMenu && !lockByMenu_) return;
    cfg.lockMenu = !cfg.lockMenu;
    lockByMenu_ = cfg.lockMenu;
  } else if ((ev == btn::LEFT || ev == btn::RIGHT) && hasValue(cursor_)) {
    changeValue(cursor_, ev == btn::LEFT ? -1 : +1, cfg);
  } else if (ev == btn::B1) {
    switch (cursor_) {
      case kProfileList:
        screen_ = Screen::Profiles;
        profilesCursor_ = cfg.active;
        break;
      case kShortTest:
        screen_ = Screen::ShortTest;
        cmd = MenuCommand::ShortTest;
        break;
      case kAbout:
        screen_ = Screen::About;
        break;
      case kRemap:
        screen_ = Screen::Remap;
        remapCursor_ = 0;
        break;
      case kHistory:
        screen_ = Screen::History;
        break;
      case kTelemetry:
        screen_ = Screen::Telemetry;
        break;
      case kWifi:
        if (!cfg.lockMenu && !cfg.wifiDisabled) screen_ = Screen::ConfirmWeb;
        break;
      case kFactory:
        if (!cfg.lockMenu) screen_ = Screen::ConfirmFactory;
        break;
      case kExit:
        close(held, MenuCommand::Closed, cmd);
        break;
      default:
        changeValue(cursor_, +1, cfg);
        break;
    }
  } else if (ev == btn::B2) {
    close(held, MenuCommand::Closed, cmd);
  }
}

// Perfis ativados: ↑ ↓ escolhe, ← → ou B1 liga/desliga. O ativo não desliga.
void Menu::handleProfiles(uint32_t ev, Config& cfg) {
  if (ev == btn::UP) {
    profilesCursor_ = step(profilesCursor_, -1, kProfiles);
  } else if (ev == btn::DOWN) {
    profilesCursor_ = step(profilesCursor_, +1, kProfiles);
  } else if (ev == btn::LEFT || ev == btn::RIGHT || ev == btn::B1) {
    if (profilesCursor_ < kProfiles && profilesCursor_ != cfg.active)
      cfg.profiles[profilesCursor_].enabled = !cfg.profiles[profilesCursor_].enabled;
  } else if (ev == btn::B2) {
    screen_ = Screen::Main;
  }
}

void Menu::handleRemap(uint32_t ev, Config& cfg) {
  uint8_t& target = cfg.profile().remap[remapCursor_];
  if (ev == btn::UP) {
    remapCursor_ = step(remapCursor_, -1, kButtons);
  } else if (ev == btn::DOWN) {
    remapCursor_ = step(remapCursor_, +1, kButtons);
  } else if (ev == btn::LEFT || ev == btn::RIGHT) {
    target = stepTarget(target, ev == btn::LEFT ? -1 : +1);
  } else if (ev == btn::B1) {
    target = remapCursor_;  // volta ao próprio botão
  } else if (ev == btn::B2) {
    screen_ = Screen::Main;
  } else {
    // Qualquer outro botão leva o cursor até ele.
    const int bit = __builtin_ctz(ev);
    if (bit < kButtons) remapCursor_ = static_cast<uint8_t>(bit);
  }
}

void Menu::render(const Config& cfg, const MenuInfo& info, MenuView& v) const {
  memset(&v, 0, sizeof(v));
  v.highlight = -1;
  char val[16];

  switch (screen_) {
    case Screen::Main: {
      const uint8_t warn = conformityFlags(cfg.profile());
      if (cfg.mode != openMode_ || cfg.xinputSubtype != openSubtype_ ||
          cfg.xinputFull != openXinputFull_)
        setLine(v, 0, "MENU REINICIA AO SAIR");
      else if (warn)
        lineF(v, 0, "MENU ! %s", conformityShortText(warn));
      else
        setLine(v, 0, "MENU");
      const uint8_t first = windowStart(cursor_, kItems, kItemRows);
      for (uint8_t r = 0; r < kItemRows; ++r) {
        const uint8_t item = first + r;
        if (hasValue(item))
          labelValue(v, r + 1, kLabels[item], valueText(item, cfg, val, sizeof(val)));
        else if (item == kWifi && (cfg.lockMenu || cfg.wifiDisabled))
          labelValue(v, r + 1, kLabels[item], cfg.lockMenu ? "TRAVA" : "SEM RADIO");
        else if (item == kFactory && cfg.lockMenu)
          labelValue(v, r + 1, kLabels[item], "TRAVA");
        else if (item == kExit)
          setLine(v, r + 1, kLabels[item]);
        else
          lineF(v, r + 1, "%-20s>", kLabels[item]);
        if (item == cursor_) v.highlight = static_cast<int8_t>(r + 1);
      }
      break;
    }
    case Screen::Profiles: {
      setLine(v, 0, "PERFIS ATIVADOS");
      for (uint8_t i = 0; i < kProfiles; ++i) {  // linhas 1..4
        char name[kProfileNameSize];
        upperName(cfg.profiles[i], name);
        char left[kMenuCols + 1];
        (void)snprintf(left, sizeof(left), "P%u %s", i + 1u, name);
        labelValue(v, i + 1, left,
                   i == cfg.active ? "ATIVO" : yesNo(cfg.profiles[i].enabled));
        if (i == profilesCursor_) v.highlight = static_cast<int8_t>(i + 1);
      }
      setLine(v, kMenuLines - 1, "B1 LIGA/DESL B2 VOLTA");
      break;
    }
    case Screen::ShortTest: {
      setLine(v, 0, "AUTOTESTE  B1 REPETE");
      const ShortTestResult* r = info.shortTest;
      if (info.shortTestPending || r == nullptr || r->state == ShortTestState::Running ||
          r->state == ShortTestState::NeverRun) {
        setLine(v, 2, "SOLTE OS BOTOES...");
        break;
      }
      switch (r->state) {
        case ShortTestState::Ok:
          setLine(v, 2, "SEM CURTOS");
          break;
        case ShortTestState::Shorted:
          lineF(v, 2, "CURTO %s-%s", buttonName(r->firstA), buttonName(r->firstB));
          lineF(v, 3, "%u PAR(ES)", static_cast<unsigned>(r->pairs));
          break;
        case ShortTestState::Untestable:
          setLine(v, 2, "TUDO APERTADO:");
          setLine(v, 3, "SOLTE E REPITA");
          break;
        case ShortTestState::Refused:
          setLine(v, 2, "RECUSADO (TRAVA)");
          break;
        default:
          break;
      }
      if (r->untested)
        lineF(v, 4, "NAO TESTADOS %d", __builtin_popcount(r->untested));
      break;
    }
    case Screen::About: {
      lineF(v, 0, "SOBRE  V%s", info.version ? info.version : "");
      char up[kMenuCols + 1];
      upperCopy(info.build ? info.build : "", kMenuCols, up);
      lineF(v, 1, "B %s", up);
      upperCopy(info.elf ? info.elf : "", kMenuCols, up);
      lineF(v, 2, "ELF %s", up);
      char name[kProfileNameSize];
      upperName(cfg.profile(), name);
      lineF(v, 3, "P%u %s", cfg.active + 1u, name);
      char usb[kUsbNameSize];
      upperCopy(cfg.usbName, sizeof(cfg.usbName), usb);
      lineF(v, 4, "USB %s", usb[0] ? usb : "(NOME PADRAO)");
      setLine(v, 5, "B2 VOLTA");
      break;
    }
    case Screen::Remap: {
      lineF(v, 0, "REMAP P%u  B1=PADRAO", cfg.active + 1u);
      const uint8_t first = windowStart(remapCursor_, kButtons, kItemRows);
      for (uint8_t r = 0; r < kItemRows; ++r) {
        const uint8_t b = first + r;
        lineF(v, r + 1, "%-6s -> %s", buttonName(b), buttonName(cfg.profile().remap[b]));
        if (b == remapCursor_) v.highlight = static_cast<int8_t>(r + 1);
      }
      break;
    }
    case Screen::History: {
      setLine(v, 0, "HISTORICO  B1 LIMPA");
      if (info.history == nullptr || info.history->size() == 0) {
        setLine(v, 2, "(VAZIO)");
        break;
      }
      char line[kMenuCols + 1];
      formatHistoryLine(*info.history, line, sizeof(line));
      setLine(v, 1, line);
      for (uint8_t r = 0; r < kMenuLines - 2 && r < info.history->size(); ++r) {
        const HistoryEntry& e = info.history->at(r);
        char tok[40];
        formatHistoryEntry(e, tok, sizeof(tok));
        lineF(v, r + 2, "%-13s%6luMS", tok, static_cast<unsigned long>(e.dtMs));
      }
      break;
    }
    case Screen::Telemetry: {
      setLine(v, 0, "TELEMETRIA  B1 ZERA");
      lineF(v, 1, "V%s %lu LEIT/S", info.version, static_cast<unsigned long>(info.loopsPerSecond));
      lineF(v, 2, "P99 %luUS MAX %luUS", static_cast<unsigned long>(info.loopP99Us),
            static_cast<unsigned long>(info.maxGapUs));
      const uint8_t b = telemetryCursor_;
      if (info.gpio && info.gpio[b] >= 0)
        lineF(v, 3, "< %-5s GPIO %-2d    >", buttonName(b), info.gpio[b]);
      else
        lineF(v, 3, "< %-5s SEM PINO   >", buttonName(b));
      lineF(v, 4, "APERTOS %lu",
            static_cast<unsigned long>(info.presses ? info.presses[b] : 0));
      lineF(v, 5, "REPIQUES %lu",
            static_cast<unsigned long>(info.bounces ? info.bounces[b] : 0));
      break;
    }
    case Screen::ConfirmWeb:
      setLine(v, 0, "MODO WIFI?");
      setLine(v, 1, "REINICIA NO MODO DE");
      setLine(v, 2, "CONFIGURACAO PELO");
      setLine(v, 3, "WIFI (SEM JOGO)");
      setLine(v, 5, "B1 CONFIRMA  B2 VOLTA");
      break;
    case Screen::ConfirmFactory:
      setLine(v, 0, "PADRAO DE FABRICA?");
      setLine(v, 1, "APAGA PERFIS, REMAP");
      setLine(v, 2, "E A SENHA DO WIFI");
      setLine(v, 5, "B1 CONFIRMA  B2 VOLTA");
      break;
  }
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
    {btn::A1, sbtn::HOME},     {btn::CAPTURE, sbtn::CAPTURE},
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

 uint8_t xinputSubtypeByte(uint8_t subtype) { return subtype == 1 ? 0x03 : 0x01; }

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

 uint8_t xinputPlayerFromLed(const uint8_t* buf, size_t len) {
  if (buf == nullptr || len < 3 || buf[0] != 0x01 || buf[1] != 0x03) return 0;
  const uint8_t p = buf[2];
  if (p >= 0x02 && p <= 0x05) return static_cast<uint8_t>(p - 0x01);
  if (p >= 0x06 && p <= 0x09) return static_cast<uint8_t>(p - 0x05);
  return 0;
}

// ------------------------------------------------------- minis retrô ----
namespace {

// Modos (valores de InputMode; consoles.h não inclui config.h).
constexpr uint8_t kModeAstro = 4, kModeEgret = 5, kModeNeoGeo = 6, kModeMdMini = 7,
                  kModePcEngine = 8, kModePsClassic = 9;

constexpr Map16 kAstroMap[] = {
    {btn::B1, 0x0040}, {btn::B2, 0x0020}, {btn::B3, 0x0080}, {btn::B4, 0x0010},
    {btn::R1, 0x0100}, {btn::R2, 0x0200}, {btn::S1, 0x1000}, {btn::S2, 0x2000},
};
constexpr Map16 kEgretMap[] = {
    {btn::B1, 1u << 4}, {btn::B2, 1u << 2}, {btn::B3, 1u << 8}, {btn::B4, 1u << 3},
    {btn::R1, 1u << 0}, {btn::R2, 1u << 1}, {btn::S1, 1u << 7}, {btn::S2, 1u << 6},
    {btn::A1, 1u << 9},
};
constexpr Map16 kNeoGeoMap[] = {
    {btn::B3, 1u << 0}, {btn::B1, 1u << 1}, {btn::B4, 1u << 3},  {btn::B2, 1u << 4},
    {btn::S1, 1u << 10}, {btn::S2, 1u << 11}, {btn::A1, 1u << 9}, {btn::L1, 1u << 6},
    {btn::L2, 1u << 7}, {btn::R1, 1u << 2}, {btn::R2, 1u << 5},
};
constexpr Map16 kMdMiniMap[] = {
    {btn::B1, 0x0040}, {btn::B2, 0x0020}, {btn::B3, 0x0080}, {btn::B4, 0x0010},
    {btn::R1, 0x0100}, {btn::R2, 0x0200}, {btn::S2, 0x2000}, {btn::S1, 0x1000},
};
constexpr Map16 kPcEngineMap[] = {
    {btn::B1, 1u << 1}, {btn::B2, 1u << 2}, {btn::S1, 1u << 8}, {btn::S2, 1u << 9},
};
constexpr Map16 kPsClassicMap[] = {
    {btn::S2, 1u << 8}, {btn::S1, 1u << 9}, {btn::B1, 1u << 2}, {btn::B2, 1u << 1},
    {btn::B3, 1u << 3}, {btn::B4, 1u << 0}, {btn::L1, 1u << 6}, {btn::R1, 1u << 7},
    {btn::L2, 1u << 4}, {btn::R2, 1u << 5},
};

// Índice 0..7 (cima, cima-dir., dir., baixo-dir., baixo, baixo-esq., esq.,
// cima-esq.) da combinação EXATA de direções, ou 8 (centro / outra).
// É o switch(dpad) dos drivers do GP2040-CE.
 uint8_t dir8(uint32_t cleaned) {
  switch (cleaned & btn::DIRECTIONS) {
    case btn::UP: return 0;
    case btn::UP | btn::RIGHT: return 1;
    case btn::RIGHT: return 2;
    case btn::DOWN | btn::RIGHT: return 3;
    case btn::DOWN: return 4;
    case btn::DOWN | btn::LEFT: return 5;
    case btn::LEFT: return 6;
    case btn::UP | btn::LEFT: return 7;
    default: return 8;
  }
}

// Eixos 0x00/0x7F/0xFF do Astro e do Egret a partir de dir8.
 void stickAxes(uint8_t d, uint8_t& x, uint8_t& y) {
  constexpr uint8_t kMin = 0x00, kMid = 0x7F, kMax = 0xFF;
  static constexpr uint8_t kX[9] = {kMid, kMax, kMax, kMax, kMid, kMin, kMin, kMin, kMid};
  static constexpr uint8_t kY[9] = {kMin, kMin, kMid, kMax, kMax, kMax, kMid, kMin, kMid};
  x = kX[d];
  y = kY[d];
}

 void put16(uint8_t* p, uint16_t v) {
  p[0] = static_cast<uint8_t>(v & 0xFF);
  p[1] = static_cast<uint8_t>(v >> 8);
}

}  // namespace

 uint8_t retroReportSize(uint8_t inputMode) {
  switch (inputMode) {
    case kModeAstro: return kAstroReportSize;
    case kModeEgret: return kEgretReportSize;
    case kModeNeoGeo: return kNeoGeoReportSize;
    case kModeMdMini: return kMdMiniReportSize;
    case kModePcEngine: return kPcEngineReportSize;
    case kModePsClassic: return kPsClassicReportSize;
    default: return 0;
  }
}

 uint8_t buildRetroReport(uint8_t inputMode, uint32_t cleaned, uint8_t* out) {
  const uint8_t n = retroReportSize(inputMode);
  if (n == 0 || out == nullptr) return 0;
  for (uint8_t i = 0; i < n; ++i) out[i] = 0;
  const uint8_t d = dir8(cleaned);
  switch (inputMode) {
    case kModeAstro:
    case kModeMdMini: {
      out[0] = 0x01;  // "id" do struct do GP2040-CE (vai junto nos dados)
      out[1] = 0x7F;
      out[2] = 0x7F;
      if (inputMode == kModeAstro) {
        stickAxes(d, out[3], out[4]);
        put16(out + 5, static_cast<uint16_t>(0x0F | mapButtons(cleaned, kAstroMap)));
      } else {
        // Eixos independentes, na ordem do GP2040-CE (→ e ↓ ganham).
        out[3] = 0x7F;
        out[4] = 0x7F;
        if (cleaned & btn::LEFT) out[3] = 0x00;
        if (cleaned & btn::RIGHT) out[3] = 0xFF;
        if (cleaned & btn::UP) out[4] = 0x00;
        if (cleaned & btn::DOWN) out[4] = 0xFF;
        put16(out + 5, static_cast<uint16_t>(0x0F | mapButtons(cleaned, kMdMiniMap)));
      }
      out[7] = 0;
      break;
    }
    case kModeEgret:
      put16(out, mapButtons(cleaned, kEgretMap));
      stickAxes(d, out[2], out[3]);
      break;
    case kModeNeoGeo:
    case kModePcEngine:
      put16(out, inputMode == kModeNeoGeo ? mapButtons(cleaned, kNeoGeoMap)
                                         : mapButtons(cleaned, kPcEngineMap));
      out[2] = d == 8 ? 0x0F : d;  // hat: 0 = cima, horário; 0x0F = centro
      for (uint8_t i = 3; i < 7; ++i) out[i] = 0x80;
      break;
    case kModePsClassic: {
      // D-pad em dois campos de 2 bits: x (bits 10..11) e y (12..13), com
      // 0 = esq./cima, 1 = centro, 2 = dir./baixo; centro = 0x1400.
      static constexpr uint16_t kDpad[9] = {0x0400, 0x0800, 0x1800, 0x2800, 0x2400,
                                           0x2000, 0x1000, 0x0000, 0x1400};
      put16(out, static_cast<uint16_t>(kDpad[d] | mapButtons(cleaned, kPsClassicMap)));
      break;
    }
    default:
      break;
  }
  return n;
}

// ==========================================================================
// lib/core/src/telemetry.cpp
// ==========================================================================
void Telemetry::update(uint32_t raw, uint32_t debounced, uint32_t nowUs) {
  if (!started_) {
    started_ = true;
    lastRaw_ = raw;
    lastDebounced_ = debounced;
    lastUs_ = windowStartUs_ = nowUs;
    return;
  }

  const uint32_t rawChanged = raw ^ lastRaw_;
  const uint32_t debChanged = debounced ^ lastDebounced_;
  const uint32_t pressed = debChanged & debounced;
  const uint32_t held = rawChanged & ~debChanged;  // o debounce segurou
  const uint32_t valid = (1u << kButtons) - 1;
  for (uint32_t m = (pressed | held) & valid; m != 0; m &= m - 1) {
    const int i = __builtin_ctz(m);
    if (pressed & (1u << i)) ++presses_[i];
    if (held & (1u << i)) ++bounces_[i];
  }
  lastRaw_ = raw;
  lastDebounced_ = debounced;

  const uint32_t gap = nowUs - lastUs_;
  if (gap > gapUs_) gapUs_ = gap;
  loopHist_.add(gap);
  lastUs_ = nowUs;
  ++loops_;
  if (nowUs - windowStartUs_ >= kWindowUs) {
    loopsPerSecond_ = static_cast<uint32_t>(
        static_cast<uint64_t>(loops_) * kWindowUs / (nowUs - windowStartUs_));
    maxGapUs_ = gapUs_;
    loops_ = gapUs_ = 0;
    windowStartUs_ = nowUs;
  }
}

void Telemetry::reset() {
  for (uint8_t i = 0; i < kButtons; ++i) presses_[i] = bounces_[i] = 0;
  loopHist_.reset();
}

// ==========================================================================
// lib/core/src/feature.cpp
// ==========================================================================
namespace feature {

namespace {

 void put16(uint8_t* p, uint32_t v) {
  if (v > 0xFFFF) v = 0xFFFF;
  p[0] = static_cast<uint8_t>(v & 0xFF);
  p[1] = static_cast<uint8_t>(v >> 8);
}

 void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}

 void put24(uint8_t* p, uint32_t v) {
  if (v > 0xFFFFFF) v = 0xFFFFFF;
  for (int i = 0; i < 3; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}

 void putHist(uint8_t* p, const HistSummary& h) {
  put16(p, h.p50);
  put16(p + 2, h.p99);
  put16(p + 4, h.max);
  put32(p + 6, h.count);
}

}  // namespace

 uint8_t reportSize(uint8_t id) {
  if (id == kIdInfo) return kInfoSize;
  if (id >= kIdProfile0 && id < kIdProfile0 + kProfiles) return kProfileSize;
  if (id == kIdCommand) return kCommandSize;
  if (id == kIdStats) return kStatsSize;
  if (id == kIdHistory) return kHistorySize;
  if (id == kIdDiag) return kDiagSize;
  if (id == kIdCoreDump) return kCoreDumpSize;
  return 0;
}

 size_t encodeInfo(const Config& c, uint8_t flags, Status st, uint8_t* out) {
  out[0] = kProtocol;
  out[1] = FW_VERSION_MAJOR;
  out[2] = FW_VERSION_MINOR;
  out[3] = FW_VERSION_PATCH;
  out[4] = static_cast<uint8_t>(c.mode);
  out[5] = c.lockMenu ? 1 : 0;
  out[6] = c.active;
  out[7] = kProfiles;
  out[8] = c.orientation;
  put16(out + 9, c.debounceUs);
  out[11] = c.debounceConfirm ? 1 : 0;
  out[12] = static_cast<uint8_t>(c.hidLayout);
  out[13] = c.oledContrast;
  out[14] = c.oledSleepMin;
  out[15] = static_cast<uint8_t>(c.oledLayout);
  out[16] = static_cast<uint8_t>(c.xinputSubtype);
  out[17] = flags;
  out[18] = static_cast<uint8_t>(st);
  out[19] = static_cast<uint8_t>((c.wifiDisabled ? kOptWifiDisabled : 0) |
                                 (c.xinputFull ? kOptXInputFull : 0));
  for (uint8_t i = 0; i < kProfiles; ++i) out[20 + i] = conformityFlags(c.profiles[i]);
  memcpy(out + 24, c.usbName, kUsbNameSize);
  return kInfoSize;
}

 Status decodeInfo(const uint8_t* in, size_t len, const Config& base, Config& next) {
  if (in == nullptr || len < kInfoSize) return Status::Invalid;
  if (in[0] != kProtocol) return Status::BadMagic;
  if (in[5] > 1 || in[11] > 1 || (in[19] & ~kOptAll)) return Status::Invalid;
  Config c = base;
  c.mode = static_cast<InputMode>(in[4]);
  c.lockMenu = in[5] == 1;
  c.active = in[6];
  c.orientation = in[8];
  c.debounceUs = static_cast<uint16_t>(in[9] | (in[10] << 8));
  c.debounceConfirm = in[11] == 1;
  c.hidLayout = static_cast<HidLayout>(in[12]);
  c.oledContrast = in[13];
  c.oledSleepMin = in[14];
  c.oledLayout = static_cast<OledLayout>(in[15]);
  c.xinputSubtype = static_cast<XInputSubtype>(in[16]);
  c.wifiDisabled = (in[19] & kOptWifiDisabled) != 0;
  c.xinputFull = (in[19] & kOptXInputFull) != 0;
  memcpy(c.usbName, in + 24, kUsbNameSize);
  if (!isValid(c)) return Status::Invalid;
  next = c;
  return Status::Accepted;
}

 size_t encodeCommand(Command cmd, uint8_t* out) {
  out[0] = kMagic0;
  out[1] = kMagic1;
  out[2] = kProtocol;
  out[3] = static_cast<uint8_t>(cmd);
  return kCommandSize;
}

 size_t encodeCommandReply(Status st, uint8_t* out) {
  out[0] = kMagic0;
  out[1] = kMagic1;
  out[2] = kProtocol;
  out[3] = static_cast<uint8_t>(st);
  return kCommandSize;
}

 Status parseCommand(const uint8_t* in, size_t len, Command& cmd) {
  cmd = Command::None;
  if (in == nullptr || len < kCommandSize || in[0] != kMagic0 || in[1] != kMagic1 ||
      in[2] != kProtocol)
    return Status::BadMagic;
  if (in[3] == 0 || in[3] > static_cast<uint8_t>(kLastCommand)) return Status::BadCommand;
  cmd = static_cast<Command>(in[3]);
  return Status::Accepted;
}

 bool commandBlockedByLock(Command cmd) {
  return cmd == Command::SaveReboot || cmd == Command::Factory || cmd == Command::Bootloader ||
         cmd == Command::PollingTestOn || cmd == Command::ShortTest || cmd == Command::ClearCrash;
}

 bool commandNeedsConfirm(Command cmd) {
  return cmd == Command::Factory || cmd == Command::Bootloader;
}

 size_t encodeStats(const Stats& s, uint8_t* out) {
  for (uint8_t i = 0; i < kStatsSize; ++i) out[i] = 0;
  out[0] = kProtocol;
  out[1] = s.flags;
  put32(out + 2, s.loopsPerSecond);
  putHist(out + 6, s.loop);
  putHist(out + 16, s.press);
  putHist(out + 26, s.release);
  put32(out + 36, s.minFreeHeap);
  uint8_t* stack = out + 40;
  for (uint8_t i = 0; i < 4; ++i, stack += 2) put16(stack, s.stackFree[i]);
  put32(out + 48, s.uptimeS);
  put16(out + 52, s.rejected);
  put16(out + 54, s.pollsPerSecond);
  put16(out + 56, s.pollIntervalP99Us);
  put16(out + 58, s.isrToTaskP50Us);
  put16(out + 60, s.isrToTaskP99Us);
  return kStatsSize;
}

 size_t encodeHistory(const History& h, uint8_t* out) {
  for (uint8_t i = 0; i < kHistorySize; ++i) out[i] = 0;
  out[0] = static_cast<uint8_t>(h.revision & 0xFF);
  out[1] = static_cast<uint8_t>(h.revision >> 8);
  const uint8_t n = h.count > kHistoryEntries ? kHistoryEntries : h.count;
  out[2] = n;
  uint8_t* e = out + 3;
  for (uint8_t i = 0; i < n; ++i, e += 6) {
    put24(e, h.mask[i]);
    put24(e + 3, h.dtUs[i]);
  }
  return kHistorySize;
}

 size_t encodeDiag(const Diag& d, uint8_t* out) {
  for (uint8_t i = 0; i < kDiagSize; ++i) out[i] = 0;
  out[0] = kProtocol;
  out[1] = d.flags;
  put32(out + 2, d.stuckMask);
  out[6] = static_cast<uint8_t>(d.stuckReason);
  out[7] = static_cast<uint8_t>(d.shortTest.state);
  put32(out + 8, d.shortTest.shorted);
  put32(out + 12, d.shortTest.untested);
  out[16] = d.shortTest.pairs;
  out[17] = d.shortTest.firstA;
  out[18] = d.shortTest.firstB;
  put32(out + 20, d.saveStallUs);
  put32(out + 24, d.gpioDivergences);
  memcpy(out + 28, d.elfSha, kElfShaSize);
  for (uint8_t i = 0; i < kBuildIdSize && d.buildId[i] != 0; ++i) out[36 + i] = static_cast<uint8_t>(d.buildId[i]);
  return kDiagSize;
}

 size_t encodeCoreDump(const CoreDump& c, uint8_t* out) {
  for (uint8_t i = 0; i < kCoreDumpSize; ++i) out[i] = 0;
  if (!c.present) return kCoreDumpSize;
  out[0] = 1;
  const uint8_t n = c.addrCount > kCoreDumpAddrs ? kCoreDumpAddrs : c.addrCount;
  out[1] = n;
  for (uint8_t i = 0; i < kCoreDumpTaskSize && c.task[i] != 0; ++i) out[2 + i] = static_cast<uint8_t>(c.task[i]);
  put32(out + 18, c.pc);
  uint8_t* a = out + 22;
  for (uint8_t i = 0; i < n; ++i, a += 4) put32(a, c.addrs[i]);
  return kCoreDumpSize;
}

uint16_t Endpoint::get(uint8_t id, uint8_t* buf, uint16_t len) const {
  if (buf == nullptr) return 0;
  // Sempre a configuração em uso (publicada pelo laço), nunca a em edição:
  // uma gravação interrompida (SET recusado, aba fechada) não pode aparecer
  // na página como se estivesse gravada.
  const Config& c = shared_;
  if (id == kIdInfo && len >= kInfoSize) {
    uint8_t flags = flags_;
    if (bypassActive(c)) flags |= kFlagBypass;
    return static_cast<uint16_t>(encodeInfo(c, flags, status_, buf));
  }
  if (id >= kIdProfile0 && id < kIdProfile0 + kProfiles && len >= kProfileSize) {
    encodeProfile(c.profiles[id - kIdProfile0], buf);
    return kProfileSize;
  }
  if (id == kIdCommand && len >= kCommandSize)
    return static_cast<uint16_t>(encodeCommandReply(status_, buf));
  if (id == kIdStats && len >= kStatsSize) return static_cast<uint16_t>(encodeStats(stats_, buf));
  if (id == kIdHistory && len >= kHistorySize)
    return static_cast<uint16_t>(encodeHistory(history_, buf));
  if (id == kIdDiag && len >= kDiagSize) return static_cast<uint16_t>(encodeDiag(diag_, buf));
  if (id == kIdCoreDump && len >= kCoreDumpSize)
    return static_cast<uint16_t>(encodeCoreDump(coreDump_, buf));
  if (id == kIdPs3 && len >= kPs3Size) {
    memcpy(buf, kPs3Magic, kPs3Size);
    return kPs3Size;
  }
  return 0;
}

void Endpoint::set(uint8_t id, const uint8_t* buf, uint16_t len) {
  if (buf == nullptr) return;
  if (id == kIdCommand) {
    Command cmd;
    const Status st = parseCommand(buf, len, cmd);
    if (st != Status::Accepted) {
      status_ = st;
      return;
    }
    if (shared_.lockMenu && commandBlockedByLock(cmd)) {
      status_ = Status::Locked;
      return;
    }
    pending_ = cmd;
    status_ = Status::Accepted;
    return;
  }
  const Config base = staging_ ? staged_ : shared_;
  Config next = base;
  Status st = Status::Invalid;
  if (id == kIdInfo) {
    st = decodeInfo(buf, len, base, next);
  } else if (id >= kIdProfile0 && id < kIdProfile0 + kProfiles) {
    // Só o perfil do protocolo 4 (38 bytes): os de 19 e 20 são de página velha.
    // isValid(next): o perfil ativo não pode ficar desativado.
    if (len >= kProfileSize && decodeProfile(buf, kProfileSize, next.profiles[id - kIdProfile0]) &&
        isValid(next))
      st = Status::Accepted;
  } else {
    return;  // estatísticas e IDs desconhecidos: só leitura
  }
  if (st == Status::Accepted && !configChangeAllowed(shared_, next)) st = Status::Locked;
  status_ = st;
  if (st != Status::Accepted) return;
  staged_ = next;
  staging_ = true;
}

Command Endpoint::take(Config& out) {
  const Command cmd = pending_;
  pending_ = Command::None;
  if (shared_.lockMenu && commandBlockedByLock(cmd)) {  // a trava ligou no meio
    status_ = Status::Locked;
    return Command::None;
  }
  switch (cmd) {
    case Command::Apply:
    case Command::SaveReboot: {
      const Config next = staging_ ? staged_ : shared_;
      staging_ = false;
      if (!configChangeAllowed(shared_, next)) {
        status_ = Status::Locked;
        return Command::None;
      }
      out = next;
      break;
    }
    case Command::Factory:
      staging_ = false;
      out = Config{};
      break;
    default:
      break;
  }
  return cmd;
}

}  // namespace feature

// ==========================================================================
// lib/core/src/web_api.cpp
// ==========================================================================
 bool isWebConfigCombo(uint32_t held, const Config& cfg) {
  return held == btn::S2 && !cfg.lockMenu && !cfg.wifiDisabled;
}

 bool isDefaultWifiPassword(const char* s) {
  return s != nullptr && strcmp(s, kDefaultWifiPassword) == 0;
}

void makeWifiPassword(char* out, uint32_t (*rnd)()) {
  // Sem 0/O/o, 1/l/I/i: dá para ler na tela pequena e digitar no celular.
  static constexpr char kAlphabet[] = "abcdefghjkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  constexpr uint32_t n = sizeof(kAlphabet) - 1;
  constexpr uint32_t limit = 0xFFFFFFFFu - (0xFFFFFFFFu % n);  // sem viés de módulo
  for (size_t i = 0; i < kRandomPasswordLen; ++i) {
    uint32_t r;
    int tries = 0;
    do {
      r = rnd();
    } while (r >= limit && ++tries < 16);
    out[i] = kAlphabet[r % n];
  }
  out[kRandomPasswordLen] = 0;
}

namespace {

 char lower(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; }

// `s` (até `len` letras) igual a `name`, sem diferenciar maiúsculas.
 bool sameName(const char* s, size_t len, const char* name) {
  if (name == nullptr || strlen(name) != len) return false;
  for (size_t i = 0; i < len; ++i)
    if (lower(s[i]) != lower(name[i])) return false;
  return true;
}

// host[:80] com host = IP ou o nome do portal.
 bool hostMatches(const char* s, size_t len, const char* portalHost) {
  if (s == nullptr || len == 0) return false;
  size_t hostLen = len;
  for (size_t i = 0; i < len; ++i) {
    if (s[i] == ':') {
      if (len - i != 3 || s[i + 1] != '8' || s[i + 2] != '0') return false;
      hostLen = i;
      break;
    }
  }
  if (hostLen == strlen(kWebIpText) && memcmp(s, kWebIpText, hostLen) == 0) return true;
  return portalHost != nullptr && portalHost[0] != 0 && sameName(s, hostLen, portalHost);
}

 bool pathIs(const char* path, const char* p) { return path != nullptr && strcmp(path, p) == 0; }

}  // namespace

 bool isAllowedHost(const char* host, const char* portalHost) {
  return host != nullptr && hostMatches(host, strlen(host), portalHost);
}

 bool isAllowedOrigin(const char* origin, const char* portalHost) {
  if (origin == nullptr || origin[0] == 0) return true;
  static constexpr char kScheme[] = "http://";
  constexpr size_t k = sizeof(kScheme) - 1;
  if (strncmp(origin, kScheme, k) != 0) return false;
  const char* h = origin + k;
  size_t len = strlen(h);
  if (len > 0 && h[len - 1] == '/') --len;  // alguns mandam a barra final
  return hostMatches(h, len, portalHost);
}

 WebVerdict webCheckRequest(bool isPost, const char* path, const char* host, const char* origin,
                           const char* portalHost, bool defaultPassword) {
  if (!isAllowedHost(host, portalHost)) return WebVerdict::BadHost;
  if (isPost && !isAllowedOrigin(origin, portalHost)) return WebVerdict::BadOrigin;
  if (defaultPassword) {
    if (isPost) {
      if (!pathIs(path, "/api/senha")) return WebVerdict::NeedNewPassword;
    } else if (pathIs(path, "/api/config") || pathIs(path, "/api/backup.json")) {
      return WebVerdict::NeedNewPassword;
    }
  }
  return WebVerdict::Allow;
}

 bool isValidWifiPassword(const char* s, size_t len) {
  if (s == nullptr || len < kWifiPasswordMin || len > kWifiPasswordMax) return false;
  for (size_t i = 0; i < len; ++i)
    if (s[i] < 0x20 || s[i] > 0x7E) return false;
  return true;
}

 size_t dnsAnswer(uint8_t* buf, size_t len, size_t cap, const uint8_t ip[4]) {
  constexpr size_t kHeader = 12;
  if (buf == nullptr || len < kHeader || cap < len) return 0;
  const bool isQuery = (buf[2] & 0x80) == 0;
  const uint8_t opcode = (buf[2] >> 3) & 0x0F;
  const unsigned questions = (buf[4] << 8) | buf[5];
  if (!isQuery || opcode != 0 || questions != 1) return 0;

  // Nome da pergunta: rótulos até o byte zero (sem compressão na pergunta).
  size_t p = kHeader;
  for (;;) {
    if (p >= len) return 0;
    const uint8_t l = buf[p];
    if (l == 0) {
      ++p;
      break;
    }
    if (l & 0xC0) return 0;
    p += 1u + l;
  }
  if (p + 4 > len) return 0;
  const bool typeA = buf[p] == 0 && buf[p + 1] == 1 && buf[p + 2] == 0 && buf[p + 3] == 1;
  const size_t end = p + 4;  // descarta registros extras (ex.: EDNS)
  const size_t total = end + (typeA ? 16u : 0u);
  if (total > cap) return 0;

  buf[2] = 0x84 | (buf[2] & 0x01);  // resposta, autoritativa, mantém RD
  buf[3] = 0x80;                    // RA, sem erro
  buf[6] = 0;
  buf[7] = typeA ? 1 : 0;           // respostas
  buf[8] = buf[9] = buf[10] = buf[11] = 0;
  if (typeA) {
    const uint8_t answer[16] = {0xC0, 0x0C,  // ponteiro para o nome da pergunta
                                0x00, 0x01, 0x00, 0x01,  // tipo A, classe IN
                                0x00, 0x00, 0x00, 0x3C,  // TTL 60 s
                                0x00, 0x04, ip[0], ip[1], ip[2], ip[3]};
    for (size_t i = 0; i < sizeof(answer); ++i) buf[end + i] = answer[i];
  }
  return total;
}

namespace {

// snprintf acumulado; marca estouro em `ok`.
struct JsonOut {
  char* out;
  size_t cap, n = 0;
  bool ok = true;

  JsonOut(char* o, size_t c) : out(o), cap(c) {}

  __attribute__((format(printf, 2, 3))) void add(const char* fmt, ...) {
    if (!ok) return;
    va_list ap;
    va_start(ap, fmt);
    const int w = vsnprintf(out + n, cap - n, fmt, ap);
    va_end(ap);
    if (w < 0 || static_cast<size_t>(w) >= cap - n) {
      ok = false;
      return;
    }
    n += static_cast<size_t>(w);
  }

  // Texto JSON com aspas; só escapa o que pode aparecer (aspas, barra e
  // controles), o resto passa como está (UTF-8).
  void str(const char* s) {
    add("\"");
    for (; ok && s && *s; ++s) {
      const unsigned char c = static_cast<unsigned char>(*s);
      if (c == '"' || c == '\\') add("\\%c", c);
      else if (c < 0x20) add("\\u%04x", c);
      else add("%c", c);
    }
    add("\"");
  }

  // Lista de kButtons números. Método (e não função solta): o pré-processador
  // da Arduino IDE não cria protótipos para ele antes de JsonOut existir.
  void array(const char* name, const uint32_t* v) {
    add(",\"%s\":[", name);
    for (uint8_t i = 0; i < kButtons; ++i) add(i ? ",%lu" : "%lu", static_cast<unsigned long>(v[i]));
    add("]");
  }

  void hist(const char* name, const HistSummary& h) {
    add(",\"%s\":{\"p50\":%lu,\"p99\":%lu,\"max\":%lu,\"n\":%lu}", name,
        static_cast<unsigned long>(h.p50), static_cast<unsigned long>(h.p99),
        static_cast<unsigned long>(h.max), static_cast<unsigned long>(h.count));
  }

  size_t done() { return ok ? n : 0; }
};

}  // namespace

 size_t formatStatusJson(char* out, size_t cap, const WebStatus& s) {
  if (out == nullptr || cap == 0) return 0;
  JsonOut j(out, cap);
  j.add("{\"modo\":%u,\"ativo\":%u,\"trava\":%s,\"socd\":%u", s.mode, s.active,
        s.lock ? "true" : "false", s.socd);
  j.add(",\"fisico\":%lu,\"logico\":%lu,\"saida\":%lu", static_cast<unsigned long>(s.physical),
        static_cast<unsigned long>(s.logical), static_cast<unsigned long>(s.output));
  j.add(",\"ligado_s\":%lu", static_cast<unsigned long>(s.uptimeS));
  if (s.tempDeciC == INT16_MIN) j.add(",\"temp_c\":null");
  else j.add(",\"temp_c\":%s%d.%d", s.tempDeciC < 0 ? "-" : "", (s.tempDeciC < 0 ? -s.tempDeciC : s.tempDeciC) / 10,
             (s.tempDeciC < 0 ? -s.tempDeciC : s.tempDeciC) % 10);
  j.add(",\"voltas_s\":%lu,\"maior_intervalo_us\":%lu,\"clientes\":%u",
        static_cast<unsigned long>(s.loopsPerSecond), static_cast<unsigned long>(s.maxGapUs), s.stations);
  j.array("apertos", s.presses);
  j.array("repiques", s.bounces);
  j.add(",\"bypass\":%s,\"modo_seguro\":%s,\"somente_leitura\":%s,\"medindo\":%s",
        s.bypass ? "true" : "false", s.safeMode ? "true" : "false", s.readOnly ? "true" : "false",
        s.measuring ? "true" : "false");
  j.add(",\"avisos\":[");
  bool first = true;
  for (uint8_t bit = 1; bit != 0 && bit <= conformity::kLast; bit <<= 1) {
    if (!(s.conformity & bit)) continue;
    if (!first) j.add(",");
    j.str(conformityCode(bit));
    first = false;
  }
  j.add("]");
  j.add(",\"motivo_reset\":");
  if (s.resetReason) j.str(s.resetReason);
  else j.add("null");
  j.hist("laco_us", s.loop);
  j.hist("latencia_aperto_us", s.latPress);
  j.hist("latencia_soltura_us", s.latRelease);
  j.add(",\"heap_min\":%lu,\"pilha_min\":[%u,%u,%u,%u],\"rejeitados\":%lu",
        static_cast<unsigned long>(s.minFreeHeap), s.stackFree[0], s.stackFree[1], s.stackFree[2],
        s.stackFree[3], static_cast<unsigned long>(s.rejected));
  j.add(",\"perfil_nome\":");
  if (s.profileName) j.str(s.profileName);
  else j.add("null");
  j.add(",\"jogo_alvo\":%u,\"trava_chave\":%s,\"teste_polling\":%s,\"config_restaurada\":%s",
        s.targetGame, s.lockSwitch ? "true" : "false", s.pollingTest ? "true" : "false",
        s.configRestored ? "true" : "false");
  j.add(",\"pollings_s\":%lu,\"polling_p99_us\":%lu", static_cast<unsigned long>(s.pollsPerSecond),
        static_cast<unsigned long>(s.pollIntervalP99Us));
  j.hist("isr_usbd_us", s.isrToTask);
  j.add(",\"gravacao_max_us\":%lu,\"gpio_divergencias\":%lu",
        static_cast<unsigned long>(s.saveStallUs), static_cast<unsigned long>(s.gpioDivergences));
  j.add(",\"entrada_presa\":{\"mascara\":%lu,\"motivo\":%u}",
        static_cast<unsigned long>(s.stuckMask), static_cast<unsigned>(s.stuckReason));
  j.add(",\"autoteste\":{\"estado\":%u,\"curtos\":%lu,\"nao_testados\":%lu,\"pares\":%u",
        static_cast<unsigned>(s.shortTest.state), static_cast<unsigned long>(s.shortTest.shorted),
        static_cast<unsigned long>(s.shortTest.untested), s.shortTest.pairs);
  if (s.shortTest.firstA != 0xFF) j.add(",\"primeiro_par\":[%u,%u]}", s.shortTest.firstA, s.shortTest.firstB);
  else j.add(",\"primeiro_par\":null}");
  j.add(",\"travamento\":");
  if (!s.coreDump) {
    j.add("null");
  } else {
    j.add("{\"tarefa\":");
    j.str(s.coreDumpTask ? s.coreDumpTask : "");
    j.add(",\"pc\":\"0x%08lx\",\"enderecos\":[", static_cast<unsigned long>(s.coreDumpPc));
    const uint8_t n = s.coreDumpAddrs ? (s.coreDumpAddrCount > 8 ? 8 : s.coreDumpAddrCount) : 0;
    for (uint8_t i = 0; i < n; ++i)
      j.add(i ? ",\"0x%08lx\"" : "\"0x%08lx\"", static_cast<unsigned long>(s.coreDumpAddrs[i]));
    j.add("]}");
  }
  j.add(",\"elf_sha256\":");
  if (s.elfSha) j.str(s.elfSha);
  else j.add("null");
  j.add(",\"build\":");
  if (s.buildId) j.str(s.buildId);
  else j.add("null");
  j.add("}");
  return j.done();
}

 size_t formatInfoJson(char* out, size_t cap, const char* version, const char* ssid,
                      const int8_t gpioByBit[kButtons]) {
  if (out == nullptr || cap == 0) return 0;
  JsonOut j(out, cap);
  j.add("{\"versao\":");
  j.str(version);
  j.add(",\"rede\":");
  j.str(ssid);
  j.add(",\"perfis\":%u,\"botoes\":%u,\"gpio\":[", kProfiles, kButtons);
  for (uint8_t i = 0; i < kButtons; ++i) j.add(i ? ",%d" : "%d", gpioByBit[i]);
  j.add("]}");
  return j.done();
}

 size_t formatBackupJson(char* out, size_t cap, const Config& c, const char* version) {
  if (out == nullptr || cap == 0) return 0;
  uint8_t blob[kConfigSize];
  encodeConfig(c, blob);
  JsonOut j(out, cap);
  j.add("{\"formato\":%u,\"versao\":", kFormatVersion);
  j.str(version);
  j.add(",\"blob\":\"");
  for (size_t i = 0; i < kConfigSize; ++i) j.add("%02x", blob[i]);
  j.add("\",\"config\":{\"modo\":%u,\"trava\":%s,\"ativo\":%u,\"orientacao\":%u",
        static_cast<unsigned>(c.mode), c.lockMenu ? "true" : "false", c.active, c.orientation);
  j.add(",\"debounce_us\":%u,\"debounce_confirma\":%s,\"layout_hid\":%u", c.debounceUs,
        c.debounceConfirm ? "true" : "false", static_cast<unsigned>(c.hidLayout));
  j.add(",\"oled_contraste\":%u,\"oled_apagar_min\":%u,\"oled_layout\":%u,\"xinput_subtipo\":%u",
        c.oledContrast, c.oledSleepMin, static_cast<unsigned>(c.oledLayout),
        static_cast<unsigned>(c.xinputSubtype));
  j.add(",\"nome_usb\":");
  j.str(c.usbName);
  j.add(",\"sem_radio\":%s,\"xinput_completo\":%s", c.wifiDisabled ? "true" : "false",
        c.xinputFull ? "true" : "false");
  j.add(",\"perfis\":[");
  for (uint8_t i = 0; i < kProfiles; ++i) {
    const Profile& p = c.profiles[i];
    j.add("%s{\"nome\":", i ? "," : "");
    j.str(p.name);
    j.add(",\"ativado\":%s,\"jogo_alvo\":%u,\"alternar\":%lu", p.enabled ? "true" : "false",
          static_cast<unsigned>(p.targetGame), static_cast<unsigned long>(p.toggleMask));
    j.add(",\"socd\":%u,\"dpad\":%u,\"quatro_direcoes\":%s,\"remap\":[",
          static_cast<unsigned>(p.socd), static_cast<unsigned>(p.dpad), p.fourWay ? "true" : "false");
    for (uint8_t b = 0; b < kButtons; ++b) j.add(b ? ",%u" : "%u", p.remap[b]);
    j.add("]}");
  }
  j.add("]}}");
  return j.done();
}

namespace {
 int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
}  // namespace

 size_t parseBackupBlob(const char* json, size_t len, uint8_t* blob, size_t cap) {
  if (json == nullptr || blob == nullptr) return 0;
  static constexpr char kKey[] = "\"blob\"";
  constexpr size_t k = sizeof(kKey) - 1;
  size_t i = 0;
  for (;; ++i) {
    if (i + k > len) return 0;
    if (memcmp(json + i, kKey, k) == 0) break;
  }
  i += k;
  while (i < len && (json[i] == ' ' || json[i] == '\t' || json[i] == '\n' || json[i] == '\r')) ++i;
  if (i >= len || json[i] != ':') return 0;
  ++i;
  while (i < len && (json[i] == ' ' || json[i] == '\t' || json[i] == '\n' || json[i] == '\r')) ++i;
  if (i >= len || json[i] != '"') return 0;
  ++i;
  size_t n = 0;
  while (i < len && json[i] != '"') {
    if (i + 1 >= len || n >= cap) return 0;
    const int hi = hexDigit(json[i]), lo = hexDigit(json[i + 1]);
    if (hi < 0 || lo < 0) return 0;
    blob[n++] = static_cast<uint8_t>(hi << 4 | lo);
    i += 2;
  }
  if (i >= len) return 0;  // sem as aspas de fechamento
  return n;
}

// ==========================================================================
// lib/core/src/boot_gate.cpp
// ==========================================================================
void BootComboGate::begin(uint32_t held, bool locked, uint32_t nowUs) {
  combo_ = held;
  locked_ = locked;
  releasing_ = false;
  startUs_ = nowUs;
  heldUs_ = 0;
  result_ = held ? BootGateResult::Waiting : BootGateResult::Ignore;
}

bool BootComboGate::holdReached(uint32_t nowUs) const {
  if (!locked_) return true;
  const uint32_t held = releasing_ ? heldUs_ : nowUs - startUs_;
  return held >= kLockedComboHoldUs;
}

BootGateResult BootComboGate::update(uint32_t held, uint32_t nowUs) {
  if (result_ != BootGateResult::Waiting) return result_;
  const uint32_t elapsed = nowUs - startUs_;
  if (held & ~combo_) {  // botão novo: cancela
    result_ = BootGateResult::Ignore;
    return result_;
  }
  if (!releasing_) {
    if (held == combo_) {
      heldUs_ = elapsed;
    } else {
      releasing_ = true;  // começou a soltar: o tempo segurado para aqui
      heldUs_ = elapsed;
    }
  }
  if (elapsed > kComboReleaseUs) {
    result_ = BootGateResult::Ignore;  // preso (ou segurou demais)
    return result_;
  }
  if (held == 0) {
    result_ = (locked_ && heldUs_ < kLockedComboHoldUs) ? BootGateResult::Ignore
                                                         : BootGateResult::Apply;
  }
  return result_;
}

// ==========================================================================
// lib/core/src/config_backup.cpp
// ==========================================================================
namespace cfgbackup {

 uint32_t crc32(const uint8_t* data, size_t len, uint32_t crc) {
  crc = ~crc;
  for (size_t i = 0; i < len; ++i) {
    crc ^= data[i];
    for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

namespace {
 void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}
 uint32_t get32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 |
         static_cast<uint32_t>(p[2]) << 16 | static_cast<uint32_t>(p[3]) << 24;
}
 uint32_t slotCrc(const uint8_t* slot, const uint8_t* payload, size_t len) {
  return crc32(payload, len, crc32(slot + 4, 6));
}
}  // namespace

 size_t encodeSlot(const uint8_t* payload, size_t len, uint32_t seq, uint8_t* out, size_t cap) {
  if (out == nullptr || (payload == nullptr && len != 0) || len > kMaxPayload ||
      cap < kHeaderSize + len)
    return 0;
  memcpy(out, kMagic, 4);
  put32(out + 4, seq);
  out[8] = static_cast<uint8_t>(len & 0xFF);
  out[9] = static_cast<uint8_t>(len >> 8);
  if (len) memmove(out + kHeaderSize, payload, len);
  put32(out + 10, slotCrc(out, out + kHeaderSize, len));
  return kHeaderSize + len;
}

 SlotInfo decodeSlot(const uint8_t* slot, size_t avail) {
  SlotInfo s;
  if (slot == nullptr || avail < kHeaderSize || memcmp(slot, kMagic, 4) != 0) return s;
  const uint16_t len = static_cast<uint16_t>(slot[8] | (slot[9] << 8));
  if (len > kMaxPayload || kHeaderSize + len > avail) return s;
  if (get32(slot + 10) != slotCrc(slot, slot + kHeaderSize, len)) return s;
  s.valid = true;
  s.seq = get32(slot + 4);
  s.len = len;
  s.payload = slot + kHeaderSize;
  return s;
}

 int newestSlot(const SlotInfo& a, const SlotInfo& b) {
  if (a.valid && b.valid) return static_cast<int32_t>(b.seq - a.seq) > 0 ? 1 : 0;
  if (a.valid) return 0;
  if (b.valid) return 1;
  return -1;
}

 WritePlan planWrite(const SlotInfo& a, const SlotInfo& b) {
  const int n = newestSlot(a, b);
  if (n < 0) return {0, 1};
  const SlotInfo& newest = n == 0 ? a : b;
  return {static_cast<uint8_t>(n == 0 ? 1 : 0), newest.seq + 1};
}

 bool needsWrite(const SlotInfo& a, const SlotInfo& b, const uint8_t* payload, size_t len) {
  const int n = newestSlot(a, b);
  if (n < 0) return true;
  const SlotInfo& newest = n == 0 ? a : b;
  return newest.len != len || (len && memcmp(newest.payload, payload, len) != 0);
}

 int restore(const SlotInfo& a, const SlotInfo& b, Config& out) {
  const int n = newestSlot(a, b);
  if (n < 0) return -1;
  const int idx[2] = {n, 1 - n};
  for (int k = 0; k < 2; ++k) {
    const SlotInfo& s = idx[k] == 0 ? a : b;
    if (!s.valid) continue;
    Config c;
    if (decodeConfig(s.payload, s.len, c)) {
      out = c;
      return idx[k];
    }
  }
  return -1;
}

}  // namespace cfgbackup

// ==========================================================================
// lib/core/src/input_log.cpp
// ==========================================================================
void InputLog::update(uint32_t mask, uint32_t nowUs) {
  if (!started_) {
    started_ = true;
    lastUs_ = nowUs;
    prev_ = 0;
  }
  if (mask == prev_) return;
  prev_ = mask;
  mask_[head_] = mask;
  dt_[head_] = nowUs - lastUs_;
  lastUs_ = nowUs;
  head_ = static_cast<uint8_t>((head_ + 1) % kSize);
  if (count_ < kSize) ++count_;
  ++revision_;
}

void InputLog::clear() {
  head_ = count_ = 0;
  started_ = false;
  prev_ = 0;
  ++revision_;  // a página percebe que mudou
}

uint32_t InputLog::maskAt(uint8_t i) const {
  if (i >= count_) return 0;
  return mask_[(head_ + kSize - 1 - i) % kSize];
}

uint32_t InputLog::dtAt(uint8_t i) const {
  if (i >= count_) return 0;
  return dt_[(head_ + kSize - 1 - i) % kSize];
}

void InputLog::fill(feature::History& h) const {
  h.revision = revision_;
  h.count = count_;
  for (uint8_t i = 0; i < kSize; ++i) {
    h.mask[i] = maskAt(i);
    h.dtUs[i] = dtAt(i);
  }
}

// ==========================================================================
// lib/core/src/short_test.cpp
// ==========================================================================
 ShortTestResult interpretShortTest(const uint32_t fell[kShortTestPins], uint32_t tested,
                                   uint32_t baselineLow) {
  ShortTestResult r;
  const uint32_t valid = (1u << kShortTestPins) - 1;
  tested &= valid;
  baselineLow &= valid;
  r.untested = tested & baselineLow;
  const uint32_t drive = tested & ~baselineLow;
  if (fell == nullptr || drive == 0) {
    r.state = ShortTestState::Untestable;
    return r;
  }
  uint32_t pair[kShortTestPins] = {};  // pair[a] bit b: curto a-b com a < b
  for (uint32_t m = drive; m != 0; m &= m - 1) {
    const int i = __builtin_ctz(m);
    const uint32_t f = fell[i] & valid & ~baselineLow & ~(1u << i);
    for (uint32_t n = f; n != 0; n &= n - 1) {
      const int j = __builtin_ctz(n);
      const int a = i < j ? i : j, b = i < j ? j : i;
      pair[a] |= 1u << b;
    }
  }
  for (uint8_t a = 0; a < kShortTestPins; ++a) {
    if (!pair[a]) continue;
    r.pairs = static_cast<uint8_t>(r.pairs + __builtin_popcount(pair[a]));
    r.shorted |= pair[a] | (1u << a);
    if (r.firstA == 0xFF) {
      r.firstA = a;
      r.firstB = static_cast<uint8_t>(__builtin_ctz(pair[a]));
    }
  }
  r.state = r.pairs ? ShortTestState::Shorted : ShortTestState::Ok;
  return r;
}

// ==========================================================================
// lib/core/src/status_blink.cpp
// ==========================================================================
namespace {
constexpr uint32_t kPeriod = kBlinkOnMs + kBlinkOffMs;

 uint32_t groupMs(uint8_t n) { return n ? n * kPeriod - kBlinkOffMs : 0; }

// Dentro de um grupo de n piscadas: aceso?
 bool onInGroup(uint8_t n, uint32_t t) {
  if (t >= groupMs(n)) return false;
  return (t % kPeriod) < kBlinkOnMs;
}
}  // namespace

 uint8_t socdBlinkCount(SocdMode socd) {
  switch (socd) {
    case SocdMode::Neutral: return 1;
    case SocdMode::UpPriority: return 2;
    case SocdMode::LastWin: return 3;
    case SocdMode::FirstWin: return 4;
    case SocdMode::Bypass: return 3;
  }
  return 1;
}

 BlinkPlan statusPlan(SocdMode socd, uint8_t profile) {
  BlinkPlan p;
  p.first = socdBlinkCount(socd);
  p.firstColor = socd == SocdMode::Bypass ? BlinkColor::Magenta : BlinkColor::Mode;
  p.second = static_cast<uint8_t>((profile % 4) + 1);
  return p;
}

 BlinkPlan countPlan(uint8_t n) {
  BlinkPlan p;
  p.first = n;
  p.firstColor = BlinkColor::White;
  p.second = 0;
  return p;
}

 uint32_t planDurationMs(const BlinkPlan& p) {
  uint32_t d = groupMs(p.first);
  if (p.second) d += (p.first ? kBlinkPauseMs : 0) + groupMs(p.second);
  return d;
}

 BlinkColor colorAt(const BlinkPlan& p, uint32_t t) {
  const uint32_t g1 = groupMs(p.first);
  if (t < g1) return onInGroup(p.first, t) ? p.firstColor : BlinkColor::Off;
  if (!p.second) return BlinkColor::Off;
  const uint32_t start2 = g1 + (p.first ? kBlinkPauseMs : 0);
  if (t < start2) return BlinkColor::Off;
  return onInGroup(p.second, t - start2) ? BlinkColor::White : BlinkColor::Off;
}

// ==========================================================================
// lib/core/src/stuck_input.cpp
// ==========================================================================
void StuckInputDetector::begin(uint32_t bootHeld, uint32_t comboMask, uint32_t nowMs) {
  const uint32_t valid = (1u << kBits) - 1;
  prev_ = bootHeld & valid;
  sinceBoot_ = bootHeld & ~comboMask & valid;
  bootStuck_ = idleStuck_ = 0;
  startMs_ = lastCheckMs_ = nowMs;
  for (auto& t : lastChangeMs_) t = nowMs;
  started_ = true;
}

void StuckInputDetector::update(uint32_t held, uint32_t nowMs) {
  if (!started_) begin(held, 0, nowMs);
  const uint32_t valid = (1u << kBits) - 1;
  held &= valid;
  const uint32_t changed = held ^ prev_;
  if (changed) {
    for (uint32_t m = changed; m != 0; m &= m - 1) lastChangeMs_[__builtin_ctz(m)] = nowMs;
    idleStuck_ &= ~changed;
    prev_ = held;
  }
  sinceBoot_ &= held;  // soltou uma vez: deixa de ser "desde o boot"
  bootStuck_ &= sinceBoot_;
  if (nowMs - lastCheckMs_ < 250) return;
  lastCheckMs_ = nowMs;
  if (nowMs - startMs_ >= kStuckBootMs) bootStuck_ = sinceBoot_;
  for (uint32_t m = held & ~idleStuck_; m != 0; m &= m - 1) {
    const int i = __builtin_ctz(m);
    if (nowMs - lastChangeMs_[i] >= kStuckIdleMs) idleStuck_ |= 1u << i;
  }
}

StuckReason StuckInputDetector::reason() const {
  if (bootStuck_) return StuckReason::SinceBoot;
  if (idleStuck_) return StuckReason::NoChange;
  return StuckReason::None;
}

bool IdleTicker::due(uint32_t nowMs, bool idle) {
  if (!idle) return false;
  if (started_ && nowMs - lastMs_ < periodMs_) return false;
  started_ = true;
  lastMs_ = nowMs;
  return true;
}

// ==========================================================================
// lib/core/src/usb_timing.cpp
// ==========================================================================
void UsbTiming::reset() {
  press_.reset();
  release_.reset();
  pollInterval_.reset();
  isrToTask_.reset();
  head_ = count_ = 0;
  armSeq_ = doneSeq_ = isrSeq_ = 0;
  lost_ = 0;
  havePrevDone_ = false;
  prevDoneUs_ = windowStartUs_ = windowCount_ = pollsPerSecond_ = 0;
}

void UsbTiming::onArmed(uint32_t scanUs, bool measured, bool isPress) {
  ++armSeq_;
  if (!measured) return;
  if (count_ == kPending) {  // fila cheia: descarta a mais velha
    head_ = static_cast<uint8_t>((head_ + 1) & (kPending - 1));
    --count_;
    ++lost_;
  }
  pending_[(head_ + count_) & (kPending - 1)] = {armSeq_, scanUs, isPress};
  ++count_;
}

void UsbTiming::onIsrComplete(uint32_t nowUs) {
  ++isrSeq_;
  isrUs_[isrSeq_ & (kIsrRing - 1)] = nowUs;
}

void UsbTiming::onComplete(uint32_t nowUs) {
  ++doneSeq_;

  // Polling: intervalo entre conclusões e conclusões por segundo.
  if (havePrevDone_) {
    pollInterval_.add(nowUs - prevDoneUs_);
  } else {
    windowStartUs_ = nowUs;
    windowCount_ = 0;
  }
  havePrevDone_ = true;
  prevDoneUs_ = nowUs;
  ++windowCount_;
  const uint32_t elapsed = nowUs - windowStartUs_;
  if (elapsed >= 1000000u) {
    pollsPerSecond_ = static_cast<uint32_t>(static_cast<uint64_t>(windowCount_ - 1) * 1000000u / elapsed);
    windowStartUs_ = nowUs;
    windowCount_ = 1;
  }

  // ISR -> tarefa: a marca da ISR de mesma ordem, se ainda estiver no anel.
  const uint32_t ahead = isrSeq_ - doneSeq_;  // ISRs já vistas além desta
  if (static_cast<int32_t>(ahead) >= 0 && ahead < kIsrRing)
    isrToTask_.add(nowUs - isrUs_[doneSeq_ & (kIsrRing - 1)]);

  // Varredura -> conclusão: só o envio de mesmo número.
  while (count_ > 0) {
    const Pending& p = pending_[head_];
    const int32_t d = static_cast<int32_t>(p.seq - doneSeq_);
    if (d > 0) break;  // ainda não chegou a vez dele
    head_ = static_cast<uint8_t>((head_ + 1) & (kPending - 1));
    --count_;
    if (d < 0) {  // conclusão dele se perdeu (reset do barramento...)
      ++lost_;
      continue;
    }
    (p.isPress ? press_ : release_).add(nowUs - p.scanUs);
    break;
  }
}

// ==========================================================================
// src/usb_saida.cpp
// ==========================================================================
// Só TinyUSB direto (a que vem no núcleo Arduino-ESP32): nada das classes
// USBHID/USBHIDGamepad. O XInput (e a 2ª interface do NEOGEO mini) é um
// driver de classe próprio, registrado por usbd_app_driver_get_cb (símbolo
// fraco da TinyUSB), como no GP2040-CE. Os tud_*_cb que o núcleo já define
// com símbolo forte (montagem, suspensão) NÃO são redefinidos aqui: as
// transições são lidas com tud_mounted() e tud_suspended() a cada envio.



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

// --------------------------------------------------- textos (strings) ----
// Espelho da tabela de textos do núcleo: só usado pela tud_descriptor_string_cb
// própria do XInput composto (o núcleo não responde a string 0xEE).
constexpr uint8_t kUsbStrMax = 12;
const char* gUsbStr[kUsbStrMax] = {};

 uint8_t usbAddString(const char* s) {
  const uint8_t i = tinyusb_add_string_descriptor(s);
  if (i < kUsbStrMax) gUsbStr[i] = s;
  return i;
}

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
// Varredura -> conclusão da transferência IN, casada por número de sequência
// (UsbTiming, R2-P1.1): todo relatório aceito ganha um número (onArmed) e
// toda conclusão também (onComplete, na tarefa usbd).
// Fim na interrupção (R2-P2.2): tud_event_hook_cb roda dentro da ISR, mas só
// recebe o tipo do evento, sem o endpoint. No modo HID os únicos eventos de
// fim de transferência são do EP0 (controle, sempre depois de um SETUP) e
// do EP IN do gamepad. A amostra "ISR -> usbd" só entra quando, desde a
// conclusão anterior, houve exatamente um fim de transferência e nenhum
// SETUP: aí ele é o do gamepad. As outras janelas são descartadas.
portMUX_TYPE gLatMux = portMUX_INITIALIZER_UNLOCKED;
UsbTiming gTiming;
Log2Histogram gIsrToTask;
volatile bool gMeasuring = false;
volatile bool gPollingTest = false;
bool gPollPhase = false;
bool gTimingResetPending = false;
uint32_t gHookXfers = 0, gHookSetups = 0, gHookLastXferUs = 0;  // ISR
uint32_t gSeenXfers = 0, gSeenSetups = 0;                       // tarefa usbd
bool gHostReadLevel = false;

 void timingResetLocked() {
  gTiming.reset();
  gIsrToTask.reset();
  gSeenXfers = gHookXfers;
  gSeenSetups = gHookSetups;
  gTimingResetPending = false;
}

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
  if (eventid == DCD_EVENT_XFER_COMPLETE) {
    const uint32_t now = static_cast<uint32_t>(esp_timer_get_time());
    portENTER_CRITICAL_SAFE(&gLatMux);
    gHookLastXferUs = now;
    ++gHookXfers;
    portEXIT_CRITICAL_SAFE(&gLatMux);
    if (pins::kHostReadPin >= 0) {
      gHostReadLevel = !gHostReadLevel;
      const uint32_t bit = 1u << ((pins::kHostReadPin - 32) & 31);
      REG_WRITE(gHostReadLevel ? GPIO_OUT1_W1TS_REG : GPIO_OUT1_W1TC_REG, bit);
    }
  } else if (eventid == DCD_EVENT_SETUP_RECEIVED) {
    portENTER_CRITICAL_SAFE(&gLatMux);
    ++gHookSetups;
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
}

// O núcleo só define esta callback na biblioteca USBHID, que não é usada.
 void tud_hid_report_complete_cb(uint8_t, uint8_t const*, uint16_t) {
  if (gMode != InputMode::Hid) return;
  const uint32_t now = static_cast<uint32_t>(esp_timer_get_time());
  portENTER_CRITICAL(&gLatMux);
  gTiming.onComplete(now);
  const bool isrValid = gHookXfers - gSeenXfers == 1 && gHookSetups == gSeenSetups;
  if (isrValid && gMeasuring) gIsrToTask.add(now - gHookLastXferUs);
  gSeenXfers = gHookXfers;
  gSeenSetups = gHookSetups;
  portEXIT_CRITICAL(&gLatMux);
}

#if defined(LV_XINPUT_COMPOSITO)
// Texto dos descritores (substitui a do núcleo, que é fraca): a mesma
// tabela, mais a string 0xEE do MS OS 1.0 no XInput composto.
 uint16_t const* tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
  (void)langid;
  static uint16_t out[64];
  if (index == 0xEE && gMode == InputMode::XInputComposite) return kMsOsString;
  if (index == 0) {
    out[0] = (TUSB_DESC_STRING << 8) | 4;
    out[1] = 0x0409;
    return out;
  }
  if (index >= kUsbStrMax || gUsbStr[index] == nullptr) return nullptr;
  const char* s = gUsbStr[index];
  uint8_t n = 0;
  for (; s[n] && n < 63; ++n) out[1 + n] = static_cast<uint8_t>(s[n]);
  out[0] = static_cast<uint16_t>((TUSB_DESC_STRING << 8) | (2 * n + 2));
  return out;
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
  gXSubtype = xinputSubtypeByte(static_cast<uint8_t>(c.xinputSubtype));
  static tinyusb_device_config_t cfg = {};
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
  gUsbStr[1] = cfg.manufacturer_name;
  gUsbStr[2] = cfg.product_name;
  gUsbStr[3] = cfg.serial_number;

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
        return false;
      }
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
      gTiming.onArmed(scanUs, measure, isPress);
      portEXIT_CRITICAL(&gLatMux);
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

feature::Command usbTakeCommand(Config& out) {
  portENTER_CRITICAL(&gCfgMux);
  const feature::Command c = gEp.take(out);
  portEXIT_CRITICAL(&gCfgMux);
  return c;
}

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
  out.isrToTask = gIsrToTask.summary();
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

// ==========================================================================
// src/leds.cpp
// ==========================================================================
namespace {

struct Rgb {
  uint8_t r, g, b;
  bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }

  // Métodos estáticos (e não funções soltas): o pré-processador da Arduino
  // IDE não cria protótipos para eles antes de Rgb existir.
  static Rgb forMode(InputMode m);
  static Rgb forStatus(const LedState& s, uint32_t nowUs, BlinkColor& planColor);
};

// Brilho baixo: o LED da DevKit fica dentro do case e não precisa ofuscar.
constexpr uint8_t kLedLevel = 24;
constexpr uint8_t kLedRetroLevel = 6;  // branco fraco dos minis retrô
constexpr Rgb kLedOff = {0, 0, 0};
constexpr Rgb kLedWhite = {kLedLevel, kLedLevel, kLedLevel};
constexpr Rgb kLedBlue = {0, 0, kLedLevel};
constexpr Rgb kLedRed = {kLedLevel, 0, 0};
constexpr Rgb kLedMagenta = {kLedLevel, 0, kLedLevel};

Rgb Rgb::forMode(InputMode m) {
  switch (m) {
    case InputMode::Hid:
      return kLedBlue;
    case InputMode::XInput:
    case InputMode::XInputComposite:
      return {0, kLedLevel, kLedLevel};  // ciano
    case InputMode::Switch:
      return {kLedLevel, kLedLevel, 0};  // amarelo
    case InputMode::Keyboard:
      return kLedMagenta;
    case InputMode::AstroCityMini:
    case InputMode::EgretII:
    case InputMode::NeoGeoMini:
    case InputMode::MegaDriveMini:
    case InputMode::PCEngineMini:
    case InputMode::PSClassic:
      return {kLedRetroLevel, kLedRetroLevel, kLedRetroLevel};
  }
  return kLedOff;
}

// Sequência de piscadas em andamento (status_blink.h).
BlinkPlan gLedPlan;
bool gLedPlanOn = false;
uint32_t gLedPlanStartUs = 0;

// Fase de uma piscada periódica: true na parte acesa.
 bool ledBlinkOn(uint32_t nowUs, uint32_t periodUs, uint32_t onUs) { return nowUs % periodUs < onUs; }

Rgb Rgb::forStatus(const LedState& s, uint32_t nowUs, BlinkColor& planColor) {
  planColor = BlinkColor::Off;
  if (s.safeMode) return ledBlinkOn(nowUs, 1000000, 500000) ? kLedRed : kLedBlue;  // alterna a cada 0,5 s
  if (s.confirming) return ledBlinkOn(nowUs, 200000, 100000) ? kLedWhite : kLedOff;  // 5 Hz
  if (s.webMode) return ledBlinkOn(nowUs, 1000000, 500000) ? kLedWhite : kLedOff;     // 1 Hz
  if (s.layer) return kLedWhite;
  if (s.bootCombo) {
    const Rgb c = s.bootComboWhite ? kLedWhite : forMode(s.bootComboMode);
    return ledBlinkOn(nowUs, 250000, 125000) ? c : kLedOff;  // 4 Hz
  }
  const Rgb mode = forMode(s.mode);
  if (gLedPlanOn) {
    const uint32_t ms = (nowUs - gLedPlanStartUs) / 1000;
    if (ms < planDurationMs(gLedPlan)) {
      planColor = colorAt(gLedPlan, ms);
      switch (planColor) {
        case BlinkColor::Off:
          return kLedOff;
        case BlinkColor::Mode:
          return mode;
        case BlinkColor::White:
          return kLedWhite;
        case BlinkColor::Magenta:
          return kLedMagenta;
      }
      return kLedOff;
    }
    gLedPlanOn = false;
  }
  if (!s.mounted) return ledBlinkOn(nowUs, 1000000, 500000) ? mode : kLedOff;  // 1 Hz
  if (s.lock) return ledBlinkOn(nowUs, 2000000, 1900000) ? mode : kLedOff;    // 100 ms apagado a cada 2 s
  return mode;
}

Rgb gLedLastStatus = {1, 2, 3};

// ------------------------------------------------------------- buzzer ----
constexpr uint32_t kBuzzHighHz = 2000;  // cor do modo / magenta
constexpr uint32_t kBuzzLowHz = 1000;   // branco
uint32_t gBuzzLastHz = 0;
bool gBuzzOk = false;

 void buzz(uint32_t hz) {
  if (!gBuzzOk || hz == gBuzzLastHz) return;
  ledcWriteTone(static_cast<uint8_t>(pins::kBuzzer), hz);
  gBuzzLastHz = hz;
}

}  // namespace

 void ledsBegin() {
  if (pins::kBuzzer >= 0) gBuzzOk = ledcAttach(static_cast<uint8_t>(pins::kBuzzer), kBuzzHighHz, 8);
}

 void ledsShowPlan(const BlinkPlan& plan, uint32_t nowUs) {
  gLedPlan = plan;
  gLedPlanStartUs = nowUs;
  gLedPlanOn = planDurationMs(plan) > 0;
}

 bool ledsPlanActive(uint32_t nowUs) {
  return gLedPlanOn && (nowUs - gLedPlanStartUs) / 1000 < planDurationMs(gLedPlan);
}

 void ledsUpdate(const LedState& s, uint32_t nowUs) {
  BlinkColor planColor = BlinkColor::Off;
  const Rgb c = Rgb::forStatus(s, nowUs, planColor);
  if (pins::kStatusLed >= 0 && !(c == gLedLastStatus)) {
    rgbLedWrite(pins::kStatusLed, c.r, c.g, c.b);  // raro: só quando muda
    gLedLastStatus = c;
  }
  if (pins::kBuzzer < 0) return;
  uint32_t hz = 0;
  if (!s.lock) {
    if (planColor == BlinkColor::Mode || planColor == BlinkColor::Magenta) hz = kBuzzHighHz;
    if (planColor == BlinkColor::White) hz = kBuzzLowHz;
  }
  buzz(hz);
}

// ==========================================================================
// src/oled.cpp
// ==========================================================================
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
// Tela Sobre (gesto de consulta)
OledAbout gOledAboutText;
volatile uint32_t gOledAboutUs = 0;
volatile bool gOledAboutOn = false;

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

 void drawAbout(const OledAbout& a) {
  memset(gFb, 0, sizeof(gFb));
  for (int yy = 0; yy < 9; ++yy)  // faixa acesa do título
    for (int x = 0; x < kW; ++x) pixel(x, yy);
  text(1, 1, a.line[0], true);
  for (uint8_t i = 1; i < kOledAboutLines; ++i) text(0, i * 10 + 2, a.line[i]);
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
  (void)snprintf(line, sizeof(line), "PRAZO %lu S", static_cast<unsigned long>((windowLeftMs + 999) / 1000));
  text(0, 54, line);
}

// Sigla curta do jogo-alvo (ruleset.h) para o cabeçalho; "" = Livre.
 const char* oledGameTag(TargetGame g) {
  switch (g) {
    case TargetGame::Free: return "";
    case TargetGame::SF6: return "SF6";
    case TargetGame::Tekken8: return "T8";
    case TargetGame::TwoXKO: return "2XKO";
    case TargetGame::FatalFury: return "FF";
    case TargetGame::EvoOther: return "EVO";
    case TargetGame::SnkOther: return "SNK";
  }
  return "";
}

// Cabeçalho das telas de jogo (3 linhas de texto, até y = 27).
 void drawHeader(const OledGame& g, int ox) {
  char line[40];
  text(ox, 0, modeName(g.mode));
  char player[4] = "";
  if (g.xinputPlayer >= 1 && g.xinputPlayer <= 4) (void)snprintf(player, sizeof(player), "P%u", g.xinputPlayer);
  const char* tag0 = g.bypass ? "BYPASS" : g.noUsb ? "SEM USB" : g.wifiDisabled ? "SEM RADIO" : player;
  if (tag0[0]) tag(textRight(tag0) - 1, 0, tag0);

  // SOCD e jogo-alvo; sem espaço para "SOCD " ao lado da trava, só o valor.
  const char* game = oledGameTag(g.targetGame);
  (void)snprintf(line, sizeof(line), "SOCD %s%s%s", socdName(g.socd), game[0] ? " " : "", game);
  const char* socdLine = line;
  if (g.lock && strlen(line) > 15) socdLine = line + 5;
  text(ox, 10, socdLine);
  if (g.lock) text(textRight("TRAVA") - 1, 10, "TRAVA");

  if (g.stuck[0]) {
    tag(ox + 1, 20, g.stuck);
  } else if (g.warning && g.warning[0]) {
    tag(ox + 1, 20, g.warning);
  } else {
    // "P1 NOME" à esquerda; à direita o modo das direções (fora do D-pad) e 4D.
    char right[12];
    (void)snprintf(right, sizeof(right), "%s%s%s",
                   g.dpad == DpadMode::LeftStick    ? "AN.E"
                   : g.dpad == DpadMode::RightStick ? "AN.D"
                                                    : "",
                   g.dpad != DpadMode::Dpad && g.fourWay ? " " : "", g.fourWay ? "4D" : "");
    const size_t room = 21 - (right[0] ? strlen(right) + 1 : 0);
    char name[kProfileNameSize];
    size_t n = 0;
    for (; n + 1 < sizeof(name) && g.profileName[n]; ++n) {
      const char c = g.profileName[n];
      name[n] = (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
    }
    name[n] = 0;
    (void)snprintf(line, sizeof(line), "P%u %s", g.active + 1u, name);
    if (strlen(line) > room) line[room] = 0;
    text(ox, 20, line);
    if (right[0]) text(textRight(right) - 1, 20, right);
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
  char line[40];
  formatHistoryLine(g.history, line, sizeof(line), 500);
  line[21] = 0;
  text(ox, 30, line);
  for (uint8_t i = 1; i < kOledHistoryLines; ++i) {
    if (i - 1 >= g.history.size()) break;
    const HistoryEntry& e = g.history.at(i - 1);
    char entry[16];
    formatHistoryEntry(e, entry, sizeof(entry));
    const unsigned long ms = e.dtMs > 99999 ? 99999 : e.dtMs;
    (void)snprintf(line, sizeof(line), "%-13s%5luMS", entry, ms);
    line[21] = 0;
    text(ox, 30 + i * 9, line);
  }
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
    (void)snprintf(line, sizeof(line), "SENHA %s", gOledWebPw);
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
  bool aboutWasOn = false;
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

    const uint32_t nowUs = static_cast<uint32_t>(esp_timer_get_time());
    const bool flashOn = gOledFlashOn && nowUs - gOledFlashUs < kOledFlashUs;
    if (flashOn != flashWasOn) gOledDirty = true;
    flashWasOn = flashOn;
    if (!flashOn) gOledFlashOn = false;
    const bool aboutOn = gOledAboutOn && nowUs - gOledAboutUs < kOledAboutMs * 1000u;
    if (aboutOn != aboutWasOn) gOledDirty = true;
    aboutWasOn = aboutOn;
    if (!aboutOn) gOledAboutOn = false;
    if (!gOledDirty) continue;
    gOledDirty = false;

    portENTER_CRITICAL(&gOledMux);
    const Snapshot s = gOledShared;
    const OledAbout about = gOledAboutText;
    portEXIT_CRITICAL(&gOledMux);
    if (gOledConfirmOn) {
      drawConfirm(gOledHoldLeftMs, gOledWindowLeftMs);
    } else if (s.menu) {
      drawMenu(s.view);
    } else if (gOledWeb[0]) {
      drawWeb(s.game.physical);
    } else if (flashOn) {
      drawFlash();
    } else if (aboutOn) {
      drawAbout(about);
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
      a.oriented != b.oriented || a.wifiDisabled != b.wifiDisabled || a.xinputPlayer != b.xinputPlayer ||
      a.targetGame != b.targetGame || strcmp(a.profileName, b.profileName) != 0 ||
      strcmp(a.stuck, b.stuck) != 0)
    return false;
  if (a.layout == OledLayout::History &&
      (a.history.revision() != b.history.revision() || a.history.size() != b.history.size()))
    return false;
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

 void oledShowAbout(const OledAbout& a) {
  if (!gOledPresent) return;
  portENTER_CRITICAL(&gOledMux);
  gOledAboutText = a;
  gOledAboutUs = static_cast<uint32_t>(esp_timer_get_time());
  gOledAboutOn = true;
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

// ==========================================================================
// src/web_mode.cpp
// ==========================================================================
namespace {

constexpr const char* kWebNvsNamespace = "leverless";
constexpr const char* kWebNvsKey = "wifi_pw";
constexpr uint8_t kWebIp[4] = {192, 168, 4, 1};  // padrão do AP do ESP-IDF
constexpr const char* kWebHome = "http://192.168.4.1/";

portMUX_TYPE gWebMux = portMUX_INITIALIZER_UNLOCKED;
Config gWebCfg;              // última configuração publicada pelo loop
WebStatus gWebStatus;        // última telemetria publicada pelo loop
Config gWebStaged;           // configuração recebida, à espera do loop
bool gWebHasStaged = false;
WebCommand gWebCommand = WebCommand::None;
volatile uint32_t gWebLastUseUs = 0;
char gWebSsidBuf[33] = "";
volatile bool gWebDefaultPw = true;  // senha da rede ainda é a padrão
TaskHandle_t gWebHttpTask = nullptr;
constexpr int kWebRecvTries = 3;     // tempos limite de recv seguidos até o 408
constexpr int kWebSockTimeoutS = 3;
constexpr int8_t kWebTxPowerQdBm = 34;  // 8,5 dBm (R2-P2.19)

 uint32_t webNowUs() { return static_cast<uint32_t>(esp_timer_get_time()); }

 void webSetCommand(WebCommand c) {
  portENTER_CRITICAL(&gWebMux);
  gWebCommand = c;
  portEXIT_CRITICAL(&gWebMux);
}

// --------------------------------------------------------------- HTTP ----

 void webCommonHeaders(httpd_req_t* r) {
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  httpd_resp_set_hdr(r, "X-Content-Type-Options", "nosniff");
}

esp_err_t webRedirect(httpd_req_t* r);

// Lê um cabeçalho; ausente ou longo demais = "".
 bool webHeader(httpd_req_t* r, const char* name, char* out, size_t cap) {
  if (httpd_req_get_hdr_value_str(r, name, out, cap) == ESP_OK) return true;
  out[0] = 0;
  return false;
}

// Regras de Host, Origin e senha padrão (webCheckRequest, web_api.h) em
// todo pedido. false = a resposta já foi enviada.
 bool webGuard(httpd_req_t* r, bool isPost) {
  gWebLastUseUs = webNowUs();
  char host[64], origin[96], path[64];
  webHeader(r, "Host", host, sizeof(host));
  const bool hasOrigin = webHeader(r, "Origin", origin, sizeof(origin));
  size_t i = 0;
  for (; r->uri[i] && r->uri[i] != '?' && i + 1 < sizeof(path); ++i) path[i] = r->uri[i];
  path[i] = 0;
  const WebVerdict v = webCheckRequest(isPost, path, host, hasOrigin ? origin : nullptr, nullptr, gWebDefaultPw);
  switch (v) {
    case WebVerdict::Allow:
      return true;
    case WebVerdict::BadHost:
      // GET com outro nome: portal cativo (o celular testando a internet)
      // ou DNS rebinding. Manda para o endereço certo, sem conteúdo.
      if (!isPost) {
        webRedirect(r);
      } else {
        httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "host invalido");
      }
      return false;
    case WebVerdict::BadOrigin:
    case WebVerdict::NeedNewPassword:
      httpd_resp_send_err(r, HTTPD_403_FORBIDDEN,
                          v == WebVerdict::BadOrigin ? "origem invalida" : "troque a senha padrao primeiro");
      return false;
  }
  return false;
}

// Pedido de escrita vindo da própria página (ver web_mode.h).
 bool webTrusted(httpd_req_t* r) {
  if (!webGuard(r, true)) return false;
  char v[4];
  if (httpd_req_get_hdr_value_str(r, "X-Leverless", v, sizeof(v)) == ESP_OK && strcmp(v, "1") == 0)
    return true;
  httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "pedido sem o cabecalho da pagina");
  return false;
}

// Resultado de webRecvAll (int e não enum: o .ino único da Arduino IDE
// declara as funções antes dos tipos do arquivo).
constexpr int kWebRecvOk = 0, kWebRecvFailed = 1, kWebRecvTimeout = 2;

// Lê exatamente `len` bytes do corpo. Cada recv espera até 3 s
// (recv_wait_timeout); depois de kWebRecvTries tempos limite seguidos, desiste.
 int webRecvAll(httpd_req_t* r, char* buf, size_t len) {
  size_t got = 0;
  int timeouts = 0;
  while (got < len) {
    const int n = httpd_req_recv(r, buf + got, len - got);
    if (n == HTTPD_SOCK_ERR_TIMEOUT) {
      if (++timeouts >= kWebRecvTries) return kWebRecvTimeout;
      continue;
    }
    if (n <= 0) return kWebRecvFailed;
    timeouts = 0;
    got += static_cast<size_t>(n);
  }
  return kWebRecvOk;
}

// Resposta de erro para uma leitura que falhou (false = já respondeu).
 esp_err_t webRecvError(httpd_req_t* r, int e, const char* badRequest) {
  if (e == kWebRecvTimeout) return httpd_resp_send_408(r);
  return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, badRequest);
}

 esp_err_t webSendNoContent(httpd_req_t* r) {
  httpd_resp_set_status(r, "204 No Content");
  webCommonHeaders(r);
  return httpd_resp_send(r, nullptr, 0);
}

 esp_err_t webAsset(httpd_req_t* r) {
  if (!webGuard(r, false)) return ESP_OK;
  const auto* a = static_cast<const WebAsset*>(r->user_ctx);
  httpd_resp_set_type(r, a->type);
  httpd_resp_set_hdr(r, "Content-Encoding", "gzip");
  httpd_resp_set_hdr(r, "Content-Security-Policy",
                     "default-src 'self'; img-src 'self' data:; object-src 'none'; base-uri 'none'; "
                     "form-action 'none'; frame-ancestors 'none'");
  webCommonHeaders(r);
  return httpd_resp_send(r, reinterpret_cast<const char*>(a->data), static_cast<ssize_t>(a->len));
}

 esp_err_t webInfo(httpd_req_t* r) {
  if (!webGuard(r, false)) return ESP_OK;
  int8_t gpio[kButtons];
  for (uint8_t i = 0; i < kButtons; ++i) gpio[i] = -1;
  for (const auto& p : pins::kMap) gpio[__builtin_ctz(p.button)] = static_cast<int8_t>(p.gpio);
  char out[256];
  const size_t n = formatInfoJson(out, sizeof(out), FW_VERSION_STRING, gWebSsidBuf, gpio);
  if (n == 0) return httpd_resp_send_500(r);
  httpd_resp_set_type(r, "application/json");
  webCommonHeaders(r);
  return httpd_resp_send(r, out, static_cast<ssize_t>(n));
}

 esp_err_t webStatus(httpd_req_t* r) {
  if (!webGuard(r, false)) return ESP_OK;
  WebStatus s;
  portENTER_CRITICAL(&gWebMux);
  s = gWebStatus;
  portEXIT_CRITICAL(&gWebMux);
  s.uptimeS = static_cast<uint32_t>(esp_timer_get_time() / 1000000);
  const float t = temperatureRead();
  if (!isnan(t)) s.tempDeciC = static_cast<int16_t>(lroundf(t * 10.0f));
  wifi_sta_list_t sta;
  if (esp_wifi_ap_get_sta_list(&sta) == ESP_OK) s.stations = static_cast<uint8_t>(sta.num);
  s.stackFree[3] = webTaskStackFree();
  static char out[3072];  // só a tarefa do servidor usa (o JSON v4 passa de 1 KB)
  const size_t n = formatStatusJson(out, sizeof(out), s);
  if (n == 0) return httpd_resp_send_500(r);
  httpd_resp_set_type(r, "application/json");
  webCommonHeaders(r);
  return httpd_resp_send(r, out, static_cast<ssize_t>(n));
}

 Config webCurrentConfig() {
  Config c;
  portENTER_CRITICAL(&gWebMux);
  c = gWebHasStaged ? gWebStaged : gWebCfg;
  portEXIT_CRITICAL(&gWebMux);
  return c;
}

 esp_err_t webGetConfig(httpd_req_t* r) {
  if (!webGuard(r, false)) return ESP_OK;
  const Config c = webCurrentConfig();
  uint8_t blob[kConfigSize];
  encodeConfig(c, blob);
  httpd_resp_set_type(r, "application/octet-stream");
  webCommonHeaders(r);
  return httpd_resp_send(r, reinterpret_cast<const char*>(blob), sizeof(blob));
}

// Backup em JSON, como arquivo: funciona também no navegador do portal
// cativo do Android, que não baixa blob: nem abre seletor de arquivo.
 esp_err_t webBackup(httpd_req_t* r) {
  if (!webGuard(r, false)) return ESP_OK;
  const Config c = webCurrentConfig();
  static char out[kBackupJsonMax];  // só a tarefa do servidor usa
  const size_t n = formatBackupJson(out, sizeof(out), c, FW_VERSION_STRING);
  if (n == 0) return httpd_resp_send_500(r);
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Content-Disposition", "attachment; filename=\"leverless-backup.json\"");
  webCommonHeaders(r);
  return httpd_resp_send(r, out, static_cast<ssize_t>(n));
}

 esp_err_t webPostConfig(httpd_req_t* r) {
  if (!webTrusted(r)) return ESP_OK;
  uint8_t blob[kConfigSize];
  Config c;
  const size_t len = r->content_len;
  if (len != kConfigSize && len != kConfigSizeV3 && len != kConfigSizeV2 && len != kConfigSizeV1)
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "configuracao invalida");
  const int rc = webRecvAll(r, reinterpret_cast<char*>(blob), len);
  if (rc != kWebRecvOk) return webRecvError(r, rc, "configuracao invalida");
  if (!decodeConfig(blob, len, c))
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "configuracao invalida");
  // Trava (modo torneio): não troca o modo USB nem desliga a trava por aqui.
  if (!configChangeAllowed(webCurrentConfig(), c))
    return httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "travado");
  portENTER_CRITICAL(&gWebMux);
  gWebStaged = c;
  gWebHasStaged = true;
  portEXIT_CRITICAL(&gWebMux);
  return webSendNoContent(r);
}

 esp_err_t webPostPassword(httpd_req_t* r) {
  if (!webTrusted(r)) return ESP_OK;
  char pw[kWifiPasswordMax + 1];
  const size_t len = r->content_len;
  static constexpr const char* kBad = "a senha precisa ter de 8 a 63 caracteres ASCII";
  if (len > kWifiPasswordMax) return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, kBad);
  const int rc = webRecvAll(r, pw, len);
  if (rc != kWebRecvOk) return webRecvError(r, rc, kBad);
  if (!isValidWifiPassword(pw, len)) return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, kBad);
  pw[len] = 0;
  const bool ok = webSavePassword(pw);
  const bool isDefault = isDefaultWifiPassword(pw);
  memset(pw, 0, sizeof(pw));
  if (!ok) return httpd_resp_send_500(r);
  gWebDefaultPw = isDefault;  // a rede troca no próximo boot; a API libera já
  return webSendNoContent(r);
}

 esp_err_t webPostCommand(httpd_req_t* r) {
  if (!webTrusted(r)) return ESP_OK;
  const auto cmd = static_cast<WebCommand>(reinterpret_cast<uintptr_t>(r->user_ctx));
  if (cmd == WebCommand::ShortTest || cmd == WebCommand::ClearCrash) {
    // Autoteste e apagar o core dump: recusados com a trava; o firmware
    // executa num momento quieto (sem botão apertado).
    if (webCurrentConfig().lockMenu) return httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "travado");
    webSetCommand(cmd);
    httpd_resp_set_status(r, "202 Accepted");
    webCommonHeaders(r);
    return httpd_resp_send(r, nullptr, 0);
  }
  if (cmd == WebCommand::Factory) {
    // Trava ligada: recusado. Senão o controle pede "Segure Start 2 s".
    if (webCurrentConfig().lockMenu) return httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "travado");
    webSetCommand(cmd);
    httpd_resp_set_status(r, "202 Accepted");
    httpd_resp_set_type(r, "text/plain");
    webCommonHeaders(r);
    return httpd_resp_sendstr(r, "segure Start 2 s no controle");
  }
  webSetCommand(cmd);
  return webSendNoContent(r);
}

// Portal cativo: qualquer outro endereço leva à página.
 esp_err_t webRedirect(httpd_req_t* r) {
  gWebLastUseUs = webNowUs();
  httpd_resp_set_status(r, "302 Found");
  httpd_resp_set_hdr(r, "Location", kWebHome);
  webCommonHeaders(r);
  return httpd_resp_send(r, nullptr, 0);
}

 bool webStartServer() {
  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.max_uri_handlers = 20;
  c.stack_size = 8192;
  c.core_id = 0;  // longe do loop de leitura (núcleo 1)
  c.lru_purge_enable = true;
  c.uri_match_fn = httpd_uri_match_wildcard;
  c.recv_wait_timeout = kWebSockTimeoutS;
  c.send_wait_timeout = kWebSockTimeoutS;
  httpd_handle_t srv = nullptr;
  if (httpd_start(&srv, &c) != ESP_OK) return false;
  gWebHttpTask = xTaskGetHandle("httpd");

  auto add = [srv](const char* uri, httpd_method_t m, esp_err_t (*fn)(httpd_req_t*), void* ctx = nullptr) {
    httpd_uri_t u = {};
    u.uri = uri;
    u.method = m;
    u.handler = fn;
    u.user_ctx = ctx;
    httpd_register_uri_handler(srv, &u);
  };
  for (const auto& a : kWebAssets) add(a.path, HTTP_GET, webAsset, const_cast<WebAsset*>(&a));
  add("/api/info", HTTP_GET, webInfo);
  add("/api/estado", HTTP_GET, webStatus);
  add("/api/config", HTTP_GET, webGetConfig);
  add("/api/backup.json", HTTP_GET, webBackup);
  add("/api/config", HTTP_POST, webPostConfig);
  add("/api/senha", HTTP_POST, webPostPassword);
  add("/api/zerar", HTTP_POST, webPostCommand,
      reinterpret_cast<void*>(static_cast<uintptr_t>(WebCommand::ResetCounters)));
  add("/api/fabrica", HTTP_POST, webPostCommand,
      reinterpret_cast<void*>(static_cast<uintptr_t>(WebCommand::Factory)));
  add("/api/sair", HTTP_POST, webPostCommand,
      reinterpret_cast<void*>(static_cast<uintptr_t>(WebCommand::Restart)));
  add("/api/autoteste", HTTP_POST, webPostCommand,
      reinterpret_cast<void*>(static_cast<uintptr_t>(WebCommand::ShortTest)));
  add("/api/travamento/apagar", HTTP_POST, webPostCommand,
      reinterpret_cast<void*>(static_cast<uintptr_t>(WebCommand::ClearCrash)));
  add("/*", HTTP_GET, webRedirect);  // por último: o servidor testa na ordem
  return true;
}

// ---------------------------------------------------------------- DNS ----

 void webDnsTask(void*) {
  const int s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  sockaddr_in addr = {};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(53);
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  if (s < 0 || bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
    if (s >= 0) close(s);
    vTaskDelete(nullptr);
    return;
  }
  uint8_t buf[512];
  for (;;) {
    sockaddr_in from = {};
    socklen_t fromLen = sizeof(from);
    const int n = recvfrom(s, buf, sizeof(buf), 0, reinterpret_cast<sockaddr*>(&from), &fromLen);
    if (n <= 0) continue;
    const size_t m = dnsAnswer(buf, static_cast<size_t>(n), sizeof(buf), kWebIp);
    if (m > 0) sendto(s, buf, m, 0, reinterpret_cast<sockaddr*>(&from), fromLen);
  }
}

// --------------------------------------------------------------- Wi-Fi ----

 bool webStartAp(const char* password) {
  esp_err_t e = esp_netif_init();
  if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return false;
  e = esp_event_loop_create_default();
  if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return false;
  if (esp_netif_create_default_wifi_ap() == nullptr) return false;

  wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
  if (esp_wifi_init(&init) != ESP_OK) return false;
  // Nada de Wi-Fi gravado na flash. Se falhar, a NVS do Wi-Fi seria usada:
  // melhor não subir.
  if (esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK) return false;

  uint8_t mac[6] = {};
  esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
  (void)snprintf(gWebSsidBuf, sizeof(gWebSsidBuf), "Leverless-%02X%02X", mac[4], mac[5]);

  wifi_config_t wc = {};
  memcpy(wc.ap.ssid, gWebSsidBuf, strlen(gWebSsidBuf));
  wc.ap.ssid_len = static_cast<uint8_t>(strlen(gWebSsidBuf));
  strncpy(reinterpret_cast<char*>(wc.ap.password), password, sizeof(wc.ap.password) - 1);
  wc.ap.channel = 6;
  wc.ap.max_connection = 1;  // um aparelho por vez
  // WPA2 e WPA3 (SAE) juntos: aparelho novo usa WPA3, o antigo cai no WPA2.
  wc.ap.authmode = WIFI_AUTH_WPA2_WPA3_PSK;
  wc.ap.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
  wc.ap.pmf_cfg.capable = true;  // o WPA3 exige PMF; o WPA2 continua sem
  wc.ap.pmf_cfg.required = false;

  if (esp_wifi_set_mode(WIFI_MODE_AP) != ESP_OK || esp_wifi_set_config(WIFI_IF_AP, &wc) != ESP_OK ||
      esp_wifi_start() != ESP_OK)
    return false;
  // 8,5 dBm (unidade de 0,25 dBm): só depois de esp_wifi_start. Se falhar,
  // segue com a potência padrão (avisa no log).
  const esp_err_t ep = esp_wifi_set_max_tx_power(kWebTxPowerQdBm);
  if (ep != ESP_OK) Serial.printf("leverless: potência do Wi-Fi não reduzida: %s\n", esp_err_to_name(ep));
  return true;
}

}  // namespace

 bool webBegin(const Config& cfg, const char* password) {
  gWebCfg = cfg;
  gWebLastUseUs = webNowUs();
  if (!isValidWifiPassword(password, strlen(password))) return false;
  gWebDefaultPw = isDefaultWifiPassword(password);
  // Falhou no meio: desliga o rádio (o controle segue no modo normal, e
  // jogando o Wi-Fi não pode ficar no ar).
  if (!webStartAp(password) || !webStartServer()) {
    esp_wifi_stop();
    esp_wifi_deinit();
    return false;
  }
  xTaskCreatePinnedToCore(webDnsTask, "dns", 3072, nullptr, 2, nullptr, 0);
  return true;
}

 const char* webSsid() { return gWebSsidBuf; }

 void webPublish(const Config& cfg, const WebStatus& status) {
  portENTER_CRITICAL(&gWebMux);
  gWebCfg = cfg;
  gWebStatus = status;
  portEXIT_CRITICAL(&gWebMux);
}

 bool webTakeConfig(Config& out) {
  bool has;
  portENTER_CRITICAL(&gWebMux);
  has = gWebHasStaged;
  if (has) {
    out = gWebStaged;
    gWebHasStaged = false;
  }
  portEXIT_CRITICAL(&gWebMux);
  return has;
}

 WebCommand webTakeCommand() {
  portENTER_CRITICAL(&gWebMux);
  const WebCommand c = gWebCommand;
  gWebCommand = WebCommand::None;
  portEXIT_CRITICAL(&gWebMux);
  return c;
}

 bool webIdleExpired(uint32_t nowUs) {
  // A página aberta pede a telemetria várias vezes por segundo; aparelho
  // conectado sem a página aberta não conta como uso.
  constexpr uint32_t kIdleUs = kWebIdleMinutes * 60u * 1000000u;
  return nowUs - gWebLastUseUs >= kIdleUs;
}

 bool webLoadPassword(char* out, size_t cap) {
  strncpy(out, kDefaultWifiPassword, cap - 1);
  out[cap - 1] = 0;
  nvs_handle_t h;
  if (nvs_open(kWebNvsNamespace, NVS_READONLY, &h) != ESP_OK) return false;
  char pw[kWifiPasswordMax + 1];
  size_t len = sizeof(pw);
  bool stored = false;
  if (nvs_get_str(h, kWebNvsKey, pw, &len) == ESP_OK && isValidWifiPassword(pw, strlen(pw)) &&
      strlen(pw) < cap) {
    strcpy(out, pw);
    stored = true;
  }
  memset(pw, 0, sizeof(pw));
  nvs_close(h);
  return stored;
}

 bool webSavePassword(const char* pw) {
  nvs_handle_t h;
  esp_err_t e = nvs_open(kWebNvsNamespace, NVS_READWRITE, &h);
  if (e == ESP_OK) {
    e = nvs_set_str(h, kWebNvsKey, pw);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
  }
  return e == ESP_OK;
}

 uint16_t webTaskStackFree() {
  if (gWebHttpTask == nullptr) return 0;
  const UBaseType_t w = uxTaskGetStackHighWaterMark(gWebHttpTask);
  return static_cast<uint16_t>(w > 0xFFFF ? 0xFFFF : w);
}

 void webErasePassword() {
  nvs_handle_t h;
  if (nvs_open(kWebNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return;
  nvs_erase_key(h, kWebNvsKey);
  nvs_commit(h);
  nvs_close(h);
}

// ==========================================================================
// src/main.cpp
// ==========================================================================
// Leverless arcade controller — ESP32-S3, USB com fio.
//
// Fluxo por varredura:
//   GPIO cru -> debounce -> orientação das direções -> menu do OLED (S1+S2
//   por 2 s, só com display) -> atalhos (S1+S2) -> remapeamento -> trava
//   (modo torneio) -> alternar (acessibilidade) -> Capture (Switch) ->
//   4 direções -> limpeza SOCD -> relatório USB (HID, XInput, Switch,
//   Teclado ou minis retrô) e, opcional, a UART do overlay
// A lógica fica em lib/core (testada no PC com `pio test -e native`); aqui só
// fica o que depende do hardware.
//
// Só APIs nativas do ESP-IDF e da TinyUSB que já vêm no núcleo Arduino:
//   - USB:   TinyUSB direto (usb_saida.cpp; XInput com driver de classe próprio)
//   - NVS:   nvs_open / nvs_get_blob / nvs_set_blob, com cópia A/B na
//            partição spiffs (esp_partition_*, config_backup.h)
//   - GPIO:  gpio_config + leitura única de GPIO_IN_REG
//   - LED:   RMT do núcleo (rgbLedWrite), só o LED RGB da DevKit; buzzer por LEDC
//   - OLED:  Wire do núcleo, numa tarefa separada
//   - UART:  driver/uart (uart_tx_chars, não bloqueia) para o overlay
//   - tempo: esp_timer_get_time
//   - Wi-Fi: esp_wifi + esp_http_server, só no modo configuração (web_mode.cpp)
//   - robustez: task watchdog (2 s) no laço, modo seguro (RTC_NOINIT_ATTR +
//     esp_reset_reason, decisão em lib/core/src/safe_mode.h), resumo do core
//     dump (esp_core_dump_get_summary) e elf_sha256 (esp_app_get_description)
// Log pela classe Serial (porta "UART", 115200).
//
// Sem turbo nem macros de propósito: são proibidos pela EVO, Capcom Pro Tour,
// Tekken World Tour e Combo Breaker. Um botão físico aciona no máximo um
// botão do jogo.



// Contador do modo seguro: sobrevive a reset (pânico, watchdog, esp_restart)
// mas não a falta de energia. safeModeDecide confere o número mágico.
RTC_NOINIT_ATTR SafeModeCounter gSafeCounter;

namespace {

constexpr const char* kNvsNamespace = "leverless";
constexpr uint32_t kWdtTimeoutMs = 2000;
constexpr uint32_t kStatsEveryUs = 62500;     // relatórios 8 e 10 a ~16 Hz
constexpr uint32_t kNoUsbWarnUs = 3000000;    // "SEM USB" no OLED
constexpr uint32_t kLockSwitchDebounceUs = 20000;
// A página lê a situação do comando a cada 50 ms: espera ela ver "executado"
// antes de sumir da USB (senão ela mostra erro num salvar que deu certo).
constexpr uint32_t kReplyBeforeRestartMs = 300;

Debouncer debouncer(kDebounceDefaultUs);
SocdCleaner socd;
Hotkeys hotkeys;
Menu menu;
Config config;
Config gBeforeMenu;  // configuração quando o menu abriu (para saber se salva)
bool gWebMode = false;  // modo configuração por Wi-Fi (S2 segurado no boot)
Telemetry telemetry;
FourWayFilter fourWay;
ToggleFilter gToggle;
InputHistory history;
InputLog gInputLog;
ScreenSaver saver;
SaveScheduler gSave;
StuckInputDetector gStuck;
IdleTicker gIdleTicker(1000);
uint32_t gLastPublishUs = 0;

bool gOledOk = false;    // display encontrado: só então o menu existe
bool gSafeMode = false;  // 3 travamentos seguidos: Config{} na RAM, nada gravado
bool gReadOnly = false;  // config gravada por firmware mais novo: não grava
bool gStable = false;    // já rodou kSafeModeStableUs (contador zerado)
bool gConfigRestored = false;  // a config veio da cópia A/B (R2-P1.8)
ResetKind gResetKind = ResetKind::Other;
uint8_t gActiveSeen = 0;  // perfil ativo da última vez (zera o filtro de 4 direções)
uint32_t gConfigRev = 0;  // muda a cada mudança de configuração (OLED)
int8_t gGpioByBit[kButtons];

// Bloco gravado na NVS (para não gravar de novo o que já está lá).
uint8_t gStored[256];
size_t gStoredLen = 0;

// Confirmação física (fábrica e gravador pedidos pelo PC).
HoldConfirm gConfirm;
feature::Command gConfirmCmd = feature::Command::None;
bool gConfirmFromWeb = false;
uint32_t gConfirmStartUs = 0;
// Segurados quando a confirmação acabou sem executar (prazo): ficam fora do
// jogo até soltar, como na camada de atalhos e no menu.
uint32_t gAfterConfirm = 0;

// Telemetria pesada (pilhas), recalculada num momento ocioso (~1 s).
uint16_t gStackLoop = 0, gStackUsb = 0, gStackOled = 0;

// Diagnóstico de campo (relatórios 10 e 11, JSON do Wi-Fi, tela Sobre).
feature::Diag gDiag;
feature::CoreDump gCoreDump;
char gElfHex[2 * feature::kElfShaSize + 1] = "";
uint32_t gGpioDivergences = 0;
ShortTestResult gShortTest;
bool gMenuShortTest = false;   // autoteste pedido pelo menu: roda sem botão apertado
// Apagar o core dump (comando 11 / POST no Wi-Fi): espera um momento quieto
// (sem botão, sem confirmação, menu fechado), porque o apagamento para ~0,5 s.
bool gClearCrashPending = false;
bool gClearCrashFromUsb = false;

// Chave física de trava (R2-P2.11).
bool gLockSwitch = false;   // chave fechada (debounced)
bool gSoftLock = false;     // trava por software guardada enquanto a chave força
bool gLockRawLast = false;
uint32_t gLockRawSinceUs = 0;

// UART do overlay (R2-P2.47).
bool gOverlayOk = false;
uint32_t gOverlayLast = 0xFFFFFFFF;

// Relógio em ms a partir do esp_timer de 64 bits. NÃO use now/1000 de um
// uint32 em µs: ele dá a volta a cada ~71,6 min e o ms derivado pula para
// trás no meio da faixa de 32 bits (gravação adiada, entrada presa...).
 inline uint32_t clockMs() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }

// ---------------------------------------------------------------- GPIO ----

 constexpr uint32_t buildGpioMask() {
  uint32_t m = 0;
  for (const auto& p : pins::kMap) m |= 1u << p.gpio;
  return m;
}
constexpr uint32_t kGpioMask = buildGpioMask();
constexpr uint32_t kLockMask = pins::kLockSwitch >= 0 ? 1u << (pins::kLockSwitch & 31) : 0u;
static_assert([] {
  for (const auto& p : pins::kMap)
    if (p.gpio >= 32) return false;
  return true;
}(), "todos os botões precisam estar em GPIO 0-31 (leitura única de GPIO_IN_REG)");
static_assert(pins::kLockSwitch < 32, "a chave de trava é lida em GPIO_IN_REG (0-31)");
static_assert((kLockMask & kGpioMask) == 0, "a chave de trava não pode usar o pino de um botão");

 void initGpio() {
  gpio_config_t io = {};
  io.pin_bit_mask = kGpioMask | kLockMask;
  io.mode = GPIO_MODE_INPUT;
  io.pull_up_en = GPIO_PULLUP_ENABLE;
  io.pull_down_en = GPIO_PULLDOWN_DISABLE;
  io.intr_type = GPIO_INTR_DISABLE;
  ESP_ERROR_CHECK(gpio_config(&io));
  for (uint8_t i = 0; i < kButtons; ++i) gGpioByBit[i] = -1;
  for (const auto& p : pins::kMap) gGpioByBit[__builtin_ctz(p.button)] = static_cast<int8_t>(p.gpio);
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

// Segunda leitura da confirmação do debounce (Config::debounceConfirm).
 uint32_t readRawConfirm(void*) {
  esp_rom_delay_us(30);
  return readRaw();
}

 inline bool lockSwitchClosed() { return kLockMask != 0 && (REG_READ(GPIO_IN_REG) & kLockMask) == 0; }

// R2-P2.20: ~1x/s, num momento ocioso, confere e reaplica entrada + pull-up
// dos pinos dos botões (e da chave). Uma ESD pode mexer nos registradores
// sem resetar o chip. gpio_get_io_config lê também o pull-up dos pinos RTC
// (no S3 ele fica no RTCIO). Devolve quantos pinos estavam diferentes.
 uint32_t reapplyGpio() {
  uint32_t diverged = 0;
  const uint32_t mask = kGpioMask | kLockMask;
  for (uint8_t g = 0; g < 32; ++g) {
    if (!(mask & (1u << g))) continue;
    gpio_io_config_t c = {};
    if (gpio_get_io_config(static_cast<gpio_num_t>(g), &c) != ESP_OK) continue;
    if (c.pu && !c.pd && c.ie && !c.oe && c.fun_sel == PIN_FUNC_GPIO) continue;
    ++diverged;
    gpio_config_t io = {};
    io.pin_bit_mask = 1ull << g;
    io.mode = GPIO_MODE_INPUT;
    io.pull_up_en = GPIO_PULLUP_ENABLE;
    io.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io.intr_type = GPIO_INTR_DISABLE;
    if (gpio_config(&io) != ESP_OK) Serial.printf("leverless: GPIO%u não reaplicado\n", g);
  }
  return diverged;
}

// R2-P3.14: autoteste da matriz de curtos. Cada botão (solto) vira saída em
// nível baixo por ~50 µs e anotamos quais outras entradas caem junto. É
// seguro: os botões só ligam ao GND. Bloqueia o laço ~3 ms (só a pedido).
 ShortTestResult runShortTest() {
  uint32_t fell[kShortTestPins] = {};
  const uint32_t baselineLow = readRaw();
  uint32_t tested = 0;
  for (const auto& p : pins::kMap) {
    tested |= p.button;
    if (baselineLow & p.button) continue;  // apertado: não dá para testar
    const auto g = static_cast<gpio_num_t>(p.gpio);
    gpio_set_level(g, 0);
    gpio_set_direction(g, GPIO_MODE_INPUT_OUTPUT);
    esp_rom_delay_us(50);
    fell[__builtin_ctz(p.button)] = readRaw() & ~p.button;
    gpio_set_direction(g, GPIO_MODE_INPUT);
    esp_rom_delay_us(100);  // o pull-up recarrega a linha antes do próximo
  }
  return interpretShortTest(fell, tested, baselineLow);
}

// ----------------------------------------------- pino de latência (IO47) ----
// Inverte o nível a cada relatório entregue à USB (sem atraso nenhum): com um
// osciloscópio ou analisador lógico no pino e no barramento USB dá para medir
// a latência de fora. kLatencyPin = -1 desliga.
static_assert(pins::kLatencyPin < 0 || pins::kLatencyPin >= 32,
              "o pino de latência usa os registradores GPIO_OUT1 (pinos 32+)");
bool gLatencyLevel = false;

 void latencyBegin() {
  if (pins::kLatencyPin < 0) return;
  pinMode(pins::kLatencyPin, OUTPUT);
  digitalWrite(pins::kLatencyPin, LOW);
}

 inline void latencyToggle() {
  if (pins::kLatencyPin < 0) return;
  gLatencyLevel = !gLatencyLevel;
  const uint32_t bit = 1u << ((pins::kLatencyPin - 32) & 31);
  REG_WRITE(gLatencyLevel ? GPIO_OUT1_W1TS_REG : GPIO_OUT1_W1TC_REG, bit);
}

// ------------------------------------------------- UART do overlay ----
// Quadro de 6 bytes a cada mudança da saída (depois do SOCD): 0xA5, máscara
// (uint32 LE, bits de buttons.h) e o XOR dos 4 bytes da máscara. 921600 8N1,
// só TX (UART1). uart_tx_chars não bloqueia: com a FIFO cheia o quadro sai
// cortado e o leitor ressincroniza pelo 0xA5 e pelo XOR.
constexpr uint8_t kOverlaySync = 0xA5;
constexpr int kOverlayBaud = 921600;

 void overlayBegin() {
  if (pins::kOverlayUartTx < 0) return;
  uart_config_t uc = {};
  uc.baud_rate = kOverlayBaud;
  uc.data_bits = UART_DATA_8_BITS;
  uc.parity = UART_PARITY_DISABLE;
  uc.stop_bits = UART_STOP_BITS_1;
  uc.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
  uc.source_clk = UART_SCLK_DEFAULT;
  if (uart_driver_install(UART_NUM_1, 256, 0, 0, nullptr, 0) != ESP_OK ||
      uart_param_config(UART_NUM_1, &uc) != ESP_OK ||
      uart_set_pin(UART_NUM_1, pins::kOverlayUartTx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE,
                   UART_PIN_NO_CHANGE) != ESP_OK) {
    Serial.println("leverless: UART do overlay não iniciou");
    return;
  }
  gOverlayOk = true;
  Serial.printf("leverless: UART do overlay no GPIO%d, %d baud\n", pins::kOverlayUartTx, kOverlayBaud);
}

// Só dá a máscara por enviada se os 6 bytes couberam na FIFO; senão manda o
// quadro inteiro de novo na próxima volta (o pedaço que saiu é descartado
// pelo leitor, que ressincroniza).
 inline void overlaySend(uint32_t mask) {
  if (!gOverlayOk || mask == gOverlayLast) return;
  char f[6];
  f[0] = static_cast<char>(kOverlaySync);
  for (uint8_t i = 0; i < 4; ++i) f[1 + i] = static_cast<char>((mask >> (8 * i)) & 0xFF);
  f[5] = static_cast<char>(f[1] ^ f[2] ^ f[3] ^ f[4]);
  if (uart_tx_chars(UART_NUM_1, f, sizeof(f)) == static_cast<int>(sizeof(f))) gOverlayLast = mask;
}

// ------------------------------------------------------------ modo seguro --

 ResetKind resetKindFromIdf(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON:
      return ResetKind::PowerOn;
    case ESP_RST_SW:
      return ResetKind::Software;
    case ESP_RST_PANIC:
      return ResetKind::Panic;
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
      return ResetKind::Watchdog;
    case ESP_RST_BROWNOUT:
      return ResetKind::Brownout;
    default:
      return ResetKind::Other;
  }
}

// ------------------------------------------- diagnóstico de campo ----

 void readBuildInfo() {
  const esp_app_desc_t* d = esp_app_get_description();
  static const char kHex[] = "0123456789abcdef";
  for (uint8_t i = 0; i < feature::kElfShaSize; ++i) {
    gDiag.elfSha[i] = d->app_elf_sha256[i];
    const size_t at = static_cast<size_t>(i) * 2;
    gElfHex[at] = kHex[d->app_elf_sha256[i] >> 4];
    gElfHex[at + 1] = kHex[d->app_elf_sha256[i] & 0xF];
  }
  gElfHex[sizeof(gElfHex) - 1] = 0;
  strncpy(gDiag.buildId, FW_BUILD, feature::kBuildIdSize);
  gDiag.buildId[feature::kBuildIdSize] = 0;
}

// R2-P1.9: o sdkconfig do núcleo grava todo pânico na partição coredump.
// Aqui só o resumo (tarefa, PC e até 8 endereços do backtrace). Para ler:
//   xtensa-esp32s3-elf-addr2line -pfiaC -e firmware.elf <endereços>
// com o firmware.elf da release do mesmo elf_sha256 (docs/uso.md).
 void readCoreDump() {
  gCoreDump = feature::CoreDump{};
  if (esp_core_dump_image_check() != ESP_OK) return;
  gCoreDump.present = true;
  static esp_core_dump_summary_t sum;  // ~300 bytes: fora da pilha
  if (esp_core_dump_get_summary(&sum) != ESP_OK) {
    Serial.println("leverless: há um relatório de travamento, mas sem resumo legível");
    return;
  }
  memcpy(gCoreDump.task, sum.exc_task, feature::kCoreDumpTaskSize);
  gCoreDump.task[feature::kCoreDumpTaskSize] = 0;
  gCoreDump.pc = sum.exc_pc;
  const uint32_t depth = sum.exc_bt_info.depth;
  gCoreDump.addrCount = static_cast<uint8_t>(depth < feature::kCoreDumpAddrs ? depth : feature::kCoreDumpAddrs);
  for (uint8_t i = 0; i < gCoreDump.addrCount; ++i) gCoreDump.addrs[i] = sum.exc_bt_info.bt[i];
  Serial.printf("leverless: TRAVAMENTO ANTERIOR: tarefa %s PC 0x%08lx backtrace:", gCoreDump.task,
                static_cast<unsigned long>(gCoreDump.pc));
  for (uint8_t i = 0; i < gCoreDump.addrCount; ++i)
    Serial.printf(" 0x%08lx", static_cast<unsigned long>(gCoreDump.addrs[i]));
  Serial.printf("%s (elf do travamento %.16s)\n", sum.exc_bt_info.corrupted ? " (corrompido)" : "",
                reinterpret_cast<const char*>(sum.app_elf_sha256));
}

// Só por pedido explícito (comando 11 do WebHID ou POST no Wi-Fi), depois de
// a página copiar o resumo. Apaga a partição coredump (~0,5 s parado).
 void clearCoreDump() {
  const esp_err_t e = esp_core_dump_image_erase();
  if (e != ESP_OK) {
    Serial.printf("leverless: ERRO ao apagar o relatório de travamento: %s\n", esp_err_to_name(e));
    return;
  }
  gCoreDump = feature::CoreDump{};
  usbSetCoreDump(gCoreDump);
  Serial.println("leverless: relatório de travamento apagado");
}

// --------------------------------------------- cópia A/B (spiffs) ----
// R2-P1.8: o núcleo apaga a NVS inteira se nvs_flash_init falhar com
// NO_FREE_PAGES/NEW_VERSION_FOUND. A cópia fica nos setores 0 e 4096 da
// partição spiffs (não usada pelo firmware nem pelo gravador web).
 const esp_partition_t* backupPartition() {
  static const esp_partition_t* part =
      esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
  return part;
}

// Lê só o começo de cada setor (cabeçalho + até 256 bytes de carga).
constexpr size_t kBackupReadSize = cfgbackup::kHeaderSize + 256;
uint8_t gBackupBuf[2][kBackupReadSize];

bool backupRead(cfgbackup::SlotInfo& a, cfgbackup::SlotInfo& b) {
  const esp_partition_t* part = backupPartition();
  if (part == nullptr) return false;
  for (uint8_t i = 0; i < 2; ++i) {
    if (esp_partition_read(part, cfgbackup::kSlotOffset[i], gBackupBuf[i], kBackupReadSize) != ESP_OK)
      memset(gBackupBuf[i], 0xFF, kBackupReadSize);
  }
  a = cfgbackup::decodeSlot(gBackupBuf[0], kBackupReadSize);
  b = cfgbackup::decodeSlot(gBackupBuf[1], kBackupReadSize);
  return true;
}

// Grava `blob` (bloco da NVS, sem a senha do Wi-Fi) no setor que NÃO tem a
// cópia mais nova. Só depois de um nvs_commit OK.
 void backupWrite(const uint8_t* blob, size_t len) {
  cfgbackup::SlotInfo a, b;
  if (!backupRead(a, b) || !cfgbackup::needsWrite(a, b, blob, len)) return;
  const cfgbackup::WritePlan plan = cfgbackup::planWrite(a, b);
  uint8_t sector[cfgbackup::kHeaderSize + kConfigSize];
  const size_t n = cfgbackup::encodeSlot(blob, len, plan.seq, sector, sizeof(sector));
  if (n == 0) return;
  const esp_partition_t* part = backupPartition();
  const uint32_t off = cfgbackup::kSlotOffset[plan.slot];
  esp_err_t e = esp_partition_erase_range(part, off, cfgbackup::kSlotSize);
  if (e == ESP_OK) e = esp_partition_write(part, off, sector, n);
  if (e != ESP_OK) Serial.printf("leverless: ERRO na cópia A/B da configuração: %s\n", esp_err_to_name(e));
}

 void backupErase() {
  const esp_partition_t* part = backupPartition();
  if (part == nullptr) return;
  for (uint8_t i = 0; i < 2; ++i) {
    const esp_err_t e = esp_partition_erase_range(part, cfgbackup::kSlotOffset[i], cfgbackup::kSlotSize);
    if (e != ESP_OK) Serial.printf("leverless: ERRO ao apagar a cópia A/B: %s\n", esp_err_to_name(e));
  }
}

// ----------------------------------------------------------------- NVS ----

// Config como vai para a flash: com a chave de trava fechada, a trava
// gravada continua sendo a de software (a chave só força na RAM).
 Config configForStorage() {
  Config c = config;
  if (gLockSwitch) c.lockMenu = gSoftLock;
  return c;
}

// false = nada da configuração na NVS (nem o bloco, nem as chaves 1.x).
 bool loadConfigFromNvs() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READONLY, &h) != ESP_OK) {
    Serial.println("leverless: NVS vazia (primeiro boot ou NVS apagada)");
    return false;
  }
  bool found = false;
  size_t len = 0;
  const esp_err_t e = nvs_get_blob(h, "cfg", nullptr, &len);
  if (e == ESP_OK && len > sizeof(gStored)) {
    // Muito maior que qualquer formato conhecido: é de um firmware mais novo.
    gReadOnly = true;
    found = true;
    Serial.printf("leverless: config gravada tem %u bytes (formato desconhecido): somente leitura\n",
                  static_cast<unsigned>(len));
  } else if (e == ESP_OK) {
    len = sizeof(gStored);
    if (nvs_get_blob(h, "cfg", gStored, &len) == ESP_OK) gStoredLen = len;
  }
  if (gStoredLen > 0) {
    found = true;
    const LoadResult r = loadConfig(gStored, gStoredLen, config);
    gReadOnly = configIsReadOnly(gStored, gStoredLen);
    static const char* const kStatus[] = {"ok", "recuperada", "vazia", "invalida (fabrica)",
                                          "mais nova (somente leitura)"};
    const uint8_t st = static_cast<uint8_t>(r.status);
    Serial.printf("leverless: config v%u %s", r.version, st < 5 ? kStatus[st] : "?");
    if (r.badProfiles) Serial.printf(", perfis refeitos: 0x%X", r.badProfiles);
    Serial.println();
  } else if (!gReadOnly) {
    // Firmware 1.x guardava só SOCD e D-pad: leva para o perfil 1.
    Config migrated;
    uint8_t v;
    if (nvs_get_u8(h, "socd", &v) == ESP_OK) {
      migrated.profiles[0].socd = static_cast<SocdMode>(v);
      found = true;
    }
    if (nvs_get_u8(h, "dpad", &v) == ESP_OK) {
      migrated.profiles[0].dpad = static_cast<DpadMode>(v);
      found = true;
    }
    if (isValid(migrated)) config = migrated;
  }
  nvs_close(h);
  return found;
}

// Grava só se precisa (diferente do que está lá) e se pode (nem modo seguro
// nem config de firmware mais novo). Confere os retornos da NVS. Depois de
// um commit OK, atualiza a cópia A/B.
 bool saveConfig() {
  if (gSafeMode || gReadOnly) {
    Serial.println(gSafeMode ? "leverless: modo seguro, configuração NÃO gravada"
                             : "leverless: config gravada é mais nova, NÃO gravada");
    return false;
  }
  const Config stored = configForStorage();
  if (!configNeedsWrite(gStored, gStoredLen, stored)) return true;
  uint8_t blob[kConfigSize];
  encodeConfig(stored, blob);
  nvs_handle_t h;
  esp_err_t e = nvs_open(kNvsNamespace, NVS_READWRITE, &h);
  if (e == ESP_OK) {
    e = nvs_set_blob(h, "cfg", blob, sizeof(blob));
    if (e == ESP_OK) {
      // chaves do formato 1.x (não existem na maioria: NOT_FOUND é o normal)
      for (const char* k : {"socd", "dpad"}) {
        const esp_err_t ek = nvs_erase_key(h, k);
        if (ek != ESP_OK && ek != ESP_ERR_NVS_NOT_FOUND)
          Serial.printf("leverless: chave antiga %s não apagada: %s\n", k, esp_err_to_name(ek));
      }
      e = nvs_commit(h);
    }
    nvs_close(h);
  }
  if (e != ESP_OK) {
    Serial.printf("leverless: ERRO ao gravar a configuração: %s\n", esp_err_to_name(e));
    return false;
  }
  memcpy(gStored, blob, sizeof(blob));
  gStoredLen = sizeof(blob);
  backupWrite(blob, sizeof(blob));
  return true;
}

// Gravação adiada (R2-P1.7): marca e deixa o laço gravar num momento quieto.
 void requestSave() { gSave.request(clockMs()); }

// Grava agora o que estiver pendente e mede quanto o laço parou.
 void flushSave(const char* why) {
  const uint32_t t0 = static_cast<uint32_t>(esp_timer_get_time());
  saveConfig();
  gSave.recordStall(static_cast<uint32_t>(esp_timer_get_time()) - t0);
  gSave.done();
  if (why) Serial.printf("leverless: %s gravado (%lu us parado)\n", why,
                         static_cast<unsigned long>(static_cast<uint32_t>(esp_timer_get_time()) - t0));
}

// Padrão de fábrica: apaga o bloco (vale também com config mais nova e no
// modo seguro, onde é a saída de um laço de travamentos causado pela config),
// a cópia A/B e a senha do Wi-Fi.
 void eraseStoredConfig() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) == ESP_OK) {
    const esp_err_t ek = nvs_erase_key(h, "cfg");
    if (ek != ESP_OK && ek != ESP_ERR_NVS_NOT_FOUND)
      Serial.printf("leverless: ERRO ao apagar a configuração: %s\n", esp_err_to_name(ek));
    const esp_err_t e = nvs_commit(h);
    if (e != ESP_OK) Serial.printf("leverless: ERRO ao apagar a configuração: %s\n", esp_err_to_name(e));
    nvs_close(h);
  }
  gStoredLen = 0;
  gReadOnly = false;
  gSave.done();
  backupErase();
  webErasePassword();
}

// R2-P1.8: NVS sem configuração e cópia A/B válida -> restaura e volta a
// gravar na NVS.
 void restoreFromBackup() {
  cfgbackup::SlotInfo a, b;
  if (!backupRead(a, b)) return;
  Config c;
  const int idx = cfgbackup::restore(a, b, c);
  if (idx < 0) return;
  config = c;
  gConfigRestored = true;
  Serial.printf("leverless: NVS sem configuração; RESTAURADA da cópia %c (seq %lu) da partição spiffs\n",
                idx == 0 ? 'A' : 'B', static_cast<unsigned long>(idx == 0 ? a.seq : b.seq));
  saveConfig();
}

 void logConfig(const char* why) {
  const Profile& p = config.profile();
  Serial.printf("leverless %s: %s modo=%u perfil=%u (%s) socd=%u dpad=%u 4dir=%u jogo=%u trava=%u%s orient=%u\n",
                FW_VERSION_STRING, why, static_cast<unsigned>(config.mode), config.active + 1u, p.name,
                static_cast<unsigned>(p.socd), static_cast<unsigned>(p.dpad), p.fourWay ? 1u : 0u,
                static_cast<unsigned>(p.targetGame), config.lockMenu ? 1u : 0u,
                gLockSwitch ? " (chave)" : "", config.orientation);
}

 uint8_t featureFlags() {
  uint8_t f = 0;
  if (gReadOnly) f |= feature::kFlagReadOnly;
  if (gSafeMode) f |= feature::kFlagSafeMode;
  if (gOledOk) f |= feature::kFlagOled;
  if (usbMeasuring()) f |= feature::kFlagMeasuring;
  if (gLockSwitch) f |= feature::kFlagLockSwitch;
  if (usbPollingTest()) f |= feature::kFlagPollingTest;
  if (gConfigRestored) f |= feature::kFlagConfigRestored;
  return f;
}

 void applyDebounce() {
  debouncer.setHoldoff(config.debounceUs);
  debouncer.setConfirm(config.debounceConfirm ? readRawConfirm : nullptr);
}

// Chamado quando a configuração muda com o controle ligado.
 void configChanged() {
  // setMode zera a ordem das direções (Última/Primeira vence): só se mudou,
  // para um ajuste qualquer (contraste, perfil com o mesmo SOCD) não soltar
  // uma direção segurada.
  if (socd.mode() != effectiveSocd(config)) socd.setMode(effectiveSocd(config));
  if (config.active != gActiveSeen) {
    fourWay.reset();
    gActiveSeen = config.active;
  }
  applyDebounce();
  if (gOledOk) oledSetContrast(config.oledContrast);
  usbPublishConfig(config);
  usbSetFlags(featureFlags());
  ++gConfigRev;
}

[[noreturn]] void restartNow(const char* why) {
  if (gSave.pending()) flushSave("pendente");  // nada se perde no reinício
  Serial.printf("leverless: %s, reiniciando\n", why);
  Serial.flush();
  if (gWebMode) delay(300);  // dá tempo da resposta HTTP sair
  usbDisconnectForRestart();  // o host vê a saída na hora
  esp_restart();
  for (;;) {
  }
}

 void factoryReset(const char* why) {
  config = Config{};
  gLockSwitch = false;  // a fábrica grava a trava desligada (a chave volta a forçar no boot)
  eraseStoredConfig();
  restartNow(why);
}

// ------------------------------------------- estado visível (R2-P2.15) ----

// Piscadas do SOCD e do perfil (e bipes, sem a trava); com OLED, a tela
// Sobre com versão, build, elf_sha256 e o estado.
 void showStatus(uint32_t now, bool about) {
  ledsShowPlan(statusPlan(effectiveSocd(config), config.active), now);
  if (!about || !gOledOk) return;
  OledAbout a;
  const Profile& p = config.profile();
  (void)snprintf(a.line[0], sizeof(a.line[0]), "SOBRE  V%s", FW_VERSION_STRING);
  (void)snprintf(a.line[1], sizeof(a.line[1]), "B %.19s", FW_BUILD);
  (void)snprintf(a.line[2], sizeof(a.line[2]), "ELF %s", gElfHex);
  (void)snprintf(a.line[3], sizeof(a.line[3]), "P%u %.11s", config.active + 1u, p.name);
  (void)snprintf(a.line[4], sizeof(a.line[4]), "SOCD %s%s", socdName(effectiveSocd(config)),
                 config.lockMenu ? (gLockSwitch ? " TRAVA CH" : " TRAVA") : "");
  const char* warn = conformityShortText(conformityFlags(p));
  (void)snprintf(a.line[5], sizeof(a.line[5]), "%s",
                 gCoreDump.present ? "TRAVAMENTO GRAVADO"
                 : gStuck.mask()   ? "ENTRADA PRESA"
                 : warn[0]         ? warn
                                   : "SEM AVISOS");
  oledShowAbout(a);
}

// ------------------------------------------- chave de trava (R2-P2.11) ----

 void lockSwitchApply(bool closed, uint32_t now) {
  if (closed == gLockSwitch) return;
  if (closed) {
    gSoftLock = config.lockMenu;
    gLockSwitch = true;
    config.lockMenu = true;
    if (gOledOk) oledFlash("TRAVA", "CHAVE");
    if (!gSoftLock) showStatus(now, false);  // ativou a trava
  } else {
    gLockSwitch = false;
    config.lockMenu = gSoftLock;  // volta a valer a trava por software
    if (gOledOk) oledFlash("TRAVA", gSoftLock ? "LIGADA" : "DESLIGADA");
  }
  configChanged();
  logConfig(closed ? "chave de trava fechada" : "chave de trava aberta");
}

// No boot (também no modo seguro, só na RAM): chave fechada força a trava
// desde já, antes dos combos de boot.
 void lockSwitchBoot() {
  gLockSwitch = gLockRawLast = lockSwitchClosed();
  if (!gLockSwitch) return;
  gSoftLock = config.lockMenu;
  config.lockMenu = true;
  Serial.println("leverless: chave de trava fechada: trava forçada");
}

// Regras da trava conferidas a cada volta, venha a mudança de onde vier
// (atalho, menu, chave, configurador por cabo ou Wi-Fi): com a chave fechada
// a trava fica ligada; com a trava, o teste de polling desliga (R2-P2.5).
 void enforceLock() {
  if (gLockSwitch && !config.lockMenu) {
    config.lockMenu = true;
    configChanged();
    Serial.println("leverless: chave de trava fechada: trava forçada de novo");
  }
  if (config.lockMenu && usbPollingTest()) {
    usbSetPollingTest(false);
    usbSetFlags(featureFlags());
    Serial.println("leverless: teste de polling desligado (trava ligada)");
  }
}

// Debounce próprio de 20 ms (o da matriz é configurável e pode ser 0).
 void lockSwitchPoll(uint32_t now) {
  if (kLockMask == 0) return;
  const bool raw = lockSwitchClosed();
  if (raw != gLockRawLast) {
    gLockRawLast = raw;
    gLockRawSinceUs = now;
    return;
  }
  if (raw != gLockSwitch && now - gLockRawSinceUs >= kLockSwitchDebounceUs) lockSwitchApply(raw, now);
}

// ------------------------------------------------------- menu do OLED ----

// Pedido do menu para o próximo boot entrar no modo configuração por Wi-Fi.
constexpr const char* kWebNextKey = "web_next";

 void setWebNext() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return;
  if (nvs_set_u8(h, kWebNextKey, 1) == ESP_OK && nvs_commit(h) != ESP_OK)
    Serial.println("leverless: pedido do modo Wi-Fi não gravado");
  nvs_close(h);
}

 bool takeWebNext() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return false;
  uint8_t v = 0;
  const bool set = nvs_get_u8(h, kWebNextKey, &v) == ESP_OK && v;
  if (set && (nvs_erase_key(h, kWebNextKey) != ESP_OK || nvs_commit(h) != ESP_OK))
    Serial.println("leverless: pedido do modo Wi-Fi não apagado");
  nvs_close(h);
  return set;
}

// Desenha o menu quando algo muda (e a telemetria/histórico 4 vezes por segundo).
 void menuDraw(uint32_t now) {
  static uint32_t lastRev = 0xFFFFFFFF, lastDrawUs = 0;
  if (menu.revision() == lastRev && !(menu.showsTelemetry() && now - lastDrawUs >= 250000)) return;
  lastRev = menu.revision();
  lastDrawUs = now;
  uint32_t presses[kButtons], bounces[kButtons];
  for (uint8_t i = 0; i < kButtons; ++i) {
    presses[i] = telemetry.presses(i);
    bounces[i] = telemetry.bounces(i);
  }
  MenuInfo info;
  info.version = FW_VERSION_STRING;
  info.loopsPerSecond = telemetry.loopsPerSecond();
  info.maxGapUs = telemetry.maxGapUs();
  info.loopP99Us = telemetry.loopHistogram().percentile(99);
  info.presses = presses;
  info.bounces = bounces;
  info.gpio = gGpioByBit;
  info.history = &history;
  info.build = FW_BUILD;
  info.elf = gElfHex;
  info.shortTest = &gShortTest;
  info.shortTestPending = gMenuShortTest;
  MenuView v;
  menu.render(config, info, v);
  oledShowMenu(v);
}

 void resetStats() {
  telemetry.reset();
  usbLatencyReset();
}

// Aplica o que o menu pediu.
 void menuCommand(MenuCommand cmd, uint32_t now) {
  switch (cmd) {
    case MenuCommand::None:
      return;
    case MenuCommand::ResetTelemetry:
      resetStats();
      return;
    case MenuCommand::ClearHistory:
      history.clear();
      return;
    case MenuCommand::ShortTest:
      gMenuShortTest = true;  // roda quando todos os botões estiverem soltos
      return;
    case MenuCommand::Factory:
      factoryReset("padrão de fábrica (menu)");
      return;
    case MenuCommand::WebMode:
      if (config != gBeforeMenu) flushSave("menu");
      setWebNext();
      restartNow("modo configuração (menu)");
      return;
    case MenuCommand::Closed:
      oledHideMenu();
      if (config == gBeforeMenu) return;
      flushSave("menu");  // ao sair do menu grava na hora (ninguém está jogando)
      configChanged();
      logConfig("menu salvo");
      showStatus(now, false);
      // O modo USB novo (subtipo, XInput completo) só vale depois de enumerar de novo.
      if (config.mode != gBeforeMenu.mode || config.xinputSubtype != gBeforeMenu.xinputSubtype ||
          config.xinputFull != gBeforeMenu.xinputFull)
        restartNow("modo USB trocado no menu");
      return;
  }
}

// Aviso ampliado no OLED ao aplicar um atalho.
 void flashAction(Action a) {
  char v[8];
  switch (a) {
    case Action::None:
    case Action::ShowStatus:
      return;
    case Action::SocdNeutral:
    case Action::SocdUp:
    case Action::SocdLast:
    case Action::SocdFirst:
      oledFlash("SOCD", socdName(effectiveSocd(config)));
      return;
    case Action::Profile1:
    case Action::Profile2:
    case Action::Profile3:
    case Action::Profile4:
      (void)snprintf(v, sizeof(v), "P%u", config.active + 1u);
      oledFlash("PERFIL", v);
      return;
    case Action::CycleDpad:
      oledFlash("DIRECOES", dpadName(config.profile().dpad));
      return;
    case Action::ToggleLock:
      oledFlash("TRAVA", "LIGADA");
      return;
    case Action::Unlock:
      oledFlash("TRAVA", "DESLIGADA");
      return;
  }
}

// ---------------------------------------------- confirmação física (S2) ----

const char* confirmName(feature::Command c) {
  return c == feature::Command::Bootloader ? "GRAVADOR USB" : "PADRAO DE FABRICA";
}

void startConfirm(feature::Command cmd, bool fromWeb, uint32_t physical, uint32_t now) {
  gConfirmCmd = cmd;
  gConfirmFromWeb = fromWeb;
  gConfirmStartUs = now;
  gConfirm.start(physical, now);
  if (!fromWeb) usbSetStatus(feature::Status::WaitingConfirm);
  Serial.printf("leverless: %s pedido pelo %s: segure Start 2 s no controle\n", confirmName(cmd),
                fromWeb ? "Wi-Fi" : "navegador (WebHID)");
}

// Andamento da confirmação. Durante a espera nada vai para o jogo.
 void confirmLoop(uint32_t physical, uint32_t now) {
  if (!gConfirm.active()) return;
  const HoldConfirm::Result r = gConfirm.update(physical, now);
  if (r == HoldConfirm::Result::Waiting) {
    const uint32_t elapsed = now - gConfirmStartUs;
    const uint32_t windowLeft = elapsed < kConfirmWindowUs ? kConfirmWindowUs - elapsed : 0;
    oledConfirm(confirmName(gConfirmCmd), gConfirm.remainingHoldUs(now) / 1000, windowLeft / 1000);
    return;
  }
  oledConfirm(nullptr, 0, 0);
  if (r == HoldConfirm::Result::Expired) {
    if (!gConfirmFromWeb) usbSetStatus(feature::Status::ConfirmExpired);
    Serial.println("leverless: confirmação expirou, nada feito");
    return;
  }
  if (r != HoldConfirm::Result::Confirmed) return;
  if (!gConfirmFromWeb) usbSetStatus(feature::Status::Done);
  if (gConfirmCmd == feature::Command::Bootloader) {
    if (gSave.pending()) flushSave("pendente");
    Serial.println("leverless: entrando no gravador USB (bootloader da ROM)");
    Serial.flush();
    usbEnterBootloader();
  }
  factoryReset(gConfirmFromWeb ? "padrão de fábrica (Wi-Fi)" : "padrão de fábrica (navegador)");
}

// ------------------------------------------- diagnóstico (relatório 10) ----

 void fillDiag() {
  gDiag.flags = 0;
  if (gCoreDump.present) gDiag.flags |= feature::kDiagCoreDump;
  if (gConfigRestored) gDiag.flags |= feature::kDiagConfigRestored;
  if (gLockSwitch) gDiag.flags |= feature::kDiagLockSwitch;
  if (config.wifiDisabled) gDiag.flags |= feature::kDiagWifiDisabled;
  gDiag.stuckMask = gStuck.mask();
  gDiag.stuckReason = gStuck.reason();
  gDiag.shortTest = gShortTest;
  gDiag.saveStallUs = gSave.maxStallUs();
  gDiag.gpioDivergences = gGpioDivergences;
}

 void doShortTest(const char* from) {
  if (config.lockMenu) {
    gShortTest = ShortTestResult{};
    gShortTest.state = ShortTestState::Refused;
    return;
  }
  gShortTest = runShortTest();
  Serial.printf("leverless: autoteste de curtos (%s): estado %u, %u par(es), curtos 0x%05lX, não testados 0x%05lX\n",
                from, static_cast<unsigned>(gShortTest.state), gShortTest.pairs,
                static_cast<unsigned long>(gShortTest.shorted), static_cast<unsigned long>(gShortTest.untested));
}

// Apagar o core dump pedido (comando 11 ou POST no Wi-Fi): recusado com a
// trava; executado só num momento quieto.
 void clearCrashLoop(uint32_t physical) {
  if (!gClearCrashPending) return;
  if (config.lockMenu) {
    gClearCrashPending = false;
    if (gClearCrashFromUsb) usbSetStatus(feature::Status::Locked);
    Serial.println("leverless: apagar o relatório de travamento recusado (trava ligada)");
    return;
  }
  if (physical != 0 || gConfirm.active() || menu.isOpen()) return;
  gClearCrashPending = false;
  clearCoreDump();
  if (gClearCrashFromUsb) usbSetStatus(feature::Status::Done);
}

// --------------------------------------------------------- WebHID ----

 void applyFromPc(const Config& next, const char* why) {
  config = next;
  enforceLock();     // chave fechada: a trava continua ligada
  requestSave();     // grava num momento quieto (R2-P1.7)
  configChanged();
  logConfig(why);
}

 void webHidCommands(uint32_t physical, uint32_t now) {
  Config fromWeb;
  const feature::Command cmd = usbTakeCommand(fromWeb);
  switch (cmd) {
    case feature::Command::None:
      return;
    case feature::Command::Apply:
      applyFromPc(fromWeb, "configuração web aplicada");
      usbSetStatus(feature::Status::Done);
      return;
    case feature::Command::SaveReboot:
      applyFromPc(fromWeb, "configuração web salva");
      flushSave("configuração web");
      usbSetStatus(feature::Status::Done);
      delay(kReplyBeforeRestartMs);  // a tarefa usbd segue respondendo a página
      restartNow("pedido do navegador");  // modo USB novo só vale depois de enumerar de novo
    case feature::Command::Factory:
    case feature::Command::Bootloader:
      startConfirm(cmd, false, physical, now);
      return;
    case feature::Command::MeasureOn:
    case feature::Command::MeasureOff:
      usbSetMeasuring(cmd == feature::Command::MeasureOn);
      usbSetFlags(featureFlags());
      usbSetStatus(feature::Status::Done);
      return;
    case feature::Command::ResetStats:
      resetStats();
      usbSetStatus(feature::Status::Done);
      return;
    case feature::Command::PollingTestOn:
    case feature::Command::PollingTestOff:
      usbSetPollingTest(cmd == feature::Command::PollingTestOn);
      usbSetFlags(featureFlags());
      usbSetStatus(feature::Status::Done);
      Serial.printf("leverless: teste de polling %s\n", usbPollingTest() ? "ligado" : "desligado");
      return;
    case feature::Command::ShortTest:
      doShortTest("WebHID");
      fillDiag();
      usbSetDiag(gDiag);
      usbSetStatus(gShortTest.state == ShortTestState::Refused ? feature::Status::Locked
                                                               : feature::Status::Done);
      return;
    case feature::Command::ClearCrash:
      // Fica "aceito" até apagar (clearCrashLoop): sem botão apertado.
      gClearCrashPending = true;
      gClearCrashFromUsb = true;
      return;
  }
}

 void updateStacks() {
  gStackLoop = static_cast<uint16_t>(uxTaskGetStackHighWaterMark(nullptr));
  gStackUsb = usbTaskStackFree();
  gStackOled = oledStackFree();
}

 void publishStats() {
  feature::Stats s;
  UsbTimingInfo ti;
  usbTiming(ti);
  const bool measuring = usbMeasuring();
  if (measuring) {
    s.flags |= feature::kStatMeasuring | feature::kStatLatencyValid;
    if (ti.pollsPerSecond > 0) s.flags |= feature::kStatPollingValid;
  }
  if (gSafeMode) s.flags |= feature::kStatSafeMode;
  if (usbPollingTest()) s.flags |= feature::kStatPollingTest;
  if (gConfigRestored) s.flags |= feature::kStatConfigRestored;
  if (gCoreDump.present) s.flags |= feature::kStatCoreDump;
  if (gStuck.mask()) s.flags |= feature::kStatStuckInput;
  s.loopsPerSecond = telemetry.loopsPerSecond();
  s.loop = telemetry.loopHistogram().summary();
  s.press = ti.press;
  s.release = ti.release;
  s.minFreeHeap = esp_get_minimum_free_heap_size();
  s.stackFree[0] = gStackLoop;
  s.stackFree[1] = gStackUsb;
  s.stackFree[2] = gStackOled;
  s.stackFree[3] = 0;  // sem Wi-Fi jogando
  s.uptimeS = static_cast<uint32_t>(esp_timer_get_time() / 1000000);
  s.rejected = debouncer.rejected();
  if (measuring) {
    s.pollsPerSecond = ti.pollsPerSecond;
    s.pollIntervalP99Us = ti.pollInterval.p99;
    s.isrToTaskP50Us = ti.isrToTask.p50;
    s.isrToTaskP99Us = ti.isrToTask.p99;
  }
  usbSetStats(s);
  fillDiag();
  usbSetDiag(gDiag);
}

// ------------------------------------------------------------- OLED ----

// Texto da entrada presa para o OLED: "PRESO UP IO4" (o primeiro botão).
 void stuckText(char* out, size_t cap) {
  out[0] = 0;
  const uint32_t m = gStuck.mask();
  if (m == 0) return;
  const uint8_t bit = static_cast<uint8_t>(__builtin_ctz(m));
  (void)snprintf(out, cap, "PRESO %s IO%d", buttonName(bit), bit < kButtons ? gGpioByBit[bit] : -1);
}

 void oledGame(uint32_t physical, uint32_t oriented, bool noUsb, uint8_t xinputPlayer) {
  static uint32_t lastPhys = 0xFFFFFFFF, lastOri = 0, lastCfgRev = 0, lastHistRev = 0, lastStuck = 0;
  static bool lastNoUsb = false;
  static uint8_t lastPlayer = 0;
  // Avisos de conformidade só quando a configuração muda (R2-P3.2).
  static uint32_t confRev = 0xFFFFFFFF;
  static const char* warning = "";
  const uint32_t histRev = config.oledLayout == OledLayout::History ? history.revision() : 0;
  const uint32_t stuck = gStuck.mask();
  if (physical == lastPhys && oriented == lastOri && gConfigRev == lastCfgRev && histRev == lastHistRev &&
      noUsb == lastNoUsb && stuck == lastStuck && xinputPlayer == lastPlayer)
    return;
  lastPhys = physical;
  lastOri = oriented;
  lastCfgRev = gConfigRev;
  lastHistRev = histRev;
  lastNoUsb = noUsb;
  lastStuck = stuck;
  lastPlayer = xinputPlayer;
  if (confRev != gConfigRev) {
    confRev = gConfigRev;
    warning = conformityShortText(conformityFlags(config.profile()));
  }
  static OledGame g;  // grande (cópia do histórico): fora da pilha do laço
  const Profile& p = config.profile();
  g.mode = config.mode;
  g.active = config.active;
  g.lock = config.lockMenu;
  g.socd = effectiveSocd(config);
  g.dpad = p.dpad;
  g.fourWay = p.fourWay;
  g.bypass = bypassActive(config);
  g.layout = config.oledLayout;
  g.warning = warning;
  g.physical = physical;
  g.oriented = oriented;
  g.noUsb = noUsb;
  g.wifiDisabled = config.wifiDisabled;
  g.xinputPlayer = xinputPlayer;
  g.targetGame = p.targetGame;
  memcpy(g.profileName, p.name, sizeof(g.profileName));
  stuckText(g.stuck, sizeof(g.stuck));
  if (g.layout == OledLayout::History) g.history = history;
  oledUpdate(g);
}

// --------------------------------------------- modo configuração Wi-Fi ----
// Sem USB de controle: lê os botões, aplica remapeamento, trava e SOCD só
// para mostrar na página, e atende o que a página pedir.

 void webModeLoop(uint32_t now, uint32_t nowMsec, uint32_t raw, uint32_t physical, uint32_t oriented) {
  telemetry.update(raw, physical, now);
  gStuck.update(physical, nowMsec);
  confirmLoop(physical, now);
  const Profile& p = config.profile();
  uint32_t logical = applyLock(applyRemap(oriented, p), config);
  logical = gToggle.apply(logical, gConfirm.active() ? 0 : effectiveToggleMask(config));
  if (p.fourWay) logical = fourWay.apply(logical);
  const uint32_t output = socd.apply(logical);

  if (now - gLastPublishUs >= 20000) {  // 50 vezes por segundo basta
    gLastPublishUs = now;
    WebStatus s;
    s.mode = static_cast<uint8_t>(config.mode);
    s.active = config.active;
    s.lock = config.lockMenu;
    s.socd = static_cast<uint8_t>(p.socd);
    s.bypass = bypassActive(config);
    s.conformity = conformityFlags(p);
    s.safeMode = gSafeMode;
    s.readOnly = gReadOnly;
    s.measuring = false;
    s.resetReason = resetKindName(gResetKind);
    s.physical = physical;
    s.logical = logical;
    s.output = output;
    s.loopsPerSecond = telemetry.loopsPerSecond();
    s.maxGapUs = telemetry.maxGapUs();
    s.loop = telemetry.loopHistogram().summary();
    s.minFreeHeap = esp_get_minimum_free_heap_size();
    s.stackFree[0] = gStackLoop;
    s.stackFree[2] = gStackOled;  // [1] USB: desligado; [3] Wi-Fi: o servidor preenche
    s.rejected = debouncer.rejected();
    for (uint8_t i = 0; i < kButtons; ++i) {
      s.presses[i] = telemetry.presses(i);
      s.bounces[i] = telemetry.bounces(i);
    }
    // protocolo 4 / formato v4 (ponteiros para dados estáticos: o servidor
    // formata numa cópia, mas o texto apontado continua aqui)
    s.profileName = p.name;
    s.targetGame = static_cast<uint8_t>(p.targetGame);
    s.lockSwitch = gLockSwitch;
    s.pollingTest = false;
    s.configRestored = gConfigRestored;
    s.saveStallUs = gSave.maxStallUs();
    s.gpioDivergences = gGpioDivergences;
    s.stuckMask = gStuck.mask();
    s.stuckReason = gStuck.reason();
    s.shortTest = gShortTest;
    s.coreDump = gCoreDump.present;
    s.coreDumpTask = gCoreDump.present ? gCoreDump.task : nullptr;
    s.coreDumpPc = gCoreDump.pc;
    s.coreDumpAddrCount = gCoreDump.addrCount;
    s.coreDumpAddrs = gCoreDump.addrs;
    s.elfSha = gElfHex;
    s.buildId = FW_BUILD;
    webPublish(config, s);
  }

  Config fromWeb;
  if (webTakeConfig(fromWeb) && configChangeAllowed(config, fromWeb)) {
    config = fromWeb;
    enforceLock();  // chave fechada: a trava continua ligada
    flushSave("configuração (Wi-Fi)");  // ninguém joga no modo Wi-Fi
    configChanged();
    logConfig("configuração (Wi-Fi) salva");
  }
  switch (webTakeCommand()) {
    case WebCommand::ResetCounters:
      telemetry.reset();
      break;
    case WebCommand::Factory:
      if (!config.lockMenu && !gConfirm.active())
        startConfirm(feature::Command::Factory, true, physical, now);
      break;
    case WebCommand::ShortTest:
      doShortTest("Wi-Fi");
      break;
    case WebCommand::ClearCrash:
      gClearCrashPending = true;  // clearCrashLoop: recusa com a trava
      gClearCrashFromUsb = false;
      break;
    case WebCommand::Restart:
      restartNow("saindo do modo configuração");
    case WebCommand::None:
      break;
  }
  clearCrashLoop(physical);
  if (webIdleExpired(now) && !gConfirm.active()) restartNow("modo configuração sem uso");

  if (gIdleTicker.due(nowMsec, physical == 0 && !gConfirm.active())) {
    gGpioDivergences += reapplyGpio();
    updateStacks();
  }

  LedState led;
  led.mode = config.mode;
  led.webMode = true;
  led.confirming = gConfirm.active();
  ledsUpdate(led, now);
  static OledGame g;
  g.physical = physical;
  oledUpdate(g);  // a tela do Wi-Fi só usa os botões físicos
}

 void setupWatchdog() {
  // Task watchdog de 2 s no laço (loopTask, que é também a varredura). O
  // núcleo o alimenta a cada volta de loop(). Só o núcleo 0 tem a tarefa
  // ociosa vigiada: o núcleo 1 roda o laço sem pausa.
  esp_task_wdt_config_t wdt = {};
  wdt.timeout_ms = kWdtTimeoutMs;
  wdt.idle_core_mask = 1u << 0;
  wdt.trigger_panic = true;
  const esp_err_t e = esp_task_wdt_reconfigure(&wdt);
  if (e != ESP_OK) Serial.printf("leverless: watchdog não reconfigurado: %s\n", esp_err_to_name(e));
  enableLoopWDT();
}

 void startWebMode() {
  char password[kWifiPasswordMax + 1];
  const bool stored = webLoadPassword(password, sizeof(password));
  if (!stored && gOledOk) {
    // Primeira entrada com tela: senha aleatória, gravada e mostrada no OLED.
    // A fonte de entropia do hardware precisa estar ligada (o rádio ainda não).
    bootloader_random_enable();
    makeWifiPassword(password, esp_random);
    bootloader_random_disable();
    const bool saved = webSavePassword(password);
    Serial.println(saved ? "leverless: senha aleatória do Wi-Fi gerada (veja no display)"
                         : "leverless: ERRO ao gravar a senha do Wi-Fi gerada (vale só agora)");
  }
  gWebMode = webBegin(config, password);
  if (gWebMode) {
    Serial.printf("leverless: modo configuração, rede %s, página http://192.168.4.1%s\n", webSsid(),
                  isDefaultWifiPassword(password) ? " (senha padrão: troque na página)" : "");
    oledSetWebInfo(webSsid(), gOledOk ? password : nullptr);
  } else {
    Serial.println("leverless: Wi-Fi não iniciou; seguindo no modo normal");
  }
  memset(password, 0, sizeof(password));
}

// Combos de boot que gravam ou apagam (R2-P2.16 e R2-P2.20): só valem se os
// botões forem soltos em até 5 s; com a trava, só os de modo USB, e só se
// segurados 1,5 s (o LED pisca a cor do modo novo enquanto conta). Devolve
// os botões que fazem parte de um combo aceito (não contam como presos).
 uint32_t bootCombos(uint32_t held) {
  const uint32_t oriented = applyOrientation(held, config.orientation);
  const bool locked = config.lockMenu;
  const bool factory = held == (btn::S1 | btn::S2 | btn::A1) && !locked;
  Config next = config;
  if (!applyBootCombo(oriented, next) && !factory) {
    logConfig("boot");
    return 0;
  }
  Serial.printf("leverless: combo de boot: solte os botões em até 5 s%s\n",
                locked ? " (trava ligada: segure 1,5 s antes de soltar)" : "");
  BootComboGate gate;
  uint32_t now = static_cast<uint32_t>(esp_timer_get_time());
  gate.begin(oriented, locked, now);
  LedState led;
  led.mode = config.mode;
  led.bootComboWhite = factory || next.mode == config.mode;
  led.bootComboMode = next.mode;
  while (gate.update(applyOrientation(readRaw(), config.orientation), now) == BootGateResult::Waiting) {
    // Pisca enquanto conta; com a trava, fixo quando já pode soltar.
    led.bootCombo = !(locked && gate.holdReached(now));
    led.layer = !led.bootCombo;  // "fixo" (branco ou a cor do modo novo, abaixo)
    if (led.layer && !led.bootComboWhite) {
      led.layer = false;
      led.mode = next.mode;
    }
    ledsUpdate(led, now);
    vTaskDelay(pdMS_TO_TICKS(5));
    now = static_cast<uint32_t>(esp_timer_get_time());
  }
  if (gate.result() != BootGateResult::Apply) {
    Serial.println("leverless: combo de boot IGNORADO (não soltou em 5 s, soltou cedo com a trava ou"
                   " apertou outro botão)");
    logConfig("boot");
    return 0;
  }
  if (factory) eraseStoredConfig();  // apaga também a senha e a cópia A/B
  config = next;
  saveConfig();  // no boot ninguém está jogando: grava já
  logConfig(factory ? "padrão de fábrica (combo de boot)" : "combo de boot salvo");
  return held;
}

}  // namespace

 void setup() {
  Serial.begin(115200);  // log pela porta "UART"

  gResetKind = resetKindFromIdf(esp_reset_reason());
  gSafeMode = safeModeDecide(gResetKind, gSafeCounter);
  readBuildInfo();
  Serial.printf("leverless %s build %s elf %s (core Arduino-ESP32 %s, ESP-IDF %s), reset: %s\n",
                FW_VERSION_STRING, FW_BUILD, gElfHex, ESP_ARDUINO_VERSION_STR, esp_get_idf_version(),
                resetKindName(gResetKind));

  initGpio();
  ledsBegin();
  esp_rom_delay_us(5000);  // pull-ups estabilizarem antes de ler os combos de boot
  readCoreDump();

  uint32_t comboMask = 0;
  const uint32_t held = readRaw();
  if (gSafeMode) {
    // 3 travamentos seguidos: sobe com o padrão, só na RAM, em HID, sem
    // OLED nem Wi-Fi. Sai desligando e ligando o cabo.
    config = Config{};
    Serial.println("leverless: MODO SEGURO (3 travamentos seguidos): padrão na RAM, nada é gravado;"
                   " desconecte e reconecte o cabo para sair");
    lockSwitchBoot();  // a chave vale também aqui (só na RAM)
  } else {
    if (!loadConfigFromNvs() && !gReadOnly) restoreFromBackup();
    lockSwitchBoot();  // chave fechada no boot: força a trava desde já
    const bool webNext = takeWebNext();  // consome o pedido do menu sempre
    gWebMode = isWebConfigCombo(held, config) ||
               (webNext && !config.lockMenu && !config.wifiDisabled);
    if (gWebMode) {
      comboMask = held;
      logConfig("boot");
    } else {
      comboMask = bootCombos(held);
    }
    if (config.wifiDisabled && (held == btn::S2 || webNext))
      Serial.println("leverless: Wi-Fi desativado (sem rádio): modo configuração ignorado");
    // Cópia A/B em dia (ex.: primeira vez com este firmware).
    if (!gReadOnly && gStoredLen > 0) backupWrite(gStored, gStoredLen);
  }
  if (gReadOnly) Serial.println("leverless: config de firmware mais novo: nada será gravado");
  gStuck.begin(held, comboMask, clockMs());
  gActiveSeen = config.active;
  applyDebounce();
  socd.setMode(effectiveSocd(config));
  usbPublishConfig(config);
  usbSetCoreDump(gCoreDump);
  fillDiag();
  usbSetDiag(gDiag);

  if (!gSafeMode) {
    gOledOk = oledBegin(config.oledContrast);
    if (gOledOk) Serial.println("leverless: display OLED encontrado");
  }
  usbSetFlags(featureFlags());
  latencyBegin();
  overlayBegin();
  if (bypassActive(config))
    Serial.println("leverless: AVISO: SOCD Bypass ativo (direções opostas passam juntas;"
                   " proibido na EVO)");

  if (gWebMode) startWebMode();
  if (!gWebMode) {
    usbBegin(config);
    // Estado ao ligar (R2-P2.15): N piscadas do SOCD (Bypass = 3 magenta) e M
    // brancas do perfil.
    showStatus(static_cast<uint32_t>(esp_timer_get_time()), false);
  }
#if defined(USB_INIT_NUCLEO_0) || defined(LV_DIAG_INTR)
  // Em que CPU ficou cada interrupção (a da USB inclusive): R2-P2.1.
  Serial.flush();
  if (esp_intr_dump(stdout) != ESP_OK) Serial.println("leverless: esp_intr_dump falhou");
#endif
  updateStacks();
  setupWatchdog();
}

 void loop() {
  const int64_t now64 = esp_timer_get_time();
  const uint32_t now = static_cast<uint32_t>(now64);  // µs: só diferenças (dá a volta)
  const uint32_t nowMs = static_cast<uint32_t>(now64 / 1000);  // do relógio de 64 bits
  const uint32_t raw = readRaw();
  const uint32_t physical = debouncer.update(raw, now);
  // Direções na orientação certa (alavanca montada de lado ou espelhada).
  // LEDs, a tela Leverless e a telemetria continuam com os botões físicos.
  const uint32_t oriented = applyOrientation(physical, config.orientation);

  if (!gSafeMode && !gStable && now64 >= static_cast<int64_t>(kSafeModeStableUs)) {
    safeModeMarkStable(gSafeCounter);  // pânicos espaçados não se somam
    gStable = true;
  }
  lockSwitchPoll(now);  // também no modo seguro (só RAM)

  if (gWebMode) {
    webModeLoop(now, nowMs, raw, physical, oriented);
    return;
  }

  // Telemetria (apertos, repiques, leituras por segundo, histograma do
  // intervalo do laço): só contadores, poucas instruções por volta.
  telemetry.update(raw, physical, now);
  gStuck.update(physical, nowMs);

  // Confirmação física pedida pelo navegador: enquanto espera, nada vai
  // para o jogo, para o menu ou para os atalhos.
  const bool wasConfirming = gConfirm.active();
  confirmLoop(physical, now);
  if (wasConfirming && !gConfirm.active()) gAfterConfirm = oriented;
  gAfterConfirm &= oriented;  // botão solto volta a valer
  const uint32_t input = gConfirm.active() ? 0 : oriented & ~gAfterConfirm;

  // Menu do OLED (só com display): aberto, nada segue para o jogo.
  uint32_t afterMenu = input;
  if (gOledOk) {
    const bool menuWasOpen = menu.isOpen();
    MenuCommand menuCmd;
    if (gLockSwitch && menu.isOpen()) {
      menu.forceClose(input, menuCmd);  // a chave de trava fechou: sai do menu
      afterMenu = 0;
    } else {
      afterMenu = menu.process(input, now, config, menuCmd);
    }
    if (!menuWasOpen && menu.isOpen()) gBeforeMenu = config;
    if (menu.isOpen()) oledSetContrast(config.oledContrast);  // contraste ao vivo
    menuCommand(menuCmd, now);
    enforceLock();
    if (gMenuShortTest && (physical == 0 || !menu.isOpen())) {
      gMenuShortTest = false;
      if (menu.isOpen()) doShortTest("menu");
    }
  }

  Action action;
  const uint32_t passed = hotkeys.process(afterMenu, now, config, action);
  if (action == Action::ShowStatus) {
    showStatus(now, true);  // consulta: vale com a trava
  } else if (action == Action::Unlock && gLockSwitch) {
    oledFlash("TRAVA", "CHAVE");  // a chave fechada não deixa destravar
    Serial.println("leverless: destravar ignorado: chave de trava fechada");
  } else if (action != Action::None && applyAction(action, config)) {
    hotkeys.markChanged();
    configChanged();
    flashAction(action);
    if (action == Action::ToggleLock) showStatus(now, false);  // ativou a trava
    enforceLock();
  }
  // A camada de atalhos fechou depois de mudar algo: pisca o estado novo e
  // grava num momento quieto (R2-P1.7).
  if (hotkeys.takeSaveRequest()) {
    requestSave();
    showStatus(now, false);
    logConfig("atalho");
  }

  // Configuração e comandos vindos da página web (WebHID).
  webHidCommands(physical, now);
  enforceLock();
  clearCrashLoop(physical);

  const Profile& p = config.profile();
  uint32_t logical = applyLock(applyRemap(passed, p), config);
  // Acessibilidade (R2-P3.30). Com o menu aberto ou a confirmação física em
  // andamento nada do "alternar" vai para o jogo: máscara 0 solta o que
  // estava preso.
  const bool gameBlocked = menu.isOpen() || gConfirm.active();
  logical = gToggle.apply(logical, gameBlocked ? 0 : effectiveToggleMask(config));
  if (hotkeys.captureHeld()) logical |= btn::CAPTURE;  // só no modo Switch
  if (p.fourWay) logical = fourWay.apply(logical);
  const uint32_t output = socd.apply(logical);
  const bool sent = usbSend(output, config, now);
  if (sent) latencyToggle();
  overlaySend(output);

  // Relatório 9 (treino): só muda quando a saída muda.
  if (config.mode == InputMode::Hid) {
    static uint16_t lastLogRev = 0;
    gInputLog.update(output, now);
    if (gInputLog.revision() != lastLogRev) {
      lastLogRev = gInputLog.revision();
      feature::History h;
      gInputLog.fill(h);
      usbSetHistory(h);
    }
  }

  static uint32_t lastStatsUs = 0;
  if (config.mode == InputMode::Hid && now - lastStatsUs >= kStatsEveryUs) {
    lastStatsUs = now;
    publishStats();
  }

  // Gravação adiada (R2-P1.7): sem botão apertado, 1,5 s quieto, sem
  // confirmação; na hora com a USB suspensa.
  if (gSave.due(nowMs, physical, gConfirm.active(), usbSuspended())) flushSave("configuração");

  // Uma vez por segundo, sem botão apertado: reaplica os GPIOs (R2-P2.20) e
  // lê as marcas d'água das pilhas (fora do caminho quente, R2-P3.2).
  if (gIdleTicker.due(nowMs, physical == 0 && !menu.isOpen() && !gConfirm.active())) {
    const uint32_t d = reapplyGpio();
    if (d) {
      gGpioDivergences += d;
      Serial.printf("leverless: %lu GPIO(s) de botão reaplicado(s) (total %lu)\n",
                    static_cast<unsigned long>(d), static_cast<unsigned long>(gGpioDivergences));
    }
    updateStacks();
  }

  // Jogador do XInput (R2-P3.7): pisca N vezes quando o host manda.
  static uint32_t lastPlayerRev = 0;
  uint32_t playerRev = 0;
  const uint8_t player = usbXInputPlayer(playerRev);
  if (playerRev != lastPlayerRev) {
    lastPlayerRev = playerRev;
    if (player) ledsShowPlan(countPlan(player), now);
  }

  const bool mounted = usbMounted();
  static uint32_t unmountedSinceUs = 0;
  if (mounted) unmountedSinceUs = now;

  LedState led;
  led.mode = config.mode;
  led.lock = config.lockMenu;
  led.layer = hotkeys.layerActive() || menu.isOpen();
  led.safeMode = gSafeMode;
  led.mounted = mounted;
  led.confirming = gConfirm.active();
  ledsUpdate(led, now);

  if (gOledOk) {
    history.update(output, now);
    saver.update(physical, usbSuspended(), config.oledSleepMin, now);
    oledSetSleep(saver.asleep(), saver.shift());
    if (menu.isOpen()) {
      menuDraw(now);
    } else {
      oledGame(physical, oriented, !mounted && now - unmountedSinceUs >= kNoUsbWarnUs, player);
    }
  }
}

