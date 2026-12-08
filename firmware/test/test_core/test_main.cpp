// Testes da lógica pura. Rodar no PC:  pio test -e native
#include <unity.h>

#include "buttons.h"
#include "config.h"
#include "consoles.h"
#include "hotkeys.h"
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

// ---------- SOCD: modos novos ----------

void test_socd_default_is_neutral() {
  SocdCleaner s;
  TEST_ASSERT_EQUAL(static_cast<int>(SocdMode::Neutral), static_cast<int>(s.mode()));
  TEST_ASSERT_EQUAL_HEX32(0, s.apply(UP | DOWN));
  TEST_ASSERT_EQUAL(static_cast<int>(SocdMode::Neutral),
                    static_cast<int>(Profile{}.socd));
}

void test_socd_first_win() {
  SocdCleaner s(SocdMode::FirstWin);
  TEST_ASSERT_EQUAL_HEX32(LEFT, s.apply(LEFT));
  TEST_ASSERT_EQUAL_HEX32(LEFT, s.apply(LEFT | RIGHT));  // esquerda chegou antes
  TEST_ASSERT_EQUAL_HEX32(RIGHT, s.apply(RIGHT));        // soltou a esquerda
  TEST_ASSERT_EQUAL_HEX32(RIGHT, s.apply(LEFT | RIGHT)); // agora a direita é a primeira
  TEST_ASSERT_EQUAL_HEX32(0, s.apply(0));
  TEST_ASSERT_EQUAL_HEX32(0, s.apply(UP | DOWN));        // juntas = neutro
  TEST_ASSERT_EQUAL_HEX32(0, s.apply(UP | DOWN));        // continua neutro
}

void test_socd_bypass() {
  SocdCleaner s(SocdMode::Bypass);
  TEST_ASSERT_EQUAL_HEX32(LEFT | RIGHT | UP | DOWN | B1,
                          s.apply(LEFT | RIGHT | UP | DOWN | B1));
}

// ---------- Combos de boot ----------

void test_boot_combo_sets_modes() {
  Config c;
  TEST_ASSERT_TRUE(applyBootCombo(S1 | DOWN, c));
  TEST_ASSERT_EQUAL(static_cast<int>(DpadMode::LeftStick), static_cast<int>(c.profile().dpad));
  TEST_ASSERT_TRUE(applyBootCombo(S2 | RIGHT, c));
  TEST_ASSERT_EQUAL(static_cast<int>(SocdMode::LastWin), static_cast<int>(c.profile().socd));
  TEST_ASSERT_FALSE(applyBootCombo(S2 | RIGHT, c));  // já estava assim
  TEST_ASSERT_TRUE(applyBootCombo(S2 | DOWN, c));
  TEST_ASSERT_EQUAL(static_cast<int>(SocdMode::FirstWin), static_cast<int>(c.profile().socd));
  TEST_ASSERT_TRUE(applyBootCombo(S2 | A1, c));
  TEST_ASSERT_EQUAL(static_cast<int>(SocdMode::Bypass), static_cast<int>(c.profile().socd));
}

void test_boot_combo_input_modes() {
  Config c;
  TEST_ASSERT_TRUE(applyBootCombo(B2, c));
  TEST_ASSERT_EQUAL(static_cast<int>(InputMode::XInput), static_cast<int>(c.mode));
  TEST_ASSERT_TRUE(applyBootCombo(B1, c));
  TEST_ASSERT_EQUAL(static_cast<int>(InputMode::Switch), static_cast<int>(c.mode));
  TEST_ASSERT_FALSE(applyBootCombo(B1 | B2, c));  // dois botões: ignora
  TEST_ASSERT_TRUE(applyBootCombo(B3, c));
  TEST_ASSERT_EQUAL(static_cast<int>(InputMode::Hid), static_cast<int>(c.mode));
}

void test_boot_combo_factory_reset() {
  Config c;
  c.mode = InputMode::XInput;
  c.lockMenu = true;
  c.active = 2;
  c.profiles[2].socd = SocdMode::Bypass;
  TEST_ASSERT_TRUE(applyBootCombo(S1 | S2 | A1, c));
  TEST_ASSERT_TRUE(c == Config{});
}

void test_boot_combo_rejects_ambiguous() {
  Config c;
  TEST_ASSERT_FALSE(applyBootCombo(0, c));
  TEST_ASSERT_FALSE(applyBootCombo(DOWN, c));               // sem modificador
  TEST_ASSERT_FALSE(applyBootCombo(S1 | S2 | DOWN, c));     // dois modificadores
  TEST_ASSERT_FALSE(applyBootCombo(S1 | DOWN | LEFT, c));   // duas direções
  TEST_ASSERT_FALSE(applyBootCombo(S2 | DOWN | B1, c));     // botão a mais
  TEST_ASSERT_TRUE(c == Config{});
}

void test_config_validation() {
  Config c;
  TEST_ASSERT_TRUE(isValid(c));
  c.profiles[1].socd = static_cast<SocdMode>(7);
  TEST_ASSERT_FALSE(isValid(c));
  c = Config{};
  c.active = kProfiles;
  TEST_ASSERT_FALSE(isValid(c));
  c = Config{};
  c.mode = static_cast<InputMode>(9);
  TEST_ASSERT_FALSE(isValid(c));
  c = Config{};
  c.profiles[0].remap[3] = kButtons;  // fora da faixa
  TEST_ASSERT_FALSE(isValid(c));
  c.profiles[0].remap[3] = kNoButton;  // desligado: válido
  TEST_ASSERT_TRUE(isValid(c));
}

// ---------- Remapeamento e trava ----------

void test_remap_identity_and_swap() {
  Profile p;
  TEST_ASSERT_EQUAL_HEX32(B1 | LEFT | A1, applyRemap(B1 | LEFT | A1, p));
  p.remap[4] = 5;   // B1 físico -> B2
  p.remap[5] = 4;   // B2 físico -> B1
  p.remap[16] = kNoButton;  // A1 desligado
  TEST_ASSERT_EQUAL_HEX32(B2, applyRemap(B1, p));
  TEST_ASSERT_EQUAL_HEX32(B1 | B2, applyRemap(B1 | B2, p));
  TEST_ASSERT_EQUAL_HEX32(0, applyRemap(A1, p));
}

void test_lock_menu_buttons() {
  Config c;
  TEST_ASSERT_EQUAL_HEX32(S1 | S2 | A1 | B1, applyLock(S1 | S2 | A1 | B1, c));
  c.lockMenu = true;
  TEST_ASSERT_EQUAL_HEX32(B1, applyLock(S1 | S2 | A1 | B1, c));
}

// ---------- Formato binário ----------

void test_config_roundtrip() {
  Config c;
  c.mode = InputMode::Switch;
  c.lockMenu = true;
  c.active = 3;
  c.profiles[3].socd = SocdMode::FirstWin;
  c.profiles[3].dpad = DpadMode::RightStick;
  c.profiles[3].remap[0] = 9;
  uint8_t buf[kConfigSize];
  TEST_ASSERT_EQUAL(kConfigSize, encodeConfig(c, buf));
  Config d;
  TEST_ASSERT_TRUE(decodeConfig(buf, sizeof(buf), d));
  TEST_ASSERT_TRUE(c == d);
}

void test_config_decode_rejects_bad_data() {
  Config c;
  uint8_t buf[kConfigSize];
  encodeConfig(c, buf);
  Config d;
  TEST_ASSERT_FALSE(decodeConfig(buf, kConfigSize - 1, d));  // curto
  buf[0] = 99;                                               // versão errada
  TEST_ASSERT_FALSE(decodeConfig(buf, sizeof(buf), d));
  encodeConfig(c, buf);
  buf[kGlobalSize + 2] = 40;  // remap fora da faixa
  TEST_ASSERT_FALSE(decodeConfig(buf, sizeof(buf), d));
  TEST_ASSERT_TRUE(d == Config{});  // não mexe no destino quando falha
}

// ---------- Atalhos ----------

void test_hotkey_changes_socd_without_leaking() {
  Hotkeys h;
  Config c;
  Action a;
  TEST_ASSERT_EQUAL_HEX32(S1, h.process(S1, a));          // só Select: vai para o jogo
  TEST_ASSERT_EQUAL_HEX32(0, h.process(S1 | S2, a));      // camada aberta
  TEST_ASSERT_TRUE(h.layerActive());
  TEST_ASSERT_EQUAL_HEX32(0, h.process(S1 | S2 | UP, a));
  TEST_ASSERT_EQUAL(static_cast<int>(Action::SocdUp), static_cast<int>(a));
  TEST_ASSERT_TRUE(applyAction(a, c));
  h.markChanged();
  TEST_ASSERT_EQUAL(static_cast<int>(SocdMode::UpPriority), static_cast<int>(c.profile().socd));
  TEST_ASSERT_EQUAL_HEX32(0, h.process(S1 | S2 | UP, a));  // segurando: sem repetir
  TEST_ASSERT_EQUAL(static_cast<int>(Action::None), static_cast<int>(a));
  TEST_ASSERT_EQUAL_HEX32(0, h.process(S1 | UP, a));      // soltou Start: Cima e Select presos
  TEST_ASSERT_FALSE(h.layerActive());
  TEST_ASSERT_TRUE(h.takeSaveRequest());
  TEST_ASSERT_FALSE(h.takeSaveRequest());
  TEST_ASSERT_EQUAL_HEX32(0, h.process(S1, a));
  TEST_ASSERT_EQUAL_HEX32(UP, h.process(UP, a));          // apertou de novo: vale
}

void test_hotkey_profiles_dpad_and_lock() {
  Config c;
  TEST_ASSERT_TRUE(applyAction(Action::Profile3, c));
  TEST_ASSERT_EQUAL(2, c.active);
  TEST_ASSERT_TRUE(applyAction(Action::CycleDpad, c));
  TEST_ASSERT_EQUAL(static_cast<int>(DpadMode::LeftStick), static_cast<int>(c.profiles[2].dpad));
  TEST_ASSERT_EQUAL(static_cast<int>(DpadMode::Dpad), static_cast<int>(c.profiles[0].dpad));
  applyAction(Action::CycleDpad, c);
  applyAction(Action::CycleDpad, c);
  TEST_ASSERT_EQUAL(static_cast<int>(DpadMode::Dpad), static_cast<int>(c.profiles[2].dpad));
  TEST_ASSERT_TRUE(applyAction(Action::ToggleLock, c));
  TEST_ASSERT_TRUE(c.lockMenu);
  TEST_ASSERT_FALSE(applyAction(Action::None, c));
}

// ---------- XInput e Switch ----------

void test_xinput_report() {
  const XInputReport r = buildXInputReport(B1 | B4 | L2 | S2 | A1 | UP | LEFT, DpadMode::Dpad);
  TEST_ASSERT_EQUAL_HEX16(xbtn::A | xbtn::Y | xbtn::START | xbtn::GUIDE |
                              xbtn::DPAD_UP | xbtn::DPAD_LEFT,
                          r.buttons);
  TEST_ASSERT_EQUAL_UINT8(255, r.lt);
  TEST_ASSERT_EQUAL_UINT8(0, r.rt);
  uint8_t buf[kXInputReportSize];
  packXInput(r, buf);
  TEST_ASSERT_EQUAL_HEX8(0x00, buf[0]);
  TEST_ASSERT_EQUAL_HEX8(0x14, buf[1]);
  TEST_ASSERT_EQUAL_HEX8(r.buttons & 0xFF, buf[2]);
  TEST_ASSERT_EQUAL_HEX8(r.buttons >> 8, buf[3]);
  TEST_ASSERT_EQUAL_HEX8(255, buf[4]);
}

void test_xinput_left_stick_up_is_positive() {
  const XInputReport r = buildXInputReport(UP | RIGHT, DpadMode::LeftStick);
  TEST_ASSERT_EQUAL_INT16(32767, r.ly);
  TEST_ASSERT_EQUAL_INT16(32767, r.lx);
  TEST_ASSERT_EQUAL_HEX16(0, r.buttons);
  uint8_t buf[kXInputReportSize];
  packXInput(buildXInputReport(DOWN, DpadMode::LeftStick), buf);
  TEST_ASSERT_EQUAL_HEX8(0x00, buf[8]);  // -32768 em little endian
  TEST_ASSERT_EQUAL_HEX8(0x80, buf[9]);
}

void test_switch_report() {
  SwitchReport r = buildSwitchReport(B1 | B2 | S1 | A1, DpadMode::Dpad);
  TEST_ASSERT_EQUAL_HEX16(sbtn::B | sbtn::A | sbtn::MINUS | sbtn::HOME, r.buttons);
  TEST_ASSERT_EQUAL_UINT8(sbtn::HAT_CENTER, r.hat);
  TEST_ASSERT_EQUAL_UINT8(0, buildSwitchReport(UP, DpadMode::Dpad).hat);
  TEST_ASSERT_EQUAL_UINT8(7, buildSwitchReport(UP | LEFT, DpadMode::Dpad).hat);
  TEST_ASSERT_EQUAL_UINT8(4, buildSwitchReport(DOWN, DpadMode::Dpad).hat);
  r = buildSwitchReport(UP | LEFT, DpadMode::LeftStick);
  TEST_ASSERT_EQUAL_HEX8(0x00, r.lx);
  TEST_ASSERT_EQUAL_HEX8(0x00, r.ly);
  TEST_ASSERT_EQUAL_HEX8(0x80, r.rx);
  uint8_t buf[kSwitchReportSize];
  packSwitch(r, buf);
  TEST_ASSERT_EQUAL_HEX8(sbtn::HAT_CENTER, buf[2]);
  TEST_ASSERT_EQUAL_HEX8(0, buf[7]);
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
  RUN_TEST(test_socd_default_is_neutral);
  RUN_TEST(test_socd_first_win);
  RUN_TEST(test_socd_bypass);
  RUN_TEST(test_boot_combo_sets_modes);
  RUN_TEST(test_boot_combo_input_modes);
  RUN_TEST(test_boot_combo_factory_reset);
  RUN_TEST(test_boot_combo_rejects_ambiguous);
  RUN_TEST(test_config_validation);
  RUN_TEST(test_remap_identity_and_swap);
  RUN_TEST(test_lock_menu_buttons);
  RUN_TEST(test_config_roundtrip);
  RUN_TEST(test_config_decode_rejects_bad_data);
  RUN_TEST(test_hotkey_changes_socd_without_leaking);
  RUN_TEST(test_hotkey_profiles_dpad_and_lock);
  RUN_TEST(test_xinput_report);
  RUN_TEST(test_xinput_left_stick_up_is_positive);
  RUN_TEST(test_switch_report);
  return UNITY_END();
}
