// Regras puras do código de plataforma (src/), por módulo (A-P3.66): LED e
// buzzer (status_led.h), tela do Wi-Fi no OLED (wifi_screen.h), medição USB
// (usb_timing.h: ChangeClock, janela da ISR e o pino "lido pelo host") e o
// cabeçalho longo demais do modo Wi-Fi (web_api.h). Análise interna de
// dez/2026: A-P2.9, A-P2.11, A-P3.16, A-P3.17, A-P3.23, A-P3.26, A-P3.31.
// Rodar no PC:  pio test -e native
#include <unity.h>

#include <string.h>

#include "status_blink.h"
#include "status_led.h"
#include "usb_timing.h"
#include "web_api.h"
#include "wifi_screen.h"

void setUp() {}
void tearDown() {}

// ------------------------------------------------------------- LED ----

// A tabela do uso.md, na ordem de prioridade: cada linha vence as de baixo.
void test_led_priority_table() {
  const uint32_t on = 0;  // fase acesa de toda piscada periódica
  LedState s;
  s.mode = InputMode::Switch;
  TEST_ASSERT_EQUAL(LedColor::Mode, ledDecide(s, on, false, BlinkColor::Off).color);
  s.lock = true;
  TEST_ASSERT_EQUAL(LedColor::Mode, ledDecide(s, on, false, BlinkColor::Off).color);
  TEST_ASSERT_EQUAL(LedColor::Off, ledDecide(s, 1950000, false, BlinkColor::Off).color);  // 100 ms apagado
  s.mounted = false;  // esperando o USB vence a trava
  TEST_ASSERT_EQUAL(LedColor::Off, ledDecide(s, 600000, false, BlinkColor::Off).color);
  // Piscadas de estado vencem "esperando o USB".
  LedDecision d = ledDecide(s, 600000, true, BlinkColor::White);
  TEST_ASSERT_EQUAL(LedColor::White, d.color);
  TEST_ASSERT_EQUAL(BlinkColor::White, d.plan);
  // Combo de boot vence as piscadas (e o plano não chega ao buzzer).
  s.bootCombo = true;
  s.bootComboMode = InputMode::Keyboard;
  d = ledDecide(s, on, true, BlinkColor::White);
  TEST_ASSERT_EQUAL(LedColor::NewMode, d.color);
  TEST_ASSERT_EQUAL(BlinkColor::Off, d.plan);
  s.bootComboWhite = true;
  TEST_ASSERT_EQUAL(LedColor::White, ledDecide(s, on, false, BlinkColor::Off).color);
  TEST_ASSERT_EQUAL(LedColor::Off, ledDecide(s, 130000, false, BlinkColor::Off).color);  // 4 Hz
  s.layer = true;
  TEST_ASSERT_EQUAL(LedColor::White, ledDecide(s, 130000, false, BlinkColor::Off).color);  // fixo
  s.webMode = true;
  TEST_ASSERT_EQUAL(LedColor::Off, ledDecide(s, 600000, false, BlinkColor::Off).color);  // 1 Hz
  s.confirming = true;
  TEST_ASSERT_EQUAL(LedColor::White, ledDecide(s, 600000, false, BlinkColor::Off).color);  // 5 Hz: acesa
  TEST_ASSERT_EQUAL(LedColor::Off, ledDecide(s, 150000, false, BlinkColor::Off).color);
  s.safeMode = true;
  TEST_ASSERT_EQUAL(LedColor::Red, ledDecide(s, on, false, BlinkColor::Off).color);
  TEST_ASSERT_EQUAL(LedColor::Blue, ledDecide(s, 600000, false, BlinkColor::Off).color);
}

void test_led_plan_colors_and_buzzer() {
  LedState s;
  TEST_ASSERT_EQUAL(LedColor::Magenta, ledDecide(s, 0, true, BlinkColor::Magenta).color);
  TEST_ASSERT_EQUAL(LedColor::Mode, ledDecide(s, 0, true, BlinkColor::Mode).color);
  TEST_ASSERT_EQUAL(LedColor::Off, ledDecide(s, 0, true, BlinkColor::Off).color);  // pausa do plano
  TEST_ASSERT_EQUAL_UINT32(kBuzzHighHz, buzzerHz(false, BlinkColor::Mode));
  TEST_ASSERT_EQUAL_UINT32(kBuzzHighHz, buzzerHz(false, BlinkColor::Magenta));
  TEST_ASSERT_EQUAL_UINT32(kBuzzLowHz, buzzerHz(false, BlinkColor::White));
  TEST_ASSERT_EQUAL_UINT32(0, buzzerHz(false, BlinkColor::Off));
  TEST_ASSERT_EQUAL_UINT32(0, buzzerHz(true, BlinkColor::Mode));  // mudo com a trava
}

// A-P3.3: a mesma sequência não recomeça (leds.cpp usa samePlan).
void test_led_same_plan() {
  const BlinkPlan a = statusPlan(SocdMode::LastWin, 1, 0);
  TEST_ASSERT_TRUE(samePlan(a, statusPlan(SocdMode::LastWin, 1, 0)));
  TEST_ASSERT_FALSE(samePlan(a, statusPlan(SocdMode::LastWin, 2, 0)));
  TEST_ASSERT_FALSE(samePlan(a, statusPlan(SocdMode::Neutral, 1, 0)));
  TEST_ASSERT_FALSE(samePlan(countPlan(2), countPlan(3)));
}

// ------------------------------------------------------- tela do Wi-Fi ----

bool onlyUpper(char c) { return c >= 'A' && c <= 'Z'; }

void test_wifi_screen_lines() {
  WifiScreen w;
  formatWifiScreen("Leverless-AB12", "abcdefghjk", nullptr, w);
  TEST_ASSERT_EQUAL_STRING("WIFI 192.168.4.1", w.line[0]);
  TEST_ASSERT_EQUAL_STRING("Leverless-AB12", w.line[1]);  // como é (A-P3.23)
  TEST_ASSERT_EQUAL_STRING("SENHA:", w.line[2]);
  TEST_ASSERT_EQUAL_STRING("abcdefghjk", w.line[3]);
  // 21 letras cabem inteiras; 22 não aparecem cortadas.
  formatWifiScreen("x", "abcdefghijklmnopqrstu", nullptr, w);
  TEST_ASSERT_EQUAL_STRING("abcdefghijklmnopqrstu", w.line[3]);
  formatWifiScreen("x", "abcdefghijklmnopqrstuv", nullptr, w);
  TEST_ASSERT_EQUAL_STRING("(A ESCOLHIDA)", w.line[3]);
  // Letra que a fonte não tem: não mostra nada errado.
  formatWifiScreen("x", "ABCdefgh", onlyUpper, w);
  TEST_ASSERT_EQUAL_STRING("(A ESCOLHIDA)", w.line[3]);
  formatWifiScreen("x", "ABCDEFGH", onlyUpper, w);
  TEST_ASSERT_EQUAL_STRING("ABCDEFGH", w.line[3]);
  // Sem senha: linhas 2 e 3 vazias. "" = trocada pela página.
  formatWifiScreen("x", nullptr, nullptr, w);
  TEST_ASSERT_EQUAL_STRING("", w.line[2]);
  TEST_ASSERT_EQUAL_STRING("", w.line[3]);
  formatWifiScreen("x", "", nullptr, w);
  TEST_ASSERT_EQUAL_STRING("(A ESCOLHIDA)", w.line[3]);
  // Toda linha cabe nas 21 colunas.
  formatWifiScreen("Leverless-ABCDEFGHIJKLMNOPQRSTUVWXYZ", "12345678", nullptr, w);
  for (size_t i = 0; i < kWifiScreenLines; ++i) TEST_ASSERT_TRUE(strlen(w.line[i]) <= kWifiScreenCols);
}

// --------------------------------------------------------- medição USB ----

// A-P2.9: com o endpoint ocupado, a amostra começa na 1ª varredura que viu a
// mudança, não na volta em que o relatório saiu.
void test_change_clock_counts_wait_for_busy_endpoint() {
  ChangeClock c;
  TEST_ASSERT_EQUAL_UINT32(100, c.see(false, 100));
  TEST_ASSERT_EQUAL_UINT32(1000, c.see(true, 1000));  // viu a mudança; endpoint ocupado
  TEST_ASSERT_EQUAL_UINT32(1000, c.see(true, 1100));  // ainda ocupado
  TEST_ASSERT_EQUAL_UINT32(1000, c.see(true, 1500));  // outra mudança: conta da 1ª
  TEST_ASSERT_TRUE(c.pending());
  c.sent();
  TEST_ASSERT_FALSE(c.pending());
  TEST_ASSERT_EQUAL_UINT32(2000, c.see(true, 2000));
  // Voltou ao que já foi entregue antes de sair: nada pendente.
  TEST_ASSERT_EQUAL_UINT32(2100, c.see(false, 2100));
  TEST_ASSERT_EQUAL_UINT32(2200, c.see(true, 2200));
  // Na medição: espera de 500 µs pelo endpoint entra na amostra.
  UsbTiming t;
  t.reset();
  ChangeClock k;
  (void)k.see(true, 10000);                  // varredura viu o aperto; ocupado
  t.onArmed(k.see(true, 10500), true, true);  // saiu 500 µs depois
  k.sent();
  t.onComplete(11000, true);
  TEST_ASSERT_EQUAL_UINT32(1000, t.press().max());  // não 500
}

// A-P3.17: a regra real da janela ISR -> tarefa (antes só em usb_saida.cpp).
void test_usb_timing_isr_window_rule() {
  UsbTiming t;
  t.reset();
  // Um fim de transferência sem SETUP: amostra.
  TEST_ASSERT_TRUE(t.onHookXfer(1000));
  t.onComplete(1040, true);
  TEST_ASSERT_EQUAL_UINT32(1, t.isrToTask().count());
  TEST_ASSERT_EQUAL_UINT32(40, t.isrToTask().max());
  // Sem a medição ligada: não guarda.
  TEST_ASSERT_TRUE(t.onHookXfer(2000));
  t.onComplete(2040, false);
  TEST_ASSERT_EQUAL_UINT32(1, t.isrToTask().count());
  // Pedido de controle no meio (configurador aberto): janela descartada.
  t.onHookSetup();
  TEST_ASSERT_FALSE(t.onHookXfer(3000));  // EP0: o pino NÃO inverte (A-P3.16)
  TEST_ASSERT_FALSE(t.onHookXfer(3100));  // o do gamepad, ainda depois do SETUP
  t.onComplete(3140, true);
  TEST_ASSERT_EQUAL_UINT32(1, t.isrToTask().count());
  // Dois fins de transferência sem SETUP (um perdido pela tarefa): descarta.
  TEST_ASSERT_TRUE(t.onHookXfer(4000));
  TEST_ASSERT_TRUE(t.onHookXfer(4100));
  t.onComplete(4140, true);
  TEST_ASSERT_EQUAL_UINT32(1, t.isrToTask().count());
  // De volta ao normal.
  TEST_ASSERT_TRUE(t.onHookXfer(5000));
  t.onComplete(5010, true);
  TEST_ASSERT_EQUAL_UINT32(2, t.isrToTask().count());
  // reset() zera os contadores da ISR junto com os da tarefa.
  t.onHookSetup();
  t.reset();
  TEST_ASSERT_TRUE(t.onHookXfer(6000));
  t.onComplete(6020, true);
  TEST_ASSERT_EQUAL_UINT32(1, t.isrToTask().count());
  TEST_ASSERT_EQUAL_UINT32(20, t.isrToTask().max());
}

// Contadores da ISR dando a volta (2^32 transferências).
void test_usb_timing_hook_counters_wrap() {
  UsbTiming t;
  t.reset();
  for (int i = 0; i < 5; ++i) {
    TEST_ASSERT_TRUE(t.onHookXfer(100u * i));
    t.onComplete(100u * i + 7, true);
  }
  TEST_ASSERT_EQUAL_UINT32(5, t.isrToTask().count());
}

// ------------------------------------------------------- Wi-Fi (HTTP) ----

// A-P3.26: Origin longo demais vira kWebHeaderTooLong: presente e recusado.
void test_web_header_too_long_is_refused() {
  TEST_ASSERT_FALSE(isAllowedOrigin(kWebHeaderTooLong, nullptr));
  TEST_ASSERT_FALSE(isAllowedHost(kWebHeaderTooLong, nullptr));
  TEST_ASSERT_EQUAL(WebVerdict::BadOrigin,
                    webCheckRequest(true, "/api/config", "192.168.4.1", kWebHeaderTooLong, nullptr, false));
  TEST_ASSERT_EQUAL(WebVerdict::BadHost,
                    webCheckRequest(false, "/api/estado", kWebHeaderTooLong, nullptr, nullptr, false));
  // Ausente continua aceito (não é navegador; o X-Leverless exige CORS).
  TEST_ASSERT_EQUAL(WebVerdict::Allow, webCheckRequest(true, "/api/config", "192.168.4.1", nullptr, nullptr, false));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_led_priority_table);
  RUN_TEST(test_led_plan_colors_and_buzzer);
  RUN_TEST(test_led_same_plan);
  RUN_TEST(test_wifi_screen_lines);
  RUN_TEST(test_change_clock_counts_wait_for_busy_endpoint);
  RUN_TEST(test_usb_timing_isr_window_rule);
  RUN_TEST(test_usb_timing_hook_counters_wrap);
  RUN_TEST(test_web_header_too_long_is_refused);
  return UNITY_END();
}
