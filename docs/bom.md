# Lista de peças e case

## Eletrônica

| Qtd | Peça | Observação |
|-----|------|------------|
| 1 | DevKit ESP32-S3 de 44 pinos, clone **YD-ESP32-S3** (N8R2, N8R8 ou N16R8; placa de 27,94 mm, fileiras a 25,4 mm) | Precisa ser **S3** (USB nativo). É a que encaixa na placa de expansão abaixo. A DevKitC-1 oficial da Espressif tem fileiras a 22,86 mm e **não** encaixa nela. |
| 1 | Placa de expansão de bornes para ESP32-S3 44 pinos (MRD076A, "GPIO 1 into 2", 84,5 × 73,7 mm) | **Padrão**, no lugar da PCB própria. Bornes de parafuso de passo 3,5 mm. |
| 4 | Parafuso M2 × 6 auto-atarraxante | Prende a placa de expansão nos suportes da base. |
| 1 | Cabo USB-C com **dados** | Muitos cabos baratos só carregam. O plugue entra ~16 mm pela parede: use cabo com capa do plugue de até 12 × 8 mm, ou uma extensão USB-C de painel. |
| 17 | Botões | Ver opções abaixo. |
| 34 | Terminal fêmea para aba de 2,8 × 0,5 mm (ex.: TE 170048-2) | Lado do botão. |
| ~5 m | Fio AWG 22–24 | Sinal de cada botão até o borne + um fio de GND em cadeia. |
| 1 | PCB carrier (opcional) | Alternativa à placa de expansão. Arquivos em `hardware/fab/` para JLCPCB/PCBWay. |
| 2 | Barra de pinos fêmea 1x22, 2,54 mm | Só com a PCB: a DevKit fica encaixada, removível. |
| 17 | Conector JST-XH 2 pinos vertical (macho, de placa) | Só com a PCB. |
| 1 | Barra de pinos 1x4, 2,54 mm | Só com a PCB (conector EXP, opcional). |
| 4 | Parafuso M3 + espaçador | Só com a PCB carrier. |

### Extras opcionais

| Qtd | Peça | Observação |
|-----|------|------------|
| 1 | Display OLED SSD1306 128×64 I²C (4 pinos, 0,96") | Mostra modo, SOCD, perfil, trava, os botões apertados e o menu de ajustes. Bornes IO41/IO42 + 3V3 + GND. Modelos SH1106 (1,3") não são suportados. Case com janela: `gerar_case.py --oled`. |
| 4 | Parafuso M2 × 5 auto-atarraxante (para plástico) | Só com o display: prende o módulo nos pinos impressos por baixo do tampo. |

## Opções de botão

| Tipo | Prós | Contras |
|------|------|---------|
| Arcade 30 mm (Sanwa OBSF-30, Crown, Qanba Gravity) para direções e ações, 24 mm para auxiliares | Padrão de leverless, sensação "de fliperama" | Case mais alto (~40 mm de profundidade) |
| Switches de teclado (Kailh Choc low-profile ou MX) com keycaps | Mais barato, mais fino, troca fácil (hot-swap) | Precisa de placa para prender os switches (impressa ou cortada a laser) |
| Botão arcade com switch de teclado interno (estilo Gravity/"Kailh arcade") | Melhor dos dois | Mais caro |

## Alavanca (só na versão arcade stick)

| Qtd | Peça | Observação |
|-----|------|------------|
| 1 | Alavanca **Sanwa JLF-TP-8YT** (com placa de montagem e chicote de 5 fios) | Gate quadrado de fábrica. Clones existem, mas as medidas podem mudar: confira com o gabarito. |
| 4 | Parafuso M4 de cabeça escareada (chata) × 12 mm + porca | Prendem a placa da alavanca por baixo do tampo; a cabeça fica embutida na face de cima. |
| — | Sem os 4 botões de direção | A versão com alavanca usa 13 botões: 8 de 30 mm e 5 de 24 mm. |

## Case

- **Impresso em 3D**: o case todo é grande (~400 × 200 mm), maior que a mesa de impressoras comuns. Divida em 2–3 partes encaixadas com parafusos, ou imprima só o tampo (com a furação) e use a base de madeira/MDF.
- **Acrílico ou MDF cortado a laser**: sanduíche de camadas (tampo, espaçadores, fundo), barato e rígido. Bom para botões de 30 mm.
- **Caixa pronta**: caixas plásticas "patola" ou de ferramenta funcionam para protótipo, furando com serra-copo de 30 mm / 24 mm.

Dicas:
- Ponha pés de borracha antiderrapante embaixo; leverless escorrega no colo.
- Deixe a porta `USB` da DevKit (ou um cabo USB-C painel) acessível na lateral.
- Mantenha os botões auxiliares (S1, S2, A1) longe dos de jogo para não apertar Start sem querer no meio da luta. Se quiser, dá para trocar depois por uma tampa ou trava.
