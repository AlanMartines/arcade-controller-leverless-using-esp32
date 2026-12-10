// Cadeia de entrada do laço (A-P2.4): a ORDEM dos estágios fica aqui, em
// lib/core, testada no PC, e não mais só em src/main.cpp (onde havia uma
// segunda cópia, diferente, no modo Wi-Fi).
//
//   físico (sem trepidação) -> orientação -> confirmação física (nada passa;
//   segurados no fim ficam fora até soltar) -> menu do OLED -> atalhos
//   (camada S1+S2) -> [ganchos do firmware: comandos do PC, regras da trava]
//   -> remapeamento -> trava -> alternar -> Capture -> 4 direções -> SOCD
//
// Regras garantidas (testes de propriedade em test_pipeline):
//   - menu aberto, camada de atalhos ou confirmação => saída 0 (só o Capture
//     do Switch passa na camada);
//   - nunca direções opostas na saída, a não ser com o SOCD Bypass;
//   - com 4 direções, nunca diagonal;
//   - entrada presa (stuck_input.h, A-P2.1): os botões presos ficam FORA do
//     menu, dos atalhos e da confirmação (comparações exatas como "S1+S2
//     sozinhos" continuam funcionando), mas seguem para o jogo como sempre;
//   - o 4 direções acompanha as direções em toda varredura (A-P3.2): ao
//     religá-lo no mesmo perfil, nada de estado velho;
//   - na camada de atalhos o "alternar" solta o que estava preso (A-P3.1).
//
// Os efeitos (gravar, reiniciar, OLED, LED, USB) ficam no firmware, nos
// ganchos (Hooks), chamados no ponto certo da cadeia.
#pragma once

#include <stdint.h>

#include "config.h"
#include "fourway.h"
#include "hotkeys.h"
#include "menu.h"
#include "socd.h"
#include "toggle.h"

class InputPipeline {
 public:
  struct Hooks {
    virtual ~Hooks() = default;
    // Depois do menu (só com o menu habilitado): `cmd` pedido nesta volta e
    // se o menu acabou de abrir. O firmware executa o comando (pode
    // reiniciar) e confere a trava.
    virtual void afterMenu(MenuCommand cmd, bool opened, uint32_t nowUs) {
      (void)cmd;
      (void)opened;
      (void)nowUs;
    }
    // Atalho da camada (borda), já com a configuração atual. O firmware
    // aplica (applyAction) e avisa.
    virtual void onAction(Action a, uint32_t nowUs) {
      (void)a;
      (void)nowUs;
    }
    // Depois dos atalhos e antes do jogo: comandos do configurador, regras
    // da trava. Pode mudar a configuração.
    virtual void beforeGame(uint32_t nowUs) { (void)nowUs; }
  };

  struct Input {
    uint32_t physical = 0;      // botões físicos sem trepidação
    uint32_t stuck = 0;         // presos (StuckInputDetector::mask)
    uint32_t nowUs = 0;
    bool confirmActive = false;  // confirmação física em andamento
    bool confirmEnded = false;   // acabou nesta volta (sem executar)
    bool menuEnabled = false;    // há display: o menu existe
    bool lockSwitch = false;     // chave de trava fechada: o menu fecha
  };

  struct Frame {
    uint32_t oriented = 0;  // físicos com a orientação (OLED, histórico)
    uint32_t logical = 0;   // antes do SOCD (página do Wi-Fi)
    uint32_t output = 0;    // vai para o jogo
    bool gameBlocked = false;  // menu, camada ou confirmação
  };

  // No boot, com a configuração carregada.
  void begin(const Config& cfg);
  // A configuração mudou: SOCD novo (só se mudou, para não soltar uma
  // direção segurada) e 4 direções zerado se o perfil ativo trocou.
  void configChanged(const Config& cfg);

  // Uma volta do modo jogo. `cfg` pode mudar (menu, atalhos, ganchos).
  Frame step(const Input& in, Config& cfg, Hooks& hooks);
  // Uma volta do modo Wi-Fi (sem menu, atalhos nem Capture): só para a
  // página mostrar o que iria para o jogo.
  Frame stepWifi(uint32_t physical, bool confirmActive, const Config& cfg);

  Menu& menu() { return menu_; }
  const Menu& menu() const { return menu_; }
  Hotkeys& hotkeys() { return hotkeys_; }
  const Hotkeys& hotkeys() const { return hotkeys_; }
  SocdMode socdMode() const { return socd_.mode(); }

 private:
  // remapeamento -> trava -> alternar -> Capture -> 4 direções -> SOCD
  void game(uint32_t passed, const Config& cfg, bool blocked, bool capture, Frame& f);

  Menu menu_;
  Hotkeys hotkeys_;
  ToggleFilter toggle_;
  FourWayFilter fourWay_;
  SocdCleaner socd_;
  uint32_t afterConfirm_ = 0;  // segurados no fim da confirmação
  uint8_t activeSeen_ = 0;
};
