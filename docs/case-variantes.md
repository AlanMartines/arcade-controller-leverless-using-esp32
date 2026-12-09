# Case: melhorias P3 e variantes

Melhorias P3 de [pesquisa-melhorias.md](pesquisa-melhorias.md) implementadas no gerador [case/gerar_case.py](../case/gerar_case.py). A origem de cada valor está na Parte 5 de [pesquisa-case.md](pesquisa-case.md). Todos os números abaixo saem do gerador e das verificações automáticas. **Nada foi impresso nem montado. Nenhum item foi validado fisicamente.**

## O que entrou no case padrão

| Item | Como ficou |
|---|---|
| Nervuras sob o tampo | Grade de nervuras de 2 × 6 mm: 4 linhas em y com passo de 51,5 mm e 5 linhas em x com passo de 52,5 mm, cerca de 1,29 m de nervura no total. O gerador escolhe o passo, dentro da faixa `NERVURA_PASSO` (50–60 mm), que deixa as nervuras mais compridas. Cada nervura para a 0,5 mm do envelope do botão, que é o maior entre o rebaixo, a aba (limite das travas abertas) e o corpo. Também desvia dos ressaltos. Trechos com menos de 10 mm são descartados |
| Rebaixo | Não mudou. A chapa na trava continua com 2,5 mm (o "piso de 1,5 mm" do P3 é a profundidade do rebaixo; ver a seção 24 da pesquisa). Como as nervuras couberam fora do envelope, não foi preciso reduzir o rebaixo |
| Lastro | Moldura de 2 mm de parede e 3,5 mm de altura sobre o fundo, à direita e na frente, numa área sem botão em cima (não ocupa o espaço dos fios). O fundo de 2,4 mm fica inteiro. Aceita chapa de aço de até 89 × 69 × 3 mm, ou moedas. Prenda com fita dupla-face ou cola |
| Pés de TPU 95A | Peça separada [pes_tpu.stl](../case/saida/pes_tpu.stl) / `.3mf`: 4 pés com sapata de Ø16 × 3 mm e pino de Ø11,7 × 0,7 mm, que entra no rebaixo de Ø12 × 1 mm dos cantos da base. Os mesmos rebaixos ainda aceitam pé de borracha de 10–12 mm. Imprima com a sapata na mesa. Se o pino ficar folgado, cole com cola de cianoacrilato |
| 3MF | Agora o gerador grava o 3MF a partir da malha do STL, com vértices compartilhados e sem data dentro do arquivo. O 3MF antigo da peça de teste tinha 24 bordas abertas no texto em relevo |

## Variantes (por flag)

```bash
cd case
../.venv-cad/bin/python gerar_case.py                  # case padrão
../.venv-cad/bin/python gerar_case.py --variantes      # as 7 variantes, uma por vez, e as combinações abaixo
../.venv-cad/bin/python gerar_case.py --duas-metades --acrilico --oled   # dá para combinar
```

Cada variante grava só as peças que muda, em STL e 3MF, dentro de `case/saida/variantes/<nome>/`. Cada uma tem o seu `relatorio.json` e uma prévia em PNG. O gerador para com erro se alguma verificação falhar.

### `--acrilico`: tampo de acrílico preso por ímãs

- Chapa de acrílico de 2 mm por cima do tampo impresso, com 231,4 × 183,4 mm e cantos de R6. Ela fica recuada o bastante para deixar as cabeças dos parafusos de fora, então dá para abrir o case sem tirar o acrílico.
- Os furos têm a aba do botão + 0,2 mm (27,7 / 34,7 mm). O acrílico passa por cima dos botões montados, e a arte pode ser trocada sem tirar os botões. Os botões continuam presos na chapa impressa de 2,5 mm.
- A menor ponte de acrílico entre dois furos é de **0,96 mm** (B3–B2). É frágil: corte a laser e manuseie com cuidado. O mínimo aceito é `ACRILICO_PONTE_MIN` = 0,8 mm.
- 8 ímãs de 10 × 3 mm em alojamentos de Ø10,2 × 4,2 mm no tampo impresso, abertos na face de cima. Cada alojamento tem uma bossa por baixo, que deixa 2 mm de fundo. A profundidade inclui 1 mm para um disco de aço colado sob o acrílico na posição marcada (`IMA_CONTRAPARTE_ESP`, escolha de projeto: ajuste à arruela ou ao disco comprado).
- O gerador escolhe as posições dos ímãs num anel junto da borda do acrílico (4 cantos e 4 meios de lado). Cada uma desliza até um ponto livre de rebaixo, parafuso e de outro ímã.
- Gabarito de corte em escala 1:1 e em mm: [gabarito_acrilico.dxf](../case/saida/variantes/acrilico/gabarito_acrilico.dxf) (camada `CORTE`; os ímãs ficam na camada `MARCACAO_IMAS`, que não é para cortar) e [gabarito_acrilico.svg](../case/saida/variantes/acrilico/gabarito_acrilico.svg) (vermelho = corte, azul tracejado = ímã). A origem fica no canto inferior esquerdo do acrílico.
- Altura total com o acrílico: 58,4 mm (sem os pés).

### `--usb-painel`: conector USB-C de painel

- Substitui a abertura das portas da DevKit por uma abertura de 10,8 × 9 mm na parede esquerda (y = 15 mm, mesma altura da abertura atual), com 2 furos de Ø3,2 mm a 18 mm. As medidas seguem a extensão de painel da SparkFun (2 × M3 a 18 mm). **Confira no conector comprado** e ajuste `PAINEL_USB_PARAFUSOS` e `PAINEL_USB_Y`.
- Alívio de tensão: coluna no fundo, 14 mm atrás da parede, com um túnel de 4,4 × 1,9 mm para uma abraçadeira. O cabo apoia no topo da coluna, na altura da borda de baixo da abertura, e a abraçadeira prende o cabo na coluna.
- **Atenção:** entre a face interna da parede e a porta da DevKit sobram só 13,8 mm. O plugue de dentro da extensão precisa ser em L (90°) ou bem curto. Meça antes de comprar.

### `--duas-metades`: case em duas metades com cauda de andorinha

- O tampo é cortado em x = 14,5 mm, entre LEFT e DOWN. É o único lugar em que a linha de corte passa a mais de 2 mm de todos os furos de botão. A base é cortada em x = 74 mm, longe dos ressaltos, dos suportes, dos pés e do lastro. Como as emendas não ficam alinhadas, o case montado fica mais rígido.
- 3 caudas de andorinha por emenda (pescoço de 8 mm, cabeça de 12 mm, comprimento de 6 mm; escolha de projeto), com 0,2 mm de folga por lado. As do tampo atravessam a chapa inteira, longe dos rebaixos. As da base ficam no fundo.
- Peças: tampo 58 × 200 e 196 × 200 mm; base 117,5 × 200 e 136,5 × 200 mm. **Mesa mínima: 203 × 203 mm.** Para conferir na sua impressora, ajuste `MESA` e rode de novo: o gerador falha se alguma metade não couber.
- Verificado: as metades não se sobrepõem, cada uma é um sólido só, e a soma dos volumes bate com a peça inteira menos as folgas (36 mm³ na base, 60 mm³ no tampo). Cole as emendas (por exemplo, com cianoacrilato). Os parafusos do tampo prendem as duas metades: 2 parafusos na da esquerda, 5 na da direita.

### `--espacamento-31`: 31 mm entre centros

- Todo o layout é escalado a partir do LEFT, de 29 para 31 mm entre LEFT e DOWN (`PASSO_VARIANTE`; aceita de 30 a 31). O contorno do case e o layout padrão não mudam.
- A base também sai de novo, porque as posições dos ressaltos e a cavidade do lastro dependem da posição dos botões.
- Resultados completos em `case/saida/variantes/espacamento_31/relatorio.json`.
- Menor folga entre abas: 3,13 mm (era 1,16 mm). Nervuras com passo de 50 mm nas duas direções. Os ressaltos ficaram nos mesmos lugares. A cavidade do lastro cai para 89 × 64,1 mm, porque o B1 desceu.

### `--lados-inclinados`: grupos das mãos girados em sentidos opostos

- O grupo da mão esquerda (LEFT, DOWN, RIGHT) gira **12° no sentido horário** e o da direita (B1–B4, R1, R2, L1, L2) gira **12° no anti-horário**, cada um em torno do próprio centro. A ideia é acompanhar o ângulo dos antebraços, que chegam ao controle vindo de fora para dentro, como no Bishop Maestro. O UP e a fileira de cima não mudam.
- O ângulo fica em `ANGULO_LADOS` e aceita de 0 a 15°. A faixa de 10–15° citada na pesquisa é estimativa **(não verificada)**; 12° é escolha de projeto. Vale imprimir só o tampo e testar com as mãos antes de imprimir a base.
- Depois do giro, o gerador desloca cada grupo o mínimo possível, em passos de 0,5 mm, para que a folga entre abas não fique menor que a do layout padrão (1,16 mm) e para que o espaço dos fios sob os botões não pegue os suportes da placa de expansão. Com 12°: esquerda +2,0 / +4,5 mm e direita +4,0 / −1,0 mm (x / y).
- A base também sai de novo: a cavidade do lastro cai para 77,3 × 69 mm, porque o B1 foi para a direita. Os ressaltos ficaram nos mesmos lugares.
- Combina com `--acrilico`, `--usb-painel` e `--espacamento-31`. **Não combina com `--duas-metades`:** com os grupos girados, nenhuma linha de corte passa a mais de 2 mm de todos os furos, e o gerador para com "não há lugar para a emenda das metades".
- Resultados completos em `case/saida/variantes/lados_inclinados/relatorio.json`.

### `--alavanca`: arcade stick com Sanwa JLF e layout Vewlix

![Prévia do case com alavanca](../case/saida/variantes/alavanca/previa.png)

- **Layout:** alavanca à esquerda (centro da haste em x = 15,5, y = 0) e 8 botões de 30 mm no **Vewlix**, com as posições do DXF aberto [JasensCustoms/FightStickLayoutProject](https://github.com/JasensCustoms/FightStickLayoutProject), derivado do slagcoin: 36 mm entre colunas, fileiras a 39 mm, 59 mm da alavanca ao 1º botão. A ordem é a mesma do leverless: em cima B3 B4 R1 L1, embaixo B1 B2 R2 L2. Os auxiliares (24 mm) ficam numa fileira atrás, a 32 mm um do outro (escolha de projeto).
- **Case maior:** 248 × 224 mm (o padrão tem 200 mm de fundo). Vai 18 mm para a frente, para a placa de expansão ficar na frente do corpo da alavanca, e 6 mm para trás, para a fileira auxiliar não chegar perto demais dos botões de 30 mm. Altura igual à do padrão.
- **Placa da JLF girada 90°** (lado de 95 mm de frente para trás). Deitada, o canto dela cairia no furo do B1. O giro das direções do firmware acerta as direções.
- **Fixação por baixo do tampo:** furo de 24 mm para a haste e 4 furos M4 escareados (cabeça embutida na face de cima), alinhados com os rasgos dos cantos da placa. Por baixo, um rebaixo de 50 mm × 2 mm em volta da haste deixa a arruela de poeira correr entre a placa e o tampo. Em volta da placa não há aba nem nervura do tampo; os ressaltos e a placa de expansão ficam fora do espaço reservado para o corpo.
- **Folga entre abas:** o Vewlix tem pares de botões a 35,5 mm. Com a aba da Seimitsu (34,5 mm) a folga é 0,97 mm, por isso esta variante aceita 0,9 mm em vez de 1,0 mm. Com Sanwa sobra mais.
- **Altura da bola:** com o tampo de 4 mm, o topo da bola fica uns 65 mm acima do tampo (69 mm da placa ao topo da bola).
- **Medidas da JLF, com a origem de cada uma.** A Sanwa não publica desenho; os números vêm dos desenhos do vendedor da JLF-TP-8YT no Mercado Livre, que não são oficiais:

  | Medida | Valor usado | Origem |
  |---|---|---|
  | Placa | 54 × 95 × 1,6 mm | Desenho da placa: 54 × 95 (outro desenho dá 53 e 1,5 de chapa) |
  | Rasgos de fixação | 82,5 × 40 mm entre centros, centrados na haste; rasgos de 7,8 × 5,2 mm; parafuso M4 | Desenho da placa (no lado curto, a soma das cotas 6,5 + 20 + 10 + 10 + 6,5 dá 53, não 54: os rasgos de 5,2 mm absorvem a diferença) |
  | Furo da haste na placa | 21,3 mm; no tampo, 24 mm | Desenho da placa; tampo pelo slagcoin |
  | Corpo abaixo da placa | 62 × 65 × 34 mm reservados (65 no sentido do lado de 95) | Desenhos do vendedor: 65 e 62 de largura, 34 de profundidade |
  | Bola e haste | bola de 35 mm, 34 mm de haste aparente, 69 mm da placa ao topo | Desenho do vendedor (o outro diz 70 e 105 no total) |
  | Arruela de poeira | rebaixo de 50 × 2 mm no tampo | **Estimativa**: arruelas de 31 mm (com capa no eixo) e 38 mm (sem capa), 1,6 mm de espessura, mais o curso da haste |
  | Tampo acima da placa | até 5 mm com a haste comum | Fontes divergem; o tampo tem 4 mm |

- **Imprima primeiro o `gabarito_alavanca`**: um pedaço do tampo, na espessura real, com o furo da haste, os 4 furos M4 e o rebaixo da arruela. Prenda a sua JLF nele e confira a furação, se a placa encosta e a altura da bola. Se algo não bater, corrija `JLF_FUROS`, `JLF_PLACA` ou `JLF_CORPO` no gerador e gere de novo.
- Sai em STL e 3MF: `base`, `tampo` e `gabarito_alavanca`. Combina com `--oled`, `--acrilico` e `--usb-painel`. **Não combina** com `--espacamento-31` nem `--lados-inclinados` (o Vewlix é fixo), nem com `--duas-metades`: o case de 248 × 224 mm já cabe numa mesa de 256 mm, e a alavanca e o Vewlix não deixam linha livre para a emenda. O gerador para com erro nessas.
- Resultados completos em `case/saida/variantes/alavanca/relatorio.json`.
- **Modelo 3D:** [`visualizador/?versao=alavanca`](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/?versao=alavanca), gerado por `gerar_case.py --so-web --alavanca` (grava `docs/visualizador/arcade_stick.glb.gz`; os modelos do site são gerados com `--oled`).

### `--oled`: janela e fixação do display OLED

![Prévia do case com o display](../case/saida/variantes/oled/previa.png)

- Display **0,96" SSD1306 128×64 I²C** de 4 pinos, preso por baixo do tampo atrás de uma janela de 24,3 × 13,8 mm (área visível de 23,74 × 13,2 mm, mais 0,3 mm de folga), com chanfro de 1,5 mm na face de cima para ver de lado.
- **Posição:** no leverless, no canto de trás à esquerda (centro da placa do módulo em x = −5, y = 44), na área livre entre a parede, o S1 e o LEFT. Com `--alavanca`, na frente, entre as mãos (x = 75, y = −85), porque o canto de trás é da placa da alavanca. Os pinos ficam para trás, para o texto ficar de pé para quem joga.
- **Fixação:** 4 pinos de 3,4 mm e 2 mm de altura saem da face de baixo do tampo; o vidro encosta no tampo entre eles, e 4 parafusos M2 × 5 auto-atarraxantes prendem a placa do módulo nos furos piloto de 1,6 mm. Não há aba nem nervura do tampo na área do módulo, e os ressaltos ficam longe dela.
- **Medidas, com a origem:**

  | Medida | Valor usado | Origem |
  |---|---|---|
  | Placa do módulo | 27,5 × 27,8 × 1,6 mm | Desenho do módulo |
  | Vidro | 26,7 × 19,26 mm, a 4,5 mm da borda dos pinos | Desenho do módulo |
  | Área visível | 23,74 × 13,204 mm, a 5,6 mm da borda dos pinos, centrada no outro sentido | Desenho do módulo |
  | Furos de fixação | 23,5 × 23,8 mm entre centros, M2 | **Estimativa** (comum nesses módulos; o desenho não cota) |
  | Vidro acima da placa | 2 mm (altura dos pinos do tampo) | **Estimativa** |
  | Espaço abaixo da placa | 20 mm reservados | Barra de pinos e fios |

- **Imprima primeiro o `gabarito_oled`**: um pedaço do tampo, na espessura real, com a janela e os 4 pinos. Confira a furação e se a área visível fica no meio da janela. Se não bater, corrija `OLED_FUROS`, `OLED_VIDRO_ALT` ou `OLED_POSICAO` no gerador.
- Sai em STL e 3MF: `base`, `tampo` e `gabarito_oled` (os ressaltos podem mudar de lugar, por isso a base vai junto). Combina com todas as outras flags.
- Verificações extras: o espaço do módulo não pode tocar a base, o tampo, a placa de expansão e os fios, o espaço sob os botões, os botões e a alavanca.
- Resultados em `case/saida/variantes/oled/relatorio.json` e `case/saida/variantes/alavanca_oled/relatorio.json`. Os modelos do [visualizador 3D](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/) mostram o display.

## Combinações

O `--variantes` gera, além de cada flag sozinha, as combinações abaixo. As outras também funcionam pela linha de comando, menos as recusadas na seção `--alavanca`.

| Pasta | Flags | O que muda |
|---|---|---|
| `alavanca_oled` | `--alavanca --oled` | Display na frente, entre as mãos |
| `acrilico_oled` | `--acrilico --oled` | O acrílico cobre o display (veja abaixo) |
| `duas_metades_oled` | `--duas-metades --oled` | A emenda do tampo passa à direita do display (x = 14,5 mm); mesa mínima de 203 mm |
| `acrilico_alavanca_oled` | `--alavanca --acrilico --oled` | Arcade stick com acrílico (veja abaixo) |
| `usb_painel_alavanca_oled` | `--alavanca --usb-painel --oled` | Conector de painel na parede esquerda do arcade stick |

**Display sob o acrílico.** O acrílico fica inteiro sobre o display, que aparece através dele e fica protegido. Se houver arte impressa entre o tampo e o acrílico, recorte nela a área visível: ela está no gabarito, na camada `MARCACAO_DISPLAY` do DXF e no retângulo verde tracejado do SVG (não é para cortar o acrílico). Os ímãs desviam da placa do módulo.

**Arcade stick com acrílico.** Furos do tamanho da aba não cabem no Vewlix: sobraria uma ponte de 0,77 mm entre B1 e B2. Por isso o acrílico segue o padrão dos sticks comerciais:

- o acrílico tem o furo do botão (30,3 / 24,3 mm) e a aba apoia nele (menor ponte: 5,17 mm);
- a trava pega 1 mm de tampo impresso + 2 mm de acrílico, 3,0 mm no total, dentro da faixa Sanwa/Seimitsu. O rebaixo das travas no tampo fica com 3 mm de fundo. Confira com o furo de 24,3 e chapa de 3,0 da peça de teste;
- o acrílico vai até o chanfro (244 × 220 mm) e cobre as cabeças dos parafusos, que ficam embutidas no rebaixo de 2 mm. Para abrir o case, tire o acrílico, que só está preso pelos ímãs;
- o furo da haste no acrílico tem 24,2 mm, e a arruela de poeira fica por cima dele;
- a placa da JLF entra 1 mm no tampo, para que tampo + acrílico acima dela não passem de 5 mm (haste comum). A bola fica 64 mm acima do acrílico;
- o gabarito do acrílico sai em [acrilico_alavanca_oled/](../case/saida/variantes/acrilico_alavanca_oled/).

## Verificações automáticas

Rodam a cada geração, no padrão e em cada variante. Todas passaram:

- interferência zero entre botões, tampo, base, pés, acrílico, eletrônica e a faixa dos fios dos bornes;
- envelope dos botões (travas e corpo) livre de material do tampo; espaço dos fios sob cada botão livre de material da base;
- chapa da trava dentro da faixa de 2,0–3,0 mm; passo das nervuras dentro de 50–60 mm;
- todos os STL e 3MF exportados são malhas fechadas (estanques), com orientação consistente e volume positivo;
- acrílico: 8 ímãs posicionados (longe da alavanca e do display), menor ponte ≥ 0,8 mm e borda ≥ 2 mm, incluindo o furo da haste;
- duas metades: sem sobreposição, um sólido por peça, cabem na mesa; a emenda do tampo não cruza o display.

## Recomendações de impressão

- **Material: PETG** no tampo, na base e nas metades. PLA não é recomendado, porque amolece a cerca de 59 °C. TPU 95A só nos pés.
- **Contra empenamento:** use brim de 5–8 mm na base e no tampo, que são peças grandes e planas. Os cantos do case já são arredondados (R6). Também ajudam a mesa limpa, sem ventilação forte nas primeiras camadas, e não tirar a peça da mesa enquanto estiver quente.
- **Tampo:** com a face de cima na mesa (nervuras para cima), sem suporte. Use 4 a 5 perímetros e 25 % ou mais de preenchimento.
- **Base:** com o fundo na mesa, sem suporte.
- **Pés:** com a sapata na mesa e 100 % de preenchimento.
- **Metades:** imprima uma peça de cada vez. Teste o encaixe das caudas antes de colar.
- Imprima primeiro a peça de teste ([teste_encaixe.stl](../case/saida/teste_encaixe.stl)). O furo de 24,3 com chapa de 3,0 também serve para conferir a trava em chapa mais grossa.
