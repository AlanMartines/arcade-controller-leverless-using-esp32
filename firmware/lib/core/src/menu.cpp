#include "menu.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "buttons.h"
#include "conformity.h"

namespace {

enum Item : uint8_t {
  kProfile,
  kSocd,
  kDpad,
  kFourWay,
  kOrientation,
  kLock,
  kUsb,
  kHidLayout,
  kXinput,
  kDebounce,
  kConfirm,
  kContrast,
  kSleep,
  kScreen,
  kRemap,
  kHistory,
  kTelemetry,
  kWifi,
  kFactory,
  kExit,
  kItems,
};

constexpr uint8_t kLastValueItem = kScreen;

constexpr const char* kLabels[kItems] = {
    "PERFIL",     "SOCD",     "DIRECOES",  "4 DIRECOES", "ORIENTACAO", "TRAVA",     "MODO USB",
    "LAYOUT HID", "XINPUT",   "DEBOUNCE",  "CONFIRMA",   "CONTRASTE",  "APAGA TELA", "TELA",
    "REMAPEAR",   "HISTORICO", "TELEMETRIA", "MODO WIFI", "FABRICA",    "SAIR",
};

constexpr const char* kButtonNames[kButtons] = {
    "UP", "DOWN", "LEFT", "RIGHT", "B1", "B2", "B3", "B4", "L1",
    "R1", "L2", "R2", "S1", "S2", "L3", "R3", "A1",
};

constexpr const char* kOrientationNames[kOrientations] = {"0",   "90",   "180",   "270",
                                                          "E 0", "E 90", "E 180", "E 270"};

// Valores oferecidos no menu (a página aceita qualquer um dentro da faixa).
constexpr uint16_t kDebounceSteps[] = {0, 500, 1000, 2000, 3000, 4000, 5000, 7000, 10000};
constexpr uint16_t kContrastSteps[] = {0x0F, 0x2F, 0x4F, 0x6F, 0x8F, 0xAF, 0xCF, 0xEF, 0xFF};
constexpr uint16_t kSleepSteps[] = {0, 1, 2, 5, 10, 15, 30, 60, 120};

constexpr uint8_t kItemRows = kMenuLines - 1;  // a 1ª linha é o título

bool hasValue(uint8_t item) { return item <= kLastValueItem; }

// Avança `v` em `d` (+1/-1) dentro de 0..n-1, dando a volta.
uint8_t step(uint8_t v, int d, uint8_t n) {
  return static_cast<uint8_t>((v + n + d) % n);
}

// Próximo valor da lista (crescente) acima/abaixo de `v`, dando a volta.
// Serve também quando `v` não está na lista (veio da página).
template <size_t N>
uint16_t stepList(uint16_t v, int d, const uint16_t (&list)[N]) {
  if (d > 0) {
    for (size_t i = 0; i < N; ++i)
      if (list[i] > v) return list[i];
    return list[0];
  }
  for (size_t i = N; i-- > 0;)
    if (list[i] < v) return list[i];
  return list[N - 1];
}

// Evento desta varredura, um por vez, nesta ordem de prioridade.
uint32_t firstEvent(uint32_t ev) {
  constexpr uint32_t kOrder[] = {btn::UP, btn::DOWN, btn::LEFT, btn::RIGHT, btn::B1, btn::B2};
  for (uint32_t b : kOrder)
    if (ev & b) return b;
  return ev & (~ev + 1);  // outro botão: o de bit mais baixo
}

// Copia até kMenuCols letras (o resto é cortado).
void setLine(MenuView& v, uint8_t row, const char* s) {
  size_t n = 0;
  for (; s && s[n] && n < kMenuCols; ++n) v.line[row][n] = s[n];
  v.line[row][n] = 0;
}

// printf numa linha; o que passar de kMenuCols letras é cortado.
__attribute__((format(printf, 3, 4))) void lineF(MenuView& v, uint8_t row, const char* fmt, ...) {
  char tmp[64];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(tmp, sizeof(tmp), fmt, ap);
  va_end(ap);
  setLine(v, row, tmp);
}

// Primeira linha da janela de `rows` itens que mostra `cursor` no meio.
uint8_t windowStart(uint8_t cursor, uint8_t total, uint8_t rows) {
  if (total <= rows) return 0;
  int first = cursor - rows / 2;
  if (first < 0) first = 0;
  if (first > total - rows) first = total - rows;
  return static_cast<uint8_t>(first);
}

const char* yesNo(bool b) { return b ? "SIM" : "NAO"; }

const char* valueText(uint8_t item, const Config& cfg, char* buf, size_t len) {
  const Profile& p = cfg.profile();
  switch (item) {
    case kProfile:
      snprintf(buf, len, "P%u", cfg.active + 1u);
      return buf;
    case kSocd: return socdName(p.socd);
    case kDpad: return dpadName(p.dpad);
    case kFourWay: return yesNo(p.fourWay);
    case kOrientation: return orientationName(cfg.orientation);
    case kLock: return yesNo(cfg.lockMenu);
    case kUsb: return modeName(cfg.mode);
    case kHidLayout: return cfg.hidLayout == HidLayout::Android ? "ANDROID" : "PS3/DINPUT";
    case kXinput: return cfg.xinputSubtype == XInputSubtype::ArcadeStick ? "STICK" : "GAMEPAD";
    case kDebounce:
      if (cfg.debounceUs == 0) return "DESLIGADO";
      snprintf(buf, len, "%u.%uMS", cfg.debounceUs / 1000u, (cfg.debounceUs % 1000u) / 100u);
      return buf;
    case kConfirm: return yesNo(cfg.debounceConfirm);
    case kContrast:
      snprintf(buf, len, "%u", cfg.oledContrast);
      return buf;
    case kSleep:
      if (cfg.oledSleepMin == 0) return "NUNCA";
      snprintf(buf, len, "%u MIN", cfg.oledSleepMin);
      return buf;
    case kScreen:
      switch (cfg.oledLayout) {
        case OledLayout::Leverless: return "LEVERLESS";
        case OledLayout::Stick: return "STICK";
        case OledLayout::History: return "HISTORICO";
      }
      return "?";
    default: return "";
  }
}

template <typename E>
E stepEnum(E v, int d, E last) {
  return static_cast<E>(step(static_cast<uint8_t>(v), d, static_cast<uint8_t>(last) + 1));
}

void changeValue(uint8_t item, int d, Config& cfg) {
  Profile& p = cfg.profile();
  switch (item) {
    case kProfile:
      cfg.active = step(cfg.active, d, kProfiles);
      break;
    case kSocd:
      p.socd = stepEnum(p.socd, d, kLastSocdMode);
      break;
    case kDpad:
      p.dpad = stepEnum(p.dpad, d, DpadMode::RightStick);
      break;
    case kFourWay:
      p.fourWay = !p.fourWay;
      break;
    case kOrientation:
      cfg.orientation = step(cfg.orientation, d, kOrientations);
      break;
    case kLock:
      cfg.lockMenu = !cfg.lockMenu;
      break;
    case kUsb:
      cfg.mode = stepEnum(cfg.mode, d, kLastInputMode);
      break;
    case kHidLayout:
      cfg.hidLayout = stepEnum(cfg.hidLayout, d, kLastHidLayout);
      break;
    case kXinput:
      cfg.xinputSubtype = stepEnum(cfg.xinputSubtype, d, kLastXInputSubtype);
      break;
    case kDebounce:
      cfg.debounceUs = stepList(cfg.debounceUs, d, kDebounceSteps);
      break;
    case kConfirm:
      cfg.debounceConfirm = !cfg.debounceConfirm;
      break;
    case kContrast:
      cfg.oledContrast = static_cast<uint8_t>(stepList(cfg.oledContrast, d, kContrastSteps));
      break;
    case kSleep:
      cfg.oledSleepMin = static_cast<uint8_t>(stepList(cfg.oledSleepMin, d, kSleepSteps));
      break;
    case kScreen:
      cfg.oledLayout = stepEnum(cfg.oledLayout, d, kLastOledLayout);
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
    case InputMode::Keyboard: return "TECLADO";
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

const char* orientationName(uint8_t o) { return o < kOrientations ? kOrientationNames[o] : "?"; }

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
    case Screen::History:
      if (ev == btn::B1) cmd = MenuCommand::ClearHistory;
      if (ev == btn::B2) screen_ = Screen::Main;
      break;
    case Screen::Telemetry:
      if (ev == btn::LEFT || ev == btn::RIGHT)
        telemetryCursor_ = step(telemetryCursor_, ev == btn::LEFT ? -1 : +1, kButtons);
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
      case kHistory:
        screen_ = Screen::History;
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
  char val[16];

  switch (screen_) {
    case Screen::Main: {
      const uint8_t warn = conformityFlags(cfg.profile());
      if (cfg.mode != openMode_)
        setLine(v, 0, "MENU REINICIA AO SAIR");
      else if (warn)
        lineF(v, 0, "MENU ! %s", conformityShortText(warn));
      else
        setLine(v, 0, "MENU");
      const uint8_t first = windowStart(cursor_, kItems, kItemRows);
      for (uint8_t r = 0; r < kItemRows; ++r) {
        const uint8_t item = first + r;
        if (hasValue(item))
          lineF(v, r + 1, "%-10s%11s", kLabels[item], valueText(item, cfg, val, sizeof(val)));
        else if (item == kExit)
          setLine(v, r + 1, kLabels[item]);
        else
          lineF(v, r + 1, "%-20s>", kLabels[item]);
        if (item == cursor_) v.highlight = static_cast<int8_t>(r + 1);
      }
      break;
    }
    case Screen::Remap: {
      lineF(v, 0, "REMAP P%u  B1=PADRAO", cfg.active + 1u);
      const uint8_t first = windowStart(remapCursor_, kButtons, kItemRows);
      for (uint8_t r = 0; r < kItemRows; ++r) {
        const uint8_t b = first + r;
        lineF(v, r + 1, "%-6s -> %s", buttonName(b), buttonName(cfg.profile().remap[b]));
        if (b == remapCursor_) v.highlight = static_cast<int8_t>(r + 1);
      }
      break;
    }
    case Screen::History: {
      setLine(v, 0, "HISTORICO  B1 LIMPA");
      if (info.history == nullptr || info.history->size() == 0) {
        setLine(v, 2, "(VAZIO)");
        break;
      }
      char line[kMenuCols + 1];
      formatHistoryLine(*info.history, line, sizeof(line));
      setLine(v, 1, line);
      for (uint8_t r = 0; r < kMenuLines - 2 && r < info.history->size(); ++r) {
        const HistoryEntry& e = info.history->at(r);
        char tok[40];
        formatHistoryEntry(e, tok, sizeof(tok));
        lineF(v, r + 2, "%-13s%6luMS", tok, static_cast<unsigned long>(e.dtMs));
      }
      break;
    }
    case Screen::Telemetry: {
      setLine(v, 0, "TELEMETRIA  B1 ZERA");
      lineF(v, 1, "V%s %lu LEIT/S", info.version, static_cast<unsigned long>(info.loopsPerSecond));
      lineF(v, 2, "P99 %luUS MAX %luUS", static_cast<unsigned long>(info.loopP99Us),
            static_cast<unsigned long>(info.maxGapUs));
      const uint8_t b = telemetryCursor_;
      if (info.gpio && info.gpio[b] >= 0)
        lineF(v, 3, "< %-5s GPIO %-2d    >", buttonName(b), info.gpio[b]);
      else
        lineF(v, 3, "< %-5s SEM PINO   >", buttonName(b));
      lineF(v, 4, "APERTOS %lu",
            static_cast<unsigned long>(info.presses ? info.presses[b] : 0));
      lineF(v, 5, "REPIQUES %lu",
            static_cast<unsigned long>(info.bounces ? info.bounces[b] : 0));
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
