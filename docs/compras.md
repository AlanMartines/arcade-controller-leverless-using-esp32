# Compras para o primeiro teste real

Lista do que comprar para montar e testar o controle de verdade, com links de **busca** no Mercado Livre e na Shopee. É o complemento prático da [lista de peças (BOM)](bom.md), onde estão as quantidades exatas, os preços de referência e as variantes.

**Sobre os links:** são buscas com os termos certos, não anúncios conferidos. As duas lojas bloqueiam acesso automático, então nenhum anúncio, preço ou estoque foi verificado. Antes de comprar, leia a coluna "Confira no anúncio".

Nada deste projeto foi testado em hardware ainda. Este é o kit para fazer esse primeiro teste.

## 1. Kit mínimo: firmware na bancada

Com isto você grava o firmware, liga no PC e testa USB, modos, SOCD, trava e todos os botões, sem precisar do case.

| Item | Qtd | Mercado Livre | Shopee | Confira no anúncio |
|---|---|---|---|---|
| ESP32-S3 **YD-ESP32-S3 N16R8** | 1 (melhor 2) | [busca](https://lista.mercadolivre.com.br/yd-esp32-s3-n16r8) | [busca](https://shopee.com.br/search?keyword=yd%20esp32%20s3%20n16r8) | Tem de ser **S3**, com **8 MB de flash ou mais** (N8R2, N8R8 ou N16R8), 44 pinos e duas portas USB-C. Com 2, sobra uma de reserva |
| Placa de expansão de bornes ESP32-S3 44 pinos | 1 | [anúncio usado no projeto](https://www.mercadolivre.com.br/-placa-de-expansao-esp32-s3-placa-de-conexao-de-1-a-2-gpio/p/MLB2059963475) · [busca](https://lista.mercadolivre.com.br/placa-expansao-esp32-s3-44-pinos-borne) | [busca](https://shopee.com.br/search?keyword=placa%20expans%C3%A3o%20esp32%20s3%2044%20pinos%20borne) | Modelo "GPIO 1 into 2" (MRD076A), 84,5 × 73,7 mm. Outra placa muda a furação do case |
| Cabo USB-C **com dados** | 1 | [busca](https://lista.mercadolivre.com.br/cabo-usb-c-dados-1m) | [busca](https://shopee.com.br/search?keyword=cabo%20usb%20c%20dados) | Cabo "só carga" não funciona. Plugue com capa de até 12 × 8 mm para passar pela parede do case |
| Botões de arcade 24 mm (snap-in) | 16 (5 no arcade stick) | [busca](https://lista.mercadolivre.com.br/botao-arcade-24mm-sanwa) | [busca](https://shopee.com.br/search?keyword=bot%C3%A3o%20arcade%2024mm) | Sanwa OBSF-24 original ou genérico "tipo Sanwa", com terminal de 2,8 mm |
| Botões de arcade 30 mm (snap-in) | 1 (8 no arcade stick) | [busca](https://lista.mercadolivre.com.br/botao-arcade-30mm-sanwa) | [busca](https://shopee.com.br/search?keyword=bot%C3%A3o%20arcade%2030mm) | Mesmo cuidado. No leverless é o botão UP |
| Kit de fiação arcade com terminal 2,8 mm | 1 | [busca](https://lista.mercadolivre.com.br/kit-fio-arcade-terminal-2.8mm) | [busca](https://shopee.com.br/search?keyword=kit%20fio%20arcade%202.8mm) | Já vem crimpado e com o GND em cadeia. O terminal tem de ser de **2,8 mm**, não de 4,8 mm |
| Ponteiras tubulares isoladas, 0,25 a 0,5 mm² | 1 pacote | [busca](https://lista.mercadolivre.com.br/ponteira-tubular-isolada-0.5mm-kit) | [busca](https://shopee.com.br/search?keyword=ponteira%20tubular%20isolada%200.5mm) | Uma por fio que entra num borne. Não use ponta estanhada ([wiring.md](wiring.md)) |
| Alicate crimpador de ponteira | 1 | [busca](https://lista.mercadolivre.com.br/alicate-crimpador-ponteira-tubular) | [busca](https://shopee.com.br/search?keyword=alicate%20crimpador%20ponteira%20tubular) | Modelo de 0,25 a 10 mm² (tipo "HSC8 6-4") |
| Protoboard, jumpers e botões táteis | 1 kit | [busca](https://lista.mercadolivre.com.br/kit-protoboard-830-jumpers-push-button) | [busca](https://shopee.com.br/search?keyword=kit%20protoboard%20830%20jumper%20push%20button) | Opcional, mas recomendado: testa o firmware em minutos, antes de montar os botões de verdade |

## 2. Medição

Para os testes que dependem de instrumento ([latencia.md](latencia.md), [compatibilidade.md](compatibilidade.md)).

| Item | Mercado Livre | Shopee | Para quê |
|---|---|---|---|
| Analisador lógico USB 24 MHz, 8 canais | [busca](https://lista.mercadolivre.com.br/analisador-logico-usb-24mhz-8-canais) | [busca](https://shopee.com.br/search?keyword=analisador%20l%C3%B3gico%2024mhz%208%20canais) | Latência botão → relatório, pelo pino IO47 e o PulseView |
| Testador USB-C de tensão e corrente | [busca](https://lista.mercadolivre.com.br/testador-usb-tipo-c-tensao-corrente) | [busca](https://shopee.com.br/search?keyword=testador%20usb%20tipo%20c%20corrente) | Consumo real em jogo e no Wi-Fi, para definir o `bMaxPower` (hoje 500 mA) |
| Multímetro digital | [busca](https://lista.mercadolivre.com.br/multimetro-digital) | [busca](https://shopee.com.br/search?keyword=mult%C3%ADmetro%20digital) | Conferir fiação, curtos e GND |

## 3. Opcionais do firmware

| Item | Mercado Livre | Shopee | Confira |
|---|---|---|---|
| Display OLED 0,96" I2C **SSD1306** | [busca](https://lista.mercadolivre.com.br/display-oled-0.96-i2c-ssd1306-128x64) | [busca](https://shopee.com.br/search?keyword=display%20oled%200.96%20i2c%20ssd1306) | SSD1306 de 4 pinos. O SH1106 de 1,3" não é suportado |
| Chave deslizante SS12D00 (trava LOCK) | [busca](https://lista.mercadolivre.com.br/chave-gangorra-deslizante-ss12d00) | [busca](https://shopee.com.br/search?keyword=chave%20deslizante%20ss12d00) | Liga no IO21 e no GND ([pinout.md](pinout.md)) |
| Buzzer piezo **passivo** 3 V, 12 mm | [busca](https://lista.mercadolivre.com.br/buzzer-passivo-3v-12mm) | [busca](https://shopee.com.br/search?keyword=buzzer%20passivo%2012mm) | Tem de ser passivo, não "ativo" |
| Conversor USB-TTL 3,3 V (CP2102 ou CH340) | [busca](https://lista.mercadolivre.com.br/conversor-usb-ttl-cp2102) | [busca](https://shopee.com.br/search?keyword=conversor%20usb%20ttl%20cp2102) | Overlay pela UART jogando em console. Precisa de nível de 3,3 V |
| Jack P2 3,5 mm de painel | [busca](https://lista.mercadolivre.com.br/jack-p2-femea-painel-rosca) | [busca](https://shopee.com.br/search?keyword=jack%20p2%20f%C3%AAmea%20painel) | Entradas de acessibilidade ([acessibilidade.md](acessibilidade.md)) |

## 4. Fixação do case

A impressão 3D fica com uma empresa (seção 6). Isto é o que vai junto na montagem.

| Item | Mercado Livre | Shopee | Quantidade |
|---|---|---|---|
| Inserto térmico M3 de latão, Ø4,4 × 5,7 mm | [busca](https://lista.mercadolivre.com.br/inserto-roscado-m3-latao-impressao-3d) | [busca](https://shopee.com.br/search?keyword=inserto%20roscado%20m3%20lat%C3%A3o) | 7 (o pacote de 50 sobra para a peça de teste). Dispensável se a gráfica instalar |
| Parafuso M3 × 8, Allen (DIN 912) ou abaulado (ISO 7380) | [busca](https://lista.mercadolivre.com.br/parafuso-m3x8-allen-inox) | [busca](https://shopee.com.br/search?keyword=parafuso%20m3x8%20allen) | 7 |
| Parafuso M2 × 6 auto-atarraxante | [busca](https://lista.mercadolivre.com.br/parafuso-m2x6-auto-atarraxante) | [busca](https://shopee.com.br/search?keyword=parafuso%20m2x6%20auto%20atarraxante) | 4 (prendem a placa de expansão) |
| Pés adesivos de PU (bumpon), 10 a 16 mm | [busca](https://lista.mercadolivre.com.br/pe-adesivo-silicone-bumpon-16mm) | [busca](https://shopee.com.br/search?keyword=p%C3%A9%20adesivo%20bumpon%20silicone) | 4. Só se a gráfica não imprimir TPU |

## 5. Só para o arcade stick ou para PS4/PS5

| Item | Mercado Livre | Shopee | Observação |
|---|---|---|---|
| Alavanca **Sanwa JLF-TP-8YT** | [busca](https://lista.mercadolivre.com.br/sanwa-jlf-tp-8yt) | [busca](https://shopee.com.br/search?keyword=sanwa%20jlf%20tp%208yt) | Com o chicote de 5 fios. A "genérica" pode ter outras medidas |
| Conversor **Brook Wingman FGC 2** | [busca](https://lista.mercadolivre.com.br/brook-wingman-fgc-2) | [busca](https://shopee.com.br/search?keyword=brook%20wingman%20fgc%202) | Só para PS4/PS5 ([torneio.md](torneio.md)); é o conversor aceito na EVO |

## 6. Impressão 3D por uma empresa

Os arquivos ficam em `case/saida/` (e nas releases). Mande os `.3mf` se a empresa aceitar, porque já saem na orientação certa; senão, os `.stl`. **Não mande** `montagem_visualizacao.stl`: ele é só para visualizar.

| Peça | Arquivo | Qtd | Material | Como imprimir |
|---|---|---|---|---|
| Peça de teste de encaixe | `teste_encaixe` | 1 | PETG | Face lisa na mesa. **Primeira de todas** |
| Peça de teste de fixação | `teste_fixacao` + `teste_fixacao_macho` | 1 + 1 | PETG | Face lisa na mesa |
| Tampo | `tampo` | 1 | PETG | Face de cima **virada para a mesa**, sem suporte, brim de 5–8 mm |
| Base | `base` | 1 | PETG | Fundo na mesa, sem suporte, brim de 5–8 mm |
| Pés | `pes_tpu` | 4 | **TPU 95A** | Sapata na mesa, 100 % de preenchimento |
| Guia de luz do LED | `guia_luz` | 1 | **PETG natural ou transparente** | Cabeça na mesa, 100 % de preenchimento |
| Tampões (opcional) | `tampao_24`, `tampao_30` | se sobrar furo | PETG | Disco na mesa |

Para o arcade stick (`--alavanca`) ou outras variantes, as peças mudam: veja [case-variantes.md](case-variantes.md).

**Parâmetros** (perfil `case/perfis/petg_04.ini`):
- bico de 0,4 mm e camada de 0,2 mm;
- 4 a 5 perímetros, para os ressaltos dos insertos saírem sólidos;
- 25 % de preenchimento ou mais;
- cerca de 0,8 kg de PETG no total.

**O que perguntar à empresa:**
1. **A mesa tem pelo menos 256 × 256 mm?** Tampo e base têm 248 × 200 mm. Se for menor, gere a variante `--duas-metades` ([case-variantes.md](case-variantes.md)).
2. **Imprimem TPU?** Se não, use pés adesivos de PU (seção 4). A base tem rebaixo para eles.
3. **Instalam insertos térmicos M3?** O furo é de 4,0 mm, para inserto de Ø4,4 × 5,7 mm. Se não instalarem, coloque com ferro de solda a cerca de 10 °C acima da temperatura de impressão do PETG.

**Ordem sugerida:**
1. Encomende só as duas peças de teste. São pequenas e baratas.
2. Confira se o botão encaixa firme e se o inserto entra bem. Se algo ficar frouxo ou apertado, as medidas se ajustam no gerador ([case/README.md](../case/README.md)).
3. Só então encomende o tampo, a base e o resto.

## Ordem do teste real

1. **Seção 1 na protoboard:** grave o firmware ([montagem.md](montagem.md)), ligue no PC e use o teste de botões do configurador. Isso valida USB, modos, SOCD e trava.
2. **Seção 2:** latência e consumo ([latencia.md](latencia.md)).
3. **Case e botões definitivos:** seções 4 e 6.
4. **Relate o resultado:** siga o [roteiro de teste](compatibilidade.md#roteiro-de-teste-em-hardware) e abra uma issue com o formulário [relato de hardware](../.github/ISSUE_TEMPLATE/2-relato-hardware.yml) (ou o de [latência](../.github/ISSUE_TEMPLATE/3-latencia.yml)). É o primeiro dado de hardware real do projeto.
