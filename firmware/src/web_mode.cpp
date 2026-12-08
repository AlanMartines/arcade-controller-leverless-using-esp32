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
#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_ota_ops.h"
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
WebCommand gWebCommand = WebCommand::None;
volatile uint32_t gWebLastUseUs = 0;
char gWebSsidBuf[33] = "";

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

// Pedido de escrita vindo da própria página (ver web_mode.h).
bool webTrusted(httpd_req_t* r) {
  gWebLastUseUs = webNowUs();
  char v[4];
  if (httpd_req_get_hdr_value_str(r, "X-Leverless", v, sizeof(v)) == ESP_OK && strcmp(v, "1") == 0)
    return true;
  httpd_resp_send_err(r, HTTPD_403_FORBIDDEN, "pedido sem o cabecalho da pagina");
  return false;
}

// Lê exatamente `len` bytes do corpo. false se a conexão cair.
bool webRecvAll(httpd_req_t* r, char* buf, size_t len) {
  size_t got = 0;
  while (got < len) {
    const int n = httpd_req_recv(r, buf + got, len - got);
    if (n == HTTPD_SOCK_ERR_TIMEOUT) continue;
    if (n <= 0) return false;
    got += static_cast<size_t>(n);
  }
  return true;
}

esp_err_t webSendNoContent(httpd_req_t* r) {
  httpd_resp_set_status(r, "204 No Content");
  webCommonHeaders(r);
  return httpd_resp_send(r, nullptr, 0);
}

esp_err_t webAsset(httpd_req_t* r) {
  gWebLastUseUs = webNowUs();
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
  gWebLastUseUs = webNowUs();
  int8_t gpio[kButtons];
  for (uint8_t i = 0; i < kButtons; ++i) gpio[i] = -1;
  for (const auto& p : pins::kMap) gpio[__builtin_ctz(p.button)] = static_cast<int8_t>(p.gpio);
  const esp_partition_t* part = esp_ota_get_running_partition();
  char out[256];
  const size_t n = formatInfoJson(out, sizeof(out), FW_VERSION_STRING, gWebSsidBuf,
                                  part ? part->label : "?", gpio);
  if (n == 0) return httpd_resp_send_500(r);
  httpd_resp_set_type(r, "application/json");
  webCommonHeaders(r);
  return httpd_resp_send(r, out, static_cast<ssize_t>(n));
}

esp_err_t webStatus(httpd_req_t* r) {
  gWebLastUseUs = webNowUs();
  WebStatus s;
  portENTER_CRITICAL(&gWebMux);
  s = gWebStatus;
  portEXIT_CRITICAL(&gWebMux);
  s.uptimeS = static_cast<uint32_t>(esp_timer_get_time() / 1000000);
  const float t = temperatureRead();
  if (!isnan(t)) s.tempDeciC = static_cast<int16_t>(lroundf(t * 10.0f));
  wifi_sta_list_t sta;
  if (esp_wifi_ap_get_sta_list(&sta) == ESP_OK) s.stations = static_cast<uint8_t>(sta.num);
  char out[640];
  const size_t n = formatStatusJson(out, sizeof(out), s);
  if (n == 0) return httpd_resp_send_500(r);
  httpd_resp_set_type(r, "application/json");
  webCommonHeaders(r);
  return httpd_resp_send(r, out, static_cast<ssize_t>(n));
}

esp_err_t webGetConfig(httpd_req_t* r) {
  gWebLastUseUs = webNowUs();
  Config c;
  portENTER_CRITICAL(&gWebMux);
  c = gWebHasStaged ? gWebStaged : gWebCfg;
  portEXIT_CRITICAL(&gWebMux);
  uint8_t blob[kConfigSize];
  encodeConfig(c, blob);
  httpd_resp_set_type(r, "application/octet-stream");
  webCommonHeaders(r);
  return httpd_resp_send(r, reinterpret_cast<const char*>(blob), sizeof(blob));
}

esp_err_t webPostConfig(httpd_req_t* r) {
  if (!webTrusted(r)) return ESP_OK;
  uint8_t blob[kConfigSize];
  Config c;
  if (r->content_len != kConfigSize || !webRecvAll(r, reinterpret_cast<char*>(blob), sizeof(blob)) ||
      !decodeConfig(blob, sizeof(blob), c)) {
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "configuracao invalida");
  }
  portENTER_CRITICAL(&gWebMux);
  gWebStaged = c;
  gWebHasStaged = true;
  portEXIT_CRITICAL(&gWebMux);
  return webSendNoContent(r);
}

esp_err_t webPostPassword(httpd_req_t* r) {
  if (!webTrusted(r)) return ESP_OK;
  char pw[kWifiPasswordMax + 1];
  const size_t len = r->content_len;
  if (len > kWifiPasswordMax || !webRecvAll(r, pw, len) || !isValidWifiPassword(pw, len)) {
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "a senha precisa ter de 8 a 63 caracteres ASCII");
  }
  pw[len] = 0;
  nvs_handle_t h;
  esp_err_t e = nvs_open(kWebNvsNamespace, NVS_READWRITE, &h);
  if (e == ESP_OK) {
    e = nvs_set_str(h, kWebNvsKey, pw);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
  }
  memset(pw, 0, sizeof(pw));
  if (e != ESP_OK) return httpd_resp_send_500(r);
  return webSendNoContent(r);
}

esp_err_t webPostCommand(httpd_req_t* r) {
  if (!webTrusted(r)) return ESP_OK;
  webSetCommand(static_cast<WebCommand>(reinterpret_cast<uintptr_t>(r->user_ctx)));
  return webSendNoContent(r);
}

// Atualização OTA: grava na outra partição de app e só troca o boot se a
// imagem inteira chegar e for válida (esp_ota_end confere o cabeçalho e o
// SHA-256). Se algo falhar, o firmware atual continua.
esp_err_t webPostFirmware(httpd_req_t* r) {
  if (!webTrusted(r)) return ESP_OK;
  const esp_partition_t* part = esp_ota_get_next_update_partition(nullptr);
  if (part == nullptr) return httpd_resp_send_err(r, HTTPD_500_INTERNAL_SERVER_ERROR, "sem particao de atualizacao");
  if (r->content_len == 0 || r->content_len > part->size)
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "arquivo vazio ou maior que a particao");

  esp_ota_handle_t ota = 0;
  if (esp_ota_begin(part, OTA_WITH_SEQUENTIAL_WRITES, &ota) != ESP_OK)
    return httpd_resp_send_err(r, HTTPD_500_INTERNAL_SERVER_ERROR, "falha ao iniciar a gravacao");

  constexpr size_t kChunk = 4096;
  char* buf = static_cast<char*>(malloc(kChunk));
  bool ok = buf != nullptr;
  size_t left = r->content_len;
  // Confere o começo antes de gravar: imagem de app (0xE9), do ESP32-S3, com
  // o descritor de app logo depois do 1º segmento. O binário unificado do
  // gravador web começa pelo bootloader e cai aqui.
  constexpr size_t kHead = 36;
  if (ok && left >= kHead && webRecvAll(r, buf, kHead)) {
    const auto* b = reinterpret_cast<const uint8_t*>(buf);
    const uint16_t chip = b[12] | (b[13] << 8);
    const uint32_t magic = b[32] | (b[33] << 8) | (b[34] << 16) | (static_cast<uint32_t>(b[35]) << 24);
    ok = b[0] == 0xE9 && chip == ESP_CHIP_ID_ESP32S3 && magic == ESP_APP_DESC_MAGIC_WORD &&
         esp_ota_write(ota, buf, kHead) == ESP_OK;
    left -= kHead;
  } else {
    ok = false;
  }
  while (ok && left > 0) {
    gWebLastUseUs = webNowUs();
    const int n = httpd_req_recv(r, buf, left < kChunk ? left : kChunk);
    if (n == HTTPD_SOCK_ERR_TIMEOUT) continue;
    if (n <= 0) {
      ok = false;
      break;
    }
    ok = esp_ota_write(ota, buf, static_cast<size_t>(n)) == ESP_OK;
    left -= static_cast<size_t>(n);
  }
  free(buf);
  if (!ok) {
    esp_ota_abort(ota);
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST,
                               "envio interrompido ou arquivo nao e o .bin do app (firmware.bin)");
  }
  if (esp_ota_end(ota) != ESP_OK || esp_ota_set_boot_partition(part) != ESP_OK)
    return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "imagem invalida; o firmware atual foi mantido");
  webSendNoContent(r);
  webSetCommand(WebCommand::Restart);
  return ESP_OK;
}

// Portal cativo: qualquer outro endereço leva à página.
esp_err_t webRedirect(httpd_req_t* r) {
  gWebLastUseUs = webNowUs();
  httpd_resp_set_status(r, "302 Found");
  httpd_resp_set_hdr(r, "Location", kWebHome);
  webCommonHeaders(r);
  return httpd_resp_send(r, nullptr, 0);
}

bool webStartServer() {
  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.max_uri_handlers = 20;
  c.stack_size = 8192;
  c.core_id = 0;  // longe do loop de leitura (núcleo 1)
  c.lru_purge_enable = true;
  c.uri_match_fn = httpd_uri_match_wildcard;
  httpd_handle_t srv = nullptr;
  if (httpd_start(&srv, &c) != ESP_OK) return false;

  auto add = [srv](const char* uri, httpd_method_t m, esp_err_t (*fn)(httpd_req_t*), void* ctx = nullptr) {
    httpd_uri_t u = {};
    u.uri = uri;
    u.method = m;
    u.handler = fn;
    u.user_ctx = ctx;
    httpd_register_uri_handler(srv, &u);
  };
  for (const auto& a : kWebAssets) add(a.path, HTTP_GET, webAsset, const_cast<WebAsset*>(&a));
  add("/api/info", HTTP_GET, webInfo);
  add("/api/estado", HTTP_GET, webStatus);
  add("/api/config", HTTP_GET, webGetConfig);
  add("/api/config", HTTP_POST, webPostConfig);
  add("/api/senha", HTTP_POST, webPostPassword);
  add("/api/firmware", HTTP_POST, webPostFirmware);
  add("/api/zerar", HTTP_POST, webPostCommand,
      reinterpret_cast<void*>(static_cast<uintptr_t>(WebCommand::ResetCounters)));
  add("/api/fabrica", HTTP_POST, webPostCommand,
      reinterpret_cast<void*>(static_cast<uintptr_t>(WebCommand::Factory)));
  add("/api/sair", HTTP_POST, webPostCommand,
      reinterpret_cast<void*>(static_cast<uintptr_t>(WebCommand::Restart)));
  add("/*", HTTP_GET, webRedirect);  // por último: o servidor testa na ordem
  return true;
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
    if (n <= 0) continue;
    const size_t m = dnsAnswer(buf, static_cast<size_t>(n), sizeof(buf), kWebIp);
    if (m > 0) sendto(s, buf, m, 0, reinterpret_cast<sockaddr*>(&from), fromLen);
  }
}

// --------------------------------------------------------------- Wi-Fi ----

bool webStartAp(const char* password) {
  esp_err_t e = esp_netif_init();
  if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return false;
  e = esp_event_loop_create_default();
  if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return false;
  if (esp_netif_create_default_wifi_ap() == nullptr) return false;

  wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
  if (esp_wifi_init(&init) != ESP_OK) return false;
  esp_wifi_set_storage(WIFI_STORAGE_RAM);  // nada de Wi-Fi gravado na flash

  uint8_t mac[6] = {};
  esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
  snprintf(gWebSsidBuf, sizeof(gWebSsidBuf), "Leverless-%02X%02X", mac[4], mac[5]);

  wifi_config_t wc = {};
  memcpy(wc.ap.ssid, gWebSsidBuf, strlen(gWebSsidBuf));
  wc.ap.ssid_len = static_cast<uint8_t>(strlen(gWebSsidBuf));
  strncpy(reinterpret_cast<char*>(wc.ap.password), password, sizeof(wc.ap.password) - 1);
  wc.ap.channel = 6;
  wc.ap.max_connection = 2;
  wc.ap.authmode = WIFI_AUTH_WPA2_PSK;
  wc.ap.pmf_cfg.required = false;

  return esp_wifi_set_mode(WIFI_MODE_AP) == ESP_OK && esp_wifi_set_config(WIFI_IF_AP, &wc) == ESP_OK &&
         esp_wifi_start() == ESP_OK;
}

}  // namespace

bool webBegin(const Config& cfg, const char* password) {
  gWebCfg = cfg;
  gWebLastUseUs = webNowUs();
  if (!isValidWifiPassword(password, strlen(password))) return false;
  if (!webStartAp(password)) return false;
  if (!webStartServer()) return false;
  xTaskCreatePinnedToCore(webDnsTask, "dns", 3072, nullptr, 2, nullptr, 0);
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
  }
  portEXIT_CRITICAL(&gWebMux);
  return has;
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
  // conectado sem a página aberta não conta como uso.
  constexpr uint32_t kIdleUs = kWebIdleMinutes * 60u * 1000000u;
  return nowUs - gWebLastUseUs >= kIdleUs;
}

void webLoadPassword(char* out, size_t cap) {
  strncpy(out, kDefaultWifiPassword, cap - 1);
  out[cap - 1] = 0;
  nvs_handle_t h;
  if (nvs_open(kWebNvsNamespace, NVS_READONLY, &h) != ESP_OK) return;
  char pw[kWifiPasswordMax + 1];
  size_t len = sizeof(pw);
  if (nvs_get_str(h, kWebNvsKey, pw, &len) == ESP_OK && isValidWifiPassword(pw, strlen(pw)) &&
      strlen(pw) < cap) {
    strcpy(out, pw);
  }
  nvs_close(h);
}

void webErasePassword() {
  nvs_handle_t h;
  if (nvs_open(kWebNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return;
  nvs_erase_key(h, kWebNvsKey);
  nvs_commit(h);
  nvs_close(h);
}
