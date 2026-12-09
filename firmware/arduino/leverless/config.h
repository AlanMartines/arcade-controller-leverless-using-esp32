// Configuração do controle: modo de saída USB, trava dos botões de menu e
// 4 perfis (SOCD, D-pad e remapeamento de botões).
//
// Combos de boot — segure ao conectar o cabo USB:
//
//   B3 sozinho           Modo HID genérico / DirectInput (padrão, PC)
//   B2 sozinho           Modo XInput (controle de Xbox 360 no PC)
//   B1 sozinho           Modo Nintendo Switch (como um HORIPAD)
//   S1 (Select) + ←      D-pad (padrão)
//   S1 (Select) + ↓      Analógico esquerdo
//   S1 (Select) + →      Analógico direito
//   S2 (Start)  + ←      SOCD Neutro (padrão, legal em torneio)
//   S2 (Start)  + ↑      SOCD Cima prioritário (Hit Box clássico)
//   S2 (Start)  + →      SOCD Última direção vence
//   S2 (Start)  + ↓      SOCD Primeira direção vence
//   S2 (Start)  + A1     SOCD Bypass (sem limpeza; ilegal em torneio)
//   S2 (Start) sozinho   Modo configuração por Wi-Fi (web_api.h; não muda nada aqui)
//   S1 + S2 + A1         Volta tudo ao padrão de fábrica (e a senha do Wi-Fi)
//
// Com o controle ligado, os atalhos ficam em hotkeys.h.
// D-pad e SOCD valem para o perfil ativo. Tudo fica salvo na flash (NVS).
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "report.h"
#include "socd.h"

// Os valores numéricos ficam gravados na flash: não renumere.
enum class InputMode : uint8_t {
  Hid = 0,     // HID genérico (DirectInput), com configuração pelo navegador
  XInput = 1,  // controle de Xbox 360 (PC)
  Switch = 2,  // Nintendo Switch (HORIPAD/Pokken)
};
constexpr InputMode kLastInputMode = InputMode::Switch;

constexpr uint8_t kProfiles = 4;
constexpr uint8_t kButtons = 17;       // botões físicos (bits 0..16 de buttons.h)
constexpr uint8_t kNoButton = 0xFF;    // remap: botão desligado

struct Profile {
  SocdMode socd = SocdMode::Neutral;
  DpadMode dpad = DpadMode::Dpad;
  // remap[i] = botão lógico enviado quando o botão físico i é apertado.
  // Um botão físico vira no máximo UM botão lógico: regra da EVO e do
  // Combo Breaker ("um mecanismo não pode acionar vários inputs").
  uint8_t remap[kButtons];

  Profile() {
    for (uint8_t i = 0; i < kButtons; ++i) remap[i] = i;
  }
  bool operator==(const Profile& o) const;
};

// Giro das direções em passos de 90° no sentido horário (0..3). Serve para
// alavanca montada de lado: com 1, o que chega como ↑ vira →, → vira ↓,
// ↓ vira ← e ← vira ↑. É do controle (montagem), não do perfil.
constexpr uint8_t kRotations = 4;

struct Config {
  InputMode mode = InputMode::Hid;
  bool lockMenu = false;  // trava S1/S2/A1 (Select/Start/Home) contra pausa acidental
  uint8_t active = 0;     // perfil ativo, 0..kProfiles-1
  uint8_t rotation = 0;   // giro das direções, 0..kRotations-1
  Profile profiles[kProfiles];

  Profile& profile() { return profiles[active]; }
  const Profile& profile() const { return profiles[active]; }
  bool operator==(const Config& o) const;
  bool operator!=(const Config& o) const { return !(*this == o); }
};

// `held`: máscara crua dos botões segurados no boot. Altera `cfg` conforme a
// tabela acima e devolve true se algo mudou. Exige combinações exatas, para
// evitar trocas acidentais.
bool applyBootCombo(uint32_t held, Config& cfg);

// Valida valores lidos da flash ou recebidos do navegador.
bool isValid(const Profile& p);
bool isValid(const Config& cfg);

// Botões físicos -> botões lógicos, conforme o perfil.
uint32_t applyRemap(uint32_t physical, const Profile& p);

// Tira S1/S2/A1 quando a trava está ligada.
uint32_t applyLock(uint32_t logical, const Config& cfg);

// Gira as direções (botões físicos) `rotation` vezes 90° no sentido horário;
// os outros botões passam iguais.
uint32_t applyRotation(uint32_t buttons, uint8_t rotation);

// ------------------------------------------------- formato binário (v2) ----
// Usado na NVS e na página do modo Wi-Fi.
//   global:  [versão=2][modo][trava][perfil ativo][giro]
//   perfil:  [socd][dpad][remap x17]
// O formato 1 (firmware 2.0, sem o giro) ainda é lido: o giro fica 0.
constexpr uint8_t kFormatVersion = 2;
constexpr size_t kGlobalSize = 5;
constexpr size_t kProfileSize = 2 + kButtons;
constexpr size_t kConfigSize = kGlobalSize + kProfiles * kProfileSize;
constexpr uint8_t kFormatVersionV1 = 1;
constexpr size_t kGlobalSizeV1 = 4;
constexpr size_t kConfigSizeV1 = kGlobalSizeV1 + kProfiles * kProfileSize;

void encodeProfile(const Profile& p, uint8_t* out);           // kProfileSize bytes
bool decodeProfile(const uint8_t* in, size_t len, Profile& p);  // false = inválido
size_t encodeConfig(const Config& cfg, uint8_t* out);         // kConfigSize bytes
bool decodeConfig(const uint8_t* in, size_t len, Config& cfg);
