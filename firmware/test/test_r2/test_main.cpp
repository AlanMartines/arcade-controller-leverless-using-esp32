// Testes das partes puras da rodada 2 (protocolo 4 / formato v4):
// medição USB por sequência, gravação adiada, cópia A/B, piscadas, combos
// de boot com a trava, entrada presa, autoteste de curtos, modo alternar,
// registro do treino, regras por jogo (contra docs/regras.json), nomes.
// Rodar: pio test -e native
#include <unity.h>

#include <initializer_list>

#include <stdio.h>
#include <string.h>

#include <string>

#include "boot_gate.h"
#include "buttons.h"
#include "config.h"
#include "config_backup.h"
#include "conformity.h"
#include "feature.h"
#include "hotkeys.h"
#include "input_log.h"
#include "menu.h"
#include "report.h"
#include "ruleset.h"
#include "save_scheduler.h"
#include "short_test.h"
#include "status_blink.h"
#include "stuck_input.h"
#include "toggle.h"
#include "usb_timing.h"
#include "web_api.h"
#include "../test_vetores/json_mini.h"

using namespace btn;

void setUp() {}
void tearDown() {}

// ------------------------------------------------ medição por sequência ----

// R2-P1.1: a TinyUSB limpa BUSY antes da callback; o laço arma o N+1 e só
// depois chega a callback do N. A amostra do N+1 não pode sair com poucos µs.
void test_usb_timing_race_clear_busy_arm_old_callback() {
  UsbTiming t;
  t.reset();
  t.onArmed(1000, true, true);   // N: aperto visto na varredura de t=1000
  t.onArmed(1300, true, false);  // N+1 armado antes da callback do N (soltura)
  t.onComplete(1305, true);            // callback velha: é a do N
  TEST_ASSERT_EQUAL_UINT32(1, t.press().count());
  TEST_ASSERT_EQUAL_UINT32(305, t.press().max());  // 1305 - 1000, não 5 µs
  TEST_ASSERT_EQUAL_UINT32(0, t.release().count());
  t.onComplete(2300, true);  // conclusão real do N+1
  TEST_ASSERT_EQUAL_UINT32(1, t.release().count());
  TEST_ASSERT_EQUAL_UINT32(1000, t.release().max());
  TEST_ASSERT_EQUAL_UINT32(0, t.lost());
  // A forma antiga (uma marca só, consumida pela primeira callback) teria
  // registrado 1305 - 1300 = 5 µs para o N+1.
}

void test_usb_timing_unmeasured_reports_and_lost() {
  UsbTiming t;
  t.reset();
  t.onArmed(0, false, false);  // relatório sem mudança (medição contínua)
  t.onArmed(10, true, true);
  t.onComplete(500, true);  // é a do primeiro, não medido
  TEST_ASSERT_EQUAL_UINT32(0, t.press().count());
  t.onComplete(1010, true);
  TEST_ASSERT_EQUAL_UINT32(1, t.press().count());
  TEST_ASSERT_EQUAL_UINT32(1000, t.press().max());
  // Fila cheia: o mais velho é descartado e contado como perdido.
  for (uint32_t i = 0; i < UsbTiming::kPending + 2; ++i) t.onArmed(2000 + i, true, true);
  TEST_ASSERT_EQUAL_UINT32(2, t.lost());
  // Conclusões que pulam um envio medido (reset do barramento) também.
  UsbTiming u;
  u.reset();
  u.onArmed(0, true, true);
  u.onArmed(5, true, true);
  u.onArmed(9, true, true);
  // A-P2.13: conclusões a MAIS que envios (relatório de outro caminho).
  // Antes, com 2 conclusões a mais, toda amostra seguinte virava "perdida"
  // até o próximo reset (lost=5, press=0 na sonda da análise).
  u.reset();
  u.onArmed(0, true, true);  // seq 1
  u.onComplete(100, true);         // casa
  u.onComplete(110, true);
  u.onComplete(120, true);  // doneSeq 3 > armSeq 1
  for (uint32_t i = 0; i < 5; ++i) {
    u.onArmed(1000 + 1000 * i, true, true);
    u.onComplete(1250 + 1000 * i, true);
  }
  TEST_ASSERT_EQUAL_UINT32(6, u.press().count());
  TEST_ASSERT_EQUAL_UINT32(0, u.lost());
  TEST_ASSERT_EQUAL_UINT32(250, u.press().max());
  // Conclusão antes de o laço anotar o envio seguinte (a corrida da TinyUSB):
  // armou 2 (medido) e 3 (não medido); conclusões 2 e 3 em ordem.
  u.onArmed(7000, true, false);
  u.onArmed(7001, false, false);
  u.onComplete(7400, true);
  u.onComplete(7500, true);
  TEST_ASSERT_EQUAL_UINT32(1, u.release().count());
  TEST_ASSERT_EQUAL_UINT32(400, u.release().max());
  // reset() zera a cada montagem.
  u.reset();
  TEST_ASSERT_EQUAL_UINT32(0, u.armSeq());
  TEST_ASSERT_EQUAL_UINT32(0, u.press().count());
}

void test_usb_timing_isr_and_polling() {
  UsbTiming t;
  t.reset();
  uint32_t now = 100;
  for (int i = 0; i < 2001; ++i) {  // 1 kHz por pouco mais de 2 s
    t.onArmed(now - 200, i == 5, true);
    TEST_ASSERT_TRUE(t.onHookXfer(now));  // sem SETUP: o pino inverte
    t.onComplete(now + 30, true);  // a tarefa usbd roda 30 µs depois da ISR
    now += 1000;
  }
  TEST_ASSERT_EQUAL_UINT32(2001, t.isrToTask().count());
  TEST_ASSERT_EQUAL_UINT32(30, t.isrToTask().max());
  TEST_ASSERT_EQUAL_UINT32(2000, t.pollInterval().count());
  TEST_ASSERT_EQUAL_UINT32(1000, t.pollInterval().max());
  TEST_ASSERT_EQUAL_UINT32(1000, t.pollsPerSecond());
  TEST_ASSERT_EQUAL_UINT32(1, t.press().count());
  TEST_ASSERT_EQUAL_UINT32(230, t.press().max());
  // Sem o gancho da ISR: nada de amostra ISR -> tarefa.
  UsbTiming u;
  u.reset();
  u.onArmed(0, false, false);
  u.onComplete(10, true);
  TEST_ASSERT_EQUAL_UINT32(0, u.isrToTask().count());
}

// ------------------------------------------------------ gravação adiada ----
void test_save_scheduler_rules() {
  SaveScheduler s;
  TEST_ASSERT_FALSE(s.due(0, 0, false, false));
  s.request(1000);
  TEST_ASSERT_TRUE(s.pending());
  TEST_ASSERT_FALSE(s.due(2000, 0, false, false));  // 1 s: cedo
  TEST_ASSERT_FALSE(s.due(2600, B1, false, false));  // botão apertado
  TEST_ASSERT_FALSE(s.due(2600, 0, true, false));   // confirmação ativa
  TEST_ASSERT_TRUE(s.due(2500, 0, false, false));
  TEST_ASSERT_TRUE(s.due(1001, B1, true, true));    // USB suspensa: na hora
  s.request(2400);  // mudou de novo: reinicia a espera
  TEST_ASSERT_FALSE(s.due(2600, 0, false, false));
  TEST_ASSERT_TRUE(s.due(3900, 0, false, false));
  s.done();
  TEST_ASSERT_FALSE(s.pending());
  TEST_ASSERT_FALSE(s.due(9000, 0, false, true));
  s.recordStall(300);
  s.recordStall(120);
  TEST_ASSERT_EQUAL_UINT32(300, s.maxStallUs());
  s.resetStall();
  TEST_ASSERT_EQUAL_UINT32(0, s.maxStallUs());
}

// ----------------------------------------------------------- cópia A/B ----
void test_backup_crc_matches_zlib() {
  const uint8_t text[] = "123456789";
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926, cfgbackup::crc32(text, 9));  // valor de referência
  TEST_ASSERT_EQUAL_HEX32(cfgbackup::crc32(text, 9), cfgbackup::crc32(text + 4, 5, cfgbackup::crc32(text, 4)));
}

void test_backup_slots_alternate_and_restore() {
  using namespace cfgbackup;
  static uint8_t a[kSlotSize], b[kSlotSize];
  memset(a, 0xFF, sizeof(a));  // flash apagada
  memset(b, 0xFF, sizeof(b));
  SlotInfo sa = decodeSlot(a, sizeof(a)), sb = decodeSlot(b, sizeof(b));
  TEST_ASSERT_FALSE(sa.valid);
  TEST_ASSERT_EQUAL(-1, newestSlot(sa, sb));
  WritePlan w = planWrite(sa, sb);
  TEST_ASSERT_EQUAL_UINT8(0, w.slot);
  TEST_ASSERT_EQUAL_UINT32(1, w.seq);

  Config c1;
  c1.profiles[0].socd = SocdMode::LastWin;
  uint8_t blob[kConfigSize];
  encodeConfig(c1, blob);
  TEST_ASSERT_TRUE(needsWrite(sa, sb, blob, kConfigSize));
  TEST_ASSERT_EQUAL_UINT32(kHeaderSize + kConfigSize, encodeSlot(blob, kConfigSize, w.seq, a, sizeof(a)));
  sa = decodeSlot(a, sizeof(a));
  TEST_ASSERT_TRUE(sa.valid);
  TEST_ASSERT_EQUAL_UINT32(1, sa.seq);
  TEST_ASSERT_FALSE(needsWrite(sa, sb, blob, kConfigSize));  // igual: não grava
  w = planWrite(sa, sb);
  TEST_ASSERT_EQUAL_UINT8(1, w.slot);  // alterna
  TEST_ASSERT_EQUAL_UINT32(2, w.seq);

  Config c2 = c1;
  c2.active = 2;
  encodeConfig(c2, blob);
  TEST_ASSERT_TRUE(needsWrite(sa, sb, blob, kConfigSize));
  encodeSlot(blob, kConfigSize, w.seq, b, sizeof(b));
  sb = decodeSlot(b, sizeof(b));
  TEST_ASSERT_EQUAL(1, newestSlot(sa, sb));
  Config out;
  TEST_ASSERT_EQUAL(1, restore(sa, sb, out));
  TEST_ASSERT_TRUE(out == c2);

  // Queda de energia no meio da gravação do B: CRC errado, volta ao A.
  b[kHeaderSize + 10] ^= 0x01;
  sb = decodeSlot(b, sizeof(b));
  TEST_ASSERT_FALSE(sb.valid);
  TEST_ASSERT_EQUAL(0, restore(sa, sb, out));
  TEST_ASSERT_TRUE(out == c1);
  TEST_ASSERT_EQUAL_UINT8(1, planWrite(sa, sb).slot);  // regrava o B

  // B íntegro mas com carga que não decodifica: usa o A.
  uint8_t junk[8] = {0x04, 0xFF};
  encodeSlot(junk, sizeof(junk), 7, b, sizeof(b));
  sb = decodeSlot(b, sizeof(b));
  TEST_ASSERT_TRUE(sb.valid);
  TEST_ASSERT_EQUAL(0, restore(sa, sb, out));

  // Volta do contador de sequência: 0 é mais novo que 0xFFFFFFFF.
  encodeSlot(blob, kConfigSize, 0xFFFFFFFFu, a, sizeof(a));
  encodeSlot(blob, kConfigSize, 0, b, sizeof(b));
  TEST_ASSERT_EQUAL(1, newestSlot(decodeSlot(a, sizeof(a)), decodeSlot(b, sizeof(b))));

  // Entradas ruins.
  TEST_ASSERT_EQUAL_UINT32(0, encodeSlot(blob, kMaxPayload + 1, 1, a, sizeof(a)));
  TEST_ASSERT_EQUAL_UINT32(0, encodeSlot(blob, kConfigSize, 1, a, 20));
  TEST_ASSERT_FALSE(decodeSlot(a, 10).valid);
  TEST_ASSERT_FALSE(decodeSlot(nullptr, 100).valid);
  encodeSlot(blob, kConfigSize, 3, a, sizeof(a));
  TEST_ASSERT_FALSE(decodeSlot(a, kHeaderSize + kConfigSize - 1).valid);  // cortado
  a[8] = 0xFF;  // len enorme
  a[9] = 0xFF;
  TEST_ASSERT_FALSE(decodeSlot(a, sizeof(a)).valid);
  SlotInfo none;
  TEST_ASSERT_EQUAL(-1, restore(none, none, out));
}

// ------------------------------------------------------------ piscadas ----
void test_status_blink_sequences() {
  const BlinkPlan p = statusPlan(SocdMode::UpPriority, 2);
  TEST_ASSERT_EQUAL_UINT8(2, p.first);
  TEST_ASSERT_EQUAL(BlinkColor::Mode, p.firstColor);
  TEST_ASSERT_EQUAL_UINT8(3, p.second);
  // 2 piscadas (150 acesa, 150 apagada), pausa de 600, 3 brancas.
  TEST_ASSERT_EQUAL_UINT32(450 + 600 + 750, planDurationMs(p));
  TEST_ASSERT_EQUAL(BlinkColor::Mode, colorAt(p, 0));
  TEST_ASSERT_EQUAL(BlinkColor::Mode, colorAt(p, 149));
  TEST_ASSERT_EQUAL(BlinkColor::Off, colorAt(p, 150));
  TEST_ASSERT_EQUAL(BlinkColor::Mode, colorAt(p, 300));
  TEST_ASSERT_EQUAL(BlinkColor::Off, colorAt(p, 450));
  TEST_ASSERT_EQUAL(BlinkColor::Off, colorAt(p, 1049));
  TEST_ASSERT_EQUAL(BlinkColor::White, colorAt(p, 1050));
  TEST_ASSERT_EQUAL(BlinkColor::White, colorAt(p, 1050 + 600));
  TEST_ASSERT_EQUAL(BlinkColor::Off, colorAt(p, 1800));
  TEST_ASSERT_EQUAL(BlinkColor::Off, colorAt(p, 99999));
  // Contagem de piscadas brancas e do modo.
  auto count = [](const BlinkPlan& plan, BlinkColor c) {
    int n = 0;
    bool was = false;
    for (uint32_t t = 0; t < planDurationMs(plan) + 500; ++t) {
      const bool on = colorAt(plan, t) == c;
      if (on && !was) ++n;
      was = on;
    }
    return n;
  };
  const SocdMode modes[] = {SocdMode::Neutral, SocdMode::UpPriority, SocdMode::LastWin, SocdMode::FirstWin};
  for (uint8_t i = 0; i < 4; ++i) {
    for (uint8_t prof = 0; prof < 4; ++prof) {
      const BlinkPlan q = statusPlan(modes[i], prof);
      TEST_ASSERT_EQUAL(i + 1, count(q, BlinkColor::Mode));
      TEST_ASSERT_EQUAL(prof + 1, count(q, BlinkColor::White));
    }
  }
  const BlinkPlan by = statusPlan(SocdMode::Bypass, 0);
  TEST_ASSERT_EQUAL(BlinkColor::Magenta, by.firstColor);
  TEST_ASSERT_EQUAL(3, count(by, BlinkColor::Magenta));
  TEST_ASSERT_EQUAL(1, count(by, BlinkColor::White));
  const BlinkPlan pl = countPlan(4);
  TEST_ASSERT_EQUAL(4, count(pl, BlinkColor::White));
  TEST_ASSERT_EQUAL_UINT32(1050, planDurationMs(pl));
  TEST_ASSERT_EQUAL_UINT32(0, planDurationMs(countPlan(0)));
  TEST_ASSERT_EQUAL(BlinkColor::Off, colorAt(countPlan(0), 0));
  // A-P2.46: aviso de regra = 6 piscadas brancas rápidas no fim; sem aviso
  // (ou só TOGGLE_ATIVO) o plano não muda.
  const BlinkPlan ok = statusPlan(SocdMode::Neutral, 1, conformity::kToggleActive);
  TEST_ASSERT_EQUAL(0, ok.warn);
  TEST_ASSERT_EQUAL_UINT32(planDurationMs(statusPlan(SocdMode::Neutral, 1)), planDurationMs(ok));
  const BlinkPlan w = statusPlan(SocdMode::Neutral, 1, conformity::kFourWay);
  TEST_ASSERT_EQUAL(kWarnBlinks, w.warn);
  TEST_ASSERT_EQUAL(1, count(w, BlinkColor::Mode));
  TEST_ASSERT_EQUAL(2 + kWarnBlinks, count(w, BlinkColor::White));
  const uint32_t base = planDurationMs(statusPlan(SocdMode::Neutral, 1));
  TEST_ASSERT_EQUAL_UINT32(base + kBlinkPauseMs + kWarnBlinks * 100 - 50, planDurationMs(w));
  TEST_ASSERT_EQUAL(BlinkColor::Off, colorAt(w, base + kBlinkPauseMs - 1));
  TEST_ASSERT_EQUAL(BlinkColor::White, colorAt(w, base + kBlinkPauseMs));
  TEST_ASSERT_EQUAL(BlinkColor::Off, colorAt(w, base + kBlinkPauseMs + 50));
  TEST_ASSERT_EQUAL(BlinkColor::Off, colorAt(w, planDurationMs(w)));
  for (uint8_t f : {conformity::kSocdOutOfRule, conformity::kDuplicateDirection, conformity::kDuplicateAttack})
    TEST_ASSERT_TRUE(blinkWarns(f));
  TEST_ASSERT_FALSE(blinkWarns(conformity::kToggleActive | conformity::kDirectionAndLever));
  BlinkPlan only;  // só o grupo de aviso
  only.warn = 2;
  TEST_ASSERT_EQUAL(BlinkColor::White, colorAt(only, 0));
  TEST_ASSERT_EQUAL_UINT32(150, planDurationMs(only));
}

// ------------------------------------------------------- combos de boot ----
void test_boot_gate_unlocked_needs_release_within_5s() {
  BootComboGate g;
  g.begin(0, false, 0);
  TEST_ASSERT_EQUAL(BootGateResult::Ignore, g.result());  // nada segurado
  g.begin(B2, false, 0);
  TEST_ASSERT_EQUAL(BootGateResult::Waiting, g.update(B2, 100000));
  TEST_ASSERT_TRUE(g.holdReached(100000));  // sem trava não há tempo mínimo
  TEST_ASSERT_EQUAL(BootGateResult::Apply, g.update(0, 200000));
  TEST_ASSERT_EQUAL(BootGateResult::Apply, g.update(B3, 300000));  // fica decidido
  // Soltando aos poucos.
  g.begin(S2 | LEFT, false, 0);
  TEST_ASSERT_EQUAL(BootGateResult::Waiting, g.update(S2, 100000));
  TEST_ASSERT_EQUAL(BootGateResult::Apply, g.update(0, 4900000));
  // Preso (curto com o GND): passou de 5 s.
  g.begin(S1 | S2 | A1, false, 0);
  TEST_ASSERT_EQUAL(BootGateResult::Waiting, g.update(S1 | S2 | A1, 4000000));
  TEST_ASSERT_EQUAL(BootGateResult::Ignore, g.update(S1 | S2 | A1, 5000001));
  // Outro botão no meio: cancela.
  g.begin(B1, false, 0);
  TEST_ASSERT_EQUAL(BootGateResult::Ignore, g.update(B1 | B4, 1000));
}

void test_boot_gate_locked_needs_hold() {
  BootComboGate g;
  g.begin(B2, true, 0);  // dedo apoiado no B2 ao conectar no evento
  TEST_ASSERT_FALSE(g.holdReached(1000000));
  TEST_ASSERT_EQUAL(BootGateResult::Waiting, g.update(B2, 1000000));
  TEST_ASSERT_EQUAL(BootGateResult::Ignore, g.update(0, 1100000));  // soltou cedo
  g.begin(B2, true, 0);
  TEST_ASSERT_EQUAL(BootGateResult::Waiting, g.update(B2, 1500000));
  TEST_ASSERT_TRUE(g.holdReached(1500000));
  TEST_ASSERT_EQUAL(BootGateResult::Apply, g.update(0, 2000000));
  // O tempo segurado para quando começa a soltar.
  g.begin(B1 | B2, true, 0);
  g.update(B1 | B2, 1000000);
  TEST_ASSERT_EQUAL(BootGateResult::Waiting, g.update(B1, 1200000));
  TEST_ASSERT_FALSE(g.holdReached(3000000));
  TEST_ASSERT_EQUAL(BootGateResult::Ignore, g.update(0, 3000000));
}

// -------------------------------------------------------- entrada presa ----
void test_stuck_input_since_boot_and_idle() {
  StuckInputDetector d;
  d.begin(DOWN | B2, B2, 0);  // B2 era combo; ↓ não
  d.update(DOWN | B2, 4000);
  TEST_ASSERT_EQUAL_HEX32(0, d.mask());
  d.update(DOWN | B2, 5000);
  TEST_ASSERT_EQUAL_HEX32(DOWN, d.mask());
  TEST_ASSERT_EQUAL(StuckReason::SinceBoot, d.reason());
  d.update(B2, 5010);  // soltou: o aviso some e não volta
  TEST_ASSERT_EQUAL_HEX32(0, d.mask());
  d.update(DOWN | B2, 6000);
  TEST_ASSERT_EQUAL_HEX32(0, d.mask());
  TEST_ASSERT_EQUAL(StuckReason::None, d.reason());
  // ↓ e B2 sem mudança por 10 min.
  d.update(DOWN | B2, 6000 + kStuckIdleMs - 1000);
  TEST_ASSERT_EQUAL_HEX32(B2, d.mask());  // B2 sem mudança desde 5010 - 0
  d.update(DOWN | B2, 6000 + kStuckIdleMs);
  TEST_ASSERT_EQUAL_HEX32(DOWN | B2, d.mask());
  TEST_ASSERT_EQUAL(StuckReason::NoChange, d.reason());
  d.update(DOWN, 6000 + kStuckIdleMs + 10);  // soltou o B2
  TEST_ASSERT_EQUAL_HEX32(DOWN, d.mask());
  // Sem begin(): começa na primeira leitura.
  StuckInputDetector e;
  e.update(A1, 100);
  e.update(A1, 5200);
  TEST_ASSERT_EQUAL_HEX32(A1, e.mask());
  // Botão sem pino (bit 17+) é ignorado.
  StuckInputDetector f;
  f.begin(1u << 20, 0, 0);
  f.update(1u << 20, 9000);
  TEST_ASSERT_EQUAL_HEX32(0, f.mask());
}

void test_idle_ticker() {
  IdleTicker t(1000);
  TEST_ASSERT_FALSE(t.due(0, false));
  TEST_ASSERT_TRUE(t.due(10, true));
  TEST_ASSERT_FALSE(t.due(500, true));
  TEST_ASSERT_FALSE(t.due(1200, false));
  TEST_ASSERT_TRUE(t.due(1200, true));
}

// --------------------------------------------------- autoteste de curtos ----
void test_short_test_interpretation() {
  uint32_t fell[kShortTestPins] = {};
  const uint32_t all = (1u << kShortTestPins) - 1;
  ShortTestResult r = interpretShortTest(fell, all, 0);
  TEST_ASSERT_EQUAL(ShortTestState::Ok, r.state);
  TEST_ASSERT_EQUAL_UINT8(0, r.pairs);
  TEST_ASSERT_EQUAL_UINT8(0xFF, r.firstA);
  // B1 (bit 4) em curto com B2 (bit 5), visto dos dois lados: um par só.
  // O próprio pino levado a 0 não conta.
  fell[4] = B1 | B2;
  fell[5] = B2 | B1;
  // Só um lado vê o curto de ↑ com A1 (bit 16).
  fell[16] = UP;
  r = interpretShortTest(fell, all, 0);
  TEST_ASSERT_EQUAL(ShortTestState::Shorted, r.state);
  TEST_ASSERT_EQUAL_UINT8(2, r.pairs);
  TEST_ASSERT_EQUAL_HEX32(B1 | B2 | UP | A1, r.shorted);
  TEST_ASSERT_EQUAL_UINT8(0, r.firstA);  // ↑-A1 vem primeiro (menor a)
  TEST_ASSERT_EQUAL_UINT8(16, r.firstB);
  // Apertado durante o teste (já baixo): não dá para testar, nem acusa.
  r = interpretShortTest(fell, all, B2);
  TEST_ASSERT_EQUAL_HEX32(B2, r.untested);
  TEST_ASSERT_EQUAL_UINT8(1, r.pairs);
  // Só os pedidos são olhados.
  r = interpretShortTest(fell, B3, 0);
  TEST_ASSERT_EQUAL(ShortTestState::Ok, r.state);
  r = interpretShortTest(fell, B3, B3);
  TEST_ASSERT_EQUAL(ShortTestState::Untestable, r.state);
  r = interpretShortTest(nullptr, all, 0);
  TEST_ASSERT_EQUAL(ShortTestState::Untestable, r.state);
}

// ---------------------------------------------------------- alternar ----
void test_toggle_filter() {
  ToggleFilter f;
  const uint32_t mask = B1 | L3;
  TEST_ASSERT_EQUAL_HEX32(B1, f.apply(B1, mask));       // aperta: liga
  TEST_ASSERT_EQUAL_HEX32(B1, f.apply(0, mask));        // solta: continua
  TEST_ASSERT_EQUAL_HEX32(B1 | B2, f.apply(B2, mask));  // B2 normal
  TEST_ASSERT_EQUAL_HEX32(0, f.apply(B1, mask));        // aperta de novo: desliga
  TEST_ASSERT_EQUAL_HEX32(0, f.apply(0, mask));
  f.apply(L3, mask);
  TEST_ASSERT_EQUAL_HEX32(L3, f.latched());
  TEST_ASSERT_EQUAL_HEX32(0, f.apply(0, B1));  // L3 saiu da máscara: solta
  f.apply(B1, mask);
  f.reset();
  TEST_ASSERT_EQUAL_HEX32(0, f.apply(0, mask));
  // Com a trava, a máscara efetiva é 0 (o aviso continua).
  Config c;
  c.profiles[0].toggleMask = B1;
  TEST_ASSERT_EQUAL_HEX32(B1, effectiveToggleMask(c));
  c.lockMenu = true;
  TEST_ASSERT_EQUAL_HEX32(0, effectiveToggleMask(c));
  TEST_ASSERT_TRUE(conformityFlags(c.profiles[0]) & conformity::kToggleActive);
}

// -------------------------------------------------- registro do treino ----
void test_input_log_and_history_report() {
  InputLog log;
  log.update(0, 1000);
  TEST_ASSERT_EQUAL_UINT8(0, log.size());
  log.update(DOWN, 2000);
  log.update(DOWN, 2500);  // sem mudança
  log.update(DOWN | RIGHT, 2600);
  log.update(RIGHT | B1, 2700);
  log.update(0, 30000000);
  TEST_ASSERT_EQUAL_UINT8(4, log.size());
  TEST_ASSERT_EQUAL_UINT16(4, log.revision());
  TEST_ASSERT_EQUAL_HEX32(0, log.maskAt(0));
  TEST_ASSERT_EQUAL_UINT32(30000000 - 2700, log.dtAt(0));
  TEST_ASSERT_EQUAL_HEX32(RIGHT | B1, log.maskAt(1));
  TEST_ASSERT_EQUAL_UINT32(100, log.dtAt(1));
  TEST_ASSERT_EQUAL_HEX32(DOWN, log.maskAt(3));
  TEST_ASSERT_EQUAL_UINT32(1000, log.dtAt(3));
  TEST_ASSERT_EQUAL_UINT32(0, log.maskAt(9));
  feature::History h;
  log.fill(h);
  uint8_t b[feature::kHistorySize];
  feature::encodeHistory(h, b);
  TEST_ASSERT_EQUAL_HEX8(4, b[0]);
  TEST_ASSERT_EQUAL_HEX8(4, b[2]);
  TEST_ASSERT_EQUAL_HEX8(0xFF, b[6]);  // dt de 29,997 s satura em 0xFFFFFF
  TEST_ASSERT_EQUAL_HEX8(0xFF, b[8]);
  TEST_ASSERT_EQUAL_HEX8(static_cast<uint8_t>(RIGHT | B1), b[9]);
  for (int i = 0; i < 20; ++i) log.update(i % 2 ? B2 : 0, 40000000 + i);
  TEST_ASSERT_EQUAL_UINT8(InputLog::kSize, log.size());
  log.clear();
  TEST_ASSERT_EQUAL_UINT8(0, log.size());
}

// -------------------------------------------------------- regras / nomes ----
void test_ruleset_table() {
  TEST_ASSERT_TRUE(socdAllowedBy(TargetGame::SF6, SocdMode::Neutral));
  TEST_ASSERT_FALSE(socdAllowedBy(TargetGame::SF6, SocdMode::Bypass));
  TEST_ASSERT_FALSE(socdAllowedBy(TargetGame::SF6, SocdMode::UpPriority));
  TEST_ASSERT_FALSE(fourWayAllowedBy(TargetGame::SF6));
  TEST_ASSERT_TRUE(socdAllowedBy(TargetGame::Tekken8, SocdMode::UpPriority));
  TEST_ASSERT_FALSE(socdAllowedBy(TargetGame::Tekken8, SocdMode::Neutral));
  TEST_ASSERT_FALSE(socdAllowedBy(TargetGame::FatalFury, SocdMode::UpPriority));
  TEST_ASSERT_TRUE(socdAllowedBy(TargetGame::FatalFury, SocdMode::Bypass));
  TEST_ASSERT_FALSE(socdAllowedBy(TargetGame::EvoOther, SocdMode::Bypass));
  TEST_ASSERT_TRUE(socdAllowedBy(TargetGame::SnkOther, SocdMode::UpPriority));
  TEST_ASSERT_FALSE(fourWayAllowedBy(TargetGame::FatalFury));  // SNK, item 7
  TEST_ASSERT_FALSE(fourWayAllowedBy(TargetGame::SnkOther));
  TEST_ASSERT_TRUE(fourWayAllowedBy(TargetGame::Tekken8));
  TEST_ASSERT_FALSE(socdAllowedBy(TargetGame::TwoXKO, SocdMode::LastWin));
  for (uint8_t m = 0; m <= static_cast<uint8_t>(kLastSocdMode); ++m)
    TEST_ASSERT_TRUE(socdAllowedBy(TargetGame::Free, static_cast<SocdMode>(m)));
  TEST_ASSERT_FALSE(socdAllowedBy(TargetGame::Free, static_cast<SocdMode>(5)));
  TEST_ASSERT_EQUAL_STRING("Livre", ruleFor(static_cast<TargetGame>(99)).name);
  // O padrão de fábrica (Neutro, Livre) não gera aviso nenhum.
  TEST_ASSERT_EQUAL_HEX8(0, conformityFlags(Profile{}));
  Profile p;
  p.targetGame = TargetGame::Tekken8;
  TEST_ASSERT_EQUAL_HEX8(conformity::kSocdOutOfRule, conformityFlags(p));
  TEST_ASSERT_EQUAL_STRING("SOCD x REGRA", conformityShortText(conformityFlags(p)));
  // A-P3.37: 4 direções só avisa quando o jogo-alvo proíbe.
  p = Profile{};
  p.fourWay = true;
  TEST_ASSERT_EQUAL_HEX8(0, conformityFlags(p));  // Livre aceita
  for (uint8_t g = 0; g < kTargetGames; ++g) {
    p.targetGame = static_cast<TargetGame>(g);
    p.socd = SocdMode::Neutral;
    if (!socdAllowedBy(p.targetGame, p.socd)) p.socd = SocdMode::UpPriority;
    const bool warn = (conformityFlags(p) & conformity::kFourWay) != 0;
    TEST_ASSERT_EQUAL(!fourWayAllowedBy(p.targetGame), warn);
  }
  p.targetGame = TargetGame::SF6;
  p.socd = SocdMode::Neutral;
  TEST_ASSERT_EQUAL_STRING("4 DIRECOES", conformityShortText(conformityFlags(p)));
  p.fourWay = false;
  TEST_ASSERT_EQUAL_HEX8(0, conformityFlags(p));
  TEST_ASSERT_EQUAL_STRING("MODO_4_DIRECOES", conformityCode(conformity::kFourWay));
  TEST_ASSERT_EQUAL_STRING("TOGGLE_ATIVO", conformityCode(conformity::kToggleActive));
  TEST_ASSERT_EQUAL_STRING("ALTERNAR", conformityShortText(conformity::kToggleActive));
  TEST_ASSERT_NULL(conformityCode(1u << 6));
  p = Profile{};
  p.remap[0] = 14;  // ↑ vira L3: L3 duplicado com o L3 físico
  TEST_ASSERT_TRUE(conformityFlags(p) & conformity::kDuplicateAttack);
}

// docs/regras.json (DOCA) tem de bater com ruleset.h. Campos: id, nome,
// socd_permitidos[] (números do SocdMode ou textos), quatro_direcoes, fonte,
// data.
int socdFromJson(const Json& v) {
  if (v.type == Json::Num) return static_cast<int>(v.n);
  std::string s;
  for (char c : v.s) s += static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
  if (s == "neutro" || s == "neutral") return 1;
  if (s == "cima" || s == "cima_prioritario" || s == "cima prioritário" || s == "up" ||
      s == "up_priority" || s == "uppriority")
    return 0;
  if (s == "ultima" || s == "ultima_vence" || s == "última vence" || s == "last" || s == "last_win" ||
      s == "lastwin")
    return 2;
  if (s == "primeira" || s == "primeira_vence" || s == "primeira vence" || s == "first" ||
      s == "first_win" || s == "firstwin")
    return 3;
  if (s == "bypass") return 4;
  return -1;
}

void test_ruleset_matches_docs_regras_json() {
  std::string here = __FILE__;
  here = here.substr(0, here.find_last_of('/') + 1);
  const std::string paths[] = {"../docs/regras.json", here + "../../../docs/regras.json", "docs/regras.json"};
  std::string text;
  bool found = false;
  for (const auto& p : paths)
    if (readFile(p.c_str(), text)) {
      found = true;
      break;
    }
  // A-P3.38: sem o arquivo o teste FALHA (antes era ignorado em silêncio e
  // mover o arquivo desligava a conferência com o CI verde).
  if (!found) TEST_FAIL_MESSAGE("docs/regras.json não encontrado (procure nos caminhos acima)");
  Json doc;
  TEST_ASSERT_TRUE_MESSAGE(JsonParser(text).parse(doc), "docs/regras.json inválido");
  const Json& list = doc.type == Json::Arr ? doc : (doc.has("regras") ? doc["regras"] : doc["jogos"]);
  TEST_ASSERT_EQUAL_MESSAGE(kTargetGames, list.size(), "nº de jogos-alvo");
  for (const auto& e : list.a) {
    const long long id = e["id"].num();
    TEST_ASSERT_TRUE(id >= 0 && id < kTargetGames);
    const GameRule& r = kRules[id];
    uint8_t mask = 0;
    for (const auto& s : e["socd_permitidos"].a) {
      const int m = socdFromJson(s);
      TEST_ASSERT_TRUE_MESSAGE(m >= 0, "modo SOCD desconhecido em docs/regras.json");
      mask |= static_cast<uint8_t>(1u << m);
    }
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(r.socdAllowed, mask, r.name);
    TEST_ASSERT_EQUAL_MESSAGE(r.fourWayAllowed, e["quatro_direcoes"].num() != 0, r.name);
  }
}

void test_names_and_v4_fields() {
  char n[kProfileNameSize];
  TEST_ASSERT_TRUE(setName(n, sizeof(n), "Tekken 8", false));
  TEST_ASSERT_EQUAL_STRING("Tekken 8", n);
  TEST_ASSERT_TRUE(isValidName(n, sizeof(n), false));
  TEST_ASSERT_FALSE(setName(n, sizeof(n), "12345678901X", false));  // 12 letras: não cabe
  TEST_ASSERT_EQUAL_STRING("Tekken 8", n);  // intacto
  TEST_ASSERT_TRUE(setName(n, sizeof(n), "12345678901", false));
  TEST_ASSERT_FALSE(setName(n, sizeof(n), "", false));
  TEST_ASSERT_FALSE(setName(n, sizeof(n), "tab\there", false));
  TEST_ASSERT_FALSE(setName(n, sizeof(n), "\xC3\xA9", false));  // "é" em UTF-8
  TEST_ASSERT_FALSE(setName(nullptr, 4, "a", false));
  TEST_ASSERT_FALSE(setName(n, sizeof(n), nullptr, false));
  char big[40];
  TEST_ASSERT_FALSE(setName(big, sizeof(big), "a", false));  // maior que o suportado
  char u[kUsbNameSize];
  TEST_ASSERT_TRUE(setName(u, sizeof(u), "", true));
  TEST_ASSERT_TRUE(isValidName(u, sizeof(u), true));
  TEST_ASSERT_FALSE(isValidName(u, sizeof(u), false));
  TEST_ASSERT_FALSE(isValidName(nullptr, 4, true));
  TEST_ASSERT_FALSE(isValidName(u, 0, true));

  Config c;
  TEST_ASSERT_EQUAL_STRING("Perfil 1", c.profiles[0].name);
  TEST_ASSERT_EQUAL_STRING("Perfil 4", c.profiles[3].name);
  TEST_ASSERT_TRUE(isValid(c));
  c.profiles[0].enabled = false;  // ativo desativado
  TEST_ASSERT_FALSE(isValid(c));
  c.active = 1;
  TEST_ASSERT_TRUE(isValid(c));
  c.profiles[2].targetGame = static_cast<TargetGame>(kTargetGames);
  TEST_ASSERT_FALSE(isValid(c));
  c.profiles[2].targetGame = TargetGame::SF6;
  c.profiles[2].toggleMask = CAPTURE;  // só botões físicos
  TEST_ASSERT_FALSE(isValid(c));
  c.profiles[2].toggleMask = B1;
  c.usbName[0] = 0x7F;
  TEST_ASSERT_FALSE(isValid(c));
  c.usbName[0] = 0;
  TEST_ASSERT_TRUE(isValid(c));
  // Modos novos e o reservado.
  for (uint8_t m = 0; m <= 9; ++m) {
    c.mode = static_cast<InputMode>(m);
    TEST_ASSERT_TRUE(isValid(c));
    TEST_ASSERT_EQUAL(m >= 4, isRetroMode(c.mode));
  }
  c.mode = InputMode::XInputComposite;
  TEST_ASSERT_FALSE(isValid(c));
  TEST_ASSERT_EQUAL_STRING("XINPUT+CFG", modeName(c.mode));
  TEST_ASSERT_EQUAL_STRING("ASTRO MINI", modeName(InputMode::AstroCityMini));

  // Roundtrip completo do v4 e decodeProfile com v3/v2.
  Config d;
  d.mode = InputMode::NeoGeoMini;
  d.wifiDisabled = true;
  d.xinputFull = true;
  TEST_ASSERT_TRUE(setName(d.usbName, sizeof(d.usbName), "Stick do Ze", true));
  TEST_ASSERT_TRUE(setName(d.profiles[3].name, kProfileNameSize, "Z \"\\", false));
  d.profiles[3].enabled = false;
  d.profiles[1].toggleMask = B1 | A1;
  d.profiles[1].targetGame = TargetGame::FatalFury;
  uint8_t blob[kConfigSize];
  encodeConfig(d, blob);
  Config e;
  TEST_ASSERT_TRUE(decodeConfig(blob, sizeof(blob), e));
  TEST_ASSERT_TRUE(e == d);
  TEST_ASSERT_FALSE(e != d);
  e.profiles[3].name[0] = 'Y';
  TEST_ASSERT_TRUE(e != d);
  uint8_t pv3[kProfileSizeV3];
  encodeProfile(d.profiles[1], blob);
  memcpy(pv3, blob, kProfileSizeV3);
  Profile q = defaultProfile(1);
  TEST_ASSERT_TRUE(decodeProfile(pv3, kProfileSizeV3, q));
  TEST_ASSERT_EQUAL_UINT32(0, q.toggleMask);  // o v3 não tem: fica o de `q`
  TEST_ASSERT_EQUAL_STRING("Perfil 2", q.name);
  TEST_ASSERT_FALSE(decodeProfile(blob, kProfileSizeV3 + 1, q));  // tamanho estranho
}

void test_next_enabled_profile_and_hotkeys_skip() {
  Config c;
  c.profiles[1].enabled = false;
  c.profiles[2].enabled = false;
  TEST_ASSERT_EQUAL_UINT8(3, nextEnabledProfile(c, 0, +1));
  TEST_ASSERT_EQUAL_UINT8(0, nextEnabledProfile(c, 3, +1));
  TEST_ASSERT_EQUAL_UINT8(3, nextEnabledProfile(c, 0, -1));
  TEST_ASSERT_EQUAL_UINT8(0, nextEnabledProfile(c, 9, +1));
  Config only;
  for (uint8_t i = 1; i < kProfiles; ++i) only.profiles[i].enabled = false;
  TEST_ASSERT_EQUAL_UINT8(0, nextEnabledProfile(only, 0, +1));
  // Atalho para perfil desativado: nada muda.
  TEST_ASSERT_FALSE(applyAction(Action::Profile2, c));
  TEST_ASSERT_EQUAL_UINT8(0, c.active);
  TEST_ASSERT_TRUE(applyAction(Action::Profile4, c));
  TEST_ASSERT_EQUAL_UINT8(3, c.active);
  TEST_ASSERT_FALSE(applyAction(Action::ShowStatus, c));
}

void test_hotkeys_status_gesture() {
  Hotkeys h;
  Config c;
  Action a;
  uint32_t out = h.process(S1 | A1, 0, c, a);
  TEST_ASSERT_EQUAL_HEX32(S1 | A1, out);  // sem trava, vai para o jogo
  TEST_ASSERT_EQUAL(Action::None, a);
  h.process(S1 | A1, kStatusHoldUs - 1, c, a);
  TEST_ASSERT_EQUAL(Action::None, a);
  h.process(S1 | A1, kStatusHoldUs, c, a);
  TEST_ASSERT_EQUAL(Action::ShowStatus, a);
  h.process(S1 | A1, kStatusHoldUs + 500000, c, a);  // uma vez por aperto
  TEST_ASSERT_EQUAL(Action::None, a);
  h.process(0, kStatusHoldUs + 600000, c, a);
  // Com a trava: também vale, e S1+S2+A1 não vira consulta.
  c.lockMenu = true;
  uint32_t t = 10000000;
  h.process(0, t, c, a);
  h.process(S1 | A1, t, c, a);
  h.process(S1 | A1, t + kStatusHoldUs, c, a);
  TEST_ASSERT_EQUAL(Action::ShowStatus, a);
  h.process(0, t + kStatusHoldUs + 1, c, a);
  t += 5000000;
  h.process(S1 | S2 | A1, t, c, a);
  h.process(S1 | S2 | A1, t + kStatusHoldUs, c, a);
  TEST_ASSERT_EQUAL(Action::Unlock, a);
  // Camada (S1+S2) com A1 e depois soltar S2: recomeça a contar.
  Hotkeys k;
  Config d;
  k.process(S1 | A1, 0, d, a);
  k.process(S1 | S2 | A1, 1000000, d, a);
  k.process(S1 | A1, 1500000, d, a);
  TEST_ASSERT_EQUAL(Action::None, a);
  k.process(S1 | A1, 2600000, d, a);
  TEST_ASSERT_EQUAL(Action::None, a);
  k.process(S1 | A1, 3500000, d, a);
  TEST_ASSERT_EQUAL(Action::ShowStatus, a);
}

void test_menu_skips_disabled_profile_and_shows_name() {
  Menu m;
  Config c;
  c.profiles[1].enabled = false;
  TEST_ASSERT_TRUE(setName(c.profiles[2].name, kProfileNameSize, "treino abc", false));
  MenuCommand cmd;
  uint32_t t = 0;
  m.process(S1 | S2, t, c, cmd);
  t += kMenuHoldUs;
  m.process(S1 | S2, t, c, cmd);
  m.process(0, t += 1000, c, cmd);
  TEST_ASSERT_TRUE(m.isOpen());
  m.process(RIGHT, t += 1000, c, cmd);  // PERFIL: 1 -> 3 (2 desativado)
  m.process(0, t += 1000, c, cmd);
  TEST_ASSERT_EQUAL_UINT8(2, c.active);
  MenuView v;
  m.render(c, MenuInfo{}, v);
  TEST_ASSERT_EQUAL_STRING("PERFIL    P3 TREINO A", v.line[1]);
}

namespace {
uint32_t menuOpen(Menu& m, Config& c, uint32_t t = 1000) {
  MenuCommand cmd;
  m.process(S1 | S2, t, c, cmd);
  m.process(S1 | S2, t + kMenuHoldUs, c, cmd);
  m.process(0, t + kMenuHoldUs + 1000, c, cmd);
  return t + kMenuHoldUs + 2000;
}
uint32_t menuTap(Menu& m, Config& c, uint32_t b, uint32_t t, MenuCommand* last = nullptr) {
  MenuCommand cmd;
  m.process(b, t, c, cmd);
  if (last) *last = cmd;
  m.process(0, t + 1000, c, cmd);
  return t + 2000;
}
uint32_t menuGo(Menu& m, Config& c, int n, uint32_t t) {
  for (int i = 0; i < n; ++i) t = menuTap(m, c, DOWN, t);
  return t;
}
const char* menuLine(const Menu& m, const Config& c, const MenuInfo& info = MenuInfo{}) {
  static MenuView v;
  m.render(c, info, v);
  for (uint8_t r = 0; r < kMenuLines; ++r) TEST_ASSERT_TRUE(strlen(v.line[r]) <= kMenuCols);
  return v.highlight >= 0 ? v.line[v.highlight] : "";
}
}  // namespace

// Itens novos do menu: jogo-alvo, alternar, XInput completo, sem rádio,
// perfis ativados, autoteste e Sobre.
void test_menu_r2_items() {
  Menu m;
  Config c;
  c.profile().toggleMask = B1 | B2;
  uint32_t t = menuOpen(m, c);
  t = menuGo(m, c, 4, t);  // JOGO
  TEST_ASSERT_EQUAL_STRING("JOGO            LIVRE", menuLine(m, c));
  t = menuTap(m, c, RIGHT, t);
  TEST_ASSERT_EQUAL(TargetGame::SF6, c.profile().targetGame);
  t = menuTap(m, c, LEFT, t);
  t = menuTap(m, c, LEFT, t);  // dá a volta
  TEST_ASSERT_EQUAL(TargetGame::SnkOther, c.profile().targetGame);
  TEST_ASSERT_EQUAL_STRING("JOGO       OUTROS SNK", menuLine(m, c));
  for (uint8_t g = 0; g < kTargetGames; ++g)
    TEST_ASSERT_TRUE(strlen(targetGameName(static_cast<TargetGame>(g))) <= 11);
  TEST_ASSERT_EQUAL_STRING("?", targetGameName(static_cast<TargetGame>(99)));
  t = menuTap(m, c, DOWN, t);  // ALTERNAR
  TEST_ASSERT_EQUAL_STRING("ALTERNAR  2, B1 LIMPA", menuLine(m, c));
  t = menuTap(m, c, B1, t);
  TEST_ASSERT_EQUAL_HEX32(0, c.profile().toggleMask);
  TEST_ASSERT_EQUAL_STRING("ALTERNAR       NENHUM", menuLine(m, c));
  t = menuGo(m, c, 6, t);  // XINPUT COMPLETO (11)
  TEST_ASSERT_EQUAL_STRING("XINPUT COMPLETO   NAO", menuLine(m, c));
  t = menuTap(m, c, RIGHT, t);
  TEST_ASSERT_TRUE(c.xinputFull);
  MenuView v;
  m.render(c, MenuInfo{}, v);
  TEST_ASSERT_EQUAL_STRING("MENU REINICIA AO SAIR", v.line[0]);
  t = menuTap(m, c, LEFT, t);
  TEST_ASSERT_FALSE(c.xinputFull);
  t = menuGo(m, c, 6, t);  // SEM RADIO (17)
  t = menuTap(m, c, B1, t);
  TEST_ASSERT_TRUE(c.wifiDisabled);
  TEST_ASSERT_EQUAL_STRING("SEM RADIO         SIM", menuLine(m, c));

  // Perfis ativados: o ativo não desliga.
  t = menuTap(m, c, DOWN, t);  // PERFIS ATIVADOS (18)
  TEST_ASSERT_EQUAL_STRING("PERFIS ATIVADOS     >", menuLine(m, c));
  t = menuTap(m, c, B1, t);
  TEST_ASSERT_EQUAL_STRING("P1 PERFIL 1     ATIVO", menuLine(m, c));
  t = menuTap(m, c, B1, t);
  TEST_ASSERT_TRUE(c.profiles[0].enabled);
  t = menuTap(m, c, DOWN, t);
  t = menuTap(m, c, RIGHT, t);
  TEST_ASSERT_FALSE(c.profiles[1].enabled);
  TEST_ASSERT_EQUAL_STRING("P2 PERFIL 2       NAO", menuLine(m, c));
  t = menuTap(m, c, B1, t);
  TEST_ASSERT_TRUE(c.profiles[1].enabled);
  t = menuTap(m, c, UP, t);
  t = menuTap(m, c, UP, t);  // dá a volta: P4
  t = menuTap(m, c, LEFT, t);
  TEST_ASSERT_FALSE(c.profiles[3].enabled);
  TEST_ASSERT_TRUE(isValid(c));
  t = menuTap(m, c, B2, t);
  TEST_ASSERT_TRUE(m.isOpen());

  // Autoteste: pede ao firmware e mostra o resultado.
  t = menuGo(m, c, 4, t);  // AUTOTESTE (22)
  MenuCommand cmd;
  t = menuTap(m, c, B1, t, &cmd);
  TEST_ASSERT_EQUAL(MenuCommand::ShortTest, cmd);
  TEST_ASSERT_TRUE(m.showsTelemetry());
  MenuInfo info;
  info.shortTestPending = true;
  m.render(c, info, v);
  TEST_ASSERT_EQUAL_STRING("AUTOTESTE  B1 REPETE", v.line[0]);
  TEST_ASSERT_EQUAL_STRING("SOLTE OS BOTOES...", v.line[2]);
  ShortTestResult r;
  r.state = ShortTestState::Shorted;
  r.pairs = 1;
  r.firstA = 4;
  r.firstB = 5;
  r.untested = B3 | B4;
  info.shortTestPending = false;
  info.shortTest = &r;
  m.render(c, info, v);
  TEST_ASSERT_EQUAL_STRING("CURTO B1-B2", v.line[2]);
  TEST_ASSERT_EQUAL_STRING("1 PAR(ES)", v.line[3]);
  TEST_ASSERT_EQUAL_STRING("NAO TESTADOS 2", v.line[4]);
  for (ShortTestState st : {ShortTestState::Ok, ShortTestState::Untestable, ShortTestState::Refused}) {
    r.state = st;
    r.untested = 0;
    m.render(c, info, v);
    TEST_ASSERT_TRUE(strlen(v.line[2]) > 0);
  }
  t = menuTap(m, c, B1, t, &cmd);
  TEST_ASSERT_EQUAL(MenuCommand::ShortTest, cmd);
  t = menuTap(m, c, B2, t);

  // Sobre: versão, build e elf (em maiúsculas), perfil e nome USB.
  t = menuTap(m, c, DOWN, t);  // SOBRE (23)
  t = menuTap(m, c, B1, t);
  TEST_ASSERT_TRUE(setName(c.usbName, kUsbNameSize, "Meu stick", true));
  info.version = "2.1.0";
  info.build = "v2.1.0-3-gabc1234";
  info.elf = "0123456789abcdef";
  m.render(c, info, v);
  TEST_ASSERT_EQUAL_STRING("SOBRE  V2.1.0", v.line[0]);
  TEST_ASSERT_EQUAL_STRING("B V2.1.0-3-GABC1234", v.line[1]);
  TEST_ASSERT_EQUAL_STRING("ELF 0123456789ABCDEF", v.line[2]);
  TEST_ASSERT_EQUAL_STRING("P1 PERFIL 1", v.line[3]);
  TEST_ASSERT_EQUAL_STRING("USB MEU STICK", v.line[4]);
  t = menuTap(m, c, B2, t);

  // Sem rádio: MODO WIFI não abre a confirmação.
  t = menuTap(m, c, DOWN, t);  // MODO WIFI (24)
  TEST_ASSERT_EQUAL_STRING("MODO WIFI   SEM RADIO", menuLine(m, c));
  t = menuTap(m, c, B1, t);
  t = menuTap(m, c, B1, t, &cmd);
  TEST_ASSERT_EQUAL(MenuCommand::None, cmd);
  TEST_ASSERT_TRUE(m.isOpen());
}

// Trava e menu: ligada de fora fecha o menu; TRAVA, MODO WIFI e FABRICA não
// fazem nada com ela; a chave fecha o menu (forceClose).
void test_menu_lock_rules() {
  Menu m;
  Config c;
  MenuCommand cmd;
  uint32_t t = menuOpen(m, c);
  c.lockMenu = true;  // configurador ou chave
  TEST_ASSERT_EQUAL_HEX32(0, m.process(B1, t, c, cmd));
  TEST_ASSERT_EQUAL(MenuCommand::Closed, cmd);
  TEST_ASSERT_FALSE(m.isOpen());
  TEST_ASSERT_EQUAL_HEX32(0, m.process(B1, t + 10, c, cmd));  // B1 segurado não vaza
  // Com a trava o menu não abre.
  t = menuOpen(m, c, t + 1000);
  TEST_ASSERT_FALSE(m.isOpen());

  // Ligada pelo próprio menu: ainda desliga; com ela, fábrica e Wi-Fi não fazem nada.
  c.lockMenu = false;
  t = menuOpen(m, c, t);
  TEST_ASSERT_TRUE(m.isOpen());
  t = menuGo(m, c, 7, t);  // TRAVA
  t = menuTap(m, c, B1, t);
  TEST_ASSERT_TRUE(c.lockMenu);
  TEST_ASSERT_TRUE(m.isOpen());
  t = menuTap(m, c, LEFT, t);
  TEST_ASSERT_FALSE(c.lockMenu);
  t = menuTap(m, c, RIGHT, t);
  TEST_ASSERT_TRUE(c.lockMenu);
  t = menuGo(m, c, 17, t);  // MODO WIFI (24)
  TEST_ASSERT_EQUAL_STRING("MODO WIFI       TRAVA", menuLine(m, c));
  t = menuTap(m, c, B1, t);
  t = menuTap(m, c, B1, t, &cmd);
  TEST_ASSERT_EQUAL(MenuCommand::None, cmd);
  t = menuTap(m, c, DOWN, t);  // FABRICA
  TEST_ASSERT_EQUAL_STRING("FABRICA         TRAVA", menuLine(m, c));
  t = menuTap(m, c, B1, t);
  t = menuTap(m, c, B1, t, &cmd);
  TEST_ASSERT_EQUAL(MenuCommand::None, cmd);
  TEST_ASSERT_TRUE(m.isOpen());

  // Trava de fora com a TRAVA já ligada pelo menu: a chave fecha à força.
  m.forceClose(B2, cmd);
  TEST_ASSERT_EQUAL(MenuCommand::Closed, cmd);
  TEST_ASSERT_FALSE(m.isOpen());
  m.forceClose(0, cmd);
  TEST_ASSERT_EQUAL(MenuCommand::None, cmd);
  TEST_ASSERT_EQUAL_HEX32(0, m.process(B2, t, c, cmd));  // B2 segurado não vaza
  m.process(0, t + 20, c, cmd);
  TEST_ASSERT_EQUAL_HEX32(B2, m.process(B2, t + 30, c, cmd));  // solto e de novo: vale

  // Confirmação aberta e a trava liga (pelo menu, antes): volta ao principal.
  Menu w;
  Config d;
  t = menuOpen(w, d, t + 1000);
  t = menuGo(w, d, 25, t);  // FABRICA
  t = menuTap(w, d, B1, t);  // confirmação
  d.lockMenu = true;         // de fora: fecha
  w.process(0, t, d, cmd);
  TEST_ASSERT_FALSE(w.isOpen());
}

// ------------------------------------------------- relatórios novos ----
void test_endpoint_new_reports_and_ps3() {
  feature::Endpoint ep;
  ep.publish(Config{});
  uint8_t b[64];
  TEST_ASSERT_EQUAL(8, ep.get(0, b, sizeof(b)));
  const uint8_t ps3[8] = {0x21, 0x26, 0x01, 0x07, 0, 0, 0, 0};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(ps3, b, 8);
  TEST_ASSERT_EQUAL(0, ep.get(0, b, 7));
  feature::Diag d;
  d.flags = feature::kDiagCoreDump;
  memcpy(d.buildId, "v2.1.0-3-gabcdef0-dirty-long-name", sizeof(d.buildId) - 1);
  ep.setDiag(d);
  TEST_ASSERT_EQUAL(63, ep.get(feature::kIdDiag, b, sizeof(b)));
  TEST_ASSERT_EQUAL_HEX8(4, b[0]);
  TEST_ASSERT_EQUAL_HEX8(feature::kDiagCoreDump, b[1]);
  TEST_ASSERT_EQUAL_HEX8('v', b[36]);
  TEST_ASSERT_EQUAL_HEX8('-', b[59]);  // 24 letras e corta
  TEST_ASSERT_EQUAL_HEX8(0, b[60]);
  feature::CoreDump cd;
  cd.present = true;
  cd.addrCount = 20;  // satura em 8
  ep.setCoreDump(cd);
  cd.elf[0] = 0x9F;  // A-P3.15: firmware que travou
  cd.elf[3] = 0xC7;
  ep.setCoreDump(cd);
  TEST_ASSERT_EQUAL(58, ep.get(feature::kIdCoreDump, b, sizeof(b)));
  TEST_ASSERT_EQUAL_HEX8(1, b[0]);
  TEST_ASSERT_EQUAL_HEX8(8, b[1]);
  TEST_ASSERT_EQUAL_HEX8(0x9F, b[54]);
  TEST_ASSERT_EQUAL_HEX8(0xC7, b[57]);
  feature::History h;
  h.count = 50;  // satura em 10
  h.revision = 0xBEEF;
  ep.setHistory(h);
  TEST_ASSERT_EQUAL(63, ep.get(feature::kIdHistory, b, sizeof(b)));
  TEST_ASSERT_EQUAL_HEX8(0xEF, b[0]);
  TEST_ASSERT_EQUAL_HEX8(10, b[2]);
  TEST_ASSERT_EQUAL(0, ep.get(feature::kIdHistory, b, 62));
  // Comandos novos e a trava.
  feature::encodeCommand(feature::Command::PollingTestOn, b);
  ep.set(feature::kIdCommand, b, 4);
  Config out;
  TEST_ASSERT_EQUAL(feature::Command::PollingTestOn, ep.take(out));
  Config locked;
  locked.lockMenu = true;
  ep.publish(locked);
  for (auto cmd : {feature::Command::PollingTestOn, feature::Command::ShortTest,
                   feature::Command::ClearCrash}) {
    feature::encodeCommand(cmd, b);
    ep.set(feature::kIdCommand, b, 4);
    TEST_ASSERT_EQUAL(feature::Status::Locked, ep.status());
  }
  for (auto cmd : {feature::Command::PollingTestOff, feature::Command::MeasureOn}) {
    feature::encodeCommand(cmd, b);
    ep.set(feature::kIdCommand, b, 4);
    TEST_ASSERT_EQUAL(feature::Status::Accepted, ep.status());
    TEST_ASSERT_EQUAL(cmd, ep.take(out));
  }
  // Info com nome USB e opções; recusa nome inválido e bit desconhecido.
  ep.publish(Config{});
  Config c;
  setName(c.usbName, sizeof(c.usbName), "Leverless Ze", true);
  c.wifiDisabled = true;
  feature::encodeInfo(c, 0, feature::Status::Idle, b);
  TEST_ASSERT_EQUAL_HEX8(feature::kFlagLockSwitch, feature::kFlagLockSwitch & 0x20);
  TEST_ASSERT_EQUAL_HEX8(kOptWifiDisabled, b[19]);
  TEST_ASSERT_EQUAL_HEX8('L', b[24]);
  ep.set(feature::kIdInfo, b, feature::kInfoSize);
  TEST_ASSERT_EQUAL(feature::Status::Accepted, ep.status());
  b[19] = 4;
  ep.set(feature::kIdInfo, b, feature::kInfoSize);
  TEST_ASSERT_EQUAL(feature::Status::Invalid, ep.status());
  b[19] = 0;
  b[24] = 0x07;
  ep.set(feature::kIdInfo, b, feature::kInfoSize);
  TEST_ASSERT_EQUAL(feature::Status::Invalid, ep.status());
  // Perfil desativado pela página: se for o ativo, recusa.
  Profile p = defaultProfile(0);
  p.enabled = false;
  encodeProfile(p, b);
  ep.set(feature::kIdProfile0, b, kProfileSize);
  TEST_ASSERT_EQUAL(feature::Status::Invalid, ep.status());
  ep.set(feature::kIdProfile0 + 1, b, kProfileSize);
  TEST_ASSERT_EQUAL(feature::Status::Accepted, ep.status());
}

void test_stats_new_fields() {
  feature::Stats s;
  s.pollsPerSecond = 1000;
  s.pollIntervalP99Us = 70000;
  s.isrToTaskP50Us = 12;
  s.isrToTaskP99Us = 0x1234;
  uint8_t b[feature::kStatsSize];
  feature::encodeStats(s, b);
  TEST_ASSERT_EQUAL_HEX8(0xE8, b[54]);
  TEST_ASSERT_EQUAL_HEX8(0x03, b[55]);
  TEST_ASSERT_EQUAL_HEX8(0xFF, b[56]);
  TEST_ASSERT_EQUAL_HEX8(0xFF, b[57]);
  TEST_ASSERT_EQUAL_HEX8(12, b[58]);
  TEST_ASSERT_EQUAL_HEX8(0x34, b[60]);
  TEST_ASSERT_EQUAL_HEX8(0, b[62]);
}

void test_polling_test_toggles_rz_lsb() {
  GamepadReport r = buildReport(0, DpadMode::Dpad);
  GamepadReport a = r, b = r;
  applyPollingTest(a, false);
  applyPollingTest(b, true);
  TEST_ASSERT_TRUE(a != b);
  TEST_ASSERT_EQUAL_INT8(r.rz & ~1, a.rz);
  TEST_ASSERT_EQUAL_INT8((r.rz & ~1) | 1, b.rz);
  a.rz = b.rz;
  TEST_ASSERT_TRUE(a == b);  // só o rz muda
  GamepadReport s = buildReport(RIGHT, DpadMode::RightStick);
  const int8_t before = s.rz;
  applyPollingTest(s, true);
  TEST_ASSERT_INT8_WITHIN(1, before, s.rz);
}

void test_web_api_v4() {
  Config c;
  TEST_ASSERT_TRUE(isWebConfigCombo(S2, c));
  c.wifiDisabled = true;  // sem rádio: o modo Wi-Fi não sobe
  TEST_ASSERT_FALSE(isWebConfigCombo(S2, c));
  WebStatus s;
  s.profileName = "Tekken";
  s.targetGame = 2;
  s.conformity = conformity::kFourWay | conformity::kSocdOutOfRule | conformity::kToggleActive;
  s.lockSwitch = true;
  s.pollsPerSecond = 1000;
  s.stuckMask = DOWN;
  s.stuckReason = StuckReason::NoChange;
  s.shortTest.state = ShortTestState::Shorted;
  s.shortTest.pairs = 1;
  s.shortTest.firstA = 4;
  s.shortTest.firstB = 5;
  const uint32_t addrs[2] = {0x42000010, 0x40370020};
  s.coreDump = true;
  s.coreDumpTask = "loopTask";
  s.coreDumpPc = 0x42000010;
  s.coreDumpAddrCount = 2;
  s.coreDumpAddrs = addrs;
  s.elfSha = "0123456789abcdef";
  s.buildId = "v2.1.0-1-gabc";
  char out[3072];
  s.coreDumpElf = "9f3a00c7";  // A-P3.15
  TEST_ASSERT_GREATER_THAN(0, formatStatusJson(out, sizeof(out), s));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"0x40370020\"],\"elf\":\"9f3a00c7\"}"));
  s.coreDumpElf = nullptr;
  const size_t n = formatStatusJson(out, sizeof(out), s);
  TEST_ASSERT_GREATER_THAN(0, n);
  TEST_ASSERT_NOT_NULL(strstr(out, "\"avisos\":[\"MODO_4_DIRECOES\",\"SOCD_FORA_DA_REGRA\",\"TOGGLE_ATIVO\"]"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"perfil_nome\":\"Tekken\",\"jogo_alvo\":2,\"trava_chave\":true"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"pollings_s\":1000"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"entrada_presa\":{\"mascara\":2,\"motivo\":2}"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"pares\":1,\"primeiro_par\":[4,5]}"));
  TEST_ASSERT_NOT_NULL(
      strstr(out, "\"travamento\":{\"tarefa\":\"loopTask\",\"pc\":\"0x42000010\",\"enderecos\":[\"0x42000010\",\"0x40370020\"],\"elf\":null}"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"elf_sha256\":\"0123456789abcdef\",\"build\":\"v2.1.0-1-gabc\","));
  WebStatus empty;
  formatStatusJson(out, sizeof(out), empty);
  TEST_ASSERT_NOT_NULL(strstr(out, "\"perfil_nome\":null"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"primeiro_par\":null}"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"travamento\":null,\"elf_sha256\":null,\"build\":null,"));
  // A-P2.8: resultado da gravação e leitura do boot no fim do JSON.
  TEST_ASSERT_NOT_NULL(strstr(out, ",\"gravacao\":{\"resultado\":0,\"contador\":0},\"carga_boot\":{\"estado\":0,"
                                   "\"perfis_refeitos\":0,\"global_refeito\":false},\"sem_copia_ab\":false}"));
  WebStatus g;
  g.lastSave = static_cast<uint8_t>(feature::SaveResult::NvsError);
  g.saveCount = 7;
  g.loadStatus = static_cast<uint8_t>(LoadStatus::Recovered);
  g.loadBadProfiles = 0x15;  // só os 4 bits baixos valem
  g.loadBadGlobal = true;
  g.noBackup = true;
  formatStatusJson(out, sizeof(out), g);
  TEST_ASSERT_NOT_NULL(strstr(out, "\"gravacao\":{\"resultado\":3,\"contador\":7},\"carga_boot\":{\"estado\":1,"
                                   "\"perfis_refeitos\":5,\"global_refeito\":true},\"sem_copia_ab\":true}"));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_usb_timing_race_clear_busy_arm_old_callback);
  RUN_TEST(test_usb_timing_unmeasured_reports_and_lost);
  RUN_TEST(test_usb_timing_isr_and_polling);
  RUN_TEST(test_save_scheduler_rules);
  RUN_TEST(test_backup_crc_matches_zlib);
  RUN_TEST(test_backup_slots_alternate_and_restore);
  RUN_TEST(test_status_blink_sequences);
  RUN_TEST(test_boot_gate_unlocked_needs_release_within_5s);
  RUN_TEST(test_boot_gate_locked_needs_hold);
  RUN_TEST(test_stuck_input_since_boot_and_idle);
  RUN_TEST(test_idle_ticker);
  RUN_TEST(test_short_test_interpretation);
  RUN_TEST(test_toggle_filter);
  RUN_TEST(test_input_log_and_history_report);
  RUN_TEST(test_ruleset_table);
  RUN_TEST(test_ruleset_matches_docs_regras_json);
  RUN_TEST(test_names_and_v4_fields);
  RUN_TEST(test_next_enabled_profile_and_hotkeys_skip);
  RUN_TEST(test_hotkeys_status_gesture);
  RUN_TEST(test_menu_skips_disabled_profile_and_shows_name);
  RUN_TEST(test_menu_r2_items);
  RUN_TEST(test_menu_lock_rules);
  RUN_TEST(test_endpoint_new_reports_and_ps3);
  RUN_TEST(test_stats_new_fields);
  RUN_TEST(test_polling_test_toggles_rz_lsb);
  RUN_TEST(test_web_api_v4);
  return UNITY_END();
}
