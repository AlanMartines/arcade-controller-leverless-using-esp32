// Alvo libFuzzer: blobs de configuração vindos da NVS ou do POST /api/config.
// O que decodificar tem de ser válido e sobreviver à ida e volta.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "config.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  Config c;
  if (decodeConfig(data, size, c)) {
    if (!isValid(c)) abort();
    uint8_t b[kConfigSize];
    encodeConfig(c, b);
    Config d;
    if (!decodeConfig(b, sizeof(b), d) || !(c == d)) abort();
  }
  Config l;
  const LoadResult r = loadConfig(data, size, l);
  if (!isValid(l)) abort();
  if (r.status == LoadStatus::Newer && configNeedsWrite(data, size, l)) abort();
  Profile p;
  if (decodeProfile(data, size, p) && !isValid(p)) abort();
  return 0;
}
