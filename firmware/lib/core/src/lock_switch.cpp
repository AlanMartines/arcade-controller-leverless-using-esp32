#include "lock_switch.h"

void LockSwitch::boot(bool closed, Config& cfg) {
  closed_ = rawLast_ = closed;
  if (!closed) return;
  softLock_ = cfg.lockMenu;
  cfg.lockMenu = true;
}

void LockSwitch::apply(bool closed, Config& cfg) {
  if (closed) {
    softLock_ = cfg.lockMenu;
    closed_ = true;
    cfg.lockMenu = true;
  } else {
    closed_ = false;
    cfg.lockMenu = softLock_;  // volta a valer a trava por software
  }
}

LockSwitch::Event LockSwitch::poll(bool rawClosed, uint32_t nowUs, Config& cfg) {
  if (rawClosed != rawLast_) {
    rawLast_ = rawClosed;
    rawSinceUs_ = nowUs;
    return Event::None;
  }
  if (rawClosed == closed_ || nowUs - rawSinceUs_ < kLockSwitchDebounceUs) return Event::None;
  apply(rawClosed, cfg);
  return rawClosed ? Event::Closed : Event::Opened;
}

bool LockSwitch::enforce(Config& cfg) const {
  if (!closed_ || cfg.lockMenu) return false;
  cfg.lockMenu = true;
  return true;
}

Config LockSwitch::forStorage(const Config& cfg) const {
  Config c = cfg;
  if (closed_) c.lockMenu = softLock_;
  return c;
}
