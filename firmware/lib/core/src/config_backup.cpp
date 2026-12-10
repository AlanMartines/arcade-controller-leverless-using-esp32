#include "config_backup.h"

#include <string.h>

namespace cfgbackup {

uint32_t crc32(const uint8_t* data, size_t len, uint32_t crc) {
  crc = ~crc;
  for (size_t i = 0; i < len; ++i) {
    crc ^= data[i];
    for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

namespace {
void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}
uint32_t get32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 |
         static_cast<uint32_t>(p[2]) << 16 | static_cast<uint32_t>(p[3]) << 24;
}
uint32_t slotCrc(const uint8_t* slot, const uint8_t* payload, size_t len) {
  return crc32(payload, len, crc32(slot + 4, 6));
}
}  // namespace

size_t encodeSlot(const uint8_t* payload, size_t len, uint32_t seq, uint8_t* out, size_t cap) {
  if (out == nullptr || (payload == nullptr && len != 0) || len > kMaxPayload ||
      cap < kHeaderSize + len)
    return 0;
  memcpy(out, kMagic, 4);
  put32(out + 4, seq);
  out[8] = static_cast<uint8_t>(len & 0xFF);
  out[9] = static_cast<uint8_t>(len >> 8);
  if (len) memmove(out + kHeaderSize, payload, len);
  put32(out + 10, slotCrc(out, out + kHeaderSize, len));
  return kHeaderSize + len;
}

SlotInfo decodeSlot(const uint8_t* slot, size_t avail) {
  SlotInfo s;
  if (slot == nullptr || avail < kHeaderSize || memcmp(slot, kMagic, 4) != 0) return s;
  s.magic = true;
  s.seq = get32(slot + 4);
  const uint16_t len = static_cast<uint16_t>(slot[8] | (slot[9] << 8));
  if (len > kMaxPayload || kHeaderSize + len > avail) return s;
  if (get32(slot + 10) != slotCrc(slot, slot + kHeaderSize, len)) return s;
  s.valid = true;
  s.len = len;
  s.payload = slot + kHeaderSize;
  return s;
}

int newestSlot(const SlotInfo& a, const SlotInfo& b) {
  if (a.valid && b.valid) return static_cast<int32_t>(b.seq - a.seq) > 0 ? 1 : 0;
  if (a.valid) return 0;
  if (b.valid) return 1;
  return -1;
}

WritePlan planWrite(const SlotInfo& a, const SlotInfo& b) {
  const int n = newestSlot(a, b);
  if (n < 0) {
    // Nenhuma válida: continua depois do maior seq legível (com volta).
    if (a.magic && b.magic) {
      const bool bNewer = static_cast<int32_t>(b.seq - a.seq) > 0;
      return {static_cast<uint8_t>(bNewer ? 0 : 1), (bNewer ? b.seq : a.seq) + 1};
    }
    if (a.magic) return {1, a.seq + 1};
    if (b.magic) return {0, b.seq + 1};
    return {0, 1};
  }
  const SlotInfo& newest = n == 0 ? a : b;
  return {static_cast<uint8_t>(n == 0 ? 1 : 0), newest.seq + 1};
}

bool needsWrite(const SlotInfo& a, const SlotInfo& b, const uint8_t* payload, size_t len) {
  const int n = newestSlot(a, b);
  if (n < 0) return true;
  const SlotInfo& newest = n == 0 ? a : b;
  return newest.len != len || (len && memcmp(newest.payload, payload, len) != 0);
}

int restore(const SlotInfo& a, const SlotInfo& b, Config& out) {
  const int n = newestSlot(a, b);
  if (n < 0) return -1;
  const int idx[2] = {n, 1 - n};
  for (int k = 0; k < 2; ++k) {
    const SlotInfo& s = idx[k] == 0 ? a : b;
    if (!s.valid) continue;
    Config c;
    if (decodeConfig(s.payload, s.len, c)) {
      out = c;
      return idx[k];
    }
  }
  return -1;
}

BootPlan planBoot(LoadStatus status, uint8_t version, bool legacyKeys, bool safeMode) {
  BootPlan p;
  if (safeMode) return p;
  if (legacyKeys) {
    p.migrate = true;
    return p;
  }
  switch (status) {
    case LoadStatus::Empty:
    case LoadStatus::Invalid:
      p.tryRestore = true;
      break;
    case LoadStatus::Ok:
      if (version < kFormatVersion) p.migrate = true;
      else p.syncBackup = true;
      break;
    case LoadStatus::Recovered:
    case LoadStatus::Newer:
      break;
  }
  return p;
}

}  // namespace cfgbackup
