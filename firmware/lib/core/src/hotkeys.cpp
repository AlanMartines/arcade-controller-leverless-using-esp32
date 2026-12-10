#include "hotkeys.h"

#include "buttons.h"

namespace {

struct Binding {
  uint32_t button;
  Action action;
};

constexpr Binding kBindings[] = {
    {btn::LEFT, Action::SocdNeutral}, {btn::UP, Action::SocdUp},
    {btn::RIGHT, Action::SocdLast},   {btn::DOWN, Action::SocdFirst},
    {btn::B1, Action::Profile1},      {btn::B2, Action::Profile2},
    {btn::B3, Action::Profile3},      {btn::B4, Action::Profile4},
    {btn::R1, Action::CycleDpad},     {btn::A1, Action::ToggleLock},
};

constexpr uint32_t kUnlockCombo = btn::S1 | btn::S2 | btn::A1;
constexpr uint32_t kStatusCombo = btn::S1 | btn::A1;

}  // namespace

void Hotkeys::trackStatus(uint32_t held, uint32_t nowUs, Action& action) {
  const bool combo = (held & kUnlockCombo) == kStatusCombo;  // S1+A1, sem S2
  if (!combo) {
    statusHolding_ = statusFired_ = false;
    return;
  }
  if (!statusHolding_) {
    statusHolding_ = true;
    statusStartUs_ = nowUs;
    return;
  }
  if (!statusFired_ && nowUs - statusStartUs_ >= kStatusHoldUs && action == Action::None) {
    statusFired_ = true;  // uma vez por aperto
    action = Action::ShowStatus;
  }
}

uint32_t Hotkeys::process(uint32_t held, uint32_t nowUs, const Config& cfg, Action& action) {
  action = Action::None;
  capture_ = false;

  if (cfg.lockMenu) {
    // Modo torneio: a camada não existe. Só conta o tempo de S1+S2+A1.
    // (Se a trava acabou de ser ligada pela camada, espera soltar S1 ou S2
    // para pedir o salvamento.)
    if (layer_ && !((held & btn::S1) && (held & btn::S2))) {
      layer_ = false;
      if (changed_) {
        saveRequest_ = true;
        changed_ = false;
      }
    }
    const bool combo = (held & kUnlockCombo) == kUnlockCombo;
    if (!combo) {
      unlockArmed_ = true;
      unlockHolding_ = false;
    } else if (unlockArmed_) {
      if (!unlockHolding_) {
        unlockHolding_ = true;
        unlockStartUs_ = nowUs;
      } else if (nowUs - unlockStartUs_ >= kUnlockHoldUs) {
        action = Action::Unlock;
        unlockArmed_ = unlockHolding_ = false;
        // O que está segurado fica fora do jogo até soltar; ao soltar S1 ou
        // S2 (já destravado), a camada fecha e pede para salvar.
        suppressed_ = held;
      }
    }
    trackStatus(held, nowUs, action);
    suppressed_ &= held;
    prev_ = held;
    return held & ~suppressed_;
  }
  unlockArmed_ = false;  // ao ligar a trava, o combo precisa ser solto antes
  unlockHolding_ = false;

  const bool layer = (held & btn::S1) && (held & btn::S2);
  if (layer) {
    statusHolding_ = false;  // com S2 não é a consulta
    const uint32_t pressed = held & ~prev_;
    for (const auto& b : kBindings) {
      if (pressed & b.button) {
        action = b.action;
        break;  // um atalho por varredura
      }
    }
    capture_ = cfg.mode == InputMode::Switch && (held & btn::R3);
    suppressed_ = held;  // tudo o que está segurado fica fora do jogo
    layer_ = true;
    prev_ = held;
    return 0;
  }

  if (layer_) {  // acabou de sair da camada
    layer_ = false;
    if (changed_) {
      saveRequest_ = true;
      changed_ = false;
    }
  }
  trackStatus(held, nowUs, action);
  suppressed_ &= held;  // botão solto volta a valer
  prev_ = held;
  return held & ~suppressed_;
}

bool Hotkeys::takeSaveRequest() {
  const bool r = saveRequest_;
  saveRequest_ = false;
  return r;
}

bool applyAction(Action a, Config& cfg) {
  const Config before = cfg;
  Profile& p = cfg.profile();
  switch (a) {
    case Action::None:
      break;
    case Action::SocdNeutral:
      p.socd = SocdMode::Neutral;
      break;
    case Action::SocdUp:
      p.socd = SocdMode::UpPriority;
      break;
    case Action::SocdLast:
      p.socd = SocdMode::LastWin;
      break;
    case Action::SocdFirst:
      p.socd = SocdMode::FirstWin;
      break;
    case Action::Profile1:
    case Action::Profile2:
    case Action::Profile3:
    case Action::Profile4: {
      static_assert(kProfiles == 4, "Action::Profile1..4: um atalho por perfil");
      const uint8_t i = static_cast<uint8_t>(static_cast<uint8_t>(a) -
                                             static_cast<uint8_t>(Action::Profile1));
      if (cfg.profiles[i].enabled) cfg.active = i;  // desativado: pula
      break;
    }
    case Action::CycleDpad:
      p.dpad = static_cast<DpadMode>((static_cast<uint8_t>(p.dpad) + 1) %
                                     (static_cast<uint8_t>(kLastDpadMode) + 1));
      break;
    case Action::ToggleLock:
      cfg.lockMenu = true;  // desligar só por Action::Unlock
      break;
    case Action::Unlock:
      cfg.lockMenu = false;
      break;
    case Action::ShowStatus:
      break;
  }
  return cfg != before;
}
