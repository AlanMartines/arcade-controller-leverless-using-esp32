#include "menu.h"

#include <stdio.h>
#include <string.h>

#include "buttons.h"

namespace {

enum Item : uint8_t {
  kProfile,
  kSocd,
  kDpad,
  kRotation,
  kLock,
  kUsb,
  kRemap,
  kTelemetry,
  kWifi,
  kFactory,
  kExit,
  kItems,
};

constexpr const char* kLabels[kItems] = {
    "PERFIL", "SOCD", "DIRECOES", "GIRO", "TRAVA", "MODO USB",
    "REMAPEAR", "TELEMETRIA", "MODO WIFI", "FABRICA", "SAIR",
};

constexpr const char* kButtonNames[kButtons] = {
    "UP", "DOWN", "LEFT", "RIGHT", "B1", "B2", "B3", "B4", "L1",
    "R1", "L2", "R2", "S1", "S2", "L3", "R3", "A1",
};

constexpr const char* kRotationNames[kRotations] = {"0", "90", "180", "270"};

constexpr uint8_t kItemRows = kMenuLines - 1;  // a 1ª linha é o título

bool hasValue(uint8_t item) { return item <= kUsb; }

// Avança `v` em `d` (+1/-1) dentro de 0..n-1, dando a volta.
uint8_t step(uint8_t v, int d, uint8_t n) {
  return static_cast<uint8_t>((v + n + d) % n);
}

// Evento desta varredura, um por vez, nesta ordem de prioridade.
uint32_t firstEvent(uint32_t ev) {
  constexpr uint32_t kOrder[] = {btn::UP, btn::DOWN, btn::LEFT, btn::RIGHT, btn::B1, btn::B2};
  for (uint32_t b : kOrder)
    if (ev & b) return b;
  return ev & (~ev + 1);  // outro botão: o de bit mais baixo
}

void setLine(MenuView& v, uint8_t row, const char* s) {
  snprintf(v.line[row], sizeof(v.line[row]), "%s", s);
}

// Primeira linha da janela de `rows` itens que mostra `cursor` no meio.
uint8_t windowStart(uint8_t cursor, uint8_t total, uint8_t rows) {
  if (total <= rows) return 0;
  int first = cursor - rows / 2;
  if (first < 0) first = 0;
  if (first > total - rows) first = total - rows;
  return static_cast<uint8_t>(first);
}

const char* valueText(uint8_t item, const Config& cfg, char* buf, size_t len) {
  switch (item) {
    case kProfile:
      snprintf(buf, len, "P%u", cfg.active + 1u);
      return buf;
    case kSocd: return socdName(cfg.profile().socd);
    case kDpad: return dpadName(cfg.profile().dpad);
    case kRotation: return kRotationNames[cfg.rotation % kRotations];
    case kLock: return cfg.lockMenu ? "SIM" : "NAO";
    case kUsb: return modeName(cfg.mode);
    default: return "";
  }
}

void changeValue(uint8_t item, int d, Config& cfg) {
  Profile& p = cfg.profile();
  switch (item) {
    case kProfile:
      cfg.active = step(cfg.active, d, kProfiles);
      break;
    case kSocd:
      p.socd = static_cast<SocdMode>(
          step(static_cast<uint8_t>(p.socd), d, static_cast<uint8_t>(kLastSocdMode) + 1));
      break;
    case kDpad:
      p.dpad = static_cast<DpadMode>(
          step(static_cast<uint8_t>(p.dpad), d, static_cast<uint8_t>(DpadMode::RightStick) + 1));
      break;
    case kRotation:
      cfg.rotation = step(cfg.rotation, d, kRotations);
      break;
    case kLock:
      cfg.lockMenu = !cfg.lockMenu;
      break;
    case kUsb:
      cfg.mode = static_cast<InputMode>(
          step(static_cast<uint8_t>(cfg.mode), d, static_cast<uint8_t>(kLastInputMode) + 1));
      break;
    default:
      break;
  }
}

// Destino do remapeamento: os 17 botões e, depois, "desligado".
uint8_t stepTarget(uint8_t t, int d) {
  const uint8_t idx = t == kNoButton ? kButtons : t;
  const uint8_t next = step(idx, d, kButtons + 1);
  return next == kButtons ? kNoButton : next;
}

}  // namespace

const char* socdName(SocdMode m) {
  switch (m) {
    case SocdMode::UpPriority: return "CIMA";
    case SocdMode::Neutral: return "NEUTRO";
    case SocdMode::LastWin: return "ULTIMA";
    case SocdMode::FirstWin: return "PRIMEIRA";
    case SocdMode::Bypass: return "BYPASS";
  }
  return "?";
}

const char* modeName(InputMode m) {
  switch (m) {
    case InputMode::Hid: return "HID";
    case InputMode::XInput: return "XINPUT";
    case InputMode::Switch: return "SWITCH";
  }
  return "?";
}

const char* dpadName(DpadMode m) {
  switch (m) {
    case DpadMode::Dpad: return "DPAD";
    case DpadMode::LeftStick: return "ANALOG E";
    case DpadMode::RightStick: return "ANALOG D";
  }
  return "?";
}

const char* buttonName(uint8_t bit) { return bit < kButtons ? kButtonNames[bit] : "--"; }

uint32_t Menu::process(uint32_t held, uint32_t nowUs, Config& cfg, MenuCommand& cmd) {
  cmd = MenuCommand::None;
  if (!open_) {
    if (held == (btn::S1 | btn::S2) && !cfg.lockMenu) {
      if (!holding_) {
        holding_ = true;
        holdStartUs_ = nowUs;
      } else if (nowUs - holdStartUs_ >= kMenuHoldUs) {
        openMenu(held, nowUs, cfg);
        return 0;
      }
    } else {
      holding_ = false;
    }
    suppressed_ &= held;  // botão solto volta a valer
    return held & ~suppressed_;
  }

  ignore_ &= held;
  const uint32_t live = held & ~ignore_;
  const uint32_t pressed = live & ~prev_;
  prev_ = live;
  uint32_t ev = pressed;
  const uint32_t dir = live & btn::DIRECTIONS;
  if (pressed & btn::DIRECTIONS) {
    repeatStartUs_ = lastRepeatUs_ = nowUs;
  } else if (dir && (dir & (dir - 1)) == 0 && nowUs - repeatStartUs_ >= kMenuRepeatDelayUs &&
             nowUs - lastRepeatUs_ >= kMenuRepeatUs) {
    ev |= dir;  // direção segurada repete
    lastRepeatUs_ = nowUs;
  }

  if (!ev) {
    if (nowUs - lastInputUs_ >= kMenuIdleUs) close(held, MenuCommand::Closed, cmd);
    return 0;
  }
  lastInputUs_ = nowUs;
  ++revision_;
  ev = firstEvent(ev);

  switch (screen_) {
    case Screen::Main:
      handleMain(ev, cfg, held, cmd);
      break;
    case Screen::Remap:
      handleRemap(ev, cfg);
      break;
    case Screen::Telemetry:
      if (ev == btn::B1) cmd = MenuCommand::ResetTelemetry;
      if (ev == btn::B2) screen_ = Screen::Main;
      break;
    case Screen::ConfirmWeb:
    case Screen::ConfirmFactory:
      if (ev == btn::B1)
        close(held, screen_ == Screen::ConfirmWeb ? MenuCommand::WebMode : MenuCommand::Factory, cmd);
      if (ev == btn::B2) screen_ = Screen::Main;
      break;
  }
  return 0;
}

void Menu::openMenu(uint32_t held, uint32_t nowUs, const Config& cfg) {
  open_ = true;
  holding_ = false;
  ignore_ = held;  // S1+S2 que abriram o menu não contam até soltar
  prev_ = 0;
  screen_ = Screen::Main;
  cursor_ = 0;
  openMode_ = cfg.mode;
  lastInputUs_ = nowUs;
  ++revision_;
}

void Menu::close(uint32_t held, MenuCommand reason, MenuCommand& cmd) {
  open_ = false;
  holding_ = false;
  suppressed_ = held;  // nada do que está segurado vaza para o jogo
  screen_ = Screen::Main;
  cmd = reason;
  ++revision_;
}

void Menu::handleMain(uint32_t ev, Config& cfg, uint32_t held, MenuCommand& cmd) {
  if (ev == btn::UP) {
    cursor_ = step(cursor_, -1, kItems);
  } else if (ev == btn::DOWN) {
    cursor_ = step(cursor_, +1, kItems);
  } else if ((ev == btn::LEFT || ev == btn::RIGHT) && hasValue(cursor_)) {
    changeValue(cursor_, ev == btn::LEFT ? -1 : +1, cfg);
  } else if (ev == btn::B1) {
    switch (cursor_) {
      case kRemap:
        screen_ = Screen::Remap;
        remapCursor_ = 0;
        break;
      case kTelemetry:
        screen_ = Screen::Telemetry;
        break;
      case kWifi:
        screen_ = Screen::ConfirmWeb;
        break;
      case kFactory:
        screen_ = Screen::ConfirmFactory;
        break;
      case kExit:
        close(held, MenuCommand::Closed, cmd);
        break;
      default:
        changeValue(cursor_, +1, cfg);
        break;
    }
  } else if (ev == btn::B2) {
    close(held, MenuCommand::Closed, cmd);
  }
}

void Menu::handleRemap(uint32_t ev, Config& cfg) {
  uint8_t& target = cfg.profile().remap[remapCursor_];
  if (ev == btn::UP) {
    remapCursor_ = step(remapCursor_, -1, kButtons);
  } else if (ev == btn::DOWN) {
    remapCursor_ = step(remapCursor_, +1, kButtons);
  } else if (ev == btn::LEFT || ev == btn::RIGHT) {
    target = stepTarget(target, ev == btn::LEFT ? -1 : +1);
  } else if (ev == btn::B1) {
    target = remapCursor_;  // volta ao próprio botão
  } else if (ev == btn::B2) {
    screen_ = Screen::Main;
  } else {
    // Qualquer outro botão leva o cursor até ele.
    const int bit = __builtin_ctz(ev);
    if (bit < kButtons) remapCursor_ = static_cast<uint8_t>(bit);
  }
}

void Menu::render(const Config& cfg, const MenuInfo& info, MenuView& v) const {
  memset(&v, 0, sizeof(v));
  v.highlight = -1;
  char buf[kMenuCols + 1];
  char val[12];

  switch (screen_) {
    case Screen::Main: {
      setLine(v, 0, cfg.mode != openMode_ ? "MENU REINICIA AO SAIR" : "MENU");
      const uint8_t first = windowStart(cursor_, kItems, kItemRows);
      for (uint8_t r = 0; r < kItemRows; ++r) {
        const uint8_t item = first + r;
        if (hasValue(item))
          snprintf(buf, sizeof(buf), "%-10s%11s", kLabels[item], valueText(item, cfg, val, sizeof(val)));
        else if (item == kExit)
          snprintf(buf, sizeof(buf), "%s", kLabels[item]);
        else
          snprintf(buf, sizeof(buf), "%-20s>", kLabels[item]);
        setLine(v, r + 1, buf);
        if (item == cursor_) v.highlight = static_cast<int8_t>(r + 1);
      }
      break;
    }
    case Screen::Remap: {
      snprintf(buf, sizeof(buf), "REMAP P%u  B1=PADRAO", cfg.active + 1u);
      setLine(v, 0, buf);
      const uint8_t first = windowStart(remapCursor_, kButtons, kItemRows);
      for (uint8_t r = 0; r < kItemRows; ++r) {
        const uint8_t b = first + r;
        snprintf(buf, sizeof(buf), "%-6s -> %s", buttonName(b), buttonName(cfg.profile().remap[b]));
        setLine(v, r + 1, buf);
        if (b == remapCursor_) v.highlight = static_cast<int8_t>(r + 1);
      }
      break;
    }
    case Screen::Telemetry: {
      setLine(v, 0, "TELEMETRIA  B1 ZERA");
      snprintf(buf, sizeof(buf), "VERSAO %s", info.version);
      setLine(v, 1, buf);
      snprintf(buf, sizeof(buf), "LEITURAS/S %lu", static_cast<unsigned long>(info.loopsPerSecond));
      setLine(v, 2, buf);
      snprintf(buf, sizeof(buf), "MAIOR INTERV %luUS", static_cast<unsigned long>(info.maxGapUs));
      setLine(v, 3, buf);
      unsigned long presses = 0, bounces = 0, worst = 0;
      uint8_t worstBit = kNoButton;
      for (uint8_t i = 0; i < kButtons; ++i) {
        if (info.presses) presses += info.presses[i];
        if (info.bounces) {
          bounces += info.bounces[i];
          if (info.bounces[i] > worst) {
            worst = info.bounces[i];
            worstBit = i;
          }
        }
      }
      snprintf(buf, sizeof(buf), "APERTOS %lu", presses);
      setLine(v, 4, buf);
      if (worstBit == kNoButton)
        snprintf(buf, sizeof(buf), "REPIQUES %lu", bounces);
      else
        snprintf(buf, sizeof(buf), "REPIQUES %lu MAX %s", bounces, buttonName(worstBit));
      setLine(v, 5, buf);
      break;
    }
    case Screen::ConfirmWeb:
      setLine(v, 0, "MODO WIFI?");
      setLine(v, 1, "REINICIA NO MODO DE");
      setLine(v, 2, "CONFIGURACAO PELO");
      setLine(v, 3, "WIFI (SEM JOGO)");
      setLine(v, 5, "B1 CONFIRMA  B2 VOLTA");
      break;
    case Screen::ConfirmFactory:
      setLine(v, 0, "PADRAO DE FABRICA?");
      setLine(v, 1, "APAGA PERFIS, REMAP");
      setLine(v, 2, "E A SENHA DO WIFI");
      setLine(v, 5, "B1 CONFIRMA  B2 VOLTA");
      break;
  }
}
