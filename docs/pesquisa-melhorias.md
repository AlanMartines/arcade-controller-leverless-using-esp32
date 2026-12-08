# Pesquisa de melhorias (dezembro de 2026)

Comparação do projeto com firmwares, controles e projetos open source de leverless, mais regulamentos de torneio. Foram 11 frentes de pesquisa web, em português, inglês e chinês.

Itens marcados com **(não verificado)** vieram de busca ou de dedução e não foram conferidos na fonte original.

## Situação (firmware 2.0.0, dezembro de 2026)

| Item | Situação |
|---|---|
| 1–6 (SOCD Neutro padrão, First/Bypass, XInput, troca de modo no boot, atalhos, trava, sem turbo/macro) | **Implementado**; lógica com testes no PC. XInput ainda sem teste em hardware |
| 7–9 (CI, release por tag, gravar pelo navegador) | **Implementado** |
| 10 (Switch) | **Implementado**; sem teste em console |
| 11–12 (remapeamento, perfis, configuração WebHID) | **Implementado** |
| 13 (latência) | Método e instrumentação prontos ([latencia.md](latencia.md)); **medição pendente** |
| 14 (CHANGELOG, CONTRIBUTING, guia de montagem) | **Implementado**; fotos pendentes |
| 15–20 (case) | Ver [case-variantes.md](case-variantes.md) |
| P4: LEDs WS2812 e OLED | **Implementado** (opcional; sem teste em hardware) |
| P4: Hall effect, Choc v2 | Futuro |
| PS4/PS5 | Fora do escopo |

## Onde o projeto já está à frente

Comparado com os projetos ESP32 e RP2040 encontrados (tabela no fim):

- **SOCD:** 3 modos, salvos na NVS. Os outros projetos com ESP32 têm um modo fixo ou não permitem trocar.
- **Case:** paramétrico em CadQuery e conferido automaticamente. Os outros publicam STL ou CAD fixo.
- **Visualizador 3D na web:** não achei nada parecido em outro projeto.
- **Montagem sem solda:** placa de expansão com bornes.
- **Documentação em português:** não existe guia em PT-BR para montar um leverless com ESP32-S3.

## O que falta, em ordem de prioridade

### P1 — necessário para competir

| # | Item | Por quê | Esforço |
|---|---|---|---|
| 1 | **SOCD padrão = Neutro nos dois eixos** (hoje é Up-priority) | EVO e Combo Breaker proíbem mandar direções opostas no mesmo frame. A regra da Capcom para leverless (só lida em matéria de imprensa) aponta para neutro. Neutro é a opção mais segura | baixo |
| 2 | Modos SOCD extras: First Input, Second Input e Bypass | Hit Box, Brook e GP2040-CE oferecem esses modos. Bypass serve para jogos que tratam SOCD sozinhos | baixo |
| 3 | **XInput** (Xbox 360 no PC) e troca de modo segurando um botão no boot, no padrão do GP2040-CE: B1 = Switch, B2 = XInput, B3 = DInput | É o modo padrão do PC e o que mais falta. Referência: o exemplo XInput do componente `espp/usb_device`, para ESP32-S3 com TinyUSB | médio (1–2 semanas) |
| 4 | Trocar o SOCD por atalho com o controle ligado, sem reiniciar | GP2040-CE e Brook fazem isso | baixo |
| 5 | Trava do Start/Home | No Tekken World Tour, pausar sem querer custa o round | baixo |
| 6 | Garantir as regras de torneio: sem turbo e sem macros, e cada botão envia um único comando | Proibido pela EVO, pelo Combo Breaker, pelo Tekken World Tour e pelo 2XKO | já atendido; documentar |

### P2 — facilidade de uso

| # | Item | Observação |
|---|---|---|
| 7 | **CI no GitHub Actions** | `pio run`, `pio test -e native`, ERC/DRC com `kicad-cli` (imagem `kicad/kicad` com versão fixada) e geração dos STL. Mais o badge de CI |
| 8 | **Release automática por tag `v*`** | Os `.bin` mais um `merged-flash.bin`, montado com `esptool --chip esp32s3 merge-bin`. No S3 o bootloader fica no offset 0x0, não 0x1000 |
| 9 | **Gravar pelo navegador** com o ESP Web Tools, usando os JS do próprio repositório (sem CDN, compatível com a CSP) | Funciona no Chrome e no Edge, desktop e Android; não funciona no iOS. Usar `serialType` = `cdc` para a USB nativa |
| 10 | Nintendo Switch (como o controle Pokken/HORIPAD, VID 0x0F0D) | 2–4 semanas, com teste em console de verdade |
| 11 | Remapeamento de botões e perfis salvos na NVS | Sem custo de latência |
| 12 | Configuração pelo navegador via **WebHID** (Chrome/Edge), sem Wi-Fi | O Wi-Fi divide o rádio e não há medição publicada do impacto na latência |
| 13 | **Medir e publicar a latência** | LED mais câmera de 240 fps ou mais, comparando com o GP2040-CE no mesmo equipamento. Hoje não existe número independente para nenhum controle; o GP2040-CE declara 0,76 ms (XInput), e esse número é dele mesmo |
| 14 | CHANGELOG, CONTRIBUTING, guia de montagem com fotos, BOM com links e preços em R$, lista de placas testadas | — |

### P3 — case e ergonomia

| # | Item | Observação |
|---|---|---|
| 15 | **Reforçar o tampo** com nervuras por baixo | *Correção:* a conta "4 mm − 2,5 mm = 1,5 mm de piso" estava errada. O rebaixo tem 1,5 mm de profundidade e a chapa na trava tem 2,5 mm (ver [case-variantes.md](case-variantes.md)). As nervuras foram feitas assim mesmo, para dar rigidez |
| 16 | Bolso para lastro (chapa de aço de 2–3 mm ou moedas) e pés de TPU 95A | Para não escorregar no colo nem na mesa |
| 17 | Tampo de acrílico com arte, preso com ímãs (8 × 10×3 mm, como na Slimbox) ou com 2 parafusos | Trocar a arte sem desmontar |
| 18 | Contra empenamento do PETG: brim de 5–8 mm e cantos arredondados. Opção de case em duas metades com encaixe tipo cauda de andorinha (dovetail), para mesas com menos de 250 mm | — |
| 19 | Conector USB-C de painel com alívio de tensão | — |
| 20 | Variante com espaçamento de 30–31 mm entre botões e outra com os lados inclinados em sentidos opostos | Opcionais. O espaçamento atual de 29 mm é o padrão da comunidade. O ângulo de 10–15° é estimativa **(não verificado)** |

### P4 — extras

- LEDs WS2812 por botão, controlados pelo periférico RMT, sem biblioteca. O exemplo oficial é `peripherals/rmt/led_strip`.
- Display OLED SSD1306 por `Wire`, com framebuffer próprio.
- Botões de baixo perfil (Kailh Choc v2) numa placa separada.
- Botões Hall effect (rapid trigger). O ESP32-S3 tem 20 canais de ADC, o que dá para 17 sensores sem multiplexador. A velocidade de leitura de 17 canais a 1 kHz ainda precisa ser medida.
- PS4/PS5: **fora do escopo**. Sem chip licenciado o PS4 desconecta depois de uns 8 minutos. Repassar a autenticação de um controle original exigiria uma segunda porta USB host, e o ESP32-S3 só tem uma porta OTG. Extrair chaves de controle original está descartado.

## Regras de torneio (resumo)

| Evento | SOCD | Turbo/macro | Outros |
|---|---|---|---|
| EVO ([regras](https://evo.gg/rules/)) | Proibido enviar direções opostas simultâneas | Proibidos no hardware; macros do menu do jogo são permitidas | Um botão aciona um único comando. Exceção: um botão para Cima+Esq ou Cima+Dir |
| Combo Breaker 2026 ([regras](https://combobreaker.org/?p=7441)) | Leverless só é legal se não enviar direções opostas no mesmo frame | Proibidos | Controle sem fio proibido |
| Tekken World Tour ([regras](https://www.bandainamcoent.com/legal/community-events/official-rules-twt)) | Não trata | Proibidos; direção + ataque no mesmo botão é proibido | Pausa ou desconexão = perde o round |
| Capcom Pro Tour / SF6 | Direções opostas bloqueadas em todo leverless (matéria de 2023; a página oficial respondeu 403) | Proibidos | — |
| Torneios brasileiros | Regulamento não encontrado | — | — |

## Firmwares de referência

- **GP2040-CE** v0.7.12 ([docs](https://gp2040-ce.info/)):
  - 14 modos de saída;
  - SOCD Up, Neutral e Last/Second;
  - configuração web por USB (RNDIS);
  - 6 perfis;
  - turbo, macros, LEDs e display;
  - modo foco e 4-way.
- **Hit Box** ([SOCD](https://hitboxarcade.com/blogs/hit-box/socd-modes-on-hit-box)): 5 modos SOCD (Standard, True Neutral, Last, First, Natural), escolhidos no boot.
- **Brook UFB** ([página](https://www.brookaccessory.com/detail/06960737/)): SOCD Up, Neutral, Last e Bypass; troca por combo de 3 s.
- **HayBox:** SOCD configurável por par de direções; licença GPL-3.

## Projetos parecidos

| Projeto | Placa | Modos | Destaque |
|---|---|---|---|
| [Dloop44/DanteBox](https://github.com/Dloop44/DanteBox) | ESP32-S3 + STM32 | XInput, Switch, PS4, BLE | O concorrente mais completo: gravador de um clique e configuração web |
| [bhlzlx/esp32s3_hitbox_solution](https://github.com/bhlzlx/esp32s3_hitbox_solution) | ESP32-S3 | USB, BLE, XInput | Bateria; SOCD sem troca em uso |
| [kj831ca/ESP32-S2_Hitbox](https://github.com/kj831ca/ESP32-S2_Hitbox) | ESP32-S2 | HID | ESP-IDF, cerca de 1 kHz |
| [eprnn/s3-hitbox](https://github.com/eprnn/s3-hitbox) | ESP32-S3 | BLE | Display e interface web (protótipo) |
| [OpenStickCommunity/GP2040-CE](https://github.com/OpenStickCommunity/GP2040-CE) | RP2040 | Vários | Referência de maturidade |
| [GRAMCTRL/GRAM-SLIM](https://github.com/GRAMCTRL/GRAM-SLIM) | RP2040 | via HayBox/GP2040 | Case e PCB |
| [kinpro1024/ErgoWarrior](https://github.com/kinpro1024/ErgoWarrior) | — | — | Case ergonômico |

## Outras fontes

- Latência:
  - [método de medição (WydD)](https://medium.com/@WydD/controller-input-lag-how-to-measure-it-1ebfd2c9d60);
  - [TinyUSB #1705](https://github.com/hathach/tinyusb/issues/1705): o Mac com Apple Silicon limita a 500 Hz.
- XInput no ESP32-S3: [espp usb_device](https://components.espressif.com/components/espp/usb_device/examples/xinput_example). Os IDs da Microsoft (0x045E:0x028E) servem só para emulação e testes.
- Consoles: [FAQ de compatibilidade do GP2040-CE](https://gp2040-ce.info/faq/faq-console-compatibility/).
- Gravar pelo navegador: [ESP Web Tools](https://esphome.github.io/esp-web-tools/) e [esptool merge-bin](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html).
- KiCad na linha de comando: [kicad-cli](https://docs.kicad.org/9.0/en/cli/cli.html).
- Cases:
  - [Slimbox 2040](https://www.printables.com/model/449392-slimbox-2040-stickless-all-button-low-profile-figh);
  - [Splitbox](https://www.printables.com/model/513335);
  - [CUB](https://www.printables.com/model/1350901-cub-compact-arcade-stick-semi-modular);
  - [OSM-Mini](https://www.printables.com/model/907434-open-stick-modular-mini-osm-mini-open-source-3d-pr).
- Montagem sem solda: [Adafruit Leverless Controller](https://learn.adafruit.com/leverless-controller/overview).
