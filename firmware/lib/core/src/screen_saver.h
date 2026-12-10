// Protetor de tela do OLED (lógica de tempo; o desenho fica em src/oled.cpp).
//  - apaga depois de Config::oledSleepMin minutos sem mudança nos botões
//    (0 = nunca) ou enquanto o USB está suspenso;
//  - o aperto que acorda a tela vai para o jogo normalmente (nada é engolido);
//  - a origem do desenho anda 0..3 px a cada acordar e a cada minuto, para
//    não marcar o OLED.
#pragma once

#include <stdint.h>

class ScreenSaver {
 public:
  static constexpr uint32_t kShiftEveryUs = 60000000;  // 1 min
  static constexpr uint8_t kMaxShift = 4;               // 0..3 px

  // `buttons`: máscara física (qualquer mudança conta como atividade).
  void update(uint32_t buttons, bool usbSuspended, uint8_t sleepMin, uint32_t nowUs);

  bool asleep() const { return asleep_; }
  uint8_t shift() const { return shift_; }  // deslocamento horizontal em px
  // Muda quando acorda, dorme ou desloca (para redesenhar).
  uint32_t revision() const { return revision_; }

 private:
  bool started_ = false;
  bool asleep_ = false;
  uint32_t prev_ = 0;
  uint32_t lastActivityUs_ = 0, lastShiftUs_ = 0;
  uint8_t shift_ = 0;
  uint32_t revision_ = 0;
};
