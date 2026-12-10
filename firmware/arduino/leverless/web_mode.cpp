#include "web_mode.h"

#include <Arduino.h>  // temperatureRead()
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "nvs.h"
#include "pins.h"
#include "version.h"
#include "web_page.h"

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
// Resposta do laço ao POST /api/config em curso (A-P2.8): o pedido espera.
// Cada POST tem um número (revisão, achado 5): a resposta leva o número da
// config que o laço tirou, e o pedido só aceita a sua (um POST que desistiu
// com 503 não responde pelo seguinte).
WebConfigReply gWebReply = WebConfigReply::Pending;
uint32_t gWebSeq = 0;       // número do último POST (o de gWebStaged)
uint32_t gWebTakenSeq = 0;  // número da config que o laço tirou
uint32_t gWebReplySeq = 0;  // número da config de gWebReply
WebCommand gWebCommand = WebCommand::None;
volatile uint32_t gWebLastUseUs = 0;
char gWebSsidBuf[33] = "";
volatile bool gWebDefaultPw = true;  // senha da rede ainda é a padrão
TaskHandle_t gWebHttpTask = nullptr;
constexpr int kWebRecvTries = 3;     // tempos limite de recv seguidos até o 408
constexpr int kWebSockTimeoutS = 3;
constexpr int8_t kWebTxPowerQdBm = 34;  // 8,5 dBm (R2-P2.19)
constexpr uint32_t kWebReplyWaitMs = 3000;  // espera da gravação no POST /api/config
constexpr uint32_t kWebPwApplyUs = 500000;  // a resposta 204 sai antes de trocar a rede

// Senha nova da rede (A-P2.10), à espera de webPoll (laço) para ir ao AP.
char gWebNewPw[kWifiPasswordMax + 1] = "";
bool gWebNewPwPending = false;
uint32_t gWebNewPwAtUs = 0;

// JSON de /api/estado e /api/backup.json: alocado só no modo Wi-Fi
// (A-P3.70), em vez de 5 KB fixos em .bss jogando. Só a tarefa do
// servidor (uma) usa.
constexpr size_t kWebJsonCap = 3072;  // o JSON v4 de estado passa de 1 KB
static_assert(kBackupJsonMax <= kWebJsonCap, "o backup usa o mesmo buffer");
char* gWebJson = nullptr;

// Handlers: os assets da página, 11 da API e o "/*" do portal cativo, mais
// folga (A-P3.25). Cada registro é conferido.
constexpr size_t kWebApiHandlers = 11;
constexpr size_t kWebHandlers = sizeof(kWebAssets) / sizeof(kWebAssets[0]) + kWebApiHandlers + 1;
constexpr size_t kWebHandlerSlack = 2;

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

// Lê um cabeçalho. Ausente = "" (false). Longo demais para `out` =
// kWebHeaderTooLong (true): presente e nunca aceito (A-P3.26).
bool webHeader(httpd_req_t* r, const char* name, char* out, size_t cap) {
  const esp_err_t e = httpd_req_get_hdr_value_str(r, name, out, cap);
  if (e == ESP_OK) return true;
  if (e == ESP_ERR_HTTPD_RESULT_TRUNC) {
    strncpy(out, kWebHeaderTooLong, cap - 1);
    out[cap - 1] = 0;
    return true;
  }
  out[0] = 0;
  return false;
}

// Regras de Host, Origin e senha padrão (webCheckRequest, web_api.h) em
// todo pedido. false = a resposta já foi enviada. Só o pedido aceito conta
// como uso para a inatividade (A-P2.11).
bool webGuard(httpd_req_t* r, bool isPost) {
  char host[64], origin[96], path[64];
  webHeader(r, "Host", host, sizeof(host));
  const bool hasOrigin = webHeader(r, "Origin", origin, sizeof(origin));
  size_t i = 0;
  for (; r->uri[i] && r->uri[i] != '?' && i + 1 < sizeof(path); ++i) path[i] = r->uri[i];
  path[i] = 0;
  const WebVerdict v = webCheckRequest(isPost, path, host, hasOrigin ? origin : nullptr, nullptr, gWebDefaultPw);
  switch (v) {
    case WebVerdict::Allow:
      gWebLastUseUs = webNowUs();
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
    case WebVerdict::NeedNewPassword:
      httpd_resp_send_err(r, HTTPD_403_FORBIDDEN,
                          v == WebVerdict::BadOrigin ? "origem invalida" : "troque a senha padrao primeiro");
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

// Erro com um status que httpd_resp_send_err não tem (409, 503).
esp_err_t webSendStatus(httpd_req_t* r, const char* status, const char* text) {
  httpd_resp_set_status(r, status);
  httpd_resp_set_type(r, "text/plain");
  webCommonHeaders(r);
  return httpd_resp_sendstr(r, text);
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
  const size_t n = formatStatusJson(gWebJson, kWebJsonCap, s);
  if (n == 0) return httpd_resp_send_500(r);
  httpd_resp_set_type(r, "application/json");
  webCommonHeaders(r);
  return httpd_resp_send(r, gWebJson, static_cast<ssize_t>(n));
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
  const size_t n = formatBackupJson(gWebJson, kBackupJsonMax, c, FW_VERSION_STRING);
  if (n == 0) return httpd_resp_send_500(r);
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Content-Disposition", "attachment; filename=\"leverless-backup.json\"");
  webCommonHeaders(r);
  return httpd_resp_send(r, gWebJson, static_cast<ssize_t>(n));
}

esp_err_t webPostConfig(httpd_req_t* r) {
  if (!webTrusted(r)) return ESP_OK;
  uint8_t blob[kConfigSize];
  Config c;
  const size_t len = r->content_len;
  if (len != kConfigSize && len != kConfigSizeV3 && len != kConfigSizeV2 && len != kConfigSizeV1)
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
  const uint32_t seq = ++gWebSeq;
  portEXIT_CRITICAL(&gWebMux);
  // A-P2.8: responde só depois de o laço gravar (ou recusar). Uma tarefa
  // só para o servidor: esperar aqui não atrasa ninguém.
  WebConfigReply reply = WebConfigReply::Pending;
  for (uint32_t waited = 0; reply == WebConfigReply::Pending && waited < kWebReplyWaitMs; waited += 10) {
    vTaskDelay(pdMS_TO_TICKS(10));
    portENTER_CRITICAL(&gWebMux);
    if (gWebReplySeq == seq) reply = gWebReply;
    portEXIT_CRITICAL(&gWebMux);
  }
  if (reply == WebConfigReply::Saved) return webSendNoContent(r);
  if (reply == WebConfigReply::Locked) return httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "travado");
  if (reply == WebConfigReply::ReadOnly)
    return webSendStatus(r, "409 Conflict", "somente leitura: a config gravada e de um firmware mais novo");
  if (reply == WebConfigReply::SaveFailed)
    return httpd_resp_send_err(r, HTTPD_500_INTERNAL_SERVER_ERROR, "gravacao falhou");
  return webSendStatus(r, "503 Service Unavailable", "o controle nao confirmou a gravacao");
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
  if (ok) {
    // A-P2.10: a rede troca já (webPoll, depois da resposta), não só no
    // próximo boot. Até lá a regra da senha padrão continua a valer, e o
    // único lugar da rede está com quem pediu a troca.
    portENTER_CRITICAL(&gWebMux);
    memcpy(gWebNewPw, pw, sizeof(gWebNewPw));
    gWebNewPwPending = true;
    gWebNewPwAtUs = webNowUs() + kWebPwApplyUs;
    portEXIT_CRITICAL(&gWebMux);
  }
  memset(pw, 0, sizeof(pw));
  if (!ok) return httpd_resp_send_500(r);
  return webSendNoContent(r);
}

esp_err_t webPostCommand(httpd_req_t* r) {
  if (!webTrusted(r)) return ESP_OK;
  const auto cmd = static_cast<WebCommand>(reinterpret_cast<uintptr_t>(r->user_ctx));
  if (cmd == WebCommand::ShortTest || cmd == WebCommand::ClearCrash) {
    // Autoteste e apagar o core dump: recusados com a trava; o firmware
    // executa num momento quieto (sem botão apertado).
    if (webCurrentConfig().lockMenu) return httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "travado");
    webSetCommand(cmd);
    httpd_resp_set_status(r, "202 Accepted");
    webCommonHeaders(r);
    return httpd_resp_send(r, nullptr, 0);
  }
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

// Portal cativo: qualquer outro endereço leva à página. Não conta como uso
// (A-P2.11): o teste de conexão do celular manteria o rádio ligado.
esp_err_t webRedirect(httpd_req_t* r) {
  httpd_resp_set_status(r, "302 Found");
  httpd_resp_set_hdr(r, "Location", kWebHome);
  webCommonHeaders(r);
  return httpd_resp_send(r, nullptr, 0);
}

bool webStartServer() {
  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.max_uri_handlers = kWebHandlers + kWebHandlerSlack;
  c.stack_size = 8192;
  c.core_id = 0;  // longe do loop de leitura (núcleo 1)
  c.lru_purge_enable = true;
  c.uri_match_fn = httpd_uri_match_wildcard;
  c.recv_wait_timeout = kWebSockTimeoutS;
  c.send_wait_timeout = kWebSockTimeoutS;
  httpd_handle_t srv = nullptr;
  if (httpd_start(&srv, &c) != ESP_OK) return false;
  gWebHttpTask = xTaskGetHandle("httpd");

  // A-P3.25: um registro recusado (limite, URI repetida) derruba o modo
  // Wi-Fi com log, em vez de deixar o portal sem uma rota em silêncio.
  size_t added = 0;
  bool ok = true;
  auto add = [srv, &added, &ok](const char* uri, httpd_method_t m, esp_err_t (*fn)(httpd_req_t*),
                                void* ctx = nullptr) {
    httpd_uri_t u = {};
    u.uri = uri;
    u.method = m;
    u.handler = fn;
    u.user_ctx = ctx;
    const esp_err_t e = httpd_register_uri_handler(srv, &u);
    if (e != ESP_OK) {
      Serial.printf("leverless: rota %s não registrada: %s\n", uri, esp_err_to_name(e));
      ok = false;
    }
    ++added;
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
  add("/api/autoteste", HTTP_POST, webPostCommand,
      reinterpret_cast<void*>(static_cast<uintptr_t>(WebCommand::ShortTest)));
  add("/api/travamento/apagar", HTTP_POST, webPostCommand,
      reinterpret_cast<void*>(static_cast<uintptr_t>(WebCommand::ClearCrash)));
  add("/*", HTTP_GET, webRedirect);  // por último: o servidor testa na ordem
  if (added != kWebHandlers) {
    Serial.printf("leverless: %u rotas registradas, esperadas %u (kWebApiHandlers)\n",
                  static_cast<unsigned>(added), static_cast<unsigned>(kWebHandlers));
    ok = false;
  }
  if (!ok) httpd_stop(srv);
  return ok;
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
    if (n < 0) {
      // Erro no socket (A-P3.30): pausa, para não girar sem parar no núcleo
      // 0, cuja tarefa ociosa é vigiada pelo watchdog.
      vTaskDelay(pdMS_TO_TICKS(10));
      continue;
    }
    if (n == 0) continue;
    const size_t m = dnsAnswer(buf, static_cast<size_t>(n), sizeof(buf), kWebIp);
    if (m > 0) sendto(s, buf, m, 0, reinterpret_cast<sockaddr*>(&from), fromLen);
  }
}

// --------------------------------------------------------------- Wi-Fi ----

// Configuração do AP com `password` (também na troca de senha, A-P2.10).
void webApConfig(const char* password, wifi_config_t& wc) {
  wc = {};
  memcpy(wc.ap.ssid, gWebSsidBuf, strlen(gWebSsidBuf));
  wc.ap.ssid_len = static_cast<uint8_t>(strlen(gWebSsidBuf));
  // Até 63 letras (WPA2-PSK); o resto já é zero (wc = {}).
  memcpy(wc.ap.password, password, strnlen(password, sizeof(wc.ap.password) - 1));
  wc.ap.channel = 6;
  wc.ap.max_connection = 1;  // um aparelho por vez
  // WPA2 e WPA3 (SAE) juntos: aparelho novo usa WPA3, o antigo cai no WPA2.
  wc.ap.authmode = WIFI_AUTH_WPA2_WPA3_PSK;
  wc.ap.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
  wc.ap.pmf_cfg.capable = true;  // o WPA3 exige PMF; o WPA2 continua sem
  wc.ap.pmf_cfg.required = false;
}

bool webStartAp(const char* password) {
  esp_err_t e = esp_netif_init();
  if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return false;
  e = esp_event_loop_create_default();
  if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return false;
  if (esp_netif_create_default_wifi_ap() == nullptr) return false;

  wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
  if (esp_wifi_init(&init) != ESP_OK) return false;
  // Nada de Wi-Fi gravado na flash. Se falhar, a NVS do Wi-Fi seria usada:
  // melhor não subir.
  if (esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK) return false;

  uint8_t mac[6] = {};
  esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
  (void)snprintf(gWebSsidBuf, sizeof(gWebSsidBuf), "Leverless-%02X%02X", mac[4], mac[5]);

  wifi_config_t wc;
  webApConfig(password, wc);

  if (esp_wifi_set_mode(WIFI_MODE_AP) != ESP_OK || esp_wifi_set_config(WIFI_IF_AP, &wc) != ESP_OK ||
      esp_wifi_start() != ESP_OK)
    return false;
  // 8,5 dBm (unidade de 0,25 dBm): só depois de esp_wifi_start. Se falhar,
  // segue com a potência padrão (avisa no log).
  const esp_err_t ep = esp_wifi_set_max_tx_power(kWebTxPowerQdBm);
  if (ep != ESP_OK) Serial.printf("leverless: potência do Wi-Fi não reduzida: %s\n", esp_err_to_name(ep));
  return true;
}

}  // namespace

bool webBegin(const Config& cfg, const char* password) {
  gWebCfg = cfg;
  gWebLastUseUs = webNowUs();
  if (!isValidWifiPassword(password, strlen(password))) return false;
  gWebDefaultPw = isDefaultWifiPassword(password);
  if (gWebJson == nullptr) gWebJson = static_cast<char*>(malloc(kWebJsonCap));
  if (gWebJson == nullptr) {
    Serial.println("leverless: sem memória para o modo Wi-Fi");
    return false;
  }
  // Falhou no meio: desliga o rádio (o controle segue no modo normal, e
  // jogando o Wi-Fi não pode ficar no ar).
  if (!webStartAp(password) || !webStartServer()) {
    esp_wifi_stop();
    esp_wifi_deinit();
    return false;
  }
  // Sem a tarefa do DNS (A-P3.30) a página continua em http://192.168.4.1;
  // só o aviso automático de "entrar na rede" do celular deixa de aparecer.
  if (xTaskCreatePinnedToCore(webDnsTask, "dns", 3072, nullptr, 2, nullptr, 0) != pdPASS)
    Serial.println("leverless: tarefa do DNS não criada (portal cativo sem DNS)");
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
    gWebTakenSeq = gWebSeq;
  }
  portEXIT_CRITICAL(&gWebMux);
  return has;
}

void webConfigReply(WebConfigReply r) {
  portENTER_CRITICAL(&gWebMux);
  gWebReply = r;
  gWebReplySeq = gWebTakenSeq;
  portEXIT_CRITICAL(&gWebMux);
}

bool webPoll(uint32_t nowUs) {
  char pw[kWifiPasswordMax + 1];
  bool due = false;
  portENTER_CRITICAL(&gWebMux);
  if (gWebNewPwPending && static_cast<int32_t>(nowUs - gWebNewPwAtUs) >= 0) {
    memcpy(pw, gWebNewPw, sizeof(pw));
    memset(gWebNewPw, 0, sizeof(gWebNewPw));
    gWebNewPwPending = false;
    due = true;
  }
  portEXIT_CRITICAL(&gWebMux);
  if (!due) return false;
  // A-P2.10: a senha antiga deixa de valer já. Quem estava conectado cai e
  // conecta de novo com a nova (a página avisa).
  wifi_config_t wc;
  webApConfig(pw, wc);
  const bool isDefault = isDefaultWifiPassword(pw);
  memset(pw, 0, sizeof(pw));
  const esp_err_t e = esp_wifi_set_config(WIFI_IF_AP, &wc);
  memset(&wc, 0, sizeof(wc));
  // A regra da senha padrão segue a senha GRAVADA (revisão, achado 4): com
  // ela trocada a API libera, mesmo que o rádio só a use ao reiniciar.
  gWebDefaultPw = isDefault;
  if (e != ESP_OK) {
    Serial.printf("leverless: senha da rede NÃO trocada agora (%s); vale ao reiniciar\n", esp_err_to_name(e));
    return false;
  }
  esp_wifi_deauth_sta(0);  // 0 = todos
  Serial.println("leverless: senha da rede trocada; conecte de novo com a senha nova");
  return true;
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
  // conectado sem a página aberta, o portal cativo e pedidos recusados não
  // contam como uso (A-P2.11).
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
