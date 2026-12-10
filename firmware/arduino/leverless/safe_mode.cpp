#include "safe_mode.h"

namespace {
bool intact(const SafeModeCounter& c) {
  return c.magic == kSafeModeMagic && c.check == static_cast<uint8_t>(~c.crashes);
}
void store(SafeModeCounter& c, uint8_t crashes) {
  c.magic = kSafeModeMagic;
  c.crashes = crashes;
  c.check = static_cast<uint8_t>(~crashes);
}
}  // namespace

bool safeModeDecide(ResetKind kind, SafeModeCounter& c) {
  if (kind == ResetKind::PowerOn || !intact(c)) {
    store(c, 0);
    // Um brownout pode chegar com a RAM do RTC ainda intacta; se não, conta 1.
    if (kind == ResetKind::Brownout) store(c, 1);
    return false;
  }
  switch (kind) {
    case ResetKind::Panic:
    case ResetKind::Watchdog:
    case ResetKind::Brownout:
      store(c, c.crashes < 0xFF ? static_cast<uint8_t>(c.crashes + 1) : c.crashes);
      break;
    default:
      store(c, 0);
      break;
  }
  return c.crashes >= kSafeModeCrashes;
}

void safeModeMarkStable(SafeModeCounter& c) { store(c, 0); }

const char* resetKindName(ResetKind kind) {
  switch (kind) {
    case ResetKind::PowerOn: return "energia";
    case ResetKind::Software: return "software";
    case ResetKind::Panic: return "panico";
    case ResetKind::Watchdog: return "watchdog";
    case ResetKind::Brownout: return "brownout";
    case ResetKind::Other: return "outro";
  }
  return "outro";
}
