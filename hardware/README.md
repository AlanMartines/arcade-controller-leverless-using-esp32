# PCB carrier — Leverless ESP32-S3 v2.1

> **Opcional.** O projeto usa por padrão uma placa de expansão de bornes pronta (ver [../docs/wiring.md](../docs/wiring.md)). Esta carrier é a alternativa com proteção. A v2 substitui a v1 (100 × 75 mm, JST-XH, só DevKitC-1), que nunca foi fabricada. **Nada aqui foi testado em hardware**: ERC e DRC passam, mas a primeira placa fabricada precisa ser conferida na bancada.

Placa de **120 × 88 mm**, 2 camadas, 1,6 mm (as medidas, os furos e a posição de todos os conectores da v2.0 não mudaram na v2.1). A DevKit encaixa em barras fêmea. O mapa de pinos vem de [../docs/pinout.md](../docs/pinout.md): o gerador lê esse arquivo e para com erro se algum pino divergir da tabela oficial da Espressif. A pinagem do firmware não mudou.

## O que mudou na v2.1 (rodada 2 de melhorias), e por quê

| Mudança | Por quê |
|---------|---------|
| **Chave de trava (LOCK)**: JST PH de 2 vias (J7, opcional) → canal livre do SRV05-4 U5 → 330 Ω (R44) → **GPIO21** (J3-18). Fechada para o GND = travado; pull-up interno. (R2-P2.11) | Trava física e visível para o juiz, como no Razer Kitsune e no Victrix Pro FS. O firmware lê o `pins::kLockSwitch = 21`. A chave (SS12D00 ou similar) fica no case. |
| **SRV05-4: pino 5 no 3V3 por 100 kΩ** (R50–R54), com o 100 nF no pino 5. (R2-P2.27) | Sem o resistor, um surto positivo despeja corrente direto no 3V3 do ESP32-S3 e do OLED, preso só pelo zener interno (12,5 V a 1 A). Com 100 kΩ, a referência flutua (até ~6 V num surto) e os 330 Ω em série limitam a ~7 mA a corrente que sobra para os diodos do GPIO. É a alternativa do datasheet. O footprint aceita 0 Ω para voltar à ligação direta. |
| **VBUS: TVS SMAJ5.0A** (D2) no conector, **F1** (0 Ω montado; aceita PTC de 500 mA 0805) e **4,7 µF com 2,2 Ω em série** (C30 + R45) depois do F1. (R2-P2.26) | No hot-plug, a indutância do cabo com a capacitância da placa pode passar do dobro dos 5 V (a TI documenta 7–8 V). O TVS corta o pico; o resistor amortece o LC sem somar mais de 10 µF. **Precisa de osciloscópio** com cabos de 1 m e 3 m para confirmar (ação do dono). |
| **Blindagem do USB-C** em rede própria (`USB_SHIELD`): R48 (0 Ω 0805) montado para o GND; R49 (1 MΩ) e C31 (4,7 nF ≥ 200 V) não montados. (R2-P3.19) | Padrão da ST (AN4871) e da Würth (ANP024): se aparecer problema de EMC ou de laço de terra, tira-se o 0 Ω e monta-se o RC. |
| **Header Brook de 20 vias** (J6, barra 2x10 de 2,54 mm, opcional) e **JST PH de 4 vias** (J8, A2/L3/R3/GND, opcional), em paralelo com os bornes, do lado protegido. (R2-P2.28) | Os chicotes de 20 vias com terminais de 2,8 mm são os mais vendidos para stick. Pinagem tirada do arquivo da placa oficial GP2040-CE (ver abaixo). Coube na placa: não precisou de placa-filha. |
| **3 jacks de 3,5 mm** (J30–J32, opcionais) para chaves assistivas, ligados aos canais B1, B2 e B3. (R2-P2.49) | Mesmo padrão do Xbox Adaptive Controller e do PlayStation Access: chave de contato seco entre a ponta e o corpo. Ver `docs/acessibilidade.md`. |
| Regras de DRC da **JLCPCB** (`leverless_carrier.kicad_dru`), textos da serigrafia com ≥ 1 mm, **CPL com correção de rotação por footprint**, conferência de BOM/CPL × placa e da regeneração. (R2-P2.25, R2-P2.29) | Ver "Validação" e "Pacote de fábrica". |
| Opção de **bornes plugáveis** (`fab/bom-manual-bornes-plugaveis.csv`). (R2-P3.15) | Mesma furação e mesmo pino 1; muda só a peça. Ver "Bornes plugáveis". |
| Projeto separado **`botao_hotswap/`**: placa por botão com soquete hot-swap MX e abas de 2,8 mm. (R2-P3.16) | Ver [botao_hotswap/README.md](botao_hotswap/README.md). |

### Pinagem do header Brook (J6) e do JST PH de 4 vias (J8)

Numeração do footprint da placa oficial **GP2040-CE "RP2040 Basic Breakout Board" v5.3E** (OpenStickCommunity/Hardware, arquivo EasyEDA `PCB - RP2040 Baisc Breakout Board v5.3E.json`, conector H1 = PZ254V-12-20P, LCSC C492427): pinos ímpares numa fileira, pares na outra, 1 e 2 na mesma ponta. Nomes Brook: 1P = B3, 2P = B4, 3P = R1, 4P = L1, 1K = B1, 2K = B2, 3K = R2, 4K = L2.

| Pino | Sinal | Pino | Sinal |
|------|-------|------|-------|
| 1 | VCC no padrão — **sem ligação** | 2 | VCC no padrão — **sem ligação** |
| 3 | GND | 4 | GND |
| 5 | L2 (4K) | 6 | R2 (3K) |
| 7 | B2 (2K) | 8 | B1 (1K) |
| 9 | GND | 10 | L1 (4P) |
| 11 | R1 (3P) | 12 | B4 (2P) |
| 13 | B3 (1P) | 14 | S2 (Start) |
| 15 | A1 (Home) | 16 | S1 (Select) |
| 17 | LEFT | 18 | RIGHT |
| 19 | DOWN | 20 | UP |

O manual da Brook numera o conector ao contrário (VCC nos pinos 19 e 20): é o mesmo par físico, marcado com "1" na serigrafia. **Os pinos de VCC ficam sem ligação** (a Focus Attack avisa para não usá-los). **Confira com multímetro** a ponta do seu chicote antes de ligar: fabricantes de chicote divergem.

JST PH de 4 vias (mesma placa, CN12 = S4B-PH-K-S, LCSC C157926): 1 = A2 (**sem ligação**: este controle não tem A2), 2 = L3, 3 = R3, 4 = GND.

Chicotes que encaixam: "20-pin joystick/button harness" para Brook UFB / GP2040-CE (Focus Attack e similares, com terminais de 2,8 mm na outra ponta) e o "4-pin harness" da Brook. A barra 2x10 é **sem caixa** (como na placa oficial): marque o pino 1 no plugue.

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
| Header Brook 2x10 (J6, opcional, v2.1) | pino 1 em (69,60; 7,50); fileira ímpar em y = 7,50 e par em y = 10,04, pinos 1/2 na ponta da direita e 19/20 em x = 46,74; corpo de x = 44,9 a 71,4, y = 5,7 a 11,9. Barra macho de 8,5 mm de altura; o plugue do chicote sobe ~9 mm além disso (não medido) |
| JST PH 4 vias (J8, opcional, v2.1) | pinos em y = 8,5, x = 87,5 (1, A2) / 85,5 / 83,5 / 81,5 (4, GND); entrada **lateral virada para a borda de cima**, corpo de x = 79,0 a 90,0, y = 1,7 a 10,4 |
| JST PH 2 vias da trava (J7, opcional, v2.1) | pino 1 (sinal) em (78,5; 55,0), pino 2 (GND) em (80,5; 55,0); entrada por cima, corpo de x = 76,0 a 83,0, y = 52,8 a 58,3 |
| Jacks 3,5 mm (J30, J31, J32 = B1, B2, B3; opcionais, v2.1) | centro em x = 22,5 / 31,5 / 40,5; **boca na borda de cima (y = 0)**, corpo até y = 15,0; cada um ocupa ±4,4 mm em x. Altura do eixo do plugue: confira no jack comprado (Switronic ST-005-G no footprint) |
| Área sem cobre (antena) | x de 49,2 a 68,2, y de 18,8 a 34,6 |
| Face de baixo | só cobre, máscara e serigrafia: nenhum componente |

## Como gerar

Tudo sai dos scripts em `scripts/`. Corrija sempre o gerador, nunca os arquivos `.kicad_*` nem os de `fab/`.

```bash
hardware/scripts/build.sh                     # footprints + esquemático + ERC + PCB + DRC (~2,5 min)
hardware/scripts/export_fab.sh                # Gerber, furação, BOM, CPL (+ conferência), PDF, STEP, renders
python3 hardware/scripts/conferir_regeneracao.py  # o versionado é o que os scripts geram?
hardware/botao_hotswap/scripts/build.sh       # placa do botão hot-swap (projeto separado)
```

| Script | Função |
|--------|--------|
| `gen_footprints.py` | Footprint e modelo 3D do JST NH (catálogo da JST) e cópia do footprint do USB-C sem a serigrafia que cairia fora da borda, com um modelo 3D simples (a biblioteca do KiCad 9 não traz o STEP dele). Os STEP só são refeitos com o CadQuery (`.venv-cad` na raiz); sem ele, ficam os versionados |
| `gen_schematic.py` | Esquemático, ligações e regras de projeto (`.kicad_pro`) |
| `gen_board.py` | Posições, trechos fixos do USB-C, vias de GND, rotas, planos de GND, costura |
| `router.py` | Roteador A* simples (não há autorouter na máquina). Se uma ligação falhar, `gen_board.py` recomeça com as que falharam na frente |
| `jlcpcb-2l-1oz.kicad_dru` | Regras da JLCPCB (kicad-druid, MIT); `gen_schematic.py` copia para `leverless_carrier.kicad_dru` |
| `export_fab.sh` | Pacote de fábrica; `--so-csv PASTA` gera só BOM/CPL |
| `gerar_bom_cpl.py` | BOM da JLCPCB, BOM manual (e a variante de bornes plugáveis) e CPL com a correção de `cpl_correcoes.csv` |
| `cpl_correcoes.csv` | Rotação e deslocamento por footprint (regex), com a fonte de cada linha |
| `conferir_fab.py` | Cruza BOM e CPL com os footprints da placa (roda no fim do `export_fab.sh`) |
| `conferir_regeneracao.py` | Regenera tudo numa pasta temporária e compara com o versionado (esquemático e footprints byte a byte; netlist; posições; `fab/*.csv`) |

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
| Regras da fábrica | `leverless_carrier.kicad_dru` (JLCPCB 2 camadas 1 oz, kicad-druid) | Furos, anéis, folgas furo-furo, máscara, serigrafia (texto ≥ 1 mm, traço ≥ 0,15 mm, 0,15 mm dos pads) e borda |

## Validação (kicad-cli 9.0.8)

- ERC: 0 violações.
- DRC com `--severity-all --schematic-parity` e as regras da JLCPCB: 0 violações, 0 ligações faltando, 0 problemas de paridade.
- `conferir_fab.py`: toda peça numa BOM só, footprint igual ao da placa, LCSC em toda peça montada, CPL = BOM da JLCPCB, posição e rotação de cada linha da CPL iguais às da placa com a correção da tabela.
- `conferir_regeneracao.py`: o versionado bate com o que os scripts geram.
- **Nada disso substitui a bancada**: nenhuma placa v2.x foi fabricada nem testada.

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
4. **Trilhas por baixo do USB-C:** o par D- (A7 com B7) é unido por um trecho curto sob o corpo do receptáculo, coberto pela máscara. Os pads de GND do USB-C (A1/B12 e B1/A12) descem cada um a um via próprio; a blindagem tem rede própria (`USB_SHIELD`).
5. **Conectores opcionais marcados DNP** (J6, J7, J8, J30–J32): ficam na `bom-manual.csv` como "opcional"; a placa funciona sem eles.

## Peças e códigos LCSC

`fab/bom-jlcpcb.csv` tem só o que a JLCPCB monta (SMD, face de cima, 46 peças de 14 tipos). `fab/bom-manual.csv` tem as peças THT de solda manual, os conectores opcionais e os footprints não montados (DNP). A CPL (`fab/cpl-jlcpcb.csv`) tem só as peças SMD montadas.

### Correção da CPL (R2-P2.29)

`scripts/cpl_correcoes.csv` tem uma linha (regex do nome do footprint → rotação somada, deslocamento em mm no referencial do footprint, fonte) para **todo** footprint da CPL; o `gerar_bom_cpl.py` para com erro se aparecer um footprint sem linha, mesmo que a correção seja zero. Hoje:

| Footprint | Correção | Fonte |
|-----------|----------|-------|
| R/C 0603 e 0805, fusível 0805 | 0 | passivo simétrico |
| SOT-23-6 (U1–U6) | +180° | Fabrication-Toolkit (`plugins/transformations.csv`, commit 038cd1d). O JLCKicadTools (commit 50ab537) diz −90°: **as tabelas divergem** |
| D_SMA (D1, D2) | 0 | nenhuma tabela corrige; a faixa do catodo é o que importa |
| USB-C HRO TYPE-C-31-M-12 | +180° | JLCKicadTools (`cpl_rotations_db.csv`, commit 50ab537) |

**Ação do dono antes do primeiro pedido:** na pré-visualização da JLCPCB, conferir o pino 1 dos seis SOT-23-6 (no SRV05-4 da UMW, C2687126, o pino 1 é o do chanfro/ponto do datasheet), a faixa do catodo do D1 e do D2 e a boca do J5; corrigir a linha da tabela se precisar, guardar as capturas da prévia e marcar `conferido_na_previa_jlcpcb = sim`.

### Códigos LCSC, classe e estoque (R2-P3.18)

Classe e estoque consultados em **2026-12-09** (campo "JLCPCB Part Class" da biblioteca EasyEDA/LCSC e estoque da LCSC nessa data; a JLCPCB pode reclassificar peças a qualquer momento). "—" = não foi possível consultar. Confira de novo no dia do pedido.

| Ref. | Peça | LCSC | Classe | Estoque LCSC (09/12/2026) |
|------|------|------|--------|---------------------------|
| R1–R17, R44 | 330 Ω 1% 0603 (UNI-ROYAL 0603WAF3300T5E) | C23138 | Basic | 470.600 |
| R40, R41 | 5,1 kΩ 1% 0603 (0603WAF5101T5E) | C23186 | Basic | 897.098 |
| R42, R43 | 0 Ω 0603 (0603WAF0000T5E) | C21189 | Basic | 1.782.778 |
| R50–R54 | 100 kΩ 1% 0603 (0603WAF1003T5E) | C25803 | Basic | 1.342 |
| R45 | 2,2 Ω 1% 0603 (0603WAF220LT5E) | C20686 | — | 3.700 (busca na LCSC) |
| R48, F1 | 0 Ω 0805 (0805W8F0000T5E) | C17477 | Basic | 433.289 |
| C20–C25 | 100 nF 50 V X7R 0603 (CC0603KRX7R9BB104) | C14663 | Basic | 0 (sem estoque na consulta) |
| C30 | 4,7 µF 25 V X5R 0805 (Samsung CL21A475KAQNNNE) | C1779 | Basic | 0 (sem estoque na consulta) |
| D1 | SS14, SMA | C2480 | Basic | 383.600 |
| D2 | SMAJ5.0A (MDD), SMA | C113952 | Extended | 35.480 |
| U1–U5 | SRV05-4.TCT (UMW), SOT-23-6 | C2687126 | Extended | — |
| U6 | USBLC6-2SC6 (ST), SOT-23-6 | C7519 | Extended | 28.668 |
| J5 | USB-C 16P HRO TYPE-C-31-M-12 | C165948 | Extended | 3.121 |
| R21–R37 (DNP) | 10 kΩ 1% 0603 | C25804 | Basic | 8.999.650 |
| C1–C17 (DNP) | 1 nF 50 V X7R 0603 (CL10B102KB8NNNC) | C1588 | Basic | 673.512 |
| R49 (DNP) | 1 MΩ 1% 0805 (0805W8F1004T5E) | C17514 | Basic | 203.700 |
| C31 (DNP) | 4,7 nF ≥ 200 V 0805 | — | — | escolher no pedido |
| J10–J26 (manual) | Borne 2 vias 3,5 mm KF350-3.5-2P | C474892 | Extended | 1.420 |
| J4 (manual) | JST B5P-SHF-1AA(LF)(SN) | C265087 | Extended | 5.256 |
| J6 (opcional) | Barra 2x10 2,54 mm PZ254V-12-20P | C492427 | Extended | 2.770 |
| J8 (opcional) | JST S4B-PH-K-S(LF)(SN) | C157926 | Extended | 580 |
| J7 (opcional) | JST B2B-PH-K-S(LF)(SN) | C131337 | Extended | 0 (sem estoque na consulta) |
| J30–J32 (opcional) | Jack 3,5 mm de placa (Switronic ST-005-G ou PJ-307 de 3 terminais equivalente) | — | — | **confira o footprint** com o jack comprado |
| J1, J3, J2 (manual) | Barras fêmea 1x22 e 2x22 (8,5 mm) e macho 1x4, 2,54 mm | — | — | qualquer barra padrão serve |

**Peças Extended montadas pela JLCPCB: 4 tipos** (SRV05-4, USBLC6-2SC6, USB-C, SMAJ5.0A), cada uma com taxa de carga própria. Procurei equivalentes Basic/Preferred para o USBLC6 e o USB-C: a segunda fonte do USBLC6 (UMW, C2687116) também é Extended; o USB-C de 16 pinos SHOU HAN TYPE-C 16PIN 2MD(073) (C2765186, o da placa oficial GP2040-CE) também é Extended **e tem outro footprint**, o que mudaria o furo do case. Não troquei nenhum. As peças com estoque 0 na consulta (C14663, C1779) são Basic e costumam voltar; se não voltarem, qualquer 100 nF X7R 0603 / 4,7 µF X5R 0805 Basic serve.

O footprint dos bornes é o Phoenix PT 1,5/2-3,5-H do KiCad (furo de 1,2 mm, passo de 3,5 mm); o KF350-3.5-2P tem o mesmo passo e cabe nele, mas confira o desenho do fabricante do borne que comprar.

## Bornes plugáveis (opção, R2-P3.15)

A furação dos bornes (passo 3,5 mm, furo de 1,2 mm, pino 1 no mesmo lugar) também recebe um header plugável de 3,5 mm de 2 vias, como o DEGSON 15EDGRC-3.5-02P (ou o MX15EDGRC-3.5-02P, LCSC C5188295) com o plugue 15EDGK-3.5-02P. Não há Gerber separado: a placa é a mesma, muda só a lista de peças (`fab/bom-manual-bornes-plugaveis.csv`). **Antes de pedir:** confira no datasheet o diâmetro dos pinos do header (o furo é de 1,2 mm) e a altura com o plugue encaixado (não medida; o case foi feito para os bornes de parafuso de ~9,2 mm). Os headers de 7 e de 10 vias (um por coluna) não foram feitos: eles levam só os sinais, e o GND de cada botão teria de ir para outro conector, o que muda o desenho da placa.

## Custo estimado

Estimativa em dólar, **sem cotação feita** (refazer a cotação no site é ação do dono) (preços de referência das páginas da JLCPCB/LCSC; frete e impostos de importação à parte):

| Item | Estimativa |
|------|------------|
| 5 PCBs de 120 × 88 mm, 2 camadas, HASL | US$ 7–10 (120 mm passa do limite de 100 × 100 mm da promoção) |
| Montagem SMD de 2 placas (PCBA econômica, uma face) | US$ 8 de taxa + ~US$ 12 de taxa de peça Extended (4 tipos) + ~US$ 2,50 de peças por placa |
| Peças THT por placa (17 bornes, NH, barras) | ~US$ 2–3 |
| Conectores opcionais (Brook, JST PH, jacks) | ~US$ 1–3 por placa, só se quiser |
| **Total de um pedido (5 PCBs, 2 montadas)** | **~US$ 40–50**, mais frete (US$ 15–25 até o Brasil) e impostos |

Sem a montagem da JLCPCB, as peças SMD são soldáveis à mão (0603, SOT-23-6 e SMA); o USB-C de 0,5 mm é o único que pede mais prática.

## Arquivos

- `leverless_carrier.kicad_pro/.kicad_sch/.kicad_pcb`: projeto KiCad.
- `leverless_carrier.pretty/`, `leverless_carrier.3dshapes/`: footprints e modelos 3D do projeto (gerados).
- `fab/gerbers-leverless_carrier.zip`: Gerber (9 camadas) + furação (PTH e NPTH, com mapas) + job.
- `leverless_carrier.kicad_dru`: regras de DRC da JLCPCB (cópia gerada de `scripts/jlcpcb-2l-1oz.kicad_dru`).
- `fab/bom-jlcpcb.csv`, `fab/bom-manual.csv`, `fab/cpl-jlcpcb.csv`: BOM e posicionamento.
- `fab/bom-manual-bornes-plugaveis.csv`: BOM manual da variante de bornes plugáveis.
- `botao_hotswap/`: projeto separado da placa do botão hot-swap.
- `fab/*.pdf`: esquemático e PCB (faces de cima e de baixo).
- `fab/leverless_carrier.step`: modelo 3D.
- `renders/`: SVG e PNG (faces de cima e de baixo; 3D de cima, de baixo e isométrico).
