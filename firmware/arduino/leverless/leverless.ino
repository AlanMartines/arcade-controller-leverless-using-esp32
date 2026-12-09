// Leverless arcade controller — ESP32-S3-DevKitC-1, USB HID com fio.
// Versão para a Arduino IDE (2.x). ARQUIVO GERADO por arduino/gerar_sketch.py
// a partir de firmware/src/main.cpp: edite lá e gere de novo.
//
// Configuração na Arduino IDE:
//   - Gerenciador de placas: "esp32" da Espressif Systems, versão 3.x ou mais nova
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
extern "C" usbd_class_driver_t const* usbd_app_driver_get_cb(uint8_t* driver_count);

// Leverless arcade controller — ESP32-S3, USB com fio.
//
// Fluxo por varredura:
//   GPIO cru -> debounce -> giro das direções -> menu do OLED (S1+S2 por 2 s) -> atalhos (S1+S2)
//   -> remapeamento -> trava de menu -> limpeza SOCD -> relatório USB (HID, XInput ou Switch)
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
// Log pela classe Serial (porta "UART", 115200).
//
// Sem turbo nem macros de propósito: são proibidos pela EVO, Capcom Pro Tour,
// Tekken World Tour e Combo Breaker. Um botão físico aciona no máximo um
// botão do jogo.

#include <Arduino.h>

#include "buttons.h"
#include "config.h"
#include "debounce.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "hotkeys.h"
#include "leds.h"
#include "menu.h"
#include "nvs.h"
#include "oled.h"
#include "pins.h"
#include "soc/gpio_reg.h"
#include "socd.h"
#include "telemetry.h"
#include "usb_saida.h"
#include "version.h"
#include "web_mode.h"

namespace {

constexpr uint32_t kDebounceUs = 3000;  // 0 desliga o debounce
constexpr const char* kNvsNamespace = "leverless";

Debouncer debouncer(kDebounceUs);
SocdCleaner socd;
Hotkeys hotkeys;
Menu menu;
Config config;
Config gBeforeMenu;  // configuração quando o menu abriu (para saber se salva)
bool gWebMode = false;  // modo configuração por Wi-Fi (S2 segurado no boot)
Telemetry telemetry;
uint32_t gLastPublishUs = 0;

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

// ----------------------------------------------------------------- NVS ----

void loadConfig() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READONLY, &h) != ESP_OK) return;  // 1º boot
  uint8_t blob[kConfigSize];
  size_t len = sizeof(blob);
  if (nvs_get_blob(h, "cfg", blob, &len) == ESP_OK) {
    decodeConfig(blob, len, config);  // se inválido, fica o padrão
  } else {
    // Firmware 1.x guardava só SOCD e D-pad: leva para o perfil 1.
    Config migrated;
    uint8_t v;
    if (nvs_get_u8(h, "socd", &v) == ESP_OK)
      migrated.profiles[0].socd = static_cast<SocdMode>(v);
    if (nvs_get_u8(h, "dpad", &v) == ESP_OK)
      migrated.profiles[0].dpad = static_cast<DpadMode>(v);
    if (isValid(migrated)) config = migrated;
  }
  nvs_close(h);
}

void saveConfig() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return;
  uint8_t blob[kConfigSize];
  encodeConfig(config, blob);
  nvs_set_blob(h, "cfg", blob, sizeof(blob));
  nvs_erase_key(h, "socd");  // chaves do formato antigo
  nvs_erase_key(h, "dpad");
  nvs_commit(h);
  nvs_close(h);
}

void logConfig(const char* why) {
  const Profile& p = config.profile();
  Serial.printf("leverless %s: %s modo=%u perfil=%u socd=%u dpad=%u trava=%u\n",
                FW_VERSION_STRING, why, static_cast<unsigned>(config.mode),
                config.active + 1u, static_cast<unsigned>(p.socd),
                static_cast<unsigned>(p.dpad), config.lockMenu ? 1u : 0u);
}

// Chamado quando a configuração muda com o controle ligado.
void configChanged() {
  socd.setMode(config.profile().socd);
  usbPublishConfig(config);
}

// ------------------------------------------------------ medir latência ----
// Com -D MEDIR_LATENCIA: pulso no pino kLatencyPin a cada relatório com
// mudança (para osciloscópio ou LED + câmera) e estatística do loop no log.
#ifdef MEDIR_LATENCIA
uint32_t gLoops = 0, gMaxGapUs = 0, gLastLoopUs = 0, gLastLogUs = 0;
void latencyBegin() {
  pinMode(pins::kLatencyPin, OUTPUT);
  digitalWrite(pins::kLatencyPin, LOW);
}
void latencyLoop(uint32_t now, bool sent) {
  if (sent) {
    REG_WRITE(GPIO_OUT1_W1TS_REG, 1u << (pins::kLatencyPin - 32));
    esp_rom_delay_us(100);
    REG_WRITE(GPIO_OUT1_W1TC_REG, 1u << (pins::kLatencyPin - 32));
  }
  if (gLastLoopUs && now - gLastLoopUs > gMaxGapUs) gMaxGapUs = now - gLastLoopUs;
  gLastLoopUs = now;
  ++gLoops;
  if (now - gLastLogUs >= 5000000) {
    Serial.printf("latencia: %lu voltas/s, maior intervalo %lu us\n",
                  static_cast<unsigned long>(gLoops / 5), static_cast<unsigned long>(gMaxGapUs));
    gLoops = gMaxGapUs = 0;
    gLastLogUs = now;
  }
}
static_assert(pins::kLatencyPin >= 32, "o pulso usa os registradores GPIO_OUT1 (pinos 32+)");
#else
void latencyBegin() {}
void latencyLoop(uint32_t, bool) {}
#endif

// ------------------------------------------------------- menu do OLED ----

// Pedido do menu para o próximo boot entrar no modo configuração por Wi-Fi.
constexpr const char* kWebNextKey = "web_next";

void setWebNext() {
  nvs_handle_t h;
  if (nvs_open(kNvsNamespace, NVS_READWRITE, &h) != ESP_OK) return;
  nvs_set_u8(h, kWebNextKey, 1);
  nvs_commit(h);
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

void restartNow(const char* why);

// Desenha o menu quando algo muda (e a telemetria 4 vezes por segundo).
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
  info.presses = presses;
  info.bounces = bounces;
  MenuView v;
  menu.render(config, info, v);
  oledShowMenu(v);
}

// Aplica o que o menu pediu ao fechar.
void menuCommand(MenuCommand cmd) {
  switch (cmd) {
    case MenuCommand::None:
      return;
    case MenuCommand::ResetTelemetry:
      telemetry.reset();
      return;
    case MenuCommand::Factory:
      config = Config{};
      saveConfig();
      webErasePassword();
      restartNow("padrão de fábrica (menu)");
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
      // O modo USB novo só vale depois de enumerar de novo.
      if (config.mode != gBeforeMenu.mode) restartNow("modo USB trocado no menu");
      return;
  }
}

// --------------------------------------------- modo configuração Wi-Fi ----
// Sem USB de controle: lê os botões, aplica remapeamento, trava e SOCD só
// para mostrar na página, e atende o que a página pedir.

void restartNow(const char* why) {
  Serial.printf("leverless: %s, reiniciando\n", why);
  Serial.flush();
  delay(300);  // dá tempo da resposta HTTP sair
  esp_restart();
}

void webModeLoop(uint32_t now, uint32_t raw, uint32_t physical, uint32_t oriented) {
  telemetry.update(raw, physical, now);
  const Profile& p = config.profile();
  const uint32_t logical = applyLock(applyRemap(oriented, p), config);
  const uint32_t output = socd.apply(logical);

  if (now - gLastPublishUs >= 20000) {  // 50 vezes por segundo basta
    gLastPublishUs = now;
    WebStatus s;
    s.mode = static_cast<uint8_t>(config.mode);
    s.active = config.active;
    s.lock = config.lockMenu;
    s.socd = static_cast<uint8_t>(p.socd);
    s.physical = physical;
    s.logical = logical;
    s.output = output;
    s.loopsPerSecond = telemetry.loopsPerSecond();
    s.maxGapUs = telemetry.maxGapUs();
    for (uint8_t i = 0; i < kButtons; ++i) {
      s.presses[i] = telemetry.presses(i);
      s.bounces[i] = telemetry.bounces(i);
    }
    webPublish(config, s);
  }

  Config fromWeb;
  if (webTakeConfig(fromWeb)) {
    config = fromWeb;
    saveConfig();
    socd.setMode(config.profile().socd);
    logConfig("configuração (Wi-Fi) salva");
  }
  switch (webTakeCommand()) {
    case WebCommand::ResetCounters:
      telemetry.reset();
      break;
    case WebCommand::Factory:
      config = Config{};
      saveConfig();
      webErasePassword();
      restartNow("padrão de fábrica");
      break;
    case WebCommand::Restart:
      restartNow("saindo do modo configuração");
      break;
    case WebCommand::None:
      break;
  }
  if (webIdleExpired(now)) restartNow("modo configuração sem uso");

  ledsUpdate(config, false);
  oledUpdate(config, physical);
}

}  // namespace

void setup() {
  Serial.begin(115200);  // log pela porta "UART"

  initGpio();
  esp_rom_delay_us(5000);  // pull-ups estabilizarem antes de ler os combos de boot

  loadConfig();
  const uint32_t held = readRaw();
  gWebMode = isWebConfigCombo(held) || takeWebNext();
  if (held == (btn::S1 | btn::S2 | btn::A1)) webErasePassword();  // fábrica: senha também
  if (applyBootCombo(applyRotation(held, config.rotation), config)) {
    saveConfig();
    logConfig("combo de boot salvo");
  } else {
    logConfig("boot");
  }
  socd.setMode(config.profile().socd);
  usbPublishConfig(config);

  ledsBegin();
  if (oledBegin()) Serial.println("leverless: display OLED encontrado");
  latencyBegin();

  if (gWebMode) {
    char password[kWifiPasswordMax + 1];
    webLoadPassword(password, sizeof(password));
    gWebMode = webBegin(config, password);
    memset(password, 0, sizeof(password));
    if (gWebMode) {
      Serial.printf("leverless: modo configuração, rede %s, página http://192.168.4.1\n", webSsid());
      ledsSetWebMode(true);
      oledSetWebInfo(webSsid());
      return;  // sem USB de controle nesse modo
    }
    Serial.println("leverless: Wi-Fi não iniciou; seguindo no modo normal");
  }
  usbBegin(config.mode);
}

void loop() {
  const uint32_t now = static_cast<uint32_t>(esp_timer_get_time());
  const uint32_t raw = readRaw();
  const uint32_t physical = debouncer.update(raw, now);
  // Direções na orientação certa (alavanca montada de lado). LEDs, OLED e a
  // telemetria continuam com os botões físicos como estão ligados.
  const uint32_t oriented = applyRotation(physical, config.rotation);
  if (gWebMode) {
    webModeLoop(now, raw, physical, oriented);
    return;
  }

  // Telemetria (apertos, repiques, leituras por segundo) para a tela do menu:
  // só contadores, poucas instruções por volta.
  telemetry.update(raw, physical, now);

  // Menu do OLED: aberto, nada segue para o jogo.
  const bool menuWasOpen = menu.isOpen();
  MenuCommand menuCmd;
  const uint32_t afterMenu = menu.process(oriented, now, config, menuCmd);
  if (!menuWasOpen && menu.isOpen()) gBeforeMenu = config;
  menuCommand(menuCmd);

  Action action;
  const uint32_t passed = hotkeys.process(afterMenu, action);
  if (action != Action::None && applyAction(action, config)) {
    hotkeys.markChanged();
    configChanged();
  }
  // Salva só quando a camada de atalhos fecha: a escrita na flash leva alguns
  // milissegundos e nessa hora o jogador está soltando os botões.
  if (hotkeys.takeSaveRequest()) {
    saveConfig();
    logConfig("atalho salvo");
  }

  // Configuração vinda da página web (WebHID).
  Config fromWeb;
  bool reboot = false;
  if (usbTakeConfig(fromWeb, reboot)) {
    config = fromWeb;
    saveConfig();
    configChanged();
    logConfig("configuração web salva");
    if (reboot) {
      Serial.flush();
      esp_restart();  // modo USB novo só vale depois de enumerar de novo
    }
  }

  const Profile& p = config.profile();
  const uint32_t logical = applyLock(applyRemap(passed, p), config);
  const bool sent = usbSend(socd.apply(logical), p.dpad);

  ledsUpdate(config, hotkeys.layerActive() || menu.isOpen());
  if (menu.isOpen()) {
    menuDraw(now);
  } else {
    oledUpdate(config, physical);
  }
  latencyLoop(now, sent);
}
