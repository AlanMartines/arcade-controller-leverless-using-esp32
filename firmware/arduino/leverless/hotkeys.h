// Atalhos com o controle ligado (sem reconectar o cabo).
//
// Segure S1 (Select) + S2 (Start) e aperte:
//   ←  SOCD Neutro          ↑  SOCD Cima prioritário
//   →  SOCD Última vence    ↓  SOCD Primeira vence
//   B1 / B2 / B3 / B4       Perfil 1 / 2 / 3 / 4
//   R1                      Próximo modo de D-pad (D-pad, analógico esq., dir.)
//   A1 (Home)               Liga/desliga a trava de Select/Start/Home
//
// Enquanto S1+S2 estão segurados o controle não envia nada ao jogo, e cada
// botão usado no atalho só volta a valer depois de solto: nada "vaza" para o
// jogo. A mudança é salva na flash quando S1 ou S2 é solto.
// Os atalhos leem os botões físicos, antes do remapeamento e da trava.
// Segurar S1+S2 sozinhos por 2 s abre o menu do OLED (menu.h).
#pragma once

#include <stdint.h>

#include "config.h"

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
  ToggleLock,
};

class Hotkeys {
 public:
  // `held`: máscara física já sem trepidação. Devolve a máscara que segue
  // para o jogo e, em `action`, o atalho acionado nesta varredura (borda).
  uint32_t process(uint32_t held, Action& action);

  // true enquanto S1+S2 estão segurados.
  bool layerActive() const { return layer_; }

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
};

// Aplica o atalho na configuração; devolve true se algo mudou.
bool applyAction(Action a, Config& cfg);
