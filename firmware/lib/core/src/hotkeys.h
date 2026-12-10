// Atalhos com o controle ligado (sem reconectar o cabo).
//
// Segure S1 (Select) + S2 (Start) e aperte:
//   ←  SOCD Neutro          ↑  SOCD Cima prioritário
//   →  SOCD Última vence    ↓  SOCD Primeira vence
//   B1 / B2 / B3 / B4       Perfil 1 / 2 / 3 / 4 (perfil desativado: nada)
//   R1                      Próximo modo de D-pad (D-pad, analógico esq., dir.)
//   A1 (Home)               Liga a trava (modo torneio)
//   R3                      Capture (só no modo Switch; segurado = Capture segurado)
//
// Enquanto S1+S2 estão segurados o controle não envia nada ao jogo (a não
// ser o Capture), e cada botão usado no atalho só volta a valer depois de
// solto: nada "vaza" para o jogo. A mudança é salva na flash quando S1 ou S2
// é solto. Os atalhos leem os botões físicos, antes do remapeamento e da trava.
// Segurar S1+S2 sozinhos por 2 s abre o menu do OLED (menu.h), se houver tela.
//
// Trava ligada (modo torneio): a camada não faz NADA — S1+S2 não troca SOCD,
// perfil nem zera a saída; os botões passam (S1/S2/A1 saem depois, em
// applyLock). A única saída é segurar S1+S2+A1 por kUnlockHoldUs (2 s):
// gera Action::Unlock uma vez. Depois de ligar a trava pela camada, é preciso
// soltar o combo antes de a contagem para destravar começar.
//
// Consulta do estado (com ou sem a trava): segurar S1+A1 (sem S2) por
// kStatusHoldUs (2 s) gera Action::ShowStatus uma vez: o LED pisca o SOCD e
// o perfil (status_blink.h). Não conflita com S1+S2+A1 (apertar S2 zera a
// contagem). Os botões continuam indo para o jogo como sempre (com a trava,
// S1/A1 já saem em applyLock).
#pragma once

#include <stdint.h>

#include "config.h"

constexpr uint32_t kUnlockHoldUs = 2000000;
constexpr uint32_t kStatusHoldUs = 2000000;

enum class Action : uint8_t {
  None,
  SocdNeutral,
  SocdUp,
  SocdLast,
  SocdFirst,
  Profile1,
  Profile2,
  Profile3,
  Profile4,
  CycleDpad,
  ToggleLock,  // na camada: só liga (com a trava ligada a camada não roda)
  Unlock,      // S1+S2+A1 segurados por 2 s com a trava ligada
  ShowStatus,  // S1+A1 segurados por 2 s: piscar SOCD e perfil
};

class Hotkeys {
 public:
  // `held`: máscara física já sem trepidação (orientada). `cfg`: trava e modo
  // USB atuais. Devolve a máscara que segue para o jogo e, em `action`, o
  // atalho acionado nesta varredura (borda).
  uint32_t process(uint32_t held, uint32_t nowUs, const Config& cfg, Action& action);

  // true enquanto S1+S2 estão segurados (e a trava está desligada).
  bool layerActive() const { return layer_; }

  // true enquanto o Capture (camada + R3, modo Switch) está segurado: some
  // btn::CAPTURE à máscara lógica, depois do remapeamento e da trava.
  bool captureHeld() const { return capture_; }

  // true uma única vez, quando a camada de atalhos é fechada depois de ter
  // mudado algo: é a hora de salvar na flash (o jogador não está jogando).
  bool takeSaveRequest();

  void markChanged() { changed_ = true; }

 private:
  uint32_t prev_ = 0;
  uint32_t suppressed_ = 0;
  bool layer_ = false;
  bool changed_ = false;
  bool saveRequest_ = false;
  bool capture_ = false;
  // destravar
  bool unlockArmed_ = false;  // o combo foi solto desde que a trava ligou
  bool unlockHolding_ = false;
  uint32_t unlockStartUs_ = 0;
  // consulta (S1+A1)
  bool statusHolding_ = false;
  bool statusFired_ = false;
  uint32_t statusStartUs_ = 0;

  void trackStatus(uint32_t held, uint32_t nowUs, Action& action);
};

// Aplica o atalho na configuração; devolve true se algo mudou. Trocar para
// um perfil desativado não faz nada. ShowStatus não muda a configuração.
bool applyAction(Action a, Config& cfg);
