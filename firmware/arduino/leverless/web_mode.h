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
// mostrada na tela (o OLED mostra a senha gravada que couber nas 21 colunas
// e tiver só letras da fonte, A-P3.23). Enquanto a senha for a padrão, a API
// só aceita GET de estado/info/página e POST /api/senha (403 nos outros):
// troque primeiro. Trocar a senha (POST /api/senha) troca também a da rede
// ~0,5 s depois da resposta (A-P2.10): o aparelho conectado cai e precisa
// conectar de novo com a senha nova; a senha antiga deixa de valer na hora,
// não só no próximo boot.
//
// Todo pedido passa por webCheckRequest (web_api.h): Host tem de ser
// 192.168.4.1 (com ou sem :80) — GET com outro Host é redirecionado (portal
// cativo), POST recebe 403 — e o Origin dos POST, se vier, tem de ser o do
// próprio controle. Os POST exigem também o cabeçalho "X-Leverless: 1".
// Host ou Origin maiores que o buffer contam como presentes e inválidos
// (kWebHeaderTooLong, A-P3.26): 403, nunca "ausente".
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
//   POST /api/config       grava a configuração (186 bytes v4; aceita v1..v3)
//                          e só responde depois da gravação (A-P2.8):
//                          204 gravada; 403 "travado" (trava ligada: trocar
//                          o modo USB ou desligar a trava); 409 "somente
//                          leitura" (config de firmware mais novo: nada
//                          muda); 500 "gravacao falhou" (NVS); 503 se o laço
//                          não responder em 3 s
//   POST /api/senha        nova senha da rede (texto, 8 a 63 ASCII): 204, e
//                          a rede passa a usar a senha nova ~0,5 s depois
//                          (reconecte com ela)
//   POST /api/zerar        zera os contadores
//   POST /api/autoteste    autoteste de curtos entre os botões (R2-P3.14):
//                          202; o resultado sai em /api/estado ("autoteste").
//                          Trava ligada => 403
//   POST /api/travamento/apagar  apaga o relatório de travamento (core dump),
//                          depois de a página copiar o resumo: 202 (apaga num
//                          momento quieto, em até 10 s); trava ligada => 403
//   POST /api/sair         reinicia no modo normal
//   POST /api/fabrica      padrão de fábrica (inclui a senha): 202 e o
//                          controle pede "Segure Start 2 s"; trava ligada => 403
// Só configuração: o firmware NÃO é atualizado por aqui, de propósito.
// Qualquer outro endereço redireciona para a página (portal cativo).
//
// Inatividade (A-P2.11): só os pedidos aceitos (Host 192.168.4.1, página e
// /api/*) contam como uso. O redirecionamento do portal cativo (testes de
// conexão do Android e do Windows) e os pedidos recusados não renovam o
// prazo de kWebIdleMinutes.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"
#include "web_api.h"

constexpr uint32_t kWebIdleMinutes = 10;

enum class WebCommand : uint8_t { None, ResetCounters, Factory, Restart, ShortTest, ClearCrash };

// Resposta do laço a um POST /api/config (webConfigReply).
enum class WebConfigReply : uint8_t { Pending, Saved, Locked, ReadOnly, SaveFailed };

// Liga a rede e o servidor. `password` precisa ser válida (web_api.h).
// Devolve false se algo falhar; aí o controle segue no modo normal.
bool webBegin(const Config& cfg, const char* password);

// Nome da rede criada ("Leverless-XXXX"), para o log e o OLED.
const char* webSsid();

// Chamados pelo loop principal (núcleo 1); o servidor roda no núcleo 0.
void webPublish(const Config& cfg, const WebStatus& status);
// Configuração recebida por POST /api/config. Quem a tirar TEM de chamar
// webConfigReply com o resultado: o pedido HTTP espera por ele.
bool webTakeConfig(Config& out);
void webConfigReply(WebConfigReply r);
WebCommand webTakeCommand();
// Troca da senha da rede pedida pela página (A-P2.10): aplica no AP quando
// chega a hora. Chame a cada volta do laço no modo Wi-Fi. true na volta em
// que a rede passou a usar a senha nova (o OLED deixa de mostrar a antiga).
bool webPoll(uint32_t nowUs);

// true depois de kWebIdleMinutes sem nenhum pedido aceito (A-P2.11).
bool webIdleExpired(uint32_t nowUs);

// Senha da rede guardada na NVS ("wifi_pw"). Devolve true se havia uma
// gravada; senão `out` recebe a padrão.
bool webLoadPassword(char* out, size_t cap);
bool webSavePassword(const char* pw);
void webErasePassword();

// Menor pilha livre (bytes) da tarefa do servidor HTTP; 0 se não achar.
uint16_t webTaskStackFree();
