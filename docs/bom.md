# Lista de peças e case

## Eletrônica

| Qtd | Peça | Observação |
|-----|------|------------|
| 1 | ESP32-S3-DevKitC-1 (N8, N8R8 ou N16R8) | Precisa ser **S3** (USB nativo). Clones servem; confira a pinagem impressa. |
| 1 | Cabo USB-C com **dados** | Muitos cabos baratos só carregam. |
| 17 | Botões | Ver opções abaixo. |
| 1 | Kit de fios | JST-XH 2 pinos (com a PCB) ou terminais 2,8/4,8 mm (botão arcade). |
| 1 | PCB carrier (opcional) | Arquivos em `hardware/fab/` para JLCPCB/PCBWay. |
| 2 | Barra de pinos fêmea 1x22, 2,54 mm | Só com a PCB: a DevKit fica encaixada, removível. |
| 17 | Conector JST-XH 2 pinos vertical (macho, de placa) | Só com a PCB. |
| 1 | Barra de pinos 1x4, 2,54 mm | Só com a PCB (conector EXP, opcional). |
| 4 | Parafuso M3 + espaçador | Fixação da PCB no case. |

## Opções de botão

| Tipo | Prós | Contras |
|------|------|---------|
| Arcade 30 mm (Sanwa OBSF-30, Crown, Qanba Gravity) para direções e ações, 24 mm para auxiliares | Padrão de leverless, sensação "de fliperama" | Case mais alto (~40 mm de profundidade) |
| Switches de teclado (Kailh Choc low-profile ou MX) com keycaps | Mais barato, mais fino, troca fácil (hot-swap) | Precisa de placa para prender os switches (impressa ou cortada a laser) |
| Botão arcade com switch de teclado interno (estilo Gravity/"Kailh arcade") | Melhor dos dois | Mais caro |

## Case

- **Impresso em 3D**: o case todo é grande (~400 × 200 mm), maior que a mesa de impressoras comuns. Divida em 2–3 partes encaixadas com parafusos, ou imprima só o tampo (com a furação) e use a base de madeira/MDF.
- **Acrílico ou MDF cortado a laser**: sanduíche de camadas (tampo, espaçadores, fundo), barato e rígido. Bom para botões de 30 mm.
- **Caixa pronta**: caixas plásticas "patola" ou de ferramenta funcionam para protótipo, furando com serra-copo de 30 mm / 24 mm.

Dicas:
- Ponha pés de borracha antiderrapante embaixo; leverless escorrega no colo.
- Deixe a porta `USB` da DevKit (ou um cabo USB-C painel) acessível na lateral.
- Mantenha os botões auxiliares (S1, S2, A1) longe dos de jogo para não apertar Start sem querer no meio da luta. Se quiser, dá para trocar depois por uma tampa ou trava.
