#include "input_history.h"

#include <string.h>

#include "buttons.h"

namespace {
constexpr const char* kNames[17] = {
    "U", "D", "L", "R", "B1", "B2", "B3", "B4", "L1",
    "R1", "L2", "R2", "S1", "S2", "L3", "R3", "A1",
};
}  // namespace

uint8_t numpadDirection(uint32_t mask) {
  int h = 0, v = 0;
  if ((mask & btn::LEFT) && !(mask & btn::RIGHT)) h = -1;
  if ((mask & btn::RIGHT) && !(mask & btn::LEFT)) h = 1;
  if ((mask & btn::UP) && !(mask & btn::DOWN)) v = 1;
  if ((mask & btn::DOWN) && !(mask & btn::UP)) v = -1;
  return static_cast<uint8_t>(5 + h + 3 * v);
}

void InputHistory::update(uint32_t mask, uint32_t nowUs) {
  mask &= btn::ALL;
  if (!started_) {
    started_ = true;
    lastUs_ = nowUs;
    sinceUs_ = 0;
    prev_ = 0;  // o que já está segurado no começo conta como aperto
  }
  // Soma volta a volta (A-P2.3): o µs de 32 bits dá a volta a cada ~71,6 min.
  sinceUs_ += nowUs - lastUs_;
  lastUs_ = nowUs;
  const uint8_t dir = numpadDirection(mask);
  const uint32_t pressed = mask & ~prev_ & ~btn::DIRECTIONS;
  const bool dirChanged = dir != numpadDirection(prev_);
  prev_ = mask;
  if (!dirChanged && !pressed) return;

  HistoryEntry& e = entries_[head_];
  e.dir = dir;
  e.buttons = pressed;
  const uint64_t ms = sinceUs_ / 1000u;
  e.dtMs = ms > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(ms);
  sinceUs_ = 0;
  head_ = static_cast<uint8_t>((head_ + 1) % kSize);
  if (count_ < kSize) ++count_;
  ++revision_;
}

void InputHistory::clear() {
  head_ = count_ = 0;
  started_ = false;
  ++revision_;
}

const HistoryEntry& InputHistory::at(uint8_t i) const {
  static const HistoryEntry kEmpty;
  if (i >= count_) return kEmpty;
  return entries_[(head_ + kSize - 1 - i) % kSize];
}

size_t formatHistoryEntry(const HistoryEntry& e, char* out, size_t cap) {
  if (out == nullptr || cap == 0) return 0;
  size_t n = 0;
  auto put = [&](const char* s) {
    const size_t l = strlen(s);
    if (n + l + 1 > cap) return false;
    memcpy(out + n, s, l);
    n += l;
    return true;
  };
  const char d[2] = {static_cast<char>('0' + (e.dir <= 9 ? e.dir : 5)), 0};
  bool ok = put(d);
  for (uint8_t i = 4; ok && i < 17; ++i) {
    if (e.buttons & (1u << i)) ok = put("+") && put(kNames[i]);
  }
  if (!ok) {
    out[0] = 0;
    return 0;
  }
  out[n] = 0;
  return n;
}

size_t formatHistoryLine(const InputHistory& h, char* out, size_t cap, uint32_t gapMs) {
  if (out == nullptr || cap == 0) return 0;
  out[0] = 0;
  // Monta da mais recente para a mais antiga, da direita para a esquerda.
  char tmp[128];
  size_t start = sizeof(tmp) - 1;
  tmp[start] = 0;
  const size_t room = cap - 1 < sizeof(tmp) - 1 ? cap - 1 : sizeof(tmp) - 1;
  bool pendingGap = false;
  for (uint8_t i = 0; i < h.size(); ++i) {
    const HistoryEntry& e = h.at(i);
    const bool skip = e.dir == 5 && e.buttons == 0;
    if (!skip) {
      char tok[64];
      size_t l = formatHistoryEntry(e, tok, sizeof(tok));
      const size_t extra = pendingGap ? 1 : 0;
      const size_t used = sizeof(tmp) - 1 - start;
      if (l == 0 || used + l + extra > room) break;
      if (extra) tmp[--start] = ' ';
      start -= l;
      memcpy(tmp + start, tok, l);
      pendingGap = false;
    }
    if (e.dtMs > gapMs && start < sizeof(tmp) - 1) pendingGap = true;
  }
  const size_t len = sizeof(tmp) - 1 - start;
  memcpy(out, tmp + start, len + 1);
  return len;
}
