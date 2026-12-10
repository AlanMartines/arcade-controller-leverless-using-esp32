// Alvo libFuzzer: as máquinas de estado puras da rodada 2, alimentadas por
// uma sequência de eventos tirada da entrada — medição USB por sequência
// (usb_timing.h), combos de boot (boot_gate.h), entrada presa
// (stuck_input.h), alternar (toggle.h), registro do treino (input_log.h),
// autoteste de curtos (short_test.h), relatórios dos minis retrô e do LED
// do XInput (consoles.h) e as piscadas (status_blink.h). Invariantes simples;
// o principal é não estourar nada (ASan/UBSan).
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "boot_gate.h"
#include "buttons.h"
#include "consoles.h"
#include "input_log.h"
#include "short_test.h"
#include "status_blink.h"
#include "stuck_input.h"
#include "toggle.h"
#include "usb_timing.h"

namespace {
struct Reader {
  const uint8_t* d;
  size_t n, i = 0;
  bool more() const { return i < n; }
  uint8_t u8() { return i < n ? d[i++] : 0; }
  uint32_t u32() {
    uint32_t v = 0;
    for (int k = 0; k < 4; ++k) v |= static_cast<uint32_t>(u8()) << (8 * k);
    return v;
  }
};
}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  Reader r{data, size};
  UsbTiming t;
  t.reset();
  BootComboGate gate;
  gate.begin(r.u32() & btn::ALL, r.u8() & 1, 0);
  StuckInputDetector stuck;
  stuck.begin(r.u32(), r.u32(), 0);
  ToggleFilter toggle;
  InputLog log;
  uint32_t now = 0, nowMs = 0;
  uint32_t fell[kShortTestPins] = {};
  while (r.more()) {
    const uint8_t op = r.u8();
    now += r.u8() * 37u;
    nowMs += r.u8();
    switch (op % 8) {
      case 0: t.onArmed(now - (r.u8() * 3u), r.u8() & 1, r.u8() & 1); break;
      case 1:
        if (r.u8() & 1) t.onHookSetup();
        else (void)t.onHookXfer(now);
        break;
      case 2: t.onComplete(now, r.u8() & 1); break;
      case 3: {
        const BootGateResult g = gate.update(r.u32() & btn::ALL, now);
        if (g == BootGateResult::Apply && gate.combo() == 0) abort();
        break;
      }
      case 4: {
        const uint32_t held = r.u32();
        stuck.update(held, nowMs);
        if (stuck.mask() & ~btn::ALL) abort();
        if ((stuck.mask() != 0) != (stuck.reason() != StuckReason::None)) abort();
        break;
      }
      case 5: {
        const uint32_t mask = r.u32();
        const uint32_t in = r.u32();
        const uint32_t out = toggle.apply(in, mask);
        if ((out & ~mask) != (in & ~mask)) abort();
        log.update(out, now);
        break;
      }
      case 6: {
        fell[r.u8() % kShortTestPins] = r.u32();
        const ShortTestResult s = interpretShortTest(fell, r.u32(), r.u32());
        if (s.pairs && (s.firstA >= kShortTestPins || s.firstB >= kShortTestPins || s.firstA >= s.firstB))
          abort();
        break;
      }
      case 7: {
        uint8_t out[kRetroReportMax];
        const uint8_t mode = r.u8() % 12;
        const uint8_t n = buildRetroReport(mode, r.u32(), out);
        if (n != retroReportSize(mode) || n > kRetroReportMax) abort();
        uint8_t led[3] = {r.u8(), r.u8(), r.u8()};
        if (xinputPlayerFromLed(led, r.u8() % 4) > 4) abort();
        const BlinkPlan p = statusPlan(static_cast<SocdMode>(r.u8() % 5), r.u8());
        if (colorAt(p, planDurationMs(p) + r.u8()) != BlinkColor::Off) abort();
        break;
      }
    }
  }
  if (t.press().count() + t.release().count() + t.lost() > t.armSeq()) abort();
  if (log.size() > InputLog::kSize) abort();
  feature::History h;
  log.fill(h);
  uint8_t buf[feature::kHistorySize];
  feature::encodeHistory(h, buf);
  return 0;
}
