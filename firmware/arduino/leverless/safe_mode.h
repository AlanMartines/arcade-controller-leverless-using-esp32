// Modo seguro: decisão pura (o firmware guarda o contador em RTC_NOINIT_ATTR,
// que sobrevive a reset mas não a falta de energia, e traduz
// esp_reset_reason() para ResetKind).
//
// Regra: 3 resets seguidos por pânico, watchdog ou brownout => modo seguro
// (Config{} só na RAM, modo HID, sem OLED nem Wi-Fi, nunca grava; LED pisca
// vermelho/azul). Qualquer outro motivo de reset zera o contador. Ligar na
// energia (desconectar e reconectar o cabo) também zera: é a saída do modo
// seguro. Depois de kSafeModeStableUs rodando normal, o firmware chama
// safeModeMarkStable (pânicos espaçados não se somam). No modo seguro NÃO
// chame safeModeMarkStable: ele só sai pela energia.
#pragma once

#include <stdint.h>

enum class ResetKind : uint8_t {
  PowerOn = 0,   // ESP_RST_POWERON (e RTC com lixo)
  Software = 1,  // ESP_RST_SW (esp_restart)
  Panic = 2,     // ESP_RST_PANIC
  Watchdog = 3,  // ESP_RST_INT_WDT, ESP_RST_TASK_WDT, ESP_RST_WDT
  Brownout = 4,  // ESP_RST_BROWNOUT
  Other = 5,     // externo, deep sleep, USB, desconhecido...
};

constexpr uint32_t kSafeModeMagic = 0x4C565346u;  // "LVSF"
constexpr uint8_t kSafeModeCrashes = 3;
constexpr uint32_t kSafeModeStableUs = 30000000;  // 30 s rodando = estável

// Fica na RAM do RTC (RTC_NOINIT_ATTR). `check` protege contra lixo.
struct SafeModeCounter {
  uint32_t magic;
  uint8_t crashes;
  uint8_t check;  // ~crashes
};

// Atualiza o contador conforme o motivo do reset e devolve true se o
// controle deve subir no modo seguro.
bool safeModeDecide(ResetKind kind, SafeModeCounter& c);

// Zera o contador (o firmware rodou kSafeModeStableUs sem cair).
void safeModeMarkStable(SafeModeCounter& c);

// Nome curto para log e JSON: "energia", "software", "panico"...
const char* resetKindName(ResetKind kind);
