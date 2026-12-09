// Display OLED SSD1306 128x64 (I2C, 0x3C) opcional: mostra modo, SOCD,
// perfil, trava e os botões apertados, e o menu de ajustes (menu.h). Roda numa tarefa de baixa prioridade
// no núcleo 0, longe do loop de leitura (núcleo 1): a transferência I2C de
// um quadro (~25 ms) nunca atrasa o controle.
#pragma once

#include <stdint.h>

#include "config.h"

// Procura o display; sem display, os outros oled* não fazem nada.
bool oledBegin();

// Modo configuração por Wi-Fi: mostra o nome da rede e o endereço da página.
void oledSetWebInfo(const char* ssid);

// Copia o estado para a tarefa do display (barato: só copia e marca).
void oledUpdate(const Config& cfg, uint32_t physical);

// Menu (menu.h): mostra a tela pronta no lugar do estado, até oledHideMenu.
struct MenuView;
void oledShowMenu(const MenuView& v);
void oledHideMenu();
