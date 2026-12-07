# Case impresso em 3D

Tampo e base para os 17 botões **japoneses de encaixe** (1 × 30 mm no UP, 16 × 24 mm), a PCB carrier e a ESP32-S3-DevKitC-1. Modelo paramétrico em CadQuery: tudo sai de [gerar_case.py](gerar_case.py).

![Montagem](saida/previa_montagem.png)

## Peças

| Peça | Arquivos | Medidas | Como imprimir |
|------|----------|---------|---------------|
| Tampo | [tampo.stl](saida/tampo.stl), `.3mf`, `.step` | 248 × 200 × 9 mm | Face de cima **virada para a mesa** (nervuras para cima), sem suporte |
| Base | [base.stl](saida/base.stl), `.3mf`, `.step` | 248 × 200 × 44,4 mm | Fundo na mesa, sem suporte (a abertura USB é uma ponte de 27 mm) |
| Peça de teste | [teste_encaixe.stl](saida/teste_encaixe.stl), `.3mf`, `.step` | 112 × 54 × 12 mm | Face lisa na mesa. **Imprima esta primeiro** |
| Montagem (só para ver) | [montagem_visualizacao.stl](saida/montagem_visualizacao.stl), `montagem.glb`, `montagem.step` | — | Não imprimir: botões e eletrônica simplificados |

No GitHub, clique num `.stl` para girar o modelo no navegador.

| Tampo visto de cima | Tampo visto de baixo |
|---|---|
| ![](saida/previa_tampo_cima.png) | ![](saida/previa_tampo_baixo.png) |

| Base com a carrier | Peça de teste (vista de baixo) |
|---|---|
| ![](saida/previa_base.png) | ![](saida/previa_teste_encaixe.png) |

## Montagem

1. Encaixe os botões no tampo, de cima para baixo, até as travas estalarem.
2. Coloque 4 insertos M3 nos suportes da PCB e 7 nos ressaltos da base (ferro de solda a 10–20 °C acima da temperatura de impressão).
3. Parafuse a carrier (M3 × 6) com a DevKit virada para a parede da abertura USB.
4. Ligue os fios dos botões (terminal de 2,8 mm do lado do botão, JST-XH do lado da carrier).
5. Encaixe a aba do tampo por dentro das paredes e feche com 7 parafusos M3 × 8 de cabeça abaulada.
6. Cole 4 pés de borracha de 10–12 mm nos rebaixos do fundo.

Material recomendado: **PETG** (suporta 68–76 °C; o PLA amolece a ~59 °C). Use 4 a 5 perímetros e 25 % ou mais de preenchimento no tampo.

## Medidas usadas e de onde vieram

Detalhes e links em [../docs/pesquisa-case.md](../docs/pesquisa-case.md).

| Medida | Valor | Origem |
|--------|-------|--------|
| Furo dos botões | 30 / 24 mm + 0,3 mm de folga | **Oficial** (desenho Seimitsu PS-14-G/D) |
| Chapa na trava | 2,5 mm (rebaixo por baixo de um tampo de 4 mm) | **Oficial** Seimitsu 1,2–3,0; Sanwa 2–3,9 (lojas) |
| Aba, corpo, profundidade dos botões | 34,5 / 26,7; 29,8 / 23,6; 33,2 / 32,5 mm | **Oficial** (Seimitsu) |
| Placa DevKitC-1, posição das portas USB-C | 25,4 × 62,865 mm; portas em 6,0 e 19,4 mm | **Oficial** (DXF Espressif) |
| Carrier: furos M3, posição da DevKit | 4 mm dos cantos; J1/J3 | Arquivo da PCB deste projeto |
| JST-XH | 9,8 mm de altura | **Oficial** (datasheet JST) |
| Mesa da impressora | 256 × 256 mm | **Oficial** (Bambu A1/P1S/X1) — ajuste `MESA` |
| Insertos M3 | furo 4,0 mm, 5,7 mm de comprimento | Fornecedores (secundário) |
| Diâmetro do rebaixo das travas | 36 / 28,5 mm | **Estimativa** — validar com a peça de teste |
| Altura do barramento fêmea, altura da porta USB-C | 8,5 mm; 1,6 mm acima da DevKit | **Estimativa** — medir e ajustar |
| Layout (posição dos 17 botões) | Formato Hitbox, ~29 mm entre botões de 24 mm | Referências da comunidade (F500, Flatbox) |

## Verificações automáticas

O gerador para com erro se alguma falhar. O resultado fica em [saida/relatorio.json](saida/relatorio.json):

- menor folga entre as abas de dois botões vizinhos: **1,96 mm** (B3 e B2);
- cada peça cabe na mesa de 256 × 256 mm;
- nenhuma interferência entre botões, base, tampo, PCB, DevKit e a zona dos plugues JST (0 mm³);
- 12,8 mm entre a ponta dos terminais dos botões e o fundo; 10,4 mm entre os plugues JST e as nervuras do tampo;
- malhas STL estanques (conferidas com o trimesh).

**Nada disso substitui o teste físico.** O modelo ainda não foi impresso nem montado.

## Antes de imprimir o tampo

1. Imprima a **peça de teste** e encaixe um botão de 30 e um de 24 mm:
   - o furo ficou justo ou folgado? Ajuste `FOLGA_FURO_BOTAO`;
   - em qual chapa (2,0 / 2,5 / 3,0 mm) a trava prende firme? Ajuste `ESPESSURA_TRAVA`;
   - o inserto M3 entrou bem no ressalto?
2. Meça com paquímetro e ajuste no gerador: altura do barramento fêmea (`ALTURA_BARRAMENTO`) e a altura da porta USB-C (`ALTURA_CENTRO_USB`).
3. Se a sua mesa não tiver 256 mm, ajuste `MESA`. O gerador avisa se a peça não couber (a divisão do tampo ainda não está implementada).

## Como gerar de novo

```bash
python3 -m venv .venv-cad
.venv-cad/bin/pip install -r case/requirements.txt
cd case && ../.venv-cad/bin/python gerar_case.py
```
