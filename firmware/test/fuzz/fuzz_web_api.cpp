// Alvo libFuzzer: regras puras do modo Wi-Fi (Host, Origin, senha padrão) e a
// resposta DNS do portal cativo (dnsAnswer é pura: só mexe no buffer).
//
// A-P2.12: Host e Origin conferidos contra um oráculo independente (a lista
// fechada do que pode passar), não só contra a própria função. O backup em
// JSON colado na página é lido pelo JavaScript da página (A-P3.12: o
// parseBackupBlob do firmware saiu), então não há mais o que testar aqui.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "web_api.h"

namespace {

constexpr const char* kPortal = "leverless.local";

// Oráculo: os únicos Host aceitos (o nome sem diferenciar maiúsculas).
bool oracleHost(const char* s, size_t len) {
  static const char* const kOk[] = {"192.168.4.1", "192.168.4.1:80", "leverless.local",
                                    "leverless.local:80"};
  char low[256];
  if (len >= sizeof(low)) return false;
  for (size_t i = 0; i < len; ++i) {
    const char c = s[i];
    low[i] = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
  }
  low[len] = 0;
  for (const char* ok : kOk)
    if (strcmp(low, ok) == 0) return true;
  return false;
}

bool oracleOrigin(const char* s) {
  if (s[0] == 0) return true;
  if (strncmp(s, "http://", 7) != 0) return false;  // esquema exato
  const char* h = s + 7;
  size_t len = strlen(h);
  if (len > 0 && h[len - 1] == '/') --len;
  return oracleHost(h, len);
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  // Textos: a entrada cortada em 3 pedaços terminados em zero.
  char buf[3][256] = {};
  size_t k = 0, n = 0;
  for (size_t i = 0; i < size && k < 3; ++i) {
    if (data[i] == 0 || n == sizeof(buf[0]) - 1) {
      ++k;
      n = 0;
      continue;
    }
    buf[k][n++] = static_cast<char>(data[i]);
  }
  const bool post = size > 0 && (data[0] & 1);
  const bool def = size > 0 && (data[0] & 2);
  if (isAllowedHost(buf[1], kPortal) != oracleHost(buf[1], strlen(buf[1]))) abort();
  if (isAllowedOrigin(buf[2], kPortal) != oracleOrigin(buf[2])) abort();
  const WebVerdict v = webCheckRequest(post, buf[0], buf[1], buf[2], kPortal, def);
  if (v == WebVerdict::Allow) {
    if (!oracleHost(buf[1], strlen(buf[1]))) abort();
    if (post && !oracleOrigin(buf[2])) abort();
    // Com a senha de fábrica, só a troca de senha passa num POST.
    if (def && post && strcmp(buf[0], "/api/senha") != 0) abort();
  }
  // Sem nome de portal, só o IP passa.
  if (isAllowedHost(buf[1], nullptr) && strncmp(buf[1], "192.168.4.1", 11) != 0) abort();
  const size_t plen = strlen(buf[0]);
  if (isValidWifiPassword(buf[0], plen) &&
      (plen < kWifiPasswordMin || plen > kWifiPasswordMax))
    abort();

  // DNS: o buffer real do firmware tem 512 bytes.
  uint8_t dns[512];
  const size_t len = size < sizeof(dns) ? size : sizeof(dns);
  if (len) memcpy(dns, data, len);
  const uint8_t ip[4] = {192, 168, 4, 1};
  const size_t m = dnsAnswer(dns, len, sizeof(dns), ip);
  if (m > sizeof(dns)) abort();
  return 0;
}
