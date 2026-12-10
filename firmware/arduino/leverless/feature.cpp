#include "feature.h"

#include <string.h>

#include "conformity.h"
#include "version.h"

namespace feature {

namespace {

void put16(uint8_t* p, uint32_t v) {
  if (v > 0xFFFF) v = 0xFFFF;
  p[0] = static_cast<uint8_t>(v & 0xFF);
  p[1] = static_cast<uint8_t>(v >> 8);
}

void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}

void put24(uint8_t* p, uint32_t v) {
  if (v > 0xFFFFFF) v = 0xFFFFFF;
  for (int i = 0; i < 3; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}

void putHist(uint8_t* p, const HistSummary& h) {
  put16(p, h.p50);
  put16(p + 2, h.p99);
  put16(p + 4, h.max);
  put32(p + 6, h.count);
}

}  // namespace

uint8_t reportSize(uint8_t id) {
  if (id == kIdInfo) return kInfoSize;
  if (id >= kIdProfile0 && id < kIdProfile0 + kProfiles) return kProfileSize;
  if (id == kIdCommand) return kCommandSize;
  if (id == kIdStats) return kStatsSize;
  if (id == kIdHistory) return kHistorySize;
  if (id == kIdDiag) return kDiagSize;
  if (id == kIdCoreDump) return kCoreDumpSize;
  return 0;
}

size_t encodeInfo(const Config& c, uint8_t flags, Status st, uint8_t* out) {
  out[0] = kProtocol;
  out[1] = FW_VERSION_MAJOR;
  out[2] = FW_VERSION_MINOR;
  out[3] = FW_VERSION_PATCH;
  out[4] = static_cast<uint8_t>(c.mode);
  out[5] = c.lockMenu ? 1 : 0;
  out[6] = c.active;
  out[7] = kProfiles;
  out[8] = c.orientation;
  put16(out + 9, c.debounceUs);
  out[11] = c.debounceConfirm ? 1 : 0;
  out[12] = static_cast<uint8_t>(c.hidLayout);
  out[13] = c.oledContrast;
  out[14] = c.oledSleepMin;
  out[15] = static_cast<uint8_t>(c.oledLayout);
  out[16] = static_cast<uint8_t>(c.xinputSubtype);
  out[17] = flags;
  out[18] = static_cast<uint8_t>(st);
  out[19] = static_cast<uint8_t>((c.wifiDisabled ? kOptWifiDisabled : 0) |
                                 (c.xinputFull ? kOptXInputFull : 0));
  for (uint8_t i = 0; i < kProfiles; ++i) out[20 + i] = conformityFlags(c.profiles[i]);
  memcpy(out + 24, c.usbName, kUsbNameSize);
  return kInfoSize;
}

Status decodeInfo(const uint8_t* in, size_t len, const Config& base, Config& next) {
  if (in == nullptr || len < kInfoSize) return Status::Invalid;
  if (in[0] != kProtocol) return Status::BadMagic;
  if (in[5] > 1 || in[11] > 1 || (in[19] & ~kOptAll)) return Status::Invalid;
  Config c = base;
  c.mode = static_cast<InputMode>(in[4]);
  c.lockMenu = in[5] == 1;
  c.active = in[6];
  c.orientation = in[8];
  c.debounceUs = static_cast<uint16_t>(in[9] | (in[10] << 8));
  c.debounceConfirm = in[11] == 1;
  c.hidLayout = static_cast<HidLayout>(in[12]);
  c.oledContrast = in[13];
  c.oledSleepMin = in[14];
  c.oledLayout = static_cast<OledLayout>(in[15]);
  c.xinputSubtype = static_cast<XInputSubtype>(in[16]);
  c.wifiDisabled = (in[19] & kOptWifiDisabled) != 0;
  c.xinputFull = (in[19] & kOptXInputFull) != 0;
  memcpy(c.usbName, in + 24, kUsbNameSize);
  if (!isValid(c)) return Status::Invalid;
  next = c;
  return Status::Accepted;
}

size_t encodeCommand(Command cmd, uint8_t* out) {
  out[0] = kMagic0;
  out[1] = kMagic1;
  out[2] = kProtocol;
  out[3] = static_cast<uint8_t>(cmd);
  return kCommandSize;
}

size_t encodeCommandReply(Status st, uint8_t* out) {
  out[0] = kMagic0;
  out[1] = kMagic1;
  out[2] = kProtocol;
  out[3] = static_cast<uint8_t>(st);
  return kCommandSize;
}

Status parseCommand(const uint8_t* in, size_t len, Command& cmd) {
  cmd = Command::None;
  if (in == nullptr || len < kCommandSize || in[0] != kMagic0 || in[1] != kMagic1 ||
      in[2] != kProtocol)
    return Status::BadMagic;
  if (in[3] == 0 || in[3] > static_cast<uint8_t>(kLastCommand)) return Status::BadCommand;
  cmd = static_cast<Command>(in[3]);
  return Status::Accepted;
}

bool commandBlockedByLock(Command cmd) {
  return cmd == Command::SaveReboot || cmd == Command::Factory || cmd == Command::Bootloader ||
         cmd == Command::PollingTestOn || cmd == Command::ShortTest || cmd == Command::ClearCrash;
}

bool commandNeedsConfirm(Command cmd) {
  return cmd == Command::Factory || cmd == Command::Bootloader;
}

size_t encodeStats(const Stats& s, uint8_t* out) {
  for (uint8_t i = 0; i < kStatsSize; ++i) out[i] = 0;
  out[0] = kProtocol;
  out[1] = s.flags;
  put32(out + 2, s.loopsPerSecond);
  putHist(out + 6, s.loop);
  putHist(out + 16, s.press);
  putHist(out + 26, s.release);
  put32(out + 36, s.minFreeHeap);
  uint8_t* stack = out + 40;
  for (uint8_t i = 0; i < 4; ++i, stack += 2) put16(stack, s.stackFree[i]);
  put32(out + 48, s.uptimeS);
  put16(out + 52, s.rejected);
  put16(out + 54, s.pollsPerSecond);
  put16(out + 56, s.pollIntervalP99Us);
  put16(out + 58, s.isrToTaskP50Us);
  put16(out + 60, s.isrToTaskP99Us);
  return kStatsSize;
}

size_t encodeHistory(const History& h, uint8_t* out) {
  for (uint8_t i = 0; i < kHistorySize; ++i) out[i] = 0;
  out[0] = static_cast<uint8_t>(h.revision & 0xFF);
  out[1] = static_cast<uint8_t>(h.revision >> 8);
  const uint8_t n = h.count > kHistoryEntries ? kHistoryEntries : h.count;
  out[2] = n;
  uint8_t* e = out + 3;
  for (uint8_t i = 0; i < n; ++i, e += 6) {
    put24(e, h.mask[i]);
    put24(e + 3, h.dtUs[i]);
  }
  return kHistorySize;
}

size_t encodeDiag(const Diag& d, uint8_t* out) {
  for (uint8_t i = 0; i < kDiagSize; ++i) out[i] = 0;
  out[0] = kProtocol;
  out[1] = d.flags;
  put32(out + 2, d.stuckMask);
  out[6] = static_cast<uint8_t>(d.stuckReason);
  out[7] = static_cast<uint8_t>(d.shortTest.state);
  put32(out + 8, d.shortTest.shorted);
  put32(out + 12, d.shortTest.untested);
  out[16] = d.shortTest.pairs;
  out[17] = d.shortTest.firstA;
  out[18] = d.shortTest.firstB;
  out[19] = static_cast<uint8_t>(d.lastSave);
  put32(out + 20, d.saveStallUs);
  put32(out + 24, d.gpioDivergences);
  memcpy(out + 28, d.elfSha, kElfShaSize);
  for (uint8_t i = 0; i < kBuildIdSize && d.buildId[i] != 0; ++i) out[36 + i] = static_cast<uint8_t>(d.buildId[i]);
  out[60] = d.saveCount;
  out[61] = d.loadStatus;
  out[62] = static_cast<uint8_t>((d.loadBadProfiles & 0x0F) | (d.loadBadGlobal ? 0x10 : 0));
  return kDiagSize;
}

size_t encodeCoreDump(const CoreDump& c, uint8_t* out) {
  for (uint8_t i = 0; i < kCoreDumpSize; ++i) out[i] = 0;
  if (!c.present) return kCoreDumpSize;
  out[0] = 1;
  const uint8_t n = c.addrCount > kCoreDumpAddrs ? kCoreDumpAddrs : c.addrCount;
  out[1] = n;
  for (uint8_t i = 0; i < kCoreDumpTaskSize && c.task[i] != 0; ++i) out[2 + i] = static_cast<uint8_t>(c.task[i]);
  put32(out + 18, c.pc);
  uint8_t* a = out + 22;
  for (uint8_t i = 0; i < n; ++i, a += 4) put32(a, c.addrs[i]);
  // A-P3.15: firmware que travou (o .elf para decodificar o backtrace).
  for (uint8_t i = 0; i < kCoreDumpElfSize; ++i) out[54 + i] = c.elf[i];
  return kCoreDumpSize;
}

uint16_t Endpoint::get(uint8_t id, uint8_t* buf, uint16_t len) const {
  if (buf == nullptr) return 0;
  // Sempre a configuração em uso (publicada pelo laço), nunca a em edição:
  // uma gravação interrompida (SET recusado, aba fechada) não pode aparecer
  // na página como se estivesse gravada.
  const Config& c = shared_;
  if (id == kIdInfo && len >= kInfoSize) {
    uint8_t flags = flags_;
    if (bypassActive(c)) flags |= kFlagBypass;
    return static_cast<uint16_t>(encodeInfo(c, flags, status_, buf));
  }
  if (id >= kIdProfile0 && id < kIdProfile0 + kProfiles && len >= kProfileSize) {
    encodeProfile(c.profiles[id - kIdProfile0], buf);
    return kProfileSize;
  }
  if (id == kIdCommand && len >= kCommandSize)
    return static_cast<uint16_t>(encodeCommandReply(status_, buf));
  if (id == kIdStats && len >= kStatsSize) return static_cast<uint16_t>(encodeStats(stats_, buf));
  if (id == kIdHistory && len >= kHistorySize)
    return static_cast<uint16_t>(encodeHistory(history_, buf));
  if (id == kIdDiag && len >= kDiagSize) return static_cast<uint16_t>(encodeDiag(diag_, buf));
  if (id == kIdCoreDump && len >= kCoreDumpSize)
    return static_cast<uint16_t>(encodeCoreDump(coreDump_, buf));
  if (id == kIdPs3 && len >= kPs3Size) {
    memcpy(buf, kPs3Magic, kPs3Size);
    return kPs3Size;
  }
  return 0;
}

void Endpoint::publish(const Config& c) {
  // A edição em curso partiu de uma configuração que já não vale.
  if (staging_ && !(c == shared_)) stale_ = true;
  shared_ = c;
}

void Endpoint::set(uint8_t id, const uint8_t* buf, uint16_t len) {
  if (buf == nullptr) return;
  if (id == kIdCommand) {
    Command cmd;
    const Status st = parseCommand(buf, len, cmd);
    if (st != Status::Accepted) {
      status_ = st;
      return;
    }
    if (shared_.lockMenu && commandBlockedByLock(cmd)) {
      status_ = Status::Locked;
      return;
    }
    pending_ = cmd;
    status_ = Status::Accepted;
    return;
  }
  const Config base = staging_ ? staged_ : shared_;
  Config next = base;
  Status st = Status::Invalid;
  if (id == kIdInfo) {
    st = decodeInfo(buf, len, base, next);
  } else if (id >= kIdProfile0 && id < kIdProfile0 + kProfiles) {
    // Só o perfil do protocolo 4 (38 bytes): os de 19 e 20 são de página velha.
    // isValid(next): o perfil ativo não pode ficar desativado.
    if (len >= kProfileSize && decodeProfile(buf, kProfileSize, next.profiles[id - kIdProfile0]) &&
        isValid(next))
      st = Status::Accepted;
  } else {
    return;  // estatísticas e IDs desconhecidos: só leitura
  }
  if (st == Status::Accepted && !configChangeAllowed(shared_, next)) st = Status::Locked;
  status_ = st;
  if (st != Status::Accepted) return;
  staged_ = next;
  staging_ = true;
}

Command Endpoint::take(Config& out) {
  const Command cmd = pending_;
  pending_ = Command::None;
  if (shared_.lockMenu && commandBlockedByLock(cmd)) {  // a trava ligou no meio
    status_ = Status::Locked;
    return Command::None;
  }
  switch (cmd) {
    case Command::Apply:
    case Command::SaveReboot: {
      const Config next = staging_ ? staged_ : shared_;
      const bool stale = stale_;
      staging_ = stale_ = false;
      if (!configChangeAllowed(shared_, next)) {
        status_ = Status::Locked;
        return Command::None;
      }
      if (stale) {  // o controle mudou no meio da edição (A-P3.11)
        status_ = Status::Stale;
        return Command::None;
      }
      out = next;
      break;
    }
    case Command::Factory:
      staging_ = stale_ = false;
      out = Config{};
      break;
    default:
      break;
  }
  return cmd;
}

}  // namespace feature
