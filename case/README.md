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
| Pés (4) | [pes_tpu.stl](saida/pes_tpu.stl), `.3mf` | Ø16 × 3,7 mm cada | **TPU 95A**, sapata na mesa |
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

## Montagem

1. Encaixe os botões no tampo, de cima para baixo, até as travas estalarem.
2. Coloque 7 insertos M3 nos ressaltos da base (ferro de solda a 10–20 °C acima da temperatura de impressão).
3. Encaixe a DevKit na placa de expansão (par interno de barramentos, USB-C para o lado dos bornes `GND/5V`) e parafuse a placa nos 4 suportes com M2 × 6 auto-atarraxante, com as portas USB-C viradas para a abertura.
4. Ligue os fios dos botões (terminal fêmea para aba de 2,8 × 0,5 mm do lado do botão, por exemplo o TE 170048-2; fio solto apertado no borne do GPIO; GND em cadeia até um borne `GND`). Ver [../docs/wiring.md](../docs/wiring.md) e o [esquema](../docs/esquema_ligacao.svg).
5. Encaixe a aba do tampo por dentro das paredes e feche com 7 parafusos M3 × 8 de cabeça abaulada.
6. Encaixe os 4 pés de TPU nos rebaixos do fundo, com cola se ficarem folgados. Pés de borracha de 10–12 mm também servem.
7. Opcional: cole com fita dupla-face uma chapa de aço de até 89 × 69 × 3 mm (ou moedas) na moldura de lastro do fundo.
8. Encaixe a guia de luz pelo furo de 5,3 mm do tampo, de cima para baixo, até a cabeça assentar no rebaixo. A ponta fica 1 mm acima do LED RGB da DevKit.

**LED de status visível.** O LED RGB da DevKit (GPIO48 no YD-ESP32-S3; GPIO38 na DevKitC-1 v1.1) fica 30 mm abaixo do tampo, dentro do case fechado. Um tubo sai da face de baixo do tampo até 3 mm acima da eletrônica, e o bastão de PETG natural leva a luz até a face de cima. Com o tampo de acrílico, o LED aparece através do acrílico (o gabarito da arte tem o furo dele). **A posição do LED no YD-ESP32-S3 é estimativa** (a 25 mm da borda das USB-C, no meio da largura): não há desenho do fabricante com ela. Meça a sua placa e ajuste `LED_DEVKIT` antes de imprimir o tampo. O bastão de 5 mm tolera uns 2 mm de erro.

**Com a placa do projeto (`--carrier-v2`).** A carrier v2 (120 × 88 mm) não cabe sob os botões: os conectores deles descem 20 mm abaixo do tampo e bateriam nos bornes. Na variante, ela fica na faixa da frente, com o USB-C dela na parede da frente, e o case passa a ter 248 × 249 mm (ainda cabe na mesa de 256). Ver [../docs/case-variantes.md](../docs/case-variantes.md#--carrier-v2-placa-de-expansão-do-projeto).

**Gabarito da arte.** [gabarito_arte.svg](saida/gabarito_arte.svg) em escala 1:1 e em mm: linha de corte em preto (a face de cima do tampo, sem o chanfro), sangria de 3 mm em vermelho tracejado (a arte vai até ela) e zona segura de 3 mm em azul tracejado (texto e detalhes dentro dela). Os furos são os dos botões (24,3 / 30,3 mm), o da guia de luz e as cabeças dos parafusos (as que ficam junto da parede viram entalhe na borda). As variantes com acrílico e a do arcade stick têm o seu gabarito, com o contorno do acrílico e a janela do display quando houver.

Material recomendado: **PETG** (suporta 68–76 °C; o PLA amolece a ~59 °C). Use 4 a 5 perímetros e 25 % ou mais de preenchimento no tampo, e brim de 5–8 mm nas peças grandes contra empenamento.

**Massa estimada:** cerca de **730 g sem lastro e 870 g com a chapa de aço máxima** (o Hit Box Beast Box tem 1,7 kg, pelo fabricante). A conta está em `massa` no [relatorio.json](saida/relatorio.json): PETG a 1,27 g/cm³ com a hipótese de 1,6 mm de casca e 25 % de preenchimento, botões Sanwa pelas massas dos revendedores e o resto estimado. O mesmo bloco dá o centro de gravidade: com o lastro, ele fica uns 9 mm à frente e 4 mm à direita do centro do contorno, a 24,5 mm do fundo.

## Variantes

Tampo de acrílico com ímãs (gabarito DXF/SVG), conector USB-C de painel com alívio de tensão, case em duas metades com cauda de andorinha (mesas a partir de 203 mm), espaçamento de 31 mm e grupos das mãos girados em sentidos opostos (`--lados-inclinados`), a versão arcade stick, com alavanca Sanwa JLF, layout Vewlix e alçapão no fundo para trocar o gate (`--alavanca`), a janela do display OLED (`--oled`), terminal bandeira com o case 8 mm mais baixo (`--terminal-bandeira`), anel contra aperto acidental em S1, S2 e A1 (`--protecao-aux`), os layouts espelhado (canhoto) e compacto (`--layout espelhado`, `--layout compacto`; as posições ficam em [layouts/](layouts/)) e a placa de expansão do projeto no lugar da pronta (`--carrier-v2`). Ative por flag; dá para combinar (por exemplo, arcade stick com acrílico e display). Ver [../docs/case-variantes.md](../docs/case-variantes.md).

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
- 20 mm entre a ponta dos terminais do botão mais fundo e o fundo; 3 mm entre a eletrônica e o tubo da guia de luz, a parte mais baixa do tampo (as nervuras ficam a 21,8 mm); portas USB-C a 15,8 mm da face externa da parede;
- guia de luz sem tocar na eletrônica, no tampo nem nos botões, e o tubo fora do espaço dos botões; furos da arte dentro da linha de corte;
- todos os STL e 3MF são malhas estanques (conferidas com o trimesh a cada geração).

**Nada disso substitui o teste físico.** O modelo ainda não foi impresso nem montado.

## Antes de imprimir o tampo

1. Imprima a **peça de teste** e encaixe um botão de 30 e um de 24 mm. Cada furo tem gravado por baixo "furo/chapa":
   - fileira de cima, furos de 24,1 / 24,3 / 24,5 mm com chapa de 2,5: qual entra sem forçar e não balança? Ajuste `FOLGA_FURO_BOTAO`;
   - fileira de baixo, 24,3 com chapa de 2,0 e de 3,0, e o de 30,3: em qual a trava prende firme? Ajuste `ESPESSURA_TRAVA`;
   - as travas abriram sem raspar no rebaixo? Senão, aumente `REBAIXO_DIAM`.
2. Meça com paquímetro e ajuste no gerador: posição dos furos da placa de expansão (`ADAPT_FURO`), altura do barramento fêmea (`ALTURA_BARRAMENTO`), a altura da porta USB-C (`ALTURA_CENTRO_USB`) e a posição do LED da DevKit (`LED_DEVKIT`). Confira se o seu cabo USB-C alcança a porta, que fica a ~16 mm da face externa. Se não alcançar, use uma extensão USB-C de painel (`--usb-painel`).
3. Se a sua mesa não tiver 256 mm, ajuste `MESA`. O gerador avisa se a peça não couber; nesse caso, use `--duas-metades`.

## Como gerar de novo

```bash
python3 -m venv .venv-cad
.venv-cad/bin/pip install -r case/requirements.txt
cd case && ../.venv-cad/bin/python gerar_case.py
```
