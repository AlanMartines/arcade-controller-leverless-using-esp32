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
| P4: LEDs WS2812 e OLED | OLED **implementado**, com menu de ajustes (opcional; sem teste em hardware). Fita WS2812 por botão **removida** do projeto |
| P4: Hall effect, Choc v2 | Futuro |
| PS4/PS5 | Fora do escopo |

## Onde o projeto já está à frente

Comparado com os projetos ESP32 e RP2040 encontrados (tabela no fim):

- **SOCD:** 5 modos, salvos na NVS e trocáveis por atalho. Os outros projetos com ESP32 têm um modo fixo ou não permitem trocar.
- **Case:** paramétrico em CadQuery e conferido automaticamente. Os outros publicam STL ou CAD fixo.
- **Visualizador 3D na web:** não achei nada parecido em outro projeto.
- **Montagem sem solda:** placa de expansão com bornes.
- **Documentação em português:** não existe guia em PT-BR para montar um leverless com ESP32-S3.

## Lista original de prioridades

Esta é a lista da pesquisa, escrita antes do firmware 2.0.0. A coluna **Situação** mostra o estado atual. "Sem teste em hardware" quer dizer que o código compila e a lógica foi testada no PC, mas ainda não rodou numa placa real nem num console.

### P1 — necessário para competir

| # | Item | Por quê | Situação |
|---|---|---|---|
| 1 | SOCD padrão = Neutro nos dois eixos (antes era Up-priority) | EVO e Combo Breaker proíbem mandar direções opostas no mesmo frame. A regra da Capcom para leverless (só lida em matéria de imprensa) aponta para neutro | **Feito** |
| 2 | Modos SOCD extras: First Input, Second Input e Bypass | Hit Box, Brook e GP2040-CE oferecem esses modos. Bypass serve para jogos que tratam SOCD sozinhos | **Feito** (Second Input se chama Last Win no firmware) |
| 3 | XInput (Xbox 360 no PC) e troca de modo segurando um botão ao conectar, no padrão do GP2040-CE | É o modo padrão do PC | **Feito**; sem teste em hardware |
| 4 | Trocar o SOCD por atalho com o controle ligado, sem reiniciar | GP2040-CE e Brook fazem isso | **Feito** (S1+S2) |
| 5 | Trava do Start/Home | No Tekken World Tour, pausar sem querer custa o round | **Feito** |
| 6 | Sem turbo e sem macros; cada botão envia um único comando | Proibido pela EVO, pelo Combo Breaker, pelo Tekken World Tour e pelo 2XKO | **Feito** e documentado no README |

### P2 — facilidade de uso

| # | Item | Situação |
|---|---|---|
| 7 | CI no GitHub Actions: firmware, testes no PC, ERC/DRC do KiCad e geração do case | **Feito** |
| 8 | Release automática por tag `v*`, com os `.bin` e um `merged-flash.bin` (no S3 o bootloader fica no offset 0x0) | **Feito**: primeira release publicada como [v2.1.0](https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/releases/tag/v2.1.0) (a 2.0.0 não chegou a ter tag) |
| 9 | Gravar pelo navegador com o ESP Web Tools, com os JS no próprio repositório (sem CDN) | **Feito**; sem teste com placa |
| 10 | Nintendo Switch (como o controle HORIPAD, VID 0x0F0D) | **Feito**; sem teste em console |
| 11 | Remapeamento de botões e perfis salvos na NVS | **Feito** (4 perfis) |
| 12 | Configuração pelo navegador via WebHID (Chrome/Edge), sem Wi-Fi | **Feito**; sem teste com placa |
| 13 | Medir e publicar a latência, com LED e câmera de 240 fps ou mais, comparando com o GP2040-CE no mesmo equipamento | **Pendente**: método e instrumentação prontos ([latencia.md](latencia.md)), falta medir. O GP2040-CE declara 0,76 ms (XInput); esse número é dele mesmo |
| 14 | CHANGELOG, CONTRIBUTING, guia de montagem com fotos, BOM com links e preços em R$, lista de placas testadas | **Parcial**: CHANGELOG, CONTRIBUTING e guia feitos; **faltam as fotos, os preços conferidos e a lista de placas testadas** |

### P3 — case e ergonomia

Detalhes em [case-variantes.md](case-variantes.md).

| # | Item | Situação |
|---|---|---|
| 15 | Reforçar o tampo com nervuras por baixo | **Feito**. *Correção:* a conta "4 mm − 2,5 mm = 1,5 mm de piso" estava errada; o rebaixo tem 1,5 mm de profundidade e a chapa na trava tem 2,5 mm. As nervuras foram feitas assim mesmo, para dar rigidez |
| 16 | Bolso para lastro (chapa de aço de 2–3 mm ou moedas) e pés de TPU 95A | **Feito** |
| 17 | Tampo de acrílico com arte, preso com ímãs (8 × 10×3 mm) | **Feito** (variante `--acrilico`) |
| 18 | Contra empenamento do PETG: brim de 5–8 mm; opção de case em duas metades com cauda de andorinha, para mesas com menos de 250 mm | **Feito** (variante `--duas-metades`; brim nas recomendações de impressão) |
| 19 | Conector USB-C de painel com alívio de tensão | **Feito** (variante `--usb-painel`) |
| 20 | Variante com espaçamento de 30–31 mm e outra com os lados inclinados em sentidos opostos | **Feito**: `--espacamento-31` e `--lados-inclinados` (12°, escolha de projeto). O ângulo de 10–15° é estimativa **(não verificado)** |

Falta também imprimir o case e conferir os encaixes na peça real.

### P4 — extras

| Item | Situação |
|---|---|
| LEDs WS2812 por botão, pelo periférico RMT, sem biblioteca | **Removido**: feito e depois tirado do projeto, por decisão de escopo |
| Display OLED SSD1306 por `Wire`, com framebuffer próprio | **Feito**; sem teste em hardware |
| Botões de baixo perfil (Kailh Choc v2) numa placa separada | **Pendente** |
| Botões Hall effect (rapid trigger). O ESP32-S3 tem 20 canais de ADC, o que dá para 17 sensores sem multiplexador | **Pendente**; antes é preciso medir a leitura de 17 canais a 1 kHz |
| PS4/PS5 | **Fora do escopo**. Sem chip licenciado o PS4 desconecta depois de uns 8 minutos. Repassar a autenticação de um controle original exigiria uma segunda porta USB host, e o ESP32-S3 só tem uma porta OTG. Extrair chaves de controle original está descartado |

### O que falta, em resumo

1. Testar numa placa real e num console: XInput, Switch, WebHID, gravação pelo navegador, modo Wi-Fi, LED de status, OLED e o menu do display.
2. Medir e publicar a latência.
3. Imprimir as peças de teste (`teste_encaixe`, `gabarito_alavanca`, `gabarito_oled`), depois o case, e conferir os encaixes.
4. Fotos da montagem, preços conferidos e lista de placas testadas.
5. Choc v2 e Hall effect.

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
