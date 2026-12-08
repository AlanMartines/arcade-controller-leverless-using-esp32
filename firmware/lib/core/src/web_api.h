// Partes puras do modo configuração por Wi-Fi (testadas no PC): combo de
// boot, senha da rede, resposta DNS do portal cativo e o JSON da página.
//
// Modo configuração: segure S2 (Start) SOZINHO ao conectar o cabo. O
// controle não vira controle: cria a rede "Leverless-XXXX" (senha padrão
// kDefaultWifiPassword) e serve a página em http://192.168.4.1. O Wi-Fi só
// existe nesse modo; jogando, o rádio fica desligado.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"

constexpr const char* kDefaultWifiPassword = "leverless";
constexpr size_t kWifiPasswordMin = 8;   // limites do WPA2-PSK
constexpr size_t kWifiPasswordMax = 63;

// true se os botões segurados no boot pedem o modo configuração (S2 sozinho).
bool isWebConfigCombo(uint32_t held);

// 8 a 63 caracteres ASCII imprimíveis (WPA2-PSK em texto).
bool isValidWifiPassword(const char* s, size_t len);

// Portal cativo: transforma a consulta DNS em `buf` (len bytes) na resposta,
// no mesmo buffer. Consulta do tipo A recebe `ip`; os outros tipos recebem
// resposta sem registro. Devolve o tamanho da resposta, ou 0 para ignorar
// (pacote inválido, que não é consulta, ou que não cabe em `cap`).
size_t dnsAnswer(uint8_t* buf, size_t len, size_t cap, const uint8_t ip[4]);

struct WebStatus {
  uint8_t mode = 0, active = 0;
  bool lock = false;
  uint8_t socd = 0;
  uint32_t physical = 0;  // botões físicos (depois do debounce)
  uint32_t logical = 0;   // depois do remapeamento e da trava
  uint32_t output = 0;    // o que iria para o jogo (depois do SOCD)
  uint32_t uptimeS = 0;
  int16_t tempDeciC = INT16_MIN;  // INT16_MIN = sem leitura
  uint32_t loopsPerSecond = 0, maxGapUs = 0;
  uint8_t stations = 0;
  uint32_t presses[kButtons] = {};
  uint32_t bounces[kButtons] = {};
};

// JSON de /api/estado. Devolve o tamanho escrito, ou 0 se não couber.
size_t formatStatusJson(char* out, size_t cap, const WebStatus& s);

// JSON de /api/info: versão, nome da rede, partição em uso e o GPIO de cada
// botão (índice = bit de buttons.h; -1 = sem pino). 0 se não couber.
size_t formatInfoJson(char* out, size_t cap, const char* version, const char* ssid,
                      const char* partition, const int8_t gpioByBit[kButtons]);
