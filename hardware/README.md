# PCB carrier — Leverless ESP32-S3 v1.0

> **Opcional.** O projeto agora usa por padrão uma placa de expansão de bornes pronta (ver [../docs/wiring.md](../docs/wiring.md) e o case em [../case/](../case/)). Esta PCB continua disponível como alternativa, para a DevKitC-1 oficial (fileiras a 22,86 mm). O case atual **não** tem suportes para ela.

Placa de 100 × 75 mm, 2 camadas, onde a ESP32-S3-DevKitC-1 encaixa em dois barramentos fêmea 1x22. Cada botão tem um conector JST-XH de 2 pinos (pino 1 = sinal, pino 2 = GND). O mapa de pinos vem de [../docs/pinout.md](../docs/pinout.md): o gerador lê esse arquivo e para com erro se algum pino divergir.

## Como gerar

Tudo sai dos scripts em `scripts/`. Corrija sempre o gerador, nunca os arquivos `.kicad_*` nem os de `fab/`.

```bash
hardware/scripts/build.sh       # esquemático + PCB + ERC/DRC
hardware/scripts/export_fab.sh  # Gerber, furação, BOM, CPL, PDF, STEP, renders
```

| Script | Função |
|--------|--------|
| `gen_schematic.py` | Esquemático e regras de projeto (`.kicad_pro`) |
| `gen_board.py` | Posicionamento, plano de GND, costura de vias |
| `router.py` | Roteador simples (não há autorouter na máquina) |

## Regras de projeto

| Regra | Padrão do projeto | Nesta placa |
|-------|-------------------|-------------|
| Trilha de sinal | ≥ 0,25 mm | 0,25 mm |
| Trilha de alimentação | ≥ 0,6 mm | 0,6 mm (3V3, só alimenta o conector EXP) |
| Folga | ≥ 0,2 mm | 0,2 mm |
| Via | 0,6 / 0,3 mm | 0,6 / 0,3 mm (59 vias de costura de GND) |
| Plano de GND | Nas duas faces | Sim |
| Espessura | 1,6 mm | 1,6 mm |
| Camadas | 2 | 2 |
| Fabricação mínima | 6/6 mil (0,15 mm) | Folga e trilha mínimas de 0,2/0,25 mm, acima do mínimo |
| Furo mínimo | 0,3 mm | 0,3 mm (vias); pads de 1,0 mm; furos M3 de 3,2 mm |

## Validação (kicad-cli 9.0.8)

- ERC: 0 violações.
- DRC com `--severity-all --schematic-parity`: 0 violações, 0 ligações faltando, 0 problemas de paridade.

## Exceções técnicas

1. **Alívio térmico com no mínimo 1 *spoke*** (`min_resolved_spokes = 1`, o padrão do KiCad é 2). O pad 2 (GND) do conector B2 (J15) só consegue 1 *spoke* na face superior por causa das trilhas vizinhas. Ele está ligado por completo pelo plano de GND da face inferior, e o conector é de botão, sem corrente relevante.
2. **Sem modelo 3D da DevKitC-1.** O STEP e os renders mostram só a carrier; o contorno da DevKit está na camada de fabricação. As medidas usadas (25,40 × 62,865 mm, fileiras a 22,86 mm, passo de 2,54 mm) vêm do desenho oficial da Espressif ([DXF da DevKitC-1 v1.1](https://dl.espressif.com/dl/schematics/esp_idf/DXF_ESP32-S3-DevKitC-1_V1.1_20220429.dxf)) e do [guia v1.1](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html). Para checar interferências do case, inclua o STEP da DevKit quando ele estiver disponível.
3. **Área de exclusão sob a antena** da DevKit: sem cobre, trilhas ou vias, para não prejudicar o rádio, que fica disponível para uso futuro.

## Pendências mecânicas (conferir na montagem)

- A ponta da DevKit com as portas USB-C fica cerca de 1 mm para fora da borda da placa. Confirme que a altura dos barramentos fêmea deixa os plugues USB-C livres da carrier.
- As peças são todas PTH para soldar à mão; o CPL serve só de referência. A BOM não tem códigos LCSC.

## Arquivos

- `leverless_carrier.kicad_pro/.kicad_sch/.kicad_pcb`: projeto KiCad.
- `fab/gerbers-leverless_carrier.zip`: Gerber + furação (PTH e NPTH) + job.
- `fab/bom-jlcpcb.csv`, `fab/cpl-jlcpcb.csv`: BOM e posicionamento.
- `fab/*.pdf`: esquemático e PCB.
- `fab/leverless_carrier.step`: modelo 3D.
- `renders/`: SVG e PNG (faces superior e inferior; 3D superior, inferior e isométrico).
