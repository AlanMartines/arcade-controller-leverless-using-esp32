// Modo configuração por Wi-Fi: rede própria do controle + página embutida
// (firmware/web/, compactada em web_page.h) em http://192.168.4.1.
//
// Só liga quando S2 está segurado sozinho no boot. Nesse modo a USB de
// controle não é iniciada (nada vai para o jogo) e o Wi-Fi desliga sozinho,
// reiniciando no modo normal, depois de kWebIdleMinutes sem uso.
//
// API (HTTP, mesma origem; os POST exigem o cabeçalho "X-Leverless: 1", que
// uma página de outro site não consegue mandar sem permissão CORS):
//   GET  /              página               GET  /api/info    versão, rede, GPIOs
//   GET  /api/estado    telemetria (JSON)    GET  /api/config  configuração (binário, formato v1)
//   POST /api/config    grava a configuração (binário, formato v1 de config.h)
//   POST /api/senha     nova senha da rede (texto, 8 a 63 ASCII; vale no próximo boot)
//   POST /api/zerar     zera os contadores   POST /api/sair    reinicia no modo normal
//   POST /api/fabrica   padrão de fábrica (inclui a senha) e reinicia
// Só configuração: o firmware NÃO é atualizado por aqui, de propósito. Toda
// gravação de firmware é pela USB (gravador web, PlatformIO ou Arduino IDE).
// Qualquer outro endereço redireciona para a página (portal cativo).
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"
#include "web_api.h"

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

// Senha da rede guardada na NVS ("wifi_pw"); sem senha válida, a padrão.
void webLoadPassword(char* out, size_t cap);
void webErasePassword();
