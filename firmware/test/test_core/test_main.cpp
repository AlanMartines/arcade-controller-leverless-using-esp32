// Testes da lógica pura. Rodar no PC:  pio test -e native
#include <unity.h>

#include "buttons.h"
#include "config.h"
#include "consoles.h"
#include "hotkeys.h"
#include "menu.h"
#include "debounce.h"
#include "report.h"
#include "socd.h"
#include "telemetry.h"
#include "web_api.h"

#include <string.h>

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
  c.mode = static_cast<InputMode>(11);  // 10 = XInput composto, reservado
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
  uint32_t t = 0;
  // process(held, a) com relógio que anda 1 ms por chamada
  auto hp = [&](uint32_t held, Action& act) { return h.process(held, t += 1000, c, act); };
  TEST_ASSERT_EQUAL_HEX32(S1, hp(S1, a));          // só Select: vai para o jogo
  TEST_ASSERT_EQUAL_HEX32(0, hp(S1 | S2, a));      // camada aberta
  TEST_ASSERT_TRUE(h.layerActive());
  TEST_ASSERT_EQUAL_HEX32(0, hp(S1 | S2 | UP, a));
  TEST_ASSERT_EQUAL(static_cast<int>(Action::SocdUp), static_cast<int>(a));
  TEST_ASSERT_TRUE(applyAction(a, c));
  h.markChanged();
  TEST_ASSERT_EQUAL(static_cast<int>(SocdMode::UpPriority), static_cast<int>(c.profile().socd));
  TEST_ASSERT_EQUAL_HEX32(0, hp(S1 | S2 | UP, a));  // segurando: sem repetir
  TEST_ASSERT_EQUAL(static_cast<int>(Action::None), static_cast<int>(a));
  TEST_ASSERT_EQUAL_HEX32(0, hp(S1 | UP, a));      // soltou Start: Cima e Select presos
  TEST_ASSERT_FALSE(h.layerActive());
  TEST_ASSERT_TRUE(h.takeSaveRequest());
  TEST_ASSERT_FALSE(h.takeSaveRequest());
  TEST_ASSERT_EQUAL_HEX32(0, hp(S1, a));
  TEST_ASSERT_EQUAL_HEX32(UP, hp(UP, a));          // apertou de novo: vale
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

// ---------- giro das direções (alavanca montada de lado) ----------

void test_rotation_steps_clockwise() {
  TEST_ASSERT_EQUAL_HEX32(UP | B1, applyOrientation(UP | B1, 0));
  TEST_ASSERT_EQUAL_HEX32(RIGHT, applyOrientation(UP, 1));
  TEST_ASSERT_EQUAL_HEX32(DOWN, applyOrientation(RIGHT, 1));
  TEST_ASSERT_EQUAL_HEX32(LEFT, applyOrientation(DOWN, 1));
  TEST_ASSERT_EQUAL_HEX32(UP, applyOrientation(LEFT, 1));
  TEST_ASSERT_EQUAL_HEX32(DOWN | B1 | S2, applyOrientation(UP | B1 | S2, 2));
  TEST_ASSERT_EQUAL_HEX32(LEFT, applyOrientation(UP, 3));
  // diagonal gira inteira; 8 dá a volta (é o 0)
  TEST_ASSERT_EQUAL_HEX32(RIGHT | DOWN, applyOrientation(UP | RIGHT, 1));
  TEST_ASSERT_EQUAL_HEX32(UP | LEFT, applyOrientation(UP | LEFT, 8));
}

void test_config_orientation_roundtrip_and_validation() {
  Config c;
  c.orientation = 3;
  uint8_t buf[kConfigSize];
  encodeConfig(c, buf);
  TEST_ASSERT_EQUAL_HEX8(kFormatVersion, buf[0]);
  TEST_ASSERT_EQUAL_HEX8(3, buf[4]);
  Config d;
  TEST_ASSERT_TRUE(decodeConfig(buf, sizeof(buf), d));
  TEST_ASSERT_EQUAL_UINT8(3, d.orientation);
  buf[4] = kOrientations;  // fora da faixa
  TEST_ASSERT_FALSE(decodeConfig(buf, sizeof(buf), d));
  c.orientation = kOrientations;
  TEST_ASSERT_FALSE(isValid(c));
}

void test_config_reads_format_v1() {
  // Bloco gravado pelo firmware 2.0 (formato 1, sem o giro).
  uint8_t v1[kConfigSizeV1];
  v1[0] = kFormatVersionV1;
  v1[1] = 1;  // XInput
  v1[2] = 1;  // trava
  v1[3] = 2;  // perfil 3
  for (uint8_t i = 0; i < kProfiles; ++i) {
    uint8_t* p = v1 + kGlobalSizeV1 + i * kProfileSizeV2;
    p[0] = 3;  // Primeira vence
    p[1] = 1;  // analógico esquerdo
    for (uint8_t b = 0; b < kButtons; ++b) p[2 + b] = b;
  }
  Config d;
  d.orientation = 2;
  TEST_ASSERT_TRUE(decodeConfig(v1, sizeof(v1), d));
  TEST_ASSERT_EQUAL(InputMode::XInput, d.mode);
  TEST_ASSERT_TRUE(d.lockMenu);
  TEST_ASSERT_EQUAL_UINT8(2, d.active);
  TEST_ASSERT_EQUAL_UINT8(0, d.orientation);
  TEST_ASSERT_EQUAL(SocdMode::FirstWin, d.profiles[3].socd);
  TEST_ASSERT_FALSE(decodeConfig(v1, sizeof(v1) - 1, d));  // v1 curto
}

// ---------- modo configuração por Wi-Fi ----------

void test_web_combo_is_start_alone() {
  TEST_ASSERT_TRUE(isWebConfigCombo(S2, Config{}));
  TEST_ASSERT_FALSE(isWebConfigCombo(S2 | LEFT, Config{}));
  TEST_ASSERT_FALSE(isWebConfigCombo(S2 | A1, Config{}));
  TEST_ASSERT_FALSE(isWebConfigCombo(0, Config{}));
  // S2 sozinho não muda nada na configuração gravada.
  Config c;
  TEST_ASSERT_FALSE(applyBootCombo(S2, c));
}

void test_wifi_password_rules() {
  TEST_ASSERT_TRUE(isValidWifiPassword(kDefaultWifiPassword, strlen(kDefaultWifiPassword)));
  TEST_ASSERT_TRUE(isValidWifiPassword("12345678", 8));
  TEST_ASSERT_FALSE(isValidWifiPassword("1234567", 7));
  char longa[65];
  memset(longa, 'a', 64);
  longa[64] = 0;
  TEST_ASSERT_TRUE(isValidWifiPassword(longa, 63));
  TEST_ASSERT_FALSE(isValidWifiPassword(longa, 64));
  TEST_ASSERT_FALSE(isValidWifiPassword("senha\n123", 9));
  TEST_ASSERT_FALSE(isValidWifiPassword("senh\xC3\xA3o123", 10));  // fora do ASCII
  TEST_ASSERT_FALSE(isValidWifiPassword(nullptr, 9));
}

void test_telemetry_counts_presses_and_bounces() {
  Telemetry t;
  t.update(0, 0, 0);
  t.update(B1, B1, 100);  // aperto
  t.update(0, B1, 200);   // repique segurado pelo debounce
  t.update(B1, B1, 300);  // repique segurado
  t.update(0, 0, 5000);   // soltou
  t.update(B1, B1, 6000); // novo aperto
  TEST_ASSERT_EQUAL_UINT32(2, t.presses(4));
  TEST_ASSERT_EQUAL_UINT32(2, t.bounces(4));
  TEST_ASSERT_EQUAL_UINT32(0, t.presses(0));
  t.reset();
  TEST_ASSERT_EQUAL_UINT32(0, t.presses(4));
  TEST_ASSERT_EQUAL_UINT32(0, t.bounces(4));
  TEST_ASSERT_EQUAL_UINT32(0, t.presses(99));
}

void test_telemetry_loop_rate() {
  Telemetry t;
  TEST_ASSERT_EQUAL_UINT32(0, t.loopsPerSecond());
  uint32_t now = 0xFFFFFF00u;  // atravessa a volta do relógio de 32 bits
  t.update(0, 0, now);
  for (int i = 0; i < 1000; ++i) {
    now += (i == 500) ? 1500 : 1000;
    t.update(0, 0, now);
  }
  TEST_ASSERT_UINT32_WITHIN(2, 1000, t.loopsPerSecond());
  TEST_ASSERT_EQUAL_UINT32(1500, t.maxGapUs());
}

void test_dns_answers_type_a() {
  // Consulta de "a.bc", tipo A, classe IN, com RD.
  uint8_t q[64] = {0x12, 0x34, 0x01, 0x00, 0, 1, 0, 0, 0, 0, 0, 0,
                   1, 'a', 2, 'b', 'c', 0, 0, 1, 0, 1};
  const uint8_t ip[4] = {192, 168, 4, 1};
  const size_t n = dnsAnswer(q, 22, sizeof(q), ip);
  TEST_ASSERT_EQUAL_UINT32(22 + 16, n);
  TEST_ASSERT_EQUAL_HEX8(0x12, q[0]);
  TEST_ASSERT_EQUAL_HEX8(0x85, q[2]);  // resposta + AA + RD
  TEST_ASSERT_EQUAL_HEX8(1, q[7]);     // 1 resposta
  TEST_ASSERT_EQUAL_HEX8(0xC0, q[22]);
  TEST_ASSERT_EQUAL_HEX8(192, q[34]);
  TEST_ASSERT_EQUAL_HEX8(1, q[37]);
}

void test_dns_other_types_and_bad_packets() {
  const uint8_t ip[4] = {192, 168, 4, 1};
  uint8_t aaaa[32] = {0, 1, 0x01, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 'a', 0, 0, 28, 0, 1};
  TEST_ASSERT_EQUAL_UINT32(19, dnsAnswer(aaaa, 19, sizeof(aaaa), ip));
  TEST_ASSERT_EQUAL_HEX8(0, aaaa[7]);  // sem registro
  uint8_t resposta[32] = {0, 1, 0x81, 0x80, 0, 1, 0, 0, 0, 0, 0, 0, 1, 'a', 0, 0, 1, 0, 1};
  TEST_ASSERT_EQUAL_UINT32(0, dnsAnswer(resposta, 19, sizeof(resposta), ip));
  uint8_t cortado[32] = {0, 1, 0x01, 0, 0, 1, 0, 0, 0, 0, 0, 0, 9, 'a', 'b'};
  TEST_ASSERT_EQUAL_UINT32(0, dnsAnswer(cortado, 15, sizeof(cortado), ip));
  uint8_t sem_espaco[22] = {0, 1, 0x01, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 'a', 0, 0, 1, 0, 1};
  TEST_ASSERT_EQUAL_UINT32(0, dnsAnswer(sem_espaco, 19, sizeof(sem_espaco), ip));
  TEST_ASSERT_EQUAL_UINT32(0, dnsAnswer(sem_espaco, 5, sizeof(sem_espaco), ip));
}

void test_status_json() {
  WebStatus s;
  s.mode = 1;
  s.lock = true;
  s.physical = LEFT | RIGHT;
  s.output = 0;
  s.tempDeciC = -55;
  s.presses[0] = 7;
  s.bounces[16] = 3;
  char out[1024];
  const size_t n = formatStatusJson(out, sizeof(out), s);
  TEST_ASSERT_GREATER_THAN(0, n);
  TEST_ASSERT_EQUAL_UINT32(strlen(out), n);
  TEST_ASSERT_NOT_NULL(strstr(out, "\"modo\":1,"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"trava\":true"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"fisico\":12,"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"temp_c\":-5.5,"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"apertos\":[7,0,"));
  TEST_ASSERT_NOT_NULL(strstr(out, ",3],"));
  s.tempDeciC = INT16_MIN;
  formatStatusJson(out, sizeof(out), s);
  TEST_ASSERT_NOT_NULL(strstr(out, "\"temp_c\":null"));
  TEST_ASSERT_EQUAL_UINT32(0, formatStatusJson(out, 40, s));  // não cabe
}

void test_info_json_escapes() {
  int8_t gpio[kButtons];
  for (uint8_t i = 0; i < kButtons; ++i) gpio[i] = static_cast<int8_t>(i);
  gpio[16] = -1;
  char out[256];
  const size_t n = formatInfoJson(out, sizeof(out), "2.1.0", "Rede \"x\"", gpio);
  TEST_ASSERT_GREATER_THAN(0, n);
  TEST_ASSERT_NOT_NULL(strstr(out, "\"rede\":\"Rede \\\"x\\\"\""));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"gpio\":[0,1,"));
  TEST_ASSERT_NOT_NULL(strstr(out, ",15,-1]}"));
  TEST_ASSERT_NULL(strstr(out, "particao"));
}

// ------------------------------------------------------------------ menu ----

namespace {
// Segura S1+S2 até abrir o menu e solta; devolve o instante seguinte.
uint32_t openMenu(Menu& m, Config& c, uint32_t t = 1000) {
  MenuCommand cmd;
  m.process(S1 | S2, t, c, cmd);
  m.process(S1 | S2, t + kMenuHoldUs, c, cmd);
  m.process(0, t + kMenuHoldUs + 1000, c, cmd);
  return t + kMenuHoldUs + 2000;
}
// Aperta e solta um botão; devolve o próximo instante.
uint32_t tap(Menu& m, Config& c, uint32_t b, uint32_t t, MenuCommand* last = nullptr) {
  MenuCommand cmd;
  m.process(b, t, c, cmd);
  if (last) *last = cmd;
  m.process(0, t + 1000, c, cmd);
  return t + 2000;
}
}  // namespace

void test_menu_opens_after_hold_and_blocks_game() {
  Menu m;
  Config c;
  MenuCommand cmd;
  // Antes de 2 s, S1+S2 passam (os atalhos cuidam deles) e o menu fica fechado.
  TEST_ASSERT_EQUAL_HEX32(S1 | S2, m.process(S1 | S2, 0, c, cmd));
  TEST_ASSERT_EQUAL_HEX32(S1 | S2, m.process(S1 | S2, kMenuHoldUs - 1, c, cmd));
  TEST_ASSERT_FALSE(m.isOpen());
  TEST_ASSERT_EQUAL_HEX32(0, m.process(S1 | S2, kMenuHoldUs, c, cmd));
  TEST_ASSERT_TRUE(m.isOpen());
  // Aberto: nada vai para o jogo.
  TEST_ASSERT_EQUAL_HEX32(0, m.process(B3 | LEFT, kMenuHoldUs + 10, c, cmd));
}

void test_menu_needs_exact_combo_and_no_lock() {
  Menu m;
  Config c;
  MenuCommand cmd;
  m.process(S1 | S2 | B1, 0, c, cmd);
  m.process(S1 | S2 | B1, kMenuHoldUs * 2, c, cmd);
  TEST_ASSERT_FALSE(m.isOpen());
  // Soltar e voltar a segurar recomeça a contagem.
  m.process(S1 | S2, 10 * kMenuHoldUs, c, cmd);
  m.process(S1, 10 * kMenuHoldUs + 1000, c, cmd);
  m.process(S1 | S2, 11 * kMenuHoldUs, c, cmd);
  TEST_ASSERT_FALSE(m.isOpen());
  // Com a trava ligada não abre.
  Menu m2;
  c.lockMenu = true;
  m2.process(S1 | S2, 0, c, cmd);
  m2.process(S1 | S2, kMenuHoldUs * 3, c, cmd);
  TEST_ASSERT_FALSE(m2.isOpen());
}

void test_menu_changes_values_and_closes_without_leak() {
  Menu m;
  Config c;
  uint32_t t = openMenu(m, c);
  t = tap(m, c, DOWN, t);   // SOCD
  t = tap(m, c, RIGHT, t);  // Neutro (1) -> Última (2)
  TEST_ASSERT_EQUAL(static_cast<int>(SocdMode::LastWin), static_cast<int>(c.profile().socd));
  t = tap(m, c, LEFT, t);
  t = tap(m, c, LEFT, t);   // -> Cima prioritário (0)
  TEST_ASSERT_EQUAL(static_cast<int>(SocdMode::UpPriority), static_cast<int>(c.profile().socd));
  t = tap(m, c, UP, t);     // Perfil
  t = tap(m, c, LEFT, t);   // P1 -> P4 (dá a volta)
  TEST_ASSERT_EQUAL(3, c.active);
  // B2 fecha; B2 continua segurado e não vaza para o jogo até ser solto.
  MenuCommand cmd;
  TEST_ASSERT_EQUAL_HEX32(0, m.process(B2, t, c, cmd));
  TEST_ASSERT_EQUAL(static_cast<int>(MenuCommand::Closed), static_cast<int>(cmd));
  TEST_ASSERT_FALSE(m.isOpen());
  TEST_ASSERT_EQUAL_HEX32(B1, m.process(B2 | B1, t + 10, c, cmd));
  TEST_ASSERT_EQUAL_HEX32(0, m.process(0, t + 20, c, cmd));
  TEST_ASSERT_EQUAL_HEX32(B2, m.process(B2, t + 30, c, cmd));
}

void test_menu_ignores_opening_buttons_until_released() {
  Menu m;
  Config c;
  MenuCommand cmd;
  m.process(S1 | S2, 0, c, cmd);
  m.process(S1 | S2, kMenuHoldUs, c, cmd);
  const uint32_t rev = m.revision();
  // S1+S2 ainda segurados + DOWN: só o DOWN conta.
  m.process(S1 | S2 | DOWN, kMenuHoldUs + 10, c, cmd);
  TEST_ASSERT_NOT_EQUAL(rev, m.revision());
  MenuView v;
  m.render(c, MenuInfo{}, v);
  TEST_ASSERT_EQUAL(2, v.highlight);  // cursor no 2º item (SOCD)
  TEST_ASSERT_EQUAL_STRING("MENU", v.line[0]);
}

void test_menu_repeat_and_idle_timeout() {
  Menu m;
  Config c;
  uint32_t t = openMenu(m, c);
  MenuCommand cmd;
  m.process(RIGHT, t, c, cmd);  // cursor em PERFIL: P1 -> P2
  m.process(RIGHT, t + kMenuRepeatDelayUs, c, cmd);  // repete: P3
  m.process(RIGHT, t + kMenuRepeatDelayUs + kMenuRepeatUs, c, cmd);  // P4
  TEST_ASSERT_EQUAL(3, c.active);
  m.process(0, t + kMenuRepeatDelayUs + kMenuRepeatUs + 1, c, cmd);
  const uint32_t last = t + kMenuRepeatDelayUs + kMenuRepeatUs;
  m.process(0, last + kMenuIdleUs - 1, c, cmd);
  TEST_ASSERT_TRUE(m.isOpen());
  m.process(0, last + kMenuIdleUs, c, cmd);
  TEST_ASSERT_FALSE(m.isOpen());
  TEST_ASSERT_EQUAL(static_cast<int>(MenuCommand::Closed), static_cast<int>(cmd));
}

void test_menu_remap_screen() {
  Menu m;
  Config c;
  uint32_t t = openMenu(m, c);
  for (int i = 0; i < 19; ++i) t = tap(m, c, DOWN, t);  // REMAPEAR
  t = tap(m, c, B1, t);
  t = tap(m, c, R1, t);     // cursor vai até R1 (bit 9)
  t = tap(m, c, RIGHT, t);  // R1 -> L2 (bit 10)
  TEST_ASSERT_EQUAL(10, c.profile().remap[9]);
  t = tap(m, c, LEFT, t);
  t = tap(m, c, LEFT, t);   // -> L1 (8)
  TEST_ASSERT_EQUAL(8, c.profile().remap[9]);
  MenuView v;
  m.render(c, MenuInfo{}, v);
  TEST_ASSERT_EQUAL_STRING("R1     -> L1", v.line[v.highlight]);
  t = tap(m, c, B1, t);     // volta ao padrão
  TEST_ASSERT_EQUAL(9, c.profile().remap[9]);
  t = tap(m, c, UP, t);     // L1 (8)... e dá a volta até o desligado
  for (int i = 0; i < 8; ++i) t = tap(m, c, LEFT, t);  // 8 -> 0
  t = tap(m, c, LEFT, t);   // 0 -> desligado
  TEST_ASSERT_EQUAL(kNoButton, c.profile().remap[8]);
  TEST_ASSERT_TRUE(isValid(c));
  t = tap(m, c, B2, t);     // volta ao menu principal (continua aberto)
  TEST_ASSERT_TRUE(m.isOpen());
}

void test_menu_confirm_commands() {
  Menu m;
  Config c;
  uint32_t t = openMenu(m, c);
  for (int i = 0; i < 25; ++i) t = tap(m, c, DOWN, t);  // FABRICA
  t = tap(m, c, B1, t);
  t = tap(m, c, B2, t);   // desiste
  TEST_ASSERT_TRUE(m.isOpen());
  MenuCommand cmd;
  t = tap(m, c, B1, t);
  t = tap(m, c, B1, t, &cmd);
  TEST_ASSERT_EQUAL(static_cast<int>(MenuCommand::Factory), static_cast<int>(cmd));
  TEST_ASSERT_FALSE(m.isOpen());

  Menu w;
  t = openMenu(w, c, t);
  t = tap(w, c, UP, t);   // dá a volta: SAIR
  t = tap(w, c, UP, t);   // FABRICA
  t = tap(w, c, UP, t);   // MODO WIFI
  t = tap(w, c, B1, t);
  t = tap(w, c, B1, t, &cmd);
  TEST_ASSERT_EQUAL(static_cast<int>(MenuCommand::WebMode), static_cast<int>(cmd));
}

void test_menu_render_main_and_usb_note() {
  Menu m;
  Config c;
  uint32_t t = openMenu(m, c);
  MenuView v;
  m.render(c, MenuInfo{}, v);
  TEST_ASSERT_EQUAL_STRING("PERFIL    P1 PERFIL 1", v.line[1]);
  TEST_ASSERT_EQUAL_STRING("SOCD           NEUTRO", v.line[2]);
  for (int i = 0; i < 8; ++i) t = tap(m, c, DOWN, t);  // MODO USB
  t = tap(m, c, RIGHT, t);
  TEST_ASSERT_EQUAL(static_cast<int>(InputMode::XInput), static_cast<int>(c.mode));
  m.render(c, MenuInfo{}, v);
  TEST_ASSERT_EQUAL_STRING("MENU REINICIA AO SAIR", v.line[0]);
  for (uint8_t i = 0; i < kMenuLines; ++i) TEST_ASSERT_TRUE(strlen(v.line[i]) <= kMenuCols);
}

void test_menu_telemetry_screen() {
  Menu m;
  Config c;
  uint32_t t = openMenu(m, c);
  for (int i = 0; i < 21; ++i) t = tap(m, c, DOWN, t);  // TELEMETRIA
  t = tap(m, c, B1, t);
  TEST_ASSERT_TRUE(m.showsTelemetry());
  uint32_t presses[kButtons] = {}, bounces[kButtons] = {};
  presses[4] = 10;
  bounces[6] = 3;
  bounces[4] = 1;
  MenuInfo info;
  info.version = "2.1.0";
  info.loopsPerSecond = 123456;
  info.presses = presses;
  info.bounces = bounces;
  info.loopP99Us = 250;
  info.maxGapUs = 900;
  int8_t gpio[kButtons];
  for (uint8_t i = 0; i < kButtons; ++i) gpio[i] = static_cast<int8_t>(i + 1);
  gpio[16] = -1;
  info.gpio = gpio;
  MenuView v;
  m.render(c, info, v);
  TEST_ASSERT_EQUAL_STRING("V2.1.0 123456 LEIT/S", v.line[1]);
  TEST_ASSERT_EQUAL_STRING("P99 250US MAX 900US", v.line[2]);
  TEST_ASSERT_EQUAL_STRING("< UP    GPIO 1     >", v.line[3]);
  // ← dá a volta até A1 (sem pino); → x5 chega em B1 (bit 4)
  t = tap(m, c, LEFT, t);
  m.render(c, info, v);
  TEST_ASSERT_EQUAL_STRING("< A1    SEM PINO   >", v.line[3]);
  for (int i = 0; i < 5; ++i) t = tap(m, c, RIGHT, t);
  m.render(c, info, v);
  TEST_ASSERT_EQUAL_STRING("< B1    GPIO 5     >", v.line[3]);
  TEST_ASSERT_EQUAL_STRING("APERTOS 10", v.line[4]);
  TEST_ASSERT_EQUAL_STRING("REPIQUES 1", v.line[5]);
  for (uint8_t i = 0; i < kMenuLines; ++i) TEST_ASSERT_TRUE(strlen(v.line[i]) <= kMenuCols);
  MenuCommand cmd;
  t = tap(m, c, B1, t, &cmd);
  TEST_ASSERT_EQUAL(static_cast<int>(MenuCommand::ResetTelemetry), static_cast<int>(cmd));
  TEST_ASSERT_TRUE(m.isOpen());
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
  RUN_TEST(test_rotation_steps_clockwise);
  RUN_TEST(test_config_orientation_roundtrip_and_validation);
  RUN_TEST(test_config_reads_format_v1);
  RUN_TEST(test_web_combo_is_start_alone);
  RUN_TEST(test_wifi_password_rules);
  RUN_TEST(test_telemetry_counts_presses_and_bounces);
  RUN_TEST(test_telemetry_loop_rate);
  RUN_TEST(test_dns_answers_type_a);
  RUN_TEST(test_dns_other_types_and_bad_packets);
  RUN_TEST(test_status_json);
  RUN_TEST(test_info_json_escapes);
  RUN_TEST(test_menu_opens_after_hold_and_blocks_game);
  RUN_TEST(test_menu_needs_exact_combo_and_no_lock);
  RUN_TEST(test_menu_changes_values_and_closes_without_leak);
  RUN_TEST(test_menu_ignores_opening_buttons_until_released);
  RUN_TEST(test_menu_repeat_and_idle_timeout);
  RUN_TEST(test_menu_remap_screen);
  RUN_TEST(test_menu_confirm_commands);
  RUN_TEST(test_menu_render_main_and_usb_note);
  RUN_TEST(test_menu_telemetry_screen);
  return UNITY_END();
}
