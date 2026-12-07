// Configuração escolhida segurando botões ao conectar o cabo USB.
//
//   S1 (Select) + ←   D-pad (padrão)
//   S1 (Select) + ↓   Analógico esquerdo
//   S1 (Select) + →   Analógico direito
//   S2 (Start)  + ↑   SOCD Cima prioritário (padrão, Hitbox)
//   S2 (Start)  + ←   SOCD Neutro
//   S2 (Start)  + →   SOCD Última direção vence
//
// A escolha fica salva na flash e vale até ser trocada de novo.
#pragma once

#include <stdint.h>

#include "report.h"
#include "socd.h"

struct Config {
  SocdMode socd = SocdMode::UpPriority;
  DpadMode dpad = DpadMode::Dpad;

  bool operator==(const Config& o) const {
    return socd == o.socd && dpad == o.dpad;
  }
};

// `held`: máscara crua dos botões segurados no boot. Altera `cfg` conforme a
// tabela acima e devolve true se algo mudou. Exige o modificador e exatamente
// uma direção, para evitar trocas acidentais.
bool applyBootCombo(uint32_t held, Config& cfg);

// Valida valores lidos da flash (podem estar corrompidos ou ser de outra versão).
bool isValid(const Config& cfg);
