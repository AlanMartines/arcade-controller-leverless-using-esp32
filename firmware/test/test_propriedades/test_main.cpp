// Testes de propriedade (P1.8): em vez de casos escolhidos, varrem todas as
// entradas possíveis ou sequências pseudoaleatórias com semente fixa
// (reproduzíveis). Rodar no PC:  pio test -e native
#include <unity.h>

#include <stdio.h>
#include <string.h>

#include <initializer_list>

#include "buttons.h"
#include "config.h"
#include "consoles.h"
#include "feature.h"
#include "fourway.h"
#include "hotkeys.h"
#include "keyboard.h"
#include "menu.h"
#include "report.h"
#include "socd.h"

using namespace btn;

void setUp() {}
void tearDown() {}

namespace {

constexpr uint32_t kAll = (1u << kButtons) - 1;

// xorshift32 com semente fixa: a mesma sequência em toda máquina.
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

const SocdMode kCleaning[] = {SocdMode::UpPriority, SocdMode::Neutral, SocdMode::LastWin,
                              SocdMode::FirstWin};

// Nome aleatório válido: 1..size-1 letras imprimíveis (ou vazio, se pode).
void randomName(Rng& rng, char* out, size_t size, bool allowEmpty) {
  memset(out, 0, size);
  const size_t len = allowEmpty ? rng.below(size) : 1 + rng.below(size - 1);
  for (size_t i = 0; i < len; ++i) out[i] = static_cast<char>(0x20 + rng.below(0x7F - 0x20));
}

bool opposites(uint32_t m) {
  return ((m & LEFT) && (m & RIGHT)) || ((m & UP) && (m & DOWN));
}

}  // namespace

// Todas as 2^17 entradas, em ordem (e em ordem inversa, para o estado do
// LastWin/FirstWin ver outras transições): fora do Bypass, nunca sai
// direção oposta; as direções que saem são subconjunto das que entraram; os
// outros botões passam iguais.
void test_socd_exhaustive_never_opposites() {
  for (SocdMode mode : kCleaning) {
    SocdCleaner s(mode);
    for (int pass = 0; pass < 2; ++pass) {
      for (uint32_t i = 0; i <= kAll; ++i) {
        const uint32_t in = pass ? kAll - i : i;
        const uint32_t out = s.apply(in);
        if (opposites(out)) TEST_FAIL_MESSAGE("direções opostas na saída");
        if ((out & DIRECTIONS) & ~(in & DIRECTIONS)) TEST_FAIL_MESSAGE("direção inventada");
        if ((out & ~DIRECTIONS) != (in & ~DIRECTIONS)) TEST_FAIL_MESSAGE("botão alterado");
      }
    }
  }
  SocdCleaner b(SocdMode::Bypass);
  for (uint32_t i = 0; i <= kAll; i += 7) TEST_ASSERT_EQUAL_HEX32(i, b.apply(i));
}

// Relatórios de todas as saídas limpas: eixos só em {mín, centro, máx},
// em todos os modos de direção (incluindo o analógico direito), hat válido e
// o eixo sem uso parado no centro.
void test_reports_axes_only_extremes() {
  SocdCleaner s(SocdMode::Neutral);
  for (uint32_t i = 0; i <= kAll; ++i) {
    const uint32_t c = s.apply(i);
    for (DpadMode m : {DpadMode::Dpad, DpadMode::LeftStick, DpadMode::RightStick}) {
      for (HidLayout l : {HidLayout::DInput, HidLayout::Android}) {
        const GamepadReport r = buildReport(c, m, l);
        const int8_t ax[] = {r.x, r.y, r.z, r.rz, r.rx, r.ry};
        for (int8_t a : ax)
          if (a != -127 && a != 0 && a != 127) TEST_FAIL_MESSAGE("eixo HID fora de {mín, centro, máx}");
        if (r.hat > hat::UP_LEFT) TEST_FAIL_MESSAGE("hat inválido");
        if (r.rx || r.ry) TEST_FAIL_MESSAGE("Rx/Ry deveriam ficar parados");
        if (m != DpadMode::Dpad && r.hat != hat::CENTER) TEST_FAIL_MESSAGE("hat fora do modo D-pad");
        if (m != DpadMode::RightStick && (r.z || r.rz)) TEST_FAIL_MESSAGE("analógico direito mexeu");
        if (m != DpadMode::LeftStick && (r.x || r.y)) TEST_FAIL_MESSAGE("analógico esquerdo mexeu");
        if (__builtin_popcount(r.buttons) != __builtin_popcount(c & ~DIRECTIONS))
          TEST_FAIL_MESSAGE("botões HID perdidos ou duplicados");
      }
      const SwitchReport sw = buildSwitchReport(c, m);
      const uint8_t sax[] = {sw.lx, sw.ly, sw.rx, sw.ry};
      for (uint8_t a : sax)
        if (a != 0x00 && a != 0x80 && a != 0xFF) TEST_FAIL_MESSAGE("eixo Switch fora de {0, 80, FF}");
      if (sw.hat > sbtn::HAT_CENTER) TEST_FAIL_MESSAGE("hat do Switch inválido");
      const XInputReport x = buildXInputReport(c, m);
      const int16_t xax[] = {x.lx, x.ly, x.rx, x.ry};
      for (int16_t a : xax)
        if (a != -32768 && a != 0 && a != 32767) TEST_FAIL_MESSAGE("eixo XInput fora de {mín, 0, máx}");
      if (m == DpadMode::RightStick && (x.lx || x.ly)) TEST_FAIL_MESSAGE("XInput: esquerdo mexeu");
    }
    uint8_t k[kKeyboardReportSize];
    buildKeyboardReport(c, k);
    if (k[1] != 0) TEST_FAIL_MESSAGE("byte reservado do teclado");
  }
  // Direita no analógico direito chega ao Z / rx / rx do Switch.
  TEST_ASSERT_EQUAL_INT8(127, buildReport(RIGHT | DOWN, DpadMode::RightStick).z);
  TEST_ASSERT_EQUAL_INT8(127, buildReport(RIGHT | DOWN, DpadMode::RightStick).rz);
  TEST_ASSERT_EQUAL_HEX8(0xFF, buildSwitchReport(RIGHT, DpadMode::RightStick).rx);
  TEST_ASSERT_EQUAL_HEX8(0x00, buildSwitchReport(UP, DpadMode::RightStick).ry);
  TEST_ASSERT_EQUAL_INT16(32767, buildXInputReport(UP, DpadMode::RightStick).ry);
  TEST_ASSERT_EQUAL_INT16(-32768, buildXInputReport(LEFT, DpadMode::RightStick).rx);
}

// Remap (18 destinos: 17 botões + desligado) x orientação (0..7):
//  - a orientação é uma permutação das 4 direções que leva opostos em
//    opostos (entrada limpa continua limpa) e não toca nos outros botões;
//  - o remap nunca cria mais botões do que entraram, e o desligado some.
void test_remap_times_orientation() {
  for (uint8_t o = 0; o < kOrientations; ++o) {
    uint32_t image = 0;
    for (uint8_t d = 0; d < 4; ++d) {
      const uint32_t out = applyOrientation(1u << d, o);
      TEST_ASSERT_EQUAL(1, __builtin_popcount(out));
      TEST_ASSERT_EQUAL_HEX32(0, out & ~DIRECTIONS);
      image |= out;
    }
    TEST_ASSERT_EQUAL_HEX32(DIRECTIONS, image);  // bijeção
    for (uint32_t m = 0; m <= kAll; m += 13) {
      const uint32_t r = applyOrientation(m, o);
      TEST_ASSERT_EQUAL_HEX32(m & ~DIRECTIONS, r & ~DIRECTIONS);
      TEST_ASSERT_EQUAL(opposites(m), opposites(r));
    }
    for (uint8_t phys = 0; phys < kButtons; ++phys) {
      for (uint16_t t = 0; t <= kButtons; ++t) {
        Profile p;
        p.remap[phys] = t == kButtons ? kNoButton : static_cast<uint8_t>(t);
        TEST_ASSERT_TRUE(isValid(p));
        const uint32_t in = applyOrientation(1u << phys, o);
        const uint32_t out = applyRemap(in, p);
        TEST_ASSERT_TRUE(__builtin_popcount(out) <= 1);
        const uint8_t src = static_cast<uint8_t>(__builtin_ctz(in));
        const uint32_t want = src == phys ? (t == kButtons ? 0 : 1u << t) : in;
        TEST_ASSERT_EQUAL_HEX32(want, out);
      }
    }
  }
}

// Modelo de referência do LastWin/FirstWin pelo instante do aperto de cada
// direção: com as duas seguradas, vence a mais nova (LastWin) ou a mais
// antiga (FirstWin); empate (mesma varredura) = neutro.
void test_socd_first_last_against_model() {
  for (SocdMode mode : {SocdMode::LastWin, SocdMode::FirstWin}) {
    Rng rng(mode == SocdMode::LastWin ? 0x1234567u : 0x89ABCDEu);
    SocdCleaner s(mode);
    uint32_t prev = 0;
    uint32_t pressedAt[4] = {};
    for (uint32_t step = 1; step <= 200000; ++step) {
      // Muda 0..2 direções por varredura, às vezes um botão de ataque.
      uint32_t in = prev;
      const uint32_t flips = rng.below(3);
      for (uint32_t f = 0; f < flips; ++f) in ^= 1u << rng.below(4);
      if (rng.below(8) == 0) in ^= B1;
      for (uint8_t d = 0; d < 4; ++d)
        if ((in & (1u << d)) && !(prev & (1u << d))) pressedAt[d] = step;
      uint32_t want = in & ~DIRECTIONS;
      const uint32_t pairs[2][2] = {{LEFT, RIGHT}, {UP, DOWN}};
      for (const auto& pr : pairs) {
        const bool a = in & pr[0], b = in & pr[1];
        if (a != b) {
          want |= in & (pr[0] | pr[1]);
          continue;
        }
        if (!a) continue;
        const uint32_t ta = pressedAt[__builtin_ctz(pr[0])], tb = pressedAt[__builtin_ctz(pr[1])];
        if (ta == tb) continue;
        const bool aWins = mode == SocdMode::LastWin ? ta > tb : ta < tb;
        want |= aWins ? pr[0] : pr[1];
      }
      const uint32_t out = s.apply(in);
      if (out != want) {
        char msg[96];
        snprintf(msg, sizeof(msg), "passo %u: entrada %05x saida %05x esperado %05x",
                 static_cast<unsigned>(step), in, out, want);
        TEST_FAIL_MESSAGE(msg);
      }
      prev = in;
    }
  }
}

// 4 direções: nunca diagonal, nunca direção que não está segurada, e a
// recém-apertada (sozinha na varredura) é a que sai.
void test_four_way_random_sequences() {
  Rng rng(0xC0FFEEu);
  FourWayFilter f;
  uint32_t prev = 0;
  for (int step = 0; step < 100000; ++step) {
    uint32_t in = prev ^ (1u << rng.below(5));  // bit 4 = B1
    const uint32_t out = f.apply(in);
    TEST_ASSERT_TRUE(__builtin_popcount(out & DIRECTIONS) <= 1);
    TEST_ASSERT_EQUAL_HEX32(0, out & DIRECTIONS & ~in);
    TEST_ASSERT_EQUAL_HEX32(in & ~DIRECTIONS, out & ~DIRECTIONS);
    const uint32_t newDir = in & ~prev & DIRECTIONS;
    if (newDir) TEST_ASSERT_EQUAL_HEX32(newDir, out & DIRECTIONS);
    if (in & DIRECTIONS) TEST_ASSERT_NOT_EQUAL(0, out & DIRECTIONS);
    prev = in;
  }
}

// Atalhos com sequências aleatórias:
//  - trava ligada: a saída é sempre o que está segurado (a camada não zera
//    nada) e nenhum atalho dispara (só Unlock, que exige 2 s);
//  - trava desligada: com S1+S2 segurados a saída é 0; um botão que estava
//    na camada só volta ao jogo depois de solto (nada vaza).
void test_hotkeys_random_sequences() {
  Rng rng(0xBADC0DEu);
  {
    Hotkeys h;
    Config c;
    c.lockMenu = true;
    uint32_t held = 0, t = 0;
    Action a;
    for (int step = 0; step < 100000; ++step) {
      held ^= 1u << rng.below(kButtons);
      const uint32_t out = h.process(held, t += 1000, c, a);  // 1 ms: o combo nunca dura 2 s
      if (out != held) TEST_FAIL_MESSAGE("trava ligada: a saída deveria ser o segurado");
      if (a != Action::None) TEST_FAIL_MESSAGE("trava ligada: atalho disparou");
      if (h.captureHeld()) TEST_FAIL_MESSAGE("trava ligada: Capture");
    }
  }
  {
    Hotkeys h;
    Config c;
    c.mode = InputMode::Switch;
    uint32_t held = 0, t = 0, blocked = 0;
    Action a;
    // Só os botões que não mudam a config de forma que afete o teste.
    for (int step = 0; step < 100000; ++step) {
      held ^= 1u << rng.below(kButtons);
      const uint32_t out = h.process(held, t += 1000, c, a);
      const bool layer = (held & S1) && (held & S2);
      if (layer) {
        if (out != 0) TEST_FAIL_MESSAGE("camada aberta: saída deveria ser 0");
        blocked = held;
        TEST_ASSERT_EQUAL(static_cast<bool>(held & R3), h.captureHeld());
      } else {
        blocked &= held;
        if (out & blocked) TEST_FAIL_MESSAGE("botão da camada vazou para o jogo");
        if (out != (held & ~blocked)) TEST_FAIL_MESSAGE("botão comum sumiu");
      }
      TEST_ASSERT_NOT_EQUAL(static_cast<int>(Action::Unlock), static_cast<int>(a));
    }
  }
}

// Ida e volta do formato: configurações válidas aleatórias (semente fixa)
// sobrevivem a encode/decode, à info do WebHID e ao perfil; bytes
// aleatórios nunca viram configuração inválida.
void test_encode_decode_roundtrip_random() {
  Rng rng(0x5EED5EEDu);
  for (int i = 0; i < 20000; ++i) {
    Config c;
    // A-P3.33: todos os campos do formato 4, no intervalo inteiro.
    c.mode = static_cast<InputMode>(rng.below(static_cast<uint32_t>(kLastInputMode) + 1));
    c.lockMenu = rng.below(2);
    c.active = static_cast<uint8_t>(rng.below(kProfiles));
    c.orientation = static_cast<uint8_t>(rng.below(kOrientations));
    c.debounceUs = static_cast<uint16_t>(rng.below(kDebounceMaxUs + 1));
    c.debounceConfirm = rng.below(2);
    c.hidLayout = static_cast<HidLayout>(rng.below(static_cast<uint32_t>(kLastHidLayout) + 1));
    c.oledContrast = static_cast<uint8_t>(rng.next());
    c.oledSleepMin = static_cast<uint8_t>(rng.below(kOledSleepMaxMin + 1));
    c.oledLayout = static_cast<OledLayout>(rng.below(static_cast<uint32_t>(kLastOledLayout) + 1));
    c.xinputSubtype =
        static_cast<XInputSubtype>(rng.below(static_cast<uint32_t>(kLastXInputSubtype) + 1));
    randomName(rng, c.usbName, kUsbNameSize, true);
    c.wifiDisabled = rng.below(2);
    c.xinputFull = rng.below(2);
    for (auto& p : c.profiles) {
      p.socd = static_cast<SocdMode>(rng.below(static_cast<uint32_t>(kLastSocdMode) + 1));
      p.dpad = static_cast<DpadMode>(rng.below(static_cast<uint32_t>(kLastDpadMode) + 1));
      p.fourWay = rng.below(2);
      for (auto& r : p.remap) {
        const uint32_t v = rng.below(kButtons + 1);
        r = v == kButtons ? kNoButton : static_cast<uint8_t>(v);
      }
      p.enabled = rng.below(2);
      p.targetGame = static_cast<TargetGame>(rng.below(kTargetGames));
      p.toggleMask = rng.next() & btn::ALL & (rng.below(2) ? 0xFFFFFFFFu : 0u);
      randomName(rng, p.name, kProfileNameSize, false);
    }
    c.profiles[c.active].enabled = true;  // o ativo nunca fica desativado
    TEST_ASSERT_TRUE(isValid(c));
    uint8_t b[kConfigSize];
    encodeConfig(c, b);
    Config d;
    TEST_ASSERT_TRUE(decodeConfig(b, sizeof(b), d));
    TEST_ASSERT_TRUE(c == d);
    TEST_ASSERT_FALSE(configNeedsWrite(b, sizeof(b), c));
    uint8_t info[feature::kInfoSize];
    feature::encodeInfo(c, 0, feature::Status::Idle, info);
    Config e = d;
    for (auto& p : e.profiles) p = Profile{};
    Config f;
    TEST_ASSERT_EQUAL(feature::Status::Accepted, feature::decodeInfo(info, sizeof(info), e, f));
    for (uint8_t k = 0; k < kProfiles; ++k) f.profiles[k] = c.profiles[k];
    TEST_ASSERT_TRUE(c == f);

    // Lixo com o tamanho EXATO de cada versão (1..5; a 5 é "mais nova"):
    // o que decodificar tem de ser válido, e a carga tolerante sempre
    // entrega uma config válida.
    static const size_t kSizes[] = {kConfigSizeV1, kConfigSizeV2, kConfigSizeV3, kConfigSize,
                                    kConfigSize};
    const uint8_t ver = static_cast<uint8_t>(1 + rng.below(5));
    const size_t n = kSizes[ver - 1];
    for (size_t k = 0; k < n; ++k) b[k] = static_cast<uint8_t>(rng.next());
    b[0] = ver;
    if (ver == 4 && rng.below(2)) {  // perto do válido: um byte trocado
      encodeConfig(c, b);
      b[1 + rng.below(kConfigSize - 1)] ^= static_cast<uint8_t>(1 + rng.below(255));
    }
    if (decodeConfig(b, n, d)) TEST_ASSERT_TRUE(isValid(d));
    const LoadResult lr = loadConfig(b, n, d);
    TEST_ASSERT_TRUE(isValid(d));
    if (lr.status == LoadStatus::Ok) {
      TEST_ASSERT_EQUAL_HEX8(0, lr.badProfiles);
      TEST_ASSERT_FALSE(lr.badGlobal);
    }
  }
}

// A-P3.35: passeio aleatório pelo menu (abre com S1+S2 por 2 s, depois
// teclas ao acaso, às vezes segurando direções). Toda linha desenhada cabe em
// kMenuCols colunas e só tem ASCII imprimível; a config continua válida; com a
// trava ligada (de dentro do menu) o modo USB não muda mais; com a trava
// ligada de fora o menu nem abre e nada muda.
void test_menu_random_walk() {
  Rng rng(0x3E7Au);
  MenuInfo info;
  for (int round = 0; round < 2; ++round) {
    const bool lockedOutside = round == 1;
    Menu m;
    Config c;
    c.lockMenu = lockedOutside;
    const Config start = c;
    uint32_t t = 1000, held = 0;
    MenuCommand cmd;
    MenuView v;
    uint32_t openSteps = 0, lockedOpenSteps = 0;
    for (int step = 0; step < 200000; ++step) {
      if (!m.isOpen() && rng.below(64) == 0) {
        held = S1 | S2;  // segura até abrir
        for (int k = 0; k < 25; ++k) m.process(held, t += 100000, c, cmd);
        held = 0;
      }
      if (rng.below(3) == 0) held ^= 1u << rng.below(kButtons);
      else held = rng.below(4) == 0 ? 0 : held;
      t += rng.below(8) == 0 ? 400000 : 1000 + rng.below(30000);
      const bool lockedBefore = c.lockMenu;
      const InputMode modeBefore = c.mode;
      const uint32_t out = m.process(held, t, c, cmd);
      if (!isValid(c)) TEST_FAIL_MESSAGE("menu deixou a config inválida");
      if (m.isOpen() && out != 0) TEST_FAIL_MESSAGE("menu aberto deixou botão passar");
      openSteps += m.isOpen();
      lockedOpenSteps += m.isOpen() && c.lockMenu;
      if (lockedBefore && c.lockMenu && c.mode != modeBefore)
        TEST_FAIL_MESSAGE("com a trava ligada o modo USB mudou pelo menu");
      if (lockedOutside) {
        if (m.isOpen()) TEST_FAIL_MESSAGE("trava de fora: o menu abriu");
        if (!(c == start)) TEST_FAIL_MESSAGE("trava de fora: a config mudou");
      }
      if ((step & 15) == 0 || m.isOpen()) {
        m.render(c, info, v);
        for (uint8_t l = 0; l < kMenuLines; ++l) {
          const size_t len = strnlen(v.line[l], kMenuCols + 1);
          if (len > kMenuCols) TEST_FAIL_MESSAGE("linha do menu passa de kMenuCols");
          for (size_t k = 0; k < len; ++k)
            if (v.line[l][k] < 0x20 || v.line[l][k] > 0x7E)
              TEST_FAIL_MESSAGE("letra fora do ASCII imprimível no menu");
        }
        if (v.highlight >= static_cast<int8_t>(kMenuLines)) TEST_FAIL_MESSAGE("destaque fora da tela");
      }
    }
    // O passeio tem de ter andado pelo menu de verdade.
    if (!lockedOutside) {
      TEST_ASSERT_GREATER_THAN_UINT32(2000, openSteps);
      TEST_ASSERT_GREATER_THAN_UINT32(0, lockedOpenSteps);  // a trava ligou pelo menu
    }
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_socd_exhaustive_never_opposites);
  RUN_TEST(test_reports_axes_only_extremes);
  RUN_TEST(test_remap_times_orientation);
  RUN_TEST(test_socd_first_last_against_model);
  RUN_TEST(test_four_way_random_sequences);
  RUN_TEST(test_hotkeys_random_sequences);
  RUN_TEST(test_encode_decode_roundtrip_random);
  RUN_TEST(test_menu_random_walk);
  return UNITY_END();
}
