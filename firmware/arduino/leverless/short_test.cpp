#include "short_test.h"

ShortTestResult interpretShortTest(const uint32_t fell[kShortTestPins], uint32_t tested,
                                   uint32_t baselineLow) {
  ShortTestResult r;
  const uint32_t valid = (1u << kShortTestPins) - 1;
  tested &= valid;
  baselineLow &= valid;
  r.untested = tested & baselineLow;
  const uint32_t drive = tested & ~baselineLow;
  if (fell == nullptr || drive == 0) {
    r.state = ShortTestState::Untestable;
    return r;
  }
  uint32_t pair[kShortTestPins] = {};  // pair[a] bit b: curto a-b com a < b
  for (uint32_t m = drive; m != 0; m &= m - 1) {
    const int i = __builtin_ctz(m);
    const uint32_t f = fell[i] & valid & ~baselineLow & ~(1u << i);
    for (uint32_t n = f; n != 0; n &= n - 1) {
      const int j = __builtin_ctz(n);
      const int a = i < j ? i : j, b = i < j ? j : i;
      pair[a] |= 1u << b;
    }
  }
  for (uint8_t a = 0; a < kShortTestPins; ++a) {
    if (!pair[a]) continue;
    r.pairs = static_cast<uint8_t>(r.pairs + __builtin_popcount(pair[a]));
    r.shorted |= pair[a] | (1u << a);
    if (r.firstA == 0xFF) {
      r.firstA = a;
      r.firstB = static_cast<uint8_t>(__builtin_ctz(pair[a]));
    }
  }
  r.state = r.pairs ? ShortTestState::Shorted : ShortTestState::Ok;
  return r;
}
