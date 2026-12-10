// Alvo libFuzzer: sequência de SET/GET de relatórios de feature do WebHID
// (o que qualquer programa no PC pode mandar). Formato da entrada: blocos
// [id][tamanho][bytes...]. Invariantes: a configuração entregue é válida e
// nunca destrava nem troca o modo USB com a trava ligada.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "feature.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  feature::Endpoint ep;
  Config cur;
  cur.lockMenu = size > 0 && (data[0] & 1);
  ep.publish(cur);
  size_t i = 1;
  uint8_t out[64];
  while (i + 2 <= size) {
    const uint8_t id = data[i];
    size_t len = data[i + 1];
    i += 2;
    if (len > size - i) len = size - i;
    ep.set(id, data + i, static_cast<uint16_t>(len));
    i += len;
    for (uint8_t g = 0; g < 10; ++g) {
      const uint16_t n = ep.get(g, out, sizeof(out));
      if (n > sizeof(out)) abort();
    }
    Config next = cur;
    const feature::Command cmd = ep.take(next);
    if (!isValid(next)) abort();
    if (cur.lockMenu) {
      if (feature::commandBlockedByLock(cmd)) abort();
      if (!next.lockMenu || next.mode != cur.mode) abort();
    }
    if (cmd == feature::Command::Apply || cmd == feature::Command::SaveReboot) {
      cur = next;
      ep.publish(cur);
    }
  }
  return 0;
}
