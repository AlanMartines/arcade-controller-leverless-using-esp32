// Cadeia de entrada do laço (InputPipeline), chave de trava (LockSwitch),
// combos de boot (planBootCombo + BootComboGate), quietude (entrada presa e
// gravação adiada) e o relógio (volta do µs de 32 bits). Testes organizados
// por módulo (A-P3.66), da análise interna de dez/2026:
//   A-P1.1, A-P2.1, A-P2.2, A-P2.3, A-P2.4, A-P2.5, A-P3.1, A-P3.2, A-P3.3,
//   A-P3.36.
// Rodar no PC:  pio test -e native
#include <unity.h>

#include <stdio.h>
#include <string.h>

#include <initializer_list>

#include "boot_gate.h"
#include "buttons.h"
#include "clock_ms.h"
#include "config.h"
#include "hold_confirm.h"
#include "hotkeys.h"
#include "input_history.h"
#include "input_log.h"
#include "input_pipeline.h"
#include "lock_switch.h"
#include "menu.h"
#include "save_scheduler.h"
#include "screen_saver.h"
#include "stuck_input.h"

using namespace btn;

void setUp() {}
void tearDown() {}

namespace {

// Origem perto da volta do µs de 32 bits (A-P3.36): todo teste de tempo
// começa aqui e atravessa 2^32.
constexpr uint32_t kT0 = 0xFFFFFFFFu - 1500000u;  // 1,5 s antes da volta

struct Rng {
  uint32_t s;
  explicit Rng(uint32_t seed) : s(seed) {}
  uint32_t next() {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
  }
  uint32_t below(uint32_t n) { return next() % n; }
};

// O laço do firmware, sem hardware: os ganchos fazem o que main.cpp faz
// (aplicar o atalho, conferir a trava, contar pedidos de gravação).
struct Loop : InputPipeline::Hooks {
  InputPipeline pipe;
  Config cfg;
  LockSwitch lock;
  uint32_t now = kT0;
  int saveRequests = 0;
  MenuCommand lastCmd = MenuCommand::None;
  int statusShows = 0;  // vezes que o estado "piscaria" (A-P3.3)

  Loop() { pipe.begin(cfg); }

  void enforce() {
    if (lock.enforce(cfg)) pipe.configChanged(cfg);
  }
  void afterMenu(MenuCommand cmd, bool opened, uint32_t nowUs) override {
    (void)opened;
    (void)nowUs;
    if (cmd != MenuCommand::None) lastCmd = cmd;
    if (cmd == MenuCommand::Closed) pipe.configChanged(cfg);
    enforce();
  }
  void onAction(Action a, uint32_t nowUs) override {
    (void)nowUs;
    if (a == Action::ShowStatus) {
      ++statusShows;
      return;
    }
    if (a == Action::Unlock && lock.closed()) return;
    if (applyAction(a, cfg)) {
      pipe.hotkeys().markChanged();
      pipe.configChanged(cfg);
      enforce();
    }
  }
  void beforeGame(uint32_t nowUs) override {
    (void)nowUs;
    if (pipe.hotkeys().takeSaveRequest()) {
      ++saveRequests;
      ++statusShows;
    }
    enforce();
  }

  InputPipeline::Frame step(uint32_t physical, uint32_t stuck = 0, bool confirmActive = false,
                            bool confirmEnded = false) {
    InputPipeline::Input in;
    in.physical = physical;
    in.stuck = stuck;
    in.nowUs = now;
    in.confirmActive = confirmActive;
    in.confirmEnded = confirmEnded;
    in.menuEnabled = true;
    in.lockSwitch = lock.closed();
    const InputPipeline::Frame f = pipe.step(in, cfg, *this);
    now += 1000;  // 1 ms por volta
    return f;
  }
  // Segura `physical` por `ms` voltas de 1 ms; devolve a última saída.
  InputPipeline::Frame hold(uint32_t physical, uint32_t ms, uint32_t stuck = 0) {
    InputPipeline::Frame f;
    for (uint32_t i = 0; i < ms; ++i) f = step(physical, stuck);
    return f;
  }
  void tap(uint32_t physical, uint32_t stuck = 0) {
    hold(physical | stuck, 40, stuck);
    hold(stuck, 40, stuck);
  }
  void openMenu(uint32_t stuck = 0) {
    hold(S1 | S2 | stuck, 2100, stuck);
    TEST_ASSERT_TRUE(pipe.menu().isOpen());
    hold(stuck, 50, stuck);
  }
  // Texto da linha em destaque no menu.
  const char* cursorLine() {
    static MenuView v;
    MenuInfo info;
    pipe.menu().render(cfg, info, v);
    TEST_ASSERT_TRUE(v.highlight >= 0);
    return v.line[v.highlight];
  }
};

uint32_t physicalFor(uint32_t logicalDir, uint8_t orientation) {
  for (uint32_t d : {UP, DOWN, LEFT, RIGHT})
    if (applyOrientation(d, orientation) == logicalDir) return d;
  return 0;
}

bool opposites(uint32_t m) { return ((m & LEFT) && (m & RIGHT)) || ((m & UP) && (m & DOWN)); }

}  // namespace

// ------------------------------------------------------------ cadeia ----

void test_pipeline_plain_game_path() {
  Loop l;
  TEST_ASSERT_EQUAL_HEX32(B1 | DOWN, l.step(B1 | DOWN).output);
  // SOCD Neutro (padrão): ← + → = nada no eixo.
  TEST_ASSERT_EQUAL_HEX32(B2, l.step(LEFT | RIGHT | B2).output);
  // Trava: S1/S2/A1 fora.
  l.cfg.lockMenu = true;
  TEST_ASSERT_EQUAL_HEX32(B3, l.step(S1 | A1 | B3).output);
}

// A-P2.2: mudar a ORIENTACAO no menu não tira o cursor do item, nem com a
// direção ainda segurada (girada na volta seguinte).
void test_pipeline_menu_orientation_keeps_cursor() {
  Loop l;
  l.openMenu();
  for (int i = 0; i < 6; ++i) l.tap(DOWN);  // PERFIL..ALTERNAR -> ORIENTACAO
  TEST_ASSERT_EQUAL_STRING_LEN("ORIENTACAO", l.cursorLine(), 10);
  for (int t = 1; t <= 16; ++t) {
    // "→" de quem joga, na orientação atual (o mesmo gesto do aparelho).
    const uint32_t key = physicalFor(RIGHT, l.cfg.orientation);
    l.hold(key, 150);  // segurado bem mais que uma volta
    l.hold(0, 40);
    TEST_ASSERT_EQUAL_UINT8(t % kOrientations, l.cfg.orientation);
    TEST_ASSERT_EQUAL_STRING_LEN("ORIENTACAO", l.cursorLine(), 10);
    TEST_ASSERT_FALSE(l.cfg.lockMenu);  // nada de cair em TRAVA
    TEST_ASSERT_TRUE(l.pipe.menu().isOpen());
  }
}

// A-P3.1: na camada S1+S2 o "alternar" não vai ao jogo.
void test_pipeline_toggle_released_in_layer() {
  Loop l;
  l.cfg.profiles[0].toggleMask = B1;
  l.tap(B1);
  TEST_ASSERT_EQUAL_HEX32(B1, l.step(0).output);  // preso pelo alternar
  const InputPipeline::Frame f = l.hold(S1 | S2, 30);
  TEST_ASSERT_TRUE(f.gameBlocked);
  TEST_ASSERT_EQUAL_HEX32(0, f.output);
  l.hold(0, 10);
  TEST_ASSERT_EQUAL_HEX32(0, l.step(0).output);  // a camada soltou o B1
}

// A-P3.2: religar o 4 direções no mesmo perfil não usa estado velho: o
// último aperto vence.
void test_pipeline_four_way_reenabled_tracks_last_press() {
  Loop l;
  l.cfg.profiles[0].fourWay = true;
  TEST_ASSERT_EQUAL_HEX32(UP, l.step(UP).output);
  l.cfg.profiles[0].fourWay = false;  // configurador desliga
  l.pipe.configChanged(l.cfg);
  l.step(UP | RIGHT);
  l.step(RIGHT);
  l.step(UP | RIGHT);  // ↑ apertado de novo: o mais recente
  l.cfg.profiles[0].fourWay = true;  // e religa
  l.pipe.configChanged(l.cfg);
  TEST_ASSERT_EQUAL_HEX32(UP, l.step(UP | RIGHT).output);
}

// A-P2.1: botão preso fica fora do menu e dos atalhos, mas vai ao jogo.
void test_pipeline_stuck_button_outside_menu_and_hotkeys() {
  Loop l;
  const uint32_t stuck = B4;
  // Vai ao jogo como sempre.
  TEST_ASSERT_EQUAL_HEX32(B4, l.step(B4, stuck).output & B4);
  // S1+S2 "sozinhos" (o B4 preso não conta): o menu abre.
  l.openMenu(stuck);
  TEST_ASSERT_EQUAL_HEX32(0, l.step(B4 | DOWN, stuck).output);  // menu aberto: nada
  l.tap(B2, stuck);  // B2 sai do menu
  TEST_ASSERT_FALSE(l.pipe.menu().isOpen());
  l.hold(stuck, 20, stuck);
  // Atalho: S1+S2+→ muda o SOCD com o B4 preso.
  l.hold(S1 | S2 | stuck, 10, stuck);
  l.hold(S1 | S2 | RIGHT | stuck, 10, stuck);
  l.hold(stuck, 10, stuck);
  TEST_ASSERT_EQUAL(SocdMode::LastWin, l.cfg.profiles[0].socd);
  TEST_ASSERT_EQUAL(1, l.saveRequests);
}

// A-P3.3: ligar a trava pela camada pede o estado UMA vez (ao fechar a
// camada), não duas.
void test_pipeline_lock_via_layer_shows_status_once() {
  Loop l;
  l.hold(S1 | S2, 10);
  l.hold(S1 | S2 | A1, 10);
  l.hold(0, 10);
  TEST_ASSERT_TRUE(l.cfg.lockMenu);
  TEST_ASSERT_EQUAL(1, l.statusShows);
  TEST_ASSERT_EQUAL(1, l.saveRequests);
}

// Confirmação física: nada passa durante; o que ficou segurado no fim só
// volta depois de solto.
void test_pipeline_confirmation_blocks_and_suppresses() {
  Loop l;
  TEST_ASSERT_EQUAL_HEX32(0, l.step(B1, 0, true).output);
  TEST_ASSERT_EQUAL_HEX32(0, l.step(B1 | S2, 0, false, true).output);  // acabou: B1 e S2 seguem fora
  TEST_ASSERT_EQUAL_HEX32(0, l.step(B1).output);
  l.step(0);
  TEST_ASSERT_EQUAL_HEX32(B1, l.step(B1).output);
}

// Chave de trava fechada com o menu aberto: o menu fecha.
void test_pipeline_lock_switch_closes_menu() {
  Loop l;
  l.openMenu();
  l.lock.boot(false, l.cfg);
  l.hold(0, 1);
  // Fecha a chave (20 ms de debounce).
  for (int i = 0; i < 30; ++i) {
    l.lock.poll(true, l.now, l.cfg);
    l.step(0);
  }
  TEST_ASSERT_TRUE(l.lock.closed());
  TEST_ASSERT_TRUE(l.cfg.lockMenu);
  TEST_ASSERT_FALSE(l.pipe.menu().isOpen());
}

// Modo Wi-Fi: a mesma cadeia (só para mostrar).
void test_pipeline_wifi_same_chain() {
  InputPipeline p;
  Config c;
  c.profiles[0].fourWay = true;
  p.begin(c);
  const InputPipeline::Frame f = p.stepWifi(UP | RIGHT | B1, false, c);
  TEST_ASSERT_EQUAL_HEX32(B1, f.output & ~DIRECTIONS);
  TEST_ASSERT_EQUAL(1, __builtin_popcount(f.output & DIRECTIONS));
  c.lockMenu = true;
  TEST_ASSERT_EQUAL_HEX32(0, p.stepWifi(S1 | S2 | A1, false, c).output);
}

// Revisão (achado 6): durante a confirmação ("Segure Start") o modo Wi-Fi não
// mostra saída, como o modo jogo; os físicos orientados continuam (OLED).
void test_pipeline_wifi_confirmation_blocks_output() {
  InputPipeline p;
  Config c;
  p.begin(c);
  const InputPipeline::Frame f = p.stepWifi(LEFT | B1 | S2, true, c);
  TEST_ASSERT_EQUAL_HEX32(0, f.output);
  TEST_ASSERT_EQUAL_HEX32(0, f.logical);
  TEST_ASSERT_TRUE(f.gameBlocked);
  TEST_ASSERT_EQUAL_HEX32(LEFT | B1 | S2, f.oriented);
  // Acabou a confirmação: volta a passar.
  TEST_ASSERT_EQUAL_HEX32(LEFT | B1 | S2, p.stepWifi(LEFT | B1 | S2, false, c).output);
}

// A-P2.4: propriedades da cadeia inteira com entradas e configurações
// sorteadas (semente fixa), menu e camada inclusive.
void test_pipeline_properties_random() {
  Rng rng(0xC0FFEE11u);
  for (int run = 0; run < 60; ++run) {
    Loop l;
    for (auto& p : l.cfg.profiles) {
      p.socd = static_cast<SocdMode>(rng.below(5));
      p.fourWay = rng.below(3) == 0;
      p.toggleMask = rng.below(4) == 0 ? (B1 | B3) : 0;
    }
    l.cfg.mode = rng.below(3) == 0 ? InputMode::Switch : InputMode::Hid;
    l.cfg.orientation = static_cast<uint8_t>(rng.below(kOrientations));
    l.pipe.begin(l.cfg);
    const bool switchClosed = rng.below(4) == 0;
    l.lock.boot(switchClosed, l.cfg);
    uint32_t held = 0;
    for (int i = 0; i < 4000; ++i) {
      // Muda poucos bits por volta; às vezes segura S1+S2 por mais de 2 s.
      if (rng.below(8) == 0) held ^= 1u << rng.below(kButtons);
      if (rng.below(2000) == 0) held = S1 | S2;
      const bool confirm = rng.below(50) == 0;
      const InputPipeline::Frame f = l.step(held, 0, confirm);
      const uint32_t out = f.output;
      if (f.gameBlocked) TEST_ASSERT_EQUAL_HEX32(0, out & ~CAPTURE);
      if (l.pipe.menu().isOpen() || confirm) TEST_ASSERT_EQUAL_HEX32(0, out);
      if (effectiveSocd(l.cfg) != SocdMode::Bypass) TEST_ASSERT_FALSE(opposites(out));
      if (l.cfg.profile().fourWay) TEST_ASSERT_TRUE(__builtin_popcount(out & DIRECTIONS) <= 1);
      if (l.cfg.lockMenu) TEST_ASSERT_EQUAL_HEX32(0, out & (S1 | S2 | A1));
      if (switchClosed) TEST_ASSERT_TRUE(l.cfg.lockMenu);  // chave fechada => trava
      if (out & CAPTURE) TEST_ASSERT_TRUE(l.cfg.mode == InputMode::Switch);
      TEST_ASSERT_TRUE(isValid(l.cfg));
    }
  }
}

// ------------------------------------------------------- chave de trava ----

void test_lock_switch_rules() {
  Config c;
  LockSwitch s;
  s.boot(true, c);
  TEST_ASSERT_TRUE(s.closed());
  TEST_ASSERT_TRUE(c.lockMenu);
  TEST_ASSERT_FALSE(s.forStorage(c).lockMenu);  // grava a de software
  c.lockMenu = false;                           // alguém desligou
  TEST_ASSERT_TRUE(s.enforce(c));
  TEST_ASSERT_TRUE(c.lockMenu);
  TEST_ASSERT_FALSE(s.enforce(c));
  // Abre: 20 ms de debounce, através da volta do relógio.
  uint32_t t = kT0 + 1490000u;
  TEST_ASSERT_EQUAL(LockSwitch::Event::None, s.poll(false, t, c));
  TEST_ASSERT_EQUAL(LockSwitch::Event::None, s.poll(false, t + 19999, c));
  TEST_ASSERT_EQUAL(LockSwitch::Event::Opened, s.poll(false, t + 20000, c));
  TEST_ASSERT_FALSE(c.lockMenu);  // volta a de software (desligada)
  TEST_ASSERT_FALSE(s.enforce(c));
  // Trepidação não conta.
  TEST_ASSERT_EQUAL(LockSwitch::Event::None, s.poll(true, t + 30000, c));
  TEST_ASSERT_EQUAL(LockSwitch::Event::None, s.poll(false, t + 35000, c));
  TEST_ASSERT_EQUAL(LockSwitch::Event::None, s.poll(false, t + 60000, c));
  // Fecha com a trava de software ligada: abrir devolve ligada.
  c.lockMenu = true;
  s.poll(true, t + 100000, c);
  TEST_ASSERT_EQUAL(LockSwitch::Event::Closed, s.poll(true, t + 120000, c));
  TEST_ASSERT_TRUE(s.softLock());
  s.poll(false, t + 200000, c);
  TEST_ASSERT_EQUAL(LockSwitch::Event::Opened, s.poll(false, t + 220000, c));
  TEST_ASSERT_TRUE(c.lockMenu);
  // Fábrica: grava a trava desligada.
  s.boot(true, c);
  s.forgetForFactory();
  c = Config{};
  TEST_ASSERT_FALSE(s.forStorage(c).lockMenu);
  TEST_ASSERT_FALSE(s.closed());
}

// Revisão (achado 3), regra combinada: com a chave fechada, a config vinda do
// PC (sempre com a trava 1, o campo fica bloqueado na página) NÃO muda a
// trava de software: a flash guarda a de software e abrir a chave destrava.
// main.cpp (takeFromPc): config = next; enforce.
void test_lock_switch_pc_config_keeps_soft_lock() {
  Config c;
  LockSwitch s;
  s.boot(true, c);  // trava de software desligada, a chave força
  TEST_ASSERT_FALSE(s.softLock());
  Config next = c;
  next.lockMenu = true;  // o que a página manda com a chave fechada
  next.active = 2;
  c = next;
  TEST_ASSERT_FALSE(s.enforce(c));
  TEST_ASSERT_FALSE(s.softLock());
  TEST_ASSERT_FALSE(s.forStorage(c).lockMenu);  // grava a de software (0)
  TEST_ASSERT_EQUAL_UINT8(2, s.forStorage(c).active);  // o resto da config vale
  const uint32_t t = kT0 + 5000000u;
  s.poll(false, t, c);
  TEST_ASSERT_EQUAL(LockSwitch::Event::Opened, s.poll(false, t + kLockSwitchDebounceUs, c));
  TEST_ASSERT_FALSE(c.lockMenu);  // abrir a chave destrava
  // Reversão (achado 1) com a chave fechada: a config anterior volta e a
  // trava continua forçada; a de software não mudou.
  s.poll(true, t + 100000, c);
  TEST_ASSERT_EQUAL(LockSwitch::Event::Closed, s.poll(true, t + 100000 + kLockSwitchDebounceUs, c));
  const Config before = c;
  c = next;
  c = before;
  TEST_ASSERT_FALSE(s.enforce(c));
  TEST_ASSERT_TRUE(c.lockMenu);
  TEST_ASSERT_FALSE(s.forStorage(c).lockMenu);
}

// ------------------------------------------------------- combos de boot ----

void test_boot_combo_plan() {
  Config c;
  TEST_ASSERT_EQUAL(BootComboKind::None, planBootCombo(0, c).kind);
  TEST_ASSERT_EQUAL(BootComboKind::WebMode, planBootCombo(S2, c).kind);
  TEST_ASSERT_EQUAL(BootComboKind::Factory, planBootCombo(S1 | S2 | A1, c).kind);
  BootComboPlan p = planBootCombo(B2, c);
  TEST_ASSERT_EQUAL(BootComboKind::Config, p.kind);
  TEST_ASSERT_EQUAL(InputMode::XInput, p.next.mode);
  // Orientação gravada vale para os combos com direção: com 90°, o ← físico
  // é o ↑ de quem joga (S2+↑ = Cima prioritário).
  c.orientation = 1;
  p = planBootCombo(S2 | LEFT, c);
  TEST_ASSERT_EQUAL(BootComboKind::Config, p.kind);
  TEST_ASSERT_EQUAL(SocdMode::UpPriority, p.next.profile().socd);
  c.orientation = 0;
  // Sem rádio ou com a trava: S2 não é o Wi-Fi.
  c.wifiDisabled = true;
  TEST_ASSERT_EQUAL(BootComboKind::None, planBootCombo(S2, c).kind);
  c.wifiDisabled = false;
  c.lockMenu = true;
  TEST_ASSERT_EQUAL(BootComboKind::None, planBootCombo(S2, c).kind);
  TEST_ASSERT_EQUAL(BootComboKind::None, planBootCombo(S1 | S2 | A1, c).kind);
  TEST_ASSERT_EQUAL(BootComboKind::Config, planBootCombo(B1, c).kind);  // modo USB vale
  TEST_ASSERT_EQUAL(BootComboKind::None, planBootCombo(B1 | B2, c).kind);
}

// A-P1.1: S2 preso no boot não entra no Wi-Fi (o portão de 5 s recusa) e
// vira entrada presa SinceBoot, com o aviso.
void test_boot_stuck_start_is_not_wifi_and_is_flagged() {
  Config c;
  const uint32_t held = S2;
  TEST_ASSERT_EQUAL(BootComboKind::WebMode, planBootCombo(held, c).kind);
  BootComboGate g;
  uint32_t t = kT0;
  g.begin(held, c.lockMenu, t);
  BootGateResult r = BootGateResult::Waiting;
  for (int i = 0; i < 1100 && r == BootGateResult::Waiting; ++i) {
    t += 5000;  // o laço do boot olha a cada 5 ms
    r = g.update(S2, t);
  }
  TEST_ASSERT_EQUAL(BootGateResult::Ignore, r);
  // main.cpp: combo recusado => comboMask 0 => o S2 conta como preso.
  StuckInputDetector d;
  uint32_t ms = 1000;
  d.begin(held, 0, ms);
  for (int i = 0; i < 30; ++i) {
    ms += 250;
    d.update(S2, ms);
  }
  TEST_ASSERT_EQUAL_HEX32(S2, d.mask());
  TEST_ASSERT_EQUAL(StuckReason::SinceBoot, d.reason());
  // Solto a tempo: o Wi-Fi entra e o S2 não é preso.
  g.begin(held, false, kT0);
  g.update(S2, kT0 + 300000);
  TEST_ASSERT_EQUAL(BootGateResult::Apply, g.update(0, kT0 + 600000));
  d.begin(held, held, 0);
  for (int i = 0; i < 30; ++i) d.update(0, 250u * i);
  TEST_ASSERT_EQUAL_HEX32(0, d.mask());
}

// ------------------------------------------------------ quietude (A-P2.5) ----

void test_save_waits_for_quiet_between_hits() {
  SaveScheduler s;
  uint32_t ms = 0xFFFFFFFFu - 3000;  // atravessa a volta do ms também
  s.request(ms);
  // Golpes a cada 100 ms (50 ms apertado, 50 ms solto) por 10 s: há voltas
  // sem botão, mas nunca 1,5 s quietos.
  uint32_t lastHeld = ms;
  for (int i = 0; i < 10000; ++i) {
    const uint32_t held = (i % 100) < 50 ? B1 : 0;
    if (held) lastHeld = ms;
    s.noteInput(ms, held);
    TEST_ASSERT_FALSE(s.due(ms, held, false, false));
    ++ms;
  }
  // Depois do último golpe: só 1,5 s inteiros de quietude liberam.
  while (ms - lastHeld < kSaveQuietMs) {
    s.noteInput(ms, 0);
    TEST_ASSERT_FALSE(s.due(ms, 0, false, false));
    ++ms;
  }
  s.noteInput(ms, 0);
  TEST_ASSERT_TRUE(s.due(ms, 0, false, false));
  // USB suspensa: na hora.
  s.noteInput(ms + 2, B1);
  TEST_ASSERT_TRUE(s.due(ms + 2, B1, false, true));
  // Prazo (apagar o relatório de travamento, A-P3.20).
  s.request(100);
  TEST_ASSERT_EQUAL_UINT32(kClearCrashDeadlineMs, s.sinceRequestMs(100 + kClearCrashDeadlineMs));
}

// A-P2.1: com um botão preso, o "quieto" (físico sem os presos) deixa a
// gravação, o IdleTicker e a confirmação funcionarem.
void test_stuck_mask_frees_save_and_confirm() {
  StuckInputDetector d;
  d.begin(B3, 0, 0);
  uint32_t ms = 0;
  for (int i = 0; i < 40; ++i) d.update(B3, ms += 250);
  TEST_ASSERT_EQUAL_HEX32(B3, d.mask());
  const uint32_t quiet = B3 & ~d.mask();
  SaveScheduler s;
  s.request(ms);
  s.noteInput(ms + 1600, quiet);
  TEST_ASSERT_TRUE(s.due(ms + 1600, quiet, false, false));
  IdleTicker t;
  TEST_ASSERT_TRUE(t.due(ms, quiet == 0));
  // Confirmação: S2 sozinho com o B3 preso.
  HoldConfirm c;
  c.start(0, kT0);
  const uint32_t heldQuiet = (S2 | B3) & ~d.mask();
  TEST_ASSERT_EQUAL(HoldConfirm::Result::Waiting, c.update(heldQuiet, kT0 + 1000));
  TEST_ASSERT_EQUAL(HoldConfirm::Result::Confirmed, c.update(heldQuiet, kT0 + 1000 + kConfirmHoldUs));
}

// ----------------------------------------------------- relógio (A-P2.3) ----

void test_clock_ms_from_64_bits() {
  const int64_t wrap = 1ll << 32;
  TEST_ASSERT_EQUAL_UINT32(0, msFromUs64(-5));
  TEST_ASSERT_EQUAL_UINT32(4294967u, msFromUs64(wrap - 1));
  TEST_ASSERT_EQUAL_UINT32(4294967u, msFromUs64(wrap));
  TEST_ASSERT_EQUAL_UINT32(4294968u, msFromUs64(wrap + 1000));
  // Monótono através da volta do µs (a conta antiga pulava para trás).
  uint32_t prev = 0;
  for (int64_t us = wrap - 5000000; us < wrap + 5000000; us += 333333) {
    const uint32_t ms = msFromUs64(us);
    TEST_ASSERT_TRUE(ms >= prev);
    prev = ms;
    const uint32_t old = static_cast<uint32_t>(us) / 1000u;
    if (us >= wrap) TEST_ASSERT_TRUE(old < ms);  // o bug de antes
  }
}

// 120 min apaga (antes nunca apagava), e com 10 min a tela não reacende
// sozinha a cada 71,6 min.
void test_screen_saver_long_timeouts() {
  ScreenSaver s;
  uint32_t t = kT0;
  s.update(0, false, 120, t);
  int sleptAtMin = -1;
  for (int sec = 1; sec <= 150 * 60; ++sec) {
    t += 1000000;
    s.update(0, false, 120, t);
    if (s.asleep() && sleptAtMin < 0) sleptAtMin = sec / 60;
  }
  TEST_ASSERT_EQUAL(120, sleptAtMin);
  TEST_ASSERT_TRUE(s.asleep());

  ScreenSaver z;
  t = kT0;
  z.update(0, false, 10, t);
  for (int sec = 1; sec <= 4 * 3600; ++sec) {
    t += 1000000;
    z.update(0, false, 10, t);
    if (sec >= 10 * 60) TEST_ASSERT_TRUE(z.asleep());
  }
  // Atividade acorda.
  z.update(B1, false, 10, t + 1000);
  TEST_ASSERT_FALSE(z.asleep());
  // Deslocamento a cada minuto acordado, também através da volta.
  ScreenSaver w;
  t = kT0;
  w.update(0, false, 0, t);
  const uint8_t s0 = w.shift();
  w.update(0, false, 0, t + ScreenSaver::kShiftEveryUs);
  TEST_ASSERT_NOT_EQUAL(s0, w.shift());
}

// Pausa de 2 h: o treino (InputLog) satura e o histórico mostra ~2 h.
void test_input_log_and_history_long_pause() {
  InputLog log;
  InputHistory h;
  uint32_t t = kT0;
  log.update(0, t);
  h.update(0, t);
  for (int sec = 0; sec < 7200; ++sec) {
    t += 1000000;
    log.update(0, t);
    h.update(0, t);
  }
  log.update(B1, t);
  h.update(B1, t);
  TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, log.dtAt(0));  // satura (o relatório corta em 16777215)
  TEST_ASSERT_EQUAL_UINT32(7200000u, h.at(0).dtMs);
  // Intervalo curto através da volta: certo.
  log.update(0, t + 1234);
  TEST_ASSERT_EQUAL_UINT32(1234, log.dtAt(0));
}

// A-P3.36: menu, atalhos e confirmação com o relógio atravessando 2^32.
void test_wraparound_menu_hotkeys_confirm() {
  Menu m;
  Config c;
  MenuCommand cmd;
  uint32_t t = kT0;
  for (int i = 0; i < 2100; ++i, t += 1000) m.process(S1 | S2, t, c, cmd);
  TEST_ASSERT_TRUE(m.isOpen());  // abriu depois da volta, com 2 s certos
  Menu m2;
  t = kT0;
  for (int i = 0; i < 1900; ++i, t += 1000) m2.process(S1 | S2, t, c, cmd);
  TEST_ASSERT_FALSE(m2.isOpen());  // 1,9 s: cedo

  Hotkeys h;
  Config lc;
  lc.lockMenu = true;
  Action a = Action::None;
  t = kT0;
  int unlocks = 0;
  h.process(0, t, lc, a);  // o combo começa solto (trava recém-ligada exige soltar)
  for (int i = 0; i < 2100; ++i, t += 1000) {
    h.process(S1 | S2 | A1, t, lc, a);
    if (a == Action::Unlock) ++unlocks;
    if (i == 1990) TEST_ASSERT_EQUAL(0, unlocks);
  }
  TEST_ASSERT_EQUAL(1, unlocks);

  HoldConfirm hc;
  hc.start(0, kT0);
  TEST_ASSERT_EQUAL(HoldConfirm::Result::Waiting, hc.update(S2, kT0 + 10));
  TEST_ASSERT_EQUAL(HoldConfirm::Result::Waiting, hc.update(S2, kT0 + 1999000));
  TEST_ASSERT_EQUAL(HoldConfirm::Result::Confirmed, hc.update(S2, kT0 + 10 + kConfirmHoldUs));
  hc.start(0, kT0);
  TEST_ASSERT_EQUAL(HoldConfirm::Result::Expired, hc.update(0, kT0 + kConfirmWindowUs));
}

// A-P2.14: TODOS os atalhos da camada, pela tabela documentada em
// docs/uso.md (e hotkeys.h), não só S1+S2+↑.
void test_hotkeys_every_binding() {
  struct Row {
    uint32_t button;
    void (*check)(const Config&);
  };
  const Row rows[] = {
      {LEFT, [](const Config& c) { TEST_ASSERT_EQUAL(SocdMode::Neutral, c.profile().socd); }},
      {UP, [](const Config& c) { TEST_ASSERT_EQUAL(SocdMode::UpPriority, c.profile().socd); }},
      {RIGHT, [](const Config& c) { TEST_ASSERT_EQUAL(SocdMode::LastWin, c.profile().socd); }},
      {DOWN, [](const Config& c) { TEST_ASSERT_EQUAL(SocdMode::FirstWin, c.profile().socd); }},
      {B1, [](const Config& c) { TEST_ASSERT_EQUAL_UINT8(0, c.active); }},
      {B2, [](const Config& c) { TEST_ASSERT_EQUAL_UINT8(1, c.active); }},
      {B3, [](const Config& c) { TEST_ASSERT_EQUAL_UINT8(2, c.active); }},
      {B4, [](const Config& c) { TEST_ASSERT_EQUAL_UINT8(3, c.active); }},
      {R1, [](const Config& c) { TEST_ASSERT_EQUAL(DpadMode::LeftStick, c.profile().dpad); }},
      {A1, [](const Config& c) { TEST_ASSERT_TRUE(c.lockMenu); }},
  };
  for (const auto& r : rows) {
    Loop l;
    l.cfg.active = 3;  // B1..B3 mudam de verdade; B4 confere o 4
    if (r.button == B4) l.cfg.active = 0;
    l.cfg.profile().socd = r.button == LEFT ? SocdMode::LastWin : SocdMode::Neutral;
    l.pipe.begin(l.cfg);
    const Config before = l.cfg;
    l.hold(S1 | S2, 5);
    TEST_ASSERT_EQUAL_HEX32(0, l.hold(S1 | S2 | r.button, 5).output);  // nada vaza
    l.hold(0, 5);
    r.check(l.cfg);
    TEST_ASSERT_TRUE(l.cfg != before);
    TEST_ASSERT_EQUAL(1, l.saveRequests);
  }
  // R3 é o Capture (só no Switch), segurado.
  Loop s;
  s.cfg.mode = InputMode::Switch;
  s.hold(S1 | S2, 3);
  TEST_ASSERT_EQUAL_HEX32(CAPTURE, s.hold(S1 | S2 | R3, 3).output);
  Loop h;
  h.hold(S1 | S2, 3);
  TEST_ASSERT_EQUAL_HEX32(0, h.hold(S1 | S2 | R3, 3).output);  // no HID nada
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_pipeline_plain_game_path);
  RUN_TEST(test_pipeline_menu_orientation_keeps_cursor);
  RUN_TEST(test_pipeline_toggle_released_in_layer);
  RUN_TEST(test_pipeline_four_way_reenabled_tracks_last_press);
  RUN_TEST(test_pipeline_stuck_button_outside_menu_and_hotkeys);
  RUN_TEST(test_pipeline_lock_via_layer_shows_status_once);
  RUN_TEST(test_pipeline_confirmation_blocks_and_suppresses);
  RUN_TEST(test_pipeline_lock_switch_closes_menu);
  RUN_TEST(test_pipeline_wifi_same_chain);
  RUN_TEST(test_pipeline_wifi_confirmation_blocks_output);
  RUN_TEST(test_pipeline_properties_random);
  RUN_TEST(test_lock_switch_rules);
  RUN_TEST(test_lock_switch_pc_config_keeps_soft_lock);
  RUN_TEST(test_boot_combo_plan);
  RUN_TEST(test_boot_stuck_start_is_not_wifi_and_is_flagged);
  RUN_TEST(test_save_waits_for_quiet_between_hits);
  RUN_TEST(test_stuck_mask_frees_save_and_confirm);
  RUN_TEST(test_clock_ms_from_64_bits);
  RUN_TEST(test_screen_saver_long_timeouts);
  RUN_TEST(test_input_log_and_history_long_pause);
  RUN_TEST(test_wraparound_menu_hotkeys_confirm);
  RUN_TEST(test_hotkeys_every_binding);
  return UNITY_END();
}
