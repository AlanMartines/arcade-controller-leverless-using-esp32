// Partes puras do modo configuração por Wi-Fi (testadas no PC): combo de
// boot, senha da rede, regras de Host/Origin e da senha padrão, resposta DNS
// do portal cativo e os JSON da página (estado, info e backup).
//
// Modo configuração: segure S2 (Start) SOZINHO ao conectar o cabo (ignorado
// com a trava ligada). O controle não vira controle: cria a rede
// "Leverless-XXXX" e serve a página em http://192.168.4.1. O Wi-Fi só existe
// nesse modo; jogando, o rádio fica desligado.
//
// Senha padrão (kDefaultWifiPassword): enquanto ela valer, a API só aceita
// GET (página e estado) e POST /api/senha: a página obriga a trocar primeiro.
// Com OLED, a primeira entrada no modo Wi-Fi gera uma senha aleatória
// (makeWifiPassword) e mostra na tela.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"
#include "latency_stats.h"
#include "short_test.h"
#include "stuck_input.h"

constexpr const char* kDefaultWifiPassword = "leverless";
constexpr size_t kWifiPasswordMin = 8;   // limites do WPA2-PSK
constexpr size_t kWifiPasswordMax = 63;

// true se os botões segurados no boot pedem o modo configuração (S2
// sozinho), a trava (modo torneio) está desligada e o rádio não foi
// desativado (Config::wifiDisabled, "sem rádio": o OLED mostra SEM RADIO).
bool isWebConfigCombo(uint32_t held, const Config& cfg);

// 8 a 63 caracteres ASCII imprimíveis (WPA2-PSK em texto).
bool isValidWifiPassword(const char* s, size_t len);

bool isDefaultWifiPassword(const char* s);

// Senha aleatória de kRandomPasswordLen letras de um alfabeto sem letras
// ambíguas (sem 0/O, 1/l/I). `rnd` devolve 32 bits aleatórios (esp_random no
// firmware). `out` precisa de kRandomPasswordLen + 1 bytes.
constexpr size_t kRandomPasswordLen = 10;
void makeWifiPassword(char* out, uint32_t (*rnd)());

// ------------------------------------------------- regras da API (HTTP) ----
constexpr const char* kWebIpText = "192.168.4.1";

// Host aceito: "192.168.4.1" ou "192.168.4.1:80", ou o nome do portal
// (`portalHost`, pode ser nullptr) com ou sem ":80"; nome sem diferenciar
// maiúsculas. Barra DNS rebinding (outro nome apontando para o controle).
bool isAllowedHost(const char* host, const char* portalHost);

// Origin dos POST: ausente (nullptr ou "") é aceito (não é navegador, ou o
// cabeçalho X-Leverless já exige CORS); senão tem de ser "http://" + um Host
// aceito. "null" e qualquer outro site são recusados.
bool isAllowedOrigin(const char* origin, const char* portalHost);

// Valor posto no lugar de um cabeçalho (Host ou Origin) que não coube no
// buffer do servidor (A-P3.26): presente, mas nunca aceito. Assim um Origin
// longo demais é recusado (403) em vez de virar "ausente" (falha aberta).
constexpr const char* kWebHeaderTooLong = "\x01longo";

enum class WebVerdict : uint8_t {
  Allow = 0,
  BadHost = 1,          // 421/403: Host de fora
  BadOrigin = 2,        // 403: POST de outro site
  NeedNewPassword = 3,  // 403: troque a senha padrão primeiro
};

// Decide um pedido: método (POST ou não), caminho (sem query), Host, Origin
// e se a senha ainda é a padrão. Com a senha padrão só passam os GET (menos
// /api/config e /api/backup.json) e POST /api/senha.
WebVerdict webCheckRequest(bool isPost, const char* path, const char* host, const char* origin,
                           const char* portalHost, bool defaultPassword);

// Portal cativo: transforma a consulta DNS em `buf` (len bytes) na resposta,
// no mesmo buffer. Consulta do tipo A recebe `ip`; os outros tipos recebem
// resposta sem registro. Devolve o tamanho da resposta, ou 0 para ignorar
// (pacote inválido, que não é consulta, ou que não cabe em `cap`).
size_t dnsAnswer(uint8_t* buf, size_t len, size_t cap, const uint8_t ip[4]);

struct WebStatus {
  uint8_t mode = 0, active = 0;
  bool lock = false;
  uint8_t socd = 0;           // gravado no perfil
  bool bypass = false;        // Bypass ativo de verdade (effectiveSocd)
  uint8_t conformity = 0;     // avisos do perfil ativo (conformity.h)
  bool safeMode = false;      // subiu no modo seguro
  bool readOnly = false;      // config gravada é de firmware mais novo
  bool measuring = false;     // medição contínua de latência ligada
  const char* resetReason = nullptr;  // resetKindName(); nullptr = não informado
  uint32_t physical = 0;  // botões físicos (depois do debounce)
  uint32_t logical = 0;   // depois do remapeamento e da trava
  uint32_t output = 0;    // o que iria para o jogo (depois do SOCD)
  uint32_t uptimeS = 0;
  int16_t tempDeciC = INT16_MIN;  // INT16_MIN = sem leitura
  uint32_t loopsPerSecond = 0, maxGapUs = 0;
  HistSummary loop, latPress, latRelease;  // µs
  uint32_t minFreeHeap = 0;
  uint16_t stackFree[4] = {};  // laço, USB, OLED, Wi-Fi (bytes)
  uint32_t rejected = 0;       // pulsos curtos cortados pela confirmação
  uint8_t stations = 0;
  uint32_t presses[kButtons] = {};
  uint32_t bounces[kButtons] = {};
  // protocolo 4 / formato v4
  const char* profileName = nullptr;  // nome do perfil ativo
  uint8_t targetGame = 0;             // jogo-alvo do perfil ativo (ruleset.h)
  bool lockSwitch = false;            // trava forçada pela chave física
  bool pollingTest = false;           // teste de polling ligado
  bool configRestored = false;        // config veio da cópia A/B
  uint32_t pollsPerSecond = 0, pollIntervalP99Us = 0;  // usb_timing.h
  HistSummary isrToTask;
  uint32_t saveStallUs = 0;       // maior pausa de gravação
  uint32_t gpioDivergences = 0;   // ao reaplicar os GPIOs
  uint32_t stuckMask = 0;         // entrada presa (stuck_input.h)
  StuckReason stuckReason = StuckReason::None;
  ShortTestResult shortTest;
  bool coreDump = false;          // há relatório de travamento
  const char* coreDumpTask = nullptr;
  uint32_t coreDumpPc = 0;
  uint8_t coreDumpAddrCount = 0;
  const uint32_t* coreDumpAddrs = nullptr;  // coreDumpAddrCount valores
  const char* coreDumpElf = nullptr;  // 8 letras hex do firmware que travou (A-P3.15), ou nullptr
  const char* elfSha = nullptr;   // 16 letras hex, ou nullptr
  const char* buildId = nullptr;  // git describe, ou nullptr
  // Gravação e leitura da configuração (A-P2.8, A-P2.7, A-P3.29): os mesmos
  // valores do diagnóstico (feature.h, ID 10 [19], [60..62] e kDiagNoBackup).
  uint8_t lastSave = 0;          // feature::SaveResult
  uint8_t saveCount = 0;         // gravações tentadas desde o boot (dá a volta)
  uint8_t loadStatus = 0;        // LoadStatus do boot
  uint8_t loadBadProfiles = 0;   // bits 0..3
  bool loadBadGlobal = false;
  bool noBackup = false;         // sem partição para a cópia A/B
};

// JSON de /api/estado. Devolve o tamanho escrito, ou 0 se não couber.
// Termina com "gravacao":{"resultado":N,"contador":N},
// "carga_boot":{"estado":N,"perfis_refeitos":N,"global_refeito":B} e
// "sem_copia_ab":B (A-P2.8).
size_t formatStatusJson(char* out, size_t cap, const WebStatus& s);

// JSON de GET /api/backup.json (Content-Disposition: attachment):
//   {"formato":4,"versao":"2.1.0","blob":"04...","config":{...legível...}}
// "blob" é o bloco binário (encodeConfig) em hexadecimal: é o que a página
// manda de volta em POST /api/config para restaurar. "config" é só para
// gente ler. 0 se não couber (kBackupJsonMax basta).
constexpr size_t kBackupJsonMax = 2048;
size_t formatBackupJson(char* out, size_t cap, const Config& c, const char* version);

// (A-P3.12) O "Colar backup" é lido pela página (lerBackup em protocolo.js),
// que manda o bloco binário no POST /api/config: o firmware não tem parser
// de JSON de backup.

// JSON de /api/info: versão, nome da rede e o GPIO de cada botão (índice =
// bit de buttons.h; -1 = sem pino). 0 se não couber.
size_t formatInfoJson(char* out, size_t cap, const char* version, const char* ssid,
                      const int8_t gpioByBit[kButtons]);
