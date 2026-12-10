# Placa de botão hot-swap MX (opcional)

> Projeto separado da carrier, gerado só por código (`scripts/gerar.py`, KiCad 9). **Nada aqui foi fabricado nem testado.** Item R2-P3.16 da pesquisa de melhorias.

Uma placa redonda por botão: a chave MX encaixa por cima num soquete hot-swap soldado por baixo, e duas abas macho de 2,8 × 0,5 mm (tipo "faston 110") saem por baixo para os terminais de 2,8 mm do chicote. Assim dá para trocar a chave sem solda e ligar no chicote padrão (inclusive o Brook de 20 vias, que usa terminais de 2,8 mm).

| Item | Valor |
|------|-------|
| Placa | redonda, Ø 22 mm, **1,2 mm de espessura** (peça no pedido), 2 camadas |
| Chave | MX de 3 ou 5 pinos (furo central de 4 mm, pinos guia de 1,75 mm em ±5,08 mm) |
| Soquete | Kailh CPG151101S11 (LCSC C2803348), por baixo. Furos de 3,0 mm em (−3,81; −2,54) e (2,54; −5,08); pads de 2,55 × 2,5 mm em (−7,085; −2,54) e (5,842; −5,08), como nos footprints abertos de teclado (ai03/keebio) |
| Abas | J1 = SINAL em (0; 8,8), J2 = GND em (8,8; 1,0), fora do corpo da chave (14 × 14 mm). Fenda metalizada de 3,1 × 0,9 mm, genérica: **confira com o desenho da aba comprada** (ex.: Keystone 4903, TE 735187-2). As abas de 0,8 mm de espessura (de 4,8 mm, "187") **não** servem: abrem demais o terminal de 2,8 mm |
| Ligação | SINAL → pino 1 do borne do botão na carrier (ou o fio do chicote); GND → pino 2 |

Coordenadas em mm a partir do centro da placa, vista de cima, y para baixo.

```bash
hardware/botao_hotswap/scripts/build.sh   # footprints, esquemático, ERC, placa, DRC (regras da JLCPCB) e fab/
```

`fab/`: Gerber + furação (zip), PDFs do esquemático e das duas faces, SVG e `bom.csv`. ERC e DRC (`--severity-all --schematic-parity`) com 0 violações.

**Falta (fora deste projeto):** o suporte impresso de 24 mm e de 30 mm que segura a placa no furo do tampo (área do case) e a versão para Kailh Choc (não feita).

Fontes: [OSBCH](https://github.com/Armastardo/OSBCH), [suporte da MakerWorld](https://makerworld.com/en/models/1454555), [Kailh CPG151101S11 na LCSC](https://www.lcsc.com/product-image/C2803348.html), [aba Keystone na Digi-Key](https://www.digikey.com.br/en/products/detail/keystone-electronics/4906/303922).
