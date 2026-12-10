# Case impresso em 3D

Tampo e base para os 17 botões **japoneses de encaixe** (1 × 30 mm no UP, 16 × 24 mm), a placa de expansão de bornes pronta (MRD076A, sem solda) e a DevKit ESP32-S3 (clone YD-ESP32-S3). A placa de expansão do projeto ([../hardware/](../hardware/README.md), carrier v2) é opcional: use `--carrier-v2`. Modelo paramétrico em CadQuery: tudo sai de [gerar_case.py](gerar_case.py).

![Montagem](saida/previa_montagem.png)

![Montagem vista de frente](saida/previa_montagem_frente.png)

**[Ver em 3D no navegador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/)** (gira, dá zoom e abre o tampo).

Cores só de exemplo: direcionais brancos, ataque vermelhos, auxiliares amarelos. O tampo tem chanfro de 2 mm na borda de cima, e a base de 1,2 mm na de baixo. Os dois imprimem sem suporte.

## Peças

| Peça | Arquivos | Medidas | Como imprimir |
|------|----------|---------|---------------|
| Tampo | [tampo.stl](saida/tampo.stl), `.3mf`, `.step` | 248 × 200 mm; chapa de 4 mm, 28,8 mm com o tubo da guia de luz | Face de cima **virada para a mesa** (nervuras e tubo para cima), sem suporte, brim de 5–8 mm |
| Base | [base.stl](saida/base.stl), `.3mf`, `.step` | 248 × 200 × 52,4 mm | Fundo na mesa, sem suporte, brim de 5–8 mm (a abertura USB é uma ponte de 27 mm) |
| Pés (4) | [pes_tpu.stl](saida/pes_tpu.stl), `.3mf` | Sapata Ø16 × 3,6 mm com haste em cogumelo | **TPU 95A**, sapata na mesa, 100 % de preenchimento |
| Peça de teste de fixação | [teste_fixacao.stl](saida/teste_fixacao.stl), `.3mf`, `.step`, e [teste_fixacao_macho.stl](saida/teste_fixacao_macho.stl) | Placa com insertos, furos-guia, ímãs, furo do pé e caudas de andorinha | Face lisa na mesa. **Imprima junto com a peça de teste** |
| Tampões (opcionais) | [tampao_24.stl](saida/tampao_24.stl), [tampao_30.stl](saida/tampao_30.stl), `.3mf` | Disco de 27 / 34 mm com tubo de 24 / 30 mm | Tampa um furo de botão que ficar sem uso. Disco na mesa |
| Peça de teste | [teste_encaixe.stl](saida/teste_encaixe.stl), `.3mf`, `.step` | 112 × 94 × 4,6 mm | Face lisa na mesa. **Imprima esta primeiro** |
| Guia de luz do LED | [guia_luz.stl](saida/guia_luz.stl), `.3mf` | Ø5 × 33,3 mm, cabeça Ø7 × 1 | **PETG natural ou transparente**, cabeça na mesa, 100 % de preenchimento (ou um bastão de acrílico de 5 mm) |
| Gabarito da arte | [gabarito_arte.svg](saida/gabarito_arte.svg) | 244 × 196 mm (linha de corte) | Para a arte impressa do tampo, em escala 1:1 (veja abaixo) |
| Montagem (só para ver) | [montagem_visualizacao.stl](saida/montagem_visualizacao.stl), [montagem_web.glb](saida/montagem_web.glb) (colorido, para a web), `montagem.glb`, `montagem.step` | — | Não imprimir: botões e eletrônica simplificados |

No GitHub, clique num `.stl` para girar o modelo no navegador.

| Tampo visto de cima | Tampo visto de baixo |
|---|---|
| ![](saida/previa_tampo_cima.png) | ![](saida/previa_tampo_baixo.png) |

| Base com a placa de expansão | Peça de teste (vista de baixo) |
|---|---|
| ![](saida/previa_base.png) | ![](saida/previa_teste_encaixe.png) |

| Peça de teste de fixação | Tampões |
|---|---|
| ![](saida/previa_teste_fixacao.png) | ![](saida/previa_tampao.png) |

## Montagem

1. Encaixe os botões no tampo, de cima para baixo, até as travas estalarem.
2. Coloque 7 insertos M3 nos ressaltos da base. Use o ferro de solda a **+10 °C acima da temperatura de impressão do material** (Prusa; no PETG, ~245 °C) e deixe o inserto descer pelo próprio peso, sem forçar. Treine antes nos furos da peça de teste de fixação.
3. Encaixe a DevKit na placa de expansão (par interno de barramentos, USB-C para o lado dos bornes `GND/5V`) e parafuse a placa nos 4 suportes com M2 × 6 auto-atarraxante, com as portas USB-C viradas para a abertura.
4. Ligue os fios dos botões (terminal fêmea para aba de 2,8 × 0,5 mm do lado do botão, por exemplo o TE 170048-2; fio solto apertado no borne do GPIO; GND em cadeia até um borne `GND`). Ver [../docs/wiring.md](../docs/wiring.md) e o [esquema](../docs/esquema_ligacao.svg).
5. Encaixe a aba do tampo por dentro das paredes e feche com 7 parafusos M3 × 8 de cabeça abaulada.
6. Empurre a haste de cada pé de TPU pelo furo de 3,6 mm do fundo até a cabeça em cogumelo passar e travar por dentro (a fenda deixa a cabeça encolher). Não precisa de cola. No lugar dos pés de TPU, servem pés adesivos de poliuretano de 10 a 16 mm (tipo 3M Bumpon) no rebaixo raso da sapata.
7. Opcional: lastro. O fundo tem duas molduras de 5,5 mm de altura: uma para chapa de até 89 × 69 mm (à direita, na frente) e outra de até 39,2 × 50,2 mm (atrás, à esquerda). No arcade stick (`--alavanca`), a segunda é de até 33,9 × 39 mm. Cole nelas chapas de aço de 5 mm (uma por moldura), ou esferas de aço com epóxi. Com as duas chapas, o case passa de ~735 g para ~1053 g. As medidas de cada versão estão em `lastro` no `relatorio.json` e na tabela de [case-variantes.md](../docs/case-variantes.md#fixação-lastro-e-massa-por-versão).
8. Encaixe a guia de luz pelo furo de 5,3 mm do tampo, de cima para baixo, até a cabeça assentar no rebaixo. A ponta fica 1 mm acima do LED RGB da DevKit.

**LED de status visível.** O LED RGB da DevKit (GPIO48 no YD-ESP32-S3; GPIO38 na DevKitC-1 v1.1) fica 30 mm abaixo do tampo, dentro do case fechado. Um tubo sai da face de baixo do tampo até 3 mm acima da eletrônica, e o bastão de PETG natural leva a luz até a face de cima. Com o tampo de acrílico, o LED aparece através do acrílico (o gabarito da arte tem o furo dele). **A posição do LED no YD-ESP32-S3 vem do desenho cotado do anúncio** (centro a ~19,5 mm da borda das USB-C e ~8,2 mm da lateral da fileira do 3V3), não de um desenho do fabricante. Meça a sua placa e ajuste `LED_DEVKIT` antes de imprimir o tampo. O bastão de 5 mm tolera uns 2 mm de erro.

**Com a placa do projeto (`--carrier-v2`).** A carrier v2 (120 × 88 mm) não cabe sob os botões: os conectores deles descem 20 mm abaixo do tampo e bateriam nos bornes. Na variante, ela fica na faixa da frente, com o USB-C dela na parede da frente, e o case passa a ter 248 × 249 mm (ainda cabe na mesa de 256). O case modela também os conectores opcionais da v2.1/v2.2 com o plugue encaixado: Brook (J6, o mais alto: 26,1 mm acima do fundo), PH de 4 vias (J8), trava (J7) e os jacks J30–J32, que na v2.2 ficam na borda do USB-C e ganham uma abertura na parede da frente. As cotas da placa ficam em [carrier_v2.py](carrier_v2.py), e o [conferir_carrier_case.py](conferir_carrier_case.py) compara cada uma com o `hardware/leverless_carrier.kicad_pcb`. Ver [../docs/case-variantes.md](../docs/case-variantes.md#--carrier-v2-placa-de-expansão-do-projeto).

**Gabarito da arte.** [gabarito_arte.svg](saida/gabarito_arte.svg) em escala 1:1 e em mm: linha de corte em preto (a face de cima do tampo, sem o chanfro), sangria de 3 mm em vermelho tracejado (a arte vai até ela) e zona segura de 3 mm em azul tracejado (texto e detalhes dentro dela). Os furos são os dos botões (24,3 / 30,3 mm), o da guia de luz e as cabeças dos parafusos (as que ficam junto da parede viram entalhe na borda). As variantes com acrílico e a do arcade stick têm o seu gabarito, com o contorno do acrílico e a janela do display quando houver.

## Material

| Material | Quando usar | Observação |
|---|---|---|
| **PETG** (padrão) | Uso em casa e em eventos | Amolece a 68–76 °C |
| **ASA ou ABS** | Se o controle for ficar no carro, no sol ou viajar em clima quente | Só em impressora fechada. Aguenta ~95–100 °C |
| **PLA** | Não recomendado | Amolece a ~59 °C, e os ressaltos com inserto cedem |
| **TPU 95A** (pés) / **TPU 85A** (`--tapete`) | Só no que toca a mesa | 100 % de preenchimento |

**Carro fechado ao sol:** o painel chega, em média, a ~69 °C. É o limite do PETG: o tampo pode empenar e os insertos afrouxam. Use 4 a 5 perímetros (os ressaltos dos insertos ficam sólidos), 25 % ou mais de preenchimento no tampo e brim de 5–8 mm nas peças grandes, contra empenamento. Fontes na [parte 6 da pesquisa](../docs/pesquisa-case.md#25-material-por-uso-e-temperatura-do-inserto-r2-p233).

## Antena e metal do case

A antena da DevKit fica na ponta do módulo, sobre a placa de expansão. O gerador confere a distância, em planta, entre ela e o lastro (mínimo de 15 mm) e entre ela e as peças pequenas de metal: insertos, ímãs, jacks e chave (mínimo de 10 mm). No padrão, o lastro fica a 57 mm e os insertos, a 63 mm. Os números estão em `antena` no [relatorio.json](saida/relatorio.json). Os limites são escolha de projeto; a Espressif só pede a antena longe de metal.

O rádio só é usado no modo web do firmware, que abre um ponto de acesso Wi-Fi. Para medir de verdade:

1. Com o case aberto e sem lastro, ligue o modo web, deixe o celular a 3 m do controle e anote o RSSI da rede do controle num app analisador de Wi-Fi.
2. Feche o case, ponha o lastro e meça de novo no mesmo lugar, três vezes, girando o controle 90° a cada vez.
3. Se cair mais de 6 dB, tire a moldura de lastro mais próxima da antena (ou use o lastro só na outra) e meça de novo.

**Massa estimada:** cerca de **735 g sem lastro e 1053 g com as duas chapas de aço de 5 mm** (o Hit Box Beast Box tem 1,7 kg, pelo fabricante). A conta está em `massa` no [relatorio.json](saida/relatorio.json): PETG a 1,27 g/cm³ com a hipótese de 1,6 mm de casca e 25 % de preenchimento, botões Sanwa pelas massas dos revendedores e o resto estimado. O mesmo bloco dá o centro de gravidade: com o lastro, ele fica em x = 88,8, y = −33,4 mm (o centro do contorno é 86,5; −26), a 20,9 mm do fundo. O bloco `apoio_na_mesa` dá a área de contato dos pés (804 mm²) e a margem entre o centro de gravidade e a borda do apoio (78,6 mm).

## Variantes

Ative por flag; dá para combinar (por exemplo, arcade stick com acrílico e display). A lista completa, com o que cada flag faz, sai de `../.venv-cad/bin/python gerar_case.py --help`. Flag desconhecida ou repetida e combinação sem sentido (por exemplo, `--carrier-v2 --apoio-palma`, em que o apoio taparia o USB-C) param com erro antes de gerar qualquer peça. Detalhes em [../docs/case-variantes.md](../docs/case-variantes.md).

| Flag | O que faz |
|---|---|
| `--acrilico` | Tampo de acrílico preso por ímãs (gabarito DXF/SVG) |
| `--usb-painel` | Conector USB-C de painel com alívio de tensão (não combina com `--carrier-v2`) |
| `--duas-metades` | Case em duas metades com cauda de andorinha (mesas a partir de 203 mm) |
| `--espacamento-31` | 31 mm entre centros (em vez de 29) |
| `--lados-inclinados` | Grupos das mãos girados em sentidos opostos |
| `--alavanca` | Arcade stick com Sanwa JLF, layout Vewlix e alçapão no fundo para trocar o gate |
| `--oled` | Janela e fixação do display OLED |
| `--terminal-bandeira` | Terminal bandeira, com o case 8 mm mais baixo |
| `--protecao-aux` | Anel contra aperto acidental em S1, S2 e A1 |
| `--carrier-v2` | Placa de expansão do projeto no lugar da pronta (não combina com `--usb-painel` nem `--apoio-palma`) |
| `--parafusos-por-baixo` | Face de cima lisa: M3 × 12 entram pelo fundo em pilares do tampo |
| `--tapete` | Tapete antiderrapante de TPU 85A com o contorno do fundo |
| `--chave-trava` | Furo para a chave deslizante SS12D00 na parede de trás, com "LOCK" gravado (GPIO21) |
| `--jacks N` | De 1 a 8 jacks P2 (3,5 mm) para chaves de acessibilidade, em paralelo com os botões |
| `--bisel-frente` | Chanfro de 6 × 2,8 mm e quinas de R12 na borda da frente do tampo, onde os pulsos apoiam |
| `--apoio-palma` | Apoio de palma em duas metades, preso por ímãs na parede da frente |
| `--layout <nome>` | `hitbox` (padrão), `espelhado` (canhoto), `compacto`, `mixbox` (WASD) e `polegar_duplo` (R3 na frente, para o polegar direito). Formato em [Layouts](#layouts) |

| Modo | O que faz |
|---|---|
| (sem flags) | Case padrão em `saida/`, com o `docs/esquema_ligacao.svg` e o GLB do visualizador |
| `--variantes [-j N]` | Todas as variantes (cada flag sozinha, as combinações e os layouts: 40 gerações), N por vez (padrão: 4 em máquinas com 8 núcleos ou mais). Junta todas as falhas no fim, em vez de parar na primeira, e apaga as pastas de variantes que saíram da lista |
| `--so-web` | Só o GLB do visualizador (`--so-web --alavanca`: o do arcade stick) |
| `--so-esquema` | Só o `docs/esquema_ligacao.svg` |

Cada variante apaga a própria pasta antes de gerar e grava em `relatorio.json` a lista das peças (`pecas_impressao`), das prévias (`previas`) e a origem da geração (`origem`: argumentos, sha256 do gerador e dos layouts, versão do CadQuery). Toda variante tem a `previa.png` da montagem e uma prévia a mais por aspecto que muda (tampo, fundo, placa, paredes, USB de painel, tapete).

## Layouts

Cada layout é um JSON em [layouts/](layouts/). Também é a fonte para quem desenha a arte ou um overlay do visualizador:

```json
{
  "nome": "mixbox",
  "descricao": "texto livre",
  "contorno_mm": [x_esquerda, x_direita, y_frente, y_tras],
  "botoes": { "LEFT": [x, y, tamanho], "UP": [14.5, 29.0, 24] },
  "oled": [x, y],
  "alavanca": { }
}
```

- Medidas em mm, no plano do tampo. **A origem é o centro do LEFT**; x cresce para a direita e y cresce para trás (para longe de quem joga). O `tamanho` é 24 ou 30 (o furo, sem a folga).
- `contorno_mm` é a face externa do case. `oled` é o centro do display com `--oled`. `alavanca` (só no `hitbox.json`) tem o centro da haste, o Vewlix e os auxiliares do arcade stick.
- Os nomes dos botões são os do firmware. O GPIO de cada um está em [../docs/pinout.md](../docs/pinout.md); mudar a posição não muda o GPIO.
- O gerador confere a folga entre abas, a distância à parede e o layout contra os ressaltos; um layout novo que não caiba para com erro.

## Medidas usadas e de onde vieram

Detalhes e links em [../docs/pesquisa-case.md](../docs/pesquisa-case.md).

| Medida | Valor | Origem |
|--------|-------|--------|
| Furo dos botões | 30 / 24 mm (± 0,1) + 0,3 mm de folga | **Oficial** (catálogo Sanwa, desenhos Seimitsu); folga confirmada pela comunidade (24,3 / 30,3 em FDM) |
| Chapa na trava | 2,5 mm (rebaixo por baixo de um tampo de 4 mm) | **Oficial**: Seimitsu 1,2–3,0; Sanwa até 3,9 |
| Aba, corpo, profundidade dos botões (maior valor entre Sanwa OBSF/OBSC, Seimitsu PS-14 e Qanba Gravity KT) | 34,5 / 27,5; 29,8 / 23,6; 34,0 / 32,5 mm | **Oficial** (catálogo Sanwa, desenhos Seimitsu e Qanba) |
| Espaço abaixo dos terminais | 20 mm (use 25 com terminal isolado reto) | Datasheet TE 170048-2 (oficial) + curva do fio (estimativa) |
| DevKit YD-ESP32-S3: placa, fileiras, portas USB-C | 57,15 × 27,94 mm (63,39 com a antena); fileiras a 25,4 mm; portas a 8,0 e 19,9 mm da borda | Largura e fileiras **oficiais** (desenho VCC-GND); comprimento secundário; portas medidas no desenho do anúncio (estimativa ± 0,2) |
| Placa de expansão MRD076A: contorno e altura | 84,5 × 73,7 mm; 12,1 mm com os bornes | Anúncio (secundário; não há desenho do fabricante) |
| Placa de expansão: furos, barramentos, bornes | furos ~Ø2,3 a 1,9 mm das bordas; barramentos centrados a 25,6 mm; bornes de passo 3,5 mm em faixas de 6,5 mm recuadas ~7 mm | **Estimativa**: medido na foto do anúncio (± 0,3–0,5 mm) — **medir a placa** |
| Furo-guia do parafuso M2 nos suportes | 1,7 mm | Comunidade (fórum Bambu Lab, PETG) |
| Carrier v2 (só com `--carrier-v2`) | 120 × 88 × 1,6 mm, furos M3; USB-C na borda da frente | **Projeto** ([../hardware/README.md](../hardware/README.md)) |
| Mesa da impressora | 256 × 256 mm | **Oficial** (Bambu A1/P1S/X1) — ajuste `MESA` |
| Insertos M3 | furo 4,0 mm, 5,7 mm de comprimento | Fornecedores (secundário) |
| Diâmetro do rebaixo das travas | 37 / 30 mm | **Estimativa** — validar com a peça de teste |
| Altura do barramento fêmea, altura da porta USB-C | 8,5 mm; 1,6 mm acima da DevKit | **Estimativa** — medir e ajustar |
| Layout (posição dos 17 botões) | Formato Hitbox, ~29 mm entre botões de 24 mm, em [layouts/hitbox.json](layouts/hitbox.json) | Referências da comunidade (F500, Flatbox) |
| LED RGB da DevKit (guia de luz) | 25 mm da borda das USB-C, no meio da largura | **Estimativa** (na DevKitC-1 v1.1 o DXF oficial põe o LED a ~29 mm) — **medir a placa** |

## Verificações automáticas

O gerador para com erro se alguma falhar. O resultado fica em [saida/relatorio.json](saida/relatorio.json):

- menor folga entre as abas de dois botões vizinhos: **1,16 mm** (B3 e B2), já com a maior aba de cada tamanho;
- cada peça cabe na mesa de 256 × 256 mm;
- nenhuma interferência entre botões, base, tampo, placa de expansão, DevKit e a faixa de 15 mm para os fios dos bornes (0 mm³);
- tampo sem material no envelope dos botões (travas e corpo) e base sem material no espaço dos fios sob os botões;
- chapa na trava de 2,5 mm (faixa 2,0–3,0) e nervuras de 2 × 6 mm com passo entre 50 e 60 mm;
- 20 mm entre a ponta dos terminais do botão mais fundo e o fundo; tampo (nervuras, sem o tubo da guia) a 22,1 mm ou mais de cada parte da eletrônica, medido sobre a planta de cada uma (`folga_eletronica_ao_tampo_mm`, mínimo de 1 mm); tubo da guia de luz 3 mm acima da DevKit, contando a altura estimada dos componentes (`folga_eletronica_ao_tubo_da_guia_mm`); portas USB-C a 15,8 mm da face externa da parede;
- guia de luz sem tocar na eletrônica, no tampo nem nos botões, e o tubo fora do espaço dos botões; furos da arte dentro da linha de corte;
- lastro a 15 mm ou mais da antena da DevKit, em planta, e insertos, ímãs, jacks e chave a 10 mm ou mais;
- furos horizontais em gota (sem furo redondo em parede vertical) e aberturas retangulares listadas em `furos_horizontais`;
- pés: haste do tamanho do furo do fundo, sapata 3 mm abaixo do fundo e pés longe das colunas dos fios dos botões;
- todos os STL e 3MF são malhas estanques (conferidas com o trimesh a cada geração);
- com `--carrier-v2`, as cotas da placa batem com o `.kicad_pcb` (`python3 case/conferir_carrier_case.py`), os conectores opcionais com o plugue ficam fora do tampo, da base e do espaço dos botões (o plugue do J8, que sai para dentro do case, só gera aviso) e a abertura dos jacks J30–J32 fica longe do USB-C, dos ressaltos e das quinas.

**Nada disso substitui o teste físico.** O modelo ainda não foi impresso nem montado.

## Antes de imprimir o tampo

1. Imprima a **peça de teste** e encaixe um botão de 30 e um de 24 mm. Cada furo tem gravado por baixo "furo/chapa":
   - fileira de cima, furos de 24,1 / 24,3 / 24,5 mm com chapa de 2,5: qual entra sem forçar e não balança? Ajuste `FOLGA_FURO_BOTAO`;
   - fileira de baixo, 24,3 com chapa de 2,0 e de 3,0, e o de 30,3: em qual a trava prende firme? Ajuste `ESPESSURA_TRAVA`;
   - as travas abriram sem raspar no rebaixo? Senão, aumente `REBAIXO_DIAM`.
2. Meça com paquímetro e ajuste no gerador: posição dos furos da placa de expansão (`ADAPT_FURO`), altura do barramento fêmea (`ALTURA_BARRAMENTO`), a altura da porta USB-C (`ALTURA_CENTRO_USB`) e a posição do LED da DevKit (`LED_DEVKIT`). Confira se o seu cabo USB-C alcança a porta, que fica a ~16 mm da face externa. Se não alcançar, use uma extensão USB-C de painel (`--usb-painel`).
3. Imprima a **peça de teste de fixação** ([teste_fixacao.stl](saida/teste_fixacao.stl) e o macho [teste_fixacao_macho.stl](saida/teste_fixacao_macho.stl)). Cada furo tem a medida gravada:
   - insertos M3 em furos de 4,0 / 4,1 / 4,2 mm: qual entra reto, sem derreter a borda, e não gira com o parafuso? Ajuste `INSERTO_FURO`;
   - furos-guia de M2 (1,6 / 1,7 / 1,8) e de M3 (2,4 / 2,5 / 2,6): qual o parafuso auto-atarraxante entra sem rachar e aperta firme? Ajuste `FURO_GUIA_M2` e `FURO_GUIA_M3`;
   - alojamentos dos ímãs de 10 × 3 com +0,1 / +0,2 / +0,3 mm: qual segura o ímã sem cola e sem trincar? Ajuste `FOLGA_ACRILICO` (ímãs do acrílico e do apoio de palma);
   - caudas de andorinha com 0,15 / 0,20 / 0,25 mm de folga: em qual o macho entra com a mão e não balança? Ajuste `FOLGA_DOVETAIL` (`--duas-metades`);
   - furo do pé (3,6 mm) com o ressalto: o pé de TPU entra e trava? Ajuste `PE_FURO`;
   - furo de M3 passante com o rebaixo da cabeça: confere o `--parafusos-por-baixo`.
4. Se a sua mesa não tiver 256 mm, ajuste `MESA`. O gerador avisa se a peça não couber; nesse caso, use `--duas-metades`.

## Como gerar de novo

Precisa de **Python 3.12 ou mais novo**: o [requirements.txt](requirements.txt) é um lock com hashes feito para o 3.12 (o numpy dele não instala no 3.11).

```bash
python3.12 -m venv .venv-cad
.venv-cad/bin/pip install --require-hashes -r case/requirements.txt
cd case && ../.venv-cad/bin/python gerar_case.py            # padrão (~2,5 min)
../.venv-cad/bin/python gerar_case.py --variantes -j 4        # todas as variantes (40 gerações, ~12 min com 4 por vez)
../.venv-cad/bin/python gerar_case.py --help                  # todas as flags
```

Depois de gerar, confira e atualize o que depende da saída (nenhum dos três precisa do CadQuery):

```bash
python3 case/conferir_saida.py           # a saída versionada é a do gerador atual? toda variante tem prévia?
python3 case/tabelas_docs.py             # reescreve as tabelas de massa e fixação de docs/case-variantes.md
python3 case/conferir_carrier_case.py    # as cotas de carrier_v2.py batem com hardware/leverless_carrier.kicad_pcb?
```

Os STEP saem com a data de `SOURCE_DATE_EPOCH` (ou 1980-01-01) no cabeçalho, em vez da hora da exportação: só mudam quando a geometria muda.

**Testes.** Os rápidos ([testes/test_cli_e_saida.py](testes/test_cli_e_saida.py), segundos) conferem a linha de comando, as recusas de combinação, a emenda das metades, a carrier contra o `.kicad_pcb`, a saída versionada e as tabelas dos docs. Os de propriedade (Hypothesis) perturbam o layout e as medidas e conferem as verificações do gerador:

```bash
.venv-cad/bin/pip install -r case/testes/requirements.txt
.venv-cad/bin/python -m pytest case/testes -q                # rápidos
CASE_TESTES_LENTOS=1 .venv-cad/bin/python -m pytest case/testes -q   # inclui o tampo completo
```

**Fatiamento (PrusaSlicer 2.8.1).** [fatiar.py](fatiar.py) fatia as peças com o perfil [perfis/petg_04.ini](perfis/petg_04.ini) (PETG, bico de 0,4 mm, camada de 0,2 mm, 4 perímetros, 25 %) e compara o tempo e os gramas de filamento com `case/fatiamento_base.json`, com 10 % de tolerância:

```bash
python3 case/fatiar.py --prusa /caminho/PrusaSlicer-2.8.1.AppImage            # compara com a base
python3 case/fatiar.py --prusa /caminho/PrusaSlicer-2.8.1.AppImage --gravar   # grava a base
python3 case/fatiar.py --pasta case/saida/variantes/alavanca                  # outra pasta (PRUSA_SLICER no ambiente)
```

A base ainda não foi gravada: o fatiamento não rodou neste ambiente.
