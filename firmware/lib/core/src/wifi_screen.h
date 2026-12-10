// Texto da tela do modo Wi-Fi no OLED (A-P3.23, A-P3.31), puro e testado no
// PC. 4 linhas de 21 colunas (o resto da tela mostra os botões):
//   0  "WIFI 192.168.4.1"
//   1  nome da rede, como é (ex.: "Leverless-AB12"; nada de maiúsculas)
//   2  "SENHA:" (vazia se a senha não é mostrada)
//   3  a senha, numa linha só dela
// A senha só aparece se couber nas 21 colunas e se a fonte tiver todas as
// letras (`drawable`); senão "(A ESCOLHIDA)": quem escolheu sabe qual é.
#pragma once

#include <stddef.h>

constexpr size_t kWifiScreenCols = 21;
constexpr size_t kWifiScreenLines = 4;

struct WifiScreen {
  char line[kWifiScreenLines][kWifiScreenCols + 1] = {};
};

// `password` nullptr = não mostra nada (sem OLED na 1ª entrada); "" = a
// senha foi trocada pela página: "(A ESCOLHIDA)".
void formatWifiScreen(const char* ssid, const char* password, bool (*drawable)(char), WifiScreen& out);
