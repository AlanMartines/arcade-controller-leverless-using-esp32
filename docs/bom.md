# Lista de peças (BOM)

Lista completa para montar as duas versões, com quantidades conferidas no gerador do case e preços em reais de **dezembro de 2026**.

**Sobre os preços:**
- **Lido** = preço lido na página da loja em dezembro de 2026. Pode ter mudado.
- **Estimativa** = faixa típica, **não conferida** numa loja (as lojas grandes bloqueiam acesso automático). O link leva a uma busca; confira antes de comprar.
- Frete não incluído. Para compras de fora, veja o aviso de importação em [pesquisa-case.md](pesquisa-case.md#11-onde-comprar-no-brasil).

As quantidades de parafusos, insertos e ímãs vêm de `case/gerar_case.py` e dos relatórios em `case/saida/` (o gerador descarta os ressaltos que colidem com botões, alavanca ou display, por isso o número muda entre as versões).

## Resumo por versão

| Versão | O que muda | Custo estimado |
|---|---|---|
| **Leverless** (padrão) | 17 botões: 1 de 30 mm (UP) + 16 de 24 mm | ~R$ 510–690 com Sanwa originais; ~R$ 320–510 com botões genéricos |
| **Arcade stick** (`--alavanca`) | Alavanca Sanwa JLF + 13 botões: 8 de 30 mm + 5 de 24 mm | ~R$ 650–840 com Sanwa originais |

As faixas somam as peças obrigatórias das seções 1 a 4 (eletrônica, botões, fiação, fixação e filamento), com os preços lidos e as estimativas. Não incluem impressora, ferramentas, frete nem os opcionais. Como a maior parte das linhas é estimativa, trate o total como ordem de grandeza.

## 1. Eletrônica (as duas versões)

| Qtd | Peça | Preço (R$) | Fonte | Observação |
|---|---|---|---|---|
| 1 | DevKit ESP32-S3 de 44 pinos, clone **YD-ESP32-S3** (N8R2, N8R8 ou N16R8; placa de 27,94 mm, fileiras a 25,4 mm) | 50–90 | Estimativa ([busca](https://lista.mercadolivre.com.br/yd-esp32-s3-n16r8)) | Precisa ser **S3** (USB nativo) e ter **8 MB de flash ou mais** (o gravador web pede isso). A DevKitC-1 oficial da Espressif tem fileiras a 22,86 mm e **não** encaixa na placa de expansão abaixo (encaixa na carrier v2, seção 6) |
| 1 | Placa de expansão de bornes para ESP32-S3 44 pinos (MRD076A, "GPIO 1 into 2", 84,5 × 73,7 mm) | 30–60 | Estimativa ([anúncio usado no projeto](https://www.mercadolivre.com.br/-placa-de-expansao-esp32-s3-placa-de-conexao-de-1-a-2-gpio/p/MLB2059963475)) | Bornes de parafuso de passo 3,5 mm. O [expansor da Usinainfo](https://www.usinainfo.com.br/esp32/expansor-com-borne-para-esp32-s3-devkitc-1-44-pinos-9136.html) (R$ 33,73, lido em 06/12/2026) é **outra placa**, com outra furação: o case precisaria de ajuste |
| 4 | Parafuso M2 × 6 auto-atarraxante | 5–10 (pacote) | Estimativa | Prende a placa de expansão nos 4 suportes da base |
| 1 | Cabo USB-C com **dados** | 20–40 | Estimativa | Muitos cabos baratos só carregam. O plugue entra ~16 mm pela parede: use cabo com capa do plugue de até 12 × 8 mm, ou a extensão de painel (opcionais) |

## 2. Botões

Os botões de encaixe (snap-in) japoneses são o padrão do case. A peça `teste_encaixe` confere o furo e a espessura da trava antes de imprimir o tampo.

| Versão | 30 mm | 24 mm | Total |
|---|---|---|---|
| Leverless | 1 (UP) | 16 (direções, 8 de ação, Select, Start, Home, L3, R3) | 17 |
| Arcade stick | 8 (ação, layout Vewlix) | 5 (Select, Start, Home, L3, R3) | 13 |

| Peça | Preço unitário (R$) | Fonte |
|---|---|---|
| Sanwa OBSF-30 original | 17,00 | Lido, [Ultra Arcade](https://shop.ultraarcadebh.com.br/products/sanwa-obsf-30) |
| Sanwa OBSF-24 original | 17,00 | Lido, [Ultra Arcade](https://shop.ultraarcadebh.com.br/products/sanwa-obsf-24) |
| Botão genérico "tipo Sanwa" 30 mm | 6,00 | Lido, [Ultra Arcade](https://shop.ultraarcadebh.com.br/products/sanwa-generico-30mm) |
| Botão genérico "tipo Sanwa" 24 mm | 6,00 | Lido, [Ultra Arcade](https://shop.ultraarcadebh.com.br/products/sanwa-generico-24mm) |
| 10 × Sanwa OBSF | 120,00 (o pacote) | Lido em 06/12/2026, [Arcade Instinct](https://www.arcadeinstinct.com.br/10-botoes-sanwa-obsf) |

Totais com Sanwa originais: leverless 17 × 17 = **R$ 289**; arcade stick 13 × 17 = **R$ 221**. Com genéricos: R$ 102 e R$ 78.

Outras opções de botão (switch de teclado, Qanba, Seimitsu) estão em [pesquisa-case.md](pesquisa-case.md).

## 3. Fiação

| Qtd (leverless / arcade stick) | Peça | Preço (R$) | Fonte | Observação |
|---|---|---|---|---|
| 34 / 26 | Terminal fêmea para aba de 2,8 × 0,5 mm (ex.: TE 170048-2) | 10–25 (pacote de 50–100) | Estimativa | 2 por botão. A alavanca já vem com chicote |
| ~5 m / ~4 m | Fio AWG 22–24, de preferência em várias cores | 15–30 | Estimativa | Sinal de cada botão até o borne, mais o GND (ver [wiring.md](wiring.md)) |
| ~10 | Abraçadeira de nylon pequena (2,5 × 100 mm) | 5–10 (pacote de 100) | Estimativa | Para prender os feixes de fio, longe dos parafusos |

Kits de fiação de arcade "quick disconnect" já vêm com os terminais crimpados e o GND em cadeia. Servem, desde que o terminal seja de 2,8 mm.

## 4. Case e fixação

| Qtd (leverless / arcade stick) | Peça | Preço (R$) | Fonte | Observação |
|---|---|---|---|---|
| 7 / 5 | Inserto térmico M3 de latão, ~5,7 mm de comprimento, Ø externo 4,4 mm | 10–20 (pacote de 50) | Estimativa | Vai nos ressaltos da base. O furo-guia do case é de 4,0 mm |
| 7 / 5 | Parafuso M3 × 8, cabeça abaulada (ISO 7380) ou cilíndrica (DIN 912) | 10–20 (pacote) | Estimativa | Prende o tampo nos insertos |
| 1 | Guia de luz impressa (`guia_luz`) em PETG natural/transparente a 100 % de preenchimento (~0,9 g), ou bastão de acrílico de Ø5 × ~34 mm | – | – | Leva o LED de status da DevKit até o tampo. A posição do LED na YD-ESP32-S3 é estimativa: meça a sua placa |
| 4 | Pés impressos em **TPU 95A** (`pes_tpu.stl`) | 5–10 de filamento | Estimativa | Se não tiver TPU, use pés de borracha adesivos |
| ~0,6–0,8 kg | Filamento PETG para tampo e base | 60–90 | Estimativa | Tampo + base pesam ~510 g no leverless padrão (estimativa do gerador). Recomendações de impressão em [case-variantes.md](case-variantes.md) |

### Só no arcade stick

| Qtd | Peça | Preço (R$) | Fonte | Observação |
|---|---|---|---|---|
| 1 | Alavanca **Sanwa JLF-TP-8YT** (com placa de montagem e chicote de 5 fios) | 199,99 | Lido, [Ultra Arcade](https://shop.ultraarcadebh.com.br/products/sanwa-jlf-tp-8yt) | Gate quadrado de fábrica. A "JLF genérica" (R$ 79,99, mesma loja) pode ter medidas diferentes: confira com o `gabarito_alavanca` |
| 4 | Parafuso M4 × 12 de cabeça escareada (chata) + porca | 5–10 | Estimativa | Prendem a placa da alavanca por baixo do tampo |
| 4 | Inserto térmico M3 (o mesmo do tampo) | (mesmo pacote) | Estimativa | Para a tampa do alçapão no fundo, por onde se troca o gate sem abrir o tampo |
| 4 | Parafuso M3 × 6 de cabeça abaulada (ISO 7380) | 5–10 (pacote) | Estimativa | Prende a tampa do alçapão (`tampa_alcapao`, peça impressa a mais) |

## 5. Opcionais

| Qtd | Peça | Preço (R$) | Fonte | Observação |
|---|---|---|---|---|
| 1 | Display OLED SSD1306 128×64 I²C, 4 pinos, 0,96" | 20–35 | Estimativa | Mostra modo, SOCD, perfil, trava e o menu. Modelos SH1106 (1,3") não são suportados. Case: `--oled` |
| 4 | Parafuso M2 × 5 auto-atarraxante (para plástico) | 5 (pacote) | Estimativa | Só com o display |
| 1 | Chapa de acrílico de 2 mm, cortada a laser: 231,4 × 183,4 mm (leverless) ou 244 × 220 mm (arcade stick) | 40–90 (corte incluso) | Estimativa | Variante `--acrilico`. O gabarito DXF/SVG sai do gerador |
| 8 + 8 | Ímã de neodímio 10 × 3 mm (8) e disco de aço de ~10 mm × 1 mm ou arruela (8) | 20–40 | Estimativa | Só com `--acrilico`: os ímãs vão no tampo, e os discos de aço são colados sob o acrílico nas posições marcadas no gabarito |
| 1 | Chapa de aço de até **89 × 69 × 3 mm** (lastro) | 10–30 | Estimativa | Encaixa na moldura do fundo da base. Dá peso e firmeza no colo (~145 g). Com `--carrier-v2`, até 74 × 69 × 3 mm |
| 34 | Terminal fêmea **bandeira** para aba de 2,8 mm (ex.: TE 141352-1) | – | Estimativa | Variante `--terminal-bandeira` (case 8 mm mais baixo), no lugar dos terminais retos. Largura do terminal estimada; confira o estoque |
| 1 | Peça impressa `protecao_aux` | – | – | Variante `--protecao-aux`: arruela com anel em volta de Select, Start e Home |
| 1 | Extensão USB-C de painel com 2 furos M3 a 18 mm (ex.: SparkFun) + 1 abraçadeira | 30–60 | Estimativa | Variante `--usb-painel`. Confira a distância dos furos no conector comprado |


## 6. PCB carrier v2 (opcional)

Só se quiser a PCB própria em vez da placa de expansão de bornes pronta, que continua sendo o padrão. A v2 aceita a **DevKitC-1** oficial (fileira interna) e a **YD-ESP32-S3** (fileira externa), tem bornes de parafuso, proteção ESD em cada canal, resistor série, USB-C próprio e um conector para o chicote da JLF. **Nunca foi fabricada nem testada.** Arquivos em `hardware/fab/` para a JLCPCB; detalhes e códigos LCSC em [hardware/README.md](../hardware/README.md). Case: `gerar_case.py --carrier-v2` (248 × 249 mm, USB-C da placa na parede da frente).

| Qtd | Peça | Observação |
|---|---|---|
| 1 | PCB carrier v2 (120 × 88 mm, 2 camadas) | 5 unidades costumam ser o mínimo do fabricante |
| 35 | Peças SMD montadas pela JLCPCB | Lista em `hardware/fab/bom-jlcpcb.csv`: 17 × 330 Ω, 5 × SRV05-4, USBLC6-2SC6, USB-C (HRO TYPE-C-31-M-12), SS14, 2 × 5,1 kΩ, 2 × 0 Ω, 6 × 100 nF |
| 1 + 1 | Barra fêmea 1×22 e barra fêmea 2×22, 2,54 mm, 8,5 mm de altura | A DevKit fica encaixada, removível |
| 17 | Borne de parafuso 2 vias, passo 3,5 mm (KF350-3.5-2P, LCSC C474892) | Um por botão: 1 = sinal, 2 = GND |
| 1 | JST NH B5P-SHF-1AA (LCSC C265087) | Conector da alavanca JLF. O chicote precisa do housing **H5P-SHF-AA** na ponta da placa |
| 1 | Barra macho 1×4, 2,54 mm | Conector EXP, para o display |
| 4 | Parafuso M3 × 8 auto-atarraxante | Prende a PCB nos 4 suportes impressos da base (no lugar dos M2 × 6) |
| 17 + 17 | 10 kΩ e 1 nF (opcionais, não montados) | Lista em `hardware/fab/bom-manual.csv`. Só juntos, e só se houver ruído |

Com a carrier v2 a fiação muda: 2 fios por botão até o borne (34 fios), sem GND em cadeia ([wiring.md](wiring.md#com-a-pcb-carrier-v2-opcional)).

Custo estimado: ~US$ 35–45 por pedido (5 PCBs, 2 montadas), mais frete e impostos. **Sem cotação feita**; o estoque das peças LCSC não foi conferido.

## Ferramentas

- Chave de fenda pequena (bornes de 3,5 mm).
- Alicate de crimpar para terminais de 2,8 mm, alicate de corte e desencapador.
- Ferro de solda, só para os insertos térmicos (~220 °C).
- Paquímetro, para conferir as medidas antes de imprimir.
- Multímetro, para conferir as cores do chicote da alavanca.

## Dicas

- Ponha pés antiderrapantes: o leverless escorrega no colo.
- Mantenha os botões auxiliares (S1, S2, A1) longe dos de jogo. Use a [trava](uso.md#trava-modo-torneio) em torneio.
- Compre alguns terminais e botões de reserva: as travas do Sanwa são frágeis.
