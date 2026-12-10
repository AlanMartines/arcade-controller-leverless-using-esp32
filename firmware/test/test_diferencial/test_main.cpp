// Teste diferencial do SOCD (R2-P2.23): o SocdCleaner deste projeto contra
// uma cópia fixada do runSOCDCleaner do GP2040-CE (gp2040_socd.h, MIT,
// commit 8d1d58a). Os testes de propriedade garantem invariantes; este
// garante que o comportamento bate com a referência de fato, varredura a
// varredura, em TODAS as sequências de até 6 estados do D-pad (16 estados
// possíveis por varredura, apertos e solturas simultâneos incluídos), nos 5
// modos. Com sanitizer (native_asan) a profundidade cai para 5, para não
// levar meio minuto.
//
// Resultado em dez/2026: nenhuma diferença. Se uma versão nova do GP2040-CE
// mudar o comportamento, atualize a cópia, documente a diferença em
// docs/torneio.md e liste-a em kKnownDifferences.
// Rodar: pio test -e native
#include <unity.h>

#include <stdio.h>

#include <string>
#include <vector>

#include "buttons.h"
#include "socd.h"
#include "gp2040_socd.h"

void setUp() {}
void tearDown() {}

namespace {

#if defined(__SANITIZE_ADDRESS__)
constexpr int kDepth = 5;
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
constexpr int kDepth = 5;
#else
constexpr int kDepth = 6;
#endif
#else
constexpr int kDepth = 6;
#endif

// Diferenças conhecidas e aceitas (nenhuma hoje).
constexpr int kKnownDifferences = 0;

struct Explorer {
  SocdMode mode;
  SocdCleaner ours;
  std::vector<uint8_t> seq;
  uint32_t compared = 0;
  int differences = 0;
  std::string first;

  explicit Explorer(SocdMode m) : mode(m), ours(m) { gp2040::gp2040Reset(); }

  void dfs(int depth) {
    if (depth == kDepth) return;
    for (uint8_t s = 0; s < 16; ++s) {
      const SocdCleaner saved = ours;
      const auto ud = gp2040::lastUD, lr = gp2040::lastLR;
      // Um botão de ataque junto: não pode mudar nada nas direções.
      const uint32_t raw = s | (depth % 2 ? btn::B1 : 0u);
      const uint32_t mine = ours.apply(raw);
      const uint8_t ref =
          gp2040::runSOCDCleaner(static_cast<gp2040::SOCDMode>(static_cast<uint8_t>(mode)), s);
      seq.push_back(s);
      ++compared;
      TEST_ASSERT_EQUAL_HEX32(raw & ~btn::DIRECTIONS, mine & ~btn::DIRECTIONS);
      if ((mine & btn::DIRECTIONS) != ref) {
        if (differences++ == 0) {
          char buf[96];
          int n = snprintf(buf, sizeof(buf), "modo %u:", static_cast<unsigned>(mode));
          for (uint8_t x : seq) n += snprintf(buf + n, sizeof(buf) - n, " %x", x);
          snprintf(buf + n, sizeof(buf) - n, " -> nosso %x, GP2040-CE %x",
                   static_cast<unsigned>(mine & btn::DIRECTIONS), ref);
          first = buf;
        }
      } else {
        dfs(depth + 1);
      }
      seq.pop_back();
      ours = saved;
      gp2040::lastUD = ud;
      gp2040::lastLR = lr;
    }
  }
};

void runMode(SocdMode m) {
  Explorer e(m);
  e.dfs(0);
  uint32_t expected = 0, level = 1;
  for (int d = 0; d < kDepth; ++d) {
    level *= 16;
    expected += level;
  }
  TEST_ASSERT_EQUAL_MESSAGE(kKnownDifferences, e.differences, e.first.c_str());
  if (kKnownDifferences == 0) TEST_ASSERT_EQUAL_UINT32(expected, e.compared);  // nada podado
}

}  // namespace

void test_diff_up_priority() { runMode(SocdMode::UpPriority); }
void test_diff_neutral() { runMode(SocdMode::Neutral); }
void test_diff_last_win() { runMode(SocdMode::LastWin); }
void test_diff_first_win() { runMode(SocdMode::FirstWin); }
void test_diff_bypass() { runMode(SocdMode::Bypass); }

// Exemplos clássicos, para ler: segurar ← e apertar → (Última vence: →;
// Primeira vence: ←), os dois na mesma varredura (neutro).
void test_diff_readable_examples() {
  using namespace btn;
  gp2040::gp2040Reset();
  SocdCleaner last(SocdMode::LastWin);
  TEST_ASSERT_EQUAL_HEX32(LEFT, last.apply(LEFT));
  TEST_ASSERT_EQUAL_HEX32(RIGHT, last.apply(LEFT | RIGHT));
  TEST_ASSERT_EQUAL(LEFT, gp2040::runSOCDCleaner(gp2040::SOCD_MODE_SECOND_INPUT_PRIORITY, LEFT));
  TEST_ASSERT_EQUAL(RIGHT, gp2040::runSOCDCleaner(gp2040::SOCD_MODE_SECOND_INPUT_PRIORITY, LEFT | RIGHT));
  gp2040::gp2040Reset();
  SocdCleaner first(SocdMode::FirstWin);
  TEST_ASSERT_EQUAL_HEX32(0, first.apply(LEFT | RIGHT));
  TEST_ASSERT_EQUAL(0, gp2040::runSOCDCleaner(gp2040::SOCD_MODE_FIRST_INPUT_PRIORITY, LEFT | RIGHT));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_diff_up_priority);
  RUN_TEST(test_diff_neutral);
  RUN_TEST(test_diff_last_win);
  RUN_TEST(test_diff_first_win);
  RUN_TEST(test_diff_bypass);
  RUN_TEST(test_diff_readable_examples);
  return UNITY_END();
}
