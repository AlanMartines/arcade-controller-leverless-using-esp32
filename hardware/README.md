# PCB carrier — Leverless ESP32-S3 v2.0

> **Opcional.** O projeto usa por padrão uma placa de expansão de bornes pronta (ver [../docs/wiring.md](../docs/wiring.md)). Esta carrier é a alternativa com proteção. A v2 substitui a v1 (100 × 75 mm, JST-XH, só DevKitC-1), que nunca foi fabricada. **Nada aqui foi testado em hardware**: ERC e DRC passam, mas a primeira placa fabricada precisa ser conferida na bancada.

Placa de **120 × 88 mm**, 2 camadas, 1,6 mm. A DevKit encaixa em barras fêmea. O mapa de pinos vem de [../docs/pinout.md](../docs/pinout.md): o gerador lê esse arquivo e para com erro se algum pino divergir da tabela oficial da Espressif. A pinagem do firmware não mudou.

## O que mudou da v1 para a v2, e por quê

| Mudança | Por quê |
|---------|---------|
| J3 virou barra fêmea **2x22**: fileira interna a 22,86 mm do J1 (ESP32-S3-DevKitC-1) e externa a 25,4 mm (YD-ESP32-S3). O J1 é comum às duas. | A YD-ESP32-S3 é o clone mais vendido no Brasil e tem as fileiras mais afastadas. Com o 2x22 as duas encaixam na mesma placa, sem jumper. |
| **Bornes de parafuso** de 3,5 mm (2 vias: 1 = sinal, 2 = GND) no lugar dos JST-XH. | Não precisa crimpar; é o mesmo jeito de ligar da placa de bornes pronta que os docs já usam. |
| Por canal de botão: **resistor série de 330 Ω**, footprint de **pull-up de 10 kΩ** e de **capacitor de 1 nF** (os dois não montados por padrão). | O resistor limita a corrente de uma descarga eletrostática que passe do diodo de proteção para o GPIO. Só com o pull-up interno (~45 kΩ) e 1 nF, a soltura do botão teria τ ≈ 45 µs; por isso o 1 nF só deve ser montado junto com o pull-up externo (10 kΩ × 1 nF = 10 µs). Os dois ficam como opção para quem tiver ruído na fiação. |
| **SRV05-4** (5 unidades, 4 canais cada) com VCC no 3V3, cada um com 100 nF local. | Proteção ESD nos fios dos botões, que são longos e tocados o tempo todo. |
| **USB-C na carrier** com **USBLC6-2SC6**, 5,1 kΩ nos dois CC, 0 Ω em série no D+/D- e Schottky SS14 do VBUS para o 5V da DevKit. | Ver a decisão abaixo. |
| Conector **JST NH de 5 vias** para a alavanca Sanwa JLF, em paralelo com os bornes dos direcionais (do lado protegido, antes do SRV05-4). | Encaixa o chicote da JLF direto, sem emenda. O KiCad não tem NH: o footprint é gerado por código a partir do catálogo da JST. |
| Furos M3 afastados dos cantos, contorno da DevKitC-1 e da YD na camada de fabricação, serigrafia em português. | Os bornes ocupam as bordas esquerda e direita. |

### Decisão do USB-C: conector na carrier, ligado pelos pinos da DevKit

O USB-C da carrier entra no USBLC6-2SC6 e vai, por dois resistores de 0 Ω, aos pinos **J3-19 (GPIO20, D+)** e **J3-20 (GPIO19, D-)** da DevKit. O VBUS passa pelo SS14 e alimenta o pino **5V (J1-21)**. Não há cabo nem jumper até a USB da DevKit.

- **Por que assim:** o case precisa de um furo só, fixo na carrier, e a DevKit pode ser trocada sem mexer em cabo. A proteção ESD fica ao lado do conector que o jogador manuseia.
- **Por que funciona:** a USB nativa do ESP32-S3 é Full Speed (12 Mbit/s). O trecho que sobra até o conector USB da própria DevKit é um toco de poucos centímetros, muito curto para essa velocidade.
- **Cuidados:** não ligue a USB nativa da DevKit e a da carrier **ao mesmo tempo** (as duas estão no mesmo par D+/D-). O SS14 impede que o 5V de uma volte para o conector da outra. Se aparecer problema de enumeração, tire R42 e R43 (0 Ω) e use a USB da própria DevKit. A porta "UART" da DevKit continua livre para log e gravação.
- **Resistores de 22–33 Ω:** não vão na carrier: o lugar deles é junto do chip, na própria DevKit. Aqui há só os 0 Ω, que servem para isolar.
- **YD-ESP32-S3:** com ela o 5V da carrier chega pelo pino 5V. Os jumpers "IN-OUT" e "USB-OTG" da YD mudam o caminho do 5V da USB dela; deixe como vieram de fábrica e use só a USB da carrier.

## Medidas para o case

Coordenadas em mm, origem no **canto de cima à esquerda** da placa (lado da antena e do JLF em cima, USB-C embaixo), vista de cima.

| Item | Medida |
|------|--------|
| Placa | 120,0 × 88,0 × 1,6 mm, cantos com raio de 3 mm |
| Furos de fixação M3 (3,2 mm, sem cobre) | (13, 5), (107, 5), (13, 83), (107, 83). Deixe ≥ 3,5 mm de raio livre para a cabeça do parafuso/espaçador |
| USB-C da carrier (J5) | centro em x = 84,0; a frente do receptáculo passa 1,05 mm da borda de baixo (y = 88). Corpo 8,94 × 7,3 × 3,26 mm sobre a placa; centro da boca a 1,63 mm acima da face de cima |
| DevKitC-1 | x de 46,03 a 71,43; da borda de cima da placa dela (y = 26,1) até 1 mm **para fora** da borda de baixo (y = 89). Fica 8,5 mm acima da carrier (altura das barras fêmea) |
| YD-ESP32-S3 | x de 46,0 a 74,0; y de 25,8 (antena do módulo até 19,8) a 82,8, ou seja, 5,2 mm para dentro da borda. Mesma altura |
| Pinos da DevKit | J1 em x = 47,30; J3 em x = 70,16 (DevKitC-1) e 72,70 (YD); pino 1 em y = 27,70, pino 22 em y = 81,04, passo 2,54 |
| Bornes da esquerda (UP, DOWN, LEFT, RIGHT, S1, S2, A1) | pino 1 em x = 5,8 e y = 23,89 / 32,02 / 40,15 / 48,27 / 56,40 / 64,53 / 72,66; pino 2 a 3,5 mm abaixo. Entrada do fio virada para a borda (x = 0), corpo de x ≈ 1,3 a 8,9 (7 mm ao longo de y) |
| Bornes da direita (L3, R3, B1, B2, B3, B4, R1, R2, L1, L2) | pino 1 em x = 114,2 e y = 9,41 / 17,54 / 25,67 / 33,80 / 41,92 / 50,05 / 58,18 / 66,31 / 74,44 / 82,56; pino 2 a 3,5 mm acima. Entrada do fio para a borda (x = 120), corpo de x ≈ 111,1 a 118,7 |
| Altura dos bornes | ≈ 9,2 mm (modelo do KiCad; confira o borne comprado) |
| JST NH da JLF (J4) | pino 1 (GND) em (5,5; 8,0), pinos 2 a 5 descendo de 2,5 em 2,5 mm (Baixo, Cima, Direita, Esquerda); corpo de x = 3,4 a 9,0, y = 4,9 a 21,1; 9,2 mm de altura, 14,9 mm com o plugue encaixado (entrada por cima) |
| EXP (OLED I2C, J2) | barra macho 1x4 em x = 77,53, pinos de baixo para cima: 3V3 (y = 48,02), GND, SDA, SCL (y = 40,40); 8,5 mm acima da placa |
| Área sem cobre (antena) | x de 49,2 a 68,2, y de 18,8 a 34,6 |
| Face de baixo | só cobre, máscara e serigrafia: nenhum componente |

## Como gerar

Tudo sai dos scripts em `scripts/`. Corrija sempre o gerador, nunca os arquivos `.kicad_*` nem os de `fab/`.

```bash
hardware/scripts/build.sh       # footprints + esquemático + ERC + PCB + DRC
hardware/scripts/export_fab.sh  # Gerber, furação, BOM, CPL, PDF, STEP, renders
```

| Script | Função |
|--------|--------|
| `gen_footprints.py` | Footprint e modelo 3D do JST NH (catálogo da JST) e cópia do footprint do USB-C sem a serigrafia que cairia fora da borda, com um modelo 3D simples (a biblioteca do KiCad 9 não traz o STEP dele). Os STEP só são refeitos com o CadQuery (`.venv-cad` na raiz); sem ele, ficam os versionados |
| `gen_schematic.py` | Esquemático, ligações e regras de projeto (`.kicad_pro`) |
| `gen_board.py` | Posições, trechos fixos do USB-C, vias de GND, rotas, planos de GND, costura |
| `router.py` | Roteador A* simples (não há autorouter na máquina) |

## Regras de projeto

| Regra | Padrão do projeto | Nesta placa |
|-------|-------------------|-------------|
| Trilha de sinal | ≥ 0,25 mm | 0,25 mm |
| Trilha de alimentação | ≥ 0,6 mm | 0,6 mm (VBUS e 5V); 0,4 mm no 3V3 (só pull-ups, SRV05-4 e o OLED) |
| Folga | ≥ 0,2 mm | 0,2 mm |
| Via | 0,6 / 0,3 mm | 0,6 / 0,3 mm |
| Plano de GND | Nas duas faces | Sim, com via de GND ao lado de cada pad SMD de GND e costura em grade |
| Espessura / camadas | 1,6 mm / 2 | 1,6 mm / 2 |
| Furo mínimo | 0,3 mm | 0,3 mm (vias); 1,0 mm (JST NH, catálogo pede 0,9 +0,1); 1,2 mm (bornes); 3,2 mm (M3) |

## Validação (kicad-cli 9.0.8)

- ERC: 0 violações.
- DRC com `--severity-all --schematic-parity`: 0 violações, 0 ligações faltando, 0 problemas de paridade.

## Fontes das medidas

- ESP32-S3-DevKitC-1 v1.1: [DXF oficial](https://dl.espressif.com/dl/schematics/esp_idf/DXF_ESP32-S3-DevKitC-1_V1.1_20220429.dxf) e [guia do usuário](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html): placa de 25,40 × 62,865 mm, fileiras a 22,86 mm.
- YD-ESP32-S3: [footprint convertido do arquivo Altium do fabricante](https://github.com/shkuznetsov/YD-ESP32-S3) (pinos em x = 1,30 e 26,70 mm, ou seja, 25,40 mm; placa de 28 × 57 mm mais 6 mm da antena; mesma ordem de pinos da DevKitC-1) e o [repositório da VCC-GND](https://github.com/vcc-gnd/YD-ESP32-S3).
- JST NH: [catálogo eNH.pdf](https://www.jst-mfg.com/product/pdf/eng/eNH.pdf). Header de entrada por cima B5P-SHF-1AA, que casa com o housing H5P-SHF-AA do chicote da JLF.
- Ordem dos pinos da JLF (1 = GND, 2 = Baixo, 3 = Cima, 4 = Direita, 5 = Esquerda): Arcade Otaku Wiki "SANWA JLF Pinout". **Há fontes que divergem** (p. ex. a página da JLF-TP-8YT na Paradise Arcade): confira com multímetro. Se a ordem do seu chicote for outra, o remapeamento por perfil do firmware resolve.
- Checklist de esquema da Espressif (USB, ESD): [schematic-checklist](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/schematic-checklist.html).

## Exceções técnicas

1. **Alívio térmico com no mínimo 1 *spoke*** (`min_resolved_spokes = 1`; o padrão do KiCad é 2). Pads de GND cercados de trilhas podem fechar só 1 *spoke* numa face; ficam ligados pelos dois planos e pelas vias de costura.
2. **Sem modelo 3D das DevKits.** O STEP e os renders mostram só a carrier; os contornos da DevKitC-1 e da YD estão na camada de fabricação.
3. **Modelos 3D simplificados** do JST NH e do USB-C (caixas com as medidas do catálogo), gerados por `gen_footprints.py`.
4. **Trilhas por baixo do USB-C:** o par D- (A7 com B7) é unido por um trecho curto sob o corpo do receptáculo, coberto pela máscara.

## Peças e códigos LCSC

`fab/bom-jlcpcb.csv` tem só o que a JLCPCB monta (SMD, face de cima, 35 peças). `fab/bom-manual.csv` tem as peças THT de solda manual e os footprints opcionais (DNP). A CPL (`fab/cpl-jlcpcb.csv`) tem só as peças SMD montadas. **Confira a rotação do SOT-23-6, do SMA e do USB-C na pré-visualização da JLCPCB**: a convenção dela nem sempre bate com a do KiCad.

Conferido nas páginas de peça da JLCPCB em 2026-12-09 (nome, encapsulamento e classe). **O estoque não foi conferido em nenhuma**; confira antes de pedir.

| Ref. | Peça | LCSC | Classe na JLCPCB | Conferido |
|------|------|------|------------------|-----------|
| R1–R17 | 330 Ω 1% 0603 (UNI-ROYAL 0603WAF3300T5E) | C23138 | Basic | sim |
| R40, R41 | 5,1 kΩ 1% 0603 | C23186 | Basic | sim |
| R42, R43 | 0 Ω 0603 | C21189 | não informada na página | parcial |
| C20–C25 | 100 nF 50 V X7R 0603 | C14663 | Basic | sim |
| D1 | SS14 (MDD), SMA | C2480 | não informada na página | parcial |
| U1–U5 | SRV05-4.TCT (UMW), SOT-23-6 | C2687126 | Extended | sim |
| U6 | USBLC6-2SC6 (ST), SOT-23-6 | C7519 | Extended | sim |
| J5 | USB-C 16P HRO TYPE-C-31-M-12 | C165948 | Extended | sim |
| R21–R37 (DNP) | 10 kΩ 1% 0603 | C25804 | Basic | sim |
| C1–C17 (DNP) | 1 nF 50 V X7R 0603 (Samsung CL10B102KB8NNNC) | C1588 | Basic | sim |
| J10–J26 (manual) | Borne 2 vias 3,5 mm KF350-3.5-2P | C474892 | — | só pela listagem da LCSC (busca) |
| J4 (manual) | JST B5P-SHF-1AA(LF)(SN) | C265087 | — | só pela listagem da LCSC (busca) |
| J1, J3, J2 (manual) | Barras fêmea 1x22 e 2x22 (8,5 mm) e macho 1x4, 2,54 mm | — | — | **não verificado**: qualquer barra padrão serve |

O footprint dos bornes é o Phoenix PT 1,5/2-3,5-H do KiCad (furo de 1,2 mm, passo de 3,5 mm); o KF350-3.5-2P tem o mesmo passo e cabe nele, mas confira o desenho do fabricante do borne que comprar.

## Custo estimado

Estimativa em dólar, **sem cotação feita** (preços de referência das páginas da JLCPCB/LCSC; frete e impostos de importação à parte):

| Item | Estimativa |
|------|------------|
| 5 PCBs de 120 × 88 mm, 2 camadas, HASL | US$ 7–10 (passa de 100 × 100 mm em um lado, sai da faixa promocional) |
| Montagem SMD de 2 placas (PCBA econômica, uma face) | US$ 8 de taxa + ~US$ 9–12 de taxa de peça Extended (3 ou 4 tipos) + ~US$ 2 de peças por placa |
| Peças THT por placa (17 bornes, NH, barras) | ~US$ 2–3 |
| **Total de um pedido (5 PCBs, 2 montadas)** | **~US$ 35–45**, mais frete (US$ 15–25 até o Brasil) e impostos |

Sem a montagem da JLCPCB, as peças SMD são soldáveis à mão (0603, SOT-23-6 e SMA); o USB-C de 0,5 mm é o único que pede mais prática.

## Arquivos

- `leverless_carrier.kicad_pro/.kicad_sch/.kicad_pcb`: projeto KiCad.
- `leverless_carrier.pretty/`, `leverless_carrier.3dshapes/`: footprints e modelos 3D do projeto (gerados).
- `fab/gerbers-leverless_carrier.zip`: Gerber (9 camadas) + furação (PTH e NPTH, com mapas) + job.
- `fab/bom-jlcpcb.csv`, `fab/bom-manual.csv`, `fab/cpl-jlcpcb.csv`: BOM e posicionamento.
- `fab/*.pdf`: esquemático e PCB (faces de cima e de baixo).
- `fab/leverless_carrier.step`: modelo 3D.
- `renders/`: SVG e PNG (faces de cima e de baixo; 3D de cima, de baixo e isométrico).
