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
void setup();
void loop();
uint8_t const* tud_hid_descriptor_report_cb(uint8_t instance);
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type,
                               uint8_t* buffer, uint16_t reqlen);
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type,
                           uint8_t const* buffer, uint16_t bufsize);
void tud_hid_report_complete_cb(uint8_t instance, uint8_t const* report, uint16_t len);
extern "C" usbd_class_driver_t const* usbd_app_driver_get_cb(uint8_t* driver_count);

// Leverless arcade controller — ESP32-S3, USB com fio.
//
// Fluxo por varredura:
//   GPIO cru -> debounce -> orientação das direções -> menu do OLED (S1+S2
//   por 2 s, só com display) -> atalhos (S1+S2) -> remapeamento -> trava
//   (modo torneio) -> Capture (Switch) -> 4 direções -> limpeza SOCD ->
//   relatório USB (HID, XInput, Switch ou Teclado)
// A lógica fica em lib/core (testada no PC com `pio test -e native`); aqui só
// fica o que depende do hardware.
//
// Só APIs nativas do ESP-IDF e da TinyUSB que já vêm no núcleo Arduino:
//   - USB:   TinyUSB direto (usb_saida.cpp; XInput com driver de classe próprio)
//   - NVS:   nvs_open / nvs_get_blob / nvs_set_blob
//   - GPIO:  gpio_config + leitura única de GPIO_IN_REG
//   - LED:   RMT do núcleo (rgbLedWrite), só o LED RGB da DevKit
//   - OLED:  Wire do núcleo, numa tarefa separada
//   - tempo: esp_timer_get_time
//   - Wi-Fi: esp_wifi + esp_http_server, só no modo configuração (web_mode.cpp)
//   - robustez: task watchdog (2 s) no laço, modo seguro (RTC_NOINIT_ATTR +
//     esp_reset_reason, decisão em lib/core/src/safe_mode.h)
// Log pela classe Serial (porta "UART", 115200).
//
// Sem turbo nem macros de propósito: são proibidos pela EVO, Capcom Pro Tour,
// Tekken World Tour e Combo Breaker. Um botão físico aciona no máximo um
// botão do jogo.

#include <Arduino.h>

#include "bootloader_random.h"
#include "buttons.h"
#include "config.h"
#include "conformity.h"
#include "debounce.h"
#include "driver/gpio.h"
#include "esp_arduino_version.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "feature.h"
#include "fourway.h"
#include "hold_confirm.h"
#include "hotkeys.h"
#include "input_history.h"
#include "leds.h"
#include "menu.h"
#include "nvs.h"
#include "oled.h"
#include "pins.h"
#include "safe_mode.h"
#include "screen_saver.h"
#include "soc/gpio_reg.h"
#include "socd.h"
#include "telemetry.h"
#include "usb_saida.h"
#include "version.h"
#include "web_mode.h"

// Contador do modo seguro: sobrevive a reset (pânico, watchdog, esp_restart)
// mas não a falta de energia. safeModeDecide confere o número mágico.
RTC_NOINIT_ATTR SafeModeCounter gSafeCounter;

namespace {

constexpr const char* kNvsNamespace = "leverless";
constexpr uint32_t kWdtTimeoutMs = 2000;
constexpr uint32_t kStatsEveryUs = 62500;     // relatório 8 a ~16 Hz
constexpr uint32_t kStacksEveryUs = 1000000;  // marcas d'água das pilhas
constexpr uint32_t kNoUsbWarnUs = 3000000;    // "SEM USB" no OLED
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
InputHistory history;
ScreenSaver saver;
uint32_t gLastPublishUs = 0;

bool gOledOk = false;    // display encontrado: só então o menu existe
bool gSafeMode = false;  // 3 travamentos seguidos: Config{} na RAM, nada gravado
bool gReadOnly = false;  // config gravada por firmware mais novo: não grava
bool gStable = false;    // já rodou kSafeModeStableUs (contador zerado)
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

// Telemetria pesada (pilhas), recalculada a cada segundo.
uint16_t gStackLoop = 0, gStackUsb = 0, gStackOled = 0;

// ---------------------------------------------------------------- GPIO ----

constexpr uint32_t buildGpioMask() {
  uint32_t m = 0;
  for (const auto& p : pins::kMap) m |= 1u << p.gpio;
  return m;
}
constexpr uint32_t kGpioMask = buildGpioMask();
static_assert([] {
  for (const auto& p : pins::kMap)
    if (p.gpio >= 32) return false;
  return true;
}(), "todos os botões precisam estar em GPIO 0-31 (leitura única de GPIO_IN_REG)");

void initGpio() {
  gpio_config_t io = {};
  io.pin_bit_mask = kGpioMask;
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

// ----------------------------------------------------------------- NVS ----

void loadConfigFromNvs() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READONLY, &h) != ESP_OK) {
    Serial.println("leverless: NVS vazia (primeiro boot), configuração de fábrica");
    return;
  }
  size_t len = 0;
  const esp_err_t e = nvs_get_blob(h, "cfg", nullptr, &len);
  if (e == ESP_OK && len > sizeof(gStored)) {
    // Muito maior que qualquer formato conhecido: é de um firmware mais novo.
    gReadOnly = true;
    Serial.printf("leverless: config gravada tem %u bytes (formato desconhecido): somente leitura\n",
                  static_cast<unsigned>(len));
  } else if (e == ESP_OK) {
    len = sizeof(gStored);
    if (nvs_get_blob(h, "cfg", gStored, &len) == ESP_OK) gStoredLen = len;
  }
  if (gStoredLen > 0) {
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
    if (nvs_get_u8(h, "socd", &v) == ESP_OK) migrated.profiles[0].socd = static_cast<SocdMode>(v);
    if (nvs_get_u8(h, "dpad", &v) == ESP_OK) migrated.profiles[0].dpad = static_cast<DpadMode>(v);
    if (isValid(migrated)) config = migrated;
  }
  nvs_close(h);
}

// Grava só se precisa (diferente do que está lá) e se pode (nem modo seguro
// nem config de firmware mais novo). Confere os retornos da NVS.
bool saveConfig() {
  if (gSafeMode || gReadOnly) {
    Serial.println(gSafeMode ? "leverless: modo seguro, configuração NÃO gravada"
                             : "leverless: config gravada é mais nova, NÃO gravada");
    return false;
  }
  if (!configNeedsWrite(gStored, gStoredLen, config)) return true;
  uint8_t blob[kConfigSize];
  encodeConfig(config, blob);
  nvs_handle_t h;
  esp_err_t e = nvs_open(kNvsNamespace, NVS_READWRITE, &h);
  if (e == ESP_OK) {
    e = nvs_set_blob(h, "cfg", blob, sizeof(blob));
    if (e == ESP_OK) {
      // chaves do formato 1.x (não existem na maioria: sem erro)
      nvs_erase_key(h, "socd");
      nvs_erase_key(h, "dpad");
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
  return true;
}

// Padrão de fábrica: apaga o bloco (vale também com config mais nova e no
// modo seguro, onde é a saída de um laço de travamentos causado pela config)
// e a senha do Wi-Fi.
void eraseStoredConfig() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) == ESP_OK) {
    nvs_erase_key(h, "cfg");
    const esp_err_t e = nvs_commit(h);
    if (e != ESP_OK) Serial.printf("leverless: ERRO ao apagar a configuração: %s\n", esp_err_to_name(e));
    nvs_close(h);
  }
  gStoredLen = 0;
  gReadOnly = false;
  webErasePassword();
}

void logConfig(const char* why) {
  const Profile& p = config.profile();
  Serial.printf("leverless %s: %s modo=%u perfil=%u socd=%u dpad=%u 4dir=%u trava=%u orient=%u\n",
                FW_VERSION_STRING, why, static_cast<unsigned>(config.mode), config.active + 1u,
                static_cast<unsigned>(p.socd), static_cast<unsigned>(p.dpad), p.fourWay ? 1u : 0u,
                config.lockMenu ? 1u : 0u, config.orientation);
}

uint8_t featureFlags() {
  uint8_t f = 0;
  if (gReadOnly) f |= feature::kFlagReadOnly;
  if (gSafeMode) f |= feature::kFlagSafeMode;
  if (gOledOk) f |= feature::kFlagOled;
  if (usbMeasuring()) f |= feature::kFlagMeasuring;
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
  eraseStoredConfig();
  restartNow(why);
}

// ------------------------------------------------------- menu do OLED ----

// Pedido do menu para o próximo boot entrar no modo configuração por Wi-Fi.
constexpr const char* kWebNextKey = "web_next";

void setWebNext() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return;
  if (nvs_set_u8(h, kWebNextKey, 1) == ESP_OK) nvs_commit(h);
  nvs_close(h);
}

bool takeWebNext() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return false;
  uint8_t v = 0;
  const bool set = nvs_get_u8(h, kWebNextKey, &v) == ESP_OK && v;
  if (set) {
    nvs_erase_key(h, kWebNextKey);
    nvs_commit(h);
  }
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
  MenuView v;
  menu.render(config, info, v);
  oledShowMenu(v);
}

void resetStats() {
  telemetry.reset();
  usbLatencyReset();
}

// Aplica o que o menu pediu.
void menuCommand(MenuCommand cmd) {
  switch (cmd) {
    case MenuCommand::None:
      return;
    case MenuCommand::ResetTelemetry:
      resetStats();
      return;
    case MenuCommand::ClearHistory:
      history.clear();
      return;
    case MenuCommand::Factory:
      factoryReset("padrão de fábrica (menu)");
      return;
    case MenuCommand::WebMode:
      if (config != gBeforeMenu) saveConfig();
      setWebNext();
      restartNow("modo configuração (menu)");
      return;
    case MenuCommand::Closed:
      oledHideMenu();
      if (config == gBeforeMenu) return;
      saveConfig();
      configChanged();
      logConfig("menu salvo");
      // O modo USB novo (e o subtipo XInput) só valem depois de enumerar de novo.
      if (config.mode != gBeforeMenu.mode || config.xinputSubtype != gBeforeMenu.xinputSubtype)
        restartNow("modo USB trocado no menu");
      return;
  }
}

// Aviso ampliado no OLED ao aplicar um atalho.
void flashAction(Action a) {
  char v[8];
  switch (a) {
    case Action::None:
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
      snprintf(v, sizeof(v), "P%u", config.active + 1u);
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
    Serial.println("leverless: entrando no gravador USB (bootloader da ROM)");
    Serial.flush();
    usbEnterBootloader();
  }
  factoryReset(gConfirmFromWeb ? "padrão de fábrica (Wi-Fi)" : "padrão de fábrica (navegador)");
}

// --------------------------------------------------------- WebHID ----

void applyFromPc(const Config& next, const char* why) {
  config = next;
  saveConfig();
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
      applyFromPc(fromWeb, "configuração web salva");
      usbSetStatus(feature::Status::Done);
      return;
    case feature::Command::SaveReboot:
      applyFromPc(fromWeb, "configuração web salva");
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
  }
}

void updateStacks() {
  gStackLoop = static_cast<uint16_t>(uxTaskGetStackHighWaterMark(nullptr));
  gStackUsb = usbTaskStackFree();
  gStackOled = oledStackFree();
}

void publishStats() {
  feature::Stats s;
  const bool measuring = usbMeasuring();
  if (measuring) s.flags |= feature::kStatMeasuring | feature::kStatLatencyValid;
  if (gSafeMode) s.flags |= feature::kStatSafeMode;
  s.loopsPerSecond = telemetry.loopsPerSecond();
  s.loop = telemetry.loopHistogram().summary();
  usbLatency(s.press, s.release);
  s.minFreeHeap = esp_get_minimum_free_heap_size();
  s.stackFree[0] = gStackLoop;
  s.stackFree[1] = gStackUsb;
  s.stackFree[2] = gStackOled;
  s.stackFree[3] = 0;  // sem Wi-Fi jogando
  s.uptimeS = static_cast<uint32_t>(esp_timer_get_time() / 1000000);
  s.rejected = debouncer.rejected();
  usbSetStats(s);
}

// ------------------------------------------------------------- OLED ----

void fillHistory(OledGame& g) {
  static uint32_t lastRev = 0xFFFFFFFF;
  static char lines[kOledHistoryLines][22];
  if (history.revision() != lastRev) {
    lastRev = history.revision();
    formatHistoryLine(history, lines[0], sizeof(lines[0]));
    for (uint8_t i = 1; i < kOledHistoryLines; ++i) {
      lines[i][0] = 0;
      if (i - 1 >= history.size()) continue;
      const HistoryEntry& e = history.at(i - 1);
      char entry[16];
      formatHistoryEntry(e, entry, sizeof(entry));
      const unsigned long ms = e.dtMs > 99999 ? 99999 : e.dtMs;
      char line[40];
      snprintf(line, sizeof(line), "%-13s%5luMS", entry, ms);
      size_t n = strlen(line);
      if (n > sizeof(lines[i]) - 1) n = sizeof(lines[i]) - 1;
      memcpy(lines[i], line, n);
      lines[i][n] = 0;
    }
  }
  memcpy(g.history, lines, sizeof(lines));
}

void oledGame(uint32_t physical, uint32_t oriented, bool noUsb) {
  static uint32_t lastPhys = 0xFFFFFFFF, lastOri = 0, lastCfgRev = 0, lastHistRev = 0;
  static bool lastNoUsb = false;
  const uint32_t histRev = config.oledLayout == OledLayout::History ? history.revision() : 0;
  if (physical == lastPhys && oriented == lastOri && gConfigRev == lastCfgRev &&
      histRev == lastHistRev && noUsb == lastNoUsb)
    return;
  lastPhys = physical;
  lastOri = oriented;
  lastCfgRev = gConfigRev;
  lastHistRev = histRev;
  lastNoUsb = noUsb;
  OledGame g;
  const Profile& p = config.profile();
  g.mode = config.mode;
  g.active = config.active;
  g.lock = config.lockMenu;
  g.socd = effectiveSocd(config);
  g.dpad = p.dpad;
  g.fourWay = p.fourWay;
  g.bypass = bypassActive(config);
  g.layout = config.oledLayout;
  g.warning = conformityShortText(conformityFlags(p));
  g.physical = physical;
  g.oriented = oriented;
  g.noUsb = noUsb;
  if (g.layout == OledLayout::History) fillHistory(g);
  oledUpdate(g);
}

// --------------------------------------------- modo configuração Wi-Fi ----
// Sem USB de controle: lê os botões, aplica remapeamento, trava e SOCD só
// para mostrar na página, e atende o que a página pedir.

void webModeLoop(uint32_t now, uint32_t raw, uint32_t physical, uint32_t oriented) {
  telemetry.update(raw, physical, now);
  confirmLoop(physical, now);
  const Profile& p = config.profile();
  uint32_t logical = applyLock(applyRemap(oriented, p), config);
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
    webPublish(config, s);
  }

  Config fromWeb;
  if (webTakeConfig(fromWeb) && configChangeAllowed(config, fromWeb)) {
    config = fromWeb;
    saveConfig();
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
    case WebCommand::Restart:
      restartNow("saindo do modo configuração");
    case WebCommand::None:
      break;
  }
  if (webIdleExpired(now) && !gConfirm.active()) restartNow("modo configuração sem uso");

  LedState led;
  led.mode = config.mode;
  led.webMode = true;
  led.confirming = gConfirm.active();
  ledsUpdate(led, now);
  OledGame g;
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
    if (webSavePassword(password)) {
      Serial.println("leverless: senha aleatória do Wi-Fi gerada (veja no display)");
    } else {
      Serial.println("leverless: ERRO ao gravar a senha do Wi-Fi gerada (vale só agora)");
    }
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

}  // namespace

void setup() {
  Serial.begin(115200);  // log pela porta "UART"

  gResetKind = resetKindFromIdf(esp_reset_reason());
  gSafeMode = safeModeDecide(gResetKind, gSafeCounter);
  Serial.printf("leverless %s (core Arduino-ESP32 %s, ESP-IDF %s), reset: %s\n", FW_VERSION_STRING,
                ESP_ARDUINO_VERSION_STR, esp_get_idf_version(), resetKindName(gResetKind));

  initGpio();
  esp_rom_delay_us(5000);  // pull-ups estabilizarem antes de ler os combos de boot

  if (gSafeMode) {
    // 3 travamentos seguidos: sobe com o padrão, só na RAM, em HID, sem
    // OLED nem Wi-Fi. Sai desligando e ligando o cabo.
    config = Config{};
    Serial.println("leverless: MODO SEGURO (3 travamentos seguidos): padrão na RAM, nada é gravado;"
                   " desconecte e reconecte o cabo para sair");
  } else {
    loadConfigFromNvs();
    const uint32_t held = readRaw();
    const bool webNext = takeWebNext();  // consome o pedido do menu sempre
    gWebMode = isWebConfigCombo(held, config) || (webNext && !config.lockMenu);
    // Fábrica no boot: apaga também a senha (e uma config mais nova).
    if (!config.lockMenu && held == (btn::S1 | btn::S2 | btn::A1)) eraseStoredConfig();
    if (applyBootCombo(applyOrientation(held, config.orientation), config)) {
      saveConfig();
      logConfig("combo de boot salvo");
    } else {
      logConfig("boot");
    }
  }
  if (gReadOnly) Serial.println("leverless: config de firmware mais novo: nada será gravado");
  gActiveSeen = config.active;
  applyDebounce();
  socd.setMode(effectiveSocd(config));
  usbPublishConfig(config);

  ledsBegin();
  if (!gSafeMode) {
    gOledOk = oledBegin(config.oledContrast);
    if (gOledOk) Serial.println("leverless: display OLED encontrado");
  }
  usbSetFlags(featureFlags());
  latencyBegin();
  if (bypassActive(config)) {
    Serial.println("leverless: AVISO: SOCD Bypass ativo (direções opostas passam juntas;"
                   " proibido na EVO)");
    ledsBypassWarning(static_cast<uint32_t>(esp_timer_get_time()));
  }

  if (gWebMode) startWebMode();
  if (!gWebMode) usbBegin(config);
  updateStacks();
  setupWatchdog();
}

void loop() {
  const uint32_t now = static_cast<uint32_t>(esp_timer_get_time());
  const uint32_t raw = readRaw();
  const uint32_t physical = debouncer.update(raw, now);
  // Direções na orientação certa (alavanca montada de lado ou espelhada).
  // LEDs, a tela Leverless e a telemetria continuam com os botões físicos.
  const uint32_t oriented = applyOrientation(physical, config.orientation);

  static uint32_t lastStacksUs = 0;
  if (now - lastStacksUs >= kStacksEveryUs) {
    lastStacksUs = now;
    updateStacks();
  }
  if (!gSafeMode && !gStable && now >= kSafeModeStableUs) {
    safeModeMarkStable(gSafeCounter);  // pânicos espaçados não se somam
    gStable = true;
  }

  if (gWebMode) {
    webModeLoop(now, raw, physical, oriented);
    return;
  }

  // Telemetria (apertos, repiques, leituras por segundo, histograma do
  // intervalo do laço): só contadores, poucas instruções por volta.
  telemetry.update(raw, physical, now);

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
    afterMenu = menu.process(input, now, config, menuCmd);
    if (!menuWasOpen && menu.isOpen()) gBeforeMenu = config;
    if (menu.isOpen()) oledSetContrast(config.oledContrast);  // contraste ao vivo
    menuCommand(menuCmd);
  }

  Action action;
  const uint32_t passed = hotkeys.process(afterMenu, now, config, action);
  if (action != Action::None && applyAction(action, config)) {
    hotkeys.markChanged();
    configChanged();
    flashAction(action);
  }
  // Salva só quando a camada de atalhos fecha: a escrita na flash leva alguns
  // milissegundos e nessa hora o jogador está soltando os botões.
  if (hotkeys.takeSaveRequest()) {
    saveConfig();
    logConfig("atalho salvo");
  }

  // Configuração e comandos vindos da página web (WebHID).
  webHidCommands(physical, now);

  const Profile& p = config.profile();
  uint32_t logical = applyLock(applyRemap(passed, p), config);
  if (hotkeys.captureHeld()) logical |= btn::CAPTURE;  // só no modo Switch
  if (p.fourWay) logical = fourWay.apply(logical);
  const uint32_t output = socd.apply(logical);
  const bool sent = usbSend(output, config, now);
  if (sent) latencyToggle();

  static uint32_t lastStatsUs = 0;
  if (config.mode == InputMode::Hid && now - lastStatsUs >= kStatsEveryUs) {
    lastStatsUs = now;
    publishStats();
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
      oledGame(physical, oriented, !mounted && now - unmountedSinceUs >= kNoUsbWarnUs);
    }
  }
}
