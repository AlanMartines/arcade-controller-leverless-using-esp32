// Testes da lógica pura. Rodar no PC:  pio test -e native
#include <unity.h>

#include "buttons.h"
#include "config.h"
#include "debounce.h"
#include "report.h"
#include "socd.h"

using namespace btn;

void setUp() {}
void tearDown() {}

// ---------- SOCD ----------

void test_socd_up_priority() {
  SocdCleaner s(SocdMode::UpPriority);
  TEST_ASSERT_EQUAL_HEX32(0, s.apply(LEFT | RIGHT));
  TEST_ASSERT_EQUAL_HEX32(UP, s.apply(UP | DOWN));
  TEST_ASSERT_EQUAL_HEX32(UP, s.apply(UP | DOWN | LEFT | RIGHT));
  TEST_ASSERT_EQUAL_HEX32(DOWN | LEFT, s.apply(DOWN | LEFT));
}

void test_socd_neutral() {
  SocdCleaner s(SocdMode::Neutral);
  TEST_ASSERT_EQUAL_HEX32(0, s.apply(UP | DOWN));
  TEST_ASSERT_EQUAL_HEX32(RIGHT, s.apply(UP | DOWN | RIGHT));
}

void test_socd_last_win() {
  SocdCleaner s(SocdMode::LastWin);
  TEST_ASSERT_EQUAL_HEX32(LEFT, s.apply(LEFT));
  TEST_ASSERT_EQUAL_HEX32(RIGHT, s.apply(LEFT | RIGHT));  // direita veio depois
  TEST_ASSERT_EQUAL_HEX32(LEFT, s.apply(LEFT));           // soltou direita
  TEST_ASSERT_EQUAL_HEX32(0, s.apply(0));
  TEST_ASSERT_EQUAL_HEX32(DOWN, s.apply(DOWN));
  TEST_ASSERT_EQUAL_HEX32(UP, s.apply(DOWN | UP));
}

void test_socd_last_win_simultaneous_is_neutral() {
  SocdCleaner s(SocdMode::LastWin);
  TEST_ASSERT_EQUAL_HEX32(0, s.apply(LEFT | RIGHT));
}

void test_socd_keeps_action_buttons() {
  SocdCleaner s(SocdMode::UpPriority);
  TEST_ASSERT_EQUAL_HEX32(B1 | A1, s.apply(B1 | A1 | LEFT | RIGHT));
}

// ---------- Debounce ----------

void test_debounce_press_is_immediate() {
  Debouncer d(3000);
  TEST_ASSERT_EQUAL_HEX32(B1, d.update(B1, 100));
}

void test_debounce_ignores_bounce_within_holdoff() {
  Debouncer d(3000);
  d.update(B1, 0);
  TEST_ASSERT_EQUAL_HEX32(B1, d.update(0, 500));   // trepidação
  TEST_ASSERT_EQUAL_HEX32(B1, d.update(B1, 1000));
  TEST_ASSERT_EQUAL_HEX32(0, d.update(0, 3500));   // soltou de verdade
}

void test_debounce_buttons_are_independent() {
  Debouncer d(3000);
  d.update(B1, 0);
  TEST_ASSERT_EQUAL_HEX32(B1 | B2, d.update(B1 | B2, 100));
}

void test_debounce_timer_wraparound() {
  Debouncer d(3000);
  d.update(B1, 0xFFFFFF00u);
  TEST_ASSERT_EQUAL_HEX32(B1, d.update(0, 0x00000100u));  // 512 us depois
  TEST_ASSERT_EQUAL_HEX32(0, d.update(0, 0x00000C00u));   // > 3000 us depois
}

void test_debounce_disabled() {
  Debouncer d(0);
  d.update(B1, 0);
  TEST_ASSERT_EQUAL_HEX32(0, d.update(0, 0));
}

// ---------- Relatório HID ----------

void test_hat_values() {
  TEST_ASSERT_EQUAL_UINT8(hat::CENTER, directionsToHat(0));
  TEST_ASSERT_EQUAL_UINT8(hat::UP, directionsToHat(UP));
  TEST_ASSERT_EQUAL_UINT8(hat::DOWN_RIGHT, directionsToHat(DOWN | RIGHT));
  TEST_ASSERT_EQUAL_UINT8(hat::UP_LEFT, directionsToHat(UP | LEFT));
  TEST_ASSERT_EQUAL_UINT8(hat::CENTER, directionsToHat(LEFT | RIGHT));
}

void test_report_button_order() {
  const GamepadReport r = buildReport(B3 | B1 | A1, DpadMode::Dpad);
  TEST_ASSERT_EQUAL_HEX32((1u << 0) | (1u << 1) | (1u << 12), r.buttons);
}

void test_report_left_stick() {
  const GamepadReport r = buildReport(UP | RIGHT, DpadMode::LeftStick);
  TEST_ASSERT_EQUAL_INT8(127, r.x);
  TEST_ASSERT_EQUAL_INT8(-127, r.y);
  TEST_ASSERT_EQUAL_UINT8(hat::CENTER, r.hat);
}

void test_report_right_stick() {
  const GamepadReport r = buildReport(DOWN | LEFT, DpadMode::RightStick);
  TEST_ASSERT_EQUAL_INT8(-127, r.z);
  TEST_ASSERT_EQUAL_INT8(127, r.rz);
  TEST_ASSERT_EQUAL_INT8(0, r.x);
}

// ---------- Combos de boot ----------

void test_boot_combo_sets_modes() {
  Config c;
  TEST_ASSERT_TRUE(applyBootCombo(S1 | DOWN, c));
  TEST_ASSERT_EQUAL(static_cast<int>(DpadMode::LeftStick), static_cast<int>(c.dpad));
  TEST_ASSERT_TRUE(applyBootCombo(S2 | RIGHT, c));
  TEST_ASSERT_EQUAL(static_cast<int>(SocdMode::LastWin), static_cast<int>(c.socd));
  TEST_ASSERT_FALSE(applyBootCombo(S2 | RIGHT, c));  // já estava assim
}

void test_boot_combo_rejects_ambiguous() {
  Config c;
  TEST_ASSERT_FALSE(applyBootCombo(0, c));
  TEST_ASSERT_FALSE(applyBootCombo(DOWN, c));               // sem modificador
  TEST_ASSERT_FALSE(applyBootCombo(S1 | S2 | DOWN, c));     // dois modificadores
  TEST_ASSERT_FALSE(applyBootCombo(S1 | DOWN | LEFT, c));   // duas direções
  TEST_ASSERT_TRUE(c == Config{});
}

void test_config_validation() {
  Config c;
  TEST_ASSERT_TRUE(isValid(c));
  c.socd = static_cast<SocdMode>(7);
  TEST_ASSERT_FALSE(isValid(c));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_socd_up_priority);
  RUN_TEST(test_socd_neutral);
  RUN_TEST(test_socd_last_win);
  RUN_TEST(test_socd_last_win_simultaneous_is_neutral);
  RUN_TEST(test_socd_keeps_action_buttons);
  RUN_TEST(test_debounce_press_is_immediate);
  RUN_TEST(test_debounce_ignores_bounce_within_holdoff);
  RUN_TEST(test_debounce_buttons_are_independent);
  RUN_TEST(test_debounce_timer_wraparound);
  RUN_TEST(test_debounce_disabled);
  RUN_TEST(test_hat_values);
  RUN_TEST(test_report_button_order);
  RUN_TEST(test_report_left_stick);
  RUN_TEST(test_report_right_stick);
  RUN_TEST(test_boot_combo_sets_modes);
  RUN_TEST(test_boot_combo_rejects_ambiguous);
  RUN_TEST(test_config_validation);
  return UNITY_END();
}
