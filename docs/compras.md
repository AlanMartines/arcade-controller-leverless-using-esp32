# Compras para o primeiro teste real

Lista do que comprar para montar e testar o controle de verdade, com links de anúncios do Mercado Livre e da Shopee (ou de busca, quando não houve anúncio que batesse). É o complemento prático da [lista de peças (BOM)](bom.md), onde estão as quantidades exatas, os preços de referência e as variantes.

**Sobre os links:** são anúncios achados pela busca web em 10/12/2026, sem abrir as páginas das lojas, que bloqueiam acesso automático. Estoque, preço atual e fotos **não** foram conferidos, e anúncio sai do ar. Quando não achei anúncio direto que batesse, fica o link de busca. Antes de comprar, leia a coluna "Confira no anúncio". Os preços citados são os que apareceram na busca e mudam.

**Obrigatório ou opcional:** a coluna "Precisa?" marca como obrigatório só as peças e produtos que vão no controle. **Ferramentas** (alicate, multímetro, protoboard, analisador lógico e testador USB-C) ficam como opcionais, porque nem todo mundo vai ter: use a sua, peça emprestada ou compre se precisar. Sem o alicate, as ponteiras precisam ser crimpadas por alguém que tenha um. "Recomendado" quer dizer que ajuda muito; os outros opcionais só servem a recursos extras (OLED, trava, buzzer, overlay, acessibilidade, latência, arcade stick e PS4/PS5).

Nada deste projeto foi testado em hardware ainda. Este é o kit para fazer esse primeiro teste.

## 1. Kit mínimo: firmware na bancada

Com isto você grava o firmware, liga no PC e testa USB, modos, SOCD, trava e todos os botões, sem precisar do case.

| Item | Precisa? | Qtd | Mercado Livre | Shopee | Confira no anúncio |
|---|---|---|---|---|---|
| ESP32-S3 **YD-ESP32-S3 N16R8** | **Obrigatório** | 1 (melhor 2) | [WROOM-1 N16R8 dual USB-C](https://produto.mercadolivre.com.br/MLB-3223525782-placa-esp32-s3-wroom-1-n16r8-wifi-bluetooth-dual-usb-c-_JM) · [N16R8 dual USB](https://www.mercadolivre.com.br/esp32-s3-n16r8-com-16mb-flash-8mb-psram-dual-usb-wifi-ble-5/p/MLB2060930631) | [N16R8 44 pinos tipo C](https://shopee.com.br/Placa-De-Desenvolvimento-ESP32-S3-2.4G-Wifi-Para-Arduino-ESP-IDF-WROOM-1-N16R8-44Pin-Tipo-C-16MB-Flash-8M-PSRAM-ESP32-S3-i.534679327.28204785226) | Nenhum anúncio diz "YD". Tem de ser **S3**, com **8 MB de flash ou mais** (N8R2, N8R8 ou N16R8), 44 pinos e **duas** portas USB-C (confira nas fotos). Com 2, sobra uma de reserva |
| Placa de expansão de bornes ESP32-S3 44 pinos | **Obrigatório** | 1 | [anúncio usado no projeto](https://www.mercadolivre.com.br/-placa-de-expansao-esp32-s3-placa-de-conexao-de-1-a-2-gpio/p/MLB2059963475) · [GPIO 1 em 2](https://produto.mercadolivre.com.br/MLB-5266879824-placa-de-expanso-esp32-s3-gpio-1-em-2-breakout-board-double-_JM) | [Expansão 44PIN N8R2/N16R8](https://shopee.com.br/Placa-De-Expans%C3%A3o-Da-Desenvolvimento-ESP32-S3-GPIO-IoT-44PIN-Para-N8R2-N16R8-i.1090514702.27161296358) | Modelo "GPIO 1 into 2" (MRD076A), com **bornes de parafuso** e **84,5 × 73,7 mm**. Outra placa muda a furação do case. É a peça que mais importa conferir |
| Cabo USB-C **com dados** | **Obrigatório** | 1 | [Ugreen C-C 1 m, 480 Mbps](https://produto.mercadolivre.com.br/MLB-3607106547-cabo-usb-c-ugreen-sincronizaco-dados-480mbs-20v-5a-1-metro-_JM) | [Baseus A-C 1 m](https://shopee.com.br/Baseus-Cabo-USB-para-Tipo-C-Nylon-3A-1-Metro-Cafule-Carregamento-R%C3%A1pido-iPhone-15-16-Android-i.1217929826.23792931413) | Cabo "só carga" não funciona. C-C ou A-C conforme a porta do PC. Plugue com capa de até 12 × 8 mm para passar pela parede do case |
| Botões de arcade 24 mm (snap-in) | **Obrigatório** | 16 (5 no arcade stick) | [Kit 6 Sanwa + cabos](https://produto.mercadolivre.com.br/MLB-1137563115-kit-6-botoes-sanwa-original-brinde-cabos-_JM) · [lista Sanwa 24 mm](https://games.mercadolivre.com.br/fliperama/pecas-acessorios/botoes-sanwa-24mm) | [busca](https://shopee.com.br/search?keyword=botao%20arcade%2024mm%20sanwa) | Sanwa OBSF-**24** original ou genérico "tipo Sanwa", com terminal de 2,8 mm. Na Shopee só apareceu botão Matic de rosca, que não serve |
| Botões de arcade 30 mm (snap-in) | **Obrigatório** | 1 (8 no arcade stick) | [OBSF-30 original](https://produto.mercadolivre.com.br/MLB-939100035-boto-sanwa-obsf-30-original-consulte-estoque--_JM) · [Kit 8 Sanwa + cabos](https://produto.mercadolivre.com.br/MLB-1128358456-kit-8-botoes-sanwa-original-brinde-cabos-_JM) | [busca](https://shopee.com.br/search?keyword=botao%20arcade%2030mm%20sanwa) | Mesmo cuidado. No leverless é o botão UP. O OBSF-30 avulso pede "consulte estoque" |
| Kit de fiação arcade com terminal 2,8 mm | **Obrigatório** | 1 | [lista](https://lista.mercadolivre.com.br/conector-terminal-femea-para-botoes-de-fliperama) | [busca](https://shopee.com.br/search?keyword=fia%C3%A7%C3%A3o%20arcade%202.8mm) | Sem anúncio direto que bata. O terminal tem de ser de **2,8 mm**, não de 4,8 mm (os kits de placa zero delay costumam vir com 4,8) |
| Ponteiras tubulares isoladas, 0,25 a 0,5 mm² | **Obrigatório** | 1 pacote | [Kit 1250 ilhós](https://www.mercadolivre.com.br/kit-1250-unidades-terminal-tubular-ilhos-para-fio-fino/up/MLBU3177822348) · [0,25 mm² avulsa](https://lista.mercadolivre.com.br/terminal-tubular-isolado-ilhos-0,25-mm-(pacote-com-10-p-)) | [E0508 0,5 mm², 100 pçs](https://shopee.com.br/amp/E0508-TERMINAL-TUBULAR-ILH%C3%93S-0-5MM%C2%B2-BRANCO-100-P%C3%87S-i.683088331.13376036135) | Uma por fio que entra num borne. Os kits começam em 0,5 mm²: para fio de 0,25 mm², compre a de 0,25 à parte. Não use ponta estanhada ([wiring.md](wiring.md)) |
| Alicate crimpador de ponteira | Opcional (ferramenta) | 1 | [HSC8 6-4 0,25~10 mm](https://produto.mercadolivre.com.br/MLB-760714575-hsc8-6-4-02510mm-alicate-crimpador-terminal-tubular-_JM) · [catraca HSC8 6-4](https://produto.mercadolivre.com.br/MLB-3146548821-alicate-catraca-crimpar-terminal-ilhos-hsc8-6-4-crimper-_JM) | [Kit alicate 0,25–10 mm²](https://shopee.com.br/Kits-Alicate-Crimpar-0-25-At%C3%A9-10mm%C2%B2-Crimpador-Ajust%C3%A1vel-de-Seguran%C3%A7a-Com-e-Sem-1200-Terminais-Ilh%C3%B3s-i.1685492676.58211687560) | Modelo de **0,25** a 10 mm². O "6-4A" vai só de 0,5 a 10 |
| Protoboard, jumpers e botões táteis | Opcional (ferramenta, recomendado) | 1 kit | [830 + jumpers + botões + LEDs](https://produto.mercadolivre.com.br/MLB-2647730844-kit-componentes-protoboard-830-furos-jumpers-leds-_JM) | [Protoboard 830](https://shopee.com.br/amp/Protoboard-830-Furos-(Pontos)-MB-102-ou-similar-para-Arduino-Eletr%C3%B4nica-Projetos-Eletr%C3%B4nicos-Prot%C3%B3tipos-i.315896077.7455115683) + [10 botões 6×6](https://shopee.com.br/Kit-10x-Bot%C3%A3o-Mini-Branco-5mm-para-Protoboard-6x6x5mm-Pequeno-i.413370384.19297749617) | Opcional, mas recomendado: testa o firmware em minutos, antes de montar os botões de verdade. Na Shopee os jumpers são à parte |

## 2. Medição

Para os testes que dependem de instrumento ([latencia.md](latencia.md), [compatibilidade.md](compatibilidade.md)).

| Item | Precisa? | Mercado Livre | Shopee | Para quê |
|---|---|---|---|---|
| Analisador lógico USB 24 MHz, 8 canais | Opcional (ferramenta) | [USB 8 canais 24 MHz](https://www.mercadolivre.com.br/analisador-logico-usb-8-canais-24mhz-para-uart-i2c-spi-can/p/MLB51485343) · [outro](https://produto.mercadolivre.com.br/MLB-1968495441-analisador-logico-8-canais-24mhz-logic-analyser-i2c-uart-_JM) | [busca](https://shopee.com.br/search?keyword=analisador%20l%C3%B3gico%2024mhz%208%20canais) | Latência botão → relatório, pelo pino IO47 e o PulseView |
| Testador USB-C de tensão e corrente | Opcional (ferramenta, recomendado) | [Testador tipo C](https://produto.mercadolivre.com.br/MLB-4085103236-testador-usb-tipo-c-testador-de-corrente-de-tenso-usb-c-de-_JM) · [Medidor USB-C](https://www.mercadolivre.com.br/medidor-de-potncia-usb-c-testador-usb-c-multimetro-usb-4/p/MLB2037238366) | [KWS-2301 USB-C](https://shopee.com.br/KWS-2301-USB-C-Testador-Digital-Tudo-em-Um-de-Carga-R%C3%A1pida-Medidor-de-Volt-Amp-4%E2%80%9330V-0%E2%80%9312A-Caixa-Met%C3%A1lica-CNC-i.230709939.54613510008) | Consumo real em jogo e no Wi-Fi, para definir o `bMaxPower` (hoje 500 mA). Precisa de entrada **e** saída USB-C |
| Multímetro digital | Opcional (ferramenta, recomendado) | [Minipa ET-1002](https://www.mercadolivre.com.br/multimetro-digital-600v-acdc-cat-i-minipa-et-1002/p/MLB22618860) | [ANENG SZ08](https://shopee.com.br/Mult%C3%ADmetro-Digital-ANENG-SZ08-Laranja-e-Branco-com-Caixa-i.328749323.58218301978) · [DT9205A](https://shopee.com.br/Mult%C3%ADmetro-Com-Capac%C3%ADmetro-Digital-Port%C3%A1til-Profissional-Com-Aviso-Sonoro-DT9205A-i.338483478.3863757426) | Conferir fiação, curtos e GND. Prefira com bip de continuidade |

## 3. Opcionais do firmware

| Item | Precisa? | Mercado Livre | Shopee | Confira |
|---|---|---|---|---|
| Display OLED 0,96" I2C **SSD1306** | Opcional | [Oled 0.96 I2C SSD1306](https://www.mercadolivre.com.br/modulo-display-oled-096-i2c-ssd1306-lcd-arduino-pic/p/MLB41648741) | [busca](https://shopee.com.br/search?keyword=oled%200.96%20ssd1306%20i2c%204%20pinos) | SSD1306 de 4 pinos (GND, VCC, SCL, SDA). O SH1106 de 1,3" não é suportado |
| Chave deslizante SS12D00 (trava LOCK) | Opcional | [SS12D00G4, 10 un](https://www.mercadolivre.com.br/micro-interruptor-chave-ss12d00g4-4mm-10/p/MLB44598138) | [SS12D00G3, 100 un](https://shopee.com.br/product/321293855/12860177457) | Liga no IO21 e no GND ([pinout.md](pinout.md)). G3/G4 é o comprimento da alavanca; não confunda com SS12D10 |
| Buzzer piezo **passivo** 3 V, 12 mm | Opcional | [lista](https://lista.mercadolivre.com.br/buzzer-passivo) | [busca](https://shopee.com.br/search?keyword=buzzer%20passivo%2012mm) | Sem anúncio direto que bata. Tem de ser passivo: quase todo buzzer de 3 V e 12 mm anunciado é "ativo" |
| Conversor USB-TTL 3,3 V (CP2102 ou CH340) | Opcional | [2x CH340G 3,3/5 V](https://produto.mercadolivre.com.br/MLB-2880076652-2x-conversor-serial-usb-to-ttl-converter-ch340g-33v-ou-5v-_JM) · [CP2102](https://produto.mercadolivre.com.br/MLB-868637273-modulo-conversor-usb-serial-uart-ttl-cp2102-_JM) | [CH340 3,3/5 V](https://shopee.com.br/CH340G-CH340E-Conversor-USB-Para-TTL-M%C3%B3dulo-UART-CH340-3.3V-5V-i.954228207.18874704611) | Overlay pela UART jogando em console. Precisa de nível de 3,3 V: prefira o que tem jumper 3,3/5 V |
| Jack P2 3,5 mm de painel | Opcional | [lista](https://lista.mercadolivre.com.br/jack-p2-femea-com-rosca) | [busca](https://shopee.com.br/search?keyword=jack%20p2%20f%C3%AAmea%20painel%20rosca) | Sem anúncio direto. Entradas de acessibilidade ([acessibilidade.md](acessibilidade.md)) |

## 4. Fixação do case

A impressão 3D fica com uma empresa (seção 6). Isto é o que vai junto na montagem.

| Item | Precisa? | Mercado Livre | Shopee | Quantidade |
|---|---|---|---|---|
| Inserto térmico M3 de latão, Ø4,4 × 5,7 mm | **Obrigatório** (se a gráfica não instalar) | [M3 × 5,7, 30 pçs](https://www.mercadolivre.com.br/inserto-latao-rosca-serrilhado-m3-x-57-30-pecas/up/MLBU1427197353) · [Kit 50](https://www.mercadolivre.com.br/kit-50-unidades-inserto-metalico-de-rosca-m3-impressoes-3d/up/MLBU3088942843?pdp_filters=item_id%3AMLB5331514896) | [busca](https://shopee.com.br/search?keyword=inserto%20m3%20lat%C3%A3o%205.7mm) | 7. Dispensável se a gráfica instalar. **Os anúncios achados são Ø4,6**, não Ø4,4: teste na peça de teste de fixação antes (o furo se ajusta no gerador) |
| Parafuso M3 × 8, Allen (DIN 912) ou abaulado (ISO 7380) | **Obrigatório** | [50 Allen M3×8 inox A2](https://produto.mercadolivre.com.br/MLB-3098692999-50-parafusos-allen-m3-x-8mm-inox-a2-com-porca-e-arruela-_JM) · [20 pçs inox A2](https://www.mercadolivre.com.br/parafuso-allen-pequeno-m3-8-m3x8-m3-x-8-mm-inox-a2-20pcs/p/MLB25827294) | [busca](https://shopee.com.br/search?keyword=parafuso%20m3x8%20inox%20allen) | 7. O "12.9" é aço, não inox |
| Parafuso M2 × 6 auto-atarraxante | **Obrigatório** | [Kit 800 M2 (100 de 6 mm)](https://www.mercadolivre.com.br/-800-pecas-m2-parafusos-autoatarraxantes-de-cabeca-chata/p/MLB2018814926) | [busca](https://shopee.com.br/search?keyword=parafuso%20m2x6%20auto%20atarraxante) | 4 (prendem a placa de expansão) |
| Pés adesivos de PU (bumpon), 10 a 16 mm | Alternativa: **obrigatório** se a gráfica não imprimir TPU | [12 mm, cartela 12](https://produto.mercadolivre.com.br/MLB-3699319996-adesivo-anti-impacto-bumper-redondo-p-12mm-cartela-c12-un-_JM) · [3M SJ-5027 16 mm](https://produto.mercadolivre.com.br/MLB-1836793760-sj-5027-produto-moldado-preto-_JM) | [busca](https://shopee.com.br/search?keyword=p%C3%A9%20adesivo%20bumpon%20silicone) | 4. Só se a gráfica não imprimir TPU |

## 5. Só para o arcade stick ou para PS4/PS5

| Item | Precisa? | Mercado Livre | Shopee | Observação |
|---|---|---|---|---|
| Alavanca **Sanwa JLF-TP-8YT** | Opcional (obrigatório no arcade stick) | [JLF-TP-8YT original](https://produto.mercadolivre.com.br/MLB-3910096893-sanwa-jlf-tp-8yt-joystick-preto-original-para-jogo-arcade-_JM) · [JLF-TP-8YT-SK](https://www.mercadolivre.com.br/joystick-sanwa-jlf-tp-8yt-sk/p/MLB28775011) | [busca](https://shopee.com.br/search?keyword=sanwa%20jlf%20tp%208yt) | Com o chicote de 5 fios (confirme que vem junto). A "genérica" pode ter outras medidas |
| Conversor **Brook Wingman FGC 2** | Opcional (só PS4/PS5) | [FGC2 para PS5 e PC](https://www.mercadolivre.com.br/conversor-de-jogos-brook-wingman-fgc2-para-ps5-e-pc/p/MLB2007181353) · [outro](https://produto.mercadolivre.com.br/MLB-3950392223-adaptador-brook-wingman-fgc-2-wired-fighting-game-pps5-pc-_JM) | [busca](https://shopee.com.br/search?keyword=brook%20wingman%20fgc%202) | Só para PS4/PS5 ([torneio.md](torneio.md)); é o conversor aceito na EVO. Item mais caro e ainda **não testado** com este controle: compre depois de o controle funcionar no PC. Não confunda com o Wingman XE2 |

## 6. Impressão 3D por uma empresa

Os arquivos ficam em `case/saida/` (e nas releases). Mande os `.3mf` se a empresa aceitar, porque já saem na orientação certa; senão, os `.stl`. **Não mande** `montagem_visualizacao.stl`: ele é só para visualizar.

| Peça | Precisa? | Arquivo | Qtd | Material | Como imprimir |
|---|---|---|---|---|---|
| Peça de teste de encaixe | **Obrigatório** | `teste_encaixe` | 1 | PETG | Face lisa na mesa. **Primeira de todas** |
| Peça de teste de fixação | **Obrigatório** | `teste_fixacao` + `teste_fixacao_macho` | 1 + 1 | PETG | Face lisa na mesa |
| Tampo | **Obrigatório** | `tampo` | 1 | PETG | Face de cima **virada para a mesa**, sem suporte, brim de 5–8 mm |
| Base | **Obrigatório** | `base` | 1 | PETG | Fundo na mesa, sem suporte, brim de 5–8 mm |
| Pés | **Obrigatório** (ou pés adesivos) | `pes_tpu` | 4 | **TPU 95A** | Sapata na mesa, 100 % de preenchimento |
| Guia de luz do LED | **Obrigatório** | `guia_luz` | 1 | **PETG natural ou transparente** | Cabeça na mesa, 100 % de preenchimento |
| Tampões (opcional) | Opcional | `tampao_24`, `tampao_30` | se sobrar furo | PETG | Disco na mesa |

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
