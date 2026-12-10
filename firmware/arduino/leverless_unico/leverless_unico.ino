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
void setup();
void loop();
uint8_t const* tud_hid_descriptor_report_cb(uint8_t instance);
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type,
                               uint8_t* buffer, uint16_t reqlen);
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type,
                           uint8_t const* buffer, uint16_t bufsize);
void tud_hid_report_complete_cb(uint8_t instance, uint8_t const* report, uint16_t len);
extern "C" usbd_class_driver_t const* usbd_app_driver_get_cb(uint8_t* driver_count);

// Includes de todos os módulos (ver gerar_sketch.py).
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include "esp_mac.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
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
#include "esp_arduino_version.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "soc/gpio_reg.h"

// ==========================================================================
// lib/core/src/version.h
// ==========================================================================
// Versão do firmware. Mantenha igual a firmware/VERSION.

#define FW_VERSION_MAJOR 2
#define FW_VERSION_MINOR 1
#define FW_VERSION_PATCH 0
#define FW_VERSION_STRING "2.1.0"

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
// genérico. A tabela por evento fica em docs/torneio.md. Resumo (2026):
//   EVO .................. tudo menos Bypass
//   Tekken (EWC 2026) .... Cima prioritário
//   2XKO ................. Neutro ou Cima prioritário (Última e Primeira
//                          vence proibidas)
//   SNK (SWC 2026) ....... Neutro, Bypass ou Cima prioritário
//   CPT .................. Neutro (texto de 2026 não conferido)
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
//   (B1/B2/B3/R2) continuam valendo.
//
// Com o controle ligado, os atalhos ficam em hotkeys.h.
// D-pad, SOCD e 4 direções valem para o perfil ativo. Tudo fica salvo na
// flash (NVS).



// Os valores numéricos ficam gravados na flash: não renumere.
enum class InputMode : uint8_t {
  Hid = 0,       // HID genérico (DirectInput), com configuração pelo navegador
  XInput = 1,    // controle de Xbox 360 (PC)
  Switch = 2,    // Nintendo Switch (HORIPAD/Pokken)
  Keyboard = 3,  // teclado 6KRO (boot protocol), mapa fixo (keyboard.h)
};
constexpr InputMode kLastInputMode = InputMode::Keyboard;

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
  // Modo 4 direções (filterFourWay em fourway.h): nunca sai diagonal.
  bool fourWay = false;

  Profile() {
    for (uint8_t i = 0; i < kButtons; ++i) remap[i] = i;
  }
  bool operator==(const Profile& o) const;
};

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

// Aplica a orientação (0..7) às direções; os outros botões passam iguais.
uint32_t applyOrientation(uint32_t buttons, uint8_t orientation);

// ------------------------------------------------- formato binário (v3) ----
// Usado na NVS, na página do modo Wi-Fi e no backup. Little endian.
//   global (13 bytes):
//     [0] versão=3   [1] modo   [2] trava   [3] perfil ativo   [4] orientação
//     [5..6] debounceUs   [7] confirmação   [8] layout HID   [9] contraste
//     [10] apagar tela (min)   [11] layout da tela   [12] subtipo XInput
//   perfil (20 bytes, x4): [socd][dpad][remap x17][4 direções]
// Lidos também:
//   v2 (firmware 2.1): global [2][modo][trava][ativo][giro], perfil sem o
//      byte de 4 direções (19 bytes). O giro vira a orientação.
//   v1 (firmware 2.0): como o v2, sem o giro (orientação 0).
// Versão maior que kFormatVersion: não é lida e fica "somente leitura"
// (configIsReadOnly): o firmware sobe com o padrão e não grava por cima.
constexpr uint8_t kFormatVersion = 3;
constexpr size_t kGlobalSize = 13;
constexpr size_t kProfileSize = 3 + kButtons;
constexpr size_t kConfigSize = kGlobalSize + kProfiles * kProfileSize;

constexpr uint8_t kFormatVersionV2 = 2;
constexpr size_t kGlobalSizeV2 = 5;
constexpr size_t kProfileSizeV2 = 2 + kButtons;
constexpr size_t kConfigSizeV2 = kGlobalSizeV2 + kProfiles * kProfileSizeV2;
constexpr uint8_t kFormatVersionV1 = 1;
constexpr size_t kGlobalSizeV1 = 4;
constexpr size_t kConfigSizeV1 = kGlobalSizeV1 + kProfiles * kProfileSizeV2;

// Perfil no formato atual (kProfileSize bytes; também o relatório de feature).
void encodeProfile(const Profile& p, uint8_t* out);
// Aceita kProfileSize bytes ou, com len == kProfileSizeV2, o perfil antigo
// (sem o byte de 4 direções, que fica desligado). false = inválido; `p` não muda.
bool decodeProfile(const uint8_t* in, size_t len, Profile& p);

size_t encodeConfig(const Config& cfg, uint8_t* out);  // kConfigSize bytes

// Estrito: true só se o bloco (v1, v2 ou v3) estiver inteiro e válido.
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
// lib/core/src/conformity.h
// ==========================================================================
// Validador de conformidade do perfil: só AVISA (não bloqueia nada).
// Regras da EVO e do Combo Breaker ("um mecanismo não pode acionar vários
// inputs" já é garantido pelo remap). Aqui o contrário: vários mecanismos no
// mesmo input, que alguns regulamentos proíbem.
//
//   DIRECAO_DUPLICADA  duas entradas físicas mandam o mesmo direcional
//   ATAQUE_DUPLICADO   duas entradas físicas mandam o mesmo botão de ataque
//                      (B1..B4, L1, R1, L2, R2)
//   DIRECAO_E_ALAVANCA reservado (versão com alavanca + botões de direção);
//                      nunca gerado por enquanto



namespace conformity {
constexpr uint8_t kDuplicateDirection = 1u << 0;
constexpr uint8_t kDuplicateAttack = 1u << 1;
constexpr uint8_t kDirectionAndLever = 1u << 2;  // reservado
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
//   B1 / B2 / B3 / B4       Perfil 1 / 2 / 3 / 4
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



constexpr uint32_t kUnlockHoldUs = 2000000;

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
};

// Aplica o atalho na configuração; devolve true se algo mudou.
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
// Telas: principal (valores com ← →), remapeamento, histórico de entradas
// (B1 limpa), telemetria (← → percorre os 17 botões com nome e GPIO; B1
// zera) e as confirmações de Wi-Fi e fábrica.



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
  // Muda a cada mudança de tela, cursor ou valor: redesenhe quando mudar.
  uint32_t revision() const { return revision_; }
  // true nas telas de telemetria e de histórico (os números mudam sozinhos):
  // redesenhe a cada ~250 ms.
  bool showsTelemetry() const {
    return open_ && (screen_ == Screen::Telemetry || screen_ == Screen::History);
  }

  void render(const Config& cfg, const MenuInfo& info, MenuView& v) const;

 private:
  enum class Screen : uint8_t { Main, Remap, History, Telemetry, ConfirmWeb, ConfirmFactory };

  void openMenu(uint32_t held, uint32_t nowUs, const Config& cfg);
  void close(uint32_t held, MenuCommand reason, MenuCommand& cmd);
  void handleMain(uint32_t ev, Config& cfg, uint32_t held, MenuCommand& cmd);
  void handleRemap(uint32_t ev, Config& cfg);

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
  InputMode openMode_ = InputMode::Hid;
  uint32_t revision_ = 0;
};

// Nomes curtos (maiúsculas, sem acento) usados no display.
const char* socdName(SocdMode m);
const char* modeName(InputMode m);
const char* dpadName(DpadMode m);
const char* buttonName(uint8_t bit);  // bit de buttons.h; "--" se fora
const char* orientationName(uint8_t o);  // "0", "90"... "E 270" (E = espelhado)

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
// página docs/configurar/ via WebHID. Protocolo 3. Só bytes e regras: o
// transporte (tud_hid_get/set_report_cb) e a trava de concorrência
// (portENTER_CRITICAL) ficam em src/usb_saida.cpp.
//
// Todos numa coleção de fabricante 0xFF00. Números em little endian.
//
//   ID 2  info (24 bytes, GET e SET)
//     [0] protocolo=3   [1..3] versão do firmware (maior, menor, correção)
//     [4] modo USB   [5] trava   [6] perfil ativo   [7] nº de perfis (4)
//     [8] orientação 0..7   [9..10] debounce µs   [11] confirmação 0/1
//     [12] layout HID   [13] contraste   [14] apagar tela (min, 0 = nunca)
//     [15] layout da tela   [16] subtipo XInput
//     [17] estado (kFlag*)   [18] situação do último comando (Status)
//     [19] reservado (0)   [20..23] avisos de conformidade de cada perfil
//     No SET valem [4..6] e [8..16]; [0] tem de ser 3. O resto é ignorado.
//   ID 3..6  perfil 1..4 (20 bytes, GET e SET)
//     [0] socd  [1] dpad  [2..18] remap (0..16, 255 = desligado)  [19] 4 direções
//   ID 7  comando (4 bytes)
//     SET: ['L','V', 3, comando]   GET: ['L','V', 3, situação]
//     comandos: 1 aplicar e salvar, 2 salvar e reiniciar, 3 padrão de fábrica,
//     4 entrar no gravador (bootloader USB), 5 medição contínua liga,
//     6 medição contínua desliga, 7 zerar telemetria.
//     3 e 4 só executam depois de o jogador segurar S2 por 2 s (hold_confirm.h).
//     Trava ligada: 2, 3 e 4 são recusados (situação 2 = travado); no SET da
//     info, trocar o modo USB ou desligar a trava também.
//   ID 8  estatísticas (56 bytes, só GET; a página lê a ~16 Hz)
//     [0] protocolo=3   [1] estado (kStat*)   [2..5] voltas do laço por segundo
//     [6..7] laço p50 µs  [8..9] p99  [10..11] máx   [12..15] amostras
//     [16..21] latência do aperto p50/p99/máx µs   [22..25] amostras
//     [26..31] latência da soltura p50/p99/máx µs  [32..35] amostras
//     [36..39] menor heap livre (bytes)
//     [40..47] menor pilha livre (bytes, u16) das tarefas: laço, USB, OLED, Wi-Fi
//     [48..51] ligado há (s)   [52..53] pulsos curtos rejeitados (u16)
//     [54..55] reservado. Valores u16 saturam em 65535.



namespace feature {

constexpr uint8_t kProtocol = 3;

constexpr uint8_t kIdGamepad = 1;
constexpr uint8_t kIdInfo = 2;
constexpr uint8_t kIdProfile0 = 3;
constexpr uint8_t kIdCommand = kIdProfile0 + kProfiles;  // 7
constexpr uint8_t kIdStats = kIdCommand + 1;             // 8

constexpr uint8_t kInfoSize = 24;
constexpr uint8_t kCommandSize = 4;
constexpr uint8_t kStatsSize = 56;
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
};
constexpr Command kLastCommand = Command::ResetStats;

enum class Status : uint8_t {
  Idle = 0,
  Accepted = 1,        // comando aceito (ou dados guardados)
  Locked = 2,          // recusado: trava (modo torneio) ligada
  WaitingConfirm = 3,  // segure S2 por 2 s no controle
  ConfirmExpired = 4,  // ninguém confirmou em 10 s
  BadCommand = 5,      // comando desconhecido
  BadMagic = 6,        // sem 'L','V' ou protocolo diferente de 3
  Invalid = 7,         // dados fora da faixa
  Done = 8,            // executado
};

// [17] da info
constexpr uint8_t kFlagReadOnly = 1u << 0;   // config gravada é de firmware mais novo
constexpr uint8_t kFlagSafeMode = 1u << 1;   // subiu no modo seguro
constexpr uint8_t kFlagOled = 1u << 2;       // tela presente
constexpr uint8_t kFlagBypass = 1u << 3;     // Bypass ativo de verdade
constexpr uint8_t kFlagMeasuring = 1u << 4;  // medição contínua ligada

// [1] das estatísticas
constexpr uint8_t kStatMeasuring = 1u << 0;
constexpr uint8_t kStatSafeMode = 1u << 1;
constexpr uint8_t kStatLatencyValid = 1u << 2;  // modo HID: latência medida

struct Stats {
  uint8_t flags = 0;
  uint32_t loopsPerSecond = 0;
  HistSummary loop, press, release;
  uint32_t minFreeHeap = 0;
  uint16_t stackFree[4] = {};  // laço, USB, OLED, Wi-Fi
  uint32_t uptimeS = 0;
  uint32_t rejected = 0;
};

size_t encodeInfo(const Config& c, uint8_t flags, Status st, uint8_t* out);  // kInfoSize
// Aplica os campos graváveis da info sobre `base` em `next`. Accepted,
// BadMagic (protocolo errado) ou Invalid. Não olha a trava.
Status decodeInfo(const uint8_t* in, size_t len, const Config& base, Config& next);

size_t encodeCommand(Command cmd, uint8_t* out);        // SET (a página manda)
size_t encodeCommandReply(Status st, uint8_t* out);     // GET
// Accepted e `cmd`, ou BadMagic / BadCommand.
Status parseCommand(const uint8_t* in, size_t len, Command& cmd);
bool commandBlockedByLock(Command cmd);  // 2, 3 e 4
bool commandNeedsConfirm(Command cmd);   // 3 e 4

size_t encodeStats(const Stats& s, uint8_t* out);  // kStatsSize

// Estado dos relatórios entre a página e o laço. Não é thread-safe: o
// firmware chama tudo dentro da mesma seção crítica.
class Endpoint {
 public:
  void publish(const Config& c) { shared_ = c; }  // configuração em uso
  void setFlags(uint8_t f) { flags_ = f; }
  void setStats(const Stats& s) { stats_ = s; }
  void setStatus(Status s) { status_ = s; }
  Status status() const { return status_; }

  // tud_hid_get_report_cb (só FEATURE). Bytes escritos, 0 = ID desconhecido.
  // Info e perfis vêm da configuração publicada (em uso), não da em edição.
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
};

}  // namespace feature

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
// sozinho) e a trava (modo torneio) está desligada.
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
};

// JSON de /api/estado. Devolve o tamanho escrito, ou 0 se não couber.
size_t formatStatusJson(char* out, size_t cap, const WebStatus& s);

// JSON de GET /api/backup.json (Content-Disposition: attachment):
//   {"formato":3,"versao":"2.1.0","blob":"03...","config":{...legível...}}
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

// ==========================================================================
// src/usb_saida.h
// ==========================================================================
// Saída USB nos quatro modos (HID genérico, XInput, Switch e Teclado) e o
// canal de configuração pelo navegador (WebHID, só no modo HID; protocolo 3
// em lib/core/src/feature.h). Descritores HID em include/descritores.h.



// VID/PID do modo HID (e do Teclado). Único lugar: mude aqui quando a
// Espressif conceder um PID próprio (docs/pedido-pid.md). Hoje é o par da
// variante da placa (303A:1001), o mesmo do USB-Serial/JTAG da ROM.
constexpr uint16_t kVidHid = 0x303A;
constexpr uint16_t kPidHid = 0x1001;

// Monta os descritores do modo de cfg.mode (e o subtipo XInput) e liga a
// pilha USB.
void usbBegin(const Config& cfg);
bool usbStarted();

// Envia o estado dos botões (já limpos pelo SOCD). Só manda quando muda (ou
// sempre, com a medição contínua ligada no modo HID); reenvia tudo depois de
// cada nova montagem e pede remote wakeup se o host suspendeu e algo mudou.
// `scanUs`: quando a varredura leu os botões (para a latência).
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
void usbSetStatus(feature::Status s);
// Comando pendente (uma vez). Ver feature::Endpoint::take.
feature::Command usbTakeCommand(Config& out);

// --- Medição contínua e latência (só modo HID) ---------------------------
void usbSetMeasuring(bool on);
bool usbMeasuring();
// Varredura -> conclusão da transferência, separando aperto e soltura.
void usbLatency(HistSummary& press, HistSummary& release);
void usbLatencyReset();

// Menor pilha livre (bytes) da tarefa "usbd" do núcleo; 0 se não achar.
uint16_t usbTaskStackFree();

// ==========================================================================
// src/leds.h
// ==========================================================================
// LED RGB de status da DevKit, pelo periférico RMT do ESP32-S3 (API do
// núcleo, sem biblioteca externa). Paleta sem o par vermelho/verde e sem
// depender só de cor (piscadas). Tabela em docs/uso.md:
//
//   azul / ciano / amarelo / magenta  modo HID / XInput / Switch / Teclado
//   cor do modo piscando devagar      esperando o USB montar (cabo só de carga?)
//   cor do modo com piscada curta     trava (modo torneio) ligada (a cada 2 s)
//   branco fixo                       camada de atalhos ou menu aberto
//   branco piscando devagar           modo configuração por Wi-Fi
//   branco piscando rápido            "Segure Start 2 s" (confirmação física)
//   3 piscadas magenta no boot        SOCD Bypass ativo
//   vermelho/azul alternando          modo seguro



struct LedState {
  InputMode mode = InputMode::Hid;
  bool lock = false;
  bool layer = false;       // camada de atalhos ou menu do OLED aberto
  bool webMode = false;     // modo configuração por Wi-Fi
  bool safeMode = false;
  bool mounted = true;      // USB montado (no Wi-Fi não importa)
  bool confirming = false;  // esperando o jogador segurar Start
};

void ledsBegin();

// Começa as 3 piscadas magenta do aviso de Bypass (no boot).
void ledsBypassWarning(uint32_t nowUs);

// Chame a cada volta do loop; só escreve no LED quando a cor muda.
void ledsUpdate(const LedState& s, uint32_t nowUs);

// ==========================================================================
// src/oled.h
// ==========================================================================
// Display OLED SSD1306 128x64 (I2C, 0x3C) opcional: mostra modo, SOCD,
// perfil, trava e os botões apertados (layouts Leverless, Stick e Histórico),
// o menu de ajustes (menu.h), avisos ampliados dos atalhos, a tela "Segure
// Start 2 s" e o modo Wi-Fi (rede e senha). Roda numa tarefa de baixa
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

// Tela de jogo. Copiada para a tarefa do display só quando muda.
// Histórico: linha 0 = sequência compacta (formatHistoryLine), 1..3 = as
// últimas entradas com o intervalo em ms (a mais recente primeiro).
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
  char history[kOledHistoryLines][22] = {};
};
void oledUpdate(const OledGame& g);

// Aviso ampliado (2x) por ~1,5 s ao aplicar um atalho: título e valor
// (até 10 letras cada).
void oledFlash(const char* title, const char* value);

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

// index.html: 10620 bytes, 3269 compactado
const uint8_t kWebAsset0[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x03, 0xb5, 0x5a, 0x4f, 0x6f, 0xdb, 0xc8, 0x15, 0xbf, 0xef, 0xa7,
    0x98, 0xf2, 0x64, 0xa3, 0x96, 0x64, 0xcb, 0xb1, 0x37, 0x49, 0x6d, 0x01, 0x89, 0x93, 0x26, 0xc1, 0x66, 0x6d, 0x63, 0xed,
    0xee, 0xa6, 0xbd, 0x04, 0x23, 0x72, 0x2c, 0x4d, 0x42, 0x72, 0x98, 0x99, 0xa1, 0xec, 0xe4, 0xb4, 0xa7, 0x9e, 0x8b, 0xf6,
    0xd6, 0x5b, 0x50, 0xa0, 0x45, 0x17, 0x58, 0xa0, 0x40, 0x10, 0xf4, 0x1e, 0x7d, 0x93, 0xfd, 0x24, 0xfd, 0xbd, 0x19, 0xfe,
    0x95, 0x25, 0x99, 0xce, 0xa6, 0x01, 0x62, 0x92, 0xe2, 0x7b, 0x6f, 0xde, 0x7b, 0xf3, 0xfe, 0x0f, 0x0f, 0x7e, 0xf3, 0xe8,
    0xe4, 0xe8, 0xfc, 0x8f, 0xa7, 0x8f, 0xd9, 0xd4, 0x26, 0xf1, 0xe8, 0xab, 0x03, 0xba, 0xb0, 0x98, 0xa7, 0x93, 0xc3, 0x20,
    0xb3, 0xbd, 0x87, 0xdf, 0x05, 0xf4, 0x9b, 0xe0, 0xd1, 0xe8, 0x2b, 0xc6, 0x0e, 0x12, 0x61, 0x39, 0x0b, 0xa7, 0x5c, 0x1b,
    0x61, 0x0f, 0x83, 0xdc, 0x5e, 0xf4, 0xee, 0x06, 0xf5, 0x8b, 0x94, 0x27, 0xe2, 0x30, 0x98, 0x49, 0x71, 0x99, 0x29, 0x6d,
    0x03, 0x16, 0xaa, 0xd4, 0x8a, 0x14, 0x80, 0x97, 0x32, 0xb2, 0xd3, 0xc3, 0x48, 0xcc, 0x64, 0x28, 0x7a, 0xee, 0x61, 0x8b,
    0xc9, 0x54, 0x5a, 0xc9, 0xe3, 0x9e, 0x09, 0x79, 0x2c, 0x0e, 0x77, 0x3c, 0x19, 0x2b, 0x6d, 0x2c, 0x46, 0xcf, 0xc5, 0x4c,
    0xe8, 0x58, 0x18, 0x73, 0x30, 0xf0, 0x3f, 0xd0, 0xab, 0x58, 0xa6, 0xaf, 0x99, 0x16, 0xf1, 0x61, 0x20, 0x41, 0x37, 0x60,
    0x53, 0x2d, 0x2e, 0x0e, 0x83, 0x88, 0x5b, 0x7e, 0x7f, 0x2b, 0x58, 0x80, 0x30, 0xf6, 0x2d, 0xd0, 0xa7, 0x42, 0xd8, 0x12,
    0x6e, 0x20, 0x8c, 0x95, 0xb1, 0xea, 0x87, 0xc6, 0x78, 0x60, 0x13, 0x6a, 0x99, 0x59, 0x66, 0xdf, 0x66, 0x60, 0x39, 0x51,
    0x51, 0x1e, 0x8b, 0x80, 0x19, 0x1d, 0x02, 0x94, 0x67, 0x59, 0xff, 0x15, 0xc0, 0x0e, 0x06, 0x1e, 0x08, 0x0a, 0x18, 0x78,
    0x0d, 0x1c, 0x8c, 0x55, 0xf4, 0xd6, 0xcb, 0xcb, 0x65, 0xca, 0xc2, 0x98, 0x1b, 0x03, 0x35, 0xf1, 0x89, 0x4c, 0xb9, 0x23,
    0x8b, 0x37, 0x19, 0x93, 0x11, 0x7e, 0x83, 0x02, 0x78, 0x1c, 0x94, 0x20, 0x17, 0x5c, 0x5e, 0x71, 0xf0, 0x22, 0xa3, 0x48,
    0xa4, 0x8c, 0x98, 0xee, 0xd9, 0x0a, 0x68, 0xf4, 0xd8, 0x40, 0x79, 0xaf, 0x78, 0x2a, 0x62, 0xce, 0x22, 0xc1, 0x62, 0x05,
    0x7a, 0x00, 0x82, 0x2c, 0x78, 0x4a, 0xe7, 0xff, 0x50, 0x6c, 0x4c, 0xf8, 0x2c, 0x15, 0x09, 0xe3, 0x63, 0x2d, 0x18, 0xd7,
    0x6f, 0x72, 0x39, 0x53, 0xa6, 0xcf, 0x4e, 0xb9, 0xe6, 0x8c, 0xde, 0x87, 0xaf, 0xf3, 0x6c, 0x8b, 0xde, 0x72, 0xc8, 0x66,
    0xb5, 0x4a, 0x27, 0xa3, 0xa9, 0xb5, 0xd9, 0xfd, 0xc1, 0x60, 0xe7, 0xde, 0xb0, 0xbf, 0xb3, 0x7f, 0xb7, 0x7f, 0xa7, 0xbf,
    0x03, 0x89, 0xfc, 0x2b, 0x96, 0x2a, 0xec, 0xd6, 0x4c, 0x4c, 0x78, 0xa4, 0x34, 0xdb, 0x38, 0x9a, 0x6a, 0x95, 0x88, 0x2d,
    0x76, 0xc6, 0x2f, 0xb8, 0x96, 0xbf, 0xfc, 0xf8, 0xcf, 0xcd, 0xfe, 0xc1, 0x20, 0x2b, 0x04, 0x22, 0xd1, 0x85, 0xf6, 0x0f,
    0xf4, 0xb8, 0x53, 0xef, 0x0f, 0x7b, 0x7c, 0x76, 0xba, 0x3b, 0xec, 0x9d, 0xed, 0x42, 0x41, 0x3b, 0x15, 0x44, 0x56, 0x4a,
    0x6d, 0xf2, 0x31, 0xb4, 0x68, 0x32, 0x5e, 0x8b, 0x4c, 0x22, 0x05, 0xa3, 0xef, 0xf0, 0x17, 0xbc, 0xe0, 0xc5, 0xa8, 0xe4,
    0xd6, 0x69, 0xcd, 0xbf, 0xc5, 0xfa, 0x35, 0xa3, 0x9f, 0xfe, 0xcb, 0x2e, 0xa4, 0x4e, 0x2e, 0x39, 0xc4, 0xf6, 0xa4, 0x08,
    0x10, 0xeb, 0x1b, 0xae, 0x4a, 0x50, 0xa2, 0x53, 0xf1, 0x5b, 0x6d, 0x01, 0xac, 0x44, 0x5c, 0x01, 0xa8, 0xe4, 0x06, 0x16,
    0x00, 0x69, 0x03, 0xa6, 0x15, 0xec, 0x0d, 0x26, 0xc2, 0x6d, 0x6e, 0x82, 0x8a, 0x31, 0x82, 0x0e, 0x2d, 0x4f, 0x01, 0x31,
    0x3a, 0xaa, 0xee, 0x1d, 0xfd, 0x9a, 0x70, 0x1e, 0x3b, 0xca, 0x30, 0x58, 0x6c, 0x9c, 0xa9, 0x28, 0x97, 0xcf, 0x60, 0x22,
    0x8f, 0x0b, 0xad, 0x0d, 0x4a, 0xb5, 0xf9, 0x47, 0x03, 0x82, 0x52, 0x79, 0xe6, 0xc3, 0x9e, 0x11, 0xe9, 0x94, 0x57, 0xe8,
    0x21, 0x07, 0xb6, 0x0a, 0x6a, 0x0d, 0x0f, 0x2b, 0xae, 0x1c, 0xe0, 0x79, 0x30, 0x3a, 0xa3, 0x6b, 0x69, 0x12, 0xa0, 0x3d,
    0x5c, 0x90, 0xd5, 0xc1, 0xf5, 0x32, 0x1e, 0xe9, 0x86, 0xc0, 0x7c, 0x26, 0x8d, 0xba, 0x66, 0x74, 0x0e, 0xf4, 0xd4, 0x43,
    0x8e, 0x1e, 0x78, 0x1b, 0x83, 0x31, 0x83, 0x76, 0x6e, 0x38, 0xe3, 0xcc, 0xbd, 0x67, 0x44, 0x8a, 0x0c, 0xef, 0x20, 0x54,
    0x91, 0x18, 0xc5, 0xb5, 0x43, 0xba, 0xe7, 0x3e, 0x3b, 0xd7, 0xea, 0x4d, 0x2e, 0x18, 0x2c, 0x98, 0xe5, 0x09, 0x90, 0x72,
    0x42, 0x81, 0xed, 0xc5, 0x72, 0x2c, 0x34, 0xd7, 0xa0, 0x03, 0x85, 0x5e, 0xc8, 0x49, 0xae, 0xf9, 0xfc, 0x5f, 0x20, 0xd4,
    0x6f, 0xef, 0x4f, 0xc1, 0x61, 0xaa, 0x2c, 0x0f, 0xda, 0x9c, 0x1d, 0xd3, 0x4f, 0xa3, 0x47, 0x82, 0xdd, 0x05, 0x8d, 0xfd,
    0x5d, 0x06, 0xe5, 0xf0, 0xd0, 0x0a, 0x2d, 0xcc, 0x16, 0x58, 0x83, 0xfd, 0x87, 0x88, 0x28, 0xaa, 0xcf, 0xbe, 0x87, 0xd2,
    0x99, 0x5b, 0xd4, 0x4a, 0x4d, 0x9a, 0xc9, 0xf4, 0xfc, 0xc3, 0x95, 0x04, 0x2f, 0x33, 0xf1, 0x8e, 0x11, 0x6f, 0x80, 0x23,
    0x4e, 0x52, 0xec, 0xbb, 0x60, 0xf0, 0x70, 0x20, 0x9d, 0x54, 0x72, 0x41, 0xe8, 0x8b, 0xf9, 0xfb, 0xb1, 0x96, 0x21, 0x64,
    0x86, 0x03, 0x57, 0x92, 0xb7, 0x18, 0xbd, 0x50, 0x3a, 0x71, 0xfa, 0xa5, 0x9b, 0x85, 0x5d, 0x43, 0xb4, 0x99, 0xf2, 0x6a,
    0xd3, 0x00, 0x2c, 0xd3, 0x2c, 0xb7, 0xf5, 0x6e, 0x04, 0x45, 0x6c, 0xc9, 0x00, 0x7d, 0xa9, 0x74, 0x14, 0xb0, 0x44, 0xa6,
    0xb1, 0x48, 0x27, 0x88, 0x84, 0xc1, 0x5d, 0x3c, 0xf1, 0xab, 0xf2, 0x69, 0x7f, 0x37, 0x60, 0x3c, 0xb7, 0x2a, 0x54, 0x49,
    0x16, 0x0b, 0x0b, 0xa4, 0x54, 0x5c, 0xf6, 0x6a, 0x44, 0xf8, 0x24, 0xef, 0xc5, 0x7c, 0x4c, 0xa1, 0xed, 0x58, 0xcd, 0x0a,
    0x4e, 0x9b, 0x6b, 0x8f, 0x73, 0x6b, 0x61, 0x5d, 0x7e, 0x45, 0xb8, 0x5d, 0x22, 0x6d, 0xc5, 0xe8, 0x18, 0x1a, 0x55, 0x40,
    0x09, 0x73, 0x6c, 0xb2, 0x96, 0xaa, 0x56, 0x38, 0x5c, 0x0c, 0xea, 0x3d, 0xf3, 0xc4, 0xce, 0xdd, 0x83, 0x27, 0x7d, 0x30,
    0xf0, 0x04, 0x2b, 0x45, 0x0c, 0x48, 0x01, 0x0b, 0x36, 0x97, 0x98, 0xc9, 0x82, 0x4a, 0x96, 0x7a, 0x58, 0xed, 0x99, 0xf0,
    0x54, 0xef, 0x05, 0x8b, 0x4e, 0x71, 0xb3, 0x1f, 0xcc, 0x10, 0xed, 0x82, 0xd1, 0x43, 0x65, 0xe7, 0x1f, 0x85, 0x61, 0x10,
    0x87, 0x7e, 0x68, 0xf9, 0x81, 0x99, 0x4d, 0x4a, 0xaf, 0xb7, 0xb4, 0x7e, 0xed, 0x5d, 0xd5, 0x0f, 0x94, 0x98, 0x1e, 0xaa,
    0xab, 0xc3, 0xa0, 0x37, 0x1c, 0xb2, 0xde, 0xfe, 0x5d, 0x36, 0x1c, 0x6e, 0xb3, 0x9d, 0xbd, 0xfd, 0x92, 0x61, 0x99, 0x4c,
    0xda, 0xba, 0x2e, 0xd6, 0x73, 0x99, 0x60, 0x36, 0x69, 0x46, 0x81, 0xd2, 0x06, 0xc4, 0x44, 0x40, 0xa9, 0xcd, 0x9d, 0x88,
    0x65, 0x11, 0xf1, 0x4a, 0x27, 0x4c, 0x14, 0x42, 0x19, 0x25, 0x4d, 0x01, 0xd5, 0x8f, 0xea, 0xa8, 0xd7, 0x8c, 0x8a, 0x3c,
    0xa3, 0x00, 0x42, 0xa1, 0xa7, 0xbc, 0xab, 0xa2, 0x1a, 0xe8, 0xdd, 0x4c, 0x9c, 0x52, 0xc7, 0x2a, 0xda, 0x86, 0x4b, 0xe2,
    0x50, 0x39, 0x9f, 0xc0, 0x83, 0xf7, 0x53, 0xc5, 0x5e, 0xa9, 0x89, 0x62, 0x1b, 0x91, 0xc8, 0x94, 0x34, 0x2c, 0x52, 0x08,
    0x04, 0x09, 0x16, 0x47, 0x06, 0x87, 0x7b, 0x6d, 0x91, 0x43, 0x81, 0x30, 0x4c, 0x4d, 0xd0, 0xbb, 0xb3, 0x93, 0xa3, 0x47,
    0x9b, 0x4b, 0x58, 0xaa, 0xe3, 0xdd, 0x6a, 0xaf, 0xa6, 0x9d, 0xf2, 0x4e, 0x7d, 0xcc, 0x41, 0x75, 0xb6, 0xc0, 0x41, 0xd3,
    0x3d, 0x5d, 0x1e, 0xcc, 0xe6, 0xef, 0x29, 0x9d, 0x32, 0x33, 0xff, 0x50, 0xc7, 0x90, 0xfb, 0x00, 0xaf, 0xd2, 0x80, 0x81,
    0xe3, 0xdb, 0x9c, 0xc7, 0xf2, 0x1d, 0xa0, 0x29, 0x67, 0xfe, 0xe1, 0xec, 0x61, 0xff, 0x4b, 0x58, 0x99, 0x15, 0x30, 0x93,
    0xd1, 0x39, 0xfe, 0xa2, 0x9c, 0x81, 0x1d, 0xb4, 0x0c, 0x2c, 0xaa, 0x76, 0xdd, 0x83, 0xd5, 0xbb, 0x12, 0xc9, 0xd9, 0xe8,
    0x20, 0xb2, 0x15, 0x99, 0x58, 0x4e, 0xdc, 0x5e, 0x3e, 0x77, 0x57, 0x36, 0x9d, 0xbf, 0x3f, 0x18, 0x44, 0x16, 0x20, 0x91,
    0xb3, 0xd0, 0xf2, 0xf5, 0x2f, 0x3f, 0xfe, 0x0d, 0xbf, 0x47, 0x50, 0x28, 0x11, 0x58, 0x4d, 0xce, 0x8a, 0x24, 0x23, 0xae,
    0x12, 0x98, 0x06, 0xe4, 0x86, 0xea, 0x40, 0x34, 0x9c, 0xca, 0xac, 0x45, 0xd5, 0x43, 0x75, 0xa5, 0x39, 0x53, 0xb1, 0x4b,
    0x58, 0xcf, 0x85, 0x24, 0x8a, 0xc6, 0x05, 0x72, 0x23, 0x26, 0x08, 0x11, 0xaa, 0x45, 0xb6, 0x04, 0xec, 0x4a, 0x38, 0xe6,
    0x21, 0x44, 0x7b, 0x86, 0xba, 0x4f, 0xcf, 0x78, 0xac, 0x88, 0xd5, 0x18, 0x19, 0x40, 0xb1, 0x6c, 0x6f, 0x9b, 0x0d, 0x58,
    0x76, 0xef, 0x1e, 0xfe, 0x26, 0xf3, 0xf7, 0x57, 0x7d, 0xb6, 0xf1, 0xe9, 0xa3, 0xd9, 0x6c, 0x6b, 0xc6, 0x21, 0x77, 0x5d,
    0x0a, 0x09, 0x16, 0x12, 0x7f, 0x2b, 0x52, 0xb0, 0x4e, 0xf7, 0xc8, 0x3d, 0x33, 0x2d, 0x5a, 0x04, 0x3d, 0x48, 0x57, 0x82,
    0x99, 0x8c, 0xa7, 0x24, 0xab, 0x27, 0xe9, 0x9e, 0x3c, 0x4d, 0xb6, 0xe1, 0x65, 0x18, 0x30, 0x4b, 0xe6, 0x36, 0x60, 0x3f,
    0xc8, 0xde, 0xef, 0x65, 0x9b, 0xf7, 0x12, 0xb9, 0xeb, 0x62, 0x5a, 0xbc, 0x82, 0xee, 0x61, 0x08, 0xc0, 0x39, 0xcd, 0x63,
    0xa3, 0x0c, 0x0b, 0x73, 0x6d, 0x71, 0xa9, 0xdf, 0xb4, 0x16, 0x68, 0x22, 0x74, 0x5f, 0x04, 0x75, 0x7a, 0x30, 0x9a, 0xff,
    0x3d, 0xb6, 0x32, 0x21, 0x17, 0x97, 0xe9, 0xfc, 0xe7, 0x50, 0xaa, 0x05, 0xc2, 0x0e, 0x68, 0x29, 0x4d, 0x3c, 0xdc, 0xe8,
    0xe0, 0xe4, 0x0e, 0xde, 0xc1, 0x1f, 0x60, 0xaf, 0xed, 0xfc, 0xa7, 0x34, 0x94, 0x08, 0x49, 0x76, 0xfe, 0x6f, 0xe6, 0x5c,
    0xd3, 0x79, 0x32, 0x1e, 0x12, 0x11, 0x21, 0x12, 0x51, 0xe5, 0x49, 0xde, 0xee, 0xde, 0x3c, 0x7d, 0xf6, 0x68, 0x8b, 0x5c,
    0x58, 0xd5, 0x9e, 0x4e, 0xf5, 0x28, 0xd9, 0x37, 0x52, 0x61, 0x4e, 0xd2, 0xea, 0x56, 0x42, 0x8e, 0xd0, 0x66, 0xc8, 0xd8,
    0x34, 0x44, 0x36, 0x79, 0x92, 0x70, 0xfd, 0xb6, 0x59, 0xc7, 0x39, 0x34, 0x0a, 0xdb, 0x0f, 0x28, 0x98, 0x42, 0xa3, 0x02,
    0x92, 0x67, 0x12, 0xf1, 0xcf, 0xdb, 0x39, 0x12, 0x22, 0x4a, 0x00, 0xc4, 0x09, 0x8f, 0xda, 0x20, 0xb6, 0x42, 0xc2, 0x02,
    0xdb, 0x0b, 0xf9, 0x6d, 0x2e, 0xfd, 0x2e, 0x15, 0x14, 0xd3, 0x3c, 0x29, 0x28, 0xa2, 0xa5, 0x89, 0x50, 0x4f, 0x24, 0x48,
    0xf4, 0xa1, 0x56, 0xe6, 0x52, 0xda, 0x70, 0xca, 0x26, 0xdc, 0x58, 0xc5, 0x54, 0x0e, 0xd3, 0xd1, 0x28, 0x00, 0x78, 0xcc,
    0x2e, 0xb4, 0xca, 0xaf, 0x5a, 0x05, 0x11, 0x35, 0x3e, 0x7c, 0x8c, 0x7a, 0xa6, 0x0c, 0x30, 0x94, 0x7e, 0x9a, 0x59, 0x85,
    0x00, 0x5c, 0x07, 0x72, 0x60, 0x35, 0xfe, 0x4f, 0x2b, 0xce, 0x5c, 0x6e, 0xf7, 0x89, 0x91, 0x24, 0xb2, 0x53, 0x7a, 0x3b,
    0x7a, 0x72, 0xfa, 0xec, 0xa4, 0x7c, 0x68, 0xe7, 0x18, 0x55, 0x6b, 0xe5, 0x1a, 0x40, 0x29, 0x11, 0x95, 0xe7, 0xfe, 0xce,
    0x83, 0x0c, 0x68, 0xcd, 0x81, 0x2d, 0x7b, 0xc0, 0x9a, 0x23, 0x6a, 0x86, 0xaa, 0x9c, 0x5b, 0xea, 0x1c, 0x90, 0x65, 0x93,
    0x54, 0x9a, 0x90, 0x93, 0xad, 0xa9, 0xe5, 0x51, 0x59, 0xaf, 0x10, 0xf2, 0x3b, 0xaa, 0x17, 0xcb, 0x62, 0xc9, 0xff, 0xde,
    0xa1, 0x74, 0xf1, 0x58, 0xa3, 0x3f, 0xb9, 0x62, 0xb3, 0x5e, 0xbf, 0x2a, 0x5c, 0x9a, 0x46, 0x33, 0x68, 0x59, 0xcd, 0xb5,
    0xfc, 0x50, 0x15, 0x79, 0xde, 0x06, 0x17, 0xcb, 0xf2, 0xa2, 0x7e, 0x6e, 0xe4, 0x8b, 0x85, 0x96, 0xa6, 0x40, 0xa3, 0xae,
    0xa1, 0x51, 0xf0, 0xb6, 0x93, 0x31, 0x91, 0x4f, 0xb9, 0xea, 0x19, 0x1e, 0xcf, 0xea, 0x02, 0x1d, 0xd6, 0x17, 0x5e, 0xef,
    0x0a, 0x01, 0x77, 0xe6, 0xc0, 0x46, 0xae, 0xf5, 0x73, 0x28, 0x55, 0xee, 0x6d, 0x26, 0x24, 0x39, 0x2b, 0x09, 0x4d, 0xe0,
    0x37, 0xad, 0x94, 0xe4, 0x0a, 0x98, 0x05, 0x3e, 0xc9, 0xeb, 0x60, 0xbe, 0x85, 0xef, 0x15, 0x14, 0x9b, 0x1b, 0x6a, 0xe0,
    0xc8, 0xa1, 0xaf, 0x60, 0x3d, 0x6c, 0xe3, 0x25, 0x5e, 0xab, 0xcc, 0xa5, 0x51, 0x84, 0xf5, 0x1c, 0x3b, 0xb5, 0x1d, 0x8c,
    0xe0, 0xbd, 0x88, 0x85, 0x8f, 0xa4, 0x06, 0xd6, 0x33, 0x57, 0xfc, 0x6e, 0x9c, 0x1e, 0x21, 0x2a, 0x7a, 0xc0, 0xb5, 0xd8,
    0x68, 0xf7, 0x5f, 0x14, 0x28, 0x2f, 0xc6, 0xea, 0x8a, 0xed, 0xee, 0x6f, 0x6f, 0xb1, 0xae, 0xc8, 0x43, 0x94, 0x12, 0x92,
    0x26, 0x0b, 0x54, 0x99, 0x38, 0x2f, 0xeb, 0x84, 0xb6, 0xdb, 0x0c, 0x59, 0x50, 0x1c, 0x49, 0x78, 0xee, 0x6f, 0x96, 0xe1,
    0x93, 0x9d, 0x90, 0x3e, 0x9a, 0x96, 0xec, 0xd5, 0xba, 0x5e, 0xcd, 0xdc, 0xba, 0x5a, 0xf5, 0x54, 0xe8, 0x0b, 0x19, 0x33,
    0xf7, 0xb4, 0x5e, 0xd7, 0x05, 0xc2, 0xe7, 0xae, 0xa7, 0xb4, 0x44, 0xc9, 0xc6, 0x43, 0x8a, 0x03, 0x27, 0xfe, 0xde, 0x19,
    0x20, 0x00, 0x50, 0xd7, 0x61, 0x73, 0xf0, 0xf4, 0x91, 0x3c, 0x63, 0x1d, 0x0f, 0x4d, 0x22, 0xeb, 0x77, 0xbd, 0x5e, 0x17,
    0x16, 0x70, 0x0c, 0xd7, 0xe1, 0x71, 0xc7, 0x1d, 0xaf, 0x31, 0xb1, 0xfb, 0x4f, 0x24, 0x39, 0xee, 0xbd, 0xed, 0x4f, 0xff,
    0x61, 0x1b, 0x53, 0xa5, 0xe7, 0xef, 0xe1, 0xdd, 0x5d, 0x77, 0xbf, 0x26, 0x34, 0x2c, 0x09, 0xed, 0xdc, 0x05, 0xa5, 0xdb,
    0x5a, 0x81, 0xda, 0x2d, 0xd1, 0x87, 0x5f, 0x77, 0x45, 0xbf, 0xd3, 0x40, 0xbf, 0x43, 0x93, 0x1b, 0x64, 0xaf, 0x29, 0x28,
    0xfc, 0xf2, 0xe7, 0xbf, 0xe0, 0xff, 0x5f, 0x3b, 0xd1, 0xd8, 0x6b, 0xd0, 0xd8, 0xbb, 0x4e, 0x03, 0xe9, 0x6a, 0x52, 0x69,
    0xa7, 0x13, 0xc1, 0xfd, 0x06, 0xc1, 0xfd, 0x35, 0x04, 0xbb, 0x6b, 0xe9, 0xeb, 0x06, 0xc5, 0xaf, 0xd7, 0x50, 0x5c, 0xa9,
    0xb8, 0xce, 0xd6, 0xdc, 0x8a, 0x85, 0x88, 0xe8, 0x8d, 0x36, 0xda, 0x35, 0x20, 0x65, 0x66, 0x40, 0xff, 0x14, 0xbe, 0x46,
    0xa8, 0x08, 0x16, 0xfb, 0x1b, 0x0f, 0x85, 0xf6, 0x95, 0xba, 0x95, 0x0d, 0x57, 0x5a, 0x58, 0xa5, 0x53, 0xe1, 0xec, 0xa9,
    0xec, 0x58, 0x9a, 0x2b, 0xb7, 0x0b, 0x1c, 0xdf, 0xcb, 0x52, 0xbe, 0xef, 0x15, 0xeb, 0xb5, 0x4a, 0x80, 0xc5, 0xd8, 0x8c,
    0x1f, 0xcf, 0x9b, 0x0b, 0xba, 0x62, 0xde, 0xb5, 0x27, 0x55, 0x51, 0xe3, 0xa2, 0x76, 0x92, 0x47, 0xd4, 0x3b, 0x51, 0xb9,
    0x98, 0xfa, 0x79, 0x83, 0x21, 0x50, 0x57, 0x7f, 0xf0, 0x37, 0xb9, 0xec, 0xb3, 0x63, 0x57, 0xf4, 0xb8, 0xd6, 0xf4, 0xbe,
    0x2b, 0xbd, 0x51, 0x67, 0x9e, 0xed, 0xb0, 0xdf, 0xb2, 0xb3, 0x21, 0xfe, 0x3c, 0xd8, 0x71, 0xa0, 0x43, 0x66, 0x7c, 0xa1,
    0xd0, 0xbd, 0x00, 0x02, 0x57, 0x69, 0xe8, 0x82, 0xdb, 0x23, 0x31, 0x56, 0x79, 0x1a, 0x8a, 0x2d, 0x57, 0x9f, 0x50, 0xe3,
    0x2c, 0x5c, 0x01, 0xbb, 0xac, 0xf2, 0x59, 0x93, 0x4c, 0x56, 0xc4, 0x9d, 0xa8, 0xa0, 0x5e, 0xaf, 0xe3, 0x2a, 0xfa, 0x2d,
    0xb6, 0x8d, 0xb2, 0x6f, 0x67, 0x1b, 0xff, 0x36, 0xaf, 0xc7, 0x9c, 0xd6, 0x98, 0xa4, 0xa4, 0xf0, 0x92, 0xe6, 0x70, 0x7e,
    0x97, 0x51, 0x4c, 0x8d, 0x85, 0x76, 0xa3, 0x12, 0x17, 0x6c, 0x12, 0x8e, 0x76, 0xdd, 0x11, 0x0b, 0x18, 0xfa, 0xc4, 0x0c,
    0xee, 0xbf, 0x87, 0x5b, 0x47, 0x03, 0x0a, 0xf7, 0x18, 0x42, 0xcb, 0xb0, 0xcd, 0xef, 0xa2, 0xa9, 0x75, 0x30, 0xb6, 0x8a,
    0x19, 0x97, 0xce, 0x11, 0xd6, 0x6e, 0x34, 0xbc, 0x0a, 0xd0, 0x67, 0x7e, 0xdc, 0x69, 0x2a, 0x06, 0x39, 0x1b, 0x7e, 0xfa,
    0x89, 0xc5, 0xbe, 0xb1, 0x62, 0x1b, 0x21, 0xcd, 0x78, 0x99, 0xce, 0xe7, 0x3f, 0x47, 0xab, 0x0c, 0x72, 0xa5, 0x8a, 0x63,
    0xfe, 0x56, 0xe5, 0xf6, 0xa9, 0x8c, 0x28, 0xb2, 0x47, 0x22, 0x41, 0x61, 0x6c, 0xaa, 0xbd, 0x44, 0x1d, 0x8d, 0x04, 0xbc,
    0x54, 0xc5, 0x8d, 0xc0, 0xee, 0x49, 0xbc, 0x9c, 0x12, 0x8d, 0x16, 0xd0, 0xb2, 0x84, 0x7e, 0x7a, 0xb6, 0xdb, 0x4e, 0xe8,
    0xcb, 0x63, 0xc5, 0xb2, 0x6c, 0xfe, 0x20, 0x8d, 0xb4, 0x92, 0x11, 0xd0, 0x9f, 0xcb, 0x34, 0xbf, 0x5a, 0x11, 0x64, 0xae,
    0x05, 0x85, 0x35, 0x7b, 0xb5, 0xa0, 0x0b, 0x93, 0x8f, 0xad, 0xcc, 0x28, 0x65, 0xe3, 0x2f, 0x09, 0xff, 0xa2, 0xe0, 0x70,
    0xbd, 0xfc, 0x57, 0x6e, 0x87, 0x5f, 0x56, 0xd8, 0x37, 0xea, 0xe0, 0x09, 0x4f, 0x44, 0xc6, 0xa3, 0x5b, 0x48, 0x0e, 0x53,
    0x8a, 0x04, 0xac, 0x53, 0x86, 0xaf, 0xbf, 0xbc, 0xd8, 0x2e, 0x44, 0xa0, 0x85, 0x10, 0xce, 0xca, 0xfc, 0xad, 0x1b, 0xce,
    0x78, 0x3f, 0x5e, 0xe7, 0x5e, 0x08, 0x2c, 0xd1, 0xcb, 0x1a, 0xbf, 0x30, 0x67, 0xcd, 0xd3, 0x89, 0x58, 0x70, 0xb0, 0xe1,
    0xde, 0x5e, 0xf0, 0x39, 0xcc, 0xb9, 0xc1, 0xa9, 0xa6, 0x8e, 0x82, 0xae, 0xcc, 0x73, 0xc5, 0x78, 0x36, 0xff, 0x60, 0x10,
    0x89, 0x65, 0x4a, 0xb1, 0xe0, 0x10, 0x3e, 0x81, 0x78, 0xb4, 0xd9, 0x85, 0x59, 0x4f, 0xef, 0x25, 0x30, 0xd7, 0xc7, 0x83,
    0xe1, 0xaf, 0x08, 0x01, 0x4b, 0x5d, 0xec, 0xdc, 0xb5, 0x5b, 0xe7, 0xc5, 0xf9, 0x0b, 0xcd, 0xa5, 0x6e, 0xb2, 0x2b, 0xc7,
    0xaf, 0x47, 0xee, 0x60, 0x54, 0x8d, 0x03, 0xad, 0x2f, 0x67, 0x56, 0xeb, 0x2a, 0xa3, 0xa9, 0x44, 0xd7, 0x09, 0x9d, 0xc0,
    0xe2, 0x9f, 0xe2, 0x76, 0xfe, 0x81, 0xee, 0x49, 0x36, 0x37, 0x14, 0x47, 0x65, 0xf8, 0x2b, 0x2c, 0x75, 0x71, 0xe8, 0xb0,
    0xa2, 0x69, 0x2e, 0x03, 0x6a, 0x39, 0xd0, 0x2f, 0x72, 0xc4, 0xb6, 0x1b, 0x07, 0xb8, 0x09, 0x60, 0x19, 0xc9, 0x9e, 0xf2,
    0x38, 0xa6, 0x0e, 0x79, 0xfe, 0x01, 0x2c, 0x85, 0xca, 0xf4, 0x97, 0x37, 0x6f, 0x55, 0x03, 0xb6, 0xbb, 0xb0, 0x87, 0x99,
    0x2b, 0xb5, 0xcb, 0x92, 0xbb, 0x6e, 0xbc, 0xea, 0xdd, 0x12, 0x91, 0xb4, 0xd4, 0x64, 0x36, 0x87, 0xbb, 0xa7, 0x05, 0x56,
    0x25, 0x33, 0x9a, 0xab, 0xdd, 0x5b, 0x34, 0x57, 0x34, 0x13, 0x5d, 0x51, 0x4d, 0x1b, 0x15, 0x46, 0x41, 0xd7, 0x6a, 0xd8,
    0x60, 0xb3, 0x8f, 0x45, 0x8e, 0x42, 0x80, 0x6d, 0x14, 0xa7, 0x13, 0xbf, 0x63, 0x33, 0xf1, 0x8a, 0xc6, 0x7c, 0xa1, 0x19,
    0x14, 0xb5, 0x4c, 0x3f, 0x89, 0xba, 0x95, 0xc7, 0x8d, 0x0a, 0xdd, 0xc0, 0xf2, 0x8e, 0xe8, 0x44, 0x24, 0x43, 0x71, 0xad,
    0xa5, 0x75, 0x45, 0x36, 0xdb, 0x10, 0x57, 0x72, 0x22, 0x23, 0x17, 0x43, 0xcf, 0xc5, 0xeb, 0xd7, 0x54, 0xdd, 0x28, 0xf6,
    0xf8, 0x87, 0xa3, 0x5b, 0x97, 0xdf, 0x66, 0x58, 0x8e, 0x96, 0xe8, 0xd0, 0xc5, 0x15, 0x00, 0x19, 0x92, 0xc0, 0xb8, 0x20,
    0x3e, 0x7c, 0xf1, 0xcd, 0x09, 0x2a, 0x0e, 0xdc, 0x9d, 0x1d, 0x7f, 0xb3, 0x79, 0xdb, 0xe2, 0xdc, 0xa0, 0x38, 0x3f, 0xd5,
    0x32, 0x11, 0xa8, 0x33, 0xbf, 0x10, 0xf5, 0x46, 0xed, 0x6e, 0x50, 0xbb, 0x3f, 0x7c, 0x4b, 0x27, 0x2c, 0xfe, 0x54, 0x29,
    0x96, 0x49, 0x26, 0xde, 0xf1, 0xe6, 0x12, 0x9c, 0x3d, 0xfe, 0xfe, 0x64, 0xf3, 0x4b, 0x76, 0x86, 0x11, 0xb6, 0x17, 0x9e,
    0x50, 0xb5, 0x64, 0x68, 0xed, 0xb1, 0x74, 0xa8, 0x92, 0x1b, 0x1a, 0x44, 0x8f, 0x77, 0x43, 0x33, 0xfe, 0xa8, 0xb7, 0x32,
    0x6b, 0xad, 0xb6, 0xbd, 0xc8, 0x65, 0x6e, 0x1e, 0xcf, 0x3f, 0x4c, 0x28, 0x3e, 0x08, 0xf3, 0x26, 0x17, 0x7a, 0x79, 0x3b,
    0xbc, 0xce, 0x10, 0xa2, 0x61, 0x8b, 0x0c, 0x35, 0x9d, 0xd2, 0xaa, 0xff, 0x57, 0x5b, 0xf0, 0x26, 0xe7, 0x70, 0x96, 0x97,
    0xb4, 0x4a, 0xa8, 0x84, 0xb9, 0xb1, 0x4e, 0xf3, 0xf0, 0xc1, 0xe8, 0x4e, 0xa3, 0x1b, 0x66, 0x1b, 0xb4, 0xeb, 0x91, 0xe4,
    0x13, 0x95, 0x72, 0x69, 0x3a, 0x76, 0x0a, 0xcb, 0xc7, 0x9f, 0xde, 0x41, 0xfd, 0x64, 0xc5, 0x0f, 0x18, 0x11, 0xed, 0x53,
    0xab, 0xee, 0x2f, 0x3a, 0x30, 0x19, 0xab, 0x16, 0x99, 0x32, 0xd2, 0x05, 0x64, 0x77, 0x1e, 0xa9, 0xf4, 0x84, 0xa7, 0xf2,
    0x9d, 0x1b, 0x7b, 0x5a, 0x3a, 0xde, 0x44, 0x68, 0x8c, 0xf9, 0x0c, 0x36, 0x7f, 0x41, 0xc3, 0xc2, 0xfe, 0xb2, 0xd3, 0x67,
    0x3a, 0xd6, 0x5d, 0x79, 0xf8, 0xdc, 0xbd, 0x51, 0x70, 0x07, 0x3e, 0xe7, 0x34, 0xed, 0xab, 0x0f, 0x7e, 0x28, 0x45, 0x14,
    0x61, 0x79, 0x59, 0x97, 0xb0, 0x64, 0x4a, 0xe9, 0xcf, 0x8d, 0xba, 0xcc, 0x2a, 0x2f, 0xa4, 0x71, 0x09, 0xc9, 0x0f, 0x2b,
    0xd9, 0xc5, 0xfc, 0x67, 0x7a, 0xbe, 0x36, 0x86, 0x14, 0xe9, 0x4c, 0x22, 0x61, 0x3c, 0xa6, 0x4b, 0xd7, 0x01, 0x64, 0xc1,
    0xc3, 0xad, 0x67, 0x8f, 0x12, 0xbd, 0x9d, 0x95, 0x11, 0xc5, 0xf7, 0xdb, 0x0e, 0x20, 0x1b, 0xa8, 0xa3, 0xef, 0xe9, 0x90,
    0x44, 0xd3, 0xb1, 0x64, 0x43, 0x93, 0x88, 0xb8, 0x74, 0x8e, 0x15, 0xdf, 0x30, 0x92, 0xbc, 0x66, 0x5d, 0xdc, 0x19, 0xf5,
    0xf5, 0xb3, 0x5d, 0x97, 0x58, 0x78, 0x3c, 0xab, 0x87, 0xa5, 0xcb, 0xce, 0x79, 0x1b, 0x21, 0xce, 0xc3, 0x8e, 0xce, 0xdc,
    0x95, 0x6c, 0xaf, 0x6c, 0x37, 0x17, 0x4f, 0x77, 0xdb, 0x6b, 0xa0, 0x53, 0x75, 0x93, 0xcf, 0xdb, 0xcf, 0x64, 0x6b, 0x4c,
    0xa4, 0xfb, 0xe2, 0x96, 0xf1, 0xd8, 0x0a, 0x37, 0x12, 0xfd, 0xd8, 0x98, 0xce, 0x56, 0x6a, 0xc8, 0x96, 0x9c, 0x29, 0x2f,
    0x8c, 0x61, 0xd7, 0x1c, 0x2a, 0xd7, 0x15, 0x41, 0x3d, 0x10, 0x77, 0x1f, 0xc2, 0xc0, 0xc8, 0xdc, 0xb5, 0x95, 0xd2, 0x57,
    0x6b, 0x98, 0xaf, 0x96, 0xad, 0xf8, 0x7a, 0x88, 0x67, 0x72, 0xe0, 0x49, 0xf7, 0x5f, 0x19, 0x52, 0x46, 0xa4, 0x2e, 0xd3,
    0x58, 0x71, 0xea, 0xb0, 0xca, 0xda, 0xae, 0xd7, 0x06, 0xa8, 0x18, 0x92, 0x57, 0xa4, 0x91, 0x87, 0xee, 0x5a, 0x7c, 0xa8,
    0x73, 0x30, 0xe0, 0xcb, 0x95, 0x1f, 0xaa, 0x4c, 0x7e, 0x86, 0xe6, 0x0b, 0x34, 0xb4, 0x08, 0x74, 0xad, 0x16, 0x59, 0xad,
    0xed, 0xe5, 0xad, 0x46, 0xec, 0x69, 0xc4, 0x0d, 0x12, 0xed, 0xbc, 0x74, 0x60, 0xc5, 0x15, 0x36, 0x55, 0xf0, 0x82, 0xd9,
    0xb8, 0xd8, 0x99, 0x4b, 0xe3, 0x72, 0x37, 0x4d, 0x89, 0x62, 0x17, 0x87, 0xe9, 0x8b, 0xa7, 0xd8, 0x08, 0xe7, 0x92, 0x05,
    0x4a, 0xcd, 0x46, 0x3b, 0xc6, 0xb6, 0x3d, 0x12, 0x56, 0xa3, 0xc5, 0xe4, 0x73, 0x54, 0x50, 0x22, 0x8e, 0x8e, 0x8a, 0xbb,
    0xea, 0xb3, 0x28, 0xe6, 0x19, 0x5d, 0xea, 0x88, 0xb5, 0xd9, 0x15, 0x96, 0xd3, 0xf9, 0x5b, 0x06, 0xff, 0x45, 0xc4, 0x6d,
    0x8f, 0x98, 0x0d, 0x97, 0x9a, 0xbe, 0xe7, 0xc1, 0x65, 0xe1, 0x33, 0x9e, 0xe5, 0x9f, 0xc4, 0x00, 0xce, 0x17, 0xd0, 0x27,
    0x95, 0xfb, 0x32, 0x77, 0x26, 0xeb, 0xa2, 0x8d, 0x72, 0xb5, 0x10, 0xcd, 0x60, 0xe9, 0x91, 0x8e, 0xf7, 0x64, 0x08, 0x03,
    0xd8, 0x62, 0x4e, 0x49, 0x9a, 0xa6, 0x4e, 0xc5, 0x77, 0x4d, 0x91, 0x3b, 0x83, 0x2a, 0x4f, 0xfb, 0x05, 0xdb, 0xd9, 0xa6,
    0x9e, 0x2a, 0xa7, 0x93, 0x2c, 0xca, 0x84, 0xa2, 0x79, 0xf2, 0x8e, 0xed, 0x01, 0xff, 0xcb, 0xbf, 0xd8, 0x59, 0x1f, 0x9d,
    0xe4, 0xda, 0x7d, 0x6b, 0x8b, 0xe5, 0x95, 0xc0, 0x0a, 0x71, 0xb4, 0xfb, 0xfe, 0x46, 0x77, 0x8c, 0x51, 0x17, 0xdc, 0x7d,
    0xb9, 0xb3, 0xd6, 0x48, 0xd0, 0x15, 0xc8, 0x49, 0x63, 0xcd, 0x12, 0x67, 0x74, 0x7a, 0xfd, 0x13, 0xa0, 0x6e, 0x81, 0xc9,
    0xcb, 0x77, 0xeb, 0x6f, 0x5d, 0xe8, 0x81, 0x3e, 0x17, 0xa4, 0xcf, 0x08, 0x7d, 0x7a, 0xc2, 0xce, 0xbb, 0x6f, 0x2d, 0xff,
    0x07, 0xac, 0xae, 0xcc, 0x2f, 0x7c, 0x29, 0x00, 0x00,
};

// app.js: 20556 bytes, 6910 compactado
const uint8_t kWebAsset1[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x03, 0x9d, 0x5b, 0xdd, 0x72, 0xdc, 0xc6, 0x95, 0xbe, 0xe7, 0x53,
    0xb4, 0x51, 0xda, 0x04, 0x63, 0x0f, 0x31, 0x1c, 0x52, 0xbf, 0xa4, 0x64, 0x17, 0x25, 0xd1, 0x91, 0x2a, 0x94, 0xc8, 0x15,
    0x29, 0xc5, 0x29, 0x9a, 0xa1, 0x9b, 0x40, 0xcf, 0x0c, 0x44, 0x0c, 0x80, 0x00, 0x18, 0x72, 0x68, 0x9a, 0x5b, 0xb9, 0xca,
    0x75, 0x36, 0xbb, 0x2f, 0xe0, 0xda, 0xaa, 0xdd, 0xda, 0xbd, 0x4a, 0x55, 0x2a, 0x2f, 0x10, 0xbd, 0x89, 0x9f, 0x64, 0xbf,
    0x73, 0x4e, 0x37, 0x80, 0xf9, 0x21, 0x25, 0x3b, 0xe5, 0x50, 0x83, 0xee, 0xd3, 0xdd, 0xa7, 0x4f, 0x9f, 0xf3, 0x9d, 0x9f,
    0x06, 0xe2, 0x71, 0x9e, 0x15, 0x95, 0xfa, 0x5c, 0xe9, 0x52, 0xed, 0xab, 0x41, 0x91, 0x8d, 0x95, 0xd7, 0xcb, 0x8b, 0xac,
    0xca, 0xc2, 0x2c, 0xc9, 0x82, 0xf7, 0xa5, 0xb7, 0xb5, 0x12, 0x66, 0x69, 0x59, 0xa9, 0x97, 0xaf, 0x0f, 0x77, 0xde, 0xbc,
    0xdb, 0xde, 0xdd, 0x3b, 0x79, 0x75, 0xa0, 0x9e, 0xa8, 0xfb, 0x6b, 0x5b, 0xaa, 0xd7, 0x53, 0x95, 0x49, 0xcc, 0xd8, 0x54,
    0x45, 0xac, 0xd5, 0xbf, 0xf5, 0xef, 0xab, 0x73, 0xf3, 0xbd, 0x29, 0x15, 0xa6, 0x54, 0xa5, 0x19, 0x4e, 0xd2, 0x28, 0xb3,
    0x83, 0x77, 0x5e, 0x63, 0xc8, 0x67, 0xbd, 0x3f, 0xe4, 0x55, 0x2f, 0x0e, 0x2a, 0x53, 0x56, 0x7e, 0xaa, 0xcf, 0xe3, 0xa1,
    0xae, 0xb2, 0x22, 0x48, 0x74, 0x3a, 0x9c, 0xe8, 0xa1, 0x51, 0x3f, 0xfc, 0xa0, 0xbc, 0xbc, 0xf2, 0x3a, 0x6e, 0xc5, 0xc3,
    0x6f, 0x30, 0xe8, 0x8a, 0x1e, 0x4c, 0x58, 0xe9, 0x28, 0xdb, 0x54, 0x47, 0xde, 0x33, 0xf7, 0x10, 0x78, 0x5d, 0x45, 0x4f,
    0xf4, 0x68, 0xa2, 0xc0, 0x3b, 0xee, 0xae, 0x94, 0x66, 0xfc, 0xc6, 0x94, 0x79, 0x56, 0x56, 0x9a, 0x48, 0x0f, 0xcc, 0x58,
    0x15, 0xf6, 0x59, 0x45, 0x99, 0xc2, 0x3c, 0x55, 0x91, 0x25, 0x26, 0x50, 0x3b, 0x89, 0x51, 0x3a, 0x4e, 0x23, 0xad, 0xc0,
    0xc9, 0x87, 0x1f, 0x55, 0x02, 0x4e, 0x40, 0x60, 0xd4, 0x79, 0x16, 0x7e, 0xf8, 0x3f, 0xdb, 0x98, 0x6a, 0x8c, 0x8e, 0x8c,
    0x8a, 0xb0, 0xc3, 0xaf, 0xbc, 0xee, 0x8a, 0xf7, 0x3a, 0x53, 0x3a, 0x2d, 0x2f, 0x4c, 0x21, 0x62, 0xaa, 0x46, 0xc6, 0x4d,
    0x99, 0x98, 0x22, 0x50, 0x2f, 0x4b, 0x15, 0x57, 0xaa, 0xac, 0xe2, 0x24, 0x51, 0x59, 0xda, 0x05, 0x6d, 0xa4, 0x74, 0x61,
    0xd4, 0x65, 0x36, 0xc1, 0x33, 0xfa, 0x4a, 0x95, 0x9a, 0xea, 0x22, 0x2b, 0xce, 0xbe, 0x22, 0x66, 0x53, 0x9d, 0x7d, 0xad,
    0x93, 0x6c, 0x42, 0x9c, 0xbe, 0xfe, 0xf0, 0x5f, 0xcc, 0x1e, 0xc9, 0x2c, 0x56, 0x03, 0x9d, 0xe8, 0x02, 0x8f, 0x63, 0xd5,
    0xf0, 0xbc, 0xa9, 0x64, 0xbb, 0x93, 0x24, 0x52, 0x69, 0x56, 0x81, 0x33, 0x1d, 0x8e, 0xe6, 0x58, 0x00, 0x0d, 0xe6, 0xcd,
    0x4d, 0x31, 0x88, 0x13, 0x9a, 0x75, 0x9f, 0x7f, 0xf1, 0xc0, 0xfd, 0x22, 0xc3, 0x4f, 0xc3, 0x04, 0x91, 0x29, 0x65, 0xbf,
    0x44, 0xf3, 0xdc, 0x3d, 0x10, 0xd5, 0xde, 0x60, 0x40, 0x04, 0x26, 0x3d, 0x8f, 0x59, 0x80, 0x8a, 0x7f, 0x51, 0x0f, 0x4e,
    0x33, 0x8d, 0x4a, 0x96, 0xb1, 0x4e, 0xce, 0x79, 0xe4, 0x01, 0xfd, 0x50, 0xbc, 0xfe, 0xc0, 0x14, 0x31, 0x0e, 0x44, 0xbd,
    0xca, 0x20, 0xc4, 0xb7, 0x07, 0x4f, 0xc1, 0x21, 0xba, 0xce, 0x35, 0x49, 0x39, 0x53, 0xa5, 0x8e, 0x0b, 0x08, 0xb1, 0xac,
    0x8c, 0x1a, 0x67, 0xf6, 0xdc, 0x0e, 0xf4, 0xb9, 0x89, 0x58, 0x42, 0xe7, 0x18, 0x3b, 0x88, 0x71, 0x80, 0x6a, 0x1b, 0xe2,
    0xb9, 0xe0, 0xe1, 0x20, 0xc3, 0xc8, 0x3c, 0x4f, 0x62, 0xe8, 0xd2, 0xc5, 0xc8, 0xa4, 0x2c, 0xc3, 0xc4, 0x60, 0x10, 0xb6,
    0x1c, 0x97, 0x4c, 0xc0, 0x27, 0x1e, 0xc5, 0x58, 0xdb, 0xa4, 0x95, 0x21, 0x8e, 0xf6, 0x6a, 0x69, 0x29, 0xe8, 0x53, 0x11,
    0x61, 0x8c, 0x4e, 0x86, 0x99, 0xaa, 0x89, 0x48, 0x09, 0x78, 0x4b, 0x96, 0x8b, 0xc3, 0x19, 0xf1, 0xe1, 0xe8, 0x32, 0x1c,
    0xb8, 0x2a, 0x33, 0xe8, 0xf3, 0x28, 0x4e, 0x87, 0x34, 0x50, 0x46, 0xca, 0x81, 0x5f, 0x8c, 0x74, 0xa5, 0x2e, 0x60, 0x27,
    0x10, 0x46, 0x15, 0xd8, 0x33, 0x64, 0x31, 0x34, 0x87, 0x58, 0xda, 0x47, 0x9a, 0xfe, 0x35, 0xce, 0xa9, 0xa4, 0x8d, 0xca,
    0xc1, 0x54, 0x85, 0x3e, 0xb7, 0x52, 0x2f, 0x4c, 0x38, 0x29, 0xf9, 0xb7, 0x56, 0xdc, 0xac, 0x7c, 0x12, 0x8d, 0x02, 0x03,
    0xa9, 0x89, 0xb3, 0x4e, 0x5b, 0x2d, 0x35, 0xa9, 0xab, 0x56, 0xe5, 0x87, 0xbf, 0x2b, 0x7b, 0x72, 0x10, 0x6f, 0x4b, 0x2f,
    0x48, 0x67, 0xa0, 0x65, 0x07, 0x7d, 0xf5, 0x85, 0x3a, 0x58, 0xc7, 0x9f, 0xed, 0x3e, 0xdb, 0xdf, 0xba, 0x2a, 0x03, 0xd2,
    0xda, 0xc2, 0x0c, 0x26, 0x25, 0xf1, 0x40, 0xca, 0x92, 0x64, 0xe1, 0x99, 0xf2, 0xab, 0x6c, 0x52, 0xa4, 0x7a, 0x4c, 0x1b,
    0x23, 0x49, 0x76, 0x14, 0x44, 0x9a, 0xa5, 0xd0, 0xe0, 0x0a, 0xff, 0x24, 0x97, 0xaa, 0x42, 0x37, 0x5a, 0x06, 0x03, 0xd2,
    0xdb, 0x79, 0x1d, 0x1b, 0x65, 0x50, 0xc1, 0x99, 0xd5, 0x06, 0x6e, 0x35, 0x36, 0xc1, 0x74, 0xa4, 0xf7, 0x8b, 0x78, 0x6c,
    0xe2, 0x82, 0xb7, 0x8a, 0x71, 0x7f, 0x9c, 0xe0, 0x34, 0x15, 0xf7, 0xa8, 0x5c, 0x47, 0x05, 0xc9, 0x29, 0xb2, 0xc6, 0x95,
    0x5b, 0x52, 0xe5, 0xeb, 0x30, 0x1e, 0xeb, 0x0e, 0x9f, 0x4b, 0x38, 0x02, 0x22, 0x18, 0x5e, 0x39, 0x32, 0x03, 0x3d, 0x49,
    0x2a, 0x67, 0x39, 0x18, 0x5f, 0x96, 0xf8, 0x11, 0xa9, 0x41, 0x5c, 0x00, 0x21, 0x7c, 0x7d, 0x9a, 0x9d, 0x9b, 0x0e, 0x2f,
    0x0d, 0x36, 0xf4, 0xd7, 0x3a, 0x9e, 0xb2, 0xea, 0x6e, 0x27, 0xc3, 0xc9, 0x98, 0x54, 0x10, 0xbc, 0x89, 0x30, 0xa9, 0x9b,
    0x96, 0x1d, 0x10, 0x89, 0xf2, 0x23, 0x73, 0x9a, 0x4d, 0xd2, 0xd0, 0xa8, 0x35, 0xf0, 0xd6, 0x5f, 0xc3, 0xff, 0xba, 0x84,
    0x65, 0x5a, 0x9e, 0xd7, 0xd7, 0x84, 0x93, 0x6d, 0x9a, 0x02, 0xec, 0x93, 0x80, 0x26, 0x90, 0xce, 0x40, 0x15, 0xcc, 0x5a,
    0x7b, 0x78, 0x95, 0xb9, 0xf1, 0x65, 0x58, 0x18, 0x28, 0xab, 0x34, 0xf1, 0x14, 0x4e, 0x22, 0x6f, 0x26, 0xf1, 0x98, 0xd8,
    0x7a, 0x5b, 0xd2, 0x96, 0xd4, 0x43, 0xac, 0x71, 0x7f, 0x43, 0x85, 0xba, 0xd0, 0x00, 0x2f, 0x60, 0x14, 0xc6, 0x02, 0xac,
    0x74, 0x88, 0x23, 0x11, 0xd5, 0x24, 0xc2, 0x87, 0x34, 0x0f, 0x91, 0x8d, 0x2c, 0x1d, 0xc8, 0x70, 0xf4, 0x3a, 0x24, 0xb2,
    0x96, 0xb8, 0xf7, 0xce, 0x04, 0xed, 0x48, 0xbe, 0x10, 0x77, 0xc8, 0x3a, 0xf3, 0x8e, 0xac, 0x0f, 0xdb, 0xcd, 0x8b, 0x0f,
    0x7f, 0x9f, 0x42, 0xb2, 0x84, 0xcc, 0x8a, 0x4e, 0x02, 0x63, 0x0b, 0xc0, 0x4b, 0x3a, 0x6b, 0x90, 0xfb, 0x4e, 0xae, 0x22,
    0xfb, 0x88, 0x95, 0xc1, 0x99, 0x20, 0x1d, 0x44, 0x6a, 0xa6, 0x95, 0xaa, 0x70, 0x58, 0x6c, 0x8b, 0x64, 0x4d, 0xc5, 0x9c,
    0x2d, 0x9a, 0x42, 0x4e, 0x7c, 0x87, 0xff, 0xa5, 0x49, 0xe9, 0x97, 0x45, 0xa5, 0x92, 0xe0, 0x36, 0x9b, 0xb3, 0x52, 0x39,
    0x98, 0xc2, 0xc4, 0x69, 0x1c, 0xc6, 0x00, 0x83, 0x8c, 0xb6, 0xc7, 0x86, 0x90, 0x66, 0xc5, 0x58, 0x27, 0x81, 0xda, 0x27,
    0x24, 0x18, 0x18, 0x92, 0x00, 0x51, 0x63, 0x3b, 0x1f, 0x7e, 0x1c, 0xc6, 0xa9, 0x5e, 0x66, 0xbe, 0xe0, 0xa5, 0x20, 0x9a,
    0xa2, 0x22, 0xdb, 0x8d, 0x53, 0x3b, 0x89, 0x30, 0xa8, 0x7e, 0x0f, 0xae, 0x43, 0x9d, 0xaa, 0x30, 0xc9, 0x4a, 0x8b, 0x22,
    0x39, 0x7c, 0x8e, 0x68, 0x8e, 0x3e, 0x2d, 0xe2, 0x50, 0x03, 0x2f, 0xe1, 0xb2, 0xc4, 0x77, 0xbc, 0xcb, 0x12, 0xcc, 0x04,
    0x4b, 0x00, 0x33, 0xc0, 0xb0, 0x5a, 0x6d, 0xc1, 0xcd, 0x87, 0x1f, 0x99, 0xfa, 0x2b, 0xc5, 0xf8, 0x8a, 0x33, 0x29, 0xcc,
    0x58, 0xe7, 0x86, 0xed, 0x29, 0x2b, 0x55, 0xa3, 0xeb, 0x4e, 0xc7, 0x4b, 0xc3, 0x63, 0x35, 0xd6, 0x83, 0xcd, 0x8b, 0x55,
    0xc2, 0x4f, 0x99, 0x4a, 0x19, 0xa0, 0xdf, 0xa5, 0x60, 0x0d, 0x8e, 0x7a, 0x80, 0x43, 0xce, 0x8a, 0x4b, 0xa7, 0xf3, 0x25,
    0x56, 0x10, 0xd8, 0x76, 0x6b, 0x94, 0x8c, 0x98, 0x72, 0x1a, 0x73, 0xe6, 0x70, 0x41, 0x5e, 0xe7, 0x14, 0x22, 0x2d, 0x74,
    0x69, 0xbd, 0xa1, 0xdd, 0xd5, 0x01, 0xe3, 0x03, 0xdb, 0xc4, 0x90, 0x4c, 0xc0, 0xe1, 0x05, 0x09, 0x4a, 0xf9, 0x07, 0xeb,
    0x1d, 0x87, 0x16, 0x6d, 0x58, 0xe9, 0x2a, 0x52, 0xc7, 0xea, 0xc3, 0xff, 0x42, 0xb5, 0x61, 0xd9, 0x8a, 0x5c, 0x69, 0x5c,
    0x96, 0x38, 0x18, 0x28, 0x17, 0x34, 0x10, 0x64, 0x26, 0x34, 0x81, 0x78, 0xc5, 0x0b, 0x8b, 0x09, 0xcd, 0x8c, 0x0b, 0xb0,
    0xe1, 0x30, 0xa2, 0x0b, 0x46, 0x69, 0xbf, 0x76, 0xda, 0x3d, 0x50, 0x15, 0x17, 0x31, 0x0e, 0x04, 0x3e, 0x8d, 0xc5, 0x30,
    0x82, 0xce, 0x99, 0x54, 0x94, 0x3b, 0xcc, 0xf2, 0xd8, 0x02, 0xe6, 0x53, 0x1d, 0x9e, 0x4d, 0x72, 0x65, 0x5b, 0xf8, 0xf4,
    0x5b, 0x4d, 0x76, 0xc3, 0xfc, 0xf3, 0x5d, 0x16, 0x9a, 0xd6, 0x08, 0xda, 0x93, 0x46, 0x88, 0xa3, 0xf4, 0x29, 0xec, 0x3e,
    0xeb, 0xaa, 0xf7, 0xd0, 0xb8, 0x12, 0x1e, 0x3d, 0x8c, 0xb3, 0x94, 0x27, 0xe7, 0x51, 0xd6, 0xdb, 0xe2, 0x08, 0x27, 0x1c,
    0x29, 0x98, 0x64, 0x02, 0x1f, 0xdc, 0x5e, 0x07, 0xfa, 0x12, 0xcb, 0xae, 0x4e, 0xb3, 0x29, 0x24, 0x9d, 0x64, 0x17, 0x5d,
    0x99, 0xa8, 0x22, 0x70, 0xc5, 0x2c, 0x97, 0xe4, 0xfe, 0x69, 0x7b, 0x64, 0x21, 0x85, 0xca, 0x47, 0x88, 0x54, 0x7e, 0x5d,
    0xf2, 0x9c, 0xc2, 0x9e, 0x2e, 0x0a, 0x33, 0x9c, 0xdb, 0x90, 0x6b, 0x0b, 0x14, 0x42, 0x19, 0x60, 0x9a, 0x26, 0x8f, 0x9a,
    0xc4, 0x6c, 0xa8, 0x63, 0x45, 0xce, 0x85, 0x6c, 0xb5, 0x15, 0xbb, 0xb4, 0x58, 0x4a, 0x32, 0x1d, 0x91, 0xa5, 0x3e, 0x1b,
    0x19, 0xa0, 0x3a, 0x16, 0x27, 0xed, 0xc0, 0x60, 0x3c, 0x1c, 0xb0, 0xab, 0xcc, 0xda, 0xf1, 0x09, 0xb1, 0x70, 0xca, 0x03,
    0x1d, 0x18, 0xb9, 0x9d, 0xa5, 0xe7, 0x1f, 0x7e, 0x4c, 0xe2, 0xc8, 0x1a, 0xed, 0xcb, 0x14, 0x90, 0x17, 0x47, 0x4a, 0x68,
    0x37, 0x5d, 0xc8, 0x00, 0x4e, 0x5d, 0x08, 0xb6, 0x9d, 0xc0, 0xf8, 0xf5, 0x87, 0xff, 0xf9, 0xf0, 0x0f, 0x60, 0x43, 0xdd,
    0xa5, 0x4b, 0x89, 0xc8, 0x18, 0x3f, 0xd0, 0x1e, 0x53, 0x7b, 0x54, 0x47, 0x66, 0x50, 0x3a, 0x1e, 0xcc, 0x31, 0x82, 0x7b,
    0x6c, 0xf6, 0xc5, 0x6e, 0x10, 0x26, 0xba, 0x61, 0x23, 0x48, 0x8e, 0x84, 0xdc, 0x9c, 0x07, 0x7a, 0xc0, 0x50, 0x65, 0x36,
    0xe7, 0xd5, 0x2a, 0x84, 0xba, 0x8f, 0xe0, 0xb3, 0x37, 0x18, 0x9a, 0xf8, 0x88, 0x60, 0x74, 0xd9, 0x85, 0x2c, 0x9a, 0x91,
    0x49, 0x9a, 0x5d, 0x13, 0xc3, 0xa1, 0x89, 0x57, 0xe0, 0x68, 0x25, 0xc6, 0xe2, 0xc4, 0x3e, 0x6c, 0x72, 0xc8, 0x3e, 0x59,
    0x2b, 0x28, 0x3a, 0x0c, 0x15, 0x1e, 0x03, 0x47, 0x30, 0xbe, 0xa0, 0xa8, 0x6d, 0xac, 0xe3, 0x92, 0xe3, 0x98, 0x4d, 0xd1,
    0x79, 0x50, 0x08, 0x71, 0xc6, 0xf6, 0x42, 0xce, 0xaa, 0x06, 0x21, 0x17, 0x38, 0x98, 0x8a, 0xa0, 0xa7, 0x24, 0x65, 0x32,
    0x12, 0x32, 0x68, 0x8a, 0x69, 0x48, 0xfd, 0xed, 0xb4, 0x9b, 0xb5, 0xa2, 0x63, 0xf6, 0x8b, 0x22, 0xae, 0x2a, 0xf8, 0x0b,
    0x78, 0x30, 0xc2, 0x52, 0x33, 0x96, 0x33, 0xba, 0x24, 0xa3, 0x66, 0x44, 0xdf, 0x7b, 0xf6, 0x5c, 0x3d, 0xe5, 0x47, 0xd8,
    0x62, 0x4c, 0xac, 0x44, 0x71, 0x61, 0xac, 0xe0, 0x33, 0x8e, 0x6b, 0x4b, 0x86, 0x00, 0x3d, 0x66, 0xff, 0x91, 0xc4, 0xe3,
    0xdc, 0x7c, 0x0f, 0xe7, 0x86, 0xf8, 0x3d, 0x3e, 0x8d, 0x09, 0x47, 0xb5, 0xda, 0x79, 0xb7, 0x27, 0xbe, 0xac, 0x3d, 0x5d,
    0x96, 0x42, 0xf8, 0x39, 0x66, 0x88, 0x29, 0x2a, 0xc2, 0xa4, 0x61, 0x05, 0x7b, 0x90, 0xc9, 0x14, 0xfc, 0x1a, 0x62, 0xad,
    0x14, 0x3b, 0xf2, 0x4f, 0x75, 0x4a, 0xff, 0x22, 0xee, 0x91, 0x69, 0xc0, 0xdf, 0xf3, 0x97, 0x6f, 0x76, 0x9e, 0x6d, 0xef,
    0x9d, 0x3c, 0x7f, 0xbb, 0xbf, 0xfb, 0xf2, 0xd9, 0xf6, 0xf3, 0x6d, 0x62, 0x35, 0x9a, 0x80, 0x13, 0xf6, 0x2c, 0x38, 0x33,
    0xc8, 0x0e, 0xa1, 0x35, 0x6d, 0x1e, 0x47, 0x02, 0xcf, 0x63, 0x99, 0x86, 0xb8, 0x5b, 0x8c, 0x65, 0x6a, 0xfd, 0x9b, 0xdf,
    0xee, 0x29, 0xb2, 0x7c, 0x75, 0xf0, 0xfa, 0xb7, 0x1d, 0xe2, 0x10, 0x98, 0x86, 0x13, 0xcc, 0x27, 0x15, 0x87, 0x58, 0x82,
    0x74, 0xd8, 0x5b, 0x8b, 0xc3, 0x36, 0x47, 0x3c, 0x9e, 0x54, 0x9e, 0x87, 0x83, 0xb3, 0xed, 0xc3, 0xed, 0x7f, 0x7d, 0xbb,
    0x53, 0x33, 0xb6, 0xc7, 0x8c, 0x65, 0x10, 0xf4, 0x69, 0x56, 0xb1, 0xc8, 0x2c, 0x5f, 0x19, 0xf3, 0x05, 0x48, 0xa8, 0x34,
    0xd9, 0xd9, 0x27, 0x30, 0x75, 0x3a, 0xa9, 0x2a, 0x12, 0xcf, 0x2c, 0x57, 0xba, 0xaa, 0x34, 0x85, 0x53, 0xb7, 0xb0, 0xe4,
    0x84, 0xb5, 0x73, 0xb2, 0xbd, 0xbb, 0xfd, 0x6e, 0xfb, 0xf5, 0x33, 0x91, 0x56, 0x2d, 0x90, 0x34, 0x6b, 0xb8, 0x33, 0x74,
    0x5a, 0x08, 0xfd, 0xcf, 0x75, 0x1a, 0x72, 0xd0, 0xdd, 0xec, 0x1a, 0xff, 0x81, 0x6a, 0x54, 0xf3, 0x41, 0x4b, 0x24, 0xe4,
    0x3c, 0x9a, 0x80, 0x7f, 0x5b, 0x14, 0xe4, 0xc8, 0x93, 0x47, 0x51, 0x18, 0x9a, 0x05, 0x4e, 0x25, 0x3e, 0xa7, 0x40, 0x8b,
    0x5d, 0x09, 0x0d, 0xb8, 0x76, 0xf9, 0xd5, 0x8b, 0xc3, 0x57, 0xbb, 0x27, 0x9c, 0x99, 0x5d, 0xad, 0x50, 0x16, 0xa8, 0x91,
    0x36, 0x40, 0xa1, 0xe3, 0x3a, 0x51, 0x01, 0xc4, 0xc0, 0xdb, 0x02, 0xd4, 0xe0, 0x9b, 0x2f, 0xc8, 0x7d, 0xfe, 0xba, 0x02,
    0x3c, 0x5e, 0xa4, 0x84, 0x3c, 0x0a, 0x56, 0x90, 0x01, 0xab, 0x15, 0x7b, 0xa8, 0x40, 0x7d, 0x8d, 0x67, 0xc1, 0x0c, 0xa0,
    0x3c, 0x77, 0x3c, 0x2e, 0x61, 0xa6, 0xe9, 0xf0, 0xcb, 0x51, 0x55, 0xe5, 0x9b, 0xbd, 0x5e, 0xff, 0xd1, 0x7a, 0xd0, 0xbf,
    0xff, 0x30, 0xb8, 0x1b, 0xf4, 0x1f, 0xf7, 0x6c, 0x57, 0x8d, 0xa9, 0xb0, 0x59, 0xb8, 0x49, 0xe5, 0x3f, 0x1b, 0xc1, 0x6c,
    0xe0, 0x7e, 0x60, 0xf2, 0xba, 0x88, 0x7f, 0xfa, 0xd3, 0x7f, 0x93, 0xee, 0xae, 0x90, 0x1b, 0x05, 0x6b, 0xaf, 0x85, 0x2b,
    0xec, 0xca, 0xa6, 0x84, 0x1c, 0x52, 0xb8, 0x24, 0x10, 0x56, 0x05, 0x7a, 0xaf, 0x2b, 0xde, 0xf7, 0xb0, 0xa1, 0xaf, 0xbd,
    0xa4, 0xe7, 0xe2, 0x53, 0x78, 0x73, 0x9d, 0x6d, 0x8a, 0xf1, 0xba, 0xad, 0x4a, 0xe2, 0x86, 0x50, 0xb9, 0x9c, 0x09, 0x3c,
    0x6b, 0x0f, 0xfb, 0x38, 0x04, 0x00, 0x7d, 0xc9, 0x52, 0xc7, 0x7e, 0xcb, 0xc7, 0x3d, 0x7e, 0x26, 0xf4, 0xe5, 0x88, 0x10,
    0xf0, 0x0b, 0xbc, 0x9d, 0xa4, 0x1c, 0x61, 0xb3, 0x8a, 0x58, 0x34, 0x08, 0xdc, 0xaa, 0x48, 0x07, 0x00, 0x42, 0xde, 0x47,
    0xa2, 0xba, 0x9f, 0x17, 0x77, 0x21, 0x69, 0x72, 0x51, 0x43, 0x21, 0x11, 0x05, 0xf9, 0x7f, 0x4a, 0x44, 0x69, 0x59, 0x0e,
    0x06, 0x0b, 0x0e, 0x0c, 0x37, 0x1d, 0x32, 0xb7, 0x84, 0xa1, 0xce, 0x59, 0x65, 0xbc, 0x5d, 0xd2, 0x0f, 0xab, 0x5a, 0x68,
    0x45, 0x2c, 0x63, 0xa1, 0xde, 0xcb, 0x31, 0x29, 0xc2, 0x09, 0x8f, 0xe3, 0xb7, 0x88, 0x26, 0xe1, 0x1c, 0x68, 0x98, 0x11,
    0x73, 0x19, 0xf3, 0x37, 0x24, 0x4b, 0xf0, 0xf5, 0x80, 0xf8, 0xe2, 0x20, 0xa5, 0x2b, 0x49, 0x06, 0x5b, 0x01, 0x10, 0x07,
    0x36, 0xb4, 0x42, 0xeb, 0xd8, 0xdd, 0xbf, 0xb6, 0xf0, 0xc7, 0xf9, 0xab, 0xdd, 0x22, 0x4f, 0xc1, 0x8a, 0x50, 0x6f, 0xeb,
    0xd0, 0xc5, 0x67, 0x92, 0x90, 0x38, 0xd4, 0x36, 0xc0, 0xc5, 0x1a, 0xa1, 0x27, 0x79, 0xa4, 0x2b, 0x4c, 0x81, 0x0c, 0x8f,
    0x11, 0x14, 0x99, 0x23, 0x6f, 0xda, 0x70, 0xb6, 0x7c, 0x68, 0xeb, 0x12, 0x97, 0xd8, 0x91, 0x4b, 0x77, 0xbd, 0xb7, 0x39,
    0x05, 0x22, 0x1e, 0x45, 0xfa, 0xe3, 0x9c, 0x45, 0x12, 0xe7, 0xfc, 0x1b, 0x62, 0x83, 0x8f, 0x30, 0x24, 0x13, 0x0a, 0xfc,
    0xb0, 0x0c, 0x22, 0x34, 0x1d, 0x81, 0x07, 0xca, 0x0b, 0x0d, 0xd6, 0x27, 0x21, 0x24, 0x08, 0x7c, 0x48, 0x5e, 0x59, 0x46,
    0x5e, 0x13, 0x3b, 0x86, 0xa7, 0x54, 0xf9, 0xbd, 0x35, 0xd5, 0x53, 0xf9, 0xa3, 0x47, 0xf8, 0x3b, 0xd6, 0x53, 0xe5, 0xff,
    0xf3, 0x1f, 0x25, 0x01, 0xc7, 0xc8, 0xe8, 0x9c, 0x89, 0x2f, 0x10, 0x94, 0xc2, 0x1b, 0x18, 0xc3, 0x4d, 0xe8, 0xc9, 0xe3,
    0x64, 0xc4, 0x4b, 0xb4, 0xfb, 0x4a, 0xc1, 0x92, 0x84, 0xe6, 0xee, 0xb9, 0x4c, 0xa2, 0xa7, 0x7e, 0x17, 0xaf, 0x7e, 0x1d,
    0x77, 0xd8, 0x04, 0xde, 0xc3, 0x8f, 0x51, 0xfc, 0x88, 0x81, 0x07, 0x23, 0xaa, 0xd9, 0xe4, 0x93, 0x84, 0xce, 0x9a, 0x7a,
    0x28, 0x08, 0xf1, 0xba, 0xa2, 0x03, 0x34, 0xb1, 0x2e, 0x2b, 0x17, 0x0c, 0x5b, 0x91, 0x58, 0xf9, 0xef, 0x42, 0x64, 0x69,
    0x78, 0x49, 0xa7, 0x47, 0x99, 0x36, 0x27, 0x7e, 0x10, 0xf0, 0xd8, 0xe8, 0x72, 0x42, 0x3e, 0x0c, 0xc7, 0x40, 0xed, 0x2f,
    0x5e, 0x3e, 0xe7, 0x93, 0x90, 0x78, 0xcd, 0x1a, 0x44, 0x79, 0x56, 0x65, 0x79, 0xe3, 0x41, 0xa9, 0x74, 0xe3, 0x51, 0xd4,
    0x95, 0x12, 0x5b, 0x7c, 0x36, 0xde, 0x3e, 0x2b, 0x8c, 0x00, 0x94, 0x24, 0x48, 0x22, 0x42, 0xd1, 0x2e, 0xe6, 0x30, 0xa7,
    0xe0, 0xc6, 0x72, 0xf3, 0x4a, 0xa7, 0x97, 0x35, 0x1d, 0xe3, 0x9c, 0x53, 0x44, 0xe2, 0x88, 0x7c, 0x39, 0x34, 0x15, 0xbf,
    0xe3, 0xb0, 0xc8, 0x4a, 0x70, 0x12, 0x8e, 0x08, 0x75, 0x34, 0x34, 0x8c, 0x83, 0x78, 0x53, 0x8c, 0x91, 0x0b, 0x24, 0xc4,
    0x05, 0xe0, 0x91, 0x2d, 0xfa, 0xa9, 0x5b, 0x88, 0xb5, 0x38, 0x6b, 0xf1, 0xd4, 0x2c, 0x4e, 0x8d, 0x4f, 0x65, 0x51, 0x34,
    0x7e, 0x8f, 0xb3, 0x2f, 0xf8, 0xbc, 0xc9, 0x7e, 0x42, 0xb4, 0x93, 0x4d, 0x0a, 0xc6, 0x60, 0xa3, 0x24, 0x6d, 0x6b, 0xc9,
    0x68, 0x73, 0x09, 0x3f, 0x5a, 0x53, 0x97, 0xdd, 0x63, 0x75, 0xca, 0x59, 0x48, 0xbd, 0x6c, 0xed, 0x82, 0x15, 0x2c, 0x4c,
    0x44, 0xe7, 0x7e, 0x6b, 0x2e, 0x4f, 0x33, 0xcd, 0xf6, 0x66, 0x9d, 0xb8, 0xb7, 0x3d, 0x0b, 0xc9, 0x80, 0xcb, 0x22, 0x86,
    0x65, 0xeb, 0x90, 0xb7, 0xf0, 0xbc, 0x81, 0x7d, 0x69, 0xa6, 0xdf, 0x58, 0x24, 0x5b, 0x63, 0xfb, 0xa1, 0x9c, 0x86, 0x86,
    0xf4, 0x89, 0x67, 0xec, 0x1a, 0x0e, 0xfc, 0xd1, 0xda, 0x3f, 0xff, 0xa6, 0xfc, 0x90, 0xec, 0x8e, 0x82, 0x69, 0xd2, 0xbe,
    0x6c, 0xbd, 0xe9, 0xee, 0x3f, 0x44, 0x3f, 0xb5, 0x6d, 0x34, 0x6d, 0xeb, 0x0f, 0x6c, 0xdb, 0x5d, 0x3a, 0x86, 0x98, 0x12,
    0x35, 0xf5, 0xd3, 0x9f, 0xff, 0x82, 0xff, 0xff, 0x95, 0x96, 0xba, 0xb7, 0xd0, 0xca, 0x47, 0x5a, 0x34, 0xeb, 0xd1, 0xd8,
    0xfb, 0xb7, 0x52, 0xd5, 0xcb, 0x3e, 0xb8, 0x95, 0xcc, 0x72, 0x22, 0xe5, 0x11, 0x36, 0x8a, 0x65, 0x25, 0x0a, 0x10, 0x40,
    0xe0, 0xfa, 0xb0, 0x4d, 0x44, 0x41, 0x4c, 0x5d, 0x2e, 0x12, 0xe7, 0x64, 0x2b, 0x07, 0x2e, 0x4d, 0x62, 0x24, 0x92, 0x1e,
    0xe4, 0x46, 0x54, 0xd6, 0x80, 0x8a, 0x53, 0x5d, 0x03, 0x69, 0x07, 0x50, 0x66, 0xef, 0x67, 0x55, 0x37, 0xba, 0x2b, 0xe2,
    0x9a, 0xf9, 0x54, 0x9f, 0xdb, 0xfc, 0xbf, 0x3b, 0xe3, 0x93, 0xc5, 0x6c, 0xb1, 0x67, 0x57, 0x1e, 0x68, 0x51, 0x32, 0x30,
    0x74, 0x5b, 0xf5, 0x82, 0x8e, 0xd3, 0x31, 0x9c, 0xa8, 0x78, 0x31, 0xfa, 0x49, 0x66, 0xa0, 0xd5, 0x3a, 0xc9, 0x07, 0x00,
    0x84, 0x53, 0xa5, 0x68, 0x28, 0xcd, 0xe4, 0x58, 0x81, 0x40, 0xf0, 0x02, 0xd5, 0x8b, 0x98, 0x4a, 0x4a, 0x64, 0xa3, 0xd6,
    0x58, 0x00, 0xe7, 0x86, 0x60, 0xad, 0x9c, 0x9c, 0x56, 0x71, 0x4e, 0xfc, 0x7d, 0xf3, 0x92, 0xe2, 0x28, 0x55, 0x5d, 0xe6,
    0x46, 0x96, 0x81, 0x78, 0x4b, 0x2a, 0x93, 0x79, 0x07, 0x02, 0x2d, 0xae, 0x89, 0x4d, 0x05, 0x89, 0x69, 0xd1, 0x74, 0x91,
    0x80, 0x04, 0xd0, 0x7d, 0xd8, 0x17, 0xb1, 0xfc, 0x04, 0x6e, 0x08, 0x10, 0xdb, 0x70, 0x00, 0x74, 0x25, 0x9e, 0x7f, 0x43,
    0xc8, 0x5d, 0x6f, 0x1a, 0x98, 0x0d, 0x4c, 0x88, 0x19, 0x23, 0x65, 0x79, 0x69, 0xb9, 0x6c, 0x09, 0xc4, 0x1a, 0xfe, 0xf3,
    0xa6, 0x7c, 0xc2, 0xf8, 0x43, 0x42, 0x7e, 0xa1, 0xa9, 0x70, 0x4a, 0x41, 0x45, 0x85, 0xb4, 0x35, 0x71, 0x82, 0x25, 0xc1,
    0xbb, 0x9a, 0xa6, 0xab, 0x63, 0xd2, 0x56, 0xfb, 0xec, 0xe0, 0x27, 0xd8, 0x44, 0x42, 0xe5, 0x18, 0xf6, 0xd6, 0x5b, 0xc0,
    0x6a, 0xaa, 0xf2, 0x85, 0x65, 0xcf, 0x96, 0xd2, 0x82, 0x71, 0x44, 0x72, 0x2e, 0xd7, 0x04, 0xfd, 0xf3, 0x22, 0x06, 0x87,
    0xd5, 0xa5, 0xf2, 0x0b, 0xf3, 0xc7, 0x49, 0x5c, 0x48, 0xd8, 0x76, 0x68, 0xce, 0xce, 0xb0, 0xef, 0x9d, 0xdf, 0x3d, 0xa3,
    0x1d, 0x96, 0xeb, 0x0e, 0x41, 0x11, 0xf7, 0x94, 0x37, 0x87, 0x77, 0x98, 0x95, 0x0c, 0xea, 0x6b, 0x2e, 0x44, 0x7d, 0x94,
    0x94, 0xec, 0x4c, 0x82, 0x6f, 0x76, 0xf7, 0x1c, 0x61, 0x93, 0x23, 0x9c, 0x0b, 0xb1, 0xb1, 0x7e, 0x94, 0xeb, 0xa8, 0x0d,
    0x03, 0x50, 0xad, 0x10, 0x31, 0x01, 0xc1, 0x4f, 0x44, 0x9b, 0xde, 0x35, 0x03, 0x2e, 0x33, 0x87, 0x14, 0x08, 0x45, 0x6c,
    0xe7, 0xf1, 0x70, 0xd4, 0x34, 0xfd, 0x71, 0xa2, 0x2b, 0xae, 0xc0, 0xdc, 0x5d, 0xbd, 0xd0, 0xd8, 0x69, 0x4a, 0x15, 0x50,
    0x3d, 0x44, 0xba, 0x9b, 0x90, 0x63, 0x5a, 0xb1, 0x92, 0x21, 0xa3, 0x84, 0xe1, 0x08, 0x3e, 0xe3, 0x74, 0x53, 0x38, 0x8e,
    0x39, 0xc9, 0xb9, 0xe8, 0x0c, 0xb8, 0x49, 0x99, 0x02, 0x4e, 0x92, 0x3c, 0x33, 0x7c, 0x72, 0x31, 0x04, 0xf3, 0x00, 0x4e,
    0xa4, 0xeb, 0xe2, 0xc2, 0x07, 0x84, 0xc3, 0x04, 0xd6, 0x91, 0x84, 0x6b, 0x88, 0x03, 0x0e, 0x6b, 0x34, 0x96, 0xb8, 0x00,
    0x9c, 0x0d, 0xe2, 0x52, 0xb4, 0x63, 0x7f, 0x74, 0x59, 0xb6, 0xce, 0x18, 0x5d, 0xb6, 0xe6, 0x4c, 0x55, 0xac, 0x88, 0x76,
    0x1a, 0x47, 0x60, 0x08, 0x21, 0x07, 0xc7, 0x7d, 0x94, 0xa8, 0xba, 0x78, 0x03, 0xc7, 0x37, 0xe4, 0xc5, 0x30, 0x65, 0x0e,
    0x01, 0x7a, 0x52, 0x92, 0x16, 0xfd, 0x5d, 0xc8, 0x7a, 0x59, 0xf3, 0x24, 0x41, 0x2d, 0x58, 0xa6, 0x9c, 0x94, 0x5a, 0x98,
    0xa0, 0x75, 0xea, 0x2c, 0x57, 0x92, 0x61, 0x6e, 0x89, 0xa7, 0x42, 0xec, 0x02, 0xdd, 0x53, 0xdb, 0x25, 0x05, 0x89, 0x82,
    0x6d, 0x15, 0xd9, 0xbe, 0x6b, 0xc6, 0x72, 0x09, 0xb7, 0xee, 0x93, 0x85, 0xb5, 0x9a, 0x25, 0xb7, 0x2f, 0x18, 0xae, 0xb4,
    0x00, 0x52, 0x4e, 0x24, 0xcd, 0x8c, 0x5c, 0x1b, 0x27, 0x41, 0xed, 0x4c, 0xe3, 0x4a, 0xa2, 0xac, 0xc2, 0x5a, 0xc8, 0x5c,
    0x71, 0x8b, 0x43, 0xae, 0x53, 0x2b, 0x07, 0x5b, 0xd8, 0x62, 0xc9, 0xb2, 0x8f, 0xef, 0x4a, 0x95, 0x7c, 0x92, 0xe6, 0xc9,
    0x64, 0x38, 0x34, 0x51, 0x97, 0xdd, 0x24, 0x9b, 0x70, 0x7f, 0x0d, 0xee, 0x33, 0x9d, 0x50, 0xa0, 0x44, 0xae, 0x9c, 0xaa,
    0x98, 0x55, 0x13, 0x5c, 0x21, 0x4c, 0x0f, 0xec, 0xba, 0x96, 0x0b, 0x71, 0xdd, 0x54, 0xc4, 0x6a, 0xad, 0x0e, 0x7c, 0x88,
    0xe9, 0x94, 0x6c, 0x49, 0x89, 0xb4, 0xbe, 0x1d, 0x75, 0x7a, 0xad, 0x9c, 0xa2, 0x02, 0x58, 0xf8, 0x67, 0x1d, 0xf5, 0xe4,
    0x4b, 0x75, 0xf8, 0xcd, 0xd1, 0xd9, 0xf1, 0x11, 0xf2, 0x8b, 0xaf, 0x54, 0x5f, 0x6d, 0xaa, 0xb5, 0x63, 0x47, 0xf3, 0x7a,
    0xef, 0xd5, 0x0e, 0x5d, 0x21, 0x1d, 0x79, 0x3f, 0xfd, 0xf9, 0xdf, 0x29, 0x47, 0xf9, 0xe9, 0xcf, 0xff, 0x21, 0xff, 0xfc,
    0x45, 0xfe, 0xf9, 0x2b, 0x57, 0x39, 0xfa, 0xfc, 0x77, 0x9d, 0xff, 0x6e, 0xf0, 0xdf, 0xbb, 0xf4, 0x77, 0x97, 0xdb, 0xdf,
    0xf0, 0xdf, 0x5d, 0xee, 0x7d, 0xc3, 0x7f, 0x81, 0xda, 0xfe, 0x01, 0x17, 0x64, 0x38, 0x6f, 0x03, 0x7e, 0xfb, 0x5c, 0x92,
    0xe2, 0xa7, 0x5d, 0x9e, 0xe0, 0x0d, 0xff, 0x05, 0xa8, 0xfb, 0x2f, 0x90, 0x65, 0x20, 0x43, 0x73, 0x1c, 0xed, 0x6e, 0xff,
    0x7e, 0xef, 0xed, 0x21, 0xb1, 0xb4, 0x72, 0xf4, 0x60, 0xa3, 0xab, 0x56, 0xef, 0xdf, 0x0d, 0xee, 0x75, 0xd5, 0xc6, 0xda,
    0x71, 0x57, 0x1d, 0xad, 0x3f, 0x02, 0x06, 0x76, 0xd5, 0xfa, 0x5d, 0x7a, 0x58, 0x6b, 0xfd, 0xbe, 0x77, 0x8f, 0x88, 0x56,
    0xfb, 0x7d, 0xfa, 0x87, 0x9a, 0x56, 0x8e, 0x1e, 0x52, 0xc3, 0x46, 0xdf, 0x51, 0xf4, 0xa5, 0x6f, 0xb5, 0xff, 0xc8, 0x91,
    0xa8, 0xa3, 0x47, 0x6b, 0xf4, 0x7b, 0xad, 0x21, 0x79, 0xd0, 0x55, 0xed, 0x29, 0xfa, 0x0f, 0xee, 0xb5, 0x1b, 0x40, 0x71,
    0xf7, 0xfe, 0x5c, 0xc3, 0xfd, 0x47, 0x0b, 0xb3, 0xf6, 0xef, 0xae, 0xcd, 0xb5, 0xad, 0x1c, 0xdd, 0xc5, 0x22, 0x77, 0x1f,
    0x3a, 0x8a, 0x07, 0xeb, 0xed, 0xa7, 0xfe, 0xc6, 0xfd, 0x99, 0xc7, 0xfb, 0x0f, 0x67, 0x1e, 0xd7, 0xee, 0x36, 0x8f, 0x2b,
    0xcd, 0xc1, 0xbd, 0x7d, 0xb5, 0xf3, 0x66, 0x4f, 0x8e, 0x8e, 0x62, 0x1e, 0xce, 0x2f, 0x5d, 0xa2, 0xd9, 0x04, 0x31, 0x9c,
    0xbc, 0x5a, 0x84, 0x3f, 0x99, 0x90, 0x99, 0x79, 0xe2, 0x36, 0x4e, 0x46, 0x31, 0xc5, 0x41, 0xde, 0x94, 0xb3, 0xfc, 0x13,
    0xeb, 0xae, 0x78, 0x70, 0x62, 0xa2, 0x93, 0xda, 0x4d, 0x51, 0x5d, 0x91, 0x5b, 0xc4, 0x35, 0x9d, 0x8c, 0x59, 0xfb, 0xa4,
    0x49, 0x66, 0x6a, 0x8e, 0xee, 0xd5, 0xf6, 0x9b, 0x67, 0xdb, 0xc2, 0x12, 0x87, 0x10, 0x33, 0x8b, 0x3b, 0xff, 0xda, 0x90,
    0xdf, 0x21, 0xfd, 0x8c, 0x23, 0x56, 0x50, 0xc0, 0xdd, 0x84, 0x42, 0x8c, 0x60, 0x68, 0xaa, 0x1d, 0x4a, 0x17, 0xd2, 0xea,
    0xe9, 0xe5, 0xcb, 0x88, 0xba, 0x1d, 0xf9, 0x60, 0xcc, 0x0a, 0x7d, 0xce, 0xf4, 0xe7, 0x41, 0x95, 0x21, 0xf2, 0xd0, 0x89,
    0x39, 0xa8, 0x0a, 0x60, 0x8f, 0xcf, 0xba, 0xed, 0xc1, 0xf9, 0x29, 0x4a, 0x96, 0xaa, 0xd5, 0xa7, 0x6f, 0xe8, 0xf2, 0x32,
    0xa1, 0x38, 0x72, 0x30, 0x24, 0xaf, 0x39, 0x49, 0x92, 0x2d, 0x45, 0xd7, 0xa4, 0x66, 0xac, 0x4c, 0x14, 0x73, 0xd2, 0xcf,
    0xfd, 0xa7, 0x48, 0xd3, 0x6a, 0x02, 0xf4, 0x67, 0x52, 0x9b, 0x97, 0x8b, 0xc7, 0xa6, 0x2c, 0xc6, 0xb4, 0x03, 0x4d, 0xf9,
    0x02, 0xa8, 0xd7, 0xec, 0xdc, 0x71, 0x11, 0x4e, 0x92, 0x8c, 0x5a, 0x8e, 0x8e, 0xa5, 0x29, 0x89, 0x53, 0x21, 0xa1, 0x86,
    0x01, 0xb6, 0xce, 0xf1, 0x23, 0x36, 0x54, 0xc2, 0xcc, 0xc7, 0xd8, 0x10, 0x45, 0xa4, 0xd3, 0x2a, 0x03, 0xd0, 0x22, 0x0e,
    0x03, 0x1d, 0xe6, 0x44, 0x44, 0x81, 0xbc, 0xff, 0x0e, 0xed, 0x36, 0xa0, 0xce, 0x67, 0x54, 0xd4, 0x4d, 0x69, 0xbb, 0x4c,
    0xba, 0x65, 0xbb, 0x10, 0xc7, 0x96, 0xe5, 0x2e, 0x1c, 0x39, 0x36, 0x3f, 0x1c, 0x26, 0xc6, 0xf7, 0xf4, 0x79, 0x5c, 0xd2,
    0xa1, 0xd1, 0x54, 0xd8, 0xee, 0x75, 0xb3, 0x60, 0x02, 0x32, 0xcd, 0xab, 0xc5, 0x98, 0xaa, 0x6c, 0xe6, 0x87, 0x07, 0x41,
    0xf2, 0x64, 0x90, 0x6f, 0x25, 0x51, 0x61, 0x52, 0x3f, 0x08, 0x02, 0xa6, 0x08, 0x80, 0xe2, 0xbe, 0x3f, 0x65, 0xe9, 0xee,
    0x9d, 0x52, 0x1e, 0x13, 0x60, 0xb5, 0x78, 0x98, 0xfa, 0xf5, 0xd9, 0x20, 0xba, 0x40, 0x98, 0x68, 0x8f, 0xc7, 0xf7, 0x92,
    0xd8, 0xeb, 0x74, 0xd5, 0x95, 0x6a, 0x71, 0xbc, 0xa9, 0xa6, 0xea, 0xba, 0xd3, 0x61, 0x56, 0x74, 0x79, 0x99, 0x86, 0xaa,
    0x66, 0x88, 0x6a, 0x64, 0x7e, 0xa8, 0xa1, 0x3f, 0xa3, 0x8c, 0x80, 0xba, 0xc8, 0xf1, 0x0f, 0xe9, 0x1c, 0x76, 0xe9, 0x71,
    0x9a, 0x1d, 0x72, 0x78, 0xdd, 0xcb, 0x90, 0x41, 0x55, 0xab, 0x65, 0x85, 0xc5, 0xc6, 0x5e, 0x47, 0x2e, 0x9d, 0x29, 0x87,
    0x02, 0x9d, 0xbe, 0xd0, 0x80, 0xc5, 0x81, 0x41, 0xf6, 0xd1, 0x4c, 0x75, 0xa5, 0xe8, 0x92, 0x30, 0x23, 0x47, 0xbd, 0xbf,
    0x77, 0x70, 0x28, 0xf9, 0x1e, 0x82, 0x30, 0xe4, 0x16, 0x57, 0x88, 0xbe, 0x56, 0x77, 0x5d, 0x9d, 0xc0, 0x03, 0x45, 0xdf,
    0x5e, 0x55, 0x13, 0xb3, 0xab, 0x87, 0x14, 0x92, 0x6d, 0x0a, 0x13, 0xd7, 0x70, 0x37, 0x59, 0x74, 0xb9, 0x29, 0x9c, 0x61,
    0x13, 0x5b, 0x2b, 0xf1, 0x40, 0xf9, 0x9f, 0x15, 0x41, 0x06, 0x08, 0xad, 0x46, 0x45, 0x76, 0xc1, 0x97, 0xa2, 0x7c, 0x91,
    0xe2, 0x9b, 0x29, 0xf3, 0x5b, 0xf8, 0x45, 0x00, 0x31, 0x57, 0x13, 0x44, 0x12, 0xc2, 0x5b, 0xc1, 0xe7, 0xe7, 0xb3, 0x08,
    0x0a, 0x43, 0x61, 0xae, 0x2a, 0x66, 0xce, 0xa5, 0x1e, 0xe9, 0xc6, 0xf1, 0x09, 0xd3, 0x36, 0x69, 0xb9, 0x9e, 0xbd, 0x99,
    0xec, 0xc9, 0xc5, 0xbc, 0xf4, 0x75, 0x94, 0x9d, 0x09, 0x32, 0xb7, 0xfd, 0x9e, 0x65, 0xaf, 0xd7, 0x5c, 0xe5, 0xe9, 0x9b,
    0x07, 0xcd, 0xdc, 0x04, 0x7a, 0x0d, 0x67, 0x4c, 0x19, 0xc0, 0x7e, 0xc6, 0x7e, 0x87, 0x6e, 0xfc, 0xbf, 0x7b, 0x71, 0x78,
    0xb8, 0xaf, 0xee, 0x5c, 0x09, 0x6b, 0xd7, 0xdf, 0x2d, 0x39, 0x45, 0xb8, 0x20, 0x8e, 0x8e, 0x87, 0xfe, 0xcd, 0x27, 0xe3,
    0xf5, 0x74, 0x1e, 0xf7, 0x24, 0x67, 0xf3, 0xe8, 0x7c, 0x42, 0x2a, 0x30, 0x70, 0x9e, 0xb6, 0xca, 0xf5, 0x59, 0xaf, 0x16,
    0xaf, 0x13, 0x9f, 0x7a, 0xf2, 0xe4, 0x89, 0xba, 0xbb, 0xb6, 0xd1, 0x4c, 0xca, 0xbc, 0xd5, 0x13, 0x3b, 0xb1, 0x7e, 0xf2,
    0xae, 0xd9, 0x9a, 0x57, 0xe6, 0x8f, 0x4d, 0x88, 0x68, 0x5b, 0xb7, 0x9c, 0xad, 0x93, 0x82, 0xe3, 0xed, 0xfa, 0xbb, 0x46,
    0x62, 0xfb, 0x41, 0x64, 0xc2, 0x2c, 0x8a, 0x07, 0x74, 0x84, 0x56, 0x10, 0x8e, 0x43, 0xc4, 0x18, 0xfa, 0xf2, 0xe9, 0x84,
    0xee, 0xa9, 0xfd, 0xce, 0xac, 0x31, 0x8e, 0x29, 0x31, 0x27, 0x7a, 0x46, 0x92, 0x96, 0xe8, 0xca, 0x73, 0xc2, 0xa6, 0x3b,
    0xbe, 0xe7, 0x50, 0xa6, 0x79, 0xe3, 0x22, 0x25, 0x0c, 0xf1, 0x6c, 0xc1, 0xee, 0xe2, 0xe2, 0x22, 0xb8, 0xd8, 0x08, 0x10,
    0xed, 0xf5, 0xd6, 0x91, 0xaf, 0xf4, 0x30, 0x8e, 0x5e, 0x06, 0x69, 0xd0, 0x47, 0xbc, 0xa6, 0xd8, 0xf0, 0xd1, 0xb4, 0xab,
    0x2e, 0x11, 0x6d, 0xc1, 0x7b, 0xc4, 0x6c, 0xce, 0x6e, 0x35, 0x5a, 0x6b, 0xb9, 0x31, 0xbf, 0x3e, 0xf0, 0x53, 0xe8, 0xa2,
    0x37, 0x6c, 0xd6, 0x0f, 0x3f, 0x4a, 0x4c, 0xcb, 0x5b, 0x8e, 0x03, 0x84, 0x1e, 0xdb, 0x15, 0x34, 0x09, 0x51, 0x24, 0x60,
    0x29, 0x9c, 0xe2, 0xdc, 0xa7, 0xcb, 0x3a, 0x28, 0x01, 0x59, 0xbd, 0x5c, 0xd2, 0xc3, 0xf1, 0xa1, 0xea, 0x21, 0xbf, 0x5b,
    0x55, 0x6b, 0xc1, 0xc3, 0x9a, 0x8d, 0x6a, 0xfa, 0x51, 0x3e, 0xe8, 0x54, 0x89, 0x8b, 0x6a, 0x3a, 0x37, 0xa7, 0xe3, 0x62,
    0xa1, 0xa3, 0xe6, 0x02, 0x3d, 0xb3, 0x78, 0xcb, 0xf1, 0xd0, 0x51, 0x7c, 0x1c, 0x94, 0x30, 0x53, 0x98, 0x8e, 0xf2, 0x3a,
    0x47, 0x14, 0x2d, 0x0d, 0x03, 0xbe, 0x0d, 0x8b, 0xfc, 0x10, 0x16, 0x4b, 0x73, 0xe2, 0x04, 0x5c, 0xd3, 0xb0, 0xd1, 0x8f,
    0x10, 0xc7, 0x7e, 0xd3, 0xd1, 0x4b, 0x65, 0xc6, 0x1f, 0xe6, 0x31, 0x9b, 0x7b, 0xed, 0x27, 0x78, 0x49, 0x39, 0xb9, 0x94,
    0x0b, 0xae, 0xb3, 0x87, 0x56, 0x15, 0x37, 0x0a, 0x80, 0xe0, 0x80, 0x37, 0x5e, 0x38, 0x56, 0x00, 0xe6, 0x47, 0x32, 0x09,
    0x2d, 0x83, 0x7d, 0xa8, 0x2f, 0xe1, 0xab, 0xe0, 0x19, 0xbf, 0x7b, 0xb9, 0x77, 0xe7, 0xca, 0xb6, 0x5d, 0x7f, 0x47, 0x3e,
    0xf2, 0xa7, 0x3f, 0x71, 0xa0, 0xb7, 0x26, 0x7f, 0x8e, 0x85, 0x01, 0x76, 0xae, 0x2b, 0x9f, 0x06, 0xff, 0x55, 0xb4, 0x04,
    0xfe, 0xcf, 0x2d, 0xfc, 0x5b, 0x95, 0x96, 0x3d, 0x7b, 0x1d, 0xc7, 0x5f, 0x55, 0xb4, 0xd0, 0xa7, 0x58, 0x10, 0x16, 0xd5,
    0xff, 0x32, 0xbf, 0x6c, 0xec, 0x63, 0x84, 0xbd, 0xbf, 0xd2, 0xd5, 0x28, 0x18, 0x24, 0x19, 0x4c, 0xb3, 0x84, 0x82, 0x6c,
    0xdc, 0x47, 0xbe, 0xee, 0xb4, 0x63, 0x3c, 0xdb, 0x0f, 0x82, 0x7f, 0x11, 0x02, 0x10, 0xde, 0x5f, 0x6b, 0xd6, 0x1a, 0x91,
    0x08, 0xee, 0x5c, 0x8d, 0xae, 0xf1, 0xeb, 0xce, 0xd5, 0xf8, 0x9a, 0x02, 0x71, 0x92, 0xc2, 0x58, 0xda, 0xa5, 0x81, 0x90,
    0x0f, 0xe3, 0xef, 0xaf, 0x5d, 0xab, 0x92, 0x3a, 0xd1, 0x51, 0xd2, 0xcf, 0xb9, 0xf3, 0x2c, 0xe9, 0xd2, 0x7e, 0xa7, 0xa4,
    0xbd, 0xf9, 0xec, 0xb7, 0x9d, 0x19, 0x06, 0x48, 0x9d, 0x77, 0x00, 0x75, 0x3e, 0x29, 0x49, 0x7d, 0x88, 0x4b, 0xbc, 0x36,
    0xa7, 0x59, 0x4f, 0xb3, 0x8c, 0x12, 0x4f, 0xdf, 0x04, 0x92, 0x8b, 0xa9, 0x5f, 0x29, 0xbf, 0xaf, 0x1e, 0x3f, 0xc6, 0xc8,
    0x0e, 0xdb, 0xc7, 0xe2, 0x38, 0xae, 0xfc, 0xce, 0x0c, 0xe5, 0x96, 0xb9, 0x91, 0xd7, 0x22, 0x7e, 0xfb, 0x2e, 0xd1, 0x62,
    0x40, 0x41, 0x22, 0x36, 0x81, 0x74, 0x9f, 0x94, 0x42, 0x4c, 0xad, 0x0b, 0xa4, 0x26, 0xa0, 0xe6, 0x93, 0x90, 0xc1, 0x99,
    0x00, 0x95, 0x22, 0x2c, 0x52, 0x1b, 0x91, 0x8d, 0xeb, 0x06, 0x7b, 0x5f, 0xc7, 0x53, 0x13, 0xf9, 0xfd, 0xce, 0xb5, 0xfa,
    0xe7, 0xdf, 0x9e, 0x7d, 0xc7, 0x33, 0x4a, 0xf1, 0x76, 0xc9, 0x9c, 0xd2, 0x71, 0x52, 0x62, 0x32, 0x44, 0x74, 0x7e, 0xd3,
    0xd0, 0x71, 0x5a, 0xe9, 0x0e, 0x37, 0x61, 0x7a, 0xaa, 0xf4, 0x22, 0x72, 0x95, 0x3d, 0xe1, 0xf7, 0xc2, 0x94, 0x89, 0xfa,
    0xd5, 0xaf, 0x54, 0x12, 0xa4, 0x72, 0x94, 0x34, 0x67, 0x12, 0xe4, 0xf7, 0xd6, 0xc0, 0x4c, 0x4f, 0xd5, 0xcf, 0x8f, 0x1e,
    0xcd, 0x3c, 0x8f, 0xf5, 0xb4, 0xd3, 0x98, 0x01, 0xcf, 0xcd, 0x15, 0xe1, 0x45, 0x76, 0xa9, 0x99, 0x82, 0xde, 0x66, 0xf6,
    0xa6, 0x0d, 0x53, 0x3e, 0x9d, 0x9d, 0x44, 0xea, 0xc9, 0x4b, 0xa6, 0xe1, 0x0e, 0x3b, 0x0f, 0x25, 0x2e, 0x48, 0x00, 0x36,
    0xac, 0xcd, 0x89, 0xa6, 0xf8, 0x2d, 0x1a, 0xb2, 0x5b, 0x27, 0x9d, 0x76, 0x63, 0x2d, 0xa1, 0x4e, 0x27, 0x78, 0x9f, 0xc5,
    0x29, 0xe0, 0xa9, 0x07, 0x80, 0x9a, 0xe1, 0xa0, 0x29, 0x4e, 0x2f, 0x70, 0x21, 0x13, 0x36, 0x04, 0xe4, 0xf2, 0xd7, 0x3a,
    0x76, 0x14, 0xe5, 0x8e, 0x8b, 0x6c, 0x8f, 0x33, 0x4a, 0x29, 0x4e, 0xe4, 0x42, 0x83, 0xde, 0x09, 0x94, 0x75, 0x04, 0xbb,
    0x1a, 0x7d, 0xaf, 0x8a, 0x79, 0xd4, 0xd2, 0x39, 0x8f, 0xb7, 0xa5, 0x5f, 0xf0, 0xee, 0x0e, 0xb5, 0x90, 0x0e, 0x57, 0xff,
    0xe5, 0x1e, 0xe0, 0x57, 0x68, 0x92, 0xa4, 0x3c, 0x5a, 0x3f, 0x5e, 0xc2, 0xb2, 0xce, 0x3b, 0x2d, 0x92, 0x8d, 0x65, 0x24,
    0x85, 0x23, 0x59, 0x30, 0x99, 0x62, 0x12, 0x8f, 0xa9, 0xdc, 0x9c, 0x13, 0x10, 0xde, 0x23, 0x4d, 0xa1, 0x9f, 0xc4, 0xde,
    0xe7, 0x70, 0x33, 0xeb, 0x1d, 0x8e, 0xf8, 0xf9, 0x82, 0x39, 0x32, 0x48, 0x8d, 0x2d, 0x5b, 0x94, 0x72, 0xd3, 0x4d, 0xf3,
    0x3d, 0x57, 0xbb, 0x66, 0xa3, 0xb2, 0x3b, 0x4b, 0x6c, 0x6c, 0x4f, 0x21, 0x04, 0x49, 0x88, 0xac, 0x88, 0x2f, 0xd1, 0x3b,
    0xe8, 0x0b, 0xf2, 0x49, 0x39, 0xf2, 0x39, 0xe6, 0xa2, 0x26, 0xaf, 0xd3, 0x71, 0x84, 0xf6, 0x0a, 0xfc, 0x24, 0x91, 0x3b,
    0xf0, 0x59, 0xe2, 0x99, 0xeb, 0xf1, 0xd6, 0x20, 0xb9, 0x81, 0x9e, 0xa1, 0x95, 0x26, 0xa6, 0xa1, 0x52, 0x9d, 0x6f, 0xb9,
    0xa2, 0x17, 0xa2, 0x20, 0x6f, 0xca, 0x07, 0xf8, 0x60, 0x8f, 0x8e, 0x9b, 0x51, 0x50, 0x5c, 0x0c, 0x6c, 0x5d, 0x4e, 0x7a,
    0x9d, 0xeb, 0x4d, 0xd8, 0x82, 0xbe, 0xbe, 0x73, 0x75, 0xf8, 0xcd, 0x91, 0x26, 0x6d, 0xf3, 0xd4, 0x4f, 0x7f, 0xfa, 0x4f,
    0xfc, 0xfd, 0x02, 0x01, 0xa3, 0x66, 0x95, 0xf2, 0x38, 0xf0, 0xb1, 0xc1, 0xc0, 0x88, 0xea, 0x39, 0x4f, 0x68, 0x46, 0x51,
    0xbc, 0x1f, 0x5c, 0x04, 0x0a, 0xe5, 0x41, 0x12, 0x56, 0x88, 0xad, 0x47, 0x1a, 0xff, 0x9a, 0x2a, 0x38, 0x53, 0x9f, 0x01,
    0x32, 0x78, 0x90, 0x24, 0x1e, 0x4b, 0x69, 0x2c, 0x05, 0xa9, 0x13, 0xe5, 0x2a, 0x35, 0x0d, 0x62, 0xe9, 0x84, 0xfd, 0xc2,
    0x42, 0xf4, 0x09, 0xf3, 0x1f, 0xe7, 0x1a, 0xba, 0x57, 0x70, 0x0c, 0x55, 0x15, 0x97, 0x1f, 0x09, 0x42, 0x0d, 0xc3, 0xf4,
    0x47, 0x82, 0xd0, 0x9f, 0x13, 0x07, 0xce, 0xc2, 0xbf, 0x0b, 0xfd, 0xde, 0x97, 0x59, 0xea, 0xbb, 0x53, 0x93, 0x1c, 0xb1,
    0xd3, 0xa4, 0x7c, 0xe4, 0x09, 0xcd, 0x94, 0x73, 0xf1, 0x4a, 0x1e, 0xf8, 0xad, 0x59, 0x39, 0xc2, 0x56, 0x42, 0x79, 0x0d,
    0x1e, 0xe9, 0x5e, 0xe5, 0xca, 0xb6, 0x7e, 0xf1, 0x45, 0x7b, 0x42, 0x46, 0xe1, 0x8d, 0x1b, 0xa7, 0x6d, 0xbd, 0x70, 0x4b,
    0x6e, 0xb9, 0x2a, 0x26, 0x86, 0x65, 0x08, 0x51, 0x1f, 0x22, 0xf0, 0x47, 0x9e, 0xee, 0x37, 0xd2, 0xeb, 0xba, 0x44, 0xf6,
    0x2b, 0xae, 0x7f, 0xe3, 0xb4, 0xdb, 0x6f, 0x14, 0xf3, 0x38, 0xeb, 0x7f, 0xcd, 0xf4, 0x39, 0x9d, 0xbb, 0x1f, 0xb2, 0x75,
    0xef, 0x07, 0xb9, 0x2e, 0xf4, 0x0b, 0x33, 0xf5, 0xf7, 0x83, 0xf9, 0x30, 0x38, 0xec, 0x34, 0xa1, 0xab, 0xbd, 0x9a, 0xa1,
    0x81, 0x3c, 0x8e, 0x52, 0x70, 0x98, 0x1e, 0x67, 0xda, 0xf8, 0x97, 0x67, 0xf5, 0xd1, 0xd8, 0x61, 0x3d, 0x91, 0x47, 0xea,
    0xec, 0xb4, 0x32, 0x66, 0x51, 0xd7, 0x9d, 0x88, 0xb1, 0x8a, 0x8f, 0xdb, 0xc5, 0x58, 0x83, 0x61, 0xc0, 0x9d, 0xe5, 0xd1,
    0xeb, 0xc9, 0xf8, 0x14, 0xd1, 0x36, 0xf4, 0xcb, 0x10, 0x1d, 0x82, 0xa1, 0x80, 0x5f, 0x12, 0xe4, 0x6c, 0x86, 0xc2, 0xb6,
    0xb6, 0xe3, 0xd6, 0x45, 0x58, 0x1f, 0x9c, 0xd5, 0x4a, 0x30, 0xba, 0xca, 0xaf, 0x89, 0x62, 0xe0, 0x28, 0x8e, 0x22, 0x93,
    0xd2, 0xab, 0xd1, 0x8e, 0x7d, 0x5f, 0xb0, 0xb1, 0xae, 0x5a, 0x92, 0xf2, 0xc6, 0xa5, 0x3e, 0x4d, 0x4c, 0x34, 0x4f, 0xe6,
    0x42, 0x35, 0x79, 0x2b, 0xe5, 0x49, 0xed, 0xa1, 0xdd, 0x8e, 0xe9, 0xdf, 0x80, 0xbb, 0x65, 0x4e, 0xba, 0x40, 0x59, 0x95,
    0x1a, 0x49, 0x7b, 0x65, 0x3b, 0x01, 0x93, 0x70, 0x51, 0x67, 0x66, 0xc5, 0x76, 0xaf, 0x1b, 0xbb, 0xac, 0x5b, 0x98, 0xe1,
    0xa4, 0xde, 0x42, 0x55, 0x23, 0xb2, 0x06, 0xb3, 0xf3, 0x06, 0xb2, 0xe7, 0x71, 0x64, 0x3f, 0xa0, 0x18, 0xb2, 0xdc, 0x66,
    0x30, 0xe1, 0xa3, 0x4e, 0x41, 0x32, 0xe6, 0x1a, 0xb0, 0x9f, 0x23, 0xc8, 0x90, 0xc9, 0x17, 0xc1, 0x05, 0xb8, 0x72, 0xe7,
    0x2a, 0x06, 0x86, 0xf4, 0x2d, 0xbe, 0x30, 0xa8, 0x10, 0x81, 0xee, 0xb0, 0xf9, 0x90, 0xc9, 0x39, 0x6b, 0xe7, 0xd9, 0x3d,
    0x57, 0x9f, 0x70, 0x6c, 0x93, 0x7b, 0x98, 0x3b, 0xfa, 0x1a, 0x84, 0x32, 0x06, 0xfc, 0xab, 0xeb, 0xad, 0x95, 0x3c, 0xe0,
    0x42, 0x76, 0xb3, 0x1b, 0xa9, 0x5b, 0x5c, 0x31, 0xcd, 0xd1, 0xf4, 0x98, 0x55, 0xd6, 0xfe, 0x64, 0x2f, 0x47, 0x3c, 0x6d,
    0xb1, 0xc5, 0xb7, 0x36, 0x8b, 0xd0, 0x1a, 0xbb, 0x65, 0xf7, 0x37, 0x66, 0xe7, 0x4f, 0xaf, 0x3e, 0x34, 0xc1, 0xa7, 0x55,
    0x61, 0xbb, 0xd6, 0x11, 0xfc, 0x0b, 0xfa, 0x5f, 0xa6, 0x91, 0x99, 0x22, 0x47, 0xe9, 0x1f, 0xdf, 0xee, 0x71, 0x78, 0xf0,
    0x63, 0xd5, 0x5f, 0xa7, 0xe3, 0x67, 0x56, 0xa8, 0x05, 0xf1, 0xb8, 0xea, 0x5b, 0x6c, 0x9b, 0x4b, 0x11, 0xde, 0xd0, 0x22,
    0xac, 0x98, 0x92, 0x10, 0xd4, 0x5b, 0xfb, 0x85, 0x49, 0x81, 0x25, 0xa4, 0x08, 0xfa, 0x13, 0xe3, 0xf9, 0xd1, 0x92, 0x78,
    0x9e, 0x16, 0x57, 0x8d, 0xf3, 0xab, 0xa2, 0xdb, 0xd6, 0x8d, 0x9a, 0x75, 0x4b, 0x93, 0xdc, 0x42, 0x29, 0x2f, 0xeb, 0x11,
    0x35, 0x7e, 0xd5, 0x1e, 0x81, 0x2f, 0x8e, 0x31, 0xca, 0x56, 0xf4, 0x62, 0xdb, 0x3d, 0x9b, 0xba, 0xe9, 0x22, 0xd6, 0xab,
    0x89, 0x3e, 0x35, 0x74, 0xf3, 0xca, 0xdc, 0x91, 0xc7, 0xf2, 0xe4, 0xf5, 0x78, 0x82, 0xa0, 0x79, 0xe9, 0x75, 0xd5, 0x7b,
    0x16, 0x1d, 0x4d, 0xa5, 0xa3, 0xc8, 0x27, 0x80, 0xdf, 0xcb, 0x49, 0xf0, 0xd4, 0x67, 0xd7, 0x7a, 0xdf, 0xe1, 0xd0, 0x79,
    0x09, 0x4d, 0xc5, 0x00, 0xe0, 0x82, 0xe9, 0x7a, 0xc0, 0x7e, 0x70, 0xb0, 0xf3, 0xea, 0xe4, 0xe9, 0xde, 0xe1, 0xf6, 0x5e,
    0x7b, 0xe4, 0x0e, 0x5d, 0xde, 0x90, 0x3a, 0x98, 0x14, 0xb8, 0x64, 0xdf, 0x9e, 0x06, 0xa3, 0xbe, 0x3d, 0xbd, 0x39, 0xcd,
    0xb6, 0x9a, 0x15, 0x93, 0xbe, 0x5a, 0x2c, 0xa3, 0x89, 0x04, 0xc3, 0xe0, 0x6c, 0x66, 0x20, 0x4b, 0xac, 0xa7, 0x8a, 0x5c,
    0x2e, 0x05, 0xca, 0x99, 0xdc, 0xaf, 0x1a, 0x01, 0xf6, 0x23, 0x17, 0xcf, 0x89, 0x42, 0xb7, 0xd3, 0xae, 0x85, 0xc4, 0x94,
    0x3d, 0x99, 0x7c, 0x99, 0xd0, 0x2a, 0x49, 0x2c, 0x35, 0xc0, 0x3b, 0x14, 0xa3, 0x84, 0x91, 0xc3, 0xd7, 0xe6, 0x90, 0xf2,
    0x80, 0xda, 0x2d, 0x50, 0xe6, 0x7a, 0x29, 0x05, 0xb5, 0x0b, 0x85, 0xdc, 0x87, 0x9d, 0xf0, 0xdb, 0x54, 0x19, 0xe7, 0x85,
    0x21, 0xbd, 0x30, 0xc9, 0xf0, 0x95, 0x07, 0x73, 0xbd, 0x33, 0xa6, 0x4a, 0xfa, 0x34, 0x6b, 0xab, 0x08, 0xd3, 0x8a, 0x4b,
    0xb9, 0x64, 0xc8, 0x8a, 0xed, 0x24, 0x69, 0xb4, 0xaa, 0xa3, 0x6a, 0x21, 0xb6, 0xd9, 0x10, 0x59, 0xb7, 0xc4, 0x3c, 0xa3,
    0x77, 0x9d, 0xe3, 0x65, 0x02, 0x5f, 0x10, 0x57, 0xab, 0xf8, 0xd5, 0xe2, 0xee, 0x8c, 0x78, 0xb3, 0x15, 0xf9, 0x0e, 0x98,
    0x3c, 0x5b, 0x90, 0x02, 0x10, 0xf8, 0xe8, 0xec, 0x78, 0x16, 0x7e, 0x78, 0x94, 0xd4, 0xcc, 0xed, 0xa0, 0x46, 0x1a, 0x42,
    0x5f, 0x3b, 0x54, 0x82, 0x63, 0xc2, 0xb4, 0x52, 0x54, 0x79, 0x59, 0x11, 0xb7, 0x85, 0xf1, 0x9c, 0x56, 0x9c, 0x38, 0xcc,
    0x98, 0x55, 0x66, 0x07, 0xd4, 0x30, 0x1b, 0x9f, 0x91, 0xba, 0xd1, 0xe9, 0x58, 0x8c, 0x40, 0x96, 0x64, 0x87, 0x9a, 0xb2,
    0x33, 0x5b, 0x70, 0xaf, 0x5b, 0x2b, 0xcc, 0x10, 0xc7, 0x7e, 0x12, 0x4e, 0x76, 0x5a, 0x4d, 0x8e, 0x56, 0x8e, 0xdc, 0x12,
    0x2c, 0x91, 0x47, 0xc0, 0x5d, 0x42, 0x35, 0x3b, 0x3f, 0x65, 0x08, 0x6e, 0x79, 0xa0, 0xf7, 0x92, 0x21, 0x73, 0xca, 0xeb,
    0xea, 0x0d, 0x54, 0x70, 0x6c, 0xf9, 0x53, 0xae, 0xac, 0x2f, 0x29, 0x62, 0xba, 0xeb, 0xc0, 0x96, 0xd6, 0x87, 0x75, 0xf8,
    0xd8, 0xaa, 0x70, 0x8a, 0xde, 0x53, 0xad, 0x71, 0x55, 0x6a, 0x8d, 0xed, 0xc9, 0x43, 0x8e, 0x5d, 0xa4, 0xce, 0x48, 0x51,
    0x5a, 0x93, 0x26, 0xdb, 0xe0, 0x62, 0x91, 0x1f, 0x0a, 0xca, 0x9a, 0x39, 0xd1, 0x33, 0x00, 0x3e, 0x96, 0x7e, 0x5d, 0xa6,
    0x20, 0x56, 0xed, 0x6d, 0x44, 0xc8, 0x4e, 0x1b, 0x3f, 0xc8, 0xfb, 0xd2, 0x55, 0x67, 0x1d, 0x65, 0xd5, 0x9b, 0x6f, 0xb8,
    0x5c, 0xd8, 0xa0, 0x5c, 0xc3, 0xfa, 0xe6, 0x9c, 0x58, 0x31, 0xe7, 0x41, 0x5e, 0xf0, 0xad, 0xf2, 0x73, 0xb9, 0x9a, 0x77,
    0x65, 0xd4, 0xcf, 0xc4, 0xb3, 0xc7, 0xc3, 0x77, 0xf4, 0x96, 0xb1, 0xe6, 0x80, 0x8c, 0x06, 0x34, 0x11, 0xe6, 0xb8, 0x1c,
    0xae, 0xd6, 0x75, 0x5c, 0x28, 0x4f, 0xfd, 0x5d, 0x47, 0x2b, 0xc4, 0x6c, 0x58, 0xb7, 0x8a, 0x23, 0x5f, 0xf5, 0x58, 0xd6,
    0xe7, 0x62, 0xc4, 0xc1, 0x90, 0x21, 0x8b, 0xc2, 0x76, 0x91, 0x36, 0xdf, 0x0a, 0xcc, 0x15, 0x8c, 0xed, 0x0c, 0xb5, 0x2a,
    0xd2, 0x0b, 0xd1, 0xcb, 0x8f, 0x87, 0x77, 0xc1, 0xdd, 0x50, 0x13, 0x09, 0x23, 0xe9, 0x49, 0xc2, 0xca, 0x26, 0x58, 0x75,
    0x13, 0x2e, 0xc6, 0xf8, 0x84, 0xee, 0xee, 0x93, 0x24, 0xd6, 0x58, 0x2b, 0x7e, 0x9a, 0x65, 0xeb, 0x16, 0x41, 0xd8, 0xa0,
    0xb1, 0xd3, 0x04, 0xed, 0x52, 0x0a, 0xba, 0x79, 0x44, 0xfd, 0x7d, 0x12, 0x9b, 0x1e, 0xf2, 0x46, 0x53, 0x12, 0x65, 0x2b,
    0x52, 0x5f, 0x04, 0x9f, 0x79, 0xb5, 0x65, 0x45, 0xf8, 0xc4, 0xcc, 0x47, 0xee, 0xb5, 0x39, 0x33, 0xf9, 0x65, 0xe9, 0xcf,
    0x27, 0x5d, 0x71, 0xdc, 0x5e, 0xab, 0xb7, 0xa6, 0xc5, 0x5f, 0xf9, 0xd8, 0x2a, 0x77, 0x62, 0x2f, 0x2f, 0xb8, 0xb1, 0xb6,
    0x76, 0x7b, 0xcb, 0x25, 0x8d, 0x02, 0xe3, 0xbe, 0xbd, 0xbd, 0xcb, 0xce, 0x1a, 0x43, 0x96, 0x5d, 0x73, 0x4b, 0x1d, 0x59,
    0x98, 0xa9, 0x09, 0x9f, 0x65, 0x63, 0x7a, 0x9f, 0x98, 0xe6, 0xcf, 0x2f, 0xbd, 0xd6, 0xa1, 0x5c, 0xa9, 0xde, 0xe7, 0xfc,
    0x3a, 0x76, 0x39, 0xa1, 0x97, 0x6a, 0x8d, 0xfa, 0xbc, 0xa7, 0xae, 0xe7, 0x0e, 0xa9, 0x7e, 0x01, 0xa0, 0xf2, 0x31, 0x33,
    0x12, 0x61, 0xfb, 0x65, 0x03, 0x5f, 0x24, 0xd6, 0xdf, 0x31, 0x7c, 0xf4, 0xac, 0x5b, 0xd3, 0x78, 0x74, 0x1b, 0x77, 0xe3,
    0x31, 0xb7, 0x7c, 0x8a, 0xc3, 0xa1, 0x67, 0x2c, 0x96, 0xf6, 0xc1, 0x5a, 0xd3, 0x87, 0xb2, 0xcb, 0xcb, 0x10, 0x7e, 0x4b,
    0x78, 0x22, 0x35, 0x7b, 0x6d, 0x63, 0xcf, 0xb0, 0x95, 0x5f, 0xcc, 0x45, 0x7b, 0x98, 0x8a, 0x83, 0x3a, 0x79, 0x5b, 0x8b,
    0xb8, 0xe8, 0x2a, 0x79, 0x47, 0x8e, 0xc7, 0xf0, 0x27, 0x3e, 0xd7, 0x52, 0x06, 0x71, 0x1f, 0xc0, 0xa5, 0xf2, 0x79, 0x0d,
    0x9d, 0x9a, 0xbc, 0xb6, 0xba, 0x88, 0x38, 0x37, 0xef, 0xbd, 0xfe, 0x8c, 0xe2, 0x67, 0x49, 0xac, 0xf9, 0x1a, 0xe2, 0x16,
    0xb9, 0xcd, 0x99, 0x43, 0xeb, 0x95, 0xda, 0xdb, 0x90, 0xce, 0xc6, 0x0f, 0xa2, 0x80, 0x0e, 0x78, 0xad, 0x1b, 0x63, 0xf5,
    0xef, 0xfd, 0xe1, 0xe8, 0xdb, 0xe9, 0xfa, 0xda, 0xea, 0xb7, 0xd3, 0x07, 0xe6, 0xf8, 0xea, 0x61, 0xf7, 0xfe, 0xc6, 0xf5,
    0x1d, 0x7b, 0xa9, 0x54, 0x2e, 0xc1, 0x43, 0x99, 0xa2, 0x5b, 0xdf, 0xab, 0x09, 0xd3, 0x4b, 0xe0, 0xf0, 0x06, 0x98, 0x73,
    0xe3, 0xdd, 0xcd, 0x45, 0x0f, 0x9e, 0x3c, 0x4e, 0xbd, 0xce, 0x8c, 0x63, 0x70, 0x86, 0xe1, 0x79, 0x5b, 0x1f, 0x59, 0x7e,
    0xef, 0xac, 0x2e, 0x17, 0x7d, 0xc6, 0x19, 0xb5, 0x2c, 0xd8, 0xb8, 0xb8, 0xdb, 0x0f, 0xa1, 0x35, 0xdd, 0x47, 0xb4, 0x76,
    0x01, 0x8c, 0xc8, 0xe4, 0xb2, 0xe6, 0x1a, 0x16, 0xb3, 0x01, 0x21, 0x28, 0xa9, 0x6b, 0xf4, 0xb8, 0xb5, 0xf9, 0x9a, 0xce,
    0x73, 0x95, 0x23, 0x4b, 0x5b, 0xf3, 0xd3, 0x9a, 0xe0, 0x46, 0x9e, 0x99, 0xe6, 0x67, 0x58, 0x18, 0x7d, 0x05, 0x31, 0xf9,
    0x3e, 0x16, 0xd0, 0xac, 0x31, 0xc3, 0xfd, 0xb0, 0xf9, 0x08, 0x7f, 0xf5, 0x4c, 0xc2, 0x36, 0xa9, 0x37, 0x13, 0xa0, 0x49,
    0xcc, 0x59, 0x0f, 0x5b, 0x8c, 0x38, 0x8f, 0x28, 0x84, 0x5c, 0xad, 0x8e, 0xbd, 0x4e, 0x13, 0x49, 0xb0, 0xa7, 0xb7, 0xaf,
    0xf3, 0x1f, 0xb5, 0xa2, 0xcc, 0xca, 0x95, 0x0c, 0xd3, 0x0e, 0x26, 0x0e, 0xe2, 0x14, 0x19, 0x02, 0x91, 0x51, 0xb0, 0x93,
    0xda, 0xef, 0xb7, 0xa7, 0xf4, 0xd5, 0xda, 0x20, 0x9e, 0x66, 0xfc, 0x31, 0x4f, 0xf3, 0x8d, 0xdd, 0xec, 0xa6, 0xd2, 0x6c,
    0x9f, 0xbf, 0x10, 0x68, 0x85, 0x2f, 0x13, 0x02, 0xd8, 0xe6, 0x33, 0xee, 0x49, 0x69, 0x8a, 0xed, 0x21, 0x78, 0xae, 0x2f,
    0x40, 0x7a, 0x5b, 0xea, 0xe2, 0xfc, 0xdb, 0x8e, 0xd5, 0xeb, 0x89, 0xe6, 0x0a, 0x89, 0xdf, 0x8b, 0xf7, 0xe9, 0xd3, 0xa8,
    0x1f, 0xe2, 0x7d, 0x1d, 0xb5, 0xba, 0x90, 0xb1, 0x7e, 0xd6, 0x93, 0xd7, 0xfe, 0xbf, 0xed, 0x35, 0xed, 0xcb, 0x7c, 0x92,
    0x7c, 0x2f, 0x28, 0xf2, 0xa5, 0xdd, 0xed, 0xbc, 0xee, 0xb4, 0x84, 0x2e, 0x35, 0x71, 0x66, 0x76, 0xb6, 0xc2, 0x52, 0xef,
    0x80, 0xa2, 0x99, 0xd9, 0xbb, 0x51, 0xd7, 0x62, 0xf3, 0xe1, 0xad, 0x19, 0x5f, 0x17, 0xa7, 0x83, 0xc6, 0xd1, 0xf8, 0x8b,
    0x5e, 0x8f, 0xfa, 0x6f, 0x74, 0x77, 0x1d, 0x5b, 0xa7, 0xb3, 0x19, 0x52, 0x64, 0x16, 0x0a, 0xde, 0x34, 0x3c, 0xa0, 0x1e,
    0xb9, 0xc2, 0x30, 0x45, 0xa9, 0xb3, 0xe5, 0x44, 0xd2, 0xd7, 0xe6, 0xde, 0x5e, 0xef, 0x71, 0x2f, 0xdf, 0xf1, 0x6d, 0xad,
    0x2c, 0x9a, 0xe2, 0x27, 0xd5, 0x04, 0x6f, 0xb2, 0xd7, 0x99, 0x21, 0xee, 0x9b, 0xf5, 0x1b, 0xad, 0xa0, 0x5d, 0x2b, 0xa5,
    0x67, 0xf9, 0x72, 0x64, 0x49, 0x92, 0x7a, 0x6a, 0xa0, 0xf2, 0x66, 0xc2, 0x2f, 0xd8, 0x51, 0xaa, 0x6a, 0x6c, 0xae, 0x4a,
    0xc7, 0xd9, 0xd4, 0xb8, 0x18, 0x5f, 0x97, 0xc0, 0x2b, 0x95, 0xf2, 0x49, 0xc3, 0xde, 0xb5, 0x10, 0xeb, 0xda, 0xdd, 0x41,
    0xd5, 0x21, 0xf0, 0xe2, 0xaa, 0xe5, 0xe4, 0x74, 0x4c, 0x2f, 0xda, 0xd9, 0x58, 0x75, 0xb1, 0xd4, 0xb6, 0x24, 0x9b, 0x4e,
    0xe4, 0xad, 0x4a, 0x97, 0x4c, 0x2f, 0x0d, 0x90, 0x6d, 0x19, 0xf1, 0x23, 0x1e, 0xab, 0x1d, 0x99, 0x35, 0x5f, 0xd4, 0x79,
    0xad, 0xeb, 0xb3, 0x3a, 0x23, 0xb9, 0x25, 0xab, 0x9f, 0xc9, 0x42, 0x96, 0xe4, 0x76, 0x75, 0x46, 0x48, 0xf9, 0xc0, 0xd9,
    0xb2, 0xa9, 0xf8, 0xe5, 0xab, 0xf6, 0x96, 0x78, 0xf0, 0x39, 0x3b, 0xab, 0x26, 0x89, 0x7c, 0x42, 0x62, 0x45, 0x68, 0xb2,
    0x4a, 0xef, 0xee, 0xd5, 0x35, 0x4f, 0xd7, 0xdf, 0xe1, 0x54, 0x01, 0xd9, 0x62, 0x5d, 0x44, 0x08, 0xe2, 0xf2, 0x25, 0xb4,
    0x75, 0x08, 0x32, 0xf8, 0xc5, 0xaf, 0x30, 0xdf, 0x26, 0xc6, 0x32, 0xc6, 0xcc, 0x7c, 0x7a, 0x4d, 0x5f, 0xfd, 0x89, 0xf8,
    0x95, 0x7c, 0x06, 0xbf, 0xb4, 0xe2, 0x70, 0x7d, 0x7b, 0xce, 0xfa, 0xf1, 0xaa, 0x87, 0xaa, 0xd9, 0x6b, 0x27, 0xb9, 0x5b,
    0x73, 0x15, 0x59, 0xa9, 0xce, 0x35, 0x85, 0x86, 0x4f, 0x98, 0x77, 0xbe, 0x9a, 0x42, 0x23, 0x9b, 0x4a, 0xca, 0x5c, 0xcd,
    0xa2, 0x73, 0xe3, 0x82, 0xb6, 0x6e, 0xf1, 0x0b, 0x16, 0xa4, 0x91, 0x33, 0x0b, 0xb6, 0x4b, 0x20, 0x37, 0x2f, 0xb8, 0x58,
    0x06, 0xf9, 0x05, 0x6b, 0xcf, 0x4d, 0x22, 0xf1, 0xcd, 0x8d, 0x05, 0x96, 0x1b, 0x79, 0x69, 0xde, 0xee, 0xfd, 0x24, 0x9b,
    0x5b, 0x5a, 0xc0, 0x62, 0x2b, 0x94, 0x1e, 0xf9, 0x9e, 0xcb, 0x75, 0x2c, 0x49, 0xd4, 0x6b, 0x64, 0x20, 0x9b, 0xbd, 0x75,
    0x49, 0x21, 0xb1, 0xe4, 0x16, 0x43, 0x6f, 0x1f, 0x30, 0x13, 0x4e, 0xcb, 0x40, 0xaa, 0x5b, 0xaf, 0xba, 0xa8, 0xea, 0x16,
    0x14, 0x6a, 0x05, 0x93, 0x32, 0x90, 0xbf, 0x45, 0xf9, 0x04, 0x91, 0xb8, 0x38, 0x48, 0xfc, 0x8f, 0x8c, 0xa2, 0x77, 0x63,
    0x2c, 0x56, 0xdb, 0x2a, 0x08, 0xbd, 0xd5, 0xfb, 0xb3, 0x27, 0xe3, 0x41, 0x98, 0x8b, 0xe3, 0x34, 0xf9, 0xcd, 0xa9, 0x27,
    0x01, 0xb9, 0xe7, 0xde, 0xb2, 0xb0, 0xef, 0x01, 0x7f, 0xd2, 0xe1, 0x71, 0x99, 0x42, 0x5e, 0xc3, 0xa4, 0xcc, 0x77, 0xee,
    0x5b, 0x7b, 0x9a, 0x72, 0x8e, 0x03, 0x37, 0xf9, 0x02, 0x13, 0x33, 0x1f, 0xb4, 0xd7, 0xb0, 0x59, 0x07, 0x03, 0x5b, 0x2b,
    0xff, 0x0f, 0x1f, 0x24, 0xc3, 0x8a, 0xcc, 0x46, 0x00, 0x00,
};

// estilo.css: 4693 bytes, 1588 compactado
const uint8_t kWebAsset2[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x03, 0xa5, 0x57, 0x4d, 0x6f, 0xe3, 0x36, 0x10, 0xbd, 0xfb, 0x57,
    0x10, 0xbb, 0x58, 0xc0, 0xee, 0x5a, 0x82, 0x24, 0x5b, 0x4e, 0x62, 0xa3, 0x87, 0xde, 0xda, 0x6b, 0x8b, 0x1e, 0x8a, 0xa2,
    0x87, 0xb1, 0x44, 0xd9, 0xc4, 0x52, 0xa2, 0x96, 0xa2, 0x9c, 0xb8, 0x8b, 0xfc, 0xf7, 0xce, 0x90, 0xa2, 0x2c, 0xc9, 0x76,
    0x76, 0x83, 0x22, 0x80, 0x92, 0x90, 0x33, 0xc3, 0xe1, 0x9b, 0x37, 0x1f, 0xdc, 0x6a, 0xa5, 0x0c, 0xfb, 0x36, 0x0b, 0x82,
    0xa2, 0xad, 0x72, 0x15, 0xc4, 0x5b, 0xf6, 0x91, 0xf3, 0x22, 0x2e, 0xd2, 0x5d, 0xbf, 0x96, 0xe0, 0x5a, 0xf6, 0x94, 0x47,
    0x39, 0xd0, 0x9a, 0xe1, 0x2f, 0x46, 0xe1, 0x4a, 0x0c, 0x49, 0x94, 0x64, 0xb4, 0xd2, 0xb4, 0x70, 0xe2, 0xb8, 0xb2, 0x86,
    0x34, 0xdd, 0x3c, 0xd2, 0x4a, 0x0d, 0xa2, 0xe2, 0x72, 0xcb, 0xf4, 0x61, 0x0f, 0xf3, 0x24, 0x4d, 0x97, 0xec, 0xf2, 0x89,
    0xc2, 0xa7, 0x64, 0x41, 0x42, 0x7b, 0xa5, 0x73, 0xf0, 0x32, 0x9b, 0x25, 0x5b, 0x25, 0x4b, 0xb6, 0x5e, 0x93, 0x40, 0xec,
    0x04, 0x72, 0xde, 0x18, 0xf8, 0xda, 0x92, 0xe9, 0x2c, 0x5d, 0x45, 0xab, 0xc8, 0x1e, 0x06, 0x82, 0xb4, 0x3e, 0x6e, 0xf6,
    0xeb, 0x4d, 0x16, 0xef, 0x66, 0x99, 0x92, 0x4a, 0x07, 0x4d, 0x76, 0xe4, 0x25, 0x0a, 0x4a, 0x71, 0x38, 0x9a, 0xdd, 0xec,
    0x75, 0xf6, 0x13, 0xfb, 0xc6, 0xf6, 0xea, 0x25, 0x68, 0xc4, 0xbf, 0xa2, 0x3a, 0x6c, 0x19, 0x1d, 0xc6, 0x35, 0x9e, 0xf9,
    0xb2, 0x63, 0xaf, 0xb3, 0xbd, 0xca, 0xcf, 0x78, 0xe9, 0x12, 0xf4, 0x41, 0x54, 0x5b, 0x86, 0x86, 0x0b, 0x55, 0x99, 0xa0,
    0x80, 0x52, 0xc8, 0xf3, 0x96, 0x35, 0xe7, 0xc6, 0xf0, 0x32, 0x68, 0xc5, 0x92, 0x05, 0x50, 0xd7, 0x92, 0x07, 0x6e, 0x65,
    0xc9, 0x3e, 0xfc, 0xc1, 0x0f, 0x8a, 0xb3, 0x3f, 0x7f, 0xfb, 0xb0, 0x64, 0xbf, 0xab, 0xbd, 0x32, 0x6a, 0xc9, 0x7e, 0xe5,
    0xf2, 0xc4, 0x8d, 0xc8, 0x60, 0xc9, 0x7e, 0xd1, 0x02, 0xe4, 0x92, 0x35, 0x50, 0x35, 0x41, 0xc3, 0xb5, 0x28, 0x76, 0x33,
    0x89, 0x48, 0x04, 0x47, 0x4e, 0x7e, 0x6d, 0x59, 0x1c, 0xa6, 0x9d, 0xc7, 0x5b, 0x76, 0x02, 0x3d, 0xef, 0xd0, 0xc4, 0xdb,
    0xee, 0x21, 0xfb, 0x72, 0xd0, 0x0a, 0xf1, 0x46, 0x44, 0x20, 0x47, 0x33, 0xc1, 0x81, 0x7e, 0xf3, 0xca, 0xcc, 0xb9, 0x94,
    0xa2, 0x6e, 0x38, 0x03, 0xc3, 0xd2, 0xe8, 0x13, 0x8b, 0x3e, 0x2d, 0x3b, 0xe5, 0x2e, 0x64, 0x8b, 0xab, 0xa5, 0x64, 0xc1,
    0xe2, 0x28, 0xfa, 0xb4, 0x60, 0x85, 0x78, 0xe1, 0x39, 0xe1, 0x11, 0xd6, 0x80, 0x57, 0x05, 0x44, 0xa5, 0x84, 0x97, 0xe0,
    0x59, 0xe4, 0xe6, 0xb8, 0x65, 0x0f, 0x9b, 0xa8, 0x46, 0x3c, 0x7a, 0x18, 0x18, 0xb4, 0x46, 0xed, 0x58, 0x0d, 0x79, 0x6e,
    0x41, 0x8b, 0x37, 0xf5, 0x0b, 0x8b, 0x13, 0xfc, 0xac, 0xad, 0xe0, 0xeb, 0xec, 0x18, 0x5b, 0x0b, 0x1e, 0x36, 0x66, 0x61,
    0x43, 0x8c, 0x11, 0xfa, 0x4c, 0x42, 0x59, 0xcf, 0xe3, 0x30, 0x49, 0x35, 0x21, 0xb5, 0x3e, 0x3d, 0x2f, 0xf1, 0xbe, 0x0f,
    0xf8, 0xcf, 0xc2, 0x6a, 0x26, 0x43, 0x4d, 0xfa, 0x09, 0x37, 0xb8, 0x37, 0x32, 0x11, 0x87, 0xb1, 0x5d, 0x42, 0xe9, 0x15,
    0x4a, 0xe7, 0xa2, 0xa9, 0x25, 0x60, 0x3c, 0x0a, 0xc9, 0xf1, 0x74, 0xc0, 0xe0, 0x56, 0x81, 0xc0, 0x38, 0x34, 0x78, 0x1a,
    0x02, 0xc3, 0xf5, 0x8e, 0x1d, 0xa0, 0x46, 0x73, 0x61, 0x7a, 0x65, 0xaa, 0x33, 0x14, 0x36, 0xed, 0x7e, 0x78, 0x70, 0x98,
    0xe0, 0x06, 0x9d, 0xbe, 0x63, 0xa3, 0x38, 0x58, 0x0e, 0x5b, 0x47, 0xc3, 0x0c, 0xb4, 0x01, 0x45, 0xfc, 0x19, 0xc4, 0xc4,
    0x49, 0x39, 0x5e, 0xa3, 0x98, 0xa3, 0x13, 0x1e, 0x83, 0xd8, 0x34, 0x4a, 0x8a, 0xbc, 0x13, 0xb0, 0x9c, 0xee, 0xf7, 0x03,
    0x8a, 0x60, 0x8b, 0xde, 0x12, 0x86, 0x43, 0x5c, 0xd7, 0x84, 0xeb, 0xe6, 0x82, 0x7d, 0x60, 0x54, 0xed, 0x96, 0xad, 0x07,
    0xc4, 0xfb, 0x9c, 0x3c, 0xb8, 0xe9, 0x62, 0x89, 0xf2, 0x03, 0x42, 0xd1, 0x3d, 0x2f, 0xd7, 0x5b, 0xf7, 0xd7, 0x43, 0x3b,
    0x70, 0x12, 0xcd, 0x95, 0x19, 0x9f, 0x55, 0x8b, 0x0e, 0xaf, 0xe7, 0xce, 0xd4, 0x26, 0x72, 0x4a, 0x95, 0x32, 0x70, 0xef,
    0xe8, 0x01, 0xc0, 0x94, 0xc6, 0x0e, 0xe2, 0x4c, 0xe5, 0x1c, 0x15, 0xc6, 0x7b, 0xd6, 0xad, 0x11, 0xa9, 0x29, 0xcd, 0xe3,
    0xe4, 0x01, 0x49, 0xd1, 0x7f, 0x30, 0xd3, 0xd7, 0x8b, 0x01, 0x2e, 0x44, 0x8a, 0xc4, 0x69, 0x8e, 0xf1, 0xf3, 0xc0, 0x64,
    0x78, 0x86, 0x56, 0x92, 0x8e, 0xeb, 0x28, 0x4c, 0x34, 0xdf, 0x31, 0x0f, 0x87, 0xe3, 0x6f, 0xcf, 0x9b, 0xbd, 0x54, 0xd9,
    0x97, 0xb1, 0x62, 0x26, 0x74, 0x66, 0xf5, 0x0b, 0x21, 0xb1, 0x40, 0x7d, 0x2c, 0x8a, 0x62, 0xc7, 0x1a, 0xdc, 0xfb, 0x42,
    0x65, 0x06, 0x22, 0xe0, 0x59, 0xe4, 0x17, 0x7c, 0x9a, 0xc4, 0xb7, 0x4c, 0x84, 0xaa, 0xea, 0xad, 0x5c, 0x01, 0xeb, 0x0d,
    0x5e, 0x6d, 0xdc, 0xb0, 0x63, 0x0b, 0x1a, 0x9a, 0x1a, 0xeb, 0xd8, 0xd5, 0xc5, 0xd4, 0x93, 0x55, 0x98, 0x8c, 0x6d, 0x50,
    0xf9, 0x18, 0x63, 0xbf, 0x09, 0x53, 0x02, 0x8b, 0x36, 0x02, 0xa8, 0xb2, 0x23, 0x05, 0xb1, 0x14, 0x79, 0x2e, 0x39, 0x02,
    0xa3, 0x90, 0x3b, 0x80, 0xa2, 0x7b, 0x68, 0x38, 0x15, 0x26, 0x97, 0x47, 0x1a, 0xe4, 0x6e, 0x74, 0x13, 0x1f, 0xee, 0x5a,
    0x09, 0xca, 0xb2, 0x80, 0x9f, 0x50, 0x0a, 0xc3, 0x50, 0xa9, 0x8a, 0xdf, 0xc3, 0xe2, 0x73, 0xef, 0xcb, 0x00, 0xd8, 0x11,
    0xc1, 0x1e, 0x3a, 0x82, 0x49, 0x7e, 0xe0, 0x95, 0xbd, 0xb2, 0x14, 0x0d, 0xba, 0x6d, 0xce, 0x92, 0x7b, 0xdb, 0x17, 0x2a,
    0xdc, 0x26, 0xf5, 0x98, 0x64, 0xc4, 0x94, 0x7b, 0x59, 0xec, 0x4f, 0x91, 0xe2, 0x3b, 0x95, 0xc4, 0x63, 0xd1, 0xd7, 0x92,
    0x75, 0xea, 0x6b, 0x07, 0x94, 0x0a, 0xf1, 0x27, 0x4f, 0x49, 0xcf, 0xfb, 0xd8, 0x1b, 0x13, 0x95, 0x2d, 0xee, 0x1d, 0xcb,
    0xba, 0x10, 0x75, 0x6e, 0x79, 0x46, 0x76, 0xff, 0x4e, 0xf8, 0x9c, 0x12, 0x69, 0xd1, 0x72, 0xd5, 0x14, 0x4a, 0x97, 0x5b,
    0xf7, 0xa7, 0x04, 0xc3, 0xff, 0x9a, 0x53, 0xf7, 0xeb, 0x4a, 0xa6, 0x3f, 0x3f, 0xc4, 0xe6, 0x26, 0x6e, 0x17, 0xa4, 0x31,
    0xb5, 0xbc, 0x3c, 0x60, 0x91, 0xb2, 0xfd, 0xcf, 0x15, 0xa9, 0xd5, 0xa4, 0x48, 0x79, 0x6e, 0xa1, 0x86, 0xe1, 0x36, 0x19,
    0xfa, 0x2b, 0x1d, 0xb4, 0xc8, 0x77, 0xf6, 0x8b, 0x9d, 0xa9, 0xac, 0xc9, 0xa5, 0x00, 0x11, 0x6e, 0xcb, 0x0a, 0xbd, 0xd6,
    0xbc, 0xe6, 0x60, 0xe6, 0x94, 0x64, 0x41, 0x21, 0xcc, 0x92, 0x2a, 0x11, 0x76, 0x93, 0x79, 0x9c, 0x62, 0x77, 0xc0, 0x94,
    0x2e, 0xf4, 0x62, 0x31, 0xaa, 0xc8, 0x5d, 0x15, 0x1e, 0xf4, 0x0b, 0x7f, 0x64, 0x2e, 0x4e, 0xbd, 0x83, 0x81, 0xe4, 0x85,
    0xb9, 0xf6, 0xd2, 0x97, 0xd2, 0x8e, 0x12, 0x9d, 0x94, 0x2f, 0xf5, 0xbd, 0x21, 0x33, 0x2d, 0x3d, 0x8f, 0xc9, 0x5b, 0xb4,
    0x70, 0x4a, 0xf9, 0xdd, 0x2e, 0x86, 0x2d, 0x28, 0xed, 0x5b, 0xc9, 0xa8, 0x34, 0xda, 0x15, 0xb4, 0x27, 0x28, 0x81, 0xaa,
    0xb6, 0xc4, 0xf6, 0x9e, 0x61, 0xe4, 0x60, 0xdf, 0x4a, 0xd0, 0xb4, 0xd0, 0xb8, 0x03, 0x60, 0xcf, 0x25, 0x5c, 0x2e, 0x87,
    0x8e, 0x48, 0xc0, 0xee, 0xbd, 0x65, 0xfe, 0xaf, 0xdd, 0xb8, 0x76, 0xdd, 0xa8, 0x9b, 0x17, 0x33, 0x26, 0xdf, 0x56, 0xe6,
    0x18, 0x64, 0x47, 0x21, 0xf3, 0x79, 0xf5, 0x79, 0xb5, 0x58, 0xb2, 0x7e, 0xeb, 0x38, 0xd9, 0xc2, 0x33, 0x5d, 0xd6, 0x13,
    0xbb, 0x31, 0x5a, 0x76, 0x14, 0x1a, 0xda, 0x3a, 0x0e, 0x94, 0xf3, 0x89, 0x34, 0xa1, 0x3b, 0x4c, 0x3f, 0xd7, 0xc6, 0xf1,
    0xf7, 0xca, 0xe1, 0xdd, 0xcf, 0x4f, 0xc6, 0xa8, 0xf2, 0x7e, 0xdf, 0x7b, 0x1f, 0x48, 0x46, 0x87, 0xba, 0x15, 0xa5, 0xf3,
    0xe6, 0x5d, 0x4d, 0x8a, 0x66, 0xa3, 0xff, 0x4f, 0xdc, 0x24, 0xb9, 0x41, 0xdc, 0x07, 0xc7, 0x5c, 0x07, 0x00, 0x1d, 0x26,
    0xc9, 0xd9, 0xeb, 0x22, 0x42, 0xdf, 0x20, 0x17, 0x9a, 0x67, 0x46, 0xa8, 0xca, 0x86, 0x17, 0x4f, 0xeb, 0xcd, 0x24, 0x83,
    0x91, 0x64, 0xe2, 0xbd, 0x35, 0x18, 0x22, 0xff, 0x70, 0xd2, 0xe8, 0x6a, 0xcb, 0xd0, 0x90, 0x56, 0xcf, 0x77, 0x86, 0x9d,
    0x91, 0xb1, 0xb5, 0x33, 0x86, 0xc5, 0x0b, 0x15, 0x97, 0x58, 0x8c, 0xea, 0xd6, 0xe7, 0x02, 0x95, 0xa6, 0x23, 0x42, 0x6f,
    0xae, 0x04, 0xfe, 0x36, 0xe7, 0x9a, 0xff, 0xfc, 0xa1, 0x86, 0xa6, 0x79, 0xc6, 0x90, 0x7d, 0xf8, 0x67, 0xbc, 0x8e, 0x01,
    0xda, 0x73, 0x4d, 0xab, 0xc4, 0x0d, 0xd0, 0x9c, 0x88, 0x3c, 0x20, 0x85, 0x2b, 0xc4, 0xe1, 0x88, 0x12, 0xbe, 0xa6, 0xd9,
    0x71, 0xe6, 0xbb, 0x73, 0xd1, 0xa0, 0x82, 0xb9, 0x16, 0xf1, 0x3a, 0xcb, 0xb9, 0x01, 0x21, 0x9b, 0xd1, 0x94, 0xb6, 0xa1,
    0x73, 0xac, 0xf7, 0x6d, 0x89, 0xab, 0x67, 0xe2, 0x47, 0xab, 0x1b, 0x22, 0x48, 0xd7, 0x94, 0xee, 0x10, 0x03, 0x2b, 0xf2,
    0x11, 0xee, 0x04, 0xeb, 0x59, 0x53, 0x68, 0xe8, 0x3b, 0x99, 0x1b, 0x6f, 0x82, 0xdd, 0x1b, 0xbb, 0x0d, 0x5c, 0xdf, 0x14,
    0x62, 0xfa, 0x49, 0xfa, 0x96, 0x91, 0x29, 0xde, 0xbc, 0xf7, 0x7c, 0xd4, 0xc3, 0xc4, 0xb2, 0x33, 0xe7, 0x24, 0x7c, 0xd7,
    0x77, 0x1c, 0x44, 0x63, 0x50, 0x62, 0x27, 0xb1, 0x78, 0x1c, 0xc6, 0x22, 0xda, 0xbd, 0xdd, 0x38, 0xba, 0xc4, 0x73, 0xe1,
    0xb8, 0x42, 0xd9, 0xfb, 0x16, 0x36, 0x3c, 0x43, 0x7d, 0x4c, 0xed, 0x69, 0x27, 0xea, 0x14, 0x6f, 0xbc, 0x6a, 0xbe, 0x4b,
    0x87, 0xde, 0x78, 0x8d, 0xd7, 0x3d, 0xfc, 0x80, 0xe1, 0x81, 0xdb, 0xf7, 0x6c, 0x8f, 0x5b, 0xa2, 0x35, 0xbf, 0xc5, 0x68,
    0xc0, 0x5e, 0x72, 0x2a, 0x33, 0xaa, 0x86, 0x4c, 0x98, 0xb3, 0xc5, 0xef, 0x72, 0xdd, 0x9c, 0x17, 0xd0, 0x4a, 0x57, 0x2e,
    0x41, 0x7f, 0x6d, 0xc5, 0x49, 0x0d, 0x83, 0xd8, 0x75, 0xfa, 0xdb, 0x89, 0x6f, 0xf3, 0x75, 0xa0, 0xe7, 0x33, 0xb1, 0xd7,
    0xf6, 0x63, 0xd3, 0xad, 0x4c, 0x1b, 0x3f, 0xc8, 0x7a, 0x1e, 0x0d, 0x45, 0x71, 0x36, 0x38, 0x70, 0x2b, 0x39, 0xea, 0x1b,
    0x43, 0xb5, 0x4d, 0xa7, 0x36, 0xc8, 0xda, 0xeb, 0x1e, 0xe3, 0x5f, 0xb7, 0xad, 0x08, 0x4a, 0x55, 0xa9, 0x06, 0x81, 0xe0,
    0x58, 0x0a, 0xfd, 0x9f, 0x93, 0x4e, 0xf4, 0xe8, 0x2c, 0x42, 0xcf, 0xcc, 0x3b, 0x63, 0x8f, 0x6d, 0x22, 0x39, 0xcf, 0x94,
    0x06, 0x07, 0x47, 0x3f, 0x24, 0x16, 0x20, 0x5e, 0x60, 0xf2, 0xe8, 0x9b, 0x3e, 0x84, 0xa2, 0xee, 0x81, 0x79, 0xfd, 0x62,
    0xb2, 0x0f, 0xce, 0x1f, 0xe7, 0x2d, 0xe1, 0x2f, 0x39, 0x3e, 0xdc, 0xc6, 0x75, 0xc4, 0x15, 0xac, 0xe9, 0x10, 0x11, 0x87,
    0x0e, 0xe7, 0x77, 0xb5, 0x9c, 0xce, 0xfc, 0x16, 0xbb, 0x8b, 0x39, 0xdf, 0x0a, 0xaf, 0xab, 0xe8, 0xd3, 0x71, 0xe4, 0xe1,
    0xba, 0x0d, 0xd8, 0x41, 0xd8, 0xe2, 0x36, 0x18, 0x01, 0xdb, 0x1a, 0x73, 0x20, 0x03, 0x1a, 0x0f, 0x46, 0x17, 0x7b, 0x13,
    0x82, 0x09, 0x68, 0x4f, 0x4f, 0x4f, 0x23, 0x78, 0x23, 0xfb, 0x9e, 0x26, 0xa6, 0xbb, 0x3a, 0x73, 0xc2, 0x1b, 0x88, 0x0c,
    0xa4, 0x6f, 0xfa, 0xfe, 0x5d, 0x80, 0xbe, 0xe3, 0x3e, 0xd4, 0x97, 0x86, 0x7c, 0x7c, 0xa3, 0x21, 0xbf, 0xce, 0xfe, 0x03,
    0x8a, 0x13, 0xd5, 0x1a, 0x35, 0x12, 0x00, 0x00,
};

// protocolo.js: 11290 bytes, 3121 compactado
const uint8_t kWebAsset3[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x03, 0xa5, 0x59, 0xdb, 0x72, 0xdb, 0x38, 0x12, 0x7d, 0xd7, 0x57,
    0x20, 0xaa, 0xa9, 0x14, 0x39, 0x51, 0x68, 0xdd, 0xec, 0xc4, 0x72, 0x6c, 0x97, 0x62, 0x3b, 0x13, 0x6f, 0x29, 0x91, 0xd7,
    0x72, 0xbc, 0xbb, 0xa5, 0xd2, 0x6a, 0x20, 0x12, 0x92, 0xa9, 0x50, 0x04, 0x87, 0x17, 0xc5, 0x1e, 0x47, 0x1f, 0x33, 0xb5,
    0x0f, 0x5b, 0xfb, 0xb0, 0x5f, 0xe1, 0x1f, 0xdb, 0xee, 0x06, 0x78, 0x91, 0x28, 0xdb, 0x99, 0xda, 0xa9, 0x8c, 0x24, 0x36,
    0xc0, 0x46, 0xa3, 0x2f, 0xa7, 0x0f, 0x60, 0x71, 0x1b, 0xc8, 0x30, 0x66, 0xb6, 0xf4, 0xa3, 0x98, 0x5d, 0x5c, 0xf6, 0xaf,
    0xfa, 0x27, 0xfd, 0x5e, 0x9f, 0x1d, 0xb2, 0xd6, 0x41, 0x45, 0x14, 0xc7, 0x3e, 0xf4, 0x2f, 0x3f, 0x75, 0xaf, 0xb6, 0x8d,
    0x7c, 0x1e, 0xbf, 0x87, 0xd7, 0xce, 0x06, 0x30, 0xd4, 0x78, 0x53, 0x1a, 0xbb, 0x38, 0xbb, 0xfc, 0x70, 0x8e, 0x63, 0xed,
    0x8d, 0xa1, 0xc1, 0xd9, 0x27, 0x7c, 0xb1, 0x8b, 0x2a, 0xeb, 0xb7, 0xd3, 0xe9, 0xc6, 0xf0, 0xf9, 0x29, 0xc8, 0xef, 0x99,
    0xeb, 0x4f, 0x65, 0x87, 0x35, 0x6b, 0x2c, 0x10, 0xe1, 0xd4, 0xf5, 0x3a, 0xac, 0x55, 0x83, 0x09, 0x0b, 0xee, 0x3b, 0x20,
    0x7e, 0x53, 0x63, 0x22, 0x8a, 0x79, 0xec, 0x46, 0xb1, 0x6b, 0xf3, 0xa8, 0xc3, 0xde, 0xb2, 0xd5, 0x86, 0x9a, 0xab, 0xee,
    0xa7, 0xa2, 0x9e, 0x76, 0xae, 0xa8, 0x59, 0x2f, 0x68, 0x6a, 0x6f, 0x6a, 0xda, 0xdd, 0xc3, 0x51, 0x7f, 0xea, 0xce, 0x3a,
    0x6c, 0xbf, 0x95, 0xfe, 0xbe, 0x6e, 0xc2, 0x1a, 0x8d, 0xec, 0xa9, 0x01, 0x4f, 0x75, 0x5c, 0x52, 0xad, 0xf5, 0x4b, 0xaf,
    0xff, 0xbe, 0xdb, 0x43, 0x37, 0xb4, 0x52, 0x11, 0xed, 0xbe, 0x37, 0xbe, 0x6e, 0xa2, 0x74, 0x7f, 0xc3, 0xb6, 0x93, 0x4f,
    0x6a, 0x8f, 0x3c, 0xf0, 0x60, 0xd1, 0xb0, 0xc3, 0x40, 0x73, 0xc4, 0xbd, 0x25, 0x0f, 0x2f, 0x85, 0xeb, 0xbb, 0xb6, 0x8b,
    0x32, 0xd8, 0xfa, 0x94, 0x4f, 0x42, 0x98, 0x40, 0x7b, 0x9f, 0x85, 0x7c, 0xc9, 0x1d, 0x19, 0x92, 0xc9, 0x0b, 0xe1, 0xb8,
    0x61, 0xcf, 0x9d, 0xc1, 0xd0, 0xae, 0x7e, 0x3a, 0x15, 0x91, 0x47, 0x02, 0xb0, 0xff, 0x77, 0x11, 0xa2, 0x86, 0x37, 0x25,
    0xa7, 0x0c, 0xce, 0xaf, 0x70, 0xe1, 0x8a, 0xb4, 0x5d, 0x19, 0xc1, 0xee, 0xc1, 0x13, 0xdc, 0x16, 0x6e, 0x2c, 0xc9, 0x84,
    0x58, 0x2d, 0x41, 0x4b, 0xf3, 0x59, 0xc2, 0x43, 0x47, 0xf9, 0x08, 0x56, 0x07, 0x2d, 0x6e, 0x28, 0x13, 0x5c, 0xbc, 0xe2,
    0x88, 0x08, 0xb4, 0xdd, 0x08, 0xdb, 0xc5, 0x41, 0x5c, 0x9f, 0xcf, 0x5c, 0x5b, 0xd2, 0xca, 0xae, 0xbf, 0xe4, 0x9e, 0x9b,
    0x86, 0xe8, 0x56, 0xd8, 0x49, 0x4c, 0x1a, 0xdf, 0xd6, 0x2a, 0x9b, 0xb6, 0x9c, 0x0d, 0xae, 0xba, 0xa7, 0x7d, 0xf2, 0x43,
    0x24, 0x17, 0xc2, 0x8f, 0x45, 0x0f, 0x2c, 0x49, 0x42, 0x4e, 0xb6, 0x2c, 0xa4, 0x23, 0x07, 0x62, 0x96, 0x84, 0xca, 0x9c,
    0x58, 0x78, 0x9c, 0x76, 0x3e, 0xb9, 0x0b, 0x78, 0x84, 0x01, 0x57, 0xdb, 0x26, 0xfb, 0x1a, 0x7b, 0x6c, 0x9b, 0x72, 0xda,
    0x6a, 0x61, 0x56, 0x49, 0xa9, 0xc7, 0x63, 0xe1, 0x83, 0xb3, 0xaf, 0xd1, 0x64, 0x54, 0x5f, 0x52, 0xd3, 0xbd, 0x3e, 0x1f,
    0xf4, 0x31, 0x87, 0x87, 0xd5, 0xd3, 0xf3, 0xcb, 0xb3, 0x93, 0x6e, 0x7f, 0x7c, 0xfa, 0xe5, 0xa2, 0x77, 0x7e, 0xd2, 0x3d,
    0xed, 0x56, 0x6b, 0xac, 0xda, 0xbd, 0xea, 0xfe, 0xf5, 0xcb, 0x59, 0x26, 0xeb, 0xa3, 0x2c, 0x9d, 0x78, 0x36, 0xee, 0xf6,
    0xba, 0xd7, 0xdd, 0xcf, 0x27, 0xdd, 0xea, 0x68, 0x43, 0x6d, 0x56, 0x36, 0xc3, 0xea, 0x97, 0x0b, 0x7a, 0xa7, 0xff, 0xb7,
    0xcf, 0xf8, 0xdd, 0x3b, 0xfb, 0x70, 0x85, 0xdf, 0x97, 0xe7, 0xbf, 0x7c, 0xa4, 0x1f, 0xef, 0x1b, 0xf4, 0xd9, 0xa4, 0xcf,
    0x16, 0x7d, 0xb6, 0x69, 0x22, 0xc9, 0x2f, 0xe9, 0xb3, 0x47, 0xa3, 0x97, 0xf4, 0x39, 0x20, 0xc9, 0x80, 0x7e, 0xf7, 0x68,
    0xfe, 0x25, 0x7d, 0x76, 0x1b, 0x25, 0x23, 0x7a, 0xdd, 0x7f, 0xf4, 0xbf, 0x5c, 0x8d, 0x3f, 0x52, 0xbd, 0x0d, 0x2b, 0xc3,
    0xd7, 0xe0, 0xa0, 0xe2, 0xff, 0xf0, 0x0f, 0x7c, 0x04, 0x19, 0x02, 0xe1, 0x07, 0xc7, 0x43, 0x9c, 0x21, 0xbe, 0x10, 0x55,
    0xf0, 0xfc, 0x3e, 0x8c, 0xc2, 0x40, 0x03, 0x67, 0x35, 0x47, 0x35, 0xc6, 0xd8, 0xce, 0x0e, 0xab, 0xb3, 0x8b, 0x41, 0x6b,
    0xe7, 0xf4, 0xdc, 0x0f, 0x92, 0xb8, 0xac, 0xad, 0x4e, 0x0a, 0x95, 0xaa, 0xad, 0x7a, 0x60, 0xa8, 0xd1, 0xd6, 0xfa, 0x40,
    0x5b, 0x83, 0x75, 0x7d, 0x27, 0x94, 0xae, 0xb3, 0xd3, 0x73, 0xfd, 0xe4, 0xb6, 0x32, 0x4a, 0x0b, 0x4b, 0xb9, 0x7c, 0xa0,
    0xb1, 0xa3, 0x7e, 0x80, 0x93, 0xdf, 0x37, 0x2c, 0xeb, 0xb2, 0xa9, 0x27, 0x7c, 0xea, 0xfe, 0x5d, 0x05, 0x5e, 0xea, 0xdc,
    0x85, 0xe2, 0x5e, 0xaa, 0x5f, 0x32, 0x74, 0x21, 0xcf, 0xb8, 0xcd, 0x55, 0x7e, 0x3a, 0x62, 0x22, 0x13, 0xdf, 0x16, 0xe3,
    0x04, 0x12, 0xaa, 0x51, 0x87, 0xff, 0x30, 0x27, 0xee, 0x64, 0x12, 0x8f, 0x6f, 0x5c, 0x87, 0x32, 0x46, 0x7a, 0xc2, 0x19,
    0x83, 0x5e, 0x28, 0x8d, 0x28, 0x16, 0x90, 0x35, 0xbb, 0xbb, 0xb5, 0x0a, 0x09, 0x79, 0xc0, 0x67, 0x3c, 0x1c, 0x2f, 0x5c,
    0x1f, 0x26, 0x22, 0xa4, 0x90, 0x54, 0xbd, 0x4e, 0xd9, 0x75, 0xeb, 0xa2, 0x27, 0xc6, 0x51, 0x32, 0x89, 0xdd, 0x00, 0xf3,
    0xaf, 0x90, 0x5d, 0x53, 0x58, 0x36, 0x76, 0xa5, 0xaf, 0x31, 0xe9, 0x82, 0x3b, 0x21, 0x97, 0x86, 0x09, 0x95, 0x19, 0x0a,
    0x28, 0x01, 0x9f, 0x6a, 0xc2, 0x56, 0x26, 0x38, 0x01, 0x77, 0xa8, 0x52, 0x7f, 0x4b, 0x78, 0x1c, 0xca, 0x31, 0xd4, 0xba,
    0xb0, 0xa5, 0x00, 0x93, 0xa7, 0xdc, 0x8b, 0x44, 0x8d, 0x85, 0x62, 0xc1, 0x83, 0x0e, 0xeb, 0x86, 0x21, 0xbf, 0xb3, 0xa6,
    0xa1, 0x5c, 0x18, 0xf7, 0xcc, 0x13, 0xfe, 0x2c, 0xbe, 0xe9, 0xe4, 0x10, 0xbd, 0xaa, 0x31, 0x63, 0x0c, 0xf5, 0x69, 0xb2,
    0xc3, 0x23, 0xfc, 0x04, 0x5b, 0x56, 0x25, 0x6b, 0x14, 0xba, 0x6d, 0xb1, 0xa6, 0xa2, 0x9c, 0x59, 0xd7, 0x18, 0x91, 0x2d,
    0xad, 0x5d, 0x5b, 0x5f, 0x77, 0x6d, 0x7d, 0xc3, 0xb5, 0x2d, 0xf2, 0x6c, 0x26, 0xa2, 0x55, 0xc2, 0x45, 0xa6, 0xa5, 0x52,
    0xf4, 0x79, 0xbd, 0xec, 0xf3, 0xfa, 0xed, 0xdb, 0xa9, 0x96, 0xae, 0x39, 0x7d, 0xd3, 0xe7, 0xf5, 0xb2, 0xcf, 0xeb, 0xb5,
    0x0a, 0x79, 0x38, 0x7a, 0xd4, 0x3d, 0xba, 0x4b, 0xad, 0x6a, 0x6b, 0xa1, 0x30, 0x09, 0xae, 0x56, 0x3a, 0xa3, 0x5c, 0xc0,
    0x26, 0x40, 0x3f, 0xc8, 0x2a, 0x63, 0x89, 0x68, 0x77, 0x4b, 0x4e, 0xfc, 0x9c, 0x2c, 0x26, 0x22, 0xb4, 0xdc, 0xe8, 0x1c,
    0x86, 0x67, 0x22, 0x34, 0x96, 0x26, 0x7b, 0xf9, 0x92, 0x2d, 0xd9, 0x11, 0xa4, 0xa6, 0xfa, 0xf5, 0xee, 0x10, 0x67, 0x3f,
    0x16, 0x75, 0x82, 0x1d, 0x69, 0x04, 0x05, 0x47, 0xbf, 0x78, 0x11, 0xe0, 0x9b, 0x7a, 0x41, 0x23, 0xb0, 0x30, 0x0b, 0xa0,
    0x66, 0xcc, 0x75, 0x29, 0xa6, 0x04, 0x54, 0x27, 0x49, 0xe3, 0xbb, 0x40, 0xc8, 0x29, 0x0b, 0xac, 0x8d, 0xf4, 0x60, 0x87,
    0x87, 0x87, 0xac, 0x3a, 0x91, 0xe0, 0x22, 0xee, 0x57, 0x61, 0x66, 0x45, 0x79, 0xc0, 0x8d, 0xe8, 0x1b, 0xb4, 0x50, 0xde,
    0x90, 0x0e, 0xfd, 0xdb, 0x52, 0x6e, 0xa1, 0x37, 0xb3, 0xc4, 0x81, 0x17, 0xd3, 0x61, 0xb1, 0x14, 0xe1, 0x9d, 0x61, 0x84,
    0xb4, 0xfd, 0x90, 0xa6, 0xe5, 0xbd, 0xfc, 0xfb, 0xf7, 0xcc, 0xc0, 0xb0, 0x96, 0xbf, 0xfe, 0x9a, 0x35, 0x4c, 0xf3, 0xf1,
    0x5c, 0x53, 0xd0, 0x6b, 0xd8, 0x6b, 0x3e, 0xb0, 0xd1, 0xa6, 0xfe, 0x64, 0x2e, 0xec, 0xd8, 0x82, 0xa4, 0x82, 0xcc, 0x8a,
    0x0c, 0xa8, 0x6a, 0x33, 0x35, 0x60, 0xf8, 0x15, 0xa2, 0x30, 0x52, 0x99, 0xac, 0x97, 0xb4, 0x87, 0x5f, 0x01, 0x37, 0x16,
    0x26, 0x6e, 0xa7, 0xa2, 0x5d, 0x62, 0x5b, 0x94, 0xac, 0x25, 0x47, 0xb0, 0x6c, 0xbc, 0x94, 0x92, 0xcf, 0x39, 0xcd, 0xb6,
    0x54, 0x3a, 0x91, 0xd7, 0xd2, 0x87, 0x75, 0xb7, 0xe9, 0x84, 0x2a, 0x8e, 0x2b, 0xb3, 0x8b, 0x41, 0x27, 0x8f, 0x64, 0xae,
    0x10, 0x21, 0xec, 0x60, 0x11, 0xcd, 0xb0, 0x63, 0x82, 0xc9, 0x05, 0x5f, 0x68, 0x27, 0x40, 0xc7, 0x73, 0x67, 0xbe, 0xe1,
    0x8b, 0x6f, 0xec, 0x0c, 0xe6, 0x86, 0x38, 0xd9, 0x4c, 0x67, 0x6f, 0x77, 0xae, 0xe3, 0x4e, 0x91, 0x5a, 0x5c, 0xd0, 0xa2,
    0x6b, 0x39, 0xf6, 0x05, 0x7c, 0xf6, 0xb6, 0x50, 0x0d, 0xc3, 0x34, 0xcb, 0xd2, 0xbc, 0xb2, 0x2c, 0x4b, 0x47, 0xbc, 0xb6,
    0x25, 0xad, 0x8e, 0x01, 0xc8, 0xa0, 0xb0, 0x46, 0x5b, 0xd7, 0x75, 0xc4, 0xe6, 0xca, 0x13, 0x5c, 0xd9, 0x9d, 0x32, 0x63,
    0x92, 0xba, 0xe9, 0x05, 0xb8, 0x09, 0xc8, 0x99, 0x72, 0x8e, 0x87, 0x8e, 0x5a, 0x1b, 0xca, 0x88, 0x93, 0xc9, 0xe2, 0x9b,
    0x50, 0x7e, 0x53, 0xde, 0xa9, 0xea, 0xd9, 0xc0, 0xdb, 0x58, 0xcc, 0x81, 0xbb, 0xdd, 0x48, 0x1c, 0x00, 0x6e, 0x51, 0x05,
    0x43, 0xd6, 0xf4, 0x1f, 0x96, 0xf5, 0x0f, 0x1b, 0xfb, 0x23, 0x76, 0x04, 0x99, 0xb8, 0x4d, 0x25, 0x50, 0x96, 0x87, 0x3f,
    0x30, 0x28, 0xa8, 0x49, 0x15, 0x7c, 0xa0, 0x59, 0x09, 0x22, 0xf0, 0x64, 0x58, 0x1f, 0xa5, 0x20, 0x0c, 0x8a, 0x46, 0x5b,
    0x70, 0xf8, 0xd9, 0xa5, 0x51, 0xde, 0xa8, 0x55, 0xca, 0x40, 0x3d, 0xb1, 0x00, 0xaa, 0x38, 0xa5, 0x16, 0x74, 0x8c, 0x26,
    0x7b, 0x95, 0x15, 0x8e, 0x49, 0x10, 0x8d, 0x1b, 0x7b, 0xb1, 0x81, 0x16, 0xcf, 0x6f, 0x42, 0x07, 0x3a, 0x78, 0x32, 0x33,
    0x4e, 0xa8, 0xfe, 0x54, 0xe5, 0xa9, 0x5d, 0x4f, 0x60, 0xd7, 0x98, 0x62, 0x79, 0x82, 0x18, 0xb8, 0x19, 0x55, 0xa8, 0xa0,
    0x16, 0x8c, 0x15, 0xb1, 0x31, 0xd4, 0xe7, 0x01, 0xe0, 0xc2, 0x16, 0x76, 0x85, 0x5a, 0x56, 0x67, 0x3a, 0x33, 0x50, 0x40,
    0x7d, 0x01, 0x7f, 0xe4, 0x6d, 0xa1, 0x56, 0xac, 0xb7, 0x24, 0x62, 0x2f, 0xa9, 0x7f, 0x6f, 0x4a, 0x8f, 0x8e, 0x90, 0x2a,
    0x6e, 0xab, 0xcc, 0x82, 0xf6, 0xbc, 0x5f, 0xd0, 0x12, 0x6b, 0xed, 0x22, 0x93, 0xe4, 0xad, 0x22, 0x13, 0xa9, 0xf7, 0xf0,
    0x71, 0xbd, 0x4f, 0x60, 0x2e, 0x67, 0xc5, 0x3a, 0x95, 0xe1, 0x19, 0xb7, 0x6f, 0x0c, 0x23, 0x48, 0xbb, 0xa5, 0xda, 0x77,
    0xb9, 0xa4, 0x6a, 0x29, 0xef, 0x7f, 0xc5, 0x5c, 0xf6, 0x73, 0x21, 0xf0, 0x66, 0x1e, 0x83, 0xc9, 0x33, 0x55, 0xa2, 0xa3,
    0x30, 0xb9, 0x8b, 0x45, 0xb4, 0x1e, 0x09, 0x12, 0x41, 0x5c, 0xe1, 0x70, 0x02, 0x7e, 0x00, 0xb8, 0xca, 0xc3, 0x02, 0xbe,
    0x50, 0xa3, 0x9d, 0xcd, 0x78, 0x29, 0x3d, 0x69, 0x1a, 0x2f, 0x51, 0x0d, 0xa4, 0x6f, 0xfa, 0x0c, 0x5b, 0x5b, 0xf0, 0x58,
    0x46, 0x94, 0xdd, 0xad, 0x0e, 0x1b, 0xe6, 0xe1, 0x4d, 0xf7, 0x52, 0x2b, 0x6c, 0x03, 0x52, 0xbd, 0xb9, 0x36, 0xe9, 0xba,
    0x49, 0x34, 0x30, 0xab, 0x50, 0x98, 0xd0, 0x58, 0x9f, 0xd0, 0x20, 0x7e, 0x97, 0x4f, 0xc8, 0x72, 0x38, 0x5d, 0x7a, 0xb8,
    0x1c, 0xe1, 0x36, 0x55, 0x06, 0x43, 0xab, 0xcc, 0x4e, 0x97, 0xd4, 0x2f, 0xb1, 0xfe, 0x31, 0x2b, 0x2a, 0xc7, 0x3a, 0xbb,
    0x95, 0x5a, 0x38, 0x13, 0x3c, 0xfc, 0xfb, 0xe1, 0x5f, 0x12, 0x1c, 0xc7, 0x92, 0x05, 0xc3, 0x7c, 0xf8, 0xc6, 0x43, 0x01,
    0xbd, 0xd5, 0x8d, 0x98, 0x2f, 0x97, 0xf2, 0x00, 0x88, 0x48, 0x02, 0xf5, 0xf1, 0xbb, 0x60, 0x9c, 0x05, 0x0f, 0x7f, 0xcc,
    0x5c, 0x9f, 0x03, 0xeb, 0x2d, 0x1f, 0x2c, 0xe2, 0x30, 0x11, 0x6c, 0x65, 0x56, 0x3a, 0x5a, 0xbf, 0x36, 0x0b, 0x15, 0x97,
    0x96, 0xca, 0x0f, 0x39, 0x55, 0x33, 0xe7, 0x02, 0x43, 0x40, 0x1f, 0x38, 0x8c, 0x79, 0x72, 0xc2, 0xbd, 0x1a, 0x42, 0x91,
    0x4a, 0x07, 0xa8, 0x71, 0x56, 0xd8, 0xe3, 0x41, 0x19, 0xf2, 0x60, 0xea, 0x7a, 0xe5, 0x6e, 0x2c, 0xf8, 0x04, 0xb2, 0x0d,
    0x9b, 0x84, 0x5e, 0xd8, 0x62, 0x8d, 0x25, 0x81, 0x49, 0x4b, 0x61, 0xcb, 0x1b, 0x85, 0x6a, 0x4f, 0xea, 0x4d, 0x91, 0x81,
    0xe7, 0xf0, 0x66, 0x83, 0xb1, 0xeb, 0x54, 0xef, 0xa0, 0xb2, 0xde, 0x69, 0xec, 0x5a, 0x46, 0xa0, 0x15, 0xe6, 0x69, 0xda,
    0x47, 0xa6, 0x28, 0x34, 0x4b, 0xb9, 0xdf, 0x64, 0xd8, 0x1a, 0xad, 0xd3, 0x3f, 0x62, 0x40, 0x4d, 0x4c, 0xd2, 0x61, 0x7b,
    0x84, 0x35, 0x0b, 0x1e, 0x57, 0x3b, 0x51, 0xc6, 0x37, 0x55, 0x73, 0xcc, 0x5f, 0x81, 0x4d, 0xb4, 0x7e, 0x7c, 0x0f, 0xb9,
    0xa2, 0x16, 0xa6, 0xd2, 0x16, 0xc3, 0xd7, 0xc8, 0xe7, 0x64, 0xb8, 0x3b, 0x62, 0xdf, 0xd1, 0x8b, 0x7b, 0x23, 0xf6, 0xee,
    0x1d, 0x7b, 0x6b, 0x6e, 0xa5, 0xa2, 0xe4, 0x4c, 0xbd, 0xb3, 0x22, 0x1f, 0x9d, 0x0c, 0xdf, 0x8e, 0x34, 0xe3, 0x2f, 0x50,
    0xd2, 0xc9, 0x70, 0x7f, 0xb4, 0x85, 0x92, 0x82, 0xaf, 0xea, 0xa3, 0x0d, 0x56, 0x0a, 0x32, 0x74, 0xe0, 0x26, 0x33, 0x05,
    0x31, 0x96, 0x87, 0x22, 0x02, 0x32, 0x64, 0x86, 0x27, 0x80, 0x68, 0xe2, 0xa9, 0xe6, 0x00, 0xbe, 0xde, 0x65, 0x44, 0x02,
    0x9e, 0x5e, 0xbd, 0xca, 0x91, 0x01, 0x49, 0xa8, 0x4a, 0x3e, 0x8d, 0x3a, 0x59, 0x06, 0xe6, 0x10, 0x36, 0x74, 0x31, 0x1b,
    0xb7, 0xb4, 0xe2, 0xbc, 0xd9, 0x00, 0x1a, 0x4b, 0x50, 0x90, 0xbd, 0xac, 0x28, 0x1a, 0x55, 0xea, 0x06, 0x2f, 0xfb, 0xf1,
    0xb8, 0x68, 0xc4, 0xb3, 0x9f, 0xec, 0x3a, 0xe7, 0xfe, 0x54, 0x62, 0x90, 0x88, 0xba, 0x20, 0x0e, 0xad, 0x9e, 0xed, 0x3f,
    0x78, 0x81, 0x93, 0x77, 0x9f, 0xec, 0xa6, 0x8a, 0x78, 0x8a, 0x41, 0x7a, 0x2c, 0xe0, 0x57, 0x11, 0xa4, 0x11, 0xd4, 0xc7,
    0xb0, 0x4e, 0x47, 0x4d, 0xa0, 0x27, 0x3f, 0xd2, 0x9f, 0x52, 0x27, 0x6f, 0x74, 0xaa, 0xca, 0x0f, 0x77, 0x2a, 0xf6, 0xff,
    0x74, 0xaa, 0xca, 0x9f, 0xef, 0x54, 0xda, 0x71, 0x16, 0x5e, 0x59, 0x39, 0xb4, 0xe1, 0x7a, 0x2a, 0x8a, 0x00, 0xe2, 0xa8,
    0x98, 0x94, 0x10, 0x4e, 0x3e, 0xe0, 0x9f, 0xac, 0xab, 0x01, 0xf1, 0x30, 0xd0, 0x40, 0x80, 0x28, 0x08, 0x97, 0x23, 0xcc,
    0xd1, 0x8f, 0xf7, 0x28, 0x8a, 0x59, 0x99, 0xc7, 0xbd, 0x63, 0x59, 0x74, 0xd6, 0x72, 0x04, 0x25, 0xcc, 0x4e, 0xc2, 0x98,
    0xe7, 0x00, 0x56, 0x1f, 0x29, 0x6e, 0x97, 0x06, 0x2f, 0xef, 0x01, 0xf4, 0x0e, 0x4d, 0x38, 0x2a, 0xdc, 0x42, 0x1e, 0xb3,
    0x6a, 0x19, 0xe5, 0x81, 0x78, 0x09, 0xba, 0xac, 0x4b, 0x21, 0xfe, 0x00, 0x8e, 0xbe, 0x60, 0x5f, 0x28, 0x66, 0x30, 0x60,
    0x9c, 0xc4, 0xa1, 0xf7, 0xea, 0xc3, 0xae, 0x59, 0x05, 0x74, 0xff, 0x35, 0x7b, 0x9b, 0xfb, 0xb1, 0x3b, 0x93, 0xcc, 0x08,
    0x42, 0x19, 0x4b, 0x5b, 0x7a, 0x92, 0xfd, 0x74, 0x8f, 0xcb, 0x41, 0xe5, 0xe5, 0x4d, 0x43, 0x66, 0x3d, 0xe5, 0x57, 0xc4,
    0x8f, 0x6c, 0xae, 0x62, 0x7f, 0xba, 0x4a, 0xb3, 0xb3, 0xb0, 0xca, 0x36, 0x58, 0x04, 0x35, 0x35, 0x46, 0x2b, 0x0b, 0xbf,
    0x9b, 0xfa, 0xbb, 0x35, 0x5a, 0x81, 0x0e, 0xff, 0x42, 0x9f, 0x3a, 0x11, 0x56, 0xd4, 0x0d, 0xa3, 0xc6, 0x52, 0x7c, 0x4c,
    0x43, 0x45, 0x02, 0x84, 0x17, 0xbe, 0x74, 0x23, 0x19, 0x3d, 0xca, 0x0c, 0x21, 0x9c, 0xcd, 0xb6, 0x09, 0x67, 0x52, 0x55,
    0xf9, 0x9d, 0x02, 0x36, 0xb7, 0x8b, 0xd8, 0xbc, 0x5b, 0xc6, 0xe6, 0xbd, 0x0d, 0x6c, 0x26, 0x38, 0xdb, 0x04, 0xc8, 0x7d,
    0x0d, 0x90, 0x00, 0x5e, 0x1a, 0x21, 0x2b, 0x5b, 0x11, 0x12, 0x80, 0x6c, 0x3b, 0x44, 0xd2, 0xa5, 0x4d, 0x19, 0x23, 0x1b,
    0xad, 0x47, 0x40, 0xb2, 0x9d, 0x42, 0x6a, 0x01, 0x24, 0x77, 0xb7, 0x83, 0x24, 0x80, 0xf6, 0x4a, 0x1f, 0xc6, 0x9f, 0xa0,
    0xb2, 0x74, 0x99, 0x6b, 0xf8, 0x4f, 0x9d, 0x72, 0xea, 0xb7, 0x6d, 0xc0, 0x9d, 0xfa, 0x2d, 0xde, 0xef, 0x16, 0x40, 0xc4,
    0x7f, 0xf6, 0x20, 0x73, 0x29, 0xa2, 0x40, 0x42, 0x00, 0x1f, 0x2d, 0x01, 0x7d, 0x97, 0x8c, 0x85, 0x97, 0x65, 0x3a, 0xae,
    0xa6, 0x04, 0x8d, 0x54, 0xb0, 0xbb, 0xa7, 0x04, 0xcd, 0x52, 0x2d, 0x14, 0xab, 0x27, 0xd4, 0xab, 0xb1, 0x48, 0x2c, 0x20,
    0x2f, 0x17, 0x98, 0xe9, 0xb6, 0x64, 0xbd, 0xeb, 0x56, 0x01, 0x63, 0x31, 0xcd, 0x9e, 0xb1, 0xfa, 0xac, 0x70, 0xa9, 0xfd,
    0xa8, 0xe5, 0xc5, 0x9b, 0xef, 0x35, 0xf3, 0x1f, 0x31, 0x8e, 0xe6, 0x3f, 0xfc, 0x57, 0xbf, 0x90, 0xa1, 0x7f, 0x94, 0x53,
    0x0b, 0x47, 0x63, 0xf8, 0x29, 0x8f, 0xf9, 0xb5, 0x2b, 0xbe, 0xc1, 0x8a, 0x93, 0x64, 0x3a, 0x15, 0x61, 0x0d, 0x68, 0x34,
    0xb2, 0xd3, 0xfe, 0x74, 0x0a, 0x38, 0x9e, 0x3e, 0xf5, 0xc8, 0x9a, 0xec, 0xed, 0xa4, 0xb1, 0x87, 0x97, 0x2c, 0x92, 0x68,
    0xb7, 0x63, 0xcd, 0x44, 0x8c, 0x61, 0x6c, 0xec, 0x61, 0xbf, 0x42, 0xea, 0x96, 0x4f, 0x6c, 0x35, 0xb7, 0x4c, 0x6c, 0x35,
    0x4b, 0x13, 0x6f, 0x60, 0x77, 0xf9, 0x4c, 0x03, 0x6a, 0x7b, 0xb7, 0xde, 0xc1, 0x75, 0x40, 0x02, 0xa7, 0xdb, 0xfd, 0x7d,
    0xfd, 0x00, 0xcd, 0xb0, 0x69, 0xd2, 0xdd, 0x4e, 0x2e, 0x68, 0x83, 0x00, 0xf2, 0x35, 0x41, 0xb5, 0xf0, 0xb8, 0x67, 0x12,
    0x10, 0x64, 0x30, 0x50, 0x28, 0x6a, 0x48, 0xdd, 0xa5, 0xf4, 0x62, 0x1e, 0x8d, 0x23, 0x35, 0x1f, 0x75, 0x79, 0x1c, 0xef,
    0xc4, 0xd1, 0x00, 0x63, 0x0f, 0x1e, 0x39, 0x20, 0x71, 0x9c, 0x0a, 0x1a, 0x28, 0x89, 0xe0, 0x15, 0x62, 0xa5, 0x24, 0x6a,
    0xa2, 0xe8, 0x46, 0xf0, 0x40, 0x55, 0x09, 0x6a, 0x69, 0x81, 0xa8, 0x12, 0xb8, 0xde, 0x0d, 0x57, 0xb2, 0x61, 0x1b, 0x90,
    0xa0, 0x0d, 0x24, 0xbc, 0x0d, 0x24, 0xbb, 0xbd, 0x37, 0x22, 0x54, 0x4f, 0x48, 0x17, 0x5e, 0xfd, 0x3b, 0x32, 0x5d, 0xbe,
    0x8d, 0x24, 0x27, 0x14, 0x73, 0xa0, 0xbd, 0x20, 0x8d, 0xd4, 0x96, 0x76, 0x9b, 0xe6, 0xa3, 0x85, 0x94, 0x37, 0x06, 0x75,
    0x55, 0x80, 0x64, 0x04, 0x30, 0x29, 0x96, 0x44, 0x48, 0xe8, 0xd1, 0x91, 0x6e, 0xa4, 0x9e, 0x88, 0xae, 0x28, 0xf7, 0x02,
    0x21, 0x99, 0xb2, 0xec, 0x26, 0x49, 0xe5, 0x58, 0x8c, 0xf4, 0x2f, 0x3b, 0xc6, 0xa2, 0xf2, 0xd8, 0xf5, 0x13, 0xa1, 0x89,
    0x1b, 0x29, 0x7d, 0xc9, 0x8c, 0x06, 0x22, 0x4d, 0x0c, 0xf4, 0x82, 0xf4, 0x7e, 0x07, 0x50, 0x21, 0xc1, 0x41, 0x45, 0xcd,
    0x28, 0x08, 0x32, 0xe4, 0x35, 0x68, 0x2a, 0x75, 0xe3, 0xb4, 0xc7, 0x9a, 0x08, 0x5c, 0x5a, 0x9c, 0x5e, 0x0c, 0x1f, 0x03,
    0xc1, 0xc4, 0xa1, 0xc2, 0x4e, 0x95, 0xb1, 0x3e, 0x1c, 0x06, 0xa2, 0x2e, 0x41, 0x2d, 0xa6, 0xc4, 0xd4, 0xe3, 0xb3, 0x88,
    0xd2, 0x42, 0xdd, 0xf2, 0x5b, 0xc0, 0x83, 0x62, 0x11, 0x1a, 0xf9, 0x35, 0x29, 0xcd, 0xc8, 0x8c, 0x75, 0x91, 0x24, 0xad,
    0x29, 0x0c, 0x78, 0xc8, 0x3f, 0x8a, 0x5b, 0x54, 0x36, 0x51, 0x8a, 0x0a, 0xf8, 0x5d, 0x63, 0x86, 0xba, 0x27, 0xbc, 0xb5,
    0x62, 0x39, 0x88, 0x43, 0xd7, 0x9f, 0x61, 0xd8, 0xad, 0x80, 0x3b, 0x83, 0x98, 0x87, 0x31, 0x1e, 0xf8, 0xab, 0xf5, 0xaa,
    0x69, 0x5a, 0x73, 0xe9, 0xfa, 0x46, 0xb5, 0x6a, 0x1e, 0x6c, 0xa9, 0x67, 0x50, 0x6f, 0x44, 0x99, 0x67, 0xd5, 0xbd, 0x55,
    0x44, 0x25, 0x5a, 0x8d, 0x48, 0x67, 0x15, 0xeb, 0xf6, 0xc5, 0xce, 0x3f, 0x01, 0xe0, 0x5e, 0xef, 0xf3, 0xd7, 0xd3, 0xd1,
    0x7d, 0x73, 0x65, 0xfe, 0xfc, 0xd3, 0x8e, 0x6b, 0xc1, 0x49, 0x30, 0x86, 0x77, 0xd7, 0x2b, 0xf8, 0x46, 0xdc, 0x42, 0x90,
    0x6d, 0x77, 0xc1, 0xb7, 0xdf, 0x19, 0x6c, 0xc2, 0x26, 0x32, 0x87, 0x18, 0x4e, 0xc3, 0x3b, 0x96, 0xb5, 0x33, 0x33, 0x89,
    0x61, 0x41, 0xb2, 0x1b, 0x37, 0xb4, 0x33, 0xd8, 0x7f, 0x24, 0xce, 0xfd, 0xd8, 0xb8, 0x81, 0x83, 0xe0, 0xde, 0xf6, 0x6b,
    0xbe, 0x19, 0xfe, 0x29, 0xea, 0x3d, 0xb7, 0xbf, 0x26, 0x01, 0xf2, 0x3e, 0xd5, 0x3b, 0x73, 0xce, 0x77, 0xaf, 0xee, 0x42,
    0x23, 0x62, 0x73, 0x33, 0xb6, 0xc2, 0x93, 0x49, 0x66, 0xcc, 0x5f, 0x06, 0xfd, 0xcf, 0x96, 0xda, 0xa6, 0x3b, 0xbd, 0x83,
    0xe2, 0xd5, 0x27, 0xac, 0x0e, 0xcb, 0xee, 0x20, 0x94, 0x3e, 0x80, 0x13, 0xe8, 0x8c, 0x9d, 0x34, 0x20, 0x46, 0xf9, 0x92,
    0x03, 0x52, 0x3f, 0xfd, 0xa3, 0xde, 0x3d, 0x2d, 0xa5, 0xef, 0x7b, 0x23, 0x58, 0x72, 0x05, 0x65, 0x9e, 0x78, 0x70, 0x9a,
    0x6b, 0x6c, 0xdd, 0x81, 0x27, 0x52, 0xfb, 0x63, 0x60, 0x5a, 0x32, 0x2d, 0x8f, 0xf9, 0x41, 0x25, 0x0e, 0xef, 0xe0, 0x61,
    0x0e, 0x36, 0x93, 0xa5, 0xe4, 0x0e, 0x3d, 0x09, 0x14, 0x31, 0x1b, 0x3d, 0xb7, 0x4e, 0x74, 0xaa, 0x92, 0xd1, 0x38, 0xf3,
    0x91, 0x3e, 0x3f, 0xfc, 0x87, 0x5e, 0xac, 0x66, 0xe4, 0x7b, 0x5e, 0xb8, 0x9d, 0x9c, 0x5b, 0xb8, 0x27, 0x75, 0x21, 0xa9,
    0x43, 0x6d, 0x32, 0xed, 0x98, 0xf2, 0x05, 0x82, 0xca, 0x14, 0xf5, 0x8e, 0xa9, 0x69, 0x17, 0x69, 0x9b, 0x5b, 0xe9, 0x19,
    0x97, 0x34, 0x79, 0x78, 0x17, 0xe9, 0x89, 0x28, 0x7a, 0xad, 0xdc, 0x51, 0xcd, 0x43, 0xf1, 0xa7, 0x4e, 0x85, 0x73, 0xcd,
    0xad, 0x35, 0xf7, 0x98, 0x2b, 0x8a, 0x9d, 0x11, 0x8f, 0x79, 0xca, 0xb0, 0x8b, 0xdc, 0x63, 0x6e, 0x01, 0xaf, 0x22, 0x8a,
    0x7a, 0x7c, 0xac, 0x0f, 0x85, 0x29, 0x3f, 0x85, 0xa5, 0xd7, 0x2f, 0x5a, 0xe7, 0xd9, 0x45, 0xeb, 0x31, 0x9b, 0x17, 0x49,
    0x2c, 0xe2, 0x93, 0x42, 0x72, 0xbc, 0xa6, 0x7c, 0xec, 0x8f, 0x22, 0xa0, 0xdc, 0xc4, 0xdb, 0x11, 0x08, 0xeb, 0xc1, 0xd6,
    0x63, 0x0d, 0x66, 0xb2, 0x3a, 0x1f, 0x00, 0xef, 0x6c, 0xaa, 0xa7, 0xa7, 0x0e, 0xa4, 0x13, 0xca, 0x80, 0xad, 0x25, 0x43,
    0x07, 0x9e, 0xe2, 0xdc, 0x34, 0xb6, 0xc9, 0x82, 0xe9, 0xd7, 0x1c, 0x28, 0x45, 0xba, 0x61, 0x00, 0x53, 0x3d, 0x51, 0xdd,
    0x9a, 0x66, 0x74, 0x75, 0x73, 0x2a, 0x2f, 0x85, 0x07, 0xc1, 0x0a, 0x5d, 0x09, 0x50, 0x29, 0xbe, 0x01, 0x12, 0x39, 0x35,
    0x75, 0x75, 0xf0, 0xc4, 0x29, 0x09, 0x67, 0x66, 0x6d, 0x56, 0x3d, 0x14, 0x3a, 0x6d, 0x26, 0xc8, 0x9a, 0x6d, 0xca, 0x22,
    0x52, 0x32, 0x70, 0x84, 0x2b, 0xa8, 0x1b, 0x85, 0xba, 0x62, 0x78, 0xae, 0x83, 0xc7, 0x77, 0x2b, 0xf2, 0x5c, 0x5b, 0x18,
    0xf8, 0xd7, 0x39, 0x75, 0x58, 0x44, 0x9f, 0xa6, 0xd2, 0xba, 0xb2, 0xab, 0x84, 0xb2, 0xb6, 0x0c, 0xdc, 0x34, 0x2d, 0x11,
    0x19, 0x6d, 0x8a, 0x57, 0xa1, 0x40, 0x36, 0xaa, 0xda, 0xc6, 0x74, 0xfd, 0x1f, 0x7a, 0x9b, 0xc4, 0xa6, 0x8d, 0x20, 0x00,
    0x00,
};

const WebAsset kWebAssets[] = {
    {"/", "text/html; charset=utf-8", kWebAsset0, sizeof(kWebAsset0)},
    {"/app.js", "text/javascript; charset=utf-8", kWebAsset1, sizeof(kWebAsset1)},
    {"/estilo.css", "text/css; charset=utf-8", kWebAsset2, sizeof(kWebAsset2)},
    {"/protocolo.js", "text/javascript; charset=utf-8", kWebAsset3, sizeof(kWebAsset3)},
};

// ==========================================================================
// src/web_mode.h
// ==========================================================================
// Modo configuração por Wi-Fi: rede própria do controle + página embutida
// (firmware/web/, compactada em web_page.h) em http://192.168.4.1.
//
// Só liga quando S2 está segurado sozinho no boot (ignorado com a trava
// ligada) ou pelo menu do OLED. Nesse modo a USB de controle não é iniciada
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
//   GET  /api/estado       telemetria e estado (JSON, até 1024 bytes)
//   GET  /api/config       configuração (binário, formato v3 de config.h)
//   GET  /api/backup.json  backup (JSON, Content-Disposition: attachment)
//   POST /api/config       grava a configuração (93 bytes v3; aceita v1/v2).
//                          Trava ligada: trocar o modo USB ou desligar a
//                          trava => 403 "travado"
//   POST /api/senha        nova senha da rede (texto, 8 a 63 ASCII; vale no
//                          próximo boot)
//   POST /api/zerar        zera os contadores
//   POST /api/sair         reinicia no modo normal
//   POST /api/fabrica      padrão de fábrica (inclui a senha): 202 e o
//                          controle pede "Segure Start 2 s"; trava ligada => 403
// Só configuração: o firmware NÃO é atualizado por aqui, de propósito.
// Qualquer outro endereço redireciona para a página (portal cativo).



constexpr uint32_t kWebIdleMinutes = 10;

enum class WebCommand : uint8_t { None, ResetCounters, Factory, Restart };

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

// Lê o bloco global (sem os perfis) de qualquer versão conhecida. false se
// algum valor for inválido. `global` recebe o tamanho do bloco global e
// `profileSize` o de cada perfil.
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
  if (in[0] == kFormatVersion) {
    tmp.debounceUs = static_cast<uint16_t>(in[5] | (in[6] << 8));
    if (in[7] > 1) return false;
    tmp.debounceConfirm = in[7] == 1;
    tmp.hidLayout = static_cast<HidLayout>(in[8]);
    tmp.oledContrast = in[9];
    tmp.oledSleepMin = in[10];
    tmp.oledLayout = static_cast<OledLayout>(in[11]);
    tmp.xinputSubtype = static_cast<XInputSubtype>(in[12]);
  }
  // Valida só o global: perfis padrão são sempre válidos.
  if (!isValid(tmp)) return false;
  if (in[0] == kFormatVersionV2 && tmp.orientation >= 4) return false;
  out = tmp;
  return true;
}

}  // namespace

bool Profile::operator==(const Profile& o) const {
  return socd == o.socd && dpad == o.dpad && fourWay == o.fourWay && sameRemap(remap, o.remap);
}

bool Config::operator==(const Config& o) const {
  if (mode != o.mode || lockMenu != o.lockMenu || active != o.active ||
      orientation != o.orientation || debounceUs != o.debounceUs ||
      debounceConfirm != o.debounceConfirm || hidLayout != o.hidLayout ||
      oledContrast != o.oledContrast || oledSleepMin != o.oledSleepMin ||
      oledLayout != o.oledLayout || xinputSubtype != o.xinputSubtype)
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
  return true;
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
  for (const auto& p : cfg.profiles)
    if (!isValid(p)) return false;
  return true;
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
  out[2 + kButtons] = p.fourWay ? 1 : 0;
}

 bool decodeProfile(const uint8_t* in, size_t len, Profile& p) {
  if (in == nullptr || (len != kProfileSizeV2 && len < kProfileSize)) return false;
  Profile tmp;
  tmp.socd = static_cast<SocdMode>(in[0]);
  tmp.dpad = static_cast<DpadMode>(in[1]);
  for (uint8_t i = 0; i < kButtons; ++i) tmp.remap[i] = in[2 + i];
  if (len >= kProfileSize) {
    if (in[2 + kButtons] > 1) return false;
    tmp.fourWay = in[2 + kButtons] == 1;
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
  for (uint8_t i = 0; i < kProfiles; ++i)
    encodeProfile(cfg.profiles[i], out + kGlobalSize + i * kProfileSize);
  return kConfigSize;
}

 bool decodeConfig(const uint8_t* in, size_t len, Config& cfg) {
  Config tmp;
  size_t global = 0, profileSize = 0;
  if (!decodeGlobal(in, len, tmp, global, profileSize)) return false;
  for (uint8_t i = 0; i < kProfiles; ++i) {
    if (!decodeProfile(in + global + i * profileSize, profileSize, tmp.profiles[i])) return false;
  }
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
    if (!decodeProfile(in + global + i * profileSize, profileSize, tmp.profiles[i])) {
      tmp.profiles[i] = Profile{};
      r.badProfiles |= static_cast<uint8_t>(1u << i);
    }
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
constexpr uint32_t kAttacks =
    btn::B1 | btn::B2 | btn::B3 | btn::B4 | btn::L1 | btn::R1 | btn::L2 | btn::R2;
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
  return r;
}

 const char* conformityCode(uint8_t bit) {
  switch (bit) {
    case conformity::kDuplicateDirection: return "DIRECAO_DUPLICADA";
    case conformity::kDuplicateAttack: return "ATAQUE_DUPLICADO";
    case conformity::kDirectionAndLever: return "DIRECAO_E_ALAVANCA";
    default: return nullptr;
  }
}

 const char* conformityShortText(uint8_t flags) {
  if (flags & conformity::kDuplicateDirection) return "DIR DUPLICADA";
  if (flags & conformity::kDuplicateAttack) return "ATQ DUPLICADO";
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

}  // namespace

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
    suppressed_ &= held;
    prev_ = held;
    return held & ~suppressed_;
  }
  unlockArmed_ = false;  // ao ligar a trava, o combo precisa ser solto antes
  unlockHolding_ = false;

  const bool layer = (held & btn::S1) && (held & btn::S2);
  if (layer) {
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
      cfg.lockMenu = true;  // desligar só por Action::Unlock
      break;
    case Action::Unlock:
      cfg.lockMenu = false;
      break;
  }
  return cfg != before;
}

// ==========================================================================
// lib/core/src/menu.cpp
// ==========================================================================
namespace {

enum Item : uint8_t {
  kProfile,
  kSocd,
  kDpad,
  kFourWay,
  kOrientation,
  kLock,
  kUsb,
  kHidLayout,
  kXinput,
  kDebounce,
  kConfirm,
  kContrast,
  kSleep,
  kScreen,
  kRemap,
  kHistory,
  kTelemetry,
  kWifi,
  kFactory,
  kExit,
  kItems,
};

constexpr uint8_t kLastValueItem = kScreen;

constexpr const char* kLabels[kItems] = {
    "PERFIL",     "SOCD",     "DIRECOES",  "4 DIRECOES", "ORIENTACAO", "TRAVA",     "MODO USB",
    "LAYOUT HID", "XINPUT",   "DEBOUNCE",  "CONFIRMA",   "CONTRASTE",  "APAGA TELA", "TELA",
    "REMAPEAR",   "HISTORICO", "TELEMETRIA", "MODO WIFI", "FABRICA",    "SAIR",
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
  vsnprintf(tmp, sizeof(tmp), fmt, ap);
  va_end(ap);
  setLine(v, row, tmp);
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
    case kProfile:
      snprintf(buf, len, "P%u", cfg.active + 1u);
      return buf;
    case kSocd: return socdName(p.socd);
    case kDpad: return dpadName(p.dpad);
    case kFourWay: return yesNo(p.fourWay);
    case kOrientation: return orientationName(cfg.orientation);
    case kLock: return yesNo(cfg.lockMenu);
    case kUsb: return modeName(cfg.mode);
    case kHidLayout: return cfg.hidLayout == HidLayout::Android ? "ANDROID" : "PS3/DINPUT";
    case kXinput: return cfg.xinputSubtype == XInputSubtype::ArcadeStick ? "STICK" : "GAMEPAD";
    case kDebounce:
      if (cfg.debounceUs == 0) return "DESLIGADO";
      snprintf(buf, len, "%u.%uMS", cfg.debounceUs / 1000u, (cfg.debounceUs % 1000u) / 100u);
      return buf;
    case kConfirm: return yesNo(cfg.debounceConfirm);
    case kContrast:
      snprintf(buf, len, "%u", cfg.oledContrast);
      return buf;
    case kSleep:
      if (cfg.oledSleepMin == 0) return "NUNCA";
      snprintf(buf, len, "%u MIN", cfg.oledSleepMin);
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
      cfg.active = step(cfg.active, d, kProfiles);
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
    case kOrientation:
      cfg.orientation = step(cfg.orientation, d, kOrientations);
      break;
    case kLock:
      cfg.lockMenu = !cfg.lockMenu;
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
    case Screen::Remap:
      handleRemap(ev, cfg);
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
      if (ev == btn::B1)
        close(held, screen_ == Screen::ConfirmWeb ? MenuCommand::WebMode : MenuCommand::Factory, cmd);
      if (ev == btn::B2) screen_ = Screen::Main;
      break;
  }
  return 0;
}

void Menu::openMenu(uint32_t held, uint32_t nowUs, const Config& cfg) {
  open_ = true;
  holding_ = false;
  ignore_ = held;  // S1+S2 que abriram o menu não contam até soltar
  prev_ = 0;
  screen_ = Screen::Main;
  cursor_ = 0;
  openMode_ = cfg.mode;
  lastInputUs_ = nowUs;
  ++revision_;
}

void Menu::close(uint32_t held, MenuCommand reason, MenuCommand& cmd) {
  open_ = false;
  holding_ = false;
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
  } else if ((ev == btn::LEFT || ev == btn::RIGHT) && hasValue(cursor_)) {
    changeValue(cursor_, ev == btn::LEFT ? -1 : +1, cfg);
  } else if (ev == btn::B1) {
    switch (cursor_) {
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
        screen_ = Screen::ConfirmWeb;
        break;
      case kFactory:
        screen_ = Screen::ConfirmFactory;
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
      if (cfg.mode != openMode_)
        setLine(v, 0, "MENU REINICIA AO SAIR");
      else if (warn)
        lineF(v, 0, "MENU ! %s", conformityShortText(warn));
      else
        setLine(v, 0, "MENU");
      const uint8_t first = windowStart(cursor_, kItems, kItemRows);
      for (uint8_t r = 0; r < kItemRows; ++r) {
        const uint8_t item = first + r;
        if (hasValue(item))
          lineF(v, r + 1, "%-10s%11s", kLabels[item], valueText(item, cfg, val, sizeof(val)));
        else if (item == kExit)
          setLine(v, r + 1, kLabels[item]);
        else
          lineF(v, r + 1, "%-20s>", kLabels[item]);
        if (item == cursor_) v.highlight = static_cast<int8_t>(r + 1);
      }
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
  out[19] = 0;
  for (uint8_t i = 0; i < kProfiles; ++i) out[20 + i] = conformityFlags(c.profiles[i]);
  return kInfoSize;
}

 Status decodeInfo(const uint8_t* in, size_t len, const Config& base, Config& next) {
  if (in == nullptr || len < kInfoSize) return Status::Invalid;
  if (in[0] != kProtocol) return Status::BadMagic;
  if (in[5] > 1 || in[11] > 1) return Status::Invalid;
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
  return cmd == Command::SaveReboot || cmd == Command::Factory || cmd == Command::Bootloader;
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
  for (int i = 0; i < 4; ++i) put16(out + 40 + 2 * i, s.stackFree[i]);
  put32(out + 48, s.uptimeS);
  put16(out + 52, s.rejected);
  return kStatsSize;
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
    // Só o perfil do protocolo 3 (20 bytes): o de 19 bytes é de página velha.
    if (len >= kProfileSize && decodeProfile(buf, kProfileSize, next.profiles[id - kIdProfile0]))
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
  return held == btn::S2 && !cfg.lockMenu;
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
  for (uint8_t bit = 1; bit != 0 && bit <= conformity::kDirectionAndLever; bit <<= 1) {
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
  j.add(",\"perfis\":[");
  for (uint8_t i = 0; i < kProfiles; ++i) {
    const Profile& p = c.profiles[i];
    j.add("%s{\"socd\":%u,\"dpad\":%u,\"quatro_direcoes\":%s,\"remap\":[", i ? "," : "",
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
// src/usb_saida.cpp
// ==========================================================================
// Só TinyUSB direto (a que vem no núcleo Arduino-ESP32): nada das classes
// USBHID/USBHIDGamepad. O XInput é um driver de classe próprio, registrado
// por usbd_app_driver_get_cb (símbolo fraco da TinyUSB), como no GP2040-CE.
// Os tud_*_cb que o núcleo já define com símbolo forte (montagem, suspensão)
// NÃO são redefinidos aqui: as transições são lidas com tud_mounted() e
// tud_suspended() a cada envio.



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
  static Rgb forStatus(const LedState& s, uint32_t nowUs);
};

// Brilho baixo: o LED da DevKit fica dentro do case e não precisa ofuscar.
constexpr uint8_t kLedLevel = 24;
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
      return {0, kLedLevel, kLedLevel};  // ciano
    case InputMode::Switch:
      return {kLedLevel, kLedLevel, 0};  // amarelo
    case InputMode::Keyboard:
      return kLedMagenta;
  }
  return kLedOff;
}

bool gLedBypassBlink = false;
uint32_t gLedBypassStartUs = 0;
constexpr uint32_t kLedBypassStepUs = 200000;  // 200 ms aceso, 200 ms apagado
constexpr uint32_t kLedBypassBlinks = 3;

// Fase de uma piscada periódica: true na parte acesa.
 bool ledBlinkOn(uint32_t nowUs, uint32_t periodUs, uint32_t onUs) { return nowUs % periodUs < onUs; }

Rgb Rgb::forStatus(const LedState& s, uint32_t nowUs) {
  if (s.safeMode) return ledBlinkOn(nowUs, 1000000, 500000) ? kLedRed : kLedBlue;  // alterna a cada 0,5 s
  if (gLedBypassBlink) {
    const uint32_t t = nowUs - gLedBypassStartUs;
    if (t < kLedBypassBlinks * 2 * kLedBypassStepUs) return (t / kLedBypassStepUs) % 2 == 0 ? kLedMagenta : kLedOff;
    gLedBypassBlink = false;
  }
  if (s.confirming) return ledBlinkOn(nowUs, 200000, 100000) ? kLedWhite : kLedOff;  // 5 Hz
  if (s.webMode) return ledBlinkOn(nowUs, 1000000, 500000) ? kLedWhite : kLedOff;     // 1 Hz
  if (s.layer) return kLedWhite;
  const Rgb mode = forMode(s.mode);
  if (!s.mounted) return ledBlinkOn(nowUs, 1000000, 500000) ? mode : kLedOff;       // 1 Hz
  if (s.lock) return ledBlinkOn(nowUs, 2000000, 1900000) ? mode : kLedOff;         // 100 ms apagado a cada 2 s
  return mode;
}

Rgb gLedLastStatus = {1, 2, 3};

}  // namespace

 void ledsBegin() {}

 void ledsBypassWarning(uint32_t nowUs) {
  gLedBypassBlink = true;
  gLedBypassStartUs = nowUs;
}

 void ledsUpdate(const LedState& s, uint32_t nowUs) {
  if (pins::kStatusLed < 0) return;
  const Rgb c = Rgb::forStatus(s, nowUs);
  if (!(c == gLedLastStatus)) {
    rgbLedWrite(pins::kStatusLed, c.r, c.g, c.b);  // raro: só quando muda
    gLedLastStatus = c;
  }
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
  snprintf(line, sizeof(line), "PRAZO %lu S", static_cast<unsigned long>((windowLeftMs + 999) / 1000));
  text(0, 54, line);
}

// Cabeçalho das telas de jogo (3 linhas de texto, até y = 27).
 void drawHeader(const OledGame& g, int ox) {
  char line[24];
  snprintf(line, sizeof(line), "%s  P%u", modeName(g.mode), g.active + 1u);
  text(ox, 0, line);
  if (g.bypass) {
    tag(textRight("BYPASS") - 1, 0, "BYPASS");
  } else if (g.noUsb) {
    tag(textRight("SEM USB") - 1, 0, "SEM USB");
  }
  snprintf(line, sizeof(line), "SOCD %s", socdName(g.socd));
  text(ox, 10, line);
  if (g.lock) text(textRight("TRAVA") - 1, 10, "TRAVA");
  if (g.warning && g.warning[0]) {
    tag(ox + 1, 20, g.warning);
  } else {
    snprintf(line, sizeof(line), "%s%s", dpadName(g.dpad), g.fourWay ? "  4 DIR" : "");
    text(ox, 20, line);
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
  for (uint8_t i = 0; i < kOledHistoryLines; ++i) text(ox, 30 + i * 9, g.history[i]);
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
    snprintf(line, sizeof(line), "SENHA %s", gOledWebPw);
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

    const bool flashOn =
        gOledFlashOn && static_cast<uint32_t>(esp_timer_get_time()) - gOledFlashUs < kOledFlashUs;
    if (flashOn != flashWasOn) gOledDirty = true;
    flashWasOn = flashOn;
    if (!flashOn) gOledFlashOn = false;
    if (!gOledDirty) continue;
    gOledDirty = false;

    portENTER_CRITICAL(&gOledMux);
    const Snapshot s = gOledShared;
    portEXIT_CRITICAL(&gOledMux);
    if (gOledConfirmOn) {
      drawConfirm(gOledHoldLeftMs, gOledWindowLeftMs);
    } else if (s.menu) {
      drawMenu(s.view);
    } else if (gOledWeb[0]) {
      drawWeb(s.game.physical);
    } else if (flashOn) {
      drawFlash();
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
      a.oriented != b.oriented)
    return false;
  for (uint8_t i = 0; i < kOledHistoryLines; ++i)
    if (strcmp(a.history[i], b.history[i]) != 0) return false;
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
  switch (webCheckRequest(isPost, path, host, hasOrigin ? origin : nullptr, nullptr, gWebDefaultPw)) {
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
      httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "origem invalida");
      return false;
    case WebVerdict::NeedNewPassword:
      httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "troque a senha padrao primeiro");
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
  static char out[1024];  // só a tarefa do servidor usa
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
  if (len != kConfigSize && len != kConfigSizeV2 && len != kConfigSizeV1)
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
  esp_wifi_set_storage(WIFI_STORAGE_RAM);  // nada de Wi-Fi gravado na flash

  uint8_t mac[6] = {};
  esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
  snprintf(gWebSsidBuf, sizeof(gWebSsidBuf), "Leverless-%02X%02X", mac[4], mac[5]);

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

  return esp_wifi_set_mode(WIFI_MODE_AP) == ESP_OK && esp_wifi_set_config(WIFI_IF_AP, &wc) == ESP_OK &&
         esp_wifi_start() == ESP_OK;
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
//   (modo torneio) -> Capture (Switch) -> 4 direções -> limpeza SOCD ->
//   relatório USB (HID, XInput, Switch ou Teclado)
// A lógica fica em lib/core (testada no PC com `pio test -e native`); aqui só
// fica o que depende do hardware.
//
// Só APIs nativas do ESP-IDF e da TinyUSB que já vêm no núcleo Arduino:
//   - USB:   TinyUSB direto (usb_saida.cpp; XInput com driver de classe próprio)
//   - NVS:   nvs_open / nvs_get_blob / nvs_set_blob
//   - GPIO:  gpio_config + leitura única de GPIO_IN_REG
//   - LED:   RMT do núcleo (rgbLedWrite), só o LED RGB da DevKit
//   - OLED:  Wire do núcleo, numa tarefa separada
//   - tempo: esp_timer_get_time
//   - Wi-Fi: esp_wifi + esp_http_server, só no modo configuração (web_mode.cpp)
//   - robustez: task watchdog (2 s) no laço, modo seguro (RTC_NOINIT_ATTR +
//     esp_reset_reason, decisão em lib/core/src/safe_mode.h)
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
constexpr uint32_t kStatsEveryUs = 62500;     // relatório 8 a ~16 Hz
constexpr uint32_t kStacksEveryUs = 1000000;  // marcas d'água das pilhas
constexpr uint32_t kNoUsbWarnUs = 3000000;    // "SEM USB" no OLED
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
InputHistory history;
ScreenSaver saver;
uint32_t gLastPublishUs = 0;

bool gOledOk = false;    // display encontrado: só então o menu existe
bool gSafeMode = false;  // 3 travamentos seguidos: Config{} na RAM, nada gravado
bool gReadOnly = false;  // config gravada por firmware mais novo: não grava
bool gStable = false;    // já rodou kSafeModeStableUs (contador zerado)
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

// Telemetria pesada (pilhas), recalculada a cada segundo.
uint16_t gStackLoop = 0, gStackUsb = 0, gStackOled = 0;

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

// ----------------------------------------------------------------- NVS ----

 void loadConfigFromNvs() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READONLY, &h) != ESP_OK) {
    Serial.println("leverless: NVS vazia (primeiro boot), configuração de fábrica");
    return;
  }
  size_t len = 0;
  const esp_err_t e = nvs_get_blob(h, "cfg", nullptr, &len);
  if (e == ESP_OK && len > sizeof(gStored)) {
    // Muito maior que qualquer formato conhecido: é de um firmware mais novo.
    gReadOnly = true;
    Serial.printf("leverless: config gravada tem %u bytes (formato desconhecido): somente leitura\n",
                  static_cast<unsigned>(len));
  } else if (e == ESP_OK) {
    len = sizeof(gStored);
    if (nvs_get_blob(h, "cfg", gStored, &len) == ESP_OK) gStoredLen = len;
  }
  if (gStoredLen > 0) {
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
    if (nvs_get_u8(h, "socd", &v) == ESP_OK) migrated.profiles[0].socd = static_cast<SocdMode>(v);
    if (nvs_get_u8(h, "dpad", &v) == ESP_OK) migrated.profiles[0].dpad = static_cast<DpadMode>(v);
    if (isValid(migrated)) config = migrated;
  }
  nvs_close(h);
}

// Grava só se precisa (diferente do que está lá) e se pode (nem modo seguro
// nem config de firmware mais novo). Confere os retornos da NVS.
 bool saveConfig() {
  if (gSafeMode || gReadOnly) {
    Serial.println(gSafeMode ? "leverless: modo seguro, configuração NÃO gravada"
                             : "leverless: config gravada é mais nova, NÃO gravada");
    return false;
  }
  if (!configNeedsWrite(gStored, gStoredLen, config)) return true;
  uint8_t blob[kConfigSize];
  encodeConfig(config, blob);
  nvs_handle_t h;
  esp_err_t e = nvs_open(kNvsNamespace, NVS_READWRITE, &h);
  if (e == ESP_OK) {
    e = nvs_set_blob(h, "cfg", blob, sizeof(blob));
    if (e == ESP_OK) {
      // chaves do formato 1.x (não existem na maioria: sem erro)
      nvs_erase_key(h, "socd");
      nvs_erase_key(h, "dpad");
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
  return true;
}

// Padrão de fábrica: apaga o bloco (vale também com config mais nova e no
// modo seguro, onde é a saída de um laço de travamentos causado pela config)
// e a senha do Wi-Fi.
 void eraseStoredConfig() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) == ESP_OK) {
    nvs_erase_key(h, "cfg");
    const esp_err_t e = nvs_commit(h);
    if (e != ESP_OK) Serial.printf("leverless: ERRO ao apagar a configuração: %s\n", esp_err_to_name(e));
    nvs_close(h);
  }
  gStoredLen = 0;
  gReadOnly = false;
  webErasePassword();
}

 void logConfig(const char* why) {
  const Profile& p = config.profile();
  Serial.printf("leverless %s: %s modo=%u perfil=%u socd=%u dpad=%u 4dir=%u trava=%u orient=%u\n",
                FW_VERSION_STRING, why, static_cast<unsigned>(config.mode), config.active + 1u,
                static_cast<unsigned>(p.socd), static_cast<unsigned>(p.dpad), p.fourWay ? 1u : 0u,
                config.lockMenu ? 1u : 0u, config.orientation);
}

 uint8_t featureFlags() {
  uint8_t f = 0;
  if (gReadOnly) f |= feature::kFlagReadOnly;
  if (gSafeMode) f |= feature::kFlagSafeMode;
  if (gOledOk) f |= feature::kFlagOled;
  if (usbMeasuring()) f |= feature::kFlagMeasuring;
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
  eraseStoredConfig();
  restartNow(why);
}

// ------------------------------------------------------- menu do OLED ----

// Pedido do menu para o próximo boot entrar no modo configuração por Wi-Fi.
constexpr const char* kWebNextKey = "web_next";

 void setWebNext() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return;
  if (nvs_set_u8(h, kWebNextKey, 1) == ESP_OK) nvs_commit(h);
  nvs_close(h);
}

 bool takeWebNext() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return false;
  uint8_t v = 0;
  const bool set = nvs_get_u8(h, kWebNextKey, &v) == ESP_OK && v;
  if (set) {
    nvs_erase_key(h, kWebNextKey);
    nvs_commit(h);
  }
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
  MenuView v;
  menu.render(config, info, v);
  oledShowMenu(v);
}

 void resetStats() {
  telemetry.reset();
  usbLatencyReset();
}

// Aplica o que o menu pediu.
 void menuCommand(MenuCommand cmd) {
  switch (cmd) {
    case MenuCommand::None:
      return;
    case MenuCommand::ResetTelemetry:
      resetStats();
      return;
    case MenuCommand::ClearHistory:
      history.clear();
      return;
    case MenuCommand::Factory:
      factoryReset("padrão de fábrica (menu)");
      return;
    case MenuCommand::WebMode:
      if (config != gBeforeMenu) saveConfig();
      setWebNext();
      restartNow("modo configuração (menu)");
      return;
    case MenuCommand::Closed:
      oledHideMenu();
      if (config == gBeforeMenu) return;
      saveConfig();
      configChanged();
      logConfig("menu salvo");
      // O modo USB novo (e o subtipo XInput) só valem depois de enumerar de novo.
      if (config.mode != gBeforeMenu.mode || config.xinputSubtype != gBeforeMenu.xinputSubtype)
        restartNow("modo USB trocado no menu");
      return;
  }
}

// Aviso ampliado no OLED ao aplicar um atalho.
 void flashAction(Action a) {
  char v[8];
  switch (a) {
    case Action::None:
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
      snprintf(v, sizeof(v), "P%u", config.active + 1u);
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
    Serial.println("leverless: entrando no gravador USB (bootloader da ROM)");
    Serial.flush();
    usbEnterBootloader();
  }
  factoryReset(gConfirmFromWeb ? "padrão de fábrica (Wi-Fi)" : "padrão de fábrica (navegador)");
}

// --------------------------------------------------------- WebHID ----

 void applyFromPc(const Config& next, const char* why) {
  config = next;
  saveConfig();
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
      applyFromPc(fromWeb, "configuração web salva");
      usbSetStatus(feature::Status::Done);
      return;
    case feature::Command::SaveReboot:
      applyFromPc(fromWeb, "configuração web salva");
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
  }
}

 void updateStacks() {
  gStackLoop = static_cast<uint16_t>(uxTaskGetStackHighWaterMark(nullptr));
  gStackUsb = usbTaskStackFree();
  gStackOled = oledStackFree();
}

 void publishStats() {
  feature::Stats s;
  const bool measuring = usbMeasuring();
  if (measuring) s.flags |= feature::kStatMeasuring | feature::kStatLatencyValid;
  if (gSafeMode) s.flags |= feature::kStatSafeMode;
  s.loopsPerSecond = telemetry.loopsPerSecond();
  s.loop = telemetry.loopHistogram().summary();
  usbLatency(s.press, s.release);
  s.minFreeHeap = esp_get_minimum_free_heap_size();
  s.stackFree[0] = gStackLoop;
  s.stackFree[1] = gStackUsb;
  s.stackFree[2] = gStackOled;
  s.stackFree[3] = 0;  // sem Wi-Fi jogando
  s.uptimeS = static_cast<uint32_t>(esp_timer_get_time() / 1000000);
  s.rejected = debouncer.rejected();
  usbSetStats(s);
}

// ------------------------------------------------------------- OLED ----

 void fillHistory(OledGame& g) {
  static uint32_t lastRev = 0xFFFFFFFF;
  static char lines[kOledHistoryLines][22];
  if (history.revision() != lastRev) {
    lastRev = history.revision();
    formatHistoryLine(history, lines[0], sizeof(lines[0]));
    for (uint8_t i = 1; i < kOledHistoryLines; ++i) {
      lines[i][0] = 0;
      if (i - 1 >= history.size()) continue;
      const HistoryEntry& e = history.at(i - 1);
      char entry[16];
      formatHistoryEntry(e, entry, sizeof(entry));
      const unsigned long ms = e.dtMs > 99999 ? 99999 : e.dtMs;
      char line[40];
      snprintf(line, sizeof(line), "%-13s%5luMS", entry, ms);
      size_t n = strlen(line);
      if (n > sizeof(lines[i]) - 1) n = sizeof(lines[i]) - 1;
      memcpy(lines[i], line, n);
      lines[i][n] = 0;
    }
  }
  memcpy(g.history, lines, sizeof(lines));
}

 void oledGame(uint32_t physical, uint32_t oriented, bool noUsb) {
  static uint32_t lastPhys = 0xFFFFFFFF, lastOri = 0, lastCfgRev = 0, lastHistRev = 0;
  static bool lastNoUsb = false;
  const uint32_t histRev = config.oledLayout == OledLayout::History ? history.revision() : 0;
  if (physical == lastPhys && oriented == lastOri && gConfigRev == lastCfgRev &&
      histRev == lastHistRev && noUsb == lastNoUsb)
    return;
  lastPhys = physical;
  lastOri = oriented;
  lastCfgRev = gConfigRev;
  lastHistRev = histRev;
  lastNoUsb = noUsb;
  OledGame g;
  const Profile& p = config.profile();
  g.mode = config.mode;
  g.active = config.active;
  g.lock = config.lockMenu;
  g.socd = effectiveSocd(config);
  g.dpad = p.dpad;
  g.fourWay = p.fourWay;
  g.bypass = bypassActive(config);
  g.layout = config.oledLayout;
  g.warning = conformityShortText(conformityFlags(p));
  g.physical = physical;
  g.oriented = oriented;
  g.noUsb = noUsb;
  if (g.layout == OledLayout::History) fillHistory(g);
  oledUpdate(g);
}

// --------------------------------------------- modo configuração Wi-Fi ----
// Sem USB de controle: lê os botões, aplica remapeamento, trava e SOCD só
// para mostrar na página, e atende o que a página pedir.

 void webModeLoop(uint32_t now, uint32_t raw, uint32_t physical, uint32_t oriented) {
  telemetry.update(raw, physical, now);
  confirmLoop(physical, now);
  const Profile& p = config.profile();
  uint32_t logical = applyLock(applyRemap(oriented, p), config);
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
    webPublish(config, s);
  }

  Config fromWeb;
  if (webTakeConfig(fromWeb) && configChangeAllowed(config, fromWeb)) {
    config = fromWeb;
    saveConfig();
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
    case WebCommand::Restart:
      restartNow("saindo do modo configuração");
    case WebCommand::None:
      break;
  }
  if (webIdleExpired(now) && !gConfirm.active()) restartNow("modo configuração sem uso");

  LedState led;
  led.mode = config.mode;
  led.webMode = true;
  led.confirming = gConfirm.active();
  ledsUpdate(led, now);
  OledGame g;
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
    if (webSavePassword(password)) {
      Serial.println("leverless: senha aleatória do Wi-Fi gerada (veja no display)");
    } else {
      Serial.println("leverless: ERRO ao gravar a senha do Wi-Fi gerada (vale só agora)");
    }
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

}  // namespace

 void setup() {
  Serial.begin(115200);  // log pela porta "UART"

  gResetKind = resetKindFromIdf(esp_reset_reason());
  gSafeMode = safeModeDecide(gResetKind, gSafeCounter);
  Serial.printf("leverless %s (core Arduino-ESP32 %s, ESP-IDF %s), reset: %s\n", FW_VERSION_STRING,
                ESP_ARDUINO_VERSION_STR, esp_get_idf_version(), resetKindName(gResetKind));

  initGpio();
  esp_rom_delay_us(5000);  // pull-ups estabilizarem antes de ler os combos de boot

  if (gSafeMode) {
    // 3 travamentos seguidos: sobe com o padrão, só na RAM, em HID, sem
    // OLED nem Wi-Fi. Sai desligando e ligando o cabo.
    config = Config{};
    Serial.println("leverless: MODO SEGURO (3 travamentos seguidos): padrão na RAM, nada é gravado;"
                   " desconecte e reconecte o cabo para sair");
  } else {
    loadConfigFromNvs();
    const uint32_t held = readRaw();
    const bool webNext = takeWebNext();  // consome o pedido do menu sempre
    gWebMode = isWebConfigCombo(held, config) || (webNext && !config.lockMenu);
    // Fábrica no boot: apaga também a senha (e uma config mais nova).
    if (!config.lockMenu && held == (btn::S1 | btn::S2 | btn::A1)) eraseStoredConfig();
    if (applyBootCombo(applyOrientation(held, config.orientation), config)) {
      saveConfig();
      logConfig("combo de boot salvo");
    } else {
      logConfig("boot");
    }
  }
  if (gReadOnly) Serial.println("leverless: config de firmware mais novo: nada será gravado");
  gActiveSeen = config.active;
  applyDebounce();
  socd.setMode(effectiveSocd(config));
  usbPublishConfig(config);

  ledsBegin();
  if (!gSafeMode) {
    gOledOk = oledBegin(config.oledContrast);
    if (gOledOk) Serial.println("leverless: display OLED encontrado");
  }
  usbSetFlags(featureFlags());
  latencyBegin();
  if (bypassActive(config)) {
    Serial.println("leverless: AVISO: SOCD Bypass ativo (direções opostas passam juntas;"
                   " proibido na EVO)");
    ledsBypassWarning(static_cast<uint32_t>(esp_timer_get_time()));
  }

  if (gWebMode) startWebMode();
  if (!gWebMode) usbBegin(config);
  updateStacks();
  setupWatchdog();
}

 void loop() {
  const uint32_t now = static_cast<uint32_t>(esp_timer_get_time());
  const uint32_t raw = readRaw();
  const uint32_t physical = debouncer.update(raw, now);
  // Direções na orientação certa (alavanca montada de lado ou espelhada).
  // LEDs, a tela Leverless e a telemetria continuam com os botões físicos.
  const uint32_t oriented = applyOrientation(physical, config.orientation);

  static uint32_t lastStacksUs = 0;
  if (now - lastStacksUs >= kStacksEveryUs) {
    lastStacksUs = now;
    updateStacks();
  }
  if (!gSafeMode && !gStable && now >= kSafeModeStableUs) {
    safeModeMarkStable(gSafeCounter);  // pânicos espaçados não se somam
    gStable = true;
  }

  if (gWebMode) {
    webModeLoop(now, raw, physical, oriented);
    return;
  }

  // Telemetria (apertos, repiques, leituras por segundo, histograma do
  // intervalo do laço): só contadores, poucas instruções por volta.
  telemetry.update(raw, physical, now);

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
    afterMenu = menu.process(input, now, config, menuCmd);
    if (!menuWasOpen && menu.isOpen()) gBeforeMenu = config;
    if (menu.isOpen()) oledSetContrast(config.oledContrast);  // contraste ao vivo
    menuCommand(menuCmd);
  }

  Action action;
  const uint32_t passed = hotkeys.process(afterMenu, now, config, action);
  if (action != Action::None && applyAction(action, config)) {
    hotkeys.markChanged();
    configChanged();
    flashAction(action);
  }
  // Salva só quando a camada de atalhos fecha: a escrita na flash leva alguns
  // milissegundos e nessa hora o jogador está soltando os botões.
  if (hotkeys.takeSaveRequest()) {
    saveConfig();
    logConfig("atalho salvo");
  }

  // Configuração e comandos vindos da página web (WebHID).
  webHidCommands(physical, now);

  const Profile& p = config.profile();
  uint32_t logical = applyLock(applyRemap(passed, p), config);
  if (hotkeys.captureHeld()) logical |= btn::CAPTURE;  // só no modo Switch
  if (p.fourWay) logical = fourWay.apply(logical);
  const uint32_t output = socd.apply(logical);
  const bool sent = usbSend(output, config, now);
  if (sent) latencyToggle();

  static uint32_t lastStatsUs = 0;
  if (config.mode == InputMode::Hid && now - lastStatsUs >= kStatsEveryUs) {
    lastStatsUs = now;
    publishStats();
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
      oledGame(physical, oriented, !mounted && now - unmountedSinceUs >= kNoUsbWarnUs);
    }
  }
}

