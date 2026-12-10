# Case: melhorias e variantes

Melhorias P3 de [pesquisa-melhorias.md](pesquisa-melhorias.md) e da rodada 2 ([pesquisa-melhorias-2026-12-r2.md](pesquisa-melhorias-2026-12-r2.md)) implementadas no gerador [case/gerar_case.py](../case/gerar_case.py). A origem de cada valor está nas Partes 5 e 6 de [pesquisa-case.md](pesquisa-case.md). Todos os números abaixo saem do gerador e das verificações automáticas. **Nada foi impresso nem montado. Nenhum item foi validado fisicamente.**

## O que entrou no case padrão

| Item | Como ficou |
|---|---|
| Nervuras sob o tampo | Grade de nervuras de 2 × 6 mm: 4 linhas em y com passo de 51,5 mm e 5 linhas em x com passo de 52,5 mm, cerca de 1,29 m de nervura no total. O gerador escolhe o passo, dentro da faixa `NERVURA_PASSO` (50–60 mm), que deixa as nervuras mais compridas. Cada nervura para a 0,5 mm do envelope do botão, que é o maior entre o rebaixo, a aba (limite das travas abertas) e o corpo. Também desvia dos ressaltos e do tubo da guia de luz. Trechos com menos de 10 mm são descartados |
| Rebaixo | Não mudou. A chapa na trava continua com 2,5 mm (o "piso de 1,5 mm" do P3 é a profundidade do rebaixo; ver a seção 24 da pesquisa). Como as nervuras couberam fora do envelope, não foi preciso reduzir o rebaixo |
| Lastro | Até três molduras de 2 mm de parede e 5,5 mm de altura sobre o fundo, em áreas sem botão em cima (não ocupam o espaço dos fios) e a 15 mm ou mais da antena da DevKit. No padrão cabem duas: chapa de aço de até **89 × 69 × 5 mm** (à direita, na frente) e de até **39,2 × 50,2 × 5 mm** (atrás, à esquerda; no arcade stick, 33,9 × 39 × 5 mm). O fundo de 2,4 mm fica inteiro. Aceita também moedas ou esferas de aço coladas com epóxi. Com as duas chapas, o case vai de ~735 g para ~1053 g. Cada versão na [tabela](#fixação-lastro-e-massa-por-versão) |
| Pés de TPU 95A | Peça separada [pes_tpu.stl](../case/saida/pes_tpu.stl) / `.3mf`: 4 pés com sapata de Ø16 × 3,6 mm (3 mm abaixo do fundo) e **haste em cogumelo**: haste de Ø3,3 mm no furo de 3,6 mm do fundo e cabeça de Ø4,8 mm com fenda de 1,2 mm, que trava 0,6 mm por lado sobre um ressalto de Ø8 × 1,6 mm por dentro. Não precisa de cola. O rebaixo raso da sapata (Ø16,6 × 0,6 mm) aceita pé adesivo de poliuretano de 10–16 mm. Os pés deslizam para longe das colunas dos fios dos botões quando preciso. Imprima com a sapata na mesa e 100 % de preenchimento. Calibre o furo no `teste_fixacao` |
| Peça de teste de fixação | [teste_fixacao.stl](../case/saida/teste_fixacao.stl) e [teste_fixacao_macho.stl](../case/saida/teste_fixacao_macho.stl): insertos M3 em 4,0 / 4,1 / 4,2 mm, furos-guia de M2 (1,6 / 1,7 / 1,8) e de M3 (2,4 / 2,5 / 2,6), alojamentos de ímã com +0,1 / +0,2 / +0,3 mm, furo do pé, furo de M3 passante com rebaixo da cabeça e caudas de andorinha com 0,15 / 0,20 / 0,25 mm de folga. Cada medida vai gravada em relevo. Roteiro no [case/README.md](../case/README.md#antes-de-imprimir-o-tampo) |
| Tampões | [tampao_24.stl](../case/saida/tampao_24.stl) e [tampao_30.stl](../case/saida/tampao_30.stl): disco de 27 / 34 mm sobre a face de cima e tubo de 24 / 30 mm com trava de 0,5 mm além do furo, que cabe no rebaixo das travas. Fecham um furo de botão sem uso (por exemplo, o UP de polegar no mixbox sem display) |
| Furos horizontais em gota | Todo furo redondo em parede vertical (parafusos do USB de painel, jacks, ímãs do apoio de palma) sai em gota, com ponta de 45° para cima. O relatório lista cada furo horizontal com a forma (`furos_horizontais`) |
| Antena | Verificação em planta: lastro a 15 mm ou mais da antena da DevKit; insertos, ímãs, jacks e chave a 10 mm ou mais (`antena` no relatório; no padrão, 57,4 e 62,8 mm) |
| 3MF | Agora o gerador grava o 3MF a partir da malha do STL, com vértices compartilhados e sem data dentro do arquivo. O 3MF antigo da peça de teste tinha 24 bordas abertas no texto em relevo |
| Guia de luz do LED de status | Tubo de Ø8,5 mm na face de baixo do tampo, até 3 mm acima da eletrônica, e bastão de Ø5 mm em PETG natural ([guia_luz.stl](../case/saida/guia_luz.stl)) com cabeça de Ø7 × 1 mm embutida na face de cima. A ponta fica 1 mm acima do LED RGB da DevKit. Detalhes abaixo |
| Massa e centro de gravidade | Bloco `massa` em todo `relatorio.json`. Detalhes abaixo |
| Gabarito da arte | `gabarito_arte.svg` no padrão e em cada variante que muda o tampo. Detalhes abaixo |
| Placa de expansão do projeto (opcional) | `--carrier-v2` monta a placa de [hardware/](../hardware/README.md) no lugar da placa de bornes pronta, com o USB-C na parede da frente. O padrão continua com a placa pronta. Detalhes abaixo |
| Layouts em JSON | As posições dos botões (e o Vewlix e os auxiliares do arcade stick) saíram do código para [case/layouts/](../case/layouts/). Detalhes em `--layout` |

## Variantes (por flag)

```bash
cd case
../.venv-cad/bin/python gerar_case.py                  # case padrão
../.venv-cad/bin/python gerar_case.py --variantes -j 4 # as 15 flags, uma por vez, as combinações e os layouts abaixo (40 gerações, 4 por vez)
../.venv-cad/bin/python gerar_case.py --duas-metades --acrilico --oled   # dá para combinar
../.venv-cad/bin/python gerar_case.py --help           # todas as flags e modos
```

Cada variante apaga a própria pasta e grava só as peças que muda, em STL e 3MF, dentro de `case/saida/variantes/<nome>/`. Cada uma tem o seu `relatorio.json`, com a lista das peças (`pecas_impressao`), das prévias (`previas`) e a origem da geração (`origem`: argumentos, sha256 do gerador e dos layouts, versão do CadQuery). Toda variante tem a `previa.png` da montagem e uma prévia a mais por aspecto que muda: `previa_tampo_cima`, `previa_tampo_baixo`, `previa_fundo`, `previa_placa` (carrier v2), `previa_usb_painel`, `previa_paredes`, `previa_tapete` e `previa_gabarito_alavanca`. O gerador para com erro se alguma verificação falhar; o `--variantes` roda todas e lista as que falharam no fim.

Flag desconhecida ou repetida, `--jacks` fora de 1 a 8 e as combinações sem sentido param antes de gerar qualquer peça (lista em [Combinações](#combinações)). Para conferir sem gerar nada que a saída versionada é a do gerador atual: `python3 case/conferir_saida.py`.

### LED de status visível (guia de luz)

- O LED RGB da DevKit (WS2812: GPIO48 no YD-ESP32-S3 e na DevKitC-1 v1.0, GPIO38 na v1.1) fica sobre a DevKit, uns 30 mm abaixo do tampo, com o case fechado. Sem nada, não dá para ver.
- **Onde fica o LED:** na DevKitC-1 v1.1, o [DXF oficial da Espressif](https://dl.espressif.com/dl/schematics/esp_idf/DXF_ESP32-S3-DevKitC-1_V1.1_20220429.dxf) põe o texto "RGB@IO38" e um componente de ~5 × 3,6 mm a ~29 mm da borda das USB-C, logo abaixo do módulo. Para o clone YD-ESP32-S3 (o da placa de expansão) não há desenho com a posição ([repositório VCC-GND](https://github.com/vcc-gnd/YD-ESP32-S3)). O desenho cotado do anúncio (fonte secundária, ±0,5 mm) põe o WS2812 na altura dos pinos 46/9 da fileira do 3V3: o gerador usa **19,5 mm da borda das USB-C e 8,2 mm da lateral do 3V3**, o mesmo ponto do modelo 3D. **Meça a sua placa** e ajuste `LED_DEVKIT`.
- O LED fica à esquerda, sobre a DevKit, numa área sem botão em cima (padrão: x = −1,3, y = −58,6 mm; arcade stick: x = −1,3, y = −82,4 mm). Com `--carrier-v2`, a DevKit vai para a faixa da frente e o LED também (x = 34,7, y = −146,1 mm). A posição sai de `posicao_led()`, a partir da DevKit sobre a placa.
- **Como é:** furo de 5,3 mm no tampo, rebaixo de 7,6 × 1 mm na face de cima e um tubo de parede de 1,6 mm por baixo, que para 3 mm acima da eletrônica (a parte mais baixa do tampo). O bastão ([guia_luz.stl](../case/saida/guia_luz.stl), Ø5 × 33,3 mm no padrão) desce até 1 mm acima do LED. Imprima em PETG natural ou transparente, de pé, com a cabeça na mesa e 100 % de preenchimento; um bastão de acrílico de 5 mm também serve (corte no comprimento do relatório). O bastão de 5 mm tolera uns 2 mm de erro na posição.
- **Com acrílico:** o bastão fica rente à face de cima do tampo e o LED aparece através do acrílico. A arte por baixo do acrílico precisa do furo, que já sai no gabarito da arte.
- Verificações: o bastão não toca a eletrônica, o tampo nem os botões; o tubo fica fora do espaço dos botões; a guia fica sobre a DevKit. O tubo também entra na lista do que os ímãs, as emendas das metades e o display evitam.

### Massa e centro de gravidade

Todo `relatorio.json` tem o bloco `massa`, com cada item em gramas, o total com e sem lastro e o centro de gravidade (x, y, z em mm, z a partir da face de cima do fundo).

- **Hipótese de impressão:** PETG a 1,27 g/cm³ (datasheets da M.G. Chemicals e da Push Plastic; outros fabricantes dão 1,23–1,25), 1,6 mm de casca (4 perímetros de 0,4 mm, 8 camadas de 0,2 mm em cima e embaixo) e 25 % de preenchimento. Pés de TPU e guia de luz a 100 %. Mude `CASCA_MM` e `PREENCHIMENTO` se imprimir diferente.
- **Componentes:** botões Sanwa OBSF-30 ~10 g e OBSF-24 ~7,4 g (Focus Attack e Newegg, secundário); JLF-TP-8YT 200 g (as lojas dão de 159 a 280 g); DevKit, placa de expansão, fios, insertos e parafusos estimados (`MASSA_G`). O lastro é a maior chapa de aço que cabe na moldura.
- **Referência:** o Hit Box Beast Box tem 1,7 kg, pelo fabricante. O 1,7 kg citado para o Hit Box Ultra não foi confirmado pelo fabricante.

<!-- tabela gerada: massas (case/tabelas_docs.py) -->
| Versão | Sem lastro | Com lastro | Centro de gravidade com lastro (x, y, z) |
|---|---|---|---|
| Padrão | 735 g | 1053 g | 88,8; −33,4; 20,9 mm (centro do contorno: 86,5; −26,0) |
| `--terminal-bandeira` | 713 g | 1031 g | 88,9; −33,5; 17,3 mm (centro do contorno: 86,5; −26,0) |
| `--alavanca` | 973 g | 1266 g | 83,9; −39,8; 23,6 mm (centro do contorno: 86,5; −32,0) |
| `--carrier-v2` | 860 g | 1125 g | 89,6; −58,3; 22,8 mm (centro do contorno: 86,5; −50,5) |
| `--alavanca --carrier-v2` | 985 g | 1096 g | 79,7; −36,2; 27,1 mm (centro do contorno: 86,5; −32,0) |
| `--tapete` | 801 g | 1119 g | 88,7; −33,0; 19,5 mm (centro do contorno: 86,5; −26,0) |
| `--layout compacto` | 679 g | 945 g | 83,2; −35,4; 21,3 mm (centro do contorno: 78,2; −31,0) |
<!-- fim da tabela gerada -->

O lastro é a soma das chapas de aço de 5 mm que cabem nas molduras. Mesmo com elas, o leverless fica mais leve que um Hit Box comercial (1,7 kg): faltariam uns 650 g, que não cabem no fundo sem engrossar o case. O bloco `apoio_na_mesa` dá a área de contato (804 mm² com os 4 pés; ~48 000 mm² com `--tapete`), a distância do centro de gravidade a cada pé e a margem até a borda do polígono de apoio (78,6 mm no padrão).

### Fixação, lastro e massa por versão

Gerada dos `relatorio.json` de cada pasta por `python3 case/tabelas_docs.py` (o teste `case/testes` confere que ela bate com os relatórios). Parafusos do tampo e insertos saem dos ressaltos que o gerador manteve (ele descarta os que colidem com botões, alavanca ou display); o arcade stick tem mais 4 insertos para a tampa do alçapão. A chapa de lastro é a maior que cabe em cada moldura (5 mm de espessura).

<!-- tabela gerada: fixacao (case/tabelas_docs.py) -->
| Versão | Parafusos do tampo | Insertos M3 (tampo + alçapão) | Chapas de lastro (máximo, mm) | Massa sem / com lastro |
|---|---|---|---|---|
| Padrão | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 735 / 1053 g |
| `--acrilico` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 824 / 1142 g |
| `--acrilico --alavanca --oled` | 5 × M3 × 8 por cima | 9 | 89 × 69 × 5 + 33,9 × 39 × 5 | 1084 / 1377 g |
| `--acrilico --oled` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 827 / 1145 g |
| `--acrilico --parafusos-por-baixo` | 6 × M3 × 12 por baixo | 6 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 826 / 1145 g |
| `--alavanca` | 5 × M3 × 8 por cima | 9 | 89 × 69 × 5 + 33,9 × 39 × 5 | 973 / 1266 g |
| `--alavanca --carrier-v2` | 6 × M3 × 8 por cima | 10 | 69 × 41 × 5 | 985 / 1096 g |
| `--alavanca --oled` | 5 × M3 × 8 por cima | 9 | 89 × 69 × 5 + 33,9 × 39 × 5 | 976 / 1269 g |
| `--alavanca --oled --chave-trava` | 5 × M3 × 8 por cima | 9 | 89 × 69 × 5 + 33,9 × 39 × 5 | 976 / 1269 g |
| `--alavanca --oled --parafusos-por-baixo` | 5 × M3 × 12 por baixo | 9 | 89 × 69 × 5 + 33,9 × 39 × 5 | 982 / 1275 g |
| `--apoio-palma` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 736 / 1055 g |
| `--bisel-frente` | 6 × M3 × 8 por cima | 6 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 729 / 1047 g |
| `--bisel-frente --apoio-palma` | 6 × M3 × 8 por cima | 6 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 730 / 1049 g |
| `--carrier-v2` | 7 × M3 × 8 por cima | 7 | 69 × 69 × 5 + 39,2 × 50,2 × 5 | 860 / 1125 g |
| `--carrier-v2 --parafusos-por-baixo` | 7 × M3 × 12 por baixo | 7 | 69 × 69 × 5 + 39,2 × 50,2 × 5 | 864 / 1128 g |
| `--chave-trava` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 735 / 1053 g |
| `--duas-metades` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 735 / 1053 g |
| `--duas-metades --chave-trava` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 735 / 1053 g |
| `--duas-metades --oled` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 737 / 1056 g |
| `--duas-metades --parafusos-por-baixo` | 6 × M3 × 12 por baixo | 6 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 736 / 1055 g |
| `--espacamento-31` | 7 × M3 × 8 por cima | 7 | 89 × 64,1 × 5 + 40 × 50,2 × 5 | 734 / 1037 g |
| `--jacks 4` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 734 / 1053 g |
| `--carrier-v2 --chave-trava --jacks 8` | 7 × M3 × 8 por cima | 7 | 69 × 69 × 5 + 39,2 × 50,2 × 5 | 860 / 1124 g |
| `--chave-trava --jacks 8` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 734 / 1053 g |
| `--lados-inclinados` | 7 × M3 × 8 por cima | 7 | 77,3 × 69 × 5 + 39,2 × 40 × 5 | 734 / 1005 g |
| `--layout compacto` | 7 × M3 × 8 por cima | 7 | 87 × 59,5 × 5 + 40 × 40,2 × 5 | 679 / 945 g |
| `--layout espelhado` | 7 × M3 × 8 por cima | 7 | 68,8 × 69 × 5 | 731 / 918 g |
| `--oled --layout espelhado` | 7 × M3 × 8 por cima | 7 | 68,8 × 69 × 5 | 734 / 920 g |
| `--layout mixbox` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 33,9 × 31 × 5 | 734 / 1016 g |
| `--oled --layout mixbox` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 33,9 × 31 × 5 | 736 / 1018 g |
| `--layout polegar_duplo` | 7 × M3 × 8 por cima | 7 | 64,2 × 69 × 5 + 40 × 50,2 × 5 | 735 / 988 g |
| `--oled` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 737 / 1056 g |
| `--oled --parafusos-por-baixo` | 6 × M3 × 12 por baixo | 6 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 740 / 1058 g |
| `--oled --terminal-bandeira --protecao-aux` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 719 / 1038 g |
| `--parafusos-por-baixo` | 6 × M3 × 12 por baixo | 6 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 736 / 1055 g |
| `--protecao-aux` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 739 / 1057 g |
| `--tapete` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 801 / 1119 g |
| `--terminal-bandeira` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 713 / 1031 g |
| `--terminal-bandeira --parafusos-por-baixo` | 6 × M3 × 12 por baixo | 6 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 715 / 1033 g |
| `--usb-painel` | 7 × M3 × 8 por cima | 7 | 89 × 69 × 5 + 39,2 × 50,2 × 5 | 736 / 1055 g |
| `--usb-painel --alavanca --oled` | 5 × M3 × 8 por cima | 9 | 89 × 69 × 5 + 33,9 × 39 × 5 | 978 / 1271 g |
<!-- fim da tabela gerada -->

### Gabarito da arte do tampo

`gabarito_arte.svg`, em escala 1:1 e em mm, no padrão ([saida/gabarito_arte.svg](../case/saida/gabarito_arte.svg)) e em cada variante que muda o tampo, incluindo o arcade stick e as com acrílico:

- linha de corte em preto: a face de cima do tampo sem o chanfro (244 × 196 mm no padrão) ou, com acrílico, o contorno do acrílico (a arte vai por baixo dele);
- **sangria de 3 mm** (vermelho tracejado), até onde a arte deve ir, e **zona segura de 3 mm** (azul tracejado), para texto e detalhes. O template da Hit Box também usa linha de sangria, mas a página não publica o valor; os 3 mm são escolha de projeto, o padrão comum de gráfica;
- furos: botões (24,3 / 30,3 mm), guia de luz, haste e parafusos M4 da alavanca, ímãs (com acrílico) e cabeças dos parafusos do tampo (sem acrílico). As cabeças junto da parede viram entalhe na borda;
- janela do display em verde, quando houver `--oled`, para recortar na arte.

O gerador para com erro se um furo de botão, LED, haste, ímã ou janela sair da linha de corte.

### `--terminal-bandeira`: terminal fêmea tipo bandeira e case mais baixo

- Com o terminal reto, o fio sai para baixo da aba e precisa de espaço para curvar: o padrão deixa 20 mm. O terminal **bandeira** (90°) recebe o fio de lado, na altura da aba. Com ele, `FOLGA_TERMINAIS` cai para **12 mm** (faixa de 10–12), e o case fica **8 mm mais baixo: 48,4 mm** sem os pés (era 56,4).
- **Que terminal comprar.** Os botões Sanwa OBSF e Seimitsu PS-14 têm aba de **2,8 × 0,5 mm (.110")** (revendedores; não há datasheet da Sanwa): use bandeira para 2,8 mm. Referência: TE [141352-1](https://www.te.com/en/product-141352-1.html) (FASTON 110, sem isolamento, 22–18 AWG, isolamento de 1,6–2,5 mm, 10,5 mm de comprimento), que a TE marca como "não disponível". Para aba de **4,8 mm (.187")**, o equivalente é o TE [1742087-1](https://www.te.com/en/product-1742087-1.html) (FASTON 187, sem isolamento, 22–18 AWG, isolamento de 1,52–2,8 mm, 11,3 mm de comprimento), também sem estoque na TE. Há bandeiras genéricas de 2,8 e 4,8 mm no varejo; confira as medidas abaixo no terminal comprado. Os dois são sem isolamento: use termorretrátil.
- **Envelope usado** (`TERMINAL_BANDEIRA`): 11,3 mm da aba à ponta do fio (o maior dos dois); caixa de contato com 6,5 mm de largura, 8 mm ao longo da aba e 2 mm além da ponta da aba; isolamento de 2,8 mm; aba a até 7 mm do centro do botão. Largura, caixa e ponta são **estimativas**: a TE não publica essas cotas na página.
- **Verificação de que cabe:**
  - na vertical, a caixa além da ponta mais duas camadas de fio de outros botões cruzando por baixo ocupam 7,6 mm dos 12 (sobram 4,4 mm);
  - na horizontal, para cada botão o gerador procura uma direção (de 8, a cada 45°) em que o terminal deitado não pega parede, ressalto, a placa de expansão com a faixa dos fios, o lastro, o display nem a guia de luz. A direção sai em `direcao_livre_graus` (0 = para a frente, 90 = para a direita); gire o botão no furo antes de encaixar. Todos os 17 têm direção livre;
  - o espaço dos fios sob cada botão continua sem material da base, como no padrão.
- A placa de expansão desce para suportes de **3 mm** (eram 7), ainda presa com M2 × 6 (o furo-guia é mais curto), porque, com 12 mm de folga, o corpo do RIGHT passaria sobre a faixa dos fios dos bornes nos suportes de 7 mm. As portas USB descem junto: a abertura da parede esquerda fica com o centro a 16,3 mm do fundo (era 20,3). Com `--carrier-v2`, a placa do projeto fica nos suportes de 7 mm: na faixa da frente, nenhum botão passa sobre ela.
- Sai em STL e 3MF: `base`, `tampo` e `guia_luz` (o bastão fica 4 mm mais curto: 29,3 mm). Combina com `--oled`, `--protecao-aux`, `--acrilico`, `--duas-metades`, `--usb-painel`, `--carrier-v2` e os layouts. **Não combina com `--alavanca`:** o corpo da JLF (34 mm abaixo da placa) e os insertos do alçapão pedem 43,3 mm por dentro, e com o terminal bandeira sobram 42 mm. O gerador para com erro.

### `--protecao-aux`: anel contra aperto acidental em S1, S2 e A1

- S1, S2 e A1 (Select, Start e Home) ganham um anel elevado em volta, para não serem apertados sem querer no meio da luta. Um Start acidental pode custar o round nas regras de torneio (o [EVO](https://evo.gg/rules/) pune pausa). **L3 e R3 ficam de fora**, porque são botões de jogo.
- O tampo imprime com a face de cima na mesa, então o anel não pode sair dele. Ele é uma peça à parte, [protecao_aux.stl](../case/saida/variantes/protecao_aux/protecao_aux.stl): uma arruela de 1 mm, presa sob a aba dos três botões, com o anel por cima. Como os três ficam a 32 mm um do outro, os anéis se juntam numa peça só. Imprima com a arruela na mesa, sem suporte.
- Medidas (escolha de projeto): anel de 29 mm por dentro (0,75 mm de folga em volta da aba de 27,5) e 33 mm por fora; topo a 5 mm do tampo. O êmbolo fica 1,8 mm acima do anel com Sanwa OBSF-24 e 0,5 mm com Seimitsu PS-14-D: dá para apertar de propósito com a ponta do dedo, mas não de raspão.
- Nesses três botões, o rebaixo das travas é mais fundo e deixa 2 mm de chapa impressa. Com a arruela, a trava pega 3 mm, dentro da faixa Sanwa/Seimitsu.
- **Verificação de distância:** o anel fica a pelo menos `FOLGA_ABAS_MIN` (1 mm) da aba de qualquer outro botão (menor: 1,75 mm, entre A1 e L3) e a 1 mm ou mais das cabeças dos parafusos e da borda da face de cima. O êmbolo não pode ficar abaixo do anel em nenhum modelo. A peça não pega o tampo nem os botões.
- Sai em STL e 3MF: `tampo` e `protecao_aux`. Combina com `--oled`, `--terminal-bandeira` e `--duas-metades`. **Não combina com `--alavanca`:** no arcade stick, a fileira dos auxiliares fica a ~13 mm da borda de trás, e o anel sairia da face de cima. **Nem com `--acrilico`:** os anéis juntos pediriam um recorte único no acrílico. No layout compacto (31 mm entre os auxiliares), o anel do A1 ficaria a 0,75 mm do L3, e o gerador para com erro.

### Inclinação: não feita

O padrão de torneio é plano (0°). Inclinar o case inteiro pede uma base em cunha, e com isso mudam a altura interna, a altura das USB-C, o lastro e quase todas as verificações. Inclinar só com pés mais altos atrás também não serve: 5° em 200 mm de profundidade dão 17,5 mm a mais nos pés de trás, que ficariam instáveis em TPU de Ø16 mm. O apoio de palma ficou como peça à parte (`--apoio-palma`, abaixo).

### `--layout <nome>`: hitbox, espelhado e compacto

As posições dos botões ficam em [case/layouts/](../case/layouts/), um JSON por layout: `botoes` (nome → [x, y, tamanho]), `contorno_mm` (x0, x1, y0, y1 do case) e `oled` (posição do display). O [hitbox.json](../case/layouts/hitbox.json) também guarda o arcade stick: centro da alavanca, Vewlix, auxiliares, profundidade do case e posição do display. Para criar outro, copie um JSON e rode `--layout <nome>`; o gerador verifica tudo igual. O preset Kitsune ficou de fora até haver medidas.

| Layout | O que é | Case |
|---|---|---|
| `hitbox` (padrão) | O de sempre | 248 × 200 mm |
| `espelhado` | Canhoto: o hitbox refletido da esquerda para a direita. As direções vão para a mão direita, com LEFT e RIGHT trocados de nome (o indicador continua no botão de dentro, mais baixo). Os botões de ataque vão para a esquerda, 1 mm à direita do reflexo exato, para o espaço dos fios do B2 livrar o suporte da placa. A placa de expansão fica no mesmo lugar (portas USB-C na parede esquerda). O display vai para o canto de trás à direita | 248 × 200 mm |
| `compacto` | Os mesmos 17 botões, com a fileira dos auxiliares 8 mm mais perto dos botões de jogo (y = 40) e 31 mm entre eles. Com 30 mm, os rebaixos das travas se tocariam e a malha do tampo sairia aberta. Menor folga entre um auxiliar e um botão de jogo: 1,85 mm (R3 e L1) | 231,5 × 190 mm |

- Sai em `saida/variantes/layout_<nome>/`, com `base`, `tampo` e o gabarito da arte. Combina com `--oled`, `--acrilico`, `--terminal-bandeira`, `--protecao-aux` e `--duas-metades` (se a emenda couber). **Não combina** com `--alavanca`, `--espacamento-31` nem `--lados-inclinados`, que partem do hitbox.
- O firmware não muda: o nome de cada botão continua ligado ao mesmo GPIO (docs/pinout.md). No espelhado, o esquema de ligação do padrão não vale: os fios mudam de comprimento.

### `--acrilico`: tampo de acrílico preso por ímãs

- Chapa de acrílico de 2 mm por cima do tampo impresso, com 231,4 × 232,4 mm e cantos de R6. Ela fica recuada o bastante para deixar as cabeças dos parafusos de fora, então dá para abrir o case sem tirar o acrílico.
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
- **Não combina com `--carrier-v2`:** o USB-C daquela placa já fica na parede da frente, a 1,2 mm da face interna, e não sobra lugar para o plugue de uma extensão. O gerador para com erro.

### `--duas-metades`: case em duas metades com cauda de andorinha

- O tampo é cortado em x = 14,5 mm, entre LEFT e DOWN. É o único lugar em que a linha de corte passa a mais de 2 mm de todos os furos de botão. A base é cortada em x = 74 mm, longe dos ressaltos, dos suportes, dos pés e do lastro. Como as emendas não ficam alinhadas, o case montado fica mais rígido.
- 3 caudas de andorinha por emenda (pescoço de 8 mm, cabeça de 12 mm, comprimento de 6 mm; escolha de projeto), com 0,2 mm de folga por lado. As do tampo atravessam a chapa inteira, longe dos rebaixos. As da base ficam no fundo.
- Peças: tampo 58 × 200 e 196 × 200 mm; base 117,5 × 200 e 136,5 × 200 mm. **Mesa mínima: 203 × 203 mm.** Com `--carrier-v2` o case tem 249 mm de fundo e a mesa mínima sobe para 252 mm (o corte é só em x). Para conferir na sua impressora, ajuste `MESA` e rode de novo: o gerador falha se alguma metade não couber.
- Verificado: as metades não se sobrepõem, cada uma é um sólido só, e a soma dos volumes bate com a peça inteira menos as folgas (36 mm³ na base, 60 mm³ no tampo). Cole as emendas (por exemplo, com cianoacrilato). Os parafusos do tampo prendem as duas metades: 2 parafusos na da esquerda, 5 na da direita.

### `--espacamento-31`: 31 mm entre centros

- Todo o layout é escalado a partir do LEFT, de 29 para 31 mm entre LEFT e DOWN (`PASSO_VARIANTE`; aceita de 30 a 31). O contorno do case e o layout padrão não mudam. Com `--carrier-v2`, a escala parte do ponto (x do LEFT, y do UP), para os botões não descerem sobre a placa da frente.
- A base também sai de novo, porque as posições dos ressaltos e a cavidade do lastro dependem da posição dos botões.
- Resultados completos em `case/saida/variantes/espacamento_31/relatorio.json`.
- Menor folga entre abas: 3,13 mm (era 1,16 mm). Nervuras com passo de 50 mm nas duas direções. Os ressaltos ficaram nos mesmos lugares. A moldura maior do lastro cai para 89 × 64,1 mm, porque o B1 desceu.

### `--lados-inclinados`: grupos das mãos girados em sentidos opostos

- O grupo da mão esquerda (LEFT, DOWN, RIGHT) gira **12° no sentido horário** e o da direita (B1–B4, R1, R2, L1, L2) gira **12° no anti-horário**, cada um em torno do próprio centro. A ideia é acompanhar o ângulo dos antebraços, que chegam ao controle vindo de fora para dentro, como no Bishop Maestro. O UP e a fileira de cima não mudam.
- O ângulo fica em `ANGULO_LADOS` e aceita de 0 a 15°. A faixa de 10–15° citada na pesquisa é estimativa **(não verificada)**; 12° é escolha de projeto. Vale imprimir só o tampo e testar com as mãos antes de imprimir a base.
- Depois do giro, o gerador desloca cada grupo o mínimo possível, em passos de 0,5 mm, para que a folga entre abas não fique menor que a do layout padrão (1,16 mm) e para que o espaço dos fios sob os botões não pegue os suportes da placa de expansão. Com 12°: esquerda +2,0 / +4,5 mm e direita +4,0 / −1,0 mm (x / y).
- A base também sai de novo: a cavidade do lastro cai para 77,3 × 69 mm, porque o B1 foi para a direita. Os ressaltos ficaram nos mesmos lugares.
- Combina com `--acrilico`, `--usb-painel` e `--espacamento-31`. **Não combina com `--duas-metades`:** com os grupos girados, nenhuma linha de corte passa a mais de 2 mm de todos os furos, e o gerador para com "não há lugar para a emenda das metades".
- Resultados completos em `case/saida/variantes/lados_inclinados/relatorio.json`.

### `--carrier-v2`: placa de expansão do projeto

O padrão usa a placa de bornes pronta, sem solda. Esta flag troca essa placa pela PCB do projeto ([hardware/README.md](../hardware/README.md)): 120 × 88 × 1,6 mm, 4 furos M3, 17 bornes de 2 vias e USB-C na própria placa.

- **Onde fica:** ela não cabe sob os botões (os conectores deles descem 20 mm abaixo do tampo), então vai para uma faixa na frente, com o USB-C encostado na parede da frente. O case ganha 49 mm de fundo: **248 × 249 mm** (o padrão tem 200). Com `--alavanca`, o case continua com 248 × 224 mm, porque a placa cabe na frente do corpo da alavanca.
- **Fixação:** 4 suportes de Ø7 × 7 mm com parafuso M3 × 8 auto-atarraxante (furo-guia de 2,5 mm), com 15 mm livres de cada lado para os fios dos bornes.
- **USB:** abertura de 13 × 9 mm na parede da frente; a boca do USB-C fica a 3,2 mm da face externa (centro a 10,2 mm do fundo). A DevKitC-1, que passa 1 mm da borda da placa, também cabe (portas a 0,38 mm da parede).
- **LED de status:** a guia de luz vai junto com a DevKit (x = 40,5, y = −140,6 mm no leverless).
- **Lastro:** a moldura da frente fica menor (chapa de até 69 × 69 × 5 mm, mais a de 39,2 × 50,2 × 5 mm atrás; no arcade stick, só uma de 69 × 41 × 5 mm), por causa da placa.
- **Arcade stick (`alavanca_carrier_v2`):** 6 parafusos no tampo (um a mais que no stick padrão); LED em x = 40,5, y = −109,5 mm. Massa e lastro na [tabela por versão](#fixação-lastro-e-massa-por-versão).
- **Conectores opcionais (v2.1/v2.2):** o case modela, com o plugue encaixado, o header Brook (J6; com o plugue do chicote, 26,1 mm acima do fundo, o ponto mais alto da placa, que passa a definir a altura da eletrônica), o PH de 4 vias (J8), o PH da trava (J7) e os jacks J30–J32. Na v2.2 os jacks ficam na borda do USB-C: a parede da frente ganha uma abertura só para os três (27,7 × 9 mm, à esquerda do USB-C), e o bico de cada jack entra na abertura, a 1,7 mm da face externa. A capa do plugue P2 que cabe nela é de até 8 mm, e o eixo do plugue a 2,5 mm da placa é **estimativa** (o KiCad não traz o modelo 3D do ST-005-G): confira no jack comprado. Se a placa voltar a ter a boca dos jacks virada para dentro (como na v2.1), o gerador avisa e manda usar `--jacks N`.
- **Plugue do J8:** a entrada do PH de 4 vias é lateral e virada para dentro do case. Com o plugue, ele ocupa parte do espaço dos fios sob o UP (no arcade stick, sob o B1). O gerador avisa (`avisos` no relatório) em vez de falhar, porque o J8 é opcional: se montar, passe os fios desse botão ao lado do plugue; ou deixe o J8 sem montar (L3 e R3 também têm borne).
- **Conferência com a placa:** as cotas da carrier ficam em [case/carrier_v2.py](../case/carrier_v2.py). `python3 case/conferir_carrier_case.py` compara cada uma (contorno, furos, pinos e redes dos bornes, JLF, EXP, USB-C, barras da DevKit e os opcionais) com o `hardware/leverless_carrier.kicad_pcb` e sai com erro se alguma divergir.
- **Verificações extras:** nenhum botão, com o espaço dos fios embaixo, sobre a placa e a faixa dos fios; USB-C na abertura da parede; portas da DevKitC-1 a 0,2 mm ou mais da parede.
- **Esquema de ligação:** sai em `saida/variantes/carrier_v2/esquema_ligacao.svg` (o [esquema_ligacao.svg](esquema_ligacao.svg) do padrão é o da placa pronta).
- **Combinações:** com `--terminal-bandeira`, a placa fica nos suportes de 7 mm. Com `--duas-metades`, a mesa mínima sobe para 252 mm, porque o corte é só em x. Com `--espacamento-31`, a escala parte de (x do LEFT, y do UP). Com `--chave-trava --jacks 8`, os jacks de painel ficam nas paredes (gerado no `--variantes`). **Não combina com `--usb-painel`:** o USB-C já fica na parede, e não sobra lugar para o plugue de uma extensão. **Nem com `--apoio-palma`:** o apoio encosta na parede da frente e taparia o USB-C. O gerador para com erro nos dois casos.
- Sai em STL e 3MF: `base` e `tampo`, mais o `gabarito_arte.svg` e o `esquema_ligacao.svg` (o bastão da guia de luz é o mesmo do padrão). Resultados em `case/saida/variantes/carrier_v2/relatorio.json` e `case/saida/variantes/alavanca_carrier_v2/`.

### `--alavanca`: arcade stick com Sanwa JLF e layout Vewlix

![Prévia do case com alavanca](../case/saida/variantes/alavanca/previa.png)

- **Layout:** alavanca à esquerda (centro da haste em x = 15,5, y = 0) e 8 botões de 30 mm no **Vewlix**, com as posições do DXF aberto [JasensCustoms/FightStickLayoutProject](https://github.com/JasensCustoms/FightStickLayoutProject), derivado do slagcoin: 36 mm entre colunas, fileiras a 39 mm, 59 mm da alavanca ao 1º botão. A ordem é a mesma do leverless: em cima B3 B4 R1 L1, embaixo B1 B2 R2 L2. Os auxiliares (24 mm) ficam numa fileira atrás, a 32 mm um do outro (escolha de projeto).
- **Case maior:** 248 × 224 mm (o padrão tem 200 mm de fundo). Vai 18 mm para a frente, para a placa de expansão ficar na frente do corpo da alavanca, e 6 mm para trás, para a fileira auxiliar não chegar perto demais dos botões de 30 mm. Altura igual à do padrão.
- **Placa da JLF girada 90°** (lado de 95 mm de frente para trás). Deitada, o canto dela cairia no furo do B1. O giro das direções do firmware acerta as direções.
- **Fixação por baixo do tampo:** furo de 24 mm para a haste e 4 furos M4 escareados (cabeça embutida na face de cima), alinhados com os rasgos dos cantos da placa. Por baixo, um rebaixo de 50 mm × 2 mm em volta da haste deixa a arruela de poeira correr entre a placa e o tampo. Em volta da placa não há aba nem nervura do tampo; os ressaltos e a placa de expansão ficam fora do espaço reservado para o corpo.
- **Folga entre abas:** o Vewlix tem pares de botões a 35,5 mm. Com a aba da Seimitsu (34,5 mm) a folga é 0,97 mm, por isso esta variante aceita 0,9 mm em vez de 1,0 mm. Com Sanwa sobra mais.
- **Altura da bola:** com o tampo de 4 mm, o topo da bola fica uns 65 mm acima do tampo (69 mm da placa ao topo da bola).
- **Altura de montagem** (`altura_montagem_mm` no relatório): do topo do painel (tampo, ou acrílico) até a base da bola. O [slagcoin](https://www.slagcoin.com/joystick/mounting_layering.html) dá 23–24 mm para Sanwa e Seimitsu; o gerador avisa (sem falhar) fora de 22–26 mm. Com os números do vendedor (69 mm da placa ao topo da bola de 35 mm) e 4 mm acima da placa, dá **30 mm, e o aviso aparece**. Outra loja dá 66,7 mm da placa ao topo da bola, o que daria 27,7 mm: meça a sua com a régua do gabarito.
  - **Para baixar a bola:** haste mais curta, ou mais chapa acima da placa, até `JLF_PAINEL_MAX` (5 mm com a haste comum). O acrílico de 2 mm já faz isso: no `acrilico_alavanca_oled` a altura cai para 29 mm.
  - Um rebaixo maior na face de baixo do tampo faz o contrário: a placa sobe e a bola sobe junto. Um espaçador entre a placa e o tampo desce a bola, mas soma chapa acima da placa e passa do `JLF_PAINEL_MAX`.
- **Alçapão no fundo para trocar o gate.** A JLF vem com a placa restritora GT-8F, que aceita o inserto octogonal GT-Y ([Focus Attack](https://focusattack.com/jlf-gt-y-octagonal-restrictor-plate-insert)). A versão silenciosa de fábrica é a JLF-TPRG-8AYT-SK, que não aceita troca de inserto. O gate fica embaixo do corpo da alavanca: o alçapão deixa trocá-lo sem abrir o tampo nem tirar a alavanca.
  - Abertura de 56 × 56 mm no fundo, sob a haste (centro 3 mm atrás dela, para o rebaixo ficar a mais de 2 mm da placa de expansão e dos fios), com rebaixo por baixo e tampa de 73,4 × 73,4 × 1,4 mm ([tampa_alcapao.stl](../case/saida/variantes/alavanca/tampa_alcapao.stl)), rente ao fundo. A tampa é presa por 4 parafusos M3 × 6 de cabeça abaulada em 4 insertos M3 (colocados por baixo, em ressaltos de 6,7 mm sobre o fundo). A cabeça fica 1,7 mm abaixo do fundo, e os pés de TPU têm 3 mm.
  - As medidas do gate e da base da JLF não foram encontradas: a abertura é escolha de projeto, menor que o corpo reservado (62 × 65 mm). Confira antes com a sua alavanca.
  - **Verificado:** o rebaixo da tampa fica a 2 mm ou mais da moldura do lastro (46,4 mm), dos pés (19 mm), dos ressaltos do tampo (32,7 mm), dos suportes da placa (15,7 mm), da placa com a faixa dos fios (2,3 mm) e das paredes (14 mm); os ressaltos dos insertos ficam abaixo do corpo da alavanca (6,7 contra 14,4 mm) e longe das nervuras do tampo (a partir de 44 mm); a tampa não pega a base nem os pés. Sai em todas as variantes com `--alavanca`.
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
  - O gabarito tem uma **régua de altura** de pé na borda: marcas a cada 5 mm a partir da face de cima (mais fundas a cada 10) e uma janela vazada de 22 a 26 mm. Com a JLF montada, a base da bola deve aparecer na janela. Imprima o gabarito com a face de **baixo** na mesa (régua para cima).

  ![Gabarito da alavanca com a régua](../case/saida/variantes/alavanca/previa_gabarito_alavanca.png)
- Sai em STL e 3MF: `base`, `tampo`, `gabarito_alavanca` e `tampa_alcapao`, mais o `gabarito_arte.svg`. Combina com `--oled`, `--acrilico`, `--usb-painel` e `--carrier-v2`. Não combina com `--terminal-bandeira` nem com `--protecao-aux` (veja a seção dele). **Não combina** com `--espacamento-31` nem `--lados-inclinados` (o Vewlix é fixo), nem com `--duas-metades`: o case de 248 × 224 mm já cabe numa mesa de 256 mm, e a alavanca e o Vewlix não deixam linha livre para a emenda. O gerador para com erro nessas.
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

### `--parafusos-por-baixo`: face de cima lisa

- **Como é:** cada fixação vira um pilar de Ø8 mm impresso junto com o tampo, com o inserto M3 na ponta. O pilar desce até um ressalto baixo da base (Ø10 × 6,2 mm, 0,4 mm de folga na junta), e um parafuso **M3 × 12 de cabeça abaulada (ISO 7380)** entra por baixo, por um furo passante com rebaixo de 6,5 × 2 mm no fundo. O engate no inserto é de 5 mm (mínimo de 4 mm, verificado). O tampo não tem furo nenhum em cima, e o gabarito da arte sai sem os furos dos parafusos.
- **Seis fixações (o padrão tem sete).** O pilar fica 0,5 mm longe da parede (no padrão, o ressalto encosta nela), e no canto da frente à esquerda ele cairia na faixa dos fios da placa de expansão. Os pilares dos cantos deslizam ao longo da parede lateral até o rebaixo da cabeça ficar a 1,4 mm ou mais do rebaixo dos pés.
- **Por que é flag e não padrão:** o pilar de ~43 mm em PETG ainda não foi impresso, e acertar 6 pilares nos ressaltos às cegas é mais difícil que o padrão. A BOM, o guia de montagem e o visualizador descrevem os 7 M3 × 8 por cima. Vale virar padrão depois de uma unidade impressa e montada. Referência: o Hit Box abre pelo fundo.
- Sai em STL e 3MF: `base` e `tampo`, com prévias do fundo e da face de baixo do tampo. Combina com `--oled`, `--alavanca`, `--acrilico`, `--duas-metades`, `--carrier-v2` e `--terminal-bandeira` (todas geradas no `--variantes`).
- Verificações extras: pilares sem tocar o espaço dos botões, a placa com a faixa dos fios, a eletrônica e a base; engate mínimo; distância aos pés e ao lastro.

### `--tapete`: tapete antiderrapante de TPU

- Tapete de **TPU 85A** de 1,2 mm com o contorno do fundo ([tapete_tpu.stl](../case/saida/variantes/tapete/tapete_tpu.stl)), no lugar dos pés: ele já tem as 4 hastes em cogumelo, que entram nos mesmos furos do fundo. A área de contato vai de 804 para ~48 000 mm². O case pesa ~66 g a mais (801 / 1119 g).
- Com `--parafusos-por-baixo`, o tapete tem furos para as cabeças dos parafusos (dá para abrir o case sem tirá-lo). Imprima com a face lisa na mesa, a 100 %.
- **Não combina com `--alavanca`:** as cabeças dos parafusos do alçapão ficam abaixo do fundo. O gerador para com erro.

### `--chave-trava`: chave física de trava (LOCK)

- Berço para uma chave deslizante **SS12D00** (SPDT, 2 mm de curso) na parede de trás, no primeiro lugar livre a partir da esquerda (padrão: x = −19,4 mm, centro a 35 mm do fundo). Rasgo de 4,1 × 2,1 mm para a alavanca e **"LOCK"** gravado 0,6 mm por fora, do lado em que a chave trava.
- **Ligação:** comum no GND, pino do lado do rótulo no **IO21** (pull-up interno). A tabela de pinos está em [pinout.md](pinout.md).
- **Medidas da chave são estimativa** (corpo de 8,6 × 3,6 × 3,5 mm e alavanca de 1,5 × 1,5 × 4 mm, de distribuidores): confira na chave comprada e ajuste `CHAVE_CORPO` e `CHAVE_ALAVANCA`.
- Sai em STL e 3MF: `base`, com a prévia das paredes. Verificado contra tampo, base, botões, eletrônica, faixa dos fios e espaço dos botões (0 mm³).

### `--jacks N`: entradas P2 para acessibilidade

- De 1 a 8 jacks P2 (3,5 mm) de painel, para chaves de contato seco (como no Xbox Adaptive Controller). Cada jack fica **em paralelo** com um botão, na ordem B1, B2, B3, B4, R1, R2, L1 e L2: a ponta (tip) vai no fio do GPIO do botão e a manga (sleeve) no GND.
- Furos de 6,2 mm em gota (rosca M6 dos jacks de painel comuns, **estimativa**), passo de 15 mm, centro a 35 mm do fundo, com espaço de 12 × 18 × 12 mm reservado para o corpo. Ocupa a parede da direita, depois a de trás e depois a da esquerda, desviando do USB, do display e da chave de trava. O número de cada jack vai gravado por fora.
- `--jacks 4`: parede da direita em y = −109, −94, −79 e −64 mm. A tabela completa (jack, botão, GPIO, parede, posição) sai em `jacks` no `relatorio.json` de [jacks_4/](../case/saida/variantes/jacks_4/) e [jacks_8_chave_trava/](../case/saida/variantes/jacks_8_chave_trava/).
- Em torneio, uma entrada a mais em paralelo pode contar como "dois mecanismos para o mesmo input": veja [acessibilidade.md](acessibilidade.md).

### `--bisel-frente`: borda da frente chanfrada

- Chanfro de **6 × 2,8 mm (~25°)** na borda da frente do tampo, onde os pulsos apoiam, com transição de 40 mm nas laterais e quinas da frente com raio de 12 mm (os cantos de trás continuam R6). Deixa 1,2 mm de borda sobre a parede da frente.
- **Não é 45°:** um bisel de 45° com 6 a 10 mm não cabe num tampo de 4 mm sem engrossar a parede. 25° é o maior que deixa a borda inteira.
- O ressalto do canto da frente acompanha a quina maior. O botão mais perto do bisel (UP) fica a 38,2 mm dele. O gabarito da arte usa a linha de corte nova (244 × 192 mm, com os cantos da frente arredondados).
- Sai em STL e 3MF: `base` e `tampo`.

### `--apoio-palma`: apoio de palma separado

- Duas metades ocas de **123,8 × 80 × 56,4 mm** (cabem na mesa), com nervuras por dentro e 4 pés de TPU cada (os mesmos do case). A face de cima fica no nível do tampo encostado no case e cai 2,5° para quem joga (54 mm atrás, 50,5 mm na frente).
- Presas por **8 ímãs de 10 × 3 mm**: 4 em bossas na parede da frente da base (alojamentos de Ø10,2 mm em gota, abertos por dentro) e 2 em cada metade, de frente para eles, com 0,5 mm de folga ao case. As metades não se prendem uma na outra.
- Imprima cada metade com a face de cima na mesa: o STL já sai girado 177,5°, com a face inclinada apoiada. ~347 g de PETG no par.
- Sai em STL e 3MF: `base`, `apoio_palma_esq` e `apoio_palma_dir`. **Não combina com `--duas-metades` nem com `--carrier-v2`** (o apoio taparia o USB-C da carrier, que sai pela parede da frente). Combina com `--bisel-frente` (gerado no `--variantes`).

### Layouts `mixbox` e `polegar_duplo`

- **`--layout mixbox`:** WASD na mão esquerda: LEFT, DOWN e RIGHT numa fileira reta (0, 29 e 58 mm) e o UP acima, entre LEFT e DOWN (14,5; 29). A fileira dos auxiliares sobe para y = 51. O lugar do UP de polegar fica livre e recebe o display com `--oled` (x = 73, y = −66). O lastro de trás muda de lugar (33,9 × 31 × 5 mm, a 19,1 mm da antena).
- **`--layout polegar_duplo`:** o R3 desce para a frente (108; −62), como segundo botão de polegar ao lado do UP, e a fileira dos auxiliares fica com S1, S2, A1 e L3. A moldura maior do lastro fica com 64,2 × 69 mm.
- O firmware não muda: cada nome continua no mesmo GPIO. As posições são escolha de projeto; confira o alcance com a peça de teste. O formato do JSON está em [case/README.md](../case/README.md#layouts).

## Combinações

O `--variantes` gera, além de cada flag sozinha, as combinações abaixo. As outras também funcionam pela linha de comando, menos estas, que o gerador recusa com a explicação antes de gerar qualquer peça (`recusa_combinacao` no gerador, com teste em `case/testes/`):

- `--alavanca` com `--espacamento-31`, `--lados-inclinados`, `--duas-metades`, `--terminal-bandeira`, `--protecao-aux`, `--tapete` ou `--layout` (veja a seção `--alavanca`);
- `--carrier-v2` com `--usb-painel` ou `--apoio-palma`;
- `--apoio-palma` com `--duas-metades`;
- `--layout` diferente de `hitbox` com `--espacamento-31` ou `--lados-inclinados`.

| Pasta | Flags | O que muda |
|---|---|---|
| `alavanca_oled` | `--alavanca --oled` | Display na frente, entre as mãos |
| `acrilico_oled` | `--acrilico --oled` | O acrílico cobre o display (veja abaixo) |
| `duas_metades_oled` | `--duas-metades --oled` | A emenda do tampo passa à direita do display (x = 14,5 mm); mesa mínima de 203 mm |
| `acrilico_alavanca_oled` | `--alavanca --acrilico --oled` | Arcade stick com acrílico (veja abaixo) |
| `usb_painel_alavanca_oled` | `--alavanca --usb-painel --oled` | Conector de painel na parede esquerda do arcade stick |
| `carrier_v2` | `--carrier-v2` | Placa do projeto na faixa da frente (sai junto com as flags sozinhas) |
| `alavanca_carrier_v2` | `--alavanca --carrier-v2` | Arcade stick com a placa do projeto (veja `--carrier-v2`) |
| `oled_terminal_bandeira_protecao_aux` | `--terminal-bandeira --protecao-aux --oled` | Leverless baixo, com anéis e display |
| `layout_espelhado`, `layout_compacto` | `--layout espelhado`, `--layout compacto` | Os outros dois layouts |
| `layout_espelhado_oled` | `--layout espelhado --oled` | Canhoto com o display no canto de trás à direita |
| `layout_mixbox`, `layout_polegar_duplo`, `layout_mixbox_oled` | `--layout mixbox`, `--layout polegar_duplo`, `--layout mixbox --oled` | Os layouts novos; no mixbox, o display vai no lugar do UP de polegar |
| `jacks_4` | `--jacks 4` | 4 jacks na parede da direita |
| `jacks_8_chave_trava` | `--jacks 8 --chave-trava` | 8 jacks na parede da direita e a chave de trava na de trás |
| `alavanca_oled_chave_trava` | `--alavanca --chave-trava --oled` | Arcade stick com trava |
| `oled_parafusos_por_baixo`, `alavanca_oled_parafusos_por_baixo`, `acrilico_parafusos_por_baixo`, `duas_metades_parafusos_por_baixo`, `carrier_v2_parafusos_por_baixo`, `terminal_bandeira_parafusos_por_baixo` | `--parafusos-por-baixo` com `--oled`, `--alavanca --oled`, `--acrilico`, `--duas-metades`, `--carrier-v2` e `--terminal-bandeira` | Parafusos por baixo em cada família de case |
| `bisel_frente_apoio_palma` | `--bisel-frente --apoio-palma` | Borda chanfrada com o apoio de palma |
| `duas_metades_chave_trava` | `--duas-metades --chave-trava` | A emenda da base desvia do berço da chave |
| `jacks_8_carrier_v2_chave_trava` | `--carrier-v2 --chave-trava --jacks 8` | Placa do projeto com a trava e os 8 jacks de painel |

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
- portas USB da DevKit na abertura da parede esquerda (ou, com `--usb-painel`, a distância entre a parede e a porta); com `--carrier-v2`, nenhum botão (com o espaço dos fios embaixo) sobre a placa, USB-C na abertura da parede da frente e portas da DevKitC-1 a 0,2 mm ou mais da parede;
- envelope dos botões (travas e corpo) livre de material do tampo; espaço dos fios sob cada botão livre de material da base;
- chapa da trava dentro da faixa de 2,0–3,0 mm; passo das nervuras dentro de 50–60 mm;
- todos os STL e 3MF exportados são malhas fechadas (estanques), com orientação consistente e volume positivo;
- acrílico: 8 ímãs posicionados (longe da alavanca e do display), menor ponte ≥ 0,8 mm e borda ≥ 2 mm, incluindo o furo da haste;
- duas metades: sem sobreposição, um sólido por peça, cabem na mesa; a emenda do tampo não cruza o display;
- guia de luz: não toca a eletrônica, o tampo nem os botões, e o tubo fica fora do espaço dos botões;
- terminal bandeira: cabe na vertical e tem direção livre em cada botão; proteção dos auxiliares: distância às outras abas, aos parafusos e à borda, e êmbolo acima do anel;
- alçapão: distância ao lastro, pés, ressaltos, suportes e paredes; ressaltos abaixo da alavanca; tampa sem interferência;
- gabarito da arte: furos dentro da linha de corte. A altura de montagem da alavanca só gera aviso;
- antena: lastro a 15 mm ou mais e peças pequenas de metal a 10 mm ou mais, em planta;
- furos horizontais: nenhum redondo (todos em gota ou retangulares, de ponte curta);
- pés: haste do comprimento do furo, sapata abaixo do fundo, longe das colunas dos fios e, com `--parafusos-por-baixo`, longe do rebaixo das cabeças;
- parafusos por baixo, bisel, chave, jacks e apoio de palma: interferência zero e distâncias mínimas de cada um (ver as seções acima); a emenda das duas metades desvia do berço da chave e dos jacks;
- tampo e eletrônica: a folga é medida parte a parte, só sobre a planta de cada parte e sem o tubo da guia de luz (`folga_eletronica_ao_tampo_mm`, com o valor de cada parte; mínimo de 1 mm). O tubo da guia é medido à parte (`folga_eletronica_ao_tubo_da_guia_mm`, mínimo de 3 mm);
- carrier v2: os conectores opcionais com o plugue fora do tampo, da base e do espaço dos botões; abertura dos jacks longe do USB-C, dos ressaltos e das quinas; cotas iguais às do `.kicad_pcb` (`case/conferir_carrier_case.py`, fora do gerador).

## Recomendações de impressão

- **Material: PETG** no tampo, na base e nas metades; **ASA ou ABS** (em impressora fechada) se o controle for ficar no carro ou no sol. PLA não é recomendado, porque amolece a cerca de 59 °C. TPU 95A nos pés e TPU 85A no tapete. Ver a [seção 25 da pesquisa](pesquisa-case.md#25-material-por-uso-e-temperatura-do-inserto-r2-p233).
- **Insertos:** ferro de solda a +10 °C acima da temperatura de impressão do material.
- **Contra empenamento:** use brim de 5–8 mm na base e no tampo, que são peças grandes e planas. Os cantos do case já são arredondados (R6). Também ajudam a mesa limpa, sem ventilação forte nas primeiras camadas, e não tirar a peça da mesa enquanto estiver quente.
- **Tampo:** com a face de cima na mesa (nervuras para cima), sem suporte. Use 4 a 5 perímetros e 25 % ou mais de preenchimento.
- **Base:** com o fundo na mesa, sem suporte.
- **Pés:** com a sapata na mesa e 100 % de preenchimento.
- **Metades:** imprima uma peça de cada vez. Teste o encaixe das caudas antes de colar.
- Imprima primeiro a peça de teste ([teste_encaixe.stl](../case/saida/teste_encaixe.stl)) e a de fixação ([teste_fixacao.stl](../case/saida/teste_fixacao.stl)). O furo de 24,3 com chapa de 3,0 também serve para conferir a trava em chapa mais grossa.
