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
#pragma once

#include <stdint.h>

#include "config.h"
#include "input_history.h"

// Procura o display; sem display, os outros oled* não fazem nada.
bool oledBegin(uint8_t contrast);

void oledSetContrast(uint8_t contrast);

// Protetor de tela: apaga o painel (`asleep`) e desloca o desenho `shift` px.
void oledSetSleep(bool asleep, uint8_t shift);

// Modo configuração por Wi-Fi: nome da rede (como é), senha (nullptr = não
// mostra; numa linha própria) e o endereço da página (wifi_screen.h).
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
