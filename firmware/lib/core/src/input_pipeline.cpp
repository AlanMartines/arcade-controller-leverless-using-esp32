#include "input_pipeline.h"

#include "buttons.h"

void InputPipeline::begin(const Config& cfg) {
  socd_.setMode(effectiveSocd(cfg));
  activeSeen_ = cfg.active;
  fourWay_.reset();
  toggle_.reset();
  afterConfirm_ = 0;
}

void InputPipeline::configChanged(const Config& cfg) {
  if (socd_.mode() != effectiveSocd(cfg)) socd_.setMode(effectiveSocd(cfg));
  if (cfg.active != activeSeen_) {
    fourWay_.reset();
    activeSeen_ = cfg.active;
  }
}

void InputPipeline::game(uint32_t passed, const Config& cfg, bool blocked, bool capture, Frame& f) {
  const Profile& p = cfg.profile();
  uint32_t logical = applyLock(applyRemap(passed, p), cfg);
  // Acessibilidade (R2-P3.30): bloqueado (menu, camada, confirmação), nada
  // do "alternar" vai para o jogo; máscara 0 solta o que estava preso.
  logical = toggle_.apply(logical, blocked ? 0 : effectiveToggleMask(cfg));
  if (capture) logical |= btn::CAPTURE;  // só no modo Switch
  const uint32_t four = fourWay_.apply(logical);  // sempre: estado em dia (A-P3.2)
  if (p.fourWay) logical = four;
  f.logical = logical;
  f.output = socd_.apply(logical);
  f.gameBlocked = blocked;
}

InputPipeline::Frame InputPipeline::step(const Input& in, Config& cfg, Hooks& hooks) {
  Frame f;
  // Direções na orientação certa (alavanca de lado ou espelhada).
  f.oriented = applyOrientation(in.physical, cfg.orientation);
  const uint32_t stuck = applyOrientation(in.stuck, cfg.orientation);

  // Confirmação física: enquanto espera nada passa; o que ficou segurado
  // quando ela acabou sem executar só volta a valer depois de solto.
  if (in.confirmEnded) afterConfirm_ = f.oriented;
  afterConfirm_ &= f.oriented;
  const uint32_t input = in.confirmActive ? 0 : f.oriented & ~afterConfirm_;
  const uint32_t free = input & ~stuck;  // sem os presos (A-P2.1)

  // Menu do OLED: aberto, nada segue para o jogo.
  uint32_t afterMenu = free;
  bool menuBlocked = false;
  if (in.menuEnabled) {
    const bool wasOpen = menu_.isOpen();
    MenuCommand cmd = MenuCommand::None;
    if (in.lockSwitch && wasOpen) {
      menu_.forceClose(free, cmd);  // a chave de trava fechou: sai do menu
      afterMenu = 0;
    } else {
      afterMenu = menu_.process(free, in.nowUs, cfg, cmd);
    }
    menuBlocked = wasOpen || menu_.isOpen();
    hooks.afterMenu(cmd, !wasOpen && menu_.isOpen(), in.nowUs);
  }

  // Atalhos (camada S1+S2), com os botões físicos orientados.
  Action action = Action::None;
  uint32_t passed = hotkeys_.process(afterMenu, in.nowUs, cfg, action);
  if (action != Action::None) hooks.onAction(action, in.nowUs);
  const bool layer = hotkeys_.layerActive();
  // Os presos seguem para o jogo, a não ser que o jogo esteja bloqueado.
  if (!menuBlocked && !layer) passed |= input & stuck;

  hooks.beforeGame(in.nowUs);

  const bool blocked = menuBlocked || in.confirmActive || layer || menu_.isOpen();
  game(blocked ? 0 : passed, cfg, blocked, hotkeys_.captureHeld(), f);
  return f;
}

InputPipeline::Frame InputPipeline::stepWifi(uint32_t physical, bool confirmActive, const Config& cfg) {
  Frame f;
  f.oriented = applyOrientation(physical, cfg.orientation);
  // Durante a confirmação ("Segure Start") a saída é 0, como no modo jogo
  // (revisão, achado 6).
  game(confirmActive ? 0 : f.oriented, cfg, confirmActive, false, f);
  return f;
}
