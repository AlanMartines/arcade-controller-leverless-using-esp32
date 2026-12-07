# Pesquisa para o case impresso em 3D

Pesquisa feita em 06/12/2026 com 11 frentes em paralelo (busca na web e Chrome headless). Objetivo: reunir medidas reais para modelar o tampo (suporte dos botões) e o case de um leverless com **17 botões americanos** (estilo Suzo-Happ, côncavos, presos por porca de rosca), a ESP32-S3-DevKitC-1 e a [PCB carrier](../hardware/README.md).

## Legenda de confiabilidade

| Marca | Significado |
|-------|-------------|
| **OFICIAL** | Datasheet, desenho ou página do fabricante, lido de fato |
| **SECUNDÁRIO** | Loja, wiki, fórum ou projeto da comunidade |
| **ESTIMATIVA** | Valor deduzido ou prática comum, sem fonte que o comprove |
| **LACUNA** | Não encontrado: precisa ser medido |

## Resumo

1. **Não há medida oficial completa do botão americano.** O site da Suzo-Happ (na.suzohapp.com) não respondeu a partir deste servidor (timeout em fetch, Chrome e curl), e o web.archive.org estava bloqueado. Só o furo (1-1/8") foi confirmado numa página oficial. As lojas se contradizem, e a Ultimarc avisa que a Happ mudou a especificação e a rosca pode variar entre lotes. **A fonte final tem que ser o paquímetro** (lista no fim).
2. **A Hit Box não publica gabarito de furação.** O formato do layout vem de projetos da comunidade (painel do Mayflash F500 e Flatbox rev4). Esses projetos usam botões japoneses de 24/30 mm, então o espaçamento precisa ser aberto para o botão americano.
3. **Nenhum projeto publicado usa botão americano num case impresso.** Os 7 projetos paramétricos e os 12 cases impressos encontrados usam botões japoneses ou switches de teclado.
4. **Material recomendado: PETG** (HDT de 68 a 76 °C). O PLA deforma a cerca de 59 °C.
5. **Achado para o firmware:** regulamentos de eventos ligados ao Capcom Pro Tour pedem **Cima+Baixo = neutro** no SF6. O padrão atual do firmware é Cima+Baixo = Cima (fonte secundária, ver "Regras de torneio").

## 1. Botão americano

| Medida | Valor | Fonte | Status |
|--------|-------|-------|--------|
| Furo de montagem | 1-1/8" = **28,575 mm** | [Suzo-Happ 53-9200-10](https://na.suzohapp.com/products/pushbuttons/53-9200-10), [wiki arcadecontrols](https://wiki.arcadecontrols.com/index.php/Control_panel_hole_sizes) | **OFICIAL** (página do fabricante) |
| Furo (variações citadas) | 28 mm; "28–30 mm"; "30 mm (1-1/8")" | Fórum; [Arcade Express](https://www.arcadexpress.com/en/buttons/213-12591-boton-il-concavo-.html) | SECUNDÁRIO, conflitante |
| Microswitch original | Cherry D449-R1AA-G2, terminal .187", horizontal | [Suzo-Happ 58-9166-L](https://na.suzohapp.com/products/pushbuttons/58-9166-L) (só trecho da busca) | OFICIAL, não lido por inteiro |
| Espessura de tampo aceita | 1/16" de metal até 3/4" (19 mm) de madeira | [Arcade Express](https://www.arcadexpress.com/en/arcade-pushbuttons/618-12617-suzo-happ-competition-concave-arcade-button.html), Suzo-Happ (trecho) | SECUNDÁRIO |
| Faixa de tampo (Baolian) | 3,18 a 19,05 mm | [Microcenter](https://www.microcenter.com/quickView/613146/baolian-concave-button-blue) | SECUNDÁRIO |
| Diâmetro da aba | ~32–33 mm | [SparkFun 9336](https://www.sparkfun.com/products/9336) (32 mm), folheto Suzo-Happ (1,30", texto embaralhado), fórum (33 mm) | SECUNDÁRIO |
| Comprimento total (com switch) | 62 / 63 / 65 / ~66 mm conforme o modelo | Arcade Express, SparkFun, [Paradise](https://paradisearcadeshop.com/products/il-psl-l-concave-button-red), [Focus Attack](https://focusattack.com/suzo-happ-concave-long-stem-pushbutton-red/) | SECUNDÁRIO, conflitante |
| Parte acima do tampo ("coroa") | ~36 mm (35,7 mm IL) | Arcade Express | SECUNDÁRIO |
| Porca (diâmetro externo) | 1-3/8" (~35 mm), **da Industrias Lorenzo**, não da Happ | [slagcoin](https://www.slagcoin.com/joystick/mounting_layering.html) | SECUNDÁRIO |
| Rosca (diâmetro, passo, comprimento) | — | — | **LACUNA** |
| Altura da aba sobre o tampo | — | — | **LACUNA** |
| Trava anti-giro no corpo | — | — | **LACUNA** |
| Versão americana menor (24 mm) | Não encontrada: os 24 mm à venda são japoneses (ex.: Seimitsu PS-14-DN) | [Arcade Express](https://www.arcadexpress.com/en/buttons/670-12148-seimitsu-ps-14-dn-japanese-arcade-push-button-with-24mm-thread.html) | SECUNDÁRIO |

**Compra no Brasil:** não foi achado vendedor nacional com ficha técnica de botão americano (o Mercado Livre bloqueou o acesso). As opções verificadas são importação da Arcade Express (Espanha) ou de lojas dos EUA (Paradise, Arcade Renovations, Focus Attack).

## 2. Microswitch e profundidade

| Medida | Valor | Fonte | Status |
|--------|-------|-------|--------|
| Cherry D44: força | 2,85 N (padrão) ou 0,75 N (leve) | [Cherry D4](https://media.digikey.com/pdf/Data%20Sheets/Cherry%20PDFs/D4_Series.pdf) | **OFICIAL** |
| Cherry D44: curso | Pré-curso 1,2 mm; sobrecurso 1,3 mm; diferencial 0,3 mm | idem | **OFICIAL** |
| Cherry D44: terminais | 4,8 × 0,5 mm (.187"); opções 6,3 e 2,8 mm | idem | **OFICIAL** |
| Omron V-10 (alternativa) | ~20,2 × 10,3 mm; força 0,98 ou 1,96 N; terminal #187 | [Omron V](https://mm.digikey.com/Volume0/opasdata/d220001/medias/docus/2584/V_Series_Snap_Action%20Switch.pdf) | **OFICIAL** |
| Corpo do botão abaixo do tampo | 25–32 mm | — | **ESTIMATIVA** |
| Altura interna mínima do case | ≈ 50 mm; recomendado **55–60 mm** | Soma: corpo (25) + terminal e conector (15) + curva do fio (5) + folga (5) | **ESTIMATIVA** |

## 3. Espaçamento e layout

| Item | Valor | Fonte | Status |
|------|-------|-------|--------|
| Espaçamento mínimo, botões de 30 mm de rosca | 35–36 mm (comum 36–36,5 mm) | [slagcoin layout](https://www.slagcoin.com/joystick/layout.html) | SECUNDÁRIO |
| Espaçamento se a porca for maior | ~38 mm (1,5"); a 1,5" as porcas quase se tocam | [fórum arcadecontrols](https://forum.arcadecontrols.com/index.php/topic,72953.0.html) | SECUNDÁRIO |
| Mínimo "apertado" pela aba | 33 mm (1,3") | [fórum](https://forum.arcadecontrols.com/index.php/topic,100020.0.html) | SECUNDÁRIO |
| Botões de 24 mm | ~29 mm entre centros | slagcoin, [painel F500](https://github.com/aptmac/f500-hitbox) (28,5–29,1 mm medidos) | SECUNDÁRIO |
| Gabarito oficial Hit Box | Não existe publicamente (só arte para acrílico) | [Hit Box](https://www.hitboxarcade.com/blogs/support/art-template-downloads) | OFICIAL (ausência) |

**Fontes de coordenadas do layout:**
- [aptmac/f500-hitbox](https://github.com/aptmac/f500-hitbox): SVG do painel Hitbox do Mayflash F500, com 11 botões de 24 mm e o UP de 30 mm. Escala deduzida (erro possível de 1–2%). **Sem licença**: só como referência geométrica.
- [Flatbox rev4](https://github.com/TUto0/flatbox): centros dos 12 switches no KiCad. Licença **CC BY-SA 4.0**.

As duas mostram o mesmo formato:
- 3 direções em linha (a direita um pouco mais baixa);
- as colunas da mão direita escalonadas seguindo o arco dos dedos (a 1ª coluna mais baixa);
- o UP abaixo e entre as mãos, para o polegar.

**Conclusão:** manter esse formato e **escalar o passo para 36–38 mm**, com o mesmo botão americano nos 17 lugares. O valor exato depende do diâmetro da porca medido. Nenhuma fonte cobre os 5 auxiliares, que vão numa fileira no topo, afastados dos botões de jogo.

## 4. ESP32-S3-DevKitC-1 e conectores

| Medida | Valor | Fonte | Status |
|--------|-------|-------|--------|
| Placa | 62,865 × 25,4 mm | [DXF Espressif v1.1](https://dl.espressif.com/dl/schematics/esp_idf/DXF_ESP32-S3-DevKitC-1_V1.1_20220429.dxf) | **OFICIAL** |
| Fileiras de pinos | x = 1,27 e 24,13 mm (22,86 mm entre elas), passo 2,54 mm | idem | **OFICIAL** |
| USB-C além da borda | ~0,9 mm | idem (linhas do footprint) | **OFICIAL** (aprox.) |
| Centro da porta "UART" | x ≈ 6,0 mm | idem | **OFICIAL** (aprox.) |
| Centro da porta "USB" | x ≈ 19,4 mm | idem | **OFICIAL** (aprox.) |
| BOOT / RESET | ≈ (6,8; 13,8) / (17,2; 13,9) mm | idem (posição dos textos) | ESTIMATIVA |
| LED RGB | GPIO38 na v1.1 | idem ("RGB@IO38") | **OFICIAL** |
| Modelo 3D (STEP) | Não publicado pela Espressif | [guia v1.1](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html) | **OFICIAL** (ausência) |
| Altura das USB-C e dos componentes | — | — | **LACUNA** |
| Pino macho 2,54 mm | ~8,64 mm acima da placa | [Harwin/Farnell](https://www.farnell.com/datasheets/4376834.pdf) | SECUNDÁRIO |
| Barramento fêmea 1x22 | 8,5 mm (provisório) | — | **LACUNA** |
| JST-XH B2B-XH-A (vertical) | **9,8 mm** de altura montado; A = 2,5, B = 7,4 mm | [JST XH](https://www.jst-mfg.com/product/pdf/eng/eXH.pdf) | **OFICIAL** (a JLCPCB lista 7 mm: errado) |

## 5. Impressão 3D

| Item | Valor | Fonte | Status |
|------|-------|-------|--------|
| Mesa Bambu A1/P1S/X1 | 256 × 256 × 256 mm | [A1 spec](https://cdn.shopify.com/s/files/1/0635/8247/0318/files/A1_Spec_EN_1.pdf) | **OFICIAL** |
| Tolerância de furo impresso | Varia (os testes divergem); encaixes: 0,05 prensado, 0,1 justo, 0,2 livre | [Bambu forum](https://forum.bambulab.com/t/how-to-design-screw-holes-for-3d-printing/217352) | SECUNDÁRIO |
| Divisão do tampo | 2 metades de ~200 × 200 mm, emenda entre colunas; rabo de andorinha com 0,15–0,25 mm por lado + parafusos | Prusa forum, HSNIBOX, ErgoWarrior | SECUNDÁRIO |
| Inserto M3 de latão | Furo-guia 4,0 mm (+0,1), Ø externo 4,4, comprimento 5,7 mm; furo cego = comprimento + 1 mm | [accu](https://accu-components.com/p/488-threaded-insert-hole-size-charts-for-3d-printing-pla-petg-resin), [Prusa](https://www.prusa3d.com/en/product/heat-set-inserts-1-4-20-pcs/) | SECUNDÁRIO |
| Perímetros | Mínimo 2; altura de camada ≤ 0,32 mm com bico 0,4 | [Prusa](https://help.prusa3d.com/en/article/layers-and-perimeters_1748) | **OFICIAL** |
| Tampo | 5–6 mm com nervuras sob os botões, 4–5 perímetros em volta dos furos | — | **ESTIMATIVA** |
| PLA: HDT | 58,8 °C (0,455 MPa) | [Ultimaker PLA TDS](https://www.alloys.com.au/Documents/Ultimaker-PLA-TDS-v5.00.pdf) | **OFICIAL** |
| PETG: HDT | 76,2 °C (Ultimaker) / 68 °C (Prusament) | [Ultimaker PETG TDS](https://um-support-files.ultimaker.com/materials/2.85mm/tds/PETG/Ultimaker-PETG-TDS-v1.00.pdf), [Prusament PETG](https://storage.googleapis.com/prusa3d-content-prod-14e8-wordpress-prusament-prod/2023/10/c34f5f47-tds_prusament-petg_n_de.pdf) | **OFICIAL** |
| ASA: HDT | 93 °C (0,45 MPa) / 86 °C (1,8 MPa) | [Prusament ASA](https://storage.googleapis.com/prusa3d-content-prod-14e8-wordpress-prusament-prod/2024/05/86987011-tds_prusament-asa_2024_de.pdf) | **OFICIAL** |

**Material:** PETG no tampo e no case. ASA só se o case ficar exposto a calor e a impressora tiver gabinete, porque ele empena. PLA não é recomendado.

## 6. Ergonomia e regras de torneio

| Item | Valor | Fonte | Status |
|------|-------|-------|--------|
| Hit Box (referência de tamanho) | 407 × 178,6 × 27 mm, 1,7 kg | [Hit Box Ultra](https://www.hitboxarcade.com/pages/hit-box-ultra) | **OFICIAL** |
| Evo | Proíbe enviar direções opostas juntas, macros, turbo, e várias entradas de um só acionador | [evo.gg/rules](https://evo.gg/rules) | **OFICIAL** |
| Tekken World Tour 2026 | Proíbe macros e um botão que gere direção + ataque | [TWT rules](https://www.bandainamcoent.com/legal/community-events/official-rules-twt) | **OFICIAL** |
| SF6 / CPT | Esq+Dir = neutro; **Cima+Baixo = neutro** ("Capcom SOCD") | [First Attack 2025](https://www.start.gg/tournament/first-attack-2025/event/street-fighter-6/overview/rules) (a página do CPT deu 403) | SECUNDÁRIO |
| Inclinação, apoio de palma, posição dos auxiliares | Sem norma oficial; só relatos (apoio raso faz a palma bater na borda) | fóruns | SECUNDÁRIO |

O firmware atende Evo e TWT (não tem macros nem turbo). Para SF6, use o modo Neutro (`S2` + `←` ao conectar) até a regra do CPT ser confirmada.

## 7. Projetos de referência

| Projeto | Licença | Uso possível |
|---------|---------|--------------|
| [buildable-stick-system](https://git.incorporeal.org/bss/buildable-stick-system) (OpenSCAD) | GPL-3.0 | Só os números: folga de furo de 0,15 mm, rebaixo +5 mm de raio para a porca/encaixe |
| [Hitbox-slim-top](https://github.com/dynoma5/Hitbox-slim-top) (OpenSCAD) | Sem licença | Só referência |
| [plybox](https://github.com/brndd/plybox) (FreeCAD) | CC BY-SA 4.0 | Encaixes por dentes |
| [ErgoWarrior](https://github.com/kinpro1024/ErgoWarrior) | MIT | Divisão em metades, insertos M3 de 8 mm |
| [GRAM Slim](https://github.com/GRAMCTRL/GRAM-SLIM) | GPL-3.0 | STEP de referência |
| [HSNIBOX](https://github.com/HSN1730/HSNIBOX-LEVERLESS-CONTROLLER) | CC BY-NC-SA 4.0 | Não comercial: só como ideia (divisão para mesa de 256 mm) |
| Links originais do projeto | — | Nenhum traz medida de case; Instructables e Reddit não carregaram |

O modelo deste projeto vai ser escrito do zero em CadQuery. Não há gerador de painel de arcade em CadQuery publicado.

## 8. O que medir com paquímetro antes de modelar

Num botão americano real (de preferência o modelo que vai ser comprado), com a porca:

1. Diâmetro externo da rosca e passo (contar fios em 10 mm).
2. Comprimento útil da rosca (da face de baixo da aba até o fim da rosca).
3. Diâmetro externo da aba e altura dela sobre o tampo.
4. Diâmetro externo da porca (e entre faces planas, se for sextavada) e espessura.
5. Profundidade total abaixo do tampo, com o microswitch e o conector de 4,8 mm encaixados.
6. Se o corpo tem ressalto ou trava anti-giro.

Na montagem eletrônica:

7. Altura do barramento fêmea 1x22 comprado.
8. Altura das portas USB-C da DevKit sobre a placa dela.

E a **mesa da impressora** (X × Y × Z).

## 9. Parâmetros provisórios do modelo

Ficam como parâmetros nomeados no gerador e são substituídos pelas medidas reais. Nada abaixo é validação física.

| Parâmetro | Provisório | Base |
|-----------|-----------|------|
| Furo do botão | 28,575 mm + folga de teste (peça de teste com 28,6 / 28,8 / 29,0 mm) | OFICIAL + recomendação de teste |
| Passo entre centros | 38 mm (reduzir para 36 mm se a porca permitir) | SECUNDÁRIO |
| Espessura do tampo | 5 mm | ESTIMATIVA, limitada pelo comprimento de rosca |
| Altura interna | 60 mm | ESTIMATIVA |
| Parede | 2 mm (padrão do projeto), 3 mm nos cantos com inserto | Padrão do usuário |
| Fixação | Insertos M3 (furo 4,0 mm), parafusos M3 com furo de 3,2 mm | SECUNDÁRIO + padrão do usuário (+0,2 mm) |
| Material | PETG | OFICIAL (TDS) |

---

# Parte 2 — Botões fáceis de achar no Brasil (pesquisa de 06/12/2026)

Segunda rodada, com 4 frentes: botões japoneses de encaixe (*snap-in*), botões com switch de teclado, desenhos oficiais Sanwa/Seimitsu, e mercado brasileiro. O layout descrito (UP um pouco maior, o resto todo igual) é o Hitbox clássico: **1 botão de 30 mm + 16 de 24 mm**. Esse layout é feito para botões japoneses de encaixe ou para switches de teclado, não para o americano.

Mercado Livre, Shopee e Magalu bloquearam o acesso automático. Os preços dessas lojas vieram de trechos da busca e **não foram conferidos**. Os da Amazon.com.br e da KaBuM foram lidos na página. Todos os preços são de 06/12/2026.

## 10. Botões japoneses de encaixe — desenho oficial Seimitsu

Fonte: desenhos de dimensões da [Seimitsu](https://seimitsu.co.jp/button/) ([PS-14-G](https://seimitsu.co.jp/wp-content/uploads/2023/11/寸法図用_PS-14-G.pdf), [PS-14-D](https://seimitsu.co.jp/wp-content/uploads/2023/11/寸法図用_PS-14-D.pdf)). Cotas identificadas lendo o desenho. **OFICIAL.**

| Medida (mm) | PS-14-G (30 mm) | PS-14-D (24 mm) |
|-------------|-----------------|-----------------|
| Furo de montagem | 30 | 24 |
| Espessura de tampo aceita pela trava | **1,2 – 3,0** | **1,2 – 3,0** |
| Diâmetro da aba | 34,5 | 26,7 |
| Diâmetro do botão (êmbolo) | 26,2 | 20,0 |
| Altura total acima do tampo | 5,2 (êmbolo 2,7 acima da aba) | 4,5 (êmbolo 2,5) |
| Diâmetro do corpo abaixo do tampo | 29,8 | 23,6 |
| Profundidade abaixo do tampo, até a ponta dos terminais | 33,2 | 32,5 |
| Zona das travas abaixo do tampo | 1,3 – 3,2 | 1,3 – 3,2 |

**Sanwa OBSF-30/24:** o site oficial (sanwadenshi.co.jp) não resolve a partir deste servidor. Valores de lojas (SECUNDÁRIO): furo de 30/24 mm, tampo de 2 a 3,9 mm ([Arcade Renovations](https://www.arcaderenovations.com/sanwa-snap-in-button-black-obsf-24-k.html), [Arcade Express](https://www.arcadexpress.com/en/buttons/104-boton-arcade-sanwa-obsf-30.html)), terminal de 2,8 mm. A Focus Attack fala em máximo de 1/8" (3,175 mm). **Faixa comum às duas marcas: 2,0 a 3,0 mm. Alvo: 2,5 mm na zona da trava.**

**Tampo impresso mais grosso (rebaixo):** nenhuma fonte publica medidas. O tampo pode ter 4 a 5 mm para ficar rígido, com um rebaixo por baixo em volta de cada furo, deixando 2,5 mm na zona da trava. O rebaixo precisa passar livre das travas abertas, que ficam perto do diâmetro da aba: cerca de 36 mm para os de 30 mm e 28 mm para os de 24 mm (ESTIMATIVA). Validar com peça de teste.

**Espaçamento mínimo pela aba (OFICIAL + folga de 1 mm):** 30–30: 35,5 mm; 24–24: 27,7 mm; 30–24: 31,6 mm. O painel F500 (comunidade) usa 28,5–29 mm entre os de 24 mm, coerente com a aba de 26,7 mm.

**Altura interna do case:** 33,2 mm até a ponta dos terminais, mais o conector de 2,8 mm e a curva do fio (≈ 10 mm, ESTIMATIVA) dá **≈ 45 mm**. Bem menos que os 55–60 mm estimados para o botão americano.

## 11. Onde comprar no Brasil

| Produto | Loja | Preço | Status |
|---------|------|-------|--------|
| Sanwa OBSF-30, 6 un. ("original") | [Amazon.com.br](https://www.amazon.com.br/s?k=botao+sanwa+arcade) | R$ 149,48 | Lido na página |
| Sanwa OBSF-24, 6 un. | Amazon.com.br | R$ 195,78 | Lido na página |
| Sanwa OBSF-30, 12 un. (OEM) | Amazon.com.br | R$ 261,87 | Lido na página |
| Clone 24 mm, 10 un. ("para Sanwa OBSF-24", Avisiri) | Amazon.com.br | R$ 96,51 | Lido na página |
| Clone 30 mm, 12 un. ("cópia Sanwa", EG Starts) | Amazon.com.br | R$ 120,58 | Lido na página |
| Qanba D-lite (24/30 mm, encaixe), 24 un. | [Magalu](https://www.magazineluiza.com.br/marcas/qanba) | R$ 350–600 | Trecho, não conferido |
| Kits Sanwa e caixas Hitbox | [Mercado Livre: 3rd Round](https://www.mercadolivre.com.br/pagina/3rdround), [Arcade Instinct](https://www.mercadolivre.com.br/pagina/arcadeinstinct) | — | Não carregou |
| Caixa Hitbox furada (11 × 24 + 1 × 30 mm), sem botões | Shopee (agregadores) | R$ 120–229 | Trecho, não conferido |
| Seimitsu PS-14-G / PS-14-D | [Loja oficial no Japão](https://seimitsu.co.jp/button/) | ¥299 / ¥295 cada | Frete para o Brasil não verificado |

**Avisos da pesquisa:**
- "OEM", "cópia", "similar" e "para Sanwa" no título indicam clone. Para original, procure o código OBSF e um vendedor com avaliações.
- As travas do Sanwa são frágeis, e um vendedor avisa que não repõe trava quebrada.
- **Importação:** a taxa federal de 20% em compras até US$ 50 nas plataformas do Remessa Conforme foi zerada pela MP 1.357/2026, de maio/2026 até o fim de 2026 ([Forbes](https://forbes.com.br/forbes-money/2026/09/taxa-das-blusinhas-veja-como-ficam-as-compras-internacionais/), [Metrópoles](https://www.metropoles.com/brasil/taxa-das-blusinhas-em-2027-compra-internacional-tera-novo-imposto)). O ICMS de 17–20% continua, e acima de US$ 50 vale a alíquota de 60%.
- Não foi encontrada loja brasileira especializada em peças de arcade, distribuidor Sanwa, nem relato de montagem de leverless feito no Brasil.

## 12. Switches de teclado

| Item | Valor | Fonte | Status |
|------|-------|-------|--------|
| Switch Outemu MX Red, 20 un. (hot-swap) | R$ 49,90 | [KaBuM](https://www.kabum.com.br/busca/socket-hot-swap) | Lido na página |
| Tampas redondas 24/30 mm "Gamerfinger", 10 un. | R$ 35,88–143,49 | [Amazon.com.br](https://www.amazon.com.br/s?k=keycap+30mm+arcade) | Lido; encaixe (MX ou Choc) não confirmado |
| Kit Varmilo 24/30 mm, 6 botões com capa | R$ 185,06 | Amazon.com.br | Lido na página |
| Haute42 (botões e módulos) | ~US$ 66 o módulo | AliExpress | Importação |
| Recorte MX na placa | 14,0 × 14,0 mm, placa de 1,5 ± 0,1 mm | [ai03](https://wiki.ai03.com/books/case-and-plate-design/page/switch-dimensions-and-physical-specifications/revisions/97), [Deskthority](https://deskthority.net/viewtopic.php?p=429001) | SECUNDÁRIO (PDF da Cherry não obtido) |
| Recorte Choc v1 / placa | 13,8 mm / 1,2 mm | — | Não confirmado pela Kailh |
| Furo da tampa no tampo, espaçamento | — | — | **LACUNA**: depende da tampa comprada |

Atenção: a haste do Choc v1 não aceita tampa com haste em cruz (MX). Com switch de teclado a montagem tem duas camadas: o switch fica preso numa placa (ou PCB hot-swap) por baixo, e o tampo impresso só tem furos redondos por onde a tampa passa.

## 13. Comparação

| | Americano (Happ) | Japonês de encaixe (Sanwa/Seimitsu) | Switch de teclado |
|---|---|---|---|
| Combina com "UP maior, o resto igual" | Não (todos de 28,6 mm) | **Sim (30 + 24 mm)** | Sim (tampas de 30 + 24 mm) |
| Desenho oficial obtido | Só o furo | **Sim (Seimitsu, completo)** | Não (recorte só de fonte secundária) |
| À venda no Brasil (verificado) | Não encontrado | **Sim (Amazon.com.br, original e clone)** | Switches sim; tampas sem encaixe confirmado |
| Custo estimado (17 botões) | Importação | ~R$ 210–350 (clones) a ~R$ 600 (Sanwa original) | ~R$ 100–250 (sem contar a placa) |
| Tampo impresso | Grosso (rosca aceita até 19 mm) | 4–5 mm com rebaixo de 2,5 mm nas travas | Tampo fino + placa ou PCB para os switches |
| Altura interna | 55–60 mm (estimativa) | **≈ 45 mm** | ≈ 15–20 mm (mais fino) |
| Layout Hitbox padrão | Precisa abrir para 36–38 mm | **Usa o espaçamento padrão** | Usa o espaçamento padrão |

**Recomendação:** botões **japoneses de encaixe** (1 × 30 mm + 16 × 24 mm). É a única opção com desenho oficial completo, com compra verificada no Brasil e com o tamanho que você descreveu. O switch de teclado deixa o controle mais fino, mas exige uma placa extra, e o furo depende da tampa comprada, que não tem medida publicada.
