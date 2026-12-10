// GERADO de case/layouts/*.json por firmware/web/test/e2e/overlay-treino.test.mjs
// (ATUALIZAR_LAYOUTS=1 node --test test/e2e/overlay-treino.test.mjs, de firmware/web).
// Não edite à mão. mm no plano do tampo, origem no centro do LEFT, x para a
// direita, y para trás; formato em case/README.md#layouts.
export const LAYOUTS = {
 "compacto": {
  "nome": "compacto",
  "descricao": "Mesmos 17 botões do hitbox num case menor: fileira dos auxiliares 8 mm mais perto dos botões de jogo e com 31 mm entre centros (com 30 os rebaixos das travas se tocariam), case 16,5 mm mais estreito (à direita) e 10 mm mais raso (atrás). Escolha de projeto: confira o alcance das mãos antes de imprimir.",
  "contorno_mm": [
   -37.5,
   194,
   -126,
   64
  ],
  "botoes": {
   "LEFT": [
    0,
    0,
    24
   ],
   "DOWN": [
    29,
    0,
    24
   ],
   "RIGHT": [
    55.5,
    -11.5,
    24
   ],
   "B3": [
    90.5,
    0,
    24
   ],
   "B4": [
    117,
    11.5,
    24
   ],
   "R1": [
    146,
    11.5,
    24
   ],
   "L1": [
    175,
    11.5,
    24
   ],
   "B1": [
    85,
    -31,
    24
   ],
   "B2": [
    111.5,
    -19.5,
    24
   ],
   "R2": [
    140.5,
    -19.5,
    24
   ],
   "L2": [
    169.5,
    -19.5,
    24
   ],
   "UP": [
    73,
    -64.5,
    30
   ],
   "S1": [
    44,
    40,
    24
   ],
   "S2": [
    75,
    40,
    24
   ],
   "A1": [
    106,
    40,
    24
   ],
   "L3": [
    137,
    40,
    24
   ],
   "R3": [
    168,
    40,
    24
   ]
  },
  "oled": [
   -5,
   44
  ]
 },
 "espelhado": {
  "nome": "espelhado",
  "descricao": "Hit Box espelhado (canhoto): o mesmo layout refletido da esquerda para a direita. As direções vão para a mão direita (LEFT e RIGHT trocam de nome, para o indicador continuar no botão de dentro, mais baixo) e os botões de ataque para a esquerda. A placa de expansão fica no mesmo lugar (portas USB-C na parede esquerda). O display vai para o canto de trás à direita. O grupo de ataque fica 1 mm à direita do reflexo exato, para o espaço dos fios do B2 livrar o suporte da placa.",
  "contorno_mm": [
   -37.5,
   210.5,
   -126,
   74
  ],
  "botoes": {
   "RIGHT": [
    173,
    0,
    24
   ],
   "DOWN": [
    144,
    0,
    24
   ],
   "LEFT": [
    117.5,
    -11.5,
    24
   ],
   "B3": [
    83.5,
    0,
    24
   ],
   "B4": [
    57,
    11.5,
    24
   ],
   "R1": [
    28,
    11.5,
    24
   ],
   "L1": [
    -1,
    11.5,
    24
   ],
   "B1": [
    89,
    -31,
    24
   ],
   "B2": [
    62.5,
    -19.5,
    24
   ],
   "R2": [
    33.5,
    -19.5,
    24
   ],
   "L2": [
    4.5,
    -19.5,
    24
   ],
   "UP": [
    100,
    -64.5,
    30
   ],
   "S1": [
    133,
    48,
    24
   ],
   "S2": [
    101,
    48,
    24
   ],
   "A1": [
    69,
    48,
    24
   ],
   "L3": [
    37,
    48,
    24
   ],
   "R3": [
    5,
    48,
    24
   ]
  },
  "oled": [
   178,
   44
  ]
 },
 "hitbox": {
  "nome": "hitbox",
  "descricao": "Formato Hit Box: 3 direções em linha (RIGHT mais baixo), mão direita em 2 fileiras escalonadas, UP para o polegar, auxiliares numa fileira no topo. Passo de ~29 mm entre botões de 24 mm (F500/Flatbox, ver docs/pesquisa-case.md). Também guarda o layout do arcade stick (--alavanca).",
  "contorno_mm": [
   -37.5,
   210.5,
   -126,
   74
  ],
  "botoes": {
   "LEFT": [
    0,
    0,
    24
   ],
   "DOWN": [
    29,
    0,
    24
   ],
   "RIGHT": [
    55.5,
    -11.5,
    24
   ],
   "B3": [
    90.5,
    0,
    24
   ],
   "B4": [
    117,
    11.5,
    24
   ],
   "R1": [
    146,
    11.5,
    24
   ],
   "L1": [
    175,
    11.5,
    24
   ],
   "B1": [
    85,
    -31,
    24
   ],
   "B2": [
    111.5,
    -19.5,
    24
   ],
   "R2": [
    140.5,
    -19.5,
    24
   ],
   "L2": [
    169.5,
    -19.5,
    24
   ],
   "UP": [
    73,
    -64.5,
    30
   ],
   "S1": [
    40,
    48,
    24
   ],
   "S2": [
    72,
    48,
    24
   ],
   "A1": [
    104,
    48,
    24
   ],
   "L3": [
    136,
    48,
    24
   ],
   "R3": [
    168,
    48,
    24
   ]
  },
  "oled": [
   -5,
   44
  ],
  "alavanca": {
   "descricao": "Sanwa JLF à esquerda + Vewlix de 8 botões de 30 mm (DXF aberto JasensCustoms/FightStickLayoutProject, derivado do slagcoin), relativo ao centro da haste; auxiliares de 24 mm numa fileira atrás (escolha de projeto).",
   "centro": [
    15.5,
    0
   ],
   "y0": -144,
   "y1": 80,
   "vewlix": {
    "B3": [
     66,
     10
    ],
    "B4": [
     99,
     24
    ],
    "R1": [
     135,
     24
    ],
    "L1": [
     171,
     24
    ],
    "B1": [
     59,
     -28
    ],
    "B2": [
     92,
     -15
    ],
    "R2": [
     128,
     -15
    ],
    "L2": [
     164,
     -15
    ]
   },
   "auxiliares": {
    "S1": [
     60,
     61
    ],
    "S2": [
     92,
     61
    ],
    "A1": [
     124,
     61
    ],
    "L3": [
     156,
     61
    ],
    "R3": [
     188,
     61
    ]
   },
   "oled": [
    75,
    -85
   ]
  }
 },
 "mixbox": {
  "nome": "mixbox",
  "descricao": "Mixbox (WASD): as direções da mão esquerda como num teclado, LEFT/DOWN/RIGHT numa fileira reta (A S D) e o UP acima, entre LEFT e DOWN (W), com 24 mm. A mão direita e os auxiliares ficam como no hitbox; o lugar do UP de polegar fica livre e recebe o display com --oled. O firmware não muda (cada nome continua no mesmo GPIO). Escolha de projeto a partir de thearcadestick.com/mixbox: confira o alcance antes de imprimir.",
  "contorno_mm": [
   -37.5,
   210.5,
   -126,
   74
  ],
  "botoes": {
   "LEFT": [
    0,
    0,
    24
   ],
   "DOWN": [
    29,
    0,
    24
   ],
   "RIGHT": [
    58,
    0,
    24
   ],
   "UP": [
    14.5,
    29,
    24
   ],
   "B3": [
    90.5,
    0,
    24
   ],
   "B4": [
    117,
    11.5,
    24
   ],
   "R1": [
    146,
    11.5,
    24
   ],
   "L1": [
    175,
    11.5,
    24
   ],
   "B1": [
    85,
    -31,
    24
   ],
   "B2": [
    111.5,
    -19.5,
    24
   ],
   "R2": [
    140.5,
    -19.5,
    24
   ],
   "L2": [
    169.5,
    -19.5,
    24
   ],
   "S1": [
    44,
    51,
    24
   ],
   "S2": [
    76,
    51,
    24
   ],
   "A1": [
    108,
    51,
    24
   ],
   "L3": [
    140,
    51,
    24
   ],
   "R3": [
    172,
    51,
    24
   ]
  },
  "oled": [
   73,
   -66
  ]
 },
 "polegar_duplo": {
  "nome": "polegar_duplo",
  "descricao": "Hitbox com dois botões de polegar: o UP (30 mm) para o polegar esquerdo, como no hitbox, e o R3 (24 mm) desce da fileira dos auxiliares para o polegar direito, ao lado do UP. Remapeie o R3 no configurador (por exemplo, para um segundo UP ou para um ataque). O firmware não muda. Escolha de projeto: confira o alcance antes de imprimir.",
  "contorno_mm": [
   -37.5,
   210.5,
   -126,
   74
  ],
  "botoes": {
   "LEFT": [
    0,
    0,
    24
   ],
   "DOWN": [
    29,
    0,
    24
   ],
   "RIGHT": [
    55.5,
    -11.5,
    24
   ],
   "B3": [
    90.5,
    0,
    24
   ],
   "B4": [
    117,
    11.5,
    24
   ],
   "R1": [
    146,
    11.5,
    24
   ],
   "L1": [
    175,
    11.5,
    24
   ],
   "B1": [
    85,
    -31,
    24
   ],
   "B2": [
    111.5,
    -19.5,
    24
   ],
   "R2": [
    140.5,
    -19.5,
    24
   ],
   "L2": [
    169.5,
    -19.5,
    24
   ],
   "UP": [
    73,
    -64.5,
    30
   ],
   "R3": [
    108,
    -62,
    24
   ],
   "S1": [
    56,
    48,
    24
   ],
   "S2": [
    88,
    48,
    24
   ],
   "A1": [
    120,
    48,
    24
   ],
   "L3": [
    152,
    48,
    24
   ]
  },
  "oled": [
   -5,
   44
  ]
 }
};
