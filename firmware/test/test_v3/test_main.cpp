// Testes das partes novas do formato 3 / protocolo 3: migração e blobs
// "golden", modo torneio, Switch, teclado, modo seguro, 4 direções,
// orientação, conformidade, histórico, histogramas, layout HID, debounce com
// confirmação, relatórios de feature, regras do Wi-Fi e itens novos do menu.
// Rodar no PC:  pio test -e native
#include <unity.h>

#include <initializer_list>
#include <stdio.h>
#include <string.h>

#include "buttons.h"
#include "config.h"
#include "conformity.h"
#include "consoles.h"
#include "debounce.h"
#include "feature.h"
#include "fourway.h"
#include "hold_confirm.h"
#include "hotkeys.h"
#include "input_history.h"
#include "keyboard.h"
#include "latency_stats.h"
#include "menu.h"
#include "report.h"
#include "safe_mode.h"
#include "screen_saver.h"
#include "telemetry.h"
#include "web_api.h"

using namespace btn;

void setUp() {}
void tearDown() {}

namespace {

size_t fromHex(const char* hex, uint8_t* out, size_t cap) {
  size_t n = 0;
  auto val = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
  };
  while (*hex && n < cap) {
    if (*hex == ' ') {
      ++hex;
      continue;
    }
    out[n++] = static_cast<uint8_t>(val(hex[0]) << 4 | val(hex[1]));
    hex += 2;
  }
  return n;
}

// ------------------------------------------------ blobs "golden" (fixos) ----
// Gravados por firmware de verdade? Não: escritos à mão a partir da
// especificação de cada formato (config.h), e congelados aqui. Se um teste
// destes quebrar, o firmware novo deixou de ler a flash dos antigos.
#define PERFIS_V2                                                       \
  "01 00 00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f 10 "           \
  "00 01 00 01 02 03 05 04 06 07 08 09 0a 0b 0c 0d 0e 0f 10 "           \
  "03 02 00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f ff "           \
  "04 00 00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f 10"

// v1 (firmware 2.0): XInput, trava, perfil 3.
const char* kGoldenV1 = "01 01 01 02 " PERFIS_V2;
// v2 (firmware 2.1): igual + giro 270°.
const char* kGoldenV2 = "02 01 01 02 03 " PERFIS_V2;
// v3: Switch, sem trava, perfil 2, orientação 6 (espelho + 180°), debounce
// 1000 µs, confirmação, layout Android, contraste 0x40, apaga em 5 min, tela
// Stick, XInput arcade stick; perfil 1 com 4 direções.
const char* kGoldenV3 =
    "03 02 00 01 06 e8 03 01 01 40 05 01 01 "
    "01 00 00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f 10 01 "
    "00 01 00 01 02 03 05 04 06 07 08 09 0a 0b 0c 0d 0e 0f 10 00 "
    "03 02 00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f ff 00 "
    "04 00 00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f 10 00";

void checkGoldenProfiles(const Config& c) {
  TEST_ASSERT_EQUAL(SocdMode::Neutral, c.profiles[0].socd);
  TEST_ASSERT_EQUAL(SocdMode::UpPriority, c.profiles[1].socd);
  TEST_ASSERT_EQUAL(DpadMode::LeftStick, c.profiles[1].dpad);
  TEST_ASSERT_EQUAL_UINT8(5, c.profiles[1].remap[4]);
  TEST_ASSERT_EQUAL_UINT8(4, c.profiles[1].remap[5]);
  TEST_ASSERT_EQUAL(SocdMode::FirstWin, c.profiles[2].socd);
  TEST_ASSERT_EQUAL(DpadMode::RightStick, c.profiles[2].dpad);
  TEST_ASSERT_EQUAL_UINT8(kNoButton, c.profiles[2].remap[16]);
  TEST_ASSERT_EQUAL(SocdMode::Bypass, c.profiles[3].socd);
}

}  // namespace

// ------------------------------------------------------------- formato ----

void test_golden_v1() {
  uint8_t b[kConfigSize];
  const size_t n = fromHex(kGoldenV1, b, sizeof(b));
  TEST_ASSERT_EQUAL_UINT32(kConfigSizeV1, n);
  Config c;
  TEST_ASSERT_TRUE(decodeConfig(b, n, c));
  TEST_ASSERT_EQUAL(InputMode::XInput, c.mode);
  TEST_ASSERT_TRUE(c.lockMenu);
  TEST_ASSERT_EQUAL_UINT8(2, c.active);
  TEST_ASSERT_EQUAL_UINT8(0, c.orientation);
  TEST_ASSERT_EQUAL_UINT16(kDebounceDefaultUs, c.debounceUs);
  TEST_ASSERT_EQUAL_UINT8(kOledContrastDefault, c.oledContrast);
  TEST_ASSERT_FALSE(c.profiles[0].fourWay);
  checkGoldenProfiles(c);
  const LoadResult r = loadConfig(b, n, c);
  TEST_ASSERT_EQUAL(LoadStatus::Ok, r.status);
  TEST_ASSERT_EQUAL_UINT8(1, r.version);
  // Migração: o v1 lido gera um v3 diferente, então vale gravar.
  TEST_ASSERT_TRUE(configNeedsWrite(b, n, c));
}

void test_golden_v2_rotation_becomes_orientation() {
  uint8_t b[kConfigSize];
  const size_t n = fromHex(kGoldenV2, b, sizeof(b));
  TEST_ASSERT_EQUAL_UINT32(kConfigSizeV2, n);
  Config c;
  TEST_ASSERT_TRUE(decodeConfig(b, n, c));
  TEST_ASSERT_EQUAL_UINT8(3, c.orientation);
  TEST_ASSERT_EQUAL(InputMode::XInput, c.mode);
  checkGoldenProfiles(c);
  // v2 não conhece espelho: giro 4..7 no v2 é inválido.
  b[4] = 4;
  TEST_ASSERT_FALSE(decodeConfig(b, n, c));
}

void test_golden_v3_roundtrip() {
  uint8_t b[kConfigSize];
  const size_t n = fromHex(kGoldenV3, b, sizeof(b));
  TEST_ASSERT_EQUAL_UINT32(kConfigSizeV3, n);
  Config c;
  TEST_ASSERT_TRUE(decodeConfig(b, n, c));
  TEST_ASSERT_EQUAL(InputMode::Switch, c.mode);
  TEST_ASSERT_FALSE(c.lockMenu);
  TEST_ASSERT_EQUAL_UINT8(1, c.active);
  TEST_ASSERT_EQUAL_UINT8(6, c.orientation);
  TEST_ASSERT_EQUAL_UINT16(1000, c.debounceUs);
  TEST_ASSERT_TRUE(c.debounceConfirm);
  TEST_ASSERT_EQUAL(HidLayout::Android, c.hidLayout);
  TEST_ASSERT_EQUAL_UINT8(0x40, c.oledContrast);
  TEST_ASSERT_EQUAL_UINT8(5, c.oledSleepMin);
  TEST_ASSERT_EQUAL(OledLayout::Stick, c.oledLayout);
  TEST_ASSERT_EQUAL(XInputSubtype::ArcadeStick, c.xinputSubtype);
  TEST_ASSERT_TRUE(c.profiles[0].fourWay);
  TEST_ASSERT_FALSE(c.profiles[1].fourWay);
  checkGoldenProfiles(c);
  // Campos novos do v4 no padrão (migração).
  TEST_ASSERT_EQUAL_STRING("Perfil 3", c.profiles[2].name);
  TEST_ASSERT_TRUE(c.profiles[3].enabled);
  TEST_ASSERT_EQUAL(TargetGame::Free, c.profiles[0].targetGame);
  TEST_ASSERT_EQUAL_UINT32(0, c.profiles[0].toggleMask);
  TEST_ASSERT_EQUAL_STRING("", c.usbName);
  TEST_ASSERT_FALSE(c.wifiDisabled);
  TEST_ASSERT_FALSE(c.xinputFull);
  // O v3 lido regrava como v4 (os 13 primeiros bytes iguais, menos a versão).
  TEST_ASSERT_TRUE(configNeedsWrite(b, n, c));
  uint8_t again[kConfigSize];
  TEST_ASSERT_EQUAL_UINT32(kConfigSize, encodeConfig(c, again));
  TEST_ASSERT_EQUAL_HEX8(kFormatVersion, again[0]);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(b + 1, again + 1, kGlobalSizeV3 - 1);
  for (uint8_t i = 0; i < kProfiles; ++i)
    TEST_ASSERT_EQUAL_HEX8_ARRAY(b + kGlobalSizeV3 + i * kProfileSizeV3,
                                 again + kGlobalSize + i * kProfileSize, kProfileSizeV3);
  TEST_ASSERT_FALSE(configNeedsWrite(again, kConfigSize, c));  // igual: não grava
  c.oledContrast = 0x41;
  TEST_ASSERT_TRUE(configNeedsWrite(again, kConfigSize, c));
}

void test_v3_rejects_out_of_range_globals() {
  uint8_t b[kConfigSize];
  Config c;
  struct {
    size_t at;
    uint8_t v;
  } bad[] = {{1, 11}, {2, 2}, {3, 4}, {4, 8}, {6, 0x28} /* 10240 µs */, {7, 2}, {8, 2},
             {10, kOledSleepMaxMin + 1}, {11, 3}, {12, 2}};
  Config golden;
  const size_t n = fromHex(kGoldenV3, b, sizeof(b));
  TEST_ASSERT_TRUE(decodeConfig(b, n, golden));
  for (const auto& x : bad) {
    fromHex(kGoldenV3, b, sizeof(b));
    b[x.at] = x.v;
    TEST_ASSERT_FALSE(decodeConfig(b, n, c));
    // A-P2.7: a leitura tolerante só volta aquele campo ao padrão; os perfis
    // (e o resto do global) ficam.
    const LoadResult r = loadConfig(b, n, c);
    TEST_ASSERT_EQUAL(LoadStatus::Recovered, r.status);
    TEST_ASSERT_TRUE(r.badGlobal);
    TEST_ASSERT_EQUAL_HEX8(0, r.badProfiles);
    for (uint8_t i = 0; i < kProfiles; ++i) TEST_ASSERT_TRUE(c.profiles[i] == golden.profiles[i]);
    TEST_ASSERT_TRUE(isValid(c));
  }
  fromHex(kGoldenV3, b, sizeof(b));
  b[kGlobalSizeV3 + 19] = 2;  // byte de 4 direções do perfil 1
  TEST_ASSERT_FALSE(decodeConfig(b, sizeof(b), c));
  TEST_ASSERT_FALSE(decodeConfig(b, kConfigSizeV3 - 1, c));  // curto
}

void test_load_recovers_profile_by_profile() {
  uint8_t b[kConfigSize];
  fromHex(kGoldenV3, b, sizeof(b));
  b[kGlobalSizeV3 + 2 * kProfileSizeV3] = 9;          // perfil 3: SOCD inválido
  b[kGlobalSizeV3 + 3 * kProfileSizeV3 + 5] = 0x40;   // perfil 4: remap inválido
  Config c;
  TEST_ASSERT_FALSE(decodeConfig(b, sizeof(b), c));  // o estrito recusa
  const LoadResult r = loadConfig(b, sizeof(b), c);
  TEST_ASSERT_EQUAL(LoadStatus::Recovered, r.status);
  TEST_ASSERT_EQUAL_HEX8(0x0C, r.badProfiles);
  TEST_ASSERT_TRUE(c.profiles[2] == defaultProfile(2));
  TEST_ASSERT_TRUE(c.profiles[3] == defaultProfile(3));
  TEST_ASSERT_TRUE(c.profiles[0].fourWay);  // os bons ficam
  TEST_ASSERT_EQUAL_UINT16(1000, c.debounceUs);
  TEST_ASSERT_TRUE(isValid(c));
}

void test_newer_format_is_read_only() {
  uint8_t b[kConfigSize + 10];
  fromHex(kGoldenV3, b, sizeof(b));
  b[0] = kFormatVersion + 1;
  TEST_ASSERT_TRUE(configIsReadOnly(b, sizeof(b)));
  Config c;
  c.active = 3;
  const LoadResult r = loadConfig(b, sizeof(b), c);
  TEST_ASSERT_EQUAL(LoadStatus::Newer, r.status);
  TEST_ASSERT_EQUAL_UINT8(kFormatVersion + 1, r.version);
  TEST_ASSERT_TRUE(c == Config{});
  TEST_ASSERT_FALSE(configNeedsWrite(b, sizeof(b), c));  // não grava por cima
  TEST_ASSERT_FALSE(decodeConfig(b, sizeof(b), c));
  // Os conhecidos não são somente leitura; vazio também não.
  b[0] = kFormatVersion;
  TEST_ASSERT_FALSE(configIsReadOnly(b, sizeof(b)));
  TEST_ASSERT_FALSE(configIsReadOnly(nullptr, 0));
  TEST_ASSERT_EQUAL(LoadStatus::Empty, loadConfig(nullptr, 0, c).status);
  TEST_ASSERT_TRUE(configNeedsWrite(nullptr, 0, c));
  b[0] = 0xFF;  // apagado: lixo, não "mais novo"
  TEST_ASSERT_FALSE(configIsReadOnly(b, sizeof(b)));
  TEST_ASSERT_EQUAL(LoadStatus::Invalid, loadConfig(b, sizeof(b), c).status);
}

void test_decode_profile_accepts_old_size() {
  uint8_t b[kProfileSize];
  Profile p;
  p.fourWay = true;
  p.remap[0] = 3;
  encodeProfile(p, b);
  Profile q;
  TEST_ASSERT_TRUE(decodeProfile(b, kProfileSizeV2, q));  // 19 bytes: sem 4 direções
  TEST_ASSERT_FALSE(q.fourWay);
  TEST_ASSERT_EQUAL_UINT8(3, q.remap[0]);
  TEST_ASSERT_TRUE(decodeProfile(b, kProfileSize, q));
  TEST_ASSERT_TRUE(q == p);
  TEST_ASSERT_FALSE(decodeProfile(b, kProfileSizeV2 - 1, q));
  TEST_ASSERT_FALSE(decodeProfile(nullptr, kProfileSize, q));
}

// ----------------------------------------------------- trava e combos ----

void test_boot_combos_respect_lock() {
  Config c;
  c.lockMenu = true;
  c.profiles[0].socd = SocdMode::UpPriority;
  const Config before = c;
  TEST_ASSERT_FALSE(applyBootCombo(S1 | S2 | A1, c));  // fábrica: ignorado
  TEST_ASSERT_FALSE(applyBootCombo(S2 | A1, c));       // Bypass: ignorado
  TEST_ASSERT_FALSE(applyBootCombo(S2 | RIGHT, c));    // SOCD: ignorado
  TEST_ASSERT_FALSE(applyBootCombo(S1 | DOWN, c));     // D-pad: ignorado
  TEST_ASSERT_TRUE(c == before);
  TEST_ASSERT_FALSE(isWebConfigCombo(S2, c));          // Wi-Fi: ignorado
  TEST_ASSERT_TRUE(applyBootCombo(B2, c));             // modo USB: vale
  TEST_ASSERT_EQUAL(InputMode::XInput, c.mode);
  TEST_ASSERT_TRUE(applyBootCombo(R2, c));             // teclado: vale
  TEST_ASSERT_EQUAL(InputMode::Keyboard, c.mode);
  TEST_ASSERT_TRUE(c.lockMenu);
  c.lockMenu = false;
  TEST_ASSERT_TRUE(isWebConfigCombo(S2, c));
  TEST_ASSERT_FALSE(applyBootCombo(R2 | B1, c));
}

void test_locked_layer_does_nothing() {
  Hotkeys h;
  Config c;
  c.lockMenu = true;
  Action a;
  uint32_t t = 0;
  // S1+S2+→ com trava: nada de SOCD, e a saída não é zerada.
  TEST_ASSERT_EQUAL_HEX32(S1 | S2, h.process(S1 | S2, t += 1000, c, a));
  TEST_ASSERT_FALSE(h.layerActive());
  TEST_ASSERT_EQUAL_HEX32(S1 | S2 | RIGHT | B1, h.process(S1 | S2 | RIGHT | B1, t += 1000, c, a));
  TEST_ASSERT_EQUAL(Action::None, a);
  TEST_ASSERT_EQUAL_HEX32(B1 | RIGHT, applyLock(S1 | S2 | RIGHT | B1, c));
  h.process(S1 | S2 | B2, t += 1000, c, a);  // perfil: não troca
  TEST_ASSERT_EQUAL(Action::None, a);
  h.process(S1 | S2 | R3, t += 1000, c, a);
  TEST_ASSERT_FALSE(h.captureHeld());
  TEST_ASSERT_FALSE(h.takeSaveRequest());
}

void test_unlock_needs_two_second_hold() {
  Hotkeys h;
  Config c;
  c.lockMenu = true;
  Action a;
  const uint32_t combo = S1 | S2 | A1;
  h.process(0, 0, c, a);
  h.process(combo, 1000, c, a);
  h.process(combo, 1000 + kUnlockHoldUs - 1, c, a);
  TEST_ASSERT_EQUAL(Action::None, a);
  h.process(S1 | S2, 1000 + kUnlockHoldUs, c, a);  // soltou A1: recomeça
  h.process(combo, 2000 + kUnlockHoldUs, c, a);
  h.process(combo, 2000 + 2 * kUnlockHoldUs - 1, c, a);
  TEST_ASSERT_EQUAL(Action::None, a);
  const uint32_t out = h.process(combo | B1, 2000 + 2 * kUnlockHoldUs, c, a);
  TEST_ASSERT_EQUAL(Action::Unlock, a);
  TEST_ASSERT_EQUAL_HEX32(0, out);  // o que está segurado fica fora do jogo
  TEST_ASSERT_TRUE(applyAction(a, c));
  TEST_ASSERT_FALSE(c.lockMenu);
  h.markChanged();
  // Ainda segurando (destravado): camada aberta, nada vaza, nada repete.
  TEST_ASSERT_EQUAL_HEX32(0, h.process(combo, 3000 + 2 * kUnlockHoldUs, c, a));
  TEST_ASSERT_EQUAL(Action::None, a);
  h.process(0, 4000 + 2 * kUnlockHoldUs, c, a);
  TEST_ASSERT_TRUE(h.takeSaveRequest());
  TEST_ASSERT_EQUAL_HEX32(B1, h.process(B1, 5000 + 2 * kUnlockHoldUs, c, a));
}

void test_lock_from_layer_needs_release_before_unlock_count() {
  Hotkeys h;
  Config c;
  Action a;
  h.process(S1 | S2, 0, c, a);
  h.process(S1 | S2 | A1, 1000, c, a);
  TEST_ASSERT_EQUAL(Action::ToggleLock, a);
  TEST_ASSERT_TRUE(applyAction(a, c));
  TEST_ASSERT_TRUE(c.lockMenu);
  h.markChanged();
  // Continua segurando S1+S2+A1 por muito tempo: não destrava sozinho.
  for (uint32_t t = 2000; t < 3 * kUnlockHoldUs; t += 100000) {
    h.process(S1 | S2 | A1, t, c, a);
    TEST_ASSERT_EQUAL(Action::None, a);
  }
  TEST_ASSERT_EQUAL_HEX32(0, h.process(S1 | A1, 3 * kUnlockHoldUs, c, a));  // presos até soltar
  TEST_ASSERT_TRUE(h.takeSaveRequest());
  // ToggleLock nunca desliga.
  TEST_ASSERT_FALSE(applyAction(Action::ToggleLock, c));
  TEST_ASSERT_TRUE(c.lockMenu);
}

void test_capture_in_switch_layer() {
  Hotkeys h;
  Config c;
  Action a;
  h.process(S1 | S2 | R3, 0, c, a);
  TEST_ASSERT_FALSE(h.captureHeld());  // modo HID: nada
  c.mode = InputMode::Switch;
  TEST_ASSERT_EQUAL_HEX32(0, h.process(S1 | S2 | R3, 1000, c, a));
  TEST_ASSERT_TRUE(h.captureHeld());
  h.process(S1 | S2, 2000, c, a);
  TEST_ASSERT_FALSE(h.captureHeld());
  const SwitchReport r = buildSwitchReport(CAPTURE | B1, DpadMode::Dpad);
  TEST_ASSERT_EQUAL_HEX16(sbtn::CAPTURE | sbtn::B, r.buttons);
  TEST_ASSERT_EQUAL_HEX32(0, buildReport(CAPTURE, DpadMode::Dpad).buttons);  // HID ignora
}

void test_switch_bypass_is_neutral() {
  Config c;
  c.profile().socd = SocdMode::Bypass;
  TEST_ASSERT_EQUAL(SocdMode::Bypass, effectiveSocd(c));
  TEST_ASSERT_TRUE(bypassActive(c));
  c.mode = InputMode::Switch;
  TEST_ASSERT_EQUAL(SocdMode::Neutral, effectiveSocd(c));
  TEST_ASSERT_FALSE(bypassActive(c));
  TEST_ASSERT_EQUAL(SocdMode::Bypass, c.profile().socd);  // config não muda
  TEST_ASSERT_EQUAL(SocdMode::LastWin, effectiveSocd(SocdMode::LastWin, InputMode::Switch));
}

void test_config_change_allowed_rules() {
  Config cur, next;
  next.mode = InputMode::Switch;
  TEST_ASSERT_TRUE(configChangeAllowed(cur, next));
  cur.lockMenu = true;
  next.lockMenu = true;
  TEST_ASSERT_FALSE(configChangeAllowed(cur, next));  // modo com trava
  next.mode = cur.mode;
  next.profiles[0].socd = SocdMode::UpPriority;
  TEST_ASSERT_TRUE(configChangeAllowed(cur, next));   // perfil: pode
  next.lockMenu = false;
  TEST_ASSERT_FALSE(configChangeAllowed(cur, next));  // destravar: não
}

// ---------------------------------------------------- teclado e HID ----

void test_keyboard_report_gp2040_map() {
  uint8_t r[kKeyboardReportSize];
  buildKeyboardReport(UP | B1 | B2 | B3 | B4, r);
  TEST_ASSERT_EQUAL_HEX8(0x01 | 0x02 | 0x04, r[0]);  // Ctrl, Shift, Alt
  TEST_ASSERT_EQUAL_HEX8(0, r[1]);
  TEST_ASSERT_EQUAL_HEX8(0x52, r[2]);  // ↑
  TEST_ASSERT_EQUAL_HEX8(0x1D, r[3]);  // Z
  TEST_ASSERT_EQUAL_HEX8(0, r[4]);
  buildKeyboardReport(S2 | A1 | LEFT, r);
  TEST_ASSERT_EQUAL_HEX8(0, r[0]);
  TEST_ASSERT_EQUAL_HEX8(0x50, r[2]);
  TEST_ASSERT_EQUAL_HEX8(0x1E, r[3]);  // 1
  TEST_ASSERT_EQUAL_HEX8(0x26, r[4]);  // 9
  // 7 teclas comuns: ErrorRollOver, modificadores continuam.
  buildKeyboardReport(UP | RIGHT | L1 | R1 | L2 | R2 | S1 | B1, r);
  TEST_ASSERT_EQUAL_HEX8(0x02, r[0]);
  for (int i = 2; i < 8; ++i) TEST_ASSERT_EQUAL_HEX8(hidkey::ERROR_ROLLOVER, r[i]);
  buildKeyboardReport(UP | RIGHT | L1 | R1 | L2 | R2, r);  // 6: cabe
  TEST_ASSERT_EQUAL_HEX8(0x4F, r[3]);
  TEST_ASSERT_EQUAL_HEX8(0x1B, r[7]);
}

void test_hid_android_layout() {
  const GamepadReport d = buildReport(B1 | L3 | R3 | A1, DpadMode::Dpad);
  TEST_ASSERT_EQUAL_HEX32((1u << 1) | (1u << 10) | (1u << 11) | (1u << 12), d.buttons);
  const GamepadReport a = buildReport(B1 | L3 | R3 | A1, DpadMode::Dpad, HidLayout::Android);
  TEST_ASSERT_EQUAL_HEX32((1u << 0) | (1u << 13) | (1u << 14) | (1u << 12), a.buttons);
  TEST_ASSERT_EQUAL(3, hidButtonBit(B3, HidLayout::Android));
  TEST_ASSERT_EQUAL(4, hidButtonBit(B4, HidLayout::Android));
  TEST_ASSERT_EQUAL(11, hidButtonBit(S2, HidLayout::Android));
  TEST_ASSERT_EQUAL(0, hidButtonBit(B3, HidLayout::DInput));
  TEST_ASSERT_EQUAL(-1, hidButtonBit(UP, HidLayout::DInput));
  // Nenhum bit repetido nas duas tabelas.
  for (HidLayout l : {HidLayout::DInput, HidLayout::Android}) {
    uint32_t seen = 0;
    for (uint8_t i = 4; i < kButtons; ++i) {
      const int b = hidButtonBit(1u << i, l);
      TEST_ASSERT_TRUE(b >= 0 && b < 16);
      TEST_ASSERT_EQUAL_HEX32(0, seen & (1u << b));
      seen |= 1u << b;
    }
  }
}

void test_xinput_subtype_byte() {
  TEST_ASSERT_EQUAL_HEX8(0x01, xinputSubtypeByte(0));
  TEST_ASSERT_EQUAL_HEX8(0x03, xinputSubtypeByte(1));
}

// --------------------------------------------------------- modo seguro ----

void test_safe_mode_after_three_crashes() {
  SafeModeCounter c;
  memset(&c, 0xA5, sizeof(c));  // lixo da RAM do RTC
  TEST_ASSERT_FALSE(safeModeDecide(ResetKind::Panic, c));  // lixo: zera (sem contar)
  TEST_ASSERT_EQUAL_UINT8(0, c.crashes);
  TEST_ASSERT_FALSE(safeModeDecide(ResetKind::PowerOn, c));
  TEST_ASSERT_FALSE(safeModeDecide(ResetKind::Panic, c));
  TEST_ASSERT_FALSE(safeModeDecide(ResetKind::Watchdog, c));
  TEST_ASSERT_TRUE(safeModeDecide(ResetKind::Brownout, c));  // 3º seguido
  TEST_ASSERT_TRUE(safeModeDecide(ResetKind::Panic, c));     // continua
  TEST_ASSERT_FALSE(safeModeDecide(ResetKind::PowerOn, c));  // tirar o cabo: sai
  TEST_ASSERT_FALSE(safeModeDecide(ResetKind::Panic, c));
  TEST_ASSERT_FALSE(safeModeDecide(ResetKind::Software, c));  // reinício normal zera
  TEST_ASSERT_FALSE(safeModeDecide(ResetKind::Panic, c));
  TEST_ASSERT_FALSE(safeModeDecide(ResetKind::Panic, c));
  safeModeMarkStable(c);  // rodou 30 s: zera
  TEST_ASSERT_FALSE(safeModeDecide(ResetKind::Panic, c));
  TEST_ASSERT_FALSE(safeModeDecide(ResetKind::Other, c));
  TEST_ASSERT_EQUAL_UINT8(0, c.crashes);
  // Brownout com o RTC perdido já conta 1.
  memset(&c, 0, sizeof(c));
  TEST_ASSERT_FALSE(safeModeDecide(ResetKind::Brownout, c));
  TEST_ASSERT_EQUAL_UINT8(1, c.crashes);
  TEST_ASSERT_EQUAL_STRING("panico", resetKindName(ResetKind::Panic));
  TEST_ASSERT_EQUAL_STRING("energia", resetKindName(ResetKind::PowerOn));
  TEST_ASSERT_EQUAL_STRING("watchdog", resetKindName(ResetKind::Watchdog));
  TEST_ASSERT_EQUAL_STRING("outro", resetKindName(static_cast<ResetKind>(77)));
}

void test_safe_mode_counter_saturates() {
  SafeModeCounter c;
  safeModeDecide(ResetKind::PowerOn, c);
  for (int i = 0; i < 300; ++i) TEST_ASSERT_EQUAL(i >= 2, safeModeDecide(ResetKind::Watchdog, c));
  TEST_ASSERT_EQUAL_UINT8(0xFF, c.crashes);
}

// ------------------------------------------------ 4 direções e orientação ----

void test_four_way_latest_cardinal_wins() {
  FourWayFilter f;
  TEST_ASSERT_EQUAL_HEX32(UP | B1, f.apply(UP | B1));
  TEST_ASSERT_EQUAL_HEX32(RIGHT, f.apply(UP | RIGHT));   // → é o mais novo
  TEST_ASSERT_EQUAL_HEX32(UP, f.apply(UP));              // soltou →: volta ao ↑
  TEST_ASSERT_EQUAL_HEX32(LEFT, f.apply(UP | LEFT));
  TEST_ASSERT_EQUAL_HEX32(DOWN, f.apply(UP | LEFT | DOWN));
  TEST_ASSERT_EQUAL_HEX32(LEFT, f.apply(UP | LEFT));     // o anterior mais recente
  TEST_ASSERT_EQUAL_HEX32(0, f.apply(0));
  // Duas na mesma varredura: desempate fixo (↑ > ↓ > ← > →).
  TEST_ASSERT_EQUAL_HEX32(UP, f.apply(UP | RIGHT));
  f.reset();
  TEST_ASSERT_EQUAL_HEX32(DOWN, f.apply(DOWN | LEFT));
}

void test_orientation_mirror() {
  // 4 = só espelho; 5 = espelho e 90°.
  TEST_ASSERT_EQUAL_HEX32(RIGHT | B2, applyOrientation(LEFT | B2, 4));
  TEST_ASSERT_EQUAL_HEX32(UP, applyOrientation(UP, 4));
  TEST_ASSERT_EQUAL_HEX32(DOWN, applyOrientation(RIGHT, 1));
  TEST_ASSERT_EQUAL_HEX32(UP, applyOrientation(RIGHT, 5));   // → espelha em ←, gira: ↑
  TEST_ASSERT_EQUAL_HEX32(DOWN, applyOrientation(UP, 6));
  TEST_ASSERT_EQUAL_HEX32(LEFT, applyOrientation(UP, 7));
  TEST_ASSERT_EQUAL_HEX32(LEFT | RIGHT, applyOrientation(LEFT | RIGHT, 4));
}

// --------------------------------------------------------- conformidade ----

void test_conformity_warnings() {
  Profile p;
  TEST_ASSERT_EQUAL_HEX8(0, conformityFlags(p));
  p.remap[4] = 0;  // B1 físico manda ↑: duas fontes de ↑
  ConformityReport r = checkConformity(p);
  TEST_ASSERT_EQUAL_HEX8(conformity::kDuplicateDirection, r.flags);
  TEST_ASSERT_EQUAL_HEX32(UP, r.directions);
  p = Profile{};
  p.remap[16] = 5;  // A1 vira B2
  r = checkConformity(p);
  TEST_ASSERT_EQUAL_HEX8(conformity::kDuplicateAttack, r.flags);
  TEST_ASSERT_EQUAL_HEX32(B2, r.attacks);
  p.remap[13] = 12;  // S2 vira S1: não é ataque nem direção
  TEST_ASSERT_EQUAL_HEX8(conformity::kDuplicateAttack, conformityFlags(p));
  p.remap[5] = kNoButton;  // B2 físico desligado: sobra só o A1 em B2
  TEST_ASSERT_EQUAL_HEX8(0, conformityFlags(p));
  TEST_ASSERT_EQUAL_STRING("DIRECAO_DUPLICADA", conformityCode(conformity::kDuplicateDirection));
  TEST_ASSERT_EQUAL_STRING("ATAQUE_DUPLICADO", conformityCode(conformity::kDuplicateAttack));
  TEST_ASSERT_EQUAL_STRING("DIRECAO_E_ALAVANCA", conformityCode(conformity::kDirectionAndLever));
  TEST_ASSERT_NULL(conformityCode(0x80));
  TEST_ASSERT_EQUAL_STRING("DIR DUPLICADA", conformityShortText(3));
  TEST_ASSERT_EQUAL_STRING("ATQ DUPLICADO", conformityShortText(2));
  // A-P3.73: reservado e nunca gerado; sem texto curto.
  TEST_ASSERT_EQUAL_STRING("", conformityShortText(conformity::kDirectionAndLever));
  TEST_ASSERT_EQUAL_STRING("", conformityShortText(0));
}

// ------------------------------------------------------------ histórico ----

void test_history_numpad_notation() {
  TEST_ASSERT_EQUAL_UINT8(5, numpadDirection(0));
  TEST_ASSERT_EQUAL_UINT8(2, numpadDirection(DOWN));
  TEST_ASSERT_EQUAL_UINT8(3, numpadDirection(DOWN | RIGHT));
  TEST_ASSERT_EQUAL_UINT8(7, numpadDirection(UP | LEFT));
  TEST_ASSERT_EQUAL_UINT8(5, numpadDirection(LEFT | RIGHT));
  TEST_ASSERT_EQUAL_UINT8(8, numpadDirection(UP | LEFT | RIGHT));

  InputHistory h;
  uint32_t t = 1000000;
  h.update(0, t);
  h.update(DOWN, t += 16000);
  h.update(DOWN | RIGHT, t += 16000);
  h.update(RIGHT, t += 17000);
  h.update(RIGHT | B3, t += 5000);
  h.update(RIGHT | B3, t += 5000);  // segurando: nada novo
  TEST_ASSERT_EQUAL_UINT8(4, h.size());
  char line[22];
  formatHistoryLine(h, line, sizeof(line));
  TEST_ASSERT_EQUAL_STRING("2366+B3", line);
  TEST_ASSERT_EQUAL_UINT8(6, h.at(0).dir);
  TEST_ASSERT_EQUAL_HEX32(B3, h.at(0).buttons);
  TEST_ASSERT_EQUAL_UINT32(5, h.at(0).dtMs);
  TEST_ASSERT_EQUAL_UINT32(16, h.at(3).dtMs);

  // Neutro entre dois 6 some: "66" (dash). Pausa longa vira espaço.
  h.update(0, t += 50000);
  h.update(RIGHT, t += 30000);
  h.update(0, t += 30000);
  h.update(RIGHT, t += 30000);
  h.update(0, t += 900000);
  h.update(B1, t += 10000);
  formatHistoryLine(h, line, sizeof(line));
  TEST_ASSERT_EQUAL_STRING("2366+B366 5+B1", line);
  char tok[16];
  TEST_ASSERT_EQUAL_UINT32(4, formatHistoryEntry(h.at(0), tok, sizeof(tok)));
  TEST_ASSERT_EQUAL_STRING("5+B1", tok);
  TEST_ASSERT_EQUAL_UINT32(0, formatHistoryEntry(h.at(0), tok, 3));  // não cabe
  // Linha curta: corta as mais antigas.
  formatHistoryLine(h, line, 8);
  TEST_ASSERT_EQUAL_STRING("66 5+B1", line);

  const uint32_t rev = h.revision();
  h.clear();
  TEST_ASSERT_EQUAL_UINT8(0, h.size());
  TEST_ASSERT_NOT_EQUAL(rev, h.revision());
  TEST_ASSERT_EQUAL_UINT8(5, h.at(0).dir);  // fora da faixa: vazio
  formatHistoryLine(h, line, sizeof(line));
  TEST_ASSERT_EQUAL_STRING("", line);
}

void test_history_wraps_ring() {
  InputHistory h;
  uint32_t t = 0;
  for (int i = 0; i < 40; ++i) h.update((i & 1) ? B1 : 0, t += 1000);
  TEST_ASSERT_EQUAL_UINT8(InputHistory::kSize, h.size());
  TEST_ASSERT_EQUAL_HEX32(B1, h.at(0).buttons);
  char line[64];
  formatHistoryLine(h, line, sizeof(line));
  TEST_ASSERT_EQUAL_STRING("5+B15+B15+B15+B15+B15+B15+B15+B15+B15+B15+B15+B15+B15+B15+B1", line);  // 15 cabem em 63
}

// --------------------------------------------------------- histogramas ----

void test_log2_histogram() {
  Log2Histogram h;
  TEST_ASSERT_EQUAL_UINT32(0, h.percentile(50));
  TEST_ASSERT_EQUAL_UINT8(0, Log2Histogram::bucketOf(0));
  TEST_ASSERT_EQUAL_UINT8(1, Log2Histogram::bucketOf(1));
  TEST_ASSERT_EQUAL_UINT8(2, Log2Histogram::bucketOf(3));
  TEST_ASSERT_EQUAL_UINT8(11, Log2Histogram::bucketOf(1024));
  TEST_ASSERT_EQUAL_UINT8(32, Log2Histogram::bucketOf(0xFFFFFFFFu));
  TEST_ASSERT_EQUAL_UINT32(0xFFFFFFFFu, Log2Histogram::bucketUpper(32));
  for (int i = 0; i < 98; ++i) h.add(1000);  // balde 10: 512..1023
  h.add(5000);
  h.add(70000);
  TEST_ASSERT_EQUAL_UINT32(100, h.count());
  TEST_ASSERT_EQUAL_UINT32(1023, h.percentile(50));
  TEST_ASSERT_EQUAL_UINT32(8191, h.percentile(99));
  TEST_ASSERT_EQUAL_UINT32(70000, h.percentile(100));
  TEST_ASSERT_EQUAL_UINT32(1023, h.percentile(0));
  TEST_ASSERT_EQUAL_UINT32(70000, h.percentile(200));
  const HistSummary s = h.summary();
  TEST_ASSERT_EQUAL_UINT32(70000, s.max);
  TEST_ASSERT_EQUAL_UINT32(100, s.count);
  TEST_ASSERT_EQUAL_UINT32(98, h.bucket(10));
  TEST_ASSERT_EQUAL_UINT32(0, h.bucket(99));
  // Percentil nunca passa do máximo visto.
  Log2Histogram one;
  one.add(600);
  TEST_ASSERT_EQUAL_UINT32(600, one.percentile(99));
  h.reset();
  TEST_ASSERT_EQUAL_UINT32(0, h.count());
  TEST_ASSERT_EQUAL_UINT32(0, h.max());
}

void test_telemetry_loop_histogram() {
  Telemetry t;
  uint32_t now = 0;
  t.update(0, 0, now);
  for (int i = 0; i < 99; ++i) t.update(0, 0, now += 100);
  t.update(0, 0, now += 3000);
  TEST_ASSERT_EQUAL_UINT32(100, t.loopHistogram().count());
  TEST_ASSERT_EQUAL_UINT32(127, t.loopHistogram().percentile(50));
  TEST_ASSERT_EQUAL_UINT32(3000, t.loopHistogram().max());
  t.reset();
  TEST_ASSERT_EQUAL_UINT32(0, t.loopHistogram().count());
}

// -------------------------------------------------------------- debounce ----

namespace {
uint32_t gSecondRead = 0;
int gReads = 0;
uint32_t secondRead(void* ctx) {
  ++gReads;
  return ctx ? *static_cast<uint32_t*>(ctx) : gSecondRead;
}
}  // namespace

void test_debounce_confirm_rejects_glitch() {
  Debouncer d(3000);
  d.setConfirm(secondRead);
  TEST_ASSERT_TRUE(d.confirming());
  gReads = 0;
  gSecondRead = 0;  // pulso: a segunda leitura já voltou
  TEST_ASSERT_EQUAL_HEX32(0, d.update(B1, 100));
  TEST_ASSERT_EQUAL_UINT32(1, d.rejected());
  TEST_ASSERT_EQUAL(1, gReads);
  TEST_ASSERT_EQUAL_HEX32(0, d.update(0, 200));  // nada mudou: não lê de novo
  TEST_ASSERT_EQUAL(1, gReads);
  gSecondRead = B1 | B2;  // B1 confirmado; B2 não mudou na 1ª leitura
  TEST_ASSERT_EQUAL_HEX32(B1, d.update(B1, 300));
  // Soltura também é confirmada.
  gSecondRead = B1;
  TEST_ASSERT_EQUAL_HEX32(B1, d.update(0, 5000));
  TEST_ASSERT_EQUAL_UINT32(2, d.rejected());
  uint32_t ctxVal = 0;
  d.setConfirm(secondRead, &ctxVal);
  TEST_ASSERT_EQUAL_HEX32(0, d.update(0, 6000));
  d.setConfirm(nullptr);
  TEST_ASSERT_FALSE(d.confirming());
  d.setHoldoff(0);
  TEST_ASSERT_EQUAL_UINT32(0, d.holdoff());
  TEST_ASSERT_EQUAL_HEX32(B4, d.update(B4, 7000));
}

// ------------------------------------------------------ relatórios WebHID ----

void test_feature_info_roundtrip() {
  Config c;
  c.mode = InputMode::Keyboard;
  c.active = 2;
  c.orientation = 5;
  c.debounceUs = 2500;
  c.profiles[1].remap[4] = 0;  // aviso no perfil 2
  uint8_t b[feature::kInfoSize];
  TEST_ASSERT_EQUAL_UINT32(feature::kInfoSize,
                           feature::encodeInfo(c, feature::kFlagOled, feature::Status::Done, b));
  TEST_ASSERT_EQUAL_HEX8(4, b[0]);
  TEST_ASSERT_EQUAL_HEX8(3, b[4]);
  TEST_ASSERT_EQUAL_HEX8(4, b[7]);
  TEST_ASSERT_EQUAL_HEX8(5, b[8]);
  TEST_ASSERT_EQUAL_HEX8(0xC4, b[9]);
  TEST_ASSERT_EQUAL_HEX8(0x09, b[10]);
  TEST_ASSERT_EQUAL_HEX8(feature::kFlagOled, b[17]);
  TEST_ASSERT_EQUAL_HEX8(8, b[18]);
  TEST_ASSERT_EQUAL_HEX8(0, b[20]);
  TEST_ASSERT_EQUAL_HEX8(conformity::kDuplicateDirection, b[21]);
  Config d;
  TEST_ASSERT_EQUAL(feature::Status::Accepted, feature::decodeInfo(b, sizeof(b), Config{}, d));
  c.profiles[1] = defaultProfile(1);  // a info não leva perfis
  TEST_ASSERT_TRUE(c == d);
  b[0] = 3;
  TEST_ASSERT_EQUAL(feature::Status::BadMagic, feature::decodeInfo(b, sizeof(b), Config{}, d));
  b[0] = 4;
  b[10] = 0xFF;  // debounce enorme
  TEST_ASSERT_EQUAL(feature::Status::Invalid, feature::decodeInfo(b, sizeof(b), Config{}, d));
  TEST_ASSERT_EQUAL(feature::Status::Invalid, feature::decodeInfo(b, 9, Config{}, d));
  TEST_ASSERT_EQUAL(feature::Status::Invalid, feature::decodeInfo(nullptr, 24, Config{}, d));
  b[10] = 0x09;
  b[11] = 2;
  TEST_ASSERT_EQUAL(feature::Status::Invalid, feature::decodeInfo(b, sizeof(b), Config{}, d));
}

void test_feature_command_parse() {
  uint8_t b[feature::kCommandSize];
  feature::Command cmd;
  feature::encodeCommand(feature::Command::Bootloader, b);
  TEST_ASSERT_EQUAL_HEX8('L', b[0]);
  TEST_ASSERT_EQUAL_HEX8('V', b[1]);
  TEST_ASSERT_EQUAL(feature::Status::Accepted, feature::parseCommand(b, sizeof(b), cmd));
  TEST_ASSERT_EQUAL(feature::Command::Bootloader, cmd);
  b[3] = 0;
  TEST_ASSERT_EQUAL(feature::Status::BadCommand, feature::parseCommand(b, sizeof(b), cmd));
  b[3] = 12;
  TEST_ASSERT_EQUAL(feature::Status::BadCommand, feature::parseCommand(b, sizeof(b), cmd));
  const uint8_t old[1] = {2};  // protocolo 2: só o número do comando
  TEST_ASSERT_EQUAL(feature::Status::BadMagic, feature::parseCommand(old, 1, cmd));
  TEST_ASSERT_EQUAL(feature::Command::None, cmd);
  b[2] = 2;
  b[3] = 1;
  TEST_ASSERT_EQUAL(feature::Status::BadMagic, feature::parseCommand(b, sizeof(b), cmd));
  TEST_ASSERT_TRUE(feature::commandNeedsConfirm(feature::Command::Factory));
  TEST_ASSERT_TRUE(feature::commandNeedsConfirm(feature::Command::Bootloader));
  TEST_ASSERT_FALSE(feature::commandNeedsConfirm(feature::Command::SaveReboot));
  TEST_ASSERT_TRUE(feature::commandBlockedByLock(feature::Command::SaveReboot));
  TEST_ASSERT_FALSE(feature::commandBlockedByLock(feature::Command::Apply));
  TEST_ASSERT_FALSE(feature::commandBlockedByLock(feature::Command::MeasureOn));
  // Apagar o core dump também é recusado com a trava (modo torneio).
  TEST_ASSERT_TRUE(feature::commandBlockedByLock(feature::Command::ClearCrash));
  TEST_ASSERT_FALSE(feature::commandBlockedByLock(feature::Command::PollingTestOff));
  TEST_ASSERT_EQUAL(44, feature::reportSize(2));
  TEST_ASSERT_EQUAL(38, feature::reportSize(6));
  TEST_ASSERT_EQUAL(4, feature::reportSize(7));
  TEST_ASSERT_EQUAL(63, feature::reportSize(8));
  TEST_ASSERT_EQUAL(63, feature::reportSize(9));
  TEST_ASSERT_EQUAL(63, feature::reportSize(10));
  TEST_ASSERT_EQUAL(58, feature::reportSize(11));  // A-P3.15
  TEST_ASSERT_EQUAL(0, feature::reportSize(1));
  TEST_ASSERT_EQUAL(0, feature::reportSize(0));
  TEST_ASSERT_EQUAL(0, feature::reportSize(12));
}

void test_feature_stats_layout() {
  feature::Stats s;
  s.flags = feature::kStatMeasuring | feature::kStatLatencyValid;
  s.loopsPerSecond = 0x01020304;
  s.loop.p50 = 100;
  s.loop.p99 = 70000;  // satura
  s.loop.max = 0x1234;
  s.loop.count = 7;
  s.press.p50 = 900;
  s.release.count = 0xAABBCCDD;
  s.minFreeHeap = 123456;
  s.stackFree[2] = 0x0800;
  s.uptimeS = 3600;
  s.rejected = 70000;
  uint8_t b[feature::kStatsSize];
  TEST_ASSERT_EQUAL_UINT32(63, feature::encodeStats(s, b));
  TEST_ASSERT_EQUAL_HEX8(4, b[0]);
  TEST_ASSERT_EQUAL_HEX8(0x05, b[1]);
  TEST_ASSERT_EQUAL_HEX8(0x04, b[2]);
  TEST_ASSERT_EQUAL_HEX8(0x01, b[5]);
  TEST_ASSERT_EQUAL_HEX8(100, b[6]);
  TEST_ASSERT_EQUAL_HEX8(0xFF, b[8]);
  TEST_ASSERT_EQUAL_HEX8(0xFF, b[9]);
  TEST_ASSERT_EQUAL_HEX8(0x34, b[10]);
  TEST_ASSERT_EQUAL_HEX8(7, b[12]);
  TEST_ASSERT_EQUAL_HEX8(0x84, b[16]);  // 900
  TEST_ASSERT_EQUAL_HEX8(0x03, b[17]);
  TEST_ASSERT_EQUAL_HEX8(0xDD, b[32]);
  TEST_ASSERT_EQUAL_HEX8(0xAA, b[35]);
  TEST_ASSERT_EQUAL_HEX8(0x40, b[36]);  // 123456 = 0x0001E240
  TEST_ASSERT_EQUAL_HEX8(0x08, b[45]);
  TEST_ASSERT_EQUAL_HEX8(0x10, b[48]);  // 3600 = 0x0E10
  TEST_ASSERT_EQUAL_HEX8(0xFF, b[52]);
  TEST_ASSERT_EQUAL_HEX8(0, b[55]);
}

void test_feature_endpoint_staging_and_lock() {
  feature::Endpoint ep;
  Config cur;
  ep.publish(cur);
  uint8_t b[64];
  TEST_ASSERT_EQUAL(44, ep.get(feature::kIdInfo, b, sizeof(b)));
  TEST_ASSERT_EQUAL(0, ep.get(feature::kIdInfo, b, 10));  // buffer curto
  TEST_ASSERT_EQUAL(0, ep.get(1, b, sizeof(b)));
  TEST_ASSERT_EQUAL(0, ep.get(feature::kIdInfo, nullptr, 64));
  // Página muda perfil 2 e a info; o GET devolve o que está em uso (o
  // aplicado), não o que está em edição.
  Profile p;
  p.socd = SocdMode::LastWin;
  p.fourWay = true;
  encodeProfile(p, b);
  ep.set(feature::kIdProfile0 + 1, b, kProfileSize);
  TEST_ASSERT_EQUAL(feature::Status::Accepted, ep.status());
  uint8_t back[64];
  uint8_t inUse[kProfileSize];
  encodeProfile(cur.profiles[1], inUse);
  TEST_ASSERT_EQUAL(kProfileSize, ep.get(feature::kIdProfile0 + 1, back, sizeof(back)));
  TEST_ASSERT_EQUAL_HEX8_ARRAY(inUse, back, kProfileSize);
  ep.set(feature::kIdProfile0 + 1, b, kProfileSizeV2);  // página velha
  TEST_ASSERT_EQUAL(feature::Status::Invalid, ep.status());
  // Comando 1: aplica.
  feature::encodeCommand(feature::Command::Apply, b);
  ep.set(feature::kIdCommand, b, feature::kCommandSize);
  TEST_ASSERT_EQUAL(4, ep.get(feature::kIdCommand, back, sizeof(back)));
  TEST_ASSERT_EQUAL_HEX8(feature::Status::Accepted, back[3]);
  Config out;
  TEST_ASSERT_EQUAL(feature::Command::Apply, ep.take(out));
  TEST_ASSERT_TRUE(out.profiles[1] == p);
  TEST_ASSERT_EQUAL(feature::Command::None, ep.take(out));  // uma vez só
  cur = out;
  cur.lockMenu = true;
  ep.publish(cur);
  // Travado: reboot, fábrica e gravador recusados.
  for (feature::Command c : {feature::Command::SaveReboot, feature::Command::Factory,
                             feature::Command::Bootloader}) {
    feature::encodeCommand(c, b);
    ep.set(feature::kIdCommand, b, feature::kCommandSize);
    TEST_ASSERT_EQUAL(feature::Status::Locked, ep.status());
    TEST_ASSERT_EQUAL(feature::Command::None, ep.take(out));
  }
  // Travado: info trocando o modo ou destravando é recusada; o resto passa.
  Config want = cur;
  want.mode = InputMode::XInput;
  feature::encodeInfo(want, 0, feature::Status::Idle, b);
  ep.set(feature::kIdInfo, b, feature::kInfoSize);
  TEST_ASSERT_EQUAL(feature::Status::Locked, ep.status());
  want = cur;
  want.lockMenu = false;
  feature::encodeInfo(want, 0, feature::Status::Idle, b);
  ep.set(feature::kIdInfo, b, feature::kInfoSize);
  TEST_ASSERT_EQUAL(feature::Status::Locked, ep.status());
  want = cur;
  want.oledContrast = 1;
  feature::encodeInfo(want, 0, feature::Status::Idle, b);
  ep.set(feature::kIdInfo, b, feature::kInfoSize);
  TEST_ASSERT_EQUAL(feature::Status::Accepted, ep.status());
  TEST_ASSERT_EQUAL(feature::Command::None, ep.take(out));  // sem comando
  feature::encodeCommand(feature::Command::Apply, b);
  ep.set(feature::kIdCommand, b, feature::kCommandSize);
  TEST_ASSERT_EQUAL(feature::Command::Apply, ep.take(out));
  TEST_ASSERT_EQUAL_UINT8(1, out.oledContrast);
  cur = out;
  ep.publish(cur);
  ep.get(feature::kIdInfo, back, sizeof(back));
  TEST_ASSERT_EQUAL_HEX8(1, back[13]);
  // Medição e zerar continuam valendo com a trava.
  feature::encodeCommand(feature::Command::MeasureOn, b);
  ep.set(feature::kIdCommand, b, feature::kCommandSize);
  TEST_ASSERT_EQUAL(feature::Command::MeasureOn, ep.take(out));
  ep.setStatus(feature::Status::Done);
  TEST_ASSERT_EQUAL(feature::Status::Done, ep.status());
  // Estatísticas: só leitura.
  feature::Stats st;
  st.uptimeS = 9;
  ep.setStats(st);
  TEST_ASSERT_EQUAL(63, ep.get(feature::kIdStats, back + 0, 63));
  ep.set(feature::kIdStats, b, 63);
  ep.set(99, b, 4);
  ep.set(feature::kIdInfo, nullptr, 24);
  // Bypass no info vem do estado efetivo.
  ep.setFlags(feature::kFlagSafeMode);
  cur.profiles[cur.active].socd = SocdMode::Bypass;
  ep.publish(cur);
  feature::Endpoint fresh;
  fresh.publish(cur);
  fresh.setFlags(feature::kFlagSafeMode);
  fresh.get(feature::kIdInfo, back, sizeof(back));
  TEST_ASSERT_EQUAL_HEX8(feature::kFlagSafeMode | feature::kFlagBypass, back[17]);
}

// Uma gravação que parou no meio (SET recusado, aba fechada, cabo trocado)
// deixa dados em edição. O GET tem de devolver o que o controle USA, senão a
// página, ao reconectar, mostra como gravado o que nunca foi aplicado.
void test_feature_get_returns_published_not_staged() {
  feature::Endpoint ep;
  Config cur;
  ep.publish(cur);
  uint8_t b[64], back[64];
  Profile p;
  p.socd = SocdMode::LastWin;
  encodeProfile(p, b);
  ep.set(feature::kIdProfile0 + 1, b, kProfileSize);
  TEST_ASSERT_EQUAL(feature::Status::Accepted, ep.status());
  Config want = cur;
  want.oledContrast = 7;
  feature::encodeInfo(want, 0, feature::Status::Idle, b);
  ep.set(feature::kIdInfo, b, feature::kInfoSize);
  TEST_ASSERT_EQUAL(feature::Status::Accepted, ep.status());
  // Sem comando: nada foi aplicado.
  uint8_t pub[kProfileSize];
  encodeProfile(cur.profiles[1], pub);
  TEST_ASSERT_EQUAL(kProfileSize, ep.get(feature::kIdProfile0 + 1, back, sizeof(back)));
  TEST_ASSERT_EQUAL_HEX8_ARRAY(pub, back, kProfileSize);
  ep.get(feature::kIdInfo, back, sizeof(back));
  TEST_ASSERT_EQUAL_HEX8(cur.oledContrast, back[13]);
  // Aplicado e publicado pelo laço: o GET mostra o novo.
  feature::encodeCommand(feature::Command::Apply, b);
  ep.set(feature::kIdCommand, b, feature::kCommandSize);
  Config out;
  TEST_ASSERT_EQUAL(feature::Command::Apply, ep.take(out));
  ep.publish(out);
  ep.get(feature::kIdInfo, back, sizeof(back));
  TEST_ASSERT_EQUAL_HEX8(7, back[13]);
  ep.get(feature::kIdProfile0 + 1, back, sizeof(back));
  TEST_ASSERT_EQUAL_HEX8(static_cast<uint8_t>(SocdMode::LastWin), back[0]);
}

void test_feature_endpoint_factory_and_late_lock() {
  feature::Endpoint ep;
  Config cur;
  cur.active = 3;
  ep.publish(cur);
  uint8_t b[feature::kMaxReportSize];
  feature::encodeCommand(feature::Command::Factory, b);
  ep.set(feature::kIdCommand, b, feature::kCommandSize);
  Config out = cur;
  TEST_ASSERT_EQUAL(feature::Command::Factory, ep.take(out));
  TEST_ASSERT_TRUE(out == Config{});
  // Página pede troca de modo; a trava liga (atalho) antes do comando chegar.
  Config want = cur;
  want.mode = InputMode::Switch;
  feature::encodeInfo(want, 0, feature::Status::Idle, b);
  ep.set(feature::kIdInfo, b, feature::kInfoSize);
  feature::encodeCommand(feature::Command::Apply, b);
  ep.set(feature::kIdCommand, b, feature::kCommandSize);
  cur.lockMenu = true;
  ep.publish(cur);
  TEST_ASSERT_EQUAL(feature::Command::None, ep.take(out));
  TEST_ASSERT_EQUAL(feature::Status::Locked, ep.status());
  // SaveReboot aceito e a trava ligou antes do laço pegar: recusado.
  cur.lockMenu = false;
  ep.publish(cur);
  feature::encodeCommand(feature::Command::SaveReboot, b);
  ep.set(feature::kIdCommand, b, feature::kCommandSize);
  cur.lockMenu = true;
  ep.publish(cur);
  TEST_ASSERT_EQUAL(feature::Command::None, ep.take(out));
  // Comando com mágico errado.
  b[0] = 'X';
  ep.set(feature::kIdCommand, b, feature::kCommandSize);
  TEST_ASSERT_EQUAL(feature::Status::BadMagic, ep.status());
}

void test_hold_confirm() {
  HoldConfirm h;
  TEST_ASSERT_EQUAL(HoldConfirm::Result::Idle, h.update(S2, 0));
  TEST_ASSERT_EQUAL_UINT32(0, h.remainingHoldUs(0));
  h.start(S2, 1000);  // S2 já segurado: precisa soltar antes
  TEST_ASSERT_TRUE(h.active());
  TEST_ASSERT_EQUAL(HoldConfirm::Result::Waiting, h.update(S2, 1000 + 3 * kConfirmHoldUs / 2));
  TEST_ASSERT_EQUAL(HoldConfirm::Result::Waiting, h.update(S2, 1000 + 3 * kConfirmHoldUs));
  TEST_ASSERT_EQUAL_UINT32(kConfirmHoldUs, h.remainingHoldUs(5000));
  uint32_t t = 1000 + 3 * kConfirmHoldUs + 10;
  h.update(0, t);
  h.update(S2, t += 10);
  TEST_ASSERT_EQUAL_UINT32(kConfirmHoldUs - 100, h.remainingHoldUs(t + 100));
  h.update(S2 | B1, t + 1000);  // outro botão junto: recomeça
  h.update(S2, t += 2000);
  TEST_ASSERT_EQUAL(HoldConfirm::Result::Waiting, h.update(S2, t + kConfirmHoldUs - 1));
  TEST_ASSERT_EQUAL(HoldConfirm::Result::Confirmed, h.update(S2, t + kConfirmHoldUs));
  TEST_ASSERT_FALSE(h.active());
  TEST_ASSERT_EQUAL(HoldConfirm::Result::Idle, h.update(S2, t + kConfirmHoldUs + 1));
  // Prazo de 10 s.
  h.start(0, 0);
  h.update(S2, kConfirmWindowUs - kConfirmHoldUs / 2);
  TEST_ASSERT_EQUAL(HoldConfirm::Result::Expired, h.update(S2, kConfirmWindowUs));
  h.start(0, 0);
  h.cancel();
  TEST_ASSERT_FALSE(h.active());
  h.start(0, 0);
  h.update(S2, 100);
  TEST_ASSERT_EQUAL_UINT32(0, h.remainingHoldUs(100 + kConfirmHoldUs + 5));
}

// ------------------------------------------------------------- Wi-Fi ----

void test_web_host_and_origin_rules() {
  TEST_ASSERT_TRUE(isAllowedHost("192.168.4.1", nullptr));
  TEST_ASSERT_TRUE(isAllowedHost("192.168.4.1:80", nullptr));
  TEST_ASSERT_FALSE(isAllowedHost("192.168.4.1:8080", nullptr));
  TEST_ASSERT_FALSE(isAllowedHost("192.168.4.10", nullptr));
  TEST_ASSERT_FALSE(isAllowedHost("evil.example", nullptr));
  TEST_ASSERT_FALSE(isAllowedHost("", nullptr));
  TEST_ASSERT_FALSE(isAllowedHost(nullptr, nullptr));
  TEST_ASSERT_TRUE(isAllowedHost("Leverless.Local", "leverless.local"));
  TEST_ASSERT_TRUE(isAllowedHost("leverless.local:80", "leverless.local"));
  TEST_ASSERT_FALSE(isAllowedHost("leverless.local.evil", "leverless.local"));
  TEST_ASSERT_FALSE(isAllowedHost("leverless.local", ""));
  TEST_ASSERT_FALSE(isAllowedHost(":80", nullptr));

  TEST_ASSERT_TRUE(isAllowedOrigin(nullptr, nullptr));
  TEST_ASSERT_TRUE(isAllowedOrigin("", nullptr));
  TEST_ASSERT_TRUE(isAllowedOrigin("http://192.168.4.1", nullptr));
  TEST_ASSERT_TRUE(isAllowedOrigin("http://192.168.4.1:80", nullptr));
  TEST_ASSERT_TRUE(isAllowedOrigin("http://192.168.4.1/", nullptr));
  TEST_ASSERT_FALSE(isAllowedOrigin("https://192.168.4.1", nullptr));
  TEST_ASSERT_FALSE(isAllowedOrigin("null", nullptr));
  TEST_ASSERT_FALSE(isAllowedOrigin("http://evil.example", nullptr));
  TEST_ASSERT_TRUE(isAllowedOrigin("http://leverless.local", "leverless.local"));
  // A-P2.12: casos negativos que matam os mutantes (mesmo comprimento,
  // portas erradas, esquema e IP vizinho).
  const char* badHosts[] = {"192.168.4.2",      "192.168.4.11",     "203.0.113.9",     "leverlesx.local",
                            "leverless.locaL:81", "192.168.4.1:81",  "192.168.4.1:8080", "192.168.4.1:8",
                            "192.168.4.1:8a",   "192.168.4.1:",     "192.168.4.1:800",  "192.168.4.1:00",
                            "192.168.4.1:08",   "leverless.local:", "leverless.loca",   "everless.local",
                            "192.168.4.1 ",     " 192.168.4.1",     "192.168.4.1:80:80"};
  for (const char* h : badHosts) TEST_ASSERT_FALSE_MESSAGE(isAllowedHost(h, "leverless.local"), h);
  const char* badOrigins[] = {"https://192.168.4.1",       "http://192.168.4.2",        "http://192.168.4.1:81",
                              "http://192.168.4.1:8080",   "http://leverlesx.local",    "http:/192.168.4.1",
                              "http://192.168.4.1//",      "ftp://192.168.4.1",         "http://",
                              "HTTP://192.168.4.1",        "http://192.168.4.1.evil.example"};
  for (const char* o : badOrigins) TEST_ASSERT_FALSE_MESSAGE(isAllowedOrigin(o, "leverless.local"), o);
  TEST_ASSERT_TRUE(isAllowedOrigin("http://LEVERLESS.LOCAL:80/", "leverless.local"));
  TEST_ASSERT_EQUAL(WebVerdict::BadHost,
                    webCheckRequest(false, "/", "192.168.4.2", nullptr, "leverless.local", false));
  TEST_ASSERT_EQUAL(WebVerdict::BadOrigin, webCheckRequest(true, "/api/config", "192.168.4.1",
                                                           "http://192.168.4.1:81", "leverless.local", false));
  TEST_ASSERT_EQUAL(WebVerdict::Allow, webCheckRequest(false, "/api/config", "192.168.4.1",
                                                       "http://evil.example", "leverless.local", false));
}

void test_web_default_password_gating() {
  const char* ip = "192.168.4.1";
  const char* org = "http://192.168.4.1";
  TEST_ASSERT_EQUAL(WebVerdict::Allow, webCheckRequest(false, "/", ip, nullptr, nullptr, true));
  TEST_ASSERT_EQUAL(WebVerdict::Allow, webCheckRequest(false, "/api/estado", ip, nullptr, nullptr, true));
  TEST_ASSERT_EQUAL(WebVerdict::Allow, webCheckRequest(true, "/api/senha", ip, org, nullptr, true));
  TEST_ASSERT_EQUAL(WebVerdict::NeedNewPassword,
                    webCheckRequest(true, "/api/config", ip, org, nullptr, true));
  TEST_ASSERT_EQUAL(WebVerdict::NeedNewPassword,
                    webCheckRequest(true, "/api/fabrica", ip, org, nullptr, true));
  TEST_ASSERT_EQUAL(WebVerdict::NeedNewPassword,
                    webCheckRequest(false, "/api/config", ip, nullptr, nullptr, true));
  TEST_ASSERT_EQUAL(WebVerdict::NeedNewPassword,
                    webCheckRequest(false, "/api/backup.json", ip, nullptr, nullptr, true));
  TEST_ASSERT_EQUAL(WebVerdict::Allow, webCheckRequest(true, "/api/config", ip, org, nullptr, false));
  TEST_ASSERT_EQUAL(WebVerdict::BadHost,
                    webCheckRequest(false, "/", "attacker.example", nullptr, nullptr, false));
  TEST_ASSERT_EQUAL(WebVerdict::BadOrigin,
                    webCheckRequest(true, "/api/config", ip, "http://evil.example", nullptr, false));
  TEST_ASSERT_EQUAL(WebVerdict::Allow,
                    webCheckRequest(false, "/", ip, "http://evil.example", nullptr, false));
  TEST_ASSERT_TRUE(isDefaultWifiPassword("leverless"));
  TEST_ASSERT_FALSE(isDefaultWifiPassword("leverless2"));
  TEST_ASSERT_FALSE(isDefaultWifiPassword(nullptr));
}

namespace {
uint32_t gRnd = 0;
uint32_t fakeRandom() { return gRnd += 0x9E3779B9u; }
uint32_t alwaysHigh() { return 0xFFFFFFFFu; }
}  // namespace

void test_random_password() {
  char pw[kRandomPasswordLen + 1];
  makeWifiPassword(pw, fakeRandom);
  TEST_ASSERT_EQUAL_UINT32(kRandomPasswordLen, strlen(pw));
  TEST_ASSERT_TRUE(isValidWifiPassword(pw, strlen(pw)));
  for (const char* c = pw; *c; ++c) TEST_ASSERT_NULL(strchr("0O1lIio", *c));
  char pw2[kRandomPasswordLen + 1];
  makeWifiPassword(pw2, fakeRandom);
  TEST_ASSERT_NOT_EQUAL(0, strcmp(pw, pw2));
  makeWifiPassword(pw2, alwaysHigh);  // gerador ruim: termina mesmo assim
  TEST_ASSERT_EQUAL_UINT32(kRandomPasswordLen, strlen(pw2));
}

void test_backup_json_roundtrip() {
  uint8_t b[kConfigSize];
  const size_t len = fromHex(kGoldenV3, b, sizeof(b));
  Config c;
  TEST_ASSERT_TRUE(decodeConfig(b, len, c));
  char out[kBackupJsonMax];
  const size_t n = formatBackupJson(out, sizeof(out), c, "2.1.0");
  TEST_ASSERT_GREATER_THAN(0, n);
  TEST_ASSERT_EQUAL_UINT32(strlen(out), n);
  TEST_ASSERT_NOT_NULL(strstr(out, "{\"formato\":4,\"versao\":\"2.1.0\",\"blob\":\"0402000106e803"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"nome\":\"Perfil 1\",\"ativado\":true,\"jogo_alvo\":0,\"alternar\":0"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"nome_usb\":\"\",\"sem_radio\":false,\"xinput_completo\":false"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"orientacao\":6,\"debounce_us\":1000"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"quatro_direcoes\":true"));
  // O "blob" é o bloco v4 inteiro em hexadecimal (a página o devolve no POST).
  uint8_t v4[kConfigSize];
  encodeConfig(c, v4);
  char hex[2 * kConfigSize + 1];
  for (size_t i = 0; i < kConfigSize; ++i) snprintf(hex + 2 * i, 3, "%02x", v4[i]);
  char needle[2 * kConfigSize + 16];
  snprintf(needle, sizeof(needle), "\"blob\":\"%s\"", hex);
  TEST_ASSERT_NOT_NULL(strstr(out, needle));
  TEST_ASSERT_EQUAL_UINT32(0, formatBackupJson(out, 100, c, "2.1.0"));
  TEST_ASSERT_EQUAL_UINT32(0, formatBackupJson(nullptr, 100, c, "2.1.0"));
}

void test_status_json_new_fields() {
  WebStatus s;
  s.bypass = true;
  s.safeMode = true;
  s.conformity = conformity::kDuplicateDirection | conformity::kDuplicateAttack;
  s.resetReason = "panico";
  s.loop.p50 = 120;
  s.loop.p99 = 250;
  s.loop.max = 900;
  s.loop.count = 1000;
  s.minFreeHeap = 150000;
  s.stackFree[0] = 1024;
  char out[1500];
  TEST_ASSERT_GREATER_THAN(0, formatStatusJson(out, sizeof(out), s));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"bypass\":true,\"modo_seguro\":true,\"somente_leitura\":false"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"avisos\":[\"DIRECAO_DUPLICADA\",\"ATAQUE_DUPLICADO\"]"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"motivo_reset\":\"panico\""));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"laco_us\":{\"p50\":120,\"p99\":250,\"max\":900,\"n\":1000}"));
  TEST_ASSERT_NOT_NULL(strstr(out, "\"heap_min\":150000,\"pilha_min\":[1024,0,0,0]"));
  s.resetReason = nullptr;
  s.conformity = 0;
  formatStatusJson(out, sizeof(out), s);
  TEST_ASSERT_NOT_NULL(strstr(out, "\"avisos\":[],\"motivo_reset\":null"));
}

// ------------------------------------------------------------------ menu ----

namespace {
uint32_t openMenu(Menu& m, Config& c, uint32_t t = 1000) {
  MenuCommand cmd;
  m.process(S1 | S2, t, c, cmd);
  m.process(S1 | S2, t + kMenuHoldUs, c, cmd);
  m.process(0, t + kMenuHoldUs + 1000, c, cmd);
  return t + kMenuHoldUs + 2000;
}
uint32_t tap(Menu& m, Config& c, uint32_t b, uint32_t t, MenuCommand* last = nullptr) {
  MenuCommand cmd;
  m.process(b, t, c, cmd);
  if (last) *last = cmd;
  m.process(0, t + 1000, c, cmd);
  return t + 2000;
}
// Vai até o item `n` (0 = PERFIL) a partir do topo.
uint32_t goTo(Menu& m, Config& c, int n, uint32_t t) {
  for (int i = 0; i < n; ++i) t = tap(m, c, DOWN, t);
  return t;
}
const char* highlighted(const Menu& m, const Config& c) {
  static MenuView v;
  m.render(c, MenuInfo{}, v);
  return v.highlight >= 0 ? v.line[v.highlight] : "";
}
}  // namespace

void test_menu_new_value_items() {
  Menu m;
  Config c;
  uint32_t t = openMenu(m, c);
  t = goTo(m, c, 3, t);  // 4 DIRECOES
  TEST_ASSERT_EQUAL_STRING("4 DIRECOES        NAO", highlighted(m, c));
  t = tap(m, c, RIGHT, t);
  TEST_ASSERT_TRUE(c.profile().fourWay);
  t = tap(m, c, DOWN, t);  // JOGO
  t = tap(m, c, DOWN, t);  // ALTERNAR
  t = tap(m, c, DOWN, t);  // ORIENTACAO
  t = tap(m, c, LEFT, t);
  TEST_ASSERT_EQUAL_UINT8(7, c.orientation);
  TEST_ASSERT_EQUAL_STRING("ORIENTACAO      E 270", highlighted(m, c));
  t = tap(m, c, DOWN, t);  // TRAVA
  t = tap(m, c, DOWN, t);  // MODO USB
  t = tap(m, c, LEFT, t);  // HID -> PS CLASSIC (o último modo)
  TEST_ASSERT_EQUAL(InputMode::PSClassic, c.mode);
  TEST_ASSERT_EQUAL_STRING("MODO USB   PS CLASSIC", highlighted(m, c));
  for (int i = 0; i < 6; ++i) t = tap(m, c, LEFT, t);  // ... -> TECLADO
  TEST_ASSERT_EQUAL(InputMode::Keyboard, c.mode);
  TEST_ASSERT_EQUAL_STRING("MODO USB      TECLADO", highlighted(m, c));
  t = tap(m, c, DOWN, t);  // LAYOUT HID
  TEST_ASSERT_EQUAL_STRING("LAYOUT HID PS3/DINPUT", highlighted(m, c));
  t = tap(m, c, B1, t);
  TEST_ASSERT_EQUAL(HidLayout::Android, c.hidLayout);
  t = tap(m, c, DOWN, t);  // XINPUT
  t = tap(m, c, RIGHT, t);
  TEST_ASSERT_EQUAL(XInputSubtype::ArcadeStick, c.xinputSubtype);
  TEST_ASSERT_EQUAL_STRING("XINPUT          STICK", highlighted(m, c));
  t = tap(m, c, DOWN, t);  // XINPUT COMPLETO
  t = tap(m, c, DOWN, t);  // DEBOUNCE 3000
  TEST_ASSERT_EQUAL_STRING("DEBOUNCE        3.0MS", highlighted(m, c));
  t = tap(m, c, RIGHT, t);
  TEST_ASSERT_EQUAL_UINT16(4000, c.debounceUs);
  for (int i = 0; i < 5; ++i) t = tap(m, c, LEFT, t);
  TEST_ASSERT_EQUAL_UINT16(0, c.debounceUs);
  TEST_ASSERT_EQUAL_STRING("DEBOUNCE    DESLIGADO", highlighted(m, c));
  t = tap(m, c, LEFT, t);  // dá a volta
  TEST_ASSERT_EQUAL_UINT16(10000, c.debounceUs);
  c.debounceUs = 2500;  // veio da página, fora da lista
  t = tap(m, c, RIGHT, t);
  TEST_ASSERT_EQUAL_UINT16(3000, c.debounceUs);
  c.debounceUs = 2500;
  t = tap(m, c, LEFT, t);
  TEST_ASSERT_EQUAL_UINT16(2000, c.debounceUs);
  t = tap(m, c, DOWN, t);  // CONFIRMA
  t = tap(m, c, RIGHT, t);
  TEST_ASSERT_TRUE(c.debounceConfirm);
  t = tap(m, c, DOWN, t);  // CONTRASTE
  TEST_ASSERT_EQUAL_STRING("CONTRASTE         143", highlighted(m, c));
  t = tap(m, c, RIGHT, t);
  TEST_ASSERT_EQUAL_UINT8(0xAF, c.oledContrast);
  t = tap(m, c, DOWN, t);  // APAGA TELA
  TEST_ASSERT_EQUAL_STRING("APAGA TELA     10 MIN", highlighted(m, c));
  for (int i = 0; i < 4; ++i) t = tap(m, c, LEFT, t);
  TEST_ASSERT_EQUAL_UINT8(0, c.oledSleepMin);
  TEST_ASSERT_EQUAL_STRING("APAGA TELA      NUNCA", highlighted(m, c));
  t = tap(m, c, DOWN, t);  // TELA
  TEST_ASSERT_EQUAL_STRING("TELA        LEVERLESS", highlighted(m, c));
  t = tap(m, c, RIGHT, t);
  TEST_ASSERT_EQUAL(OledLayout::Stick, c.oledLayout);
  t = tap(m, c, RIGHT, t);
  TEST_ASSERT_EQUAL_STRING("TELA        HISTORICO", highlighted(m, c));
  TEST_ASSERT_TRUE(isValid(c));
  // Título avisa a conformidade (modo USB e subtipo iguais aos da abertura).
  c.mode = InputMode::Hid;
  c.xinputSubtype = XInputSubtype::Gamepad;
  c.profile().remap[4] = 0;
  MenuView v;
  m.render(c, MenuInfo{}, v);
  TEST_ASSERT_EQUAL_STRING("MENU ! DIR DUPLICADA", v.line[0]);
}

void test_menu_history_screen() {
  Menu m;
  Config c;
  InputHistory h;
  uint32_t t = openMenu(m, c);
  t = goTo(m, c, 20, t);  // HISTORICO
  t = tap(m, c, B1, t);
  TEST_ASSERT_TRUE(m.showsTelemetry());
  MenuInfo info;
  MenuView v;
  m.render(c, info, v);
  TEST_ASSERT_EQUAL_STRING("HISTORICO  B1 LIMPA", v.line[0]);
  TEST_ASSERT_EQUAL_STRING("(VAZIO)", v.line[2]);
  uint32_t u = 0;
  h.update(0, u);
  h.update(DOWN, u += 20000);
  h.update(DOWN | RIGHT, u += 16000);
  h.update(RIGHT | B3, u += 17000);
  info.history = &h;
  m.render(c, info, v);
  TEST_ASSERT_EQUAL_STRING("236+B3", v.line[1]);
  TEST_ASSERT_EQUAL_STRING("6+B3             17MS", v.line[2]);
  TEST_ASSERT_EQUAL_STRING("3                16MS", v.line[3]);
  TEST_ASSERT_EQUAL_STRING("2                20MS", v.line[4]);
  TEST_ASSERT_EQUAL_STRING("", v.line[5]);
  MenuCommand cmd;
  t = tap(m, c, B1, t, &cmd);
  TEST_ASSERT_EQUAL(MenuCommand::ClearHistory, cmd);
  t = tap(m, c, B2, t);
  TEST_ASSERT_FALSE(m.showsTelemetry());
  TEST_ASSERT_TRUE(m.isOpen());
  TEST_ASSERT_EQUAL_STRING("?", orientationName(9));
  TEST_ASSERT_EQUAL_STRING("TECLADO", modeName(InputMode::Keyboard));
}

void test_menu_every_line_fits() {
  Menu m;
  Config c;
  c.debounceUs = 10000;
  c.oledSleepMin = 120;
  c.oledContrast = 255;
  uint32_t t = openMenu(m, c);
  MenuView v;
  for (int i = 0; i < 30; ++i) {
    m.render(c, MenuInfo{}, v);
    for (uint8_t r = 0; r < kMenuLines; ++r) TEST_ASSERT_TRUE(strlen(v.line[r]) <= kMenuCols);
    t = tap(m, c, DOWN, t);
  }
  // Telemetria com números enormes: corta, não estoura.
  t = goTo(m, c, 0, t);
  MenuInfo info;
  info.version = "12.345.678-rc1";
  info.loopsPerSecond = 0xFFFFFFFFu;
  info.loopP99Us = 0xFFFFFFFFu;
  info.maxGapUs = 0xFFFFFFFFu;
  m.render(c, info, v);
  for (uint8_t r = 0; r < kMenuLines; ++r) TEST_ASSERT_TRUE(strlen(v.line[r]) <= kMenuCols);
}

// ---------------------------------------------------------- tela (OLED) ----

void test_screen_saver() {
  ScreenSaver s;
  uint32_t t = 0;
  s.update(0, false, 1, t);
  TEST_ASSERT_FALSE(s.asleep());
  s.update(0, false, 1, t += 59000000);
  TEST_ASSERT_FALSE(s.asleep());
  TEST_ASSERT_EQUAL_UINT8(0, s.shift());
  s.update(0, false, 1, t += 1000000);  // 1 min parado
  TEST_ASSERT_TRUE(s.asleep());
  const uint32_t rev = s.revision();
  s.update(B1, false, 1, t += 1000);    // aperto acorda
  TEST_ASSERT_FALSE(s.asleep());
  TEST_ASSERT_EQUAL_UINT8(1, s.shift());
  TEST_ASSERT_NOT_EQUAL(rev, s.revision());
  s.update(B1, true, 1, t += 1000);     // USB suspenso: apaga
  TEST_ASSERT_TRUE(s.asleep());
  s.update(B1, false, 0, t += 1000);    // 0 = nunca apaga por tempo
  TEST_ASSERT_FALSE(s.asleep());
  s.update(B1, false, 0, t += 3600000000u);
  TEST_ASSERT_FALSE(s.asleep());
  TEST_ASSERT_TRUE(s.shift() < ScreenSaver::kMaxShift);
  const uint8_t sh = s.shift();
  s.update(B1, false, 0, t += ScreenSaver::kShiftEveryUs);  // anda a cada minuto
  TEST_ASSERT_EQUAL_UINT8((sh + 1) % ScreenSaver::kMaxShift, s.shift());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_golden_v1);
  RUN_TEST(test_golden_v2_rotation_becomes_orientation);
  RUN_TEST(test_golden_v3_roundtrip);
  RUN_TEST(test_v3_rejects_out_of_range_globals);
  RUN_TEST(test_load_recovers_profile_by_profile);
  RUN_TEST(test_newer_format_is_read_only);
  RUN_TEST(test_decode_profile_accepts_old_size);
  RUN_TEST(test_boot_combos_respect_lock);
  RUN_TEST(test_locked_layer_does_nothing);
  RUN_TEST(test_unlock_needs_two_second_hold);
  RUN_TEST(test_lock_from_layer_needs_release_before_unlock_count);
  RUN_TEST(test_capture_in_switch_layer);
  RUN_TEST(test_switch_bypass_is_neutral);
  RUN_TEST(test_config_change_allowed_rules);
  RUN_TEST(test_keyboard_report_gp2040_map);
  RUN_TEST(test_hid_android_layout);
  RUN_TEST(test_xinput_subtype_byte);
  RUN_TEST(test_safe_mode_after_three_crashes);
  RUN_TEST(test_safe_mode_counter_saturates);
  RUN_TEST(test_four_way_latest_cardinal_wins);
  RUN_TEST(test_orientation_mirror);
  RUN_TEST(test_conformity_warnings);
  RUN_TEST(test_history_numpad_notation);
  RUN_TEST(test_history_wraps_ring);
  RUN_TEST(test_log2_histogram);
  RUN_TEST(test_telemetry_loop_histogram);
  RUN_TEST(test_debounce_confirm_rejects_glitch);
  RUN_TEST(test_feature_info_roundtrip);
  RUN_TEST(test_feature_command_parse);
  RUN_TEST(test_feature_stats_layout);
  RUN_TEST(test_feature_endpoint_staging_and_lock);
  RUN_TEST(test_feature_endpoint_factory_and_late_lock);
  RUN_TEST(test_feature_get_returns_published_not_staged);
  RUN_TEST(test_hold_confirm);
  RUN_TEST(test_web_host_and_origin_rules);
  RUN_TEST(test_web_default_password_gating);
  RUN_TEST(test_random_password);
  RUN_TEST(test_backup_json_roundtrip);
  RUN_TEST(test_status_json_new_fields);
  RUN_TEST(test_menu_new_value_items);
  RUN_TEST(test_menu_history_screen);
  RUN_TEST(test_menu_every_line_fits);
  RUN_TEST(test_screen_saver);
  return UNITY_END();
}
