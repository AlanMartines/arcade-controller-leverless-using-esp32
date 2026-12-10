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
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"
#include "input_history.h"
#include "short_test.h"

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
  void afterValueChange();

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
