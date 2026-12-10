// Display OLED SSD1306 128x64 (I2C, 0x3C) opcional: mostra modo, SOCD,
// perfil, trava e os botões apertados (layouts Leverless, Stick e Histórico),
// o menu de ajustes (menu.h), avisos ampliados dos atalhos, a tela "Segure
// Start 2 s" e o modo Wi-Fi (rede e senha). Roda numa tarefa de baixa
// prioridade no núcleo 0, longe do loop de leitura (núcleo 1): a
// transferência I2C de um quadro (~25 ms) nunca atrasa o controle.
//
// I2C com tempo limite curto; depois de alguns erros seguidos o barramento é
// reiniciado (Wire.end/begin + init do display), com tentativas espaçadas.
#pragma once

#include <stdint.h>

#include "config.h"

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
