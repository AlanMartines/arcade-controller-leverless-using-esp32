// Alvo libFuzzer: setores da cópia A/B da config lidos da partição spiffs
// (config_backup.h). Nada pode estourar, a escolha tem de ser coerente e o
// que restaurar tem de ser válido e sobreviver à ida e volta.
//
// A-P3.8: entrada estruturada. data[0] >= 0x10 (o "L" do mágico ou o 0xFF de
// setor apagado, como nas sementes antigas): os dois setores vêm crus da
// entrada (metade cada, como antes). data[0] < 0x10: cada setor é MONTADO com
// encodeSlot (versão v1..v5 com o tamanho exato, seq da entrada, carga da
// entrada) e às vezes corrompido num byte; assim o fuzzer passa do CRC e
// exercita restore/decodeConfig e as regras de seq (planWrite depois de CRC
// errado, A-P3.5).
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "config_backup.h"

namespace {

using namespace cfgbackup;

uint8_t gSlot[2][kSlotSize];

size_t sizeFor(uint8_t version) {
  switch (version) {
    case 1: return kConfigSizeV1;
    case 2: return kConfigSizeV2;
    case 3: return kConfigSizeV3;
    default: return kConfigSize;  // 4 e 5 (5 = "mais nova", recusada)
  }
}

struct Reader {
  const uint8_t* d;
  size_t n;
  size_t i = 0;
  uint8_t u8() { return i < n ? d[i++] : 0; }
  uint32_t u32() {
    uint32_t v = 0;
    for (int k = 0; k < 4; ++k) v |= static_cast<uint32_t>(u8()) << (8 * k);
    return v;
  }
};

// Monta um setor; devolve o tamanho lido de volta (0 = apagado).
size_t build(Reader& r, uint8_t* out, bool& corrupted) {
  const uint8_t kind = r.u8();
  corrupted = false;
  if ((kind & 3) == 0) {  // apagado
    memset(out, 0xFF, kSlotSize);
    return kSlotSize;
  }
  const uint8_t version = static_cast<uint8_t>(1 + (kind >> 2) % 5);
  const uint32_t seq = r.u32();
  uint8_t payload[kConfigSize];
  const size_t len = sizeFor(version);
  payload[0] = version;
  for (size_t k = 1; k < len; ++k) payload[k] = r.u8();
  const size_t got = encodeSlot(payload, len, seq, out, kSlotSize);
  if (got != kHeaderSize + len) abort();
  if ((kind & 3) == 2) {  // corrompe um byte (cabeçalho ou carga)
    const size_t at = r.u8() % got;
    out[at] ^= static_cast<uint8_t>(1 + r.u8() % 255);
    corrupted = true;
  }
  return got;
}

void check(const uint8_t* sa, size_t la, const uint8_t* sb, size_t lb) {
  const SlotInfo a = decodeSlot(sa, la);
  const SlotInfo b = decodeSlot(sb, lb);
  if (a.valid && (a.len > kMaxPayload || a.payload != sa + kHeaderSize)) abort();
  if (b.valid && (b.len > kMaxPayload || b.payload != sb + kHeaderSize)) abort();
  if ((a.valid && !a.magic) || (b.valid && !b.magic)) abort();
  const int n = newestSlot(a, b);
  if (n == 0 && !a.valid) abort();
  if (n == 1 && !b.valid) abort();
  if (n < 0 && (a.valid || b.valid)) abort();
  const WritePlan w = planWrite(a, b);
  if (w.slot > 1) abort();
  if (n >= 0 && w.slot == n) abort();  // nunca grava por cima da mais nova
  // O seq novo é sempre depois de todo seq legível (válido ou com CRC errado
  // sem válida nenhuma), com volta: um restaurador nunca prefere o antigo.
  if (n >= 0) {
    const SlotInfo& nw = n == 0 ? a : b;
    if (w.seq != nw.seq + 1) abort();
  } else {
    const bool afterA = static_cast<int32_t>(w.seq - a.seq) > 0;
    const bool afterB = static_cast<int32_t>(w.seq - b.seq) > 0;
    if (a.magic && b.magic) {
      // Com os dois seq a menos de 2^30 um do outro a ordem é inequívoca: o
      // novo vem depois dos dois. Mais longe que isso (só com flash
      // corrompida), basta vir depois de um deles.
      const uint32_t d = a.seq - b.seq;
      const bool near = d < (1u << 30) || d > 0u - (1u << 30);
      if (near ? !(afterA && afterB) : !(afterA || afterB)) abort();
    } else if ((a.magic && !afterA) || (b.magic && !afterB)) {
      abort();
    }
  }
  Config c;
  const int r = restore(a, b, c);
  if (r >= 0) {
    if (r != 0 && r != 1) abort();
    if (r == 0 ? !a.valid : !b.valid) abort();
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
    Config again;
    if (!decodeConfig(back.payload, back.len, again) || !(again == c)) abort();
  }
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  if (size == 0 || size > 2 * kSlotSize) return 0;
  if (data[0] >= 0x10) {
    const size_t half = size / 2;
    check(data, half, data + half, size - half);
    return 0;
  }
  Reader rd{data + 1, size - 1};
  bool ca = false, cb = false;
  const size_t la = build(rd, gSlot[0], ca);
  const size_t lb = build(rd, gSlot[1], cb);
  check(gSlot[0], la, gSlot[1], lb);
  // Setor montado sem corrupção é sempre válido (o apagado tem kSlotSize).
  if (la != kSlotSize && !ca && !decodeSlot(gSlot[0], la).valid) abort();
  if (lb != kSlotSize && !cb && !decodeSlot(gSlot[1], lb).valid) abort();
  return 0;
}
