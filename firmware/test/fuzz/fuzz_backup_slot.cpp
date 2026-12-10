// Alvo libFuzzer: setores da cópia A/B da config lidos da partição spiffs
// (config_backup.h). Os dois setores vêm da entrada (metade cada). Nada pode
// estourar, a escolha tem de ser coerente e o que restaurar tem de ser
// válido e sobreviver à ida e volta.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "config_backup.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  using namespace cfgbackup;
  if (size > 2 * kSlotSize) return 0;
  const size_t half = size / 2;
  const SlotInfo a = decodeSlot(data, half);
  const SlotInfo b = decodeSlot(data + half, size - half);
  if (a.valid && (a.len > kMaxPayload || a.payload != data + kHeaderSize)) abort();
  const int n = newestSlot(a, b);
  if (n == 0 && !a.valid) abort();
  if (n == 1 && !b.valid) abort();
  if (n < 0 && (a.valid || b.valid)) abort();
  const WritePlan w = planWrite(a, b);
  if (n >= 0 && w.slot == n) abort();  // nunca grava por cima da mais nova
  Config c;
  const int r = restore(a, b, c);
  if (r >= 0) {
    if (!isValid(c)) abort();
    uint8_t blob[kConfigSize];
    encodeConfig(c, blob);
    static uint8_t slot[kSlotSize];
    const size_t len = encodeSlot(blob, sizeof(blob), w.seq, slot, sizeof(slot));
    if (len != kHeaderSize + kConfigSize) abort();
    const SlotInfo back = decodeSlot(slot, len);
    if (!back.valid || back.seq != w.seq || back.len != kConfigSize ||
        memcmp(back.payload, blob, kConfigSize) != 0)
      abort();
  }
  return 0;
}
