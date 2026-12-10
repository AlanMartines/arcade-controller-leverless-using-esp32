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

**Altura interna do case:** ver a Parte 3, seção 17 (o valor de ≈ 45 mm daqui foi revisto para 50 mm).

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

---

# Parte 3 — Medidas consolidadas dos botões (pesquisa de 06/12/2026)

Terceira rodada, com 11 frentes: catálogo Sanwa, os 6 desenhos Seimitsu, rosca, Qanba, clones do AliExpress, projetos impressos da comunidade, conectores e lojas brasileiras. Mercado Livre e Shopee bloquearam o acesso automático, e os bloqueios **não** foram contornados: deles só há títulos de anúncio, sem medidas. Legenda: **OFICIAL** = desenho ou catálogo do fabricante; **SECUNDÁRIO** = loja ou comunidade.

## 14. Botões de encaixe (snap-in)

"Profundidade" é medida da face de cima do tampo até a ponta dos terminais.

| Modelo | Furo | Chapa aceita | Aba | Êmbolo | Acima do tampo | Corpo | Profundidade | Fonte |
|---|---|---|---|---|---|---|---|---|
| Sanwa OBSF-30 | 30 ± 0,1 | até 3,9 | 33,2 | 25 | 6,5 | 29,5 | 31,7 | Catálogo Sanwa (imagem conferida), OFICIAL |
| Sanwa OBSC-30 | 30 | até 3,9 | 33,6 | — | — | — | 31,6 | Catálogo Sanwa, OFICIAL |
| Seimitsu PS-14-G | 30 | 1,2–3,0 | 34,5 | 26,2 | 5,2 | 29,8 | 33,2 | [Desenho](https://seimitsu.co.jp/wp-content/uploads/2023/11/寸法図用_PS-14-G.pdf), OFICIAL |
| Seimitsu PS-14-K | 30 | 1,2–3,0 | 33,0 | — | — | travas abertas 31,5 | 34,0 | [Desenho](https://seimitsu.co.jp/wp-content/uploads/2023/11/寸法図用_PS-14-K.pdf), OFICIAL |
| Seimitsu PS-15 (perfil baixo) | 30 | — | — | — | — | — | 22,7 | [Desenho](https://seimitsu.co.jp/wp-content/uploads/2023/11/寸法図用_PS-15.pdf), OFICIAL |
| Qanba Gravity KT 30 | 30 | — | 33,6 | — | — | — | 28,25 | Desenho Qanba ([Focus Attack](https://focusattack.com/qanba-gravity-kt-adjustable-throw-30mm-translucent-arcade-button-smoke/)) |
| Clone 30 (Baolian/YingLucky) | 30 | — | 32,8–33 | — | — | — | menor que o original | AliExpress, SECUNDÁRIO |
| Sanwa OBSF-24 | 24 ± 0,1 | até 3,9 | 27,2 | 19,5 | 5,8 | 23,5 | 32,0 | Catálogo Sanwa, OFICIAL |
| Sanwa OBSC-24 | 24 | até 3,9 | 27,5 | — | — | — | — | Catálogo Sanwa, OFICIAL |
| Seimitsu PS-14-D | 24 | 1,2–3,0 | 26,7 | 20,0 | 4,5 | 23,6 | 32,5 | [Desenho](https://seimitsu.co.jp/wp-content/uploads/2023/11/寸法図用_PS-14-D.pdf), OFICIAL |
| Qanba Gravity KT 24 | 24 | — | 27,2 | — | — | — | 26,46 | Desenho Qanba ([Focus Attack](https://focusattack.com/qanba-gravity-kt-adjustable-throw-24mm-translucent-arcade-button-smoke/)) |
| Clone 24 (YingLucky) | 24 | — | 27,1 | — | — | — | menor que o original (33,86 é a altura **total**) | AliExpress, SECUNDÁRIO |

**O que o case usa:** o maior valor de cada medida entre os modelos de encaixe (`MODELOS_BOTAO` e `envelope()` em [gerar_case.py](../case/gerar_case.py)): aba de 34,5 / 27,5 mm, corpo de 29,8 / 23,6 mm, profundidade de 34,0 / 32,5 mm. Assim o mesmo tampo aceita Sanwa, Seimitsu, Qanba ou clone.

## 15. Botões de rosca (só para referência)

| Modelo | Chapa | Rosca / corpo | Porca | Profundidade | Fonte |
|---|---|---|---|---|---|
| Sanwa OBSN-30 | até 5 | ≈ M30 × 1,5 | Ø36 | 38,1 | Catálogo Sanwa, OFICIAL; passo de fórum, SECUNDÁRIO |
| Sanwa OBSN-24 | até 5 | passo ≈ 1,0 (estimado) | Ø29,5 | 31,6 | Catálogo Sanwa, OFICIAL |
| Seimitsu PS-14-GN | — | corpo 28,2 | Ø35 × 6 | 34,3 | [Desenho](https://seimitsu.co.jp/wp-content/uploads/2023/11/寸法図用_PS-14-GN.pdf), OFICIAL |
| Seimitsu PS-14-DN | — | corpo 22,4 | Ø28,4 × 6 | 31,2 | [Desenho](https://seimitsu.co.jp/wp-content/uploads/2023/11/寸法図用_PS-14-DN.pdf), OFICIAL |
| Genérico 30 / 24 mm | 15–20 | M28 × 2 / M24 × 2 | — | — | Adafruit ([30 mm](https://cdn-shop.adafruit.com/product-files/3487/30mm+LED+button+diagram.jpeg), [24 mm](https://cdn-shop.adafruit.com/product-files/3430/3430_diagram.jpg)) |

As porcas de japonês e de genérico **não** são intercambiáveis. O case usa encaixe; para rosca, o tampo teria que ser liso de até 5 mm (japonês) e o furo continua 30 / 24.

## 16. Furo e chapa em impressão FDM (comunidade)

- Furo impresso de 24,3 / 30,3 mm ([buildable-stick-system](https://git.incorporeal.org/bss/buildable-stick-system)); 24,4 mm relatado numa Ender 3. O case usa nominal + 0,3.
- Chapa de 2,0 a 3,0 mm na zona da trava; o case usa 2,5.
- Rebaixo por baixo: o bss usa Ø34,3 / 40,3 com tampo mais grosso. Aqui: **Ø30 / 37** (aba máxima + ~2,5), ainda ESTIMATIVA, validada pela peça de teste.

## 17. Conectores e altura interna

- Terminal do microswitch: aba #110, **2,8 × 0,5 mm** (OFICIAL). Use receptáculo para aba de 0,51 mm, como o **TE 170048-2** (17,3 mm de comprimento, datasheet TE).
- Espaço abaixo da ponta dos terminais: ~**20 mm** com terminal nu e curva apertada; ~**25 mm** com terminal isolado reto (ESTIMATIVA a partir do comprimento do terminal). O case usa `FOLGA_TERMINAIS = 20`.
- JST-XH encaixado: 9,8 mm ([datasheet JST](https://www.jst-mfg.com/product/pdf/eng/eXH.pdf), OFICIAL); com o fio, 20–25 mm acima da placa (o case usa 25).
- Resultado: altura interna de **50 mm**, case com **56,4 mm** no total (antes 48,4). O valor de 45 mm da Parte 2 contava só ~10 mm para o conector, o que não basta.

## 18. Onde comprar no Brasil (atualizado)

| Produto | Loja | Preço | Status |
|---|---|---|---|
| Sanwa OBSF-24 / OBSF-30 originais | [Ultra Arcade (BH)](https://shop.ultraarcadebh.com.br/products/sanwa-obsf-24) | R$ 17 cada | Lido na página |
| Botão genérico 24/30 | Ultra Arcade | R$ 6 | Lido na página |
| 10 × Sanwa OBSF | [Arcade Instinct (Curitiba)](https://www.arcadeinstinct.com.br/10-botoes-sanwa-obsf) | R$ 120 | Lido na página |
| Clones "tipo Sanwa" | [Mc Play](https://www.mcplay.com.br/produtos/botao-tipo-sanwa-mini-24mm-vermelho-1dvwg/), [AutoCore](https://www.autocorerobotica.com.br/botao-arcade-fliperama-obsf-30-verde) | — | Clone |
| OBSF-30 6 un. / OBSF-24 6 un. / Qanba D-lite 24 un. | Amazon.com.br | R$ 149,48 / 195,78 / 202,54 | Lido na página |

**Recomendação de compra:** 1 × Sanwa OBSF-30 + 16 × OBSF-24 originais na Ultra Arcade (~R$ 290) ou na Arcade Instinct, e 34 terminais fêmea para aba de 2,8 × 0,5 mm. Clones servem no mesmo tampo, porque o case usa a maior aba e a maior profundidade.

**SOCD:** regras de torneio (CPT/SF6) podem exigir Cima + Baixo = neutro (fonte secundária). O firmware já tem o modo Neutral.

---

# Parte 4 — Placa de expansão de bornes no lugar da PCB (pesquisa de 06/12/2026)

Rodada com 11 frentes. O usuário trocou a PCB própria por uma placa de expansão pronta: "MRD076A — FOR ESP32-S3 TERMINAL ADAPTER" ([anúncio no Mercado Livre](https://www.mercadolivre.com.br/-placa-de-expansao-esp32-s3-placa-de-conexao-de-1-a-2-gpio/p/MLB2059963475)), com uma DevKit ESP32-S3 clone. Mercado Livre, Magalu, eBay, Printables, MakerWorld, GrabCAD e Thingiverse bloquearam o acesso automático, e os bloqueios **não** foram contornados.

## 19. Placa de expansão MRD076A

**Não existe desenho do fabricante nem modelo 3D público** desta placa. Nenhum dos modelos encontrados é dela. As medidas abaixo vêm das cotas do anúncio e da foto do anúncio, usando a cota de 84,5 mm como escala (5,2 px/mm).

| Medida | Valor | Status |
|---|---|---|
| Contorno, altura com os bornes | 84,5 × 73,7 mm; 12,1 mm | Anúncio, SECUNDÁRIO |
| Furos de fixação | 4, a ~1,7–2,0 mm das bordas; Ø ~2,3 (provável 2,5–3) | ESTIMATIVA (foto, ± 0,3–0,4) |
| Barramentos fêmea | 4 fileiras entre x = 13,3 e 71,6 mm (centradas); par interno a **25,6 mm** (≈ 25,4); par externo a 38,6 mm | ESTIMATIVA (foto, ± 0,5) |
| Bornes | 22 por lado, passo **3,5 mm** (foto: 3,57 ± 0,08; 22 × 5,0 não cabe); corpo de ~6,5 mm de largura recuado ~7 mm da borda; x de 3,1 a 82,6 | ESTIMATIVA (foto) |
| Altura dos bornes | 12 mm no Phoenix MKDS 1/3-3,5, que bate com os 12,1 do anúncio; fio de 0,14 a 1,5 mm², decapagem de 5 mm, torque de 0,22–0,25 N·m | [Datasheet Phoenix](https://extranet.mandieselturbo.com/electronics/datasheets/Phoenix/MKDS%20Series/1751251_04_en_04.pdf) (espelho), SECUNDÁRIO |
| Barramento fêmea 2,54 | corpo de 8,5 mm | [LCSC](https://www.lcsc.com/product-detail/C46595973.html), SECUNDÁRIO |

O par externo de barramentos parece ser a duplicação "GPIO 1 into 2", em que cada pino sai em dois lugares, e não uma segunda largura de DevKit (inferência).

**Alternativa no Brasil:** o [expansor da Usinainfo](https://www.usinainfo.com.br/esp32/expansor-com-borne-para-esp32-s3-devkitc-1-44-pinos-9136.html) (cód. 10377, R$ 33,73) é **outra placa**: ~79 × 70 × 10 mm, 4 furos nas pontas e larguras de 25,5 ou 23 mm. Se comprar essa, o case precisa ser ajustado.

## 20. DevKit: clone YD-ESP32-S3 × DevKitC-1 oficial

| | YD-ESP32-S3 (VCC-GND) | DevKitC-1 v1.1 (Espressif) |
|---|---|---|
| Largura da placa / entre fileiras | **27,94 / 25,40** ([desenho oficial VCC-GND](https://github.com/vcc-gnd/YD-ESP32-S3)) | 25,40 / **22,86** ([DXF](https://dl.espressif.com/dl/schematics/esp_idf/DXF_ESP32-S3-DevKitC-1_V1.1_20220429.dxf)) |
| Comprimento | 57,15 mm (63,39 com a antena, anúncio) | 62,7 mm |
| USB-C | duas: nativa (GPIO19/20) e UART CH343P; centros a **8,0 e 19,9 mm** da borda, simétricas (medido no desenho do anúncio, ± 0,2) | centros a ~6,6 e 18,8 mm |
| LED RGB | **GPIO48** (WS2812B) | GPIO38 |
| Pinout | igual ao J1/J3 da DevKitC-1 | — |
| Módulo WROOM-1 | 18 × 25,5 × 3,1 mm ([datasheet Espressif](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf), OFICIAL) | igual |

**Consequência:** a placa de expansão (par interno a ~25,4 mm) serve para o **clone YD**, não para a DevKitC-1 oficial. O firmware é o mesmo nas duas, porque o pinout é igual e o LED não é usado.

A segunda imagem enviada (placa com display, 28,5 × 59,6 mm) parece ser uma Waveshare ESP32-S3-LCD-1.9 ([docs](https://docs.waveshare.com/ESP32-S3-LCD-1.9)), mas não foi confirmada. Não é usada neste projeto.

## 21. USB-C, fixação e fios

- **Porta recuada:** as portas ficam ~13 mm para dentro da borda da placa de expansão, a 15,8 mm da face externa do case. A abertura na parede deixa passar a capa do plugue. A especificação USB Type-C ([R2.0](https://www.usb.org/sites/default/files/USB%20Type-C%20Spec%20R2.0%20-%20August%202019.pdf), Fig. 3-80) define a folga mínima para a capa, mas só em desenho: o número exato não foi confirmado. **Alternativa:** extensão USB-C de painel, como a [Adafruit 4218](https://www.adafruit.com/product/4218) (furo de 21,5–27 mm, painel até 16 mm), ou a [SparkFun](https://www.sparkfun.com/panel-mount-usb-c-extension-cable-6.html) (2 × M3 a 18 mm).
- **Parafuso M2 auto-atarraxante em PETG:** furo-guia de 1,7 mm vertical ([fórum Bambu Lab](https://forum.bambulab.com/t/how-to-design-screw-holes-for-3d-printing/217352), SECUNDÁRIO), com 3 a 4 perímetros. **Inserto M2:** furo de 3,2 mm ([CNC Kitchen via Qidi](https://qidi3d.com/blogs/guides/heat-set-inserts-3d-prints)).
- **GND em cadeia:** é o padrão dos kits de fiação arcade ([Arcade Renovations](https://www.arcaderenovations.com/arcade-wire-electrical-wires-with-110-connectors.html)). Não foi encontrada fonte para a bitola ideal; AWG 22–24 é a prática comum.

## 22. Acabamento (referências)

Snack Box Micro: 254 × 127 × 12,7 mm ([hlplanet](https://www.hlplanet.com/snack-box-micro-controller/)). Hit Box Cross|Up: ≈ 427 × 218 × 61 mm ([The Arcade Stick](https://thearcadestick.com/cross-up/)). Num tampo impresso de cabeça para baixo, o **chanfro de 45°** imprime sem suporte e o filete não ([Prusa](https://help.prusa3d.com/en/article/modeling-with-3d-printing-in-mind_164135/)). O case usa chanfro de 2 mm no tampo e de 1,2 mm na base. Ideias para depois: acrílico de 3 mm com arte por cima e tampo inclinado de 6–8° (sugestões da pesquisa, sem fonte).

---

# Parte 5 — Melhorias P3 do case (dezembro de 2026)

Implementação dos itens P3 de [pesquisa-melhorias.md](pesquisa-melhorias.md) no gerador ([gerar_case.py](../case/gerar_case.py)). Uso das variantes e resultados: [case-variantes.md](case-variantes.md). **Nada disso foi impresso nem montado.**

## 23. Origem de cada valor novo

| Parâmetro | Valor | Origem |
|---|---|---|
| `NERVURA_ESP`, `NERVURA_ALT` | 2 × 6 mm | Pedido do P3; **escolha de projeto** (sem fonte) |
| `NERVURA_PASSO` | 50–60 mm (no layout padrão o gerador escolheu 51,5 e 52,5) | Pedido do P3; **escolha de projeto** |
| `NERVURA_FOLGA_BOTAO` | 0,5 mm além do envelope do botão | Padrão do projeto (folga 0,3–0,5) |
| Envelope do botão sob o tampo | maior entre rebaixo (30/37), aba (27,5/34,5) e corpo (23,6/29,8) | Medidas da seção 14 (`envelope()`) |
| `ESPESSURA_TRAVA_FAIXA` | 2,0–3,0 mm | Faixa comum Sanwa/Seimitsu (seções 10 e 16) |
| `LASTRO_ESP_MAX` | 3 mm | Pedido do P3 (chapa de 2–3 mm) |
| `LASTRO_CAVIDADE`, `LASTRO_FOLGA` | 90 × 70 mm; 0,5 mm | **Escolha de projeto**; folga do padrão |
| `PE_DIAM`, `PE_PROF` | 12 × 1 mm | Já existiam (rebaixo do pé de borracha) |
| `PE_SAPATA_DIAM`, `PE_SAPATA_ALT` | 16 × 3 mm | **Escolha de projeto** |
| `ACRILICO_ESP`, `FOLGA_ACRILICO` | 2 mm; 0,2 mm no diâmetro | Pedido do P3 |
| `IMA_DIAM`, `IMA_ALT`, `IMA_QTD` | 10 × 3 mm, 8 ímãs | Pedido do P3 (como na Slimbox, **não verificado**) |
| `IMA_CONTRAPARTE_ESP` | 1 mm | **Escolha de projeto**: espessura do disco de aço colado sob o acrílico |
| `ACRILICO_PONTE_MIN` | 0,8 mm | **Escolha de projeto** |
| `PAINEL_USB_PARAFUSOS` | 2 × M3 a 18 mm | Extensão de painel SparkFun (seção 21, SECUNDÁRIO) |
| Abertura do conector de painel | 10,8 × 9 mm | 18 − 3,2 (furo) − 2 × 2 (parede) por 9 (altura da abertura atual). **Conferir no conector** |
| `ABRACADEIRA_LARG`, `ABRACADEIRA_ESP` | túnel para abraçadeira de até 4 × 1,5 mm | **Escolha de projeto** |
| `DOVETAIL_*` | pescoço 8, cabeça 12, comprimento 6 mm | **Escolha de projeto** |
| `FOLGA_DOVETAIL` | 0,2 mm por lado | Comunidade: 0,15–0,25 por lado (seção 5) |
| `PASSO_VARIANTE` | 31 mm | Pedido do P3 (30–31 mm) |

## 24. Correção sobre o "piso de 1,5 mm"

O P3 diz que o tampo tem 4 − 2,5 = 1,5 mm de piso nos rebaixos. No gerador, o rebaixo é que tem 1,5 mm de profundidade; a chapa que sobra na zona da trava tem **2,5 mm** (`ESPESSURA_TRAVA`), dentro da faixa de 2,0–3,0 mm. O ponto fraco real é outro: os rebaixos de botões vizinhos (Ø30 a 29 mm de distância) se juntam, e a região dos botões fica toda com 2,5 mm. As nervuras reforçam o tampo em volta dessa região. Elas não entram no envelope dos botões, então não foi preciso reduzir o rebaixo, e a chapa na trava continua com 2,5 mm.

# Parte 6 — Rodada 2 de melhorias do case (pesquisa de 09/12/2026)

Itens R2 de [pesquisa-melhorias-2026-12-r2.md](pesquisa-melhorias-2026-12-r2.md) aplicados no gerador. Os números saem do [relatorio.json](../case/saida/relatorio.json) de cada geração. **Nada foi impresso nem montado.**

## 25. Material por uso e temperatura do inserto (R2-P2.33)

| Material | Quando usar | Limite de temperatura | Observação |
|---|---|---|---|
| **PETG** (padrão) | Uso em casa e em eventos | Amolece a 68–76 °C | Não deixe o controle no carro ao sol |
| **ASA ou ABS** | Carro, sol, viagem em clima quente | ~95–100 °C | Só em impressora fechada (empena e solta vapores) |
| **PLA** | Não recomendado | Amolece a ~59 °C | Os ressaltos com inserto cedem com o calor e o aperto |
| **TPU 95A / 85A** | Só nos pés e no tapete | — | Pés a 100 % de preenchimento |

- **Carro ao sol:** em dias quentes, o painel de um carro fechado chega, em média, a ~69 °C ([Live Science](https://www.livescience.com/62651-how-hot-cars-get.html)). Isso está no limite do PETG: o tampo empena e os ressaltos com inserto sofrem fluência (o parafuso afrouxa). Quem leva o controle no carro deve imprimir em ASA. A comparação PETG × ASA para caixas está em [GoodPrints3D](https://www.goodprints3d.com/blogs/3d/petg-vs-asa-for-3d-printed-enclosures-which-filament-makes-more-sense).
- **Inserto:** ferro de solda a **+10 °C acima da temperatura de impressão do material**, como indica a Prusa para os insertos M3 dela ([Prusa](https://www.prusa3d.com/product/heat-set-inserts-m3-standard-100-pcs/)). O README antigo dizia "10–20 °C acima"; a faixa foi corrigida para +10 °C. Calor demais derrete o ressalto e o inserto entra torto.
- **Ressalto:** 4 a 5 perímetros, para o inserto apoiar em material sólido. Com 0,4 mm de bico, 4 perímetros dão 1,6 mm; os ressaltos do case têm 2 mm de parede em volta do furo de 4 mm.

## 26. Parafusos por baixo (R2-P1.15): por que é flag e não padrão

O Hit Box comercial abre pelo fundo e deixa a face de cima lisa ([Hit Box](https://www.hitboxarcade.com/blogs/support/replacing-buttons-and-acrylic)). A flag `--parafusos-por-baixo` faz o mesmo: cada fixação vira um pilar de Ø8 mm impresso junto com o tampo, que desce até um ressalto baixo da base; o inserto fica na ponta do pilar e um M3 × 12 (ISO 7380) entra por baixo, num rebaixo de 6,5 × 2 mm no fundo. O engate no inserto é de 5 mm.

Ficou como **flag**, não como padrão, por três motivos:

1. **O pilar é novo e não foi impresso.** São ~43 mm de pilar de Ø8 em PETG, e é preciso acertar 6 pilares nos ressaltos sem ver. O padrão atual (parafuso por cima) é o mais simples de montar.
2. **A documentação de montagem, a BOM e o visualizador 3D** descrevem os 7 M3 × 8 por cima, e esses arquivos são de outras áreas. Trocar o padrão pede mudar todos ao mesmo tempo.
3. **Perde um ponto de fixação.** O canto da frente à esquerda fica livre da placa de expansão só com o ressalto colado na parede; o pilar, que fica 0,5 mm longe dela, cai na faixa dos fios. Sobram 6 fixações (o padrão tem 7). Os pilares dos cantos deslizam ao longo da parede para o rebaixo da cabeça não pegar o rebaixo dos pés.

Depois de imprimir e validar uma unidade, vale tornar a flag o padrão.

## 27. Pés e antiderrapante (R2-P1.16)

- O pino antigo (Ø11,7 × 0,7 mm) só segurava com cola. O pé novo tem uma **haste em cogumelo**: haste de Ø3,3 mm num furo de 3,6 mm, que atravessa o fundo e um ressalto de Ø8 × 1,6 mm por dentro; a cabeça de Ø4,8 mm (com uma fenda de 1,2 mm para encolher ao entrar) trava 0,6 mm por lado. Calibre o furo no `teste_fixacao`.
- Atrito: o 3M Bumpon SJ5744 (poliuretano) tem coeficiente cinético de **1,1** pelo fabricante ([RS](https://uk.rs-online.com/web/p/anti-slip-pads/2032396)). O 0,70–0,80 citado para o TPU 95A ([QIDI](https://qidi3d.com/ja/blogs/print-lab/tpu-furniture-feet-stop-sliding)) não tem método de teste publicado. O rebaixo raso da sapata (Ø16,6 × 0,6 mm) aceita pé adesivo de PU de 10 a 16 mm.
- **Mais área:** `--tapete` gera um tapete de TPU 85A de 1,2 mm com o contorno do fundo, preso pelas 4 hastes (área de contato de ~48 000 mm², contra 804 mm² dos 4 pés). O Hit Box Cross|Up usa a mesma ideia de base emborrachada inteira ([Hit Box](https://www.hitboxarcade.com/products/cross-up)).
- O relatório (`apoio_na_mesa`) dá a área de contato, a distância do centro de gravidade a cada pé e a margem até a borda do polígono de apoio.

## 28. Lastro e antena (R2-P3.21 e R2-P3.22)

- O case pesa ~735 g sem lastro; o Hit Box Beast Box tem 1,7 kg ([Hit Box](https://www.hitboxarcade.com/pages/hit-box-ultra)) e um Mixbox, ~2,5 kg ([The Arcade Stick](https://thearcadestick.com/mixbox/)). O lastro passou de uma moldura de 3 mm para **até três molduras de 5 mm** (a principal e mais duas candidatas, quando cabem). No padrão cabem duas: 89 × 69 e 39 × 50 mm, e o case chega a ~1050 g com as chapas. As molduras também aceitam esferas de aço coladas com epóxi.
- A Espressif pede a antena do módulo longe de metal ([guia de layout do ESP32-S3](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/pcb-layout-design.html); [datasheet do WROOM-1](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf)). O gerador confere, em planta, a distância da antena ao lastro (mínimo de 15 mm, `ANTENA_DIST_LASTRO`) e a insertos, ímãs, jacks e chave de trava (10 mm, `ANTENA_DIST_PEQUENOS`). Os limites são escolha de projeto. A medição de RSSI com o case fechado está no roteiro do [case/README.md](../case/README.md#antena-e-metal-do-case).

## 29. Furos horizontais em gota (R2-P3.20)

Furo redondo em parede vertical imprime com o teto caído ([All3DP](https://all3dp.com/2/3d-printing-holes-screw-guide/); [DigiKey](https://www.digikey.at/en/maker/blogs/2026/10-smart-3d-printing-tips-tolerances-holes-and-slicer-tricks)). Todos os furos horizontais redondos do gerador (parafusos do USB de painel, jacks P2, ímãs do apoio de palma) agora são em gota, com ponta de 45° para cima. As aberturas retangulares (USB, rasgo da chave, túnel da abraçadeira) são pontes curtas. O relatório lista cada furo horizontal com a forma, e o gerador falha se aparecer um redondo.

## 30. Chave de trava, jacks P2, bisel, layouts e apoio de palma

- **Chave de trava (R2-P2.11).** No Razer Kitsune e no Victrix Pro FS a trava é física e visível para o juiz ([Razer](https://mysupport.razer.com/app/answers/detail/a_id/14082); [PC Gamer](https://pcgamer.com/victrix-pro-fs-arcade-fightstick-review)). A SS12D00 é uma chave deslizante SPDT de PCB; as famílias SS-12 da C&K e SS12 da NKK dão 2 mm de curso ([C&K](https://www.ckswitches.com/media/1430/ss.pdf)). O corpo de 8,6 × 3,6 × 3,5 mm e a alavanca de 1,5 × 1,5 × 4 mm (G4) vêm de distribuidores: **estimativa, confira na chave comprada**.
- **Jacks P2 (R2-P2.49).** O Xbox Adaptive Controller e o PlayStation Access usam jacks de 3,5 mm para chaves de contato seco ([PlayStation](https://www.playstation.com/en-us/support/hardware/access-expansion/); [Adafruit](https://learn.adafruit.com/diy-adaptive-game-controllers?view=all)). O furo de 6,2 mm é para a rosca M6 dos jacks de painel comuns (estimativa). Em torneio, uma entrada a mais em paralelo pode contar como "dois mecanismos para um input": veja [acessibilidade.md](acessibilidade.md).
- **Bisel da frente (R2-P2.30).** As referências de ergonomia pedem bordas arredondadas ou chanfradas onde os pulsos apoiam ([DENIX](https://www.denix.osd.mil/ergo-wg/denix-files/sites/58/2016/04/FS18-2.pdf); [APHC](https://ph.health.mil/PHC%20Resource%20Library/ergo-computer-keyboard.pdf)). Um bisel de 45° com 6–10 mm não cabe num tampo de 4 mm sem engrossar a parede da frente. A flag usa 6 × 2,8 mm (~25°), que deixa 1,2 mm de borda sobre a parede, e quinas da frente com raio de 12 mm.
- **Mixbox e polegar duplo (R2-P2.31).** O Mixbox usa WASD para as direções ([The Arcade Stick](https://thearcadestick.com/mixbox/), [lista de modelos](https://thearcadestick.com/top-mixboxes/)). As posições dos dois layouts novos são escolha de projeto.
- **Apoio de palma (R2-P2.32).** Peça à parte em duas metades, com a face de cima no nível do tampo e 2,5° de queda para quem joga (faixa de 2–3° da proposta, escolha de projeto; ver [APHC](https://ph.health.mil/PHC%20Resource%20Library/ergo-computer-keyboard.pdf) e [The Arcade Stick](https://thearcadestick.com/top-ergonomic-controllers/)).

## 26. Análise interna de dezembro de 2026 (Lote 7)

Itens de [analise-interna-2026-12.md](analise-interna-2026-12.md) aplicados no gerador. Nada disso foi impresso nem montado.

- **Conectores da carrier no case (A-P1.8).** As cotas da carrier saíram do gerador para [case/carrier_v2.py](../case/carrier_v2.py), e [case/conferir_carrier_case.py](../case/conferir_carrier_case.py) lê o `hardware/leverless_carrier.kicad_pcb` como texto e compara contorno, furos, pinos (com as redes de cada um), corpos e os conectores opcionais. O case modela o Brook (J6) com o plugue, o PH de 4 vias (J8), o PH da trava (J7) e os jacks J30–J32. Com o plugue do Brook, a eletrônica sobe para 26,1 mm acima do fundo. Na v2.2 os jacks foram para a borda do USB-C, e o case abre a parede da frente para eles. A altura do plugue do Brook (~9 mm além da barra), o envelope do IDC de 20 vias (30,5 × 9 mm), a altura do PH horizontal, o plugue do J8 (10 mm com a curva do fio) e o eixo do jack (2,5 mm) são **estimativas**.
- **Linha de comando (A-P2.30, A-P3.61).** `argparse` sem abreviação: flag desconhecida, repetida ou fora da faixa para com erro, e `--help` é a lista única das flags. As recusas de combinação ficaram numa função pura (`recusa_combinacao`), testada sem gerar geometria, e ganharam `--carrier-v2 --apoio-palma` (A-P2.31).
- **Saída conferível (A-P2.33, A-P2.34, A-P2.32).** Cada variante apaga a própria pasta, toda variante tem `previa.png`, e o relatório grava as peças, as prévias e a origem (sha256 do gerador e dos layouts; o de `carrier_v2.py` só nas variantes da carrier). [case/conferir_saida.py](../case/conferir_saida.py) confere tudo sem o CadQuery. Os STEP saem com data fixa. Versionar só 3MF, PNG, SVG/DXF e relatórios (e mandar STL, STEP e GLB para a release) é decisão do dono, porque mexe no `.gitignore` e no histórico.
- **Folga do tampo (A-P3.58).** A medida antiga pegava o fundo do tubo da guia de luz e dava 3,0 mm em toda variante. Agora é por parte da eletrônica, só sobre a planta dela e sem o tubo; o tubo tem medida própria.
- **Emenda e paralelo (A-P3.59, A-P3.60).** A emenda das duas metades desvia do berço da chave e dos jacks. O `--variantes` roda N gerações ao mesmo tempo (`-j`) e lista todas as falhas no fim.
- **Tabelas dos docs (A-P2.35).** As tabelas de massa e de fixação por versão deste repositório saem de [case/tabelas_docs.py](../case/tabelas_docs.py), a partir dos relatórios.
- **Modularização (A-P3.69), primeiro passo.** Saíram do `gerar_case.py` os módulos sem CadQuery (`carrier_v2.py` e `origem.py`) e as funções puras da linha de comando. Os próximos passos ficam para PRs pequenos, cada um com os hashes de `case/saida` (via `conferir_saida.py`) como referência: (1) medidas de componentes em `medidas.py`; (2) um objeto `Geometria` imutável montado por `montar_geometria(opcoes)` no lugar dos `aplicar_*` com `global`; (3) verificações e exportação em módulos próprios, recebendo a geometria.
