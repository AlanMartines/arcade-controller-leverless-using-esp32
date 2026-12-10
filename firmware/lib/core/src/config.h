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
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "report.h"
#include "ruleset.h"
#include "socd.h"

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

// Estrito: true só se o bloco (v1 a v4) estiver inteiro, com o tamanho EXATO
// da versão (A-P3.9, como o JS) e válido. Usado no que vem de fora (POST do
// Wi-Fi) e na cópia A/B. Em falha, `cfg` não muda.
bool decodeConfig(const uint8_t* in, size_t len, Config& cfg);

enum class LoadStatus : uint8_t {
  Ok = 0,         // lido inteiro
  Recovered = 1,  // lido, mas algum perfil ou campo do global voltou ao
                  // padrão (ou havia bytes a mais no fim)
  Empty = 2,      // nada gravado (len 0)
  Invalid = 3,    // versão desconhecida ou bloco curto: padrão de fábrica
  Newer = 4,      // versão maior que a conhecida: padrão, NÃO gravar
};

struct LoadResult {
  LoadStatus status = LoadStatus::Empty;
  uint8_t version = 0;      // versão do bloco lido (0 = nenhum)
  uint8_t badProfiles = 0;  // bit i = perfil i voltou ao padrão
  bool badGlobal = false;   // algum campo do bloco global voltou ao padrão
};

// Leitura da NVS, tolerante: recupera perfil a perfil e, no bloco global,
// campo a campo (A-P2.7). `cfg` sempre termina válido (padrão de fábrica no
// que não deu para ler).
//
// Regra para quem muda o formato: um valor de enum NOVO num campo existente
// pode ficar no mesmo kFormatVersion (o firmware antigo volta só aquele
// campo ao padrão e marca Recovered); um campo novo ou um layout diferente
// exige subir kFormatVersion.
LoadResult loadConfig(const uint8_t* in, size_t len, Config& cfg);

// true se o bloco gravado é de um firmware mais novo: não grave por cima.
bool configIsReadOnly(const uint8_t* in, size_t len);

// true se vale gravar `cfg`: o bloco gravado não é mais novo e é diferente
// (byte a byte) do que `cfg` gera. Evita desgaste da flash.
bool configNeedsWrite(const uint8_t* stored, size_t storedLen, const Config& cfg);
