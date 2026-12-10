// Leverless arcade controller — ESP32-S3-DevKitC-1, USB HID com fio.
// Versão para a Arduino IDE (2.x). ARQUIVO GERADO por arduino/gerar_sketch.py
// a partir de firmware/src/main.cpp: edite lá e gere de novo.
//
// Configuração na Arduino IDE:
//   - Gerenciador de placas: "esp32" da Espressif Systems, versão 4.0.0
//     (arduino-cli: esp32:esp32@4.0.0, o mesmo framework do espressif32 9.0.0
//     do PlatformIO; é a versão testada no CI)
//   - Placa: "ESP32S3 Dev Module"
//   - USB Mode: "USB-OTG (TinyUSB)"        <- obrigatório para virar controle
//   - USB CDC On Boot: "Disabled"
//   - Upload Mode: "UART0 / Hardware CDC"
//   - Porta: a da entrada USB-C marcada "UART" (ou "COM") da DevKit
// Depois de gravar, ligue o PC na entrada USB-C marcada "USB": é por ela que
// o controle aparece. O log sai pela "UART" a 115200.
//
// Pinos, combos de boot, atalhos e modos SOCD: ver docs/pinout.md e README.md.

#include <Arduino.h>

#include "device/usbd_pvt.h"
#include "esp32-hal-tinyusb.h"

// Protótipos explícitos: sem eles o pré-processador do .ino insere os de
// setup()/loop() e dos callbacks da TinyUSB dentro de um namespace anônimo.
// Escritos IGUAIS às definições (nomes de parâmetro inclusive, numa linha
// só): a Arduino IDE só deixa de gerar o protótipo dela quando o texto bate,
// e o dela sai errado para "T const*" e antes dos tipos do núcleo.
void setup();
void loop();
uint8_t const* tud_hid_descriptor_report_cb(uint8_t);
uint16_t tud_hid_get_report_cb(uint8_t, uint8_t id, hid_report_type_t type, uint8_t* buf, uint16_t len);
void tud_hid_set_report_cb(uint8_t, uint8_t id, hid_report_type_t type, uint8_t const* buf, uint16_t len);
void tud_hid_report_complete_cb(uint8_t, uint8_t const*, uint16_t);
void tud_event_hook_cb(uint8_t rhport, uint32_t eventid, bool in_isr);
extern "C" usbd_class_driver_t const* usbd_app_driver_get_cb(uint8_t* count);

// Leverless arcade controller — ESP32-S3, USB com fio.
//
// Fluxo por varredura:
//   GPIO cru -> debounce -> orientação das direções -> menu do OLED (S1+S2
//   por 2 s, só com display) -> atalhos (S1+S2) -> remapeamento -> trava
//   (modo torneio) -> alternar (acessibilidade) -> Capture (Switch) ->
//   4 direções -> limpeza SOCD -> relatório USB (HID, XInput, Switch,
//   Teclado ou minis retrô) e, opcional, a UART do overlay
// A lógica fica em lib/core (testada no PC com `pio test -e native`); aqui só
// fica o que depende do hardware.
//
// Só APIs nativas do ESP-IDF e da TinyUSB que já vêm no núcleo Arduino:
//   - USB:   TinyUSB direto (usb_saida.cpp; XInput com driver de classe próprio)
//   - NVS:   nvs_open / nvs_get_blob / nvs_set_blob, com cópia A/B na
//            partição spiffs (esp_partition_*, config_backup.h)
//   - GPIO:  gpio_config + leitura única de GPIO_IN_REG
//   - LED:   RMT do núcleo (rgbLedWrite), só o LED RGB da DevKit; buzzer por LEDC
//   - OLED:  Wire do núcleo, numa tarefa separada
//   - UART:  driver/uart (uart_tx_chars, não bloqueia) para o overlay
//   - tempo: esp_timer_get_time
//   - Wi-Fi: esp_wifi + esp_http_server, só no modo configuração (web_mode.cpp)
//   - robustez: task watchdog (2 s) no laço, modo seguro (RTC_NOINIT_ATTR +
//     esp_reset_reason, decisão em lib/core/src/safe_mode.h), resumo do core
//     dump (esp_core_dump_get_summary) e elf_sha256 (esp_app_get_description)
// Log pela classe Serial (porta "UART", 115200).
//
// Sem turbo nem macros de propósito: são proibidos pela EVO, Capcom Pro Tour,
// Tekken World Tour e Combo Breaker. Um botão físico aciona no máximo um
// botão do jogo.

#include <Arduino.h>

#include "boot_gate.h"
#include "bootloader_random.h"
#include "buttons.h"
#include "config.h"
#include "config_backup.h"
#include "conformity.h"
#include "debounce.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_app_desc.h"
#include "esp_arduino_version.h"
#include "esp_core_dump.h"
#include "esp_intr_alloc.h"
#include "esp_partition.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "feature.h"
#include "fourway.h"
#include "hold_confirm.h"
#include "hotkeys.h"
#include "input_history.h"
#include "input_log.h"
#include "leds.h"
#include "menu.h"
#include "nvs.h"
#include "oled.h"
#include "pins.h"
#include "safe_mode.h"
#include "save_scheduler.h"
#include "screen_saver.h"
#include "short_test.h"
#include "soc/gpio_reg.h"
#include "soc/io_mux_reg.h"
#include "socd.h"
#include "status_blink.h"
#include "stuck_input.h"
#include "telemetry.h"
#include "toggle.h"
#include "usb_saida.h"
#include "version.h"
#include "web_mode.h"

// Contador do modo seguro: sobrevive a reset (pânico, watchdog, esp_restart)
// mas não a falta de energia. safeModeDecide confere o número mágico.
RTC_NOINIT_ATTR SafeModeCounter gSafeCounter;

namespace {

constexpr const char* kNvsNamespace = "leverless";
constexpr uint32_t kWdtTimeoutMs = 2000;
constexpr uint32_t kStatsEveryUs = 62500;     // relatórios 8 e 10 a ~16 Hz
constexpr uint32_t kNoUsbWarnUs = 3000000;    // "SEM USB" no OLED
constexpr uint32_t kLockSwitchDebounceUs = 20000;
// A página lê a situação do comando a cada 50 ms: espera ela ver "executado"
// antes de sumir da USB (senão ela mostra erro num salvar que deu certo).
constexpr uint32_t kReplyBeforeRestartMs = 300;

Debouncer debouncer(kDebounceDefaultUs);
SocdCleaner socd;
Hotkeys hotkeys;
Menu menu;
Config config;
Config gBeforeMenu;  // configuração quando o menu abriu (para saber se salva)
bool gWebMode = false;  // modo configuração por Wi-Fi (S2 segurado no boot)
Telemetry telemetry;
FourWayFilter fourWay;
ToggleFilter gToggle;
InputHistory history;
InputLog gInputLog;
ScreenSaver saver;
SaveScheduler gSave;
StuckInputDetector gStuck;
IdleTicker gIdleTicker(1000);
uint32_t gLastPublishUs = 0;

bool gOledOk = false;    // display encontrado: só então o menu existe
bool gSafeMode = false;  // 3 travamentos seguidos: Config{} na RAM, nada gravado
bool gReadOnly = false;  // config gravada por firmware mais novo: não grava
bool gStable = false;    // já rodou kSafeModeStableUs (contador zerado)
bool gConfigRestored = false;  // a config veio da cópia A/B (R2-P1.8)
ResetKind gResetKind = ResetKind::Other;
uint8_t gActiveSeen = 0;  // perfil ativo da última vez (zera o filtro de 4 direções)
uint32_t gConfigRev = 0;  // muda a cada mudança de configuração (OLED)
int8_t gGpioByBit[kButtons];

// Bloco gravado na NVS (para não gravar de novo o que já está lá).
uint8_t gStored[256];
size_t gStoredLen = 0;

// Confirmação física (fábrica e gravador pedidos pelo PC).
HoldConfirm gConfirm;
feature::Command gConfirmCmd = feature::Command::None;
bool gConfirmFromWeb = false;
uint32_t gConfirmStartUs = 0;
// Segurados quando a confirmação acabou sem executar (prazo): ficam fora do
// jogo até soltar, como na camada de atalhos e no menu.
uint32_t gAfterConfirm = 0;

// Telemetria pesada (pilhas), recalculada num momento ocioso (~1 s).
uint16_t gStackLoop = 0, gStackUsb = 0, gStackOled = 0;

// Diagnóstico de campo (relatórios 10 e 11, JSON do Wi-Fi, tela Sobre).
feature::Diag gDiag;
feature::CoreDump gCoreDump;
char gElfHex[2 * feature::kElfShaSize + 1] = "";
uint32_t gGpioDivergences = 0;
ShortTestResult gShortTest;
bool gMenuShortTest = false;   // autoteste pedido pelo menu: roda sem botão apertado
// Apagar o core dump (comando 11 / POST no Wi-Fi): espera um momento quieto
// (sem botão, sem confirmação, menu fechado), porque o apagamento para ~0,5 s.
bool gClearCrashPending = false;
bool gClearCrashFromUsb = false;

// Chave física de trava (R2-P2.11).
bool gLockSwitch = false;   // chave fechada (debounced)
bool gSoftLock = false;     // trava por software guardada enquanto a chave força
bool gLockRawLast = false;
uint32_t gLockRawSinceUs = 0;

// UART do overlay (R2-P2.47).
bool gOverlayOk = false;
uint32_t gOverlayLast = 0xFFFFFFFF;

// Relógio em ms a partir do esp_timer de 64 bits. NÃO use now/1000 de um
// uint32 em µs: ele dá a volta a cada ~71,6 min e o ms derivado pula para
// trás no meio da faixa de 32 bits (gravação adiada, entrada presa...).
inline uint32_t clockMs() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }

// ---------------------------------------------------------------- GPIO ----

constexpr uint32_t buildGpioMask() {
  uint32_t m = 0;
  for (const auto& p : pins::kMap) m |= 1u << p.gpio;
  return m;
}
constexpr uint32_t kGpioMask = buildGpioMask();
constexpr uint32_t kLockMask = pins::kLockSwitch >= 0 ? 1u << (pins::kLockSwitch & 31) : 0u;
static_assert([] {
  for (const auto& p : pins::kMap)
    if (p.gpio >= 32) return false;
  return true;
}(), "todos os botões precisam estar em GPIO 0-31 (leitura única de GPIO_IN_REG)");
static_assert(pins::kLockSwitch < 32, "a chave de trava é lida em GPIO_IN_REG (0-31)");
static_assert((kLockMask & kGpioMask) == 0, "a chave de trava não pode usar o pino de um botão");

void initGpio() {
  gpio_config_t io = {};
  io.pin_bit_mask = kGpioMask | kLockMask;
  io.mode = GPIO_MODE_INPUT;
  io.pull_up_en = GPIO_PULLUP_ENABLE;
  io.pull_down_en = GPIO_PULLDOWN_DISABLE;
  io.intr_type = GPIO_INTR_DISABLE;
  ESP_ERROR_CHECK(gpio_config(&io));
  for (uint8_t i = 0; i < kButtons; ++i) gGpioByBit[i] = -1;
  for (const auto& p : pins::kMap) gGpioByBit[__builtin_ctz(p.button)] = static_cast<int8_t>(p.gpio);
}

// Uma leitura de registrador para todos os botões (ativos em nível baixo).
inline uint32_t readRaw() {
  const uint32_t pressedPins = ~REG_READ(GPIO_IN_REG) & kGpioMask;
  uint32_t buttons = 0;
  for (const auto& p : pins::kMap) {
    if (pressedPins & (1u << p.gpio)) buttons |= p.button;
  }
  return buttons;
}

// Segunda leitura da confirmação do debounce (Config::debounceConfirm).
uint32_t readRawConfirm(void*) {
  esp_rom_delay_us(30);
  return readRaw();
}

inline bool lockSwitchClosed() { return kLockMask != 0 && (REG_READ(GPIO_IN_REG) & kLockMask) == 0; }

// R2-P2.20: ~1x/s, num momento ocioso, confere e reaplica entrada + pull-up
// dos pinos dos botões (e da chave). Uma ESD pode mexer nos registradores
// sem resetar o chip. gpio_get_io_config lê também o pull-up dos pinos RTC
// (no S3 ele fica no RTCIO). Devolve quantos pinos estavam diferentes.
uint32_t reapplyGpio() {
  uint32_t diverged = 0;
  const uint32_t mask = kGpioMask | kLockMask;
  for (uint8_t g = 0; g < 32; ++g) {
    if (!(mask & (1u << g))) continue;
    gpio_io_config_t c = {};
    if (gpio_get_io_config(static_cast<gpio_num_t>(g), &c) != ESP_OK) continue;
    if (c.pu && !c.pd && c.ie && !c.oe && c.fun_sel == PIN_FUNC_GPIO) continue;
    ++diverged;
    gpio_config_t io = {};
    io.pin_bit_mask = 1ull << g;
    io.mode = GPIO_MODE_INPUT;
    io.pull_up_en = GPIO_PULLUP_ENABLE;
    io.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io.intr_type = GPIO_INTR_DISABLE;
    if (gpio_config(&io) != ESP_OK) Serial.printf("leverless: GPIO%u não reaplicado\n", g);
  }
  return diverged;
}

// R2-P3.14: autoteste da matriz de curtos. Cada botão (solto) vira saída em
// nível baixo por ~50 µs e anotamos quais outras entradas caem junto. É
// seguro: os botões só ligam ao GND. Bloqueia o laço ~3 ms (só a pedido).
ShortTestResult runShortTest() {
  uint32_t fell[kShortTestPins] = {};
  const uint32_t baselineLow = readRaw();
  uint32_t tested = 0;
  for (const auto& p : pins::kMap) {
    tested |= p.button;
    if (baselineLow & p.button) continue;  // apertado: não dá para testar
    const auto g = static_cast<gpio_num_t>(p.gpio);
    gpio_set_level(g, 0);
    gpio_set_direction(g, GPIO_MODE_INPUT_OUTPUT);
    esp_rom_delay_us(50);
    fell[__builtin_ctz(p.button)] = readRaw() & ~p.button;
    gpio_set_direction(g, GPIO_MODE_INPUT);
    esp_rom_delay_us(100);  // o pull-up recarrega a linha antes do próximo
  }
  return interpretShortTest(fell, tested, baselineLow);
}

// ----------------------------------------------- pino de latência (IO47) ----
// Inverte o nível a cada relatório entregue à USB (sem atraso nenhum): com um
// osciloscópio ou analisador lógico no pino e no barramento USB dá para medir
// a latência de fora. kLatencyPin = -1 desliga.
static_assert(pins::kLatencyPin < 0 || pins::kLatencyPin >= 32,
              "o pino de latência usa os registradores GPIO_OUT1 (pinos 32+)");
bool gLatencyLevel = false;

void latencyBegin() {
  if (pins::kLatencyPin < 0) return;
  pinMode(pins::kLatencyPin, OUTPUT);
  digitalWrite(pins::kLatencyPin, LOW);
}

inline void latencyToggle() {
  if (pins::kLatencyPin < 0) return;
  gLatencyLevel = !gLatencyLevel;
  const uint32_t bit = 1u << ((pins::kLatencyPin - 32) & 31);
  REG_WRITE(gLatencyLevel ? GPIO_OUT1_W1TS_REG : GPIO_OUT1_W1TC_REG, bit);
}

// ------------------------------------------------- UART do overlay ----
// Quadro de 6 bytes a cada mudança da saída (depois do SOCD): 0xA5, máscara
// (uint32 LE, bits de buttons.h) e o XOR dos 4 bytes da máscara. 921600 8N1,
// só TX (UART1). uart_tx_chars não bloqueia: com a FIFO cheia o quadro sai
// cortado e o leitor ressincroniza pelo 0xA5 e pelo XOR.
constexpr uint8_t kOverlaySync = 0xA5;
constexpr int kOverlayBaud = 921600;

void overlayBegin() {
  if (pins::kOverlayUartTx < 0) return;
  uart_config_t uc = {};
  uc.baud_rate = kOverlayBaud;
  uc.data_bits = UART_DATA_8_BITS;
  uc.parity = UART_PARITY_DISABLE;
  uc.stop_bits = UART_STOP_BITS_1;
  uc.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
  uc.source_clk = UART_SCLK_DEFAULT;
  if (uart_driver_install(UART_NUM_1, 256, 0, 0, nullptr, 0) != ESP_OK ||
      uart_param_config(UART_NUM_1, &uc) != ESP_OK ||
      uart_set_pin(UART_NUM_1, pins::kOverlayUartTx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE,
                   UART_PIN_NO_CHANGE) != ESP_OK) {
    Serial.println("leverless: UART do overlay não iniciou");
    return;
  }
  gOverlayOk = true;
  Serial.printf("leverless: UART do overlay no GPIO%d, %d baud\n", pins::kOverlayUartTx, kOverlayBaud);
}

// Só dá a máscara por enviada se os 6 bytes couberam na FIFO; senão manda o
// quadro inteiro de novo na próxima volta (o pedaço que saiu é descartado
// pelo leitor, que ressincroniza).
inline void overlaySend(uint32_t mask) {
  if (!gOverlayOk || mask == gOverlayLast) return;
  char f[6];
  f[0] = static_cast<char>(kOverlaySync);
  for (uint8_t i = 0; i < 4; ++i) f[1 + i] = static_cast<char>((mask >> (8 * i)) & 0xFF);
  f[5] = static_cast<char>(f[1] ^ f[2] ^ f[3] ^ f[4]);
  if (uart_tx_chars(UART_NUM_1, f, sizeof(f)) == static_cast<int>(sizeof(f))) gOverlayLast = mask;
}

// ------------------------------------------------------------ modo seguro --

ResetKind resetKindFromIdf(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON:
      return ResetKind::PowerOn;
    case ESP_RST_SW:
      return ResetKind::Software;
    case ESP_RST_PANIC:
      return ResetKind::Panic;
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
      return ResetKind::Watchdog;
    case ESP_RST_BROWNOUT:
      return ResetKind::Brownout;
    default:
      return ResetKind::Other;
  }
}

// ------------------------------------------- diagnóstico de campo ----

void readBuildInfo() {
  const esp_app_desc_t* d = esp_app_get_description();
  static const char kHex[] = "0123456789abcdef";
  for (uint8_t i = 0; i < feature::kElfShaSize; ++i) {
    gDiag.elfSha[i] = d->app_elf_sha256[i];
    const size_t at = static_cast<size_t>(i) * 2;
    gElfHex[at] = kHex[d->app_elf_sha256[i] >> 4];
    gElfHex[at + 1] = kHex[d->app_elf_sha256[i] & 0xF];
  }
  gElfHex[sizeof(gElfHex) - 1] = 0;
  strncpy(gDiag.buildId, FW_BUILD, feature::kBuildIdSize);
  gDiag.buildId[feature::kBuildIdSize] = 0;
}

// R2-P1.9: o sdkconfig do núcleo grava todo pânico na partição coredump.
// Aqui só o resumo (tarefa, PC e até 8 endereços do backtrace). Para ler:
//   xtensa-esp32s3-elf-addr2line -pfiaC -e firmware.elf <endereços>
// com o firmware.elf da release do mesmo elf_sha256 (docs/uso.md).
void readCoreDump() {
  gCoreDump = feature::CoreDump{};
  if (esp_core_dump_image_check() != ESP_OK) return;
  gCoreDump.present = true;
  static esp_core_dump_summary_t sum;  // ~300 bytes: fora da pilha
  if (esp_core_dump_get_summary(&sum) != ESP_OK) {
    Serial.println("leverless: há um relatório de travamento, mas sem resumo legível");
    return;
  }
  memcpy(gCoreDump.task, sum.exc_task, feature::kCoreDumpTaskSize);
  gCoreDump.task[feature::kCoreDumpTaskSize] = 0;
  gCoreDump.pc = sum.exc_pc;
  const uint32_t depth = sum.exc_bt_info.depth;
  gCoreDump.addrCount = static_cast<uint8_t>(depth < feature::kCoreDumpAddrs ? depth : feature::kCoreDumpAddrs);
  for (uint8_t i = 0; i < gCoreDump.addrCount; ++i) gCoreDump.addrs[i] = sum.exc_bt_info.bt[i];
  Serial.printf("leverless: TRAVAMENTO ANTERIOR: tarefa %s PC 0x%08lx backtrace:", gCoreDump.task,
                static_cast<unsigned long>(gCoreDump.pc));
  for (uint8_t i = 0; i < gCoreDump.addrCount; ++i)
    Serial.printf(" 0x%08lx", static_cast<unsigned long>(gCoreDump.addrs[i]));
  Serial.printf("%s (elf do travamento %.16s)\n", sum.exc_bt_info.corrupted ? " (corrompido)" : "",
                reinterpret_cast<const char*>(sum.app_elf_sha256));
}

// Só por pedido explícito (comando 11 do WebHID ou POST no Wi-Fi), depois de
// a página copiar o resumo. Apaga a partição coredump (~0,5 s parado).
void clearCoreDump() {
  const esp_err_t e = esp_core_dump_image_erase();
  if (e != ESP_OK) {
    Serial.printf("leverless: ERRO ao apagar o relatório de travamento: %s\n", esp_err_to_name(e));
    return;
  }
  gCoreDump = feature::CoreDump{};
  usbSetCoreDump(gCoreDump);
  Serial.println("leverless: relatório de travamento apagado");
}

// --------------------------------------------- cópia A/B (spiffs) ----
// R2-P1.8: o núcleo apaga a NVS inteira se nvs_flash_init falhar com
// NO_FREE_PAGES/NEW_VERSION_FOUND. A cópia fica nos setores 0 e 4096 da
// partição spiffs (não usada pelo firmware nem pelo gravador web).
const esp_partition_t* backupPartition() {
  static const esp_partition_t* part =
      esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
  return part;
}

// Lê só o começo de cada setor (cabeçalho + até 256 bytes de carga).
constexpr size_t kBackupReadSize = cfgbackup::kHeaderSize + 256;
uint8_t gBackupBuf[2][kBackupReadSize];

bool backupRead(cfgbackup::SlotInfo& a, cfgbackup::SlotInfo& b) {
  const esp_partition_t* part = backupPartition();
  if (part == nullptr) return false;
  for (uint8_t i = 0; i < 2; ++i) {
    if (esp_partition_read(part, cfgbackup::kSlotOffset[i], gBackupBuf[i], kBackupReadSize) != ESP_OK)
      memset(gBackupBuf[i], 0xFF, kBackupReadSize);
  }
  a = cfgbackup::decodeSlot(gBackupBuf[0], kBackupReadSize);
  b = cfgbackup::decodeSlot(gBackupBuf[1], kBackupReadSize);
  return true;
}

// Grava `blob` (bloco da NVS, sem a senha do Wi-Fi) no setor que NÃO tem a
// cópia mais nova. Só depois de um nvs_commit OK.
void backupWrite(const uint8_t* blob, size_t len) {
  cfgbackup::SlotInfo a, b;
  if (!backupRead(a, b) || !cfgbackup::needsWrite(a, b, blob, len)) return;
  const cfgbackup::WritePlan plan = cfgbackup::planWrite(a, b);
  uint8_t sector[cfgbackup::kHeaderSize + kConfigSize];
  const size_t n = cfgbackup::encodeSlot(blob, len, plan.seq, sector, sizeof(sector));
  if (n == 0) return;
  const esp_partition_t* part = backupPartition();
  const uint32_t off = cfgbackup::kSlotOffset[plan.slot];
  esp_err_t e = esp_partition_erase_range(part, off, cfgbackup::kSlotSize);
  if (e == ESP_OK) e = esp_partition_write(part, off, sector, n);
  if (e != ESP_OK) Serial.printf("leverless: ERRO na cópia A/B da configuração: %s\n", esp_err_to_name(e));
}

void backupErase() {
  const esp_partition_t* part = backupPartition();
  if (part == nullptr) return;
  for (uint8_t i = 0; i < 2; ++i) {
    const esp_err_t e = esp_partition_erase_range(part, cfgbackup::kSlotOffset[i], cfgbackup::kSlotSize);
    if (e != ESP_OK) Serial.printf("leverless: ERRO ao apagar a cópia A/B: %s\n", esp_err_to_name(e));
  }
}

// ----------------------------------------------------------------- NVS ----

// Config como vai para a flash: com a chave de trava fechada, a trava
// gravada continua sendo a de software (a chave só força na RAM).
Config configForStorage() {
  Config c = config;
  if (gLockSwitch) c.lockMenu = gSoftLock;
  return c;
}

// false = nada da configuração na NVS (nem o bloco, nem as chaves 1.x).
bool loadConfigFromNvs() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READONLY, &h) != ESP_OK) {
    Serial.println("leverless: NVS vazia (primeiro boot ou NVS apagada)");
    return false;
  }
  bool found = false;
  size_t len = 0;
  const esp_err_t e = nvs_get_blob(h, "cfg", nullptr, &len);
  if (e == ESP_OK && len > sizeof(gStored)) {
    // Muito maior que qualquer formato conhecido: é de um firmware mais novo.
    gReadOnly = true;
    found = true;
    Serial.printf("leverless: config gravada tem %u bytes (formato desconhecido): somente leitura\n",
                  static_cast<unsigned>(len));
  } else if (e == ESP_OK) {
    len = sizeof(gStored);
    if (nvs_get_blob(h, "cfg", gStored, &len) == ESP_OK) gStoredLen = len;
  }
  if (gStoredLen > 0) {
    found = true;
    const LoadResult r = loadConfig(gStored, gStoredLen, config);
    gReadOnly = configIsReadOnly(gStored, gStoredLen);
    static const char* const kStatus[] = {"ok", "recuperada", "vazia", "invalida (fabrica)",
                                          "mais nova (somente leitura)"};
    const uint8_t st = static_cast<uint8_t>(r.status);
    Serial.printf("leverless: config v%u %s", r.version, st < 5 ? kStatus[st] : "?");
    if (r.badProfiles) Serial.printf(", perfis refeitos: 0x%X", r.badProfiles);
    Serial.println();
  } else if (!gReadOnly) {
    // Firmware 1.x guardava só SOCD e D-pad: leva para o perfil 1.
    Config migrated;
    uint8_t v;
    if (nvs_get_u8(h, "socd", &v) == ESP_OK) {
      migrated.profiles[0].socd = static_cast<SocdMode>(v);
      found = true;
    }
    if (nvs_get_u8(h, "dpad", &v) == ESP_OK) {
      migrated.profiles[0].dpad = static_cast<DpadMode>(v);
      found = true;
    }
    if (isValid(migrated)) config = migrated;
  }
  nvs_close(h);
  return found;
}

// Grava só se precisa (diferente do que está lá) e se pode (nem modo seguro
// nem config de firmware mais novo). Confere os retornos da NVS. Depois de
// um commit OK, atualiza a cópia A/B.
bool saveConfig() {
  if (gSafeMode || gReadOnly) {
    Serial.println(gSafeMode ? "leverless: modo seguro, configuração NÃO gravada"
                             : "leverless: config gravada é mais nova, NÃO gravada");
    return false;
  }
  const Config stored = configForStorage();
  if (!configNeedsWrite(gStored, gStoredLen, stored)) return true;
  uint8_t blob[kConfigSize];
  encodeConfig(stored, blob);
  nvs_handle_t h;
  esp_err_t e = nvs_open(kNvsNamespace, NVS_READWRITE, &h);
  if (e == ESP_OK) {
    e = nvs_set_blob(h, "cfg", blob, sizeof(blob));
    if (e == ESP_OK) {
      // chaves do formato 1.x (não existem na maioria: NOT_FOUND é o normal)
      for (const char* k : {"socd", "dpad"}) {
        const esp_err_t ek = nvs_erase_key(h, k);
        if (ek != ESP_OK && ek != ESP_ERR_NVS_NOT_FOUND)
          Serial.printf("leverless: chave antiga %s não apagada: %s\n", k, esp_err_to_name(ek));
      }
      e = nvs_commit(h);
    }
    nvs_close(h);
  }
  if (e != ESP_OK) {
    Serial.printf("leverless: ERRO ao gravar a configuração: %s\n", esp_err_to_name(e));
    return false;
  }
  memcpy(gStored, blob, sizeof(blob));
  gStoredLen = sizeof(blob);
  backupWrite(blob, sizeof(blob));
  return true;
}

// Gravação adiada (R2-P1.7): marca e deixa o laço gravar num momento quieto.
void requestSave() { gSave.request(clockMs()); }

// Grava agora o que estiver pendente e mede quanto o laço parou.
void flushSave(const char* why) {
  const uint32_t t0 = static_cast<uint32_t>(esp_timer_get_time());
  saveConfig();
  gSave.recordStall(static_cast<uint32_t>(esp_timer_get_time()) - t0);
  gSave.done();
  if (why) Serial.printf("leverless: %s gravado (%lu us parado)\n", why,
                         static_cast<unsigned long>(static_cast<uint32_t>(esp_timer_get_time()) - t0));
}

// Padrão de fábrica: apaga o bloco (vale também com config mais nova e no
// modo seguro, onde é a saída de um laço de travamentos causado pela config),
// a cópia A/B e a senha do Wi-Fi.
void eraseStoredConfig() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) == ESP_OK) {
    const esp_err_t ek = nvs_erase_key(h, "cfg");
    if (ek != ESP_OK && ek != ESP_ERR_NVS_NOT_FOUND)
      Serial.printf("leverless: ERRO ao apagar a configuração: %s\n", esp_err_to_name(ek));
    const esp_err_t e = nvs_commit(h);
    if (e != ESP_OK) Serial.printf("leverless: ERRO ao apagar a configuração: %s\n", esp_err_to_name(e));
    nvs_close(h);
  }
  gStoredLen = 0;
  gReadOnly = false;
  gSave.done();
  backupErase();
  webErasePassword();
}

// R2-P1.8: NVS sem configuração e cópia A/B válida -> restaura e volta a
// gravar na NVS.
void restoreFromBackup() {
  cfgbackup::SlotInfo a, b;
  if (!backupRead(a, b)) return;
  Config c;
  const int idx = cfgbackup::restore(a, b, c);
  if (idx < 0) return;
  config = c;
  gConfigRestored = true;
  Serial.printf("leverless: NVS sem configuração; RESTAURADA da cópia %c (seq %lu) da partição spiffs\n",
                idx == 0 ? 'A' : 'B', static_cast<unsigned long>(idx == 0 ? a.seq : b.seq));
  saveConfig();
}

void logConfig(const char* why) {
  const Profile& p = config.profile();
  Serial.printf("leverless %s: %s modo=%u perfil=%u (%s) socd=%u dpad=%u 4dir=%u jogo=%u trava=%u%s orient=%u\n",
                FW_VERSION_STRING, why, static_cast<unsigned>(config.mode), config.active + 1u, p.name,
                static_cast<unsigned>(p.socd), static_cast<unsigned>(p.dpad), p.fourWay ? 1u : 0u,
                static_cast<unsigned>(p.targetGame), config.lockMenu ? 1u : 0u,
                gLockSwitch ? " (chave)" : "", config.orientation);
}

uint8_t featureFlags() {
  uint8_t f = 0;
  if (gReadOnly) f |= feature::kFlagReadOnly;
  if (gSafeMode) f |= feature::kFlagSafeMode;
  if (gOledOk) f |= feature::kFlagOled;
  if (usbMeasuring()) f |= feature::kFlagMeasuring;
  if (gLockSwitch) f |= feature::kFlagLockSwitch;
  if (usbPollingTest()) f |= feature::kFlagPollingTest;
  if (gConfigRestored) f |= feature::kFlagConfigRestored;
  return f;
}

void applyDebounce() {
  debouncer.setHoldoff(config.debounceUs);
  debouncer.setConfirm(config.debounceConfirm ? readRawConfirm : nullptr);
}

// Chamado quando a configuração muda com o controle ligado.
void configChanged() {
  // setMode zera a ordem das direções (Última/Primeira vence): só se mudou,
  // para um ajuste qualquer (contraste, perfil com o mesmo SOCD) não soltar
  // uma direção segurada.
  if (socd.mode() != effectiveSocd(config)) socd.setMode(effectiveSocd(config));
  if (config.active != gActiveSeen) {
    fourWay.reset();
    gActiveSeen = config.active;
  }
  applyDebounce();
  if (gOledOk) oledSetContrast(config.oledContrast);
  usbPublishConfig(config);
  usbSetFlags(featureFlags());
  ++gConfigRev;
}

[[noreturn]] void restartNow(const char* why) {
  if (gSave.pending()) flushSave("pendente");  // nada se perde no reinício
  Serial.printf("leverless: %s, reiniciando\n", why);
  Serial.flush();
  if (gWebMode) delay(300);  // dá tempo da resposta HTTP sair
  usbDisconnectForRestart();  // o host vê a saída na hora
  esp_restart();
  for (;;) {
  }
}

void factoryReset(const char* why) {
  config = Config{};
  gLockSwitch = false;  // a fábrica grava a trava desligada (a chave volta a forçar no boot)
  eraseStoredConfig();
  restartNow(why);
}

// ------------------------------------------- estado visível (R2-P2.15) ----

// Piscadas do SOCD e do perfil (e bipes, sem a trava); com OLED, a tela
// Sobre com versão, build, elf_sha256 e o estado.
void showStatus(uint32_t now, bool about) {
  ledsShowPlan(statusPlan(effectiveSocd(config), config.active), now);
  if (!about || !gOledOk) return;
  OledAbout a;
  const Profile& p = config.profile();
  (void)snprintf(a.line[0], sizeof(a.line[0]), "SOBRE  V%s", FW_VERSION_STRING);
  (void)snprintf(a.line[1], sizeof(a.line[1]), "B %.19s", FW_BUILD);
  (void)snprintf(a.line[2], sizeof(a.line[2]), "ELF %s", gElfHex);
  (void)snprintf(a.line[3], sizeof(a.line[3]), "P%u %.11s", config.active + 1u, p.name);
  (void)snprintf(a.line[4], sizeof(a.line[4]), "SOCD %s%s", socdName(effectiveSocd(config)),
                 config.lockMenu ? (gLockSwitch ? " TRAVA CH" : " TRAVA") : "");
  const char* warn = conformityShortText(conformityFlags(p));
  (void)snprintf(a.line[5], sizeof(a.line[5]), "%s",
                 gCoreDump.present ? "TRAVAMENTO GRAVADO"
                 : gStuck.mask()   ? "ENTRADA PRESA"
                 : warn[0]         ? warn
                                   : "SEM AVISOS");
  oledShowAbout(a);
}

// ------------------------------------------- chave de trava (R2-P2.11) ----

void lockSwitchApply(bool closed, uint32_t now) {
  if (closed == gLockSwitch) return;
  if (closed) {
    gSoftLock = config.lockMenu;
    gLockSwitch = true;
    config.lockMenu = true;
    if (gOledOk) oledFlash("TRAVA", "CHAVE");
    if (!gSoftLock) showStatus(now, false);  // ativou a trava
  } else {
    gLockSwitch = false;
    config.lockMenu = gSoftLock;  // volta a valer a trava por software
    if (gOledOk) oledFlash("TRAVA", gSoftLock ? "LIGADA" : "DESLIGADA");
  }
  configChanged();
  logConfig(closed ? "chave de trava fechada" : "chave de trava aberta");
}

// No boot (também no modo seguro, só na RAM): chave fechada força a trava
// desde já, antes dos combos de boot.
void lockSwitchBoot() {
  gLockSwitch = gLockRawLast = lockSwitchClosed();
  if (!gLockSwitch) return;
  gSoftLock = config.lockMenu;
  config.lockMenu = true;
  Serial.println("leverless: chave de trava fechada: trava forçada");
}

// Regras da trava conferidas a cada volta, venha a mudança de onde vier
// (atalho, menu, chave, configurador por cabo ou Wi-Fi): com a chave fechada
// a trava fica ligada; com a trava, o teste de polling desliga (R2-P2.5).
void enforceLock() {
  if (gLockSwitch && !config.lockMenu) {
    config.lockMenu = true;
    configChanged();
    Serial.println("leverless: chave de trava fechada: trava forçada de novo");
  }
  if (config.lockMenu && usbPollingTest()) {
    usbSetPollingTest(false);
    usbSetFlags(featureFlags());
    Serial.println("leverless: teste de polling desligado (trava ligada)");
  }
}

// Debounce próprio de 20 ms (o da matriz é configurável e pode ser 0).
void lockSwitchPoll(uint32_t now) {
  if (kLockMask == 0) return;
  const bool raw = lockSwitchClosed();
  if (raw != gLockRawLast) {
    gLockRawLast = raw;
    gLockRawSinceUs = now;
    return;
  }
  if (raw != gLockSwitch && now - gLockRawSinceUs >= kLockSwitchDebounceUs) lockSwitchApply(raw, now);
}

// ------------------------------------------------------- menu do OLED ----

// Pedido do menu para o próximo boot entrar no modo configuração por Wi-Fi.
constexpr const char* kWebNextKey = "web_next";

void setWebNext() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return;
  if (nvs_set_u8(h, kWebNextKey, 1) == ESP_OK && nvs_commit(h) != ESP_OK)
    Serial.println("leverless: pedido do modo Wi-Fi não gravado");
  nvs_close(h);
}

bool takeWebNext() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return false;
  uint8_t v = 0;
  const bool set = nvs_get_u8(h, kWebNextKey, &v) == ESP_OK && v;
  if (set && (nvs_erase_key(h, kWebNextKey) != ESP_OK || nvs_commit(h) != ESP_OK))
    Serial.println("leverless: pedido do modo Wi-Fi não apagado");
  nvs_close(h);
  return set;
}

// Desenha o menu quando algo muda (e a telemetria/histórico 4 vezes por segundo).
void menuDraw(uint32_t now) {
  static uint32_t lastRev = 0xFFFFFFFF, lastDrawUs = 0;
  if (menu.revision() == lastRev && !(menu.showsTelemetry() && now - lastDrawUs >= 250000)) return;
  lastRev = menu.revision();
  lastDrawUs = now;
  uint32_t presses[kButtons], bounces[kButtons];
  for (uint8_t i = 0; i < kButtons; ++i) {
    presses[i] = telemetry.presses(i);
    bounces[i] = telemetry.bounces(i);
  }
  MenuInfo info;
  info.version = FW_VERSION_STRING;
  info.loopsPerSecond = telemetry.loopsPerSecond();
  info.maxGapUs = telemetry.maxGapUs();
  info.loopP99Us = telemetry.loopHistogram().percentile(99);
  info.presses = presses;
  info.bounces = bounces;
  info.gpio = gGpioByBit;
  info.history = &history;
  info.build = FW_BUILD;
  info.elf = gElfHex;
  info.shortTest = &gShortTest;
  info.shortTestPending = gMenuShortTest;
  MenuView v;
  menu.render(config, info, v);
  oledShowMenu(v);
}

void resetStats() {
  telemetry.reset();
  usbLatencyReset();
}

// Aplica o que o menu pediu.
void menuCommand(MenuCommand cmd, uint32_t now) {
  switch (cmd) {
    case MenuCommand::None:
      return;
    case MenuCommand::ResetTelemetry:
      resetStats();
      return;
    case MenuCommand::ClearHistory:
      history.clear();
      return;
    case MenuCommand::ShortTest:
      gMenuShortTest = true;  // roda quando todos os botões estiverem soltos
      return;
    case MenuCommand::Factory:
      factoryReset("padrão de fábrica (menu)");
      return;
    case MenuCommand::WebMode:
      if (config != gBeforeMenu) flushSave("menu");
      setWebNext();
      restartNow("modo configuração (menu)");
      return;
    case MenuCommand::Closed:
      oledHideMenu();
      if (config == gBeforeMenu) return;
      flushSave("menu");  // ao sair do menu grava na hora (ninguém está jogando)
      configChanged();
      logConfig("menu salvo");
      showStatus(now, false);
      // O modo USB novo (subtipo, XInput completo) só vale depois de enumerar de novo.
      if (config.mode != gBeforeMenu.mode || config.xinputSubtype != gBeforeMenu.xinputSubtype ||
          config.xinputFull != gBeforeMenu.xinputFull)
        restartNow("modo USB trocado no menu");
      return;
  }
}

// Aviso ampliado no OLED ao aplicar um atalho.
void flashAction(Action a) {
  char v[8];
  switch (a) {
    case Action::None:
    case Action::ShowStatus:
      return;
    case Action::SocdNeutral:
    case Action::SocdUp:
    case Action::SocdLast:
    case Action::SocdFirst:
      oledFlash("SOCD", socdName(effectiveSocd(config)));
      return;
    case Action::Profile1:
    case Action::Profile2:
    case Action::Profile3:
    case Action::Profile4:
      (void)snprintf(v, sizeof(v), "P%u", config.active + 1u);
      oledFlash("PERFIL", v);
      return;
    case Action::CycleDpad:
      oledFlash("DIRECOES", dpadName(config.profile().dpad));
      return;
    case Action::ToggleLock:
      oledFlash("TRAVA", "LIGADA");
      return;
    case Action::Unlock:
      oledFlash("TRAVA", "DESLIGADA");
      return;
  }
}

// ---------------------------------------------- confirmação física (S2) ----

const char* confirmName(feature::Command c) {
  return c == feature::Command::Bootloader ? "GRAVADOR USB" : "PADRAO DE FABRICA";
}

void startConfirm(feature::Command cmd, bool fromWeb, uint32_t physical, uint32_t now) {
  gConfirmCmd = cmd;
  gConfirmFromWeb = fromWeb;
  gConfirmStartUs = now;
  gConfirm.start(physical, now);
  if (!fromWeb) usbSetStatus(feature::Status::WaitingConfirm);
  Serial.printf("leverless: %s pedido pelo %s: segure Start 2 s no controle\n", confirmName(cmd),
                fromWeb ? "Wi-Fi" : "navegador (WebHID)");
}

// Andamento da confirmação. Durante a espera nada vai para o jogo.
void confirmLoop(uint32_t physical, uint32_t now) {
  if (!gConfirm.active()) return;
  const HoldConfirm::Result r = gConfirm.update(physical, now);
  if (r == HoldConfirm::Result::Waiting) {
    const uint32_t elapsed = now - gConfirmStartUs;
    const uint32_t windowLeft = elapsed < kConfirmWindowUs ? kConfirmWindowUs - elapsed : 0;
    oledConfirm(confirmName(gConfirmCmd), gConfirm.remainingHoldUs(now) / 1000, windowLeft / 1000);
    return;
  }
  oledConfirm(nullptr, 0, 0);
  if (r == HoldConfirm::Result::Expired) {
    if (!gConfirmFromWeb) usbSetStatus(feature::Status::ConfirmExpired);
    Serial.println("leverless: confirmação expirou, nada feito");
    return;
  }
  if (r != HoldConfirm::Result::Confirmed) return;
  if (!gConfirmFromWeb) usbSetStatus(feature::Status::Done);
  if (gConfirmCmd == feature::Command::Bootloader) {
    if (gSave.pending()) flushSave("pendente");
    Serial.println("leverless: entrando no gravador USB (bootloader da ROM)");
    Serial.flush();
    usbEnterBootloader();
  }
  factoryReset(gConfirmFromWeb ? "padrão de fábrica (Wi-Fi)" : "padrão de fábrica (navegador)");
}

// ------------------------------------------- diagnóstico (relatório 10) ----

void fillDiag() {
  gDiag.flags = 0;
  if (gCoreDump.present) gDiag.flags |= feature::kDiagCoreDump;
  if (gConfigRestored) gDiag.flags |= feature::kDiagConfigRestored;
  if (gLockSwitch) gDiag.flags |= feature::kDiagLockSwitch;
  if (config.wifiDisabled) gDiag.flags |= feature::kDiagWifiDisabled;
  gDiag.stuckMask = gStuck.mask();
  gDiag.stuckReason = gStuck.reason();
  gDiag.shortTest = gShortTest;
  gDiag.saveStallUs = gSave.maxStallUs();
  gDiag.gpioDivergences = gGpioDivergences;
}

void doShortTest(const char* from) {
  if (config.lockMenu) {
    gShortTest = ShortTestResult{};
    gShortTest.state = ShortTestState::Refused;
    return;
  }
  gShortTest = runShortTest();
  Serial.printf("leverless: autoteste de curtos (%s): estado %u, %u par(es), curtos 0x%05lX, não testados 0x%05lX\n",
                from, static_cast<unsigned>(gShortTest.state), gShortTest.pairs,
                static_cast<unsigned long>(gShortTest.shorted), static_cast<unsigned long>(gShortTest.untested));
}

// Apagar o core dump pedido (comando 11 ou POST no Wi-Fi): recusado com a
// trava; executado só num momento quieto.
void clearCrashLoop(uint32_t physical) {
  if (!gClearCrashPending) return;
  if (config.lockMenu) {
    gClearCrashPending = false;
    if (gClearCrashFromUsb) usbSetStatus(feature::Status::Locked);
    Serial.println("leverless: apagar o relatório de travamento recusado (trava ligada)");
    return;
  }
  if (physical != 0 || gConfirm.active() || menu.isOpen()) return;
  gClearCrashPending = false;
  clearCoreDump();
  if (gClearCrashFromUsb) usbSetStatus(feature::Status::Done);
}

// --------------------------------------------------------- WebHID ----

void applyFromPc(const Config& next, const char* why) {
  config = next;
  enforceLock();     // chave fechada: a trava continua ligada
  requestSave();     // grava num momento quieto (R2-P1.7)
  configChanged();
  logConfig(why);
}

void webHidCommands(uint32_t physical, uint32_t now) {
  Config fromWeb;
  const feature::Command cmd = usbTakeCommand(fromWeb);
  switch (cmd) {
    case feature::Command::None:
      return;
    case feature::Command::Apply:
      applyFromPc(fromWeb, "configuração web aplicada");
      usbSetStatus(feature::Status::Done);
      return;
    case feature::Command::SaveReboot:
      applyFromPc(fromWeb, "configuração web salva");
      flushSave("configuração web");
      usbSetStatus(feature::Status::Done);
      delay(kReplyBeforeRestartMs);  // a tarefa usbd segue respondendo a página
      restartNow("pedido do navegador");  // modo USB novo só vale depois de enumerar de novo
    case feature::Command::Factory:
    case feature::Command::Bootloader:
      startConfirm(cmd, false, physical, now);
      return;
    case feature::Command::MeasureOn:
    case feature::Command::MeasureOff:
      usbSetMeasuring(cmd == feature::Command::MeasureOn);
      usbSetFlags(featureFlags());
      usbSetStatus(feature::Status::Done);
      return;
    case feature::Command::ResetStats:
      resetStats();
      usbSetStatus(feature::Status::Done);
      return;
    case feature::Command::PollingTestOn:
    case feature::Command::PollingTestOff:
      usbSetPollingTest(cmd == feature::Command::PollingTestOn);
      usbSetFlags(featureFlags());
      usbSetStatus(feature::Status::Done);
      Serial.printf("leverless: teste de polling %s\n", usbPollingTest() ? "ligado" : "desligado");
      return;
    case feature::Command::ShortTest:
      doShortTest("WebHID");
      fillDiag();
      usbSetDiag(gDiag);
      usbSetStatus(gShortTest.state == ShortTestState::Refused ? feature::Status::Locked
                                                               : feature::Status::Done);
      return;
    case feature::Command::ClearCrash:
      // Fica "aceito" até apagar (clearCrashLoop): sem botão apertado.
      gClearCrashPending = true;
      gClearCrashFromUsb = true;
      return;
  }
}

void updateStacks() {
  gStackLoop = static_cast<uint16_t>(uxTaskGetStackHighWaterMark(nullptr));
  gStackUsb = usbTaskStackFree();
  gStackOled = oledStackFree();
}

void publishStats() {
  feature::Stats s;
  UsbTimingInfo ti;
  usbTiming(ti);
  const bool measuring = usbMeasuring();
  if (measuring) {
    s.flags |= feature::kStatMeasuring | feature::kStatLatencyValid;
    if (ti.pollsPerSecond > 0) s.flags |= feature::kStatPollingValid;
  }
  if (gSafeMode) s.flags |= feature::kStatSafeMode;
  if (usbPollingTest()) s.flags |= feature::kStatPollingTest;
  if (gConfigRestored) s.flags |= feature::kStatConfigRestored;
  if (gCoreDump.present) s.flags |= feature::kStatCoreDump;
  if (gStuck.mask()) s.flags |= feature::kStatStuckInput;
  s.loopsPerSecond = telemetry.loopsPerSecond();
  s.loop = telemetry.loopHistogram().summary();
  s.press = ti.press;
  s.release = ti.release;
  s.minFreeHeap = esp_get_minimum_free_heap_size();
  s.stackFree[0] = gStackLoop;
  s.stackFree[1] = gStackUsb;
  s.stackFree[2] = gStackOled;
  s.stackFree[3] = 0;  // sem Wi-Fi jogando
  s.uptimeS = static_cast<uint32_t>(esp_timer_get_time() / 1000000);
  s.rejected = debouncer.rejected();
  if (measuring) {
    s.pollsPerSecond = ti.pollsPerSecond;
    s.pollIntervalP99Us = ti.pollInterval.p99;
    s.isrToTaskP50Us = ti.isrToTask.p50;
    s.isrToTaskP99Us = ti.isrToTask.p99;
  }
  usbSetStats(s);
  fillDiag();
  usbSetDiag(gDiag);
}

// ------------------------------------------------------------- OLED ----

// Texto da entrada presa para o OLED: "PRESO UP IO4" (o primeiro botão).
void stuckText(char* out, size_t cap) {
  out[0] = 0;
  const uint32_t m = gStuck.mask();
  if (m == 0) return;
  const uint8_t bit = static_cast<uint8_t>(__builtin_ctz(m));
  (void)snprintf(out, cap, "PRESO %s IO%d", buttonName(bit), bit < kButtons ? gGpioByBit[bit] : -1);
}

void oledGame(uint32_t physical, uint32_t oriented, bool noUsb, uint8_t xinputPlayer) {
  static uint32_t lastPhys = 0xFFFFFFFF, lastOri = 0, lastCfgRev = 0, lastHistRev = 0, lastStuck = 0;
  static bool lastNoUsb = false;
  static uint8_t lastPlayer = 0;
  // Avisos de conformidade só quando a configuração muda (R2-P3.2).
  static uint32_t confRev = 0xFFFFFFFF;
  static const char* warning = "";
  const uint32_t histRev = config.oledLayout == OledLayout::History ? history.revision() : 0;
  const uint32_t stuck = gStuck.mask();
  if (physical == lastPhys && oriented == lastOri && gConfigRev == lastCfgRev && histRev == lastHistRev &&
      noUsb == lastNoUsb && stuck == lastStuck && xinputPlayer == lastPlayer)
    return;
  lastPhys = physical;
  lastOri = oriented;
  lastCfgRev = gConfigRev;
  lastHistRev = histRev;
  lastNoUsb = noUsb;
  lastStuck = stuck;
  lastPlayer = xinputPlayer;
  if (confRev != gConfigRev) {
    confRev = gConfigRev;
    warning = conformityShortText(conformityFlags(config.profile()));
  }
  static OledGame g;  // grande (cópia do histórico): fora da pilha do laço
  const Profile& p = config.profile();
  g.mode = config.mode;
  g.active = config.active;
  g.lock = config.lockMenu;
  g.socd = effectiveSocd(config);
  g.dpad = p.dpad;
  g.fourWay = p.fourWay;
  g.bypass = bypassActive(config);
  g.layout = config.oledLayout;
  g.warning = warning;
  g.physical = physical;
  g.oriented = oriented;
  g.noUsb = noUsb;
  g.wifiDisabled = config.wifiDisabled;
  g.xinputPlayer = xinputPlayer;
  g.targetGame = p.targetGame;
  memcpy(g.profileName, p.name, sizeof(g.profileName));
  stuckText(g.stuck, sizeof(g.stuck));
  if (g.layout == OledLayout::History) g.history = history;
  oledUpdate(g);
}

// --------------------------------------------- modo configuração Wi-Fi ----
// Sem USB de controle: lê os botões, aplica remapeamento, trava e SOCD só
// para mostrar na página, e atende o que a página pedir.

void webModeLoop(uint32_t now, uint32_t nowMsec, uint32_t raw, uint32_t physical, uint32_t oriented) {
  telemetry.update(raw, physical, now);
  gStuck.update(physical, nowMsec);
  confirmLoop(physical, now);
  const Profile& p = config.profile();
  uint32_t logical = applyLock(applyRemap(oriented, p), config);
  logical = gToggle.apply(logical, gConfirm.active() ? 0 : effectiveToggleMask(config));
  if (p.fourWay) logical = fourWay.apply(logical);
  const uint32_t output = socd.apply(logical);

  if (now - gLastPublishUs >= 20000) {  // 50 vezes por segundo basta
    gLastPublishUs = now;
    WebStatus s;
    s.mode = static_cast<uint8_t>(config.mode);
    s.active = config.active;
    s.lock = config.lockMenu;
    s.socd = static_cast<uint8_t>(p.socd);
    s.bypass = bypassActive(config);
    s.conformity = conformityFlags(p);
    s.safeMode = gSafeMode;
    s.readOnly = gReadOnly;
    s.measuring = false;
    s.resetReason = resetKindName(gResetKind);
    s.physical = physical;
    s.logical = logical;
    s.output = output;
    s.loopsPerSecond = telemetry.loopsPerSecond();
    s.maxGapUs = telemetry.maxGapUs();
    s.loop = telemetry.loopHistogram().summary();
    s.minFreeHeap = esp_get_minimum_free_heap_size();
    s.stackFree[0] = gStackLoop;
    s.stackFree[2] = gStackOled;  // [1] USB: desligado; [3] Wi-Fi: o servidor preenche
    s.rejected = debouncer.rejected();
    for (uint8_t i = 0; i < kButtons; ++i) {
      s.presses[i] = telemetry.presses(i);
      s.bounces[i] = telemetry.bounces(i);
    }
    // protocolo 4 / formato v4 (ponteiros para dados estáticos: o servidor
    // formata numa cópia, mas o texto apontado continua aqui)
    s.profileName = p.name;
    s.targetGame = static_cast<uint8_t>(p.targetGame);
    s.lockSwitch = gLockSwitch;
    s.pollingTest = false;
    s.configRestored = gConfigRestored;
    s.saveStallUs = gSave.maxStallUs();
    s.gpioDivergences = gGpioDivergences;
    s.stuckMask = gStuck.mask();
    s.stuckReason = gStuck.reason();
    s.shortTest = gShortTest;
    s.coreDump = gCoreDump.present;
    s.coreDumpTask = gCoreDump.present ? gCoreDump.task : nullptr;
    s.coreDumpPc = gCoreDump.pc;
    s.coreDumpAddrCount = gCoreDump.addrCount;
    s.coreDumpAddrs = gCoreDump.addrs;
    s.elfSha = gElfHex;
    s.buildId = FW_BUILD;
    webPublish(config, s);
  }

  Config fromWeb;
  if (webTakeConfig(fromWeb) && configChangeAllowed(config, fromWeb)) {
    config = fromWeb;
    enforceLock();  // chave fechada: a trava continua ligada
    flushSave("configuração (Wi-Fi)");  // ninguém joga no modo Wi-Fi
    configChanged();
    logConfig("configuração (Wi-Fi) salva");
  }
  switch (webTakeCommand()) {
    case WebCommand::ResetCounters:
      telemetry.reset();
      break;
    case WebCommand::Factory:
      if (!config.lockMenu && !gConfirm.active())
        startConfirm(feature::Command::Factory, true, physical, now);
      break;
    case WebCommand::ShortTest:
      doShortTest("Wi-Fi");
      break;
    case WebCommand::ClearCrash:
      gClearCrashPending = true;  // clearCrashLoop: recusa com a trava
      gClearCrashFromUsb = false;
      break;
    case WebCommand::Restart:
      restartNow("saindo do modo configuração");
    case WebCommand::None:
      break;
  }
  clearCrashLoop(physical);
  if (webIdleExpired(now) && !gConfirm.active()) restartNow("modo configuração sem uso");

  if (gIdleTicker.due(nowMsec, physical == 0 && !gConfirm.active())) {
    gGpioDivergences += reapplyGpio();
    updateStacks();
  }

  LedState led;
  led.mode = config.mode;
  led.webMode = true;
  led.confirming = gConfirm.active();
  ledsUpdate(led, now);
  static OledGame g;
  g.physical = physical;
  oledUpdate(g);  // a tela do Wi-Fi só usa os botões físicos
}

void setupWatchdog() {
  // Task watchdog de 2 s no laço (loopTask, que é também a varredura). O
  // núcleo o alimenta a cada volta de loop(). Só o núcleo 0 tem a tarefa
  // ociosa vigiada: o núcleo 1 roda o laço sem pausa.
  esp_task_wdt_config_t wdt = {};
  wdt.timeout_ms = kWdtTimeoutMs;
  wdt.idle_core_mask = 1u << 0;
  wdt.trigger_panic = true;
  const esp_err_t e = esp_task_wdt_reconfigure(&wdt);
  if (e != ESP_OK) Serial.printf("leverless: watchdog não reconfigurado: %s\n", esp_err_to_name(e));
  enableLoopWDT();
}

void startWebMode() {
  char password[kWifiPasswordMax + 1];
  const bool stored = webLoadPassword(password, sizeof(password));
  if (!stored && gOledOk) {
    // Primeira entrada com tela: senha aleatória, gravada e mostrada no OLED.
    // A fonte de entropia do hardware precisa estar ligada (o rádio ainda não).
    bootloader_random_enable();
    makeWifiPassword(password, esp_random);
    bootloader_random_disable();
    const bool saved = webSavePassword(password);
    Serial.println(saved ? "leverless: senha aleatória do Wi-Fi gerada (veja no display)"
                         : "leverless: ERRO ao gravar a senha do Wi-Fi gerada (vale só agora)");
  }
  gWebMode = webBegin(config, password);
  if (gWebMode) {
    Serial.printf("leverless: modo configuração, rede %s, página http://192.168.4.1%s\n", webSsid(),
                  isDefaultWifiPassword(password) ? " (senha padrão: troque na página)" : "");
    oledSetWebInfo(webSsid(), gOledOk ? password : nullptr);
  } else {
    Serial.println("leverless: Wi-Fi não iniciou; seguindo no modo normal");
  }
  memset(password, 0, sizeof(password));
}

// Combos de boot que gravam ou apagam (R2-P2.16 e R2-P2.20): só valem se os
// botões forem soltos em até 5 s; com a trava, só os de modo USB, e só se
// segurados 1,5 s (o LED pisca a cor do modo novo enquanto conta). Devolve
// os botões que fazem parte de um combo aceito (não contam como presos).
uint32_t bootCombos(uint32_t held) {
  const uint32_t oriented = applyOrientation(held, config.orientation);
  const bool locked = config.lockMenu;
  const bool factory = held == (btn::S1 | btn::S2 | btn::A1) && !locked;
  Config next = config;
  if (!applyBootCombo(oriented, next) && !factory) {
    logConfig("boot");
    return 0;
  }
  Serial.printf("leverless: combo de boot: solte os botões em até 5 s%s\n",
                locked ? " (trava ligada: segure 1,5 s antes de soltar)" : "");
  BootComboGate gate;
  uint32_t now = static_cast<uint32_t>(esp_timer_get_time());
  gate.begin(oriented, locked, now);
  LedState led;
  led.mode = config.mode;
  led.bootComboWhite = factory || next.mode == config.mode;
  led.bootComboMode = next.mode;
  while (gate.update(applyOrientation(readRaw(), config.orientation), now) == BootGateResult::Waiting) {
    // Pisca enquanto conta; com a trava, fixo quando já pode soltar.
    led.bootCombo = !(locked && gate.holdReached(now));
    led.layer = !led.bootCombo;  // "fixo" (branco ou a cor do modo novo, abaixo)
    if (led.layer && !led.bootComboWhite) {
      led.layer = false;
      led.mode = next.mode;
    }
    ledsUpdate(led, now);
    vTaskDelay(pdMS_TO_TICKS(5));
    now = static_cast<uint32_t>(esp_timer_get_time());
  }
  if (gate.result() != BootGateResult::Apply) {
    Serial.println("leverless: combo de boot IGNORADO (não soltou em 5 s, soltou cedo com a trava ou"
                   " apertou outro botão)");
    logConfig("boot");
    return 0;
  }
  if (factory) eraseStoredConfig();  // apaga também a senha e a cópia A/B
  config = next;
  saveConfig();  // no boot ninguém está jogando: grava já
  logConfig(factory ? "padrão de fábrica (combo de boot)" : "combo de boot salvo");
  return held;
}

}  // namespace

void setup() {
  Serial.begin(115200);  // log pela porta "UART"

  gResetKind = resetKindFromIdf(esp_reset_reason());
  gSafeMode = safeModeDecide(gResetKind, gSafeCounter);
  readBuildInfo();
  Serial.printf("leverless %s build %s elf %s (core Arduino-ESP32 %s, ESP-IDF %s), reset: %s\n",
                FW_VERSION_STRING, FW_BUILD, gElfHex, ESP_ARDUINO_VERSION_STR, esp_get_idf_version(),
                resetKindName(gResetKind));

  initGpio();
  ledsBegin();
  esp_rom_delay_us(5000);  // pull-ups estabilizarem antes de ler os combos de boot
  readCoreDump();

  uint32_t comboMask = 0;
  const uint32_t held = readRaw();
  if (gSafeMode) {
    // 3 travamentos seguidos: sobe com o padrão, só na RAM, em HID, sem
    // OLED nem Wi-Fi. Sai desligando e ligando o cabo.
    config = Config{};
    Serial.println("leverless: MODO SEGURO (3 travamentos seguidos): padrão na RAM, nada é gravado;"
                   " desconecte e reconecte o cabo para sair");
    lockSwitchBoot();  // a chave vale também aqui (só na RAM)
  } else {
    if (!loadConfigFromNvs() && !gReadOnly) restoreFromBackup();
    lockSwitchBoot();  // chave fechada no boot: força a trava desde já
    const bool webNext = takeWebNext();  // consome o pedido do menu sempre
    gWebMode = isWebConfigCombo(held, config) ||
               (webNext && !config.lockMenu && !config.wifiDisabled);
    if (gWebMode) {
      comboMask = held;
      logConfig("boot");
    } else {
      comboMask = bootCombos(held);
    }
    if (config.wifiDisabled && (held == btn::S2 || webNext))
      Serial.println("leverless: Wi-Fi desativado (sem rádio): modo configuração ignorado");
    // Cópia A/B em dia (ex.: primeira vez com este firmware).
    if (!gReadOnly && gStoredLen > 0) backupWrite(gStored, gStoredLen);
  }
  if (gReadOnly) Serial.println("leverless: config de firmware mais novo: nada será gravado");
  gStuck.begin(held, comboMask, clockMs());
  gActiveSeen = config.active;
  applyDebounce();
  socd.setMode(effectiveSocd(config));
  usbPublishConfig(config);
  usbSetCoreDump(gCoreDump);
  fillDiag();
  usbSetDiag(gDiag);

  if (!gSafeMode) {
    gOledOk = oledBegin(config.oledContrast);
    if (gOledOk) Serial.println("leverless: display OLED encontrado");
  }
  usbSetFlags(featureFlags());
  latencyBegin();
  overlayBegin();
  if (bypassActive(config))
    Serial.println("leverless: AVISO: SOCD Bypass ativo (direções opostas passam juntas;"
                   " proibido na EVO)");

  if (gWebMode) startWebMode();
  if (!gWebMode) {
    usbBegin(config);
    // Estado ao ligar (R2-P2.15): N piscadas do SOCD (Bypass = 3 magenta) e M
    // brancas do perfil.
    showStatus(static_cast<uint32_t>(esp_timer_get_time()), false);
  }
#if defined(USB_INIT_NUCLEO_0) || defined(LV_DIAG_INTR)
  // Em que CPU ficou cada interrupção (a da USB inclusive): R2-P2.1.
  Serial.flush();
  if (esp_intr_dump(stdout) != ESP_OK) Serial.println("leverless: esp_intr_dump falhou");
#endif
  updateStacks();
  setupWatchdog();
}

void loop() {
  const int64_t now64 = esp_timer_get_time();
  const uint32_t now = static_cast<uint32_t>(now64);  // µs: só diferenças (dá a volta)
  const uint32_t nowMs = static_cast<uint32_t>(now64 / 1000);  // do relógio de 64 bits
  const uint32_t raw = readRaw();
  const uint32_t physical = debouncer.update(raw, now);
  // Direções na orientação certa (alavanca montada de lado ou espelhada).
  // LEDs, a tela Leverless e a telemetria continuam com os botões físicos.
  const uint32_t oriented = applyOrientation(physical, config.orientation);

  if (!gSafeMode && !gStable && now64 >= static_cast<int64_t>(kSafeModeStableUs)) {
    safeModeMarkStable(gSafeCounter);  // pânicos espaçados não se somam
    gStable = true;
  }
  lockSwitchPoll(now);  // também no modo seguro (só RAM)

  if (gWebMode) {
    webModeLoop(now, nowMs, raw, physical, oriented);
    return;
  }

  // Telemetria (apertos, repiques, leituras por segundo, histograma do
  // intervalo do laço): só contadores, poucas instruções por volta.
  telemetry.update(raw, physical, now);
  gStuck.update(physical, nowMs);

  // Confirmação física pedida pelo navegador: enquanto espera, nada vai
  // para o jogo, para o menu ou para os atalhos.
  const bool wasConfirming = gConfirm.active();
  confirmLoop(physical, now);
  if (wasConfirming && !gConfirm.active()) gAfterConfirm = oriented;
  gAfterConfirm &= oriented;  // botão solto volta a valer
  const uint32_t input = gConfirm.active() ? 0 : oriented & ~gAfterConfirm;

  // Menu do OLED (só com display): aberto, nada segue para o jogo.
  uint32_t afterMenu = input;
  if (gOledOk) {
    const bool menuWasOpen = menu.isOpen();
    MenuCommand menuCmd;
    if (gLockSwitch && menu.isOpen()) {
      menu.forceClose(input, menuCmd);  // a chave de trava fechou: sai do menu
      afterMenu = 0;
    } else {
      afterMenu = menu.process(input, now, config, menuCmd);
    }
    if (!menuWasOpen && menu.isOpen()) gBeforeMenu = config;
    if (menu.isOpen()) oledSetContrast(config.oledContrast);  // contraste ao vivo
    menuCommand(menuCmd, now);
    enforceLock();
    if (gMenuShortTest && (physical == 0 || !menu.isOpen())) {
      gMenuShortTest = false;
      if (menu.isOpen()) doShortTest("menu");
    }
  }

  Action action;
  const uint32_t passed = hotkeys.process(afterMenu, now, config, action);
  if (action == Action::ShowStatus) {
    showStatus(now, true);  // consulta: vale com a trava
  } else if (action == Action::Unlock && gLockSwitch) {
    oledFlash("TRAVA", "CHAVE");  // a chave fechada não deixa destravar
    Serial.println("leverless: destravar ignorado: chave de trava fechada");
  } else if (action != Action::None && applyAction(action, config)) {
    hotkeys.markChanged();
    configChanged();
    flashAction(action);
    if (action == Action::ToggleLock) showStatus(now, false);  // ativou a trava
    enforceLock();
  }
  // A camada de atalhos fechou depois de mudar algo: pisca o estado novo e
  // grava num momento quieto (R2-P1.7).
  if (hotkeys.takeSaveRequest()) {
    requestSave();
    showStatus(now, false);
    logConfig("atalho");
  }

  // Configuração e comandos vindos da página web (WebHID).
  webHidCommands(physical, now);
  enforceLock();
  clearCrashLoop(physical);

  const Profile& p = config.profile();
  uint32_t logical = applyLock(applyRemap(passed, p), config);
  // Acessibilidade (R2-P3.30). Com o menu aberto ou a confirmação física em
  // andamento nada do "alternar" vai para o jogo: máscara 0 solta o que
  // estava preso.
  const bool gameBlocked = menu.isOpen() || gConfirm.active();
  logical = gToggle.apply(logical, gameBlocked ? 0 : effectiveToggleMask(config));
  if (hotkeys.captureHeld()) logical |= btn::CAPTURE;  // só no modo Switch
  if (p.fourWay) logical = fourWay.apply(logical);
  const uint32_t output = socd.apply(logical);
  const bool sent = usbSend(output, config, now);
  if (sent) latencyToggle();
  overlaySend(output);

  // Relatório 9 (treino): só muda quando a saída muda.
  if (config.mode == InputMode::Hid) {
    static uint16_t lastLogRev = 0;
    gInputLog.update(output, now);
    if (gInputLog.revision() != lastLogRev) {
      lastLogRev = gInputLog.revision();
      feature::History h;
      gInputLog.fill(h);
      usbSetHistory(h);
    }
  }

  static uint32_t lastStatsUs = 0;
  if (config.mode == InputMode::Hid && now - lastStatsUs >= kStatsEveryUs) {
    lastStatsUs = now;
    publishStats();
  }

  // Gravação adiada (R2-P1.7): sem botão apertado, 1,5 s quieto, sem
  // confirmação; na hora com a USB suspensa.
  if (gSave.due(nowMs, physical, gConfirm.active(), usbSuspended())) flushSave("configuração");

  // Uma vez por segundo, sem botão apertado: reaplica os GPIOs (R2-P2.20) e
  // lê as marcas d'água das pilhas (fora do caminho quente, R2-P3.2).
  if (gIdleTicker.due(nowMs, physical == 0 && !menu.isOpen() && !gConfirm.active())) {
    const uint32_t d = reapplyGpio();
    if (d) {
      gGpioDivergences += d;
      Serial.printf("leverless: %lu GPIO(s) de botão reaplicado(s) (total %lu)\n",
                    static_cast<unsigned long>(d), static_cast<unsigned long>(gGpioDivergences));
    }
    updateStacks();
  }

  // Jogador do XInput (R2-P3.7): pisca N vezes quando o host manda.
  static uint32_t lastPlayerRev = 0;
  uint32_t playerRev = 0;
  const uint8_t player = usbXInputPlayer(playerRev);
  if (playerRev != lastPlayerRev) {
    lastPlayerRev = playerRev;
    if (player) ledsShowPlan(countPlan(player), now);
  }

  const bool mounted = usbMounted();
  static uint32_t unmountedSinceUs = 0;
  if (mounted) unmountedSinceUs = now;

  LedState led;
  led.mode = config.mode;
  led.lock = config.lockMenu;
  led.layer = hotkeys.layerActive() || menu.isOpen();
  led.safeMode = gSafeMode;
  led.mounted = mounted;
  led.confirming = gConfirm.active();
  ledsUpdate(led, now);

  if (gOledOk) {
    history.update(output, now);
    saver.update(physical, usbSuspended(), config.oledSleepMin, now);
    oledSetSleep(saver.asleep(), saver.shift());
    if (menu.isOpen()) {
      menuDraw(now);
    } else {
      oledGame(physical, oriented, !mounted && now - unmountedSinceUs >= kNoUsbWarnUs, player);
    }
  }
}
