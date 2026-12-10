// Alvo libFuzzer: sequência de SET/GET de relatórios de feature do WebHID
// (o que qualquer programa no PC pode mandar). Formato da entrada:
// data[0] = bits de partida (bit 0: trava ligada), depois blocos
// [id][tamanho][bytes...]. A-P3.10: id 0xFE é uma mudança de config vinda de
// FORA do WebHID (menu, hotkey, chave de trava) no meio de uma edição: o byte
// seguinte escolhe o que muda. Invariantes: a configuração entregue é válida;
// com a trava ligada nunca destrava nem troca o modo USB; edição feita sobre
// uma config que mudou por fora nunca é aplicada (Status::Stale); todo GET de
// todos os IDs (0..11 e um a mais) cabe no buffer.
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
  bool externalEver = false;  // já houve mudança de verdade por fora
  while (i + 2 <= size) {
    const uint8_t id = data[i];
    size_t len = data[i + 1];
    i += 2;
    if (id == 0xFE) {  // mudança externa: len é o "o quê"
      Config ext = cur;
      switch (len & 3) {
        case 0: ext.active = static_cast<uint8_t>((ext.active + 1) % kProfiles); break;
        case 1: ext.lockMenu = !ext.lockMenu; break;
        case 2: ext.orientation = static_cast<uint8_t>((ext.orientation + 1) % kOrientations); break;
        default: break;  // publica igual: não pode marcar como desatualizada
      }
      if (!isValid(ext)) abort();
      if (!(ext == cur)) externalEver = true;
      cur = ext;
      ep.publish(cur);
      continue;
    }
    if (len > size - i) len = size - i;
    ep.set(id, data + i, static_cast<uint16_t>(len));
    i += len;
    for (uint8_t g = 0; g <= feature::kIdCoreDump + 1; ++g) {
      const uint16_t n = ep.get(g, out, sizeof(out));
      if (n > sizeof(out)) abort();
    }
    Config next = cur;
    const feature::Command cmd = ep.take(next);
    if (static_cast<uint8_t>(cmd) > static_cast<uint8_t>(feature::kLastCommand)) abort();
    if (static_cast<uint8_t>(ep.status()) > static_cast<uint8_t>(feature::kLastStatus)) abort();
    if (!isValid(next)) abort();
    if (cur.lockMenu) {
      if (feature::commandBlockedByLock(cmd)) abort();
      if (!next.lockMenu || next.mode != cur.mode) abort();
    }
    if (cmd == feature::Command::Apply || cmd == feature::Command::SaveReboot) {
      if (ep.status() == feature::Status::Stale) abort();
      cur = next;
      ep.publish(cur);
    } else if (ep.status() == feature::Status::Stale && !externalEver) {
      abort();  // só fica desatualizada se algo mudou por fora
    }
  }
  return 0;
}
