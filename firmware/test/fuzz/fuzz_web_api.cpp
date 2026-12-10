// Alvo libFuzzer: regras puras do modo Wi-Fi (Host, Origin, senha padrão,
// backup colado na página) e a resposta DNS do portal cativo (dnsAnswer é
// pura: só mexe no buffer).
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "web_api.h"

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
  const WebVerdict v = webCheckRequest(post, buf[0], buf[1], buf[2], "leverless.local", def);
  if (v == WebVerdict::Allow && !isAllowedHost(buf[1], "leverless.local")) abort();
  isAllowedOrigin(buf[2], nullptr);
  isValidWifiPassword(buf[0], strlen(buf[0]));

  uint8_t blob[kConfigSize + 8];
  const size_t got = parseBackupBlob(reinterpret_cast<const char*>(data), size, blob, sizeof(blob));
  if (got > sizeof(blob)) abort();

  // DNS: o buffer real do firmware tem 512 bytes.
  uint8_t dns[512];
  const size_t len = size < sizeof(dns) ? size : sizeof(dns);
  if (len) memcpy(dns, data, len);
  const uint8_t ip[4] = {192, 168, 4, 1};
  const size_t m = dnsAnswer(dns, len, sizeof(dns), ip);
  if (m > sizeof(dns)) abort();
  return 0;
}
