# Pesquisa de melhorias (dezembro de 2026)

Comparação do projeto com firmwares, controles e projetos open source de leverless, mais regulamentos de torneio. Foram 11 frentes de pesquisa web, em português, inglês e chinês.

Itens marcados com **(não verificado)** vieram de busca ou de dedução e não foram conferidos na fonte original.

> **Segunda rodada (dezembro de 2026):** a pesquisa foi refeita sobre o firmware 2.1.0, com 13 frentes e revisão cética. O relatório completo, com as prioridades P1 a P3, está em [pesquisa-melhorias-2026-12.md](pesquisa-melhorias-2026-12.md). As regras de torneio por evento foram conferidas nas fontes e estão em [torneio.md](torneio.md). Esta página continua como registro da primeira rodada, com as correções marcadas.

## Situação (dezembro de 2026, depois da segunda rodada)

| Item | Situação |
|---|---|
| 1–6 (SOCD Neutro padrão, First/Bypass, XInput, troca de modo no boot, atalhos, trava, sem turbo/macro) | **Implementado**; lógica com testes no PC. XInput ainda sem teste em hardware |
| 7–9 (CI, release por tag, gravar pelo navegador) | **Implementado** |
| 10 (Switch) | **Implementado**; sem teste em console |
| 11–12 (remapeamento, perfis, configuração WebHID) | **Implementado** |
| 13 (latência) | Método e instrumentação prontos, com histogramas no próprio firmware ([latencia.md](latencia.md)); **medição pendente** |
| 14 (CHANGELOG, CONTRIBUTING, guia de montagem) | **Implementado**; fotos pendentes |
| 15–20 (case) | Ver [case-variantes.md](case-variantes.md) |
| P4: LEDs WS2812 e OLED | OLED **implementado**, com menu de ajustes (opcional; sem teste em hardware). Fita WS2812 por botão **removida** do projeto |
| P4: Hall effect, Choc v2 | Futuro (P3 da segunda rodada) |
| PS4/PS5, Xbox 360 com autenticação | Fora do escopo (ver P4 abaixo) |
| Segunda rodada: P1 e P2 | Quase tudo feito, sem teste em hardware. Item por item na seção abaixo e no [CHANGELOG](../CHANGELOG.md) |
| Segunda rodada: matriz de compatibilidade, BOM com preços, licenças por tipo de obra, manual de uso | Documentado: [compatibilidade.md](compatibilidade.md), [bom.md](bom.md), [uso.md](uso.md), seção *Licença* do README |

## Situação da segunda rodada (P1 e P2)

Itens de [pesquisa-melhorias-2026-12.md](pesquisa-melhorias-2026-12.md). "Feito" quer dizer: código escrito, compilado e com a lógica testada no PC. **Nada foi testado em hardware.** P3 ficou fora desta rodada.

### P1

| Item | Situação | O que falta, e por quê |
|---|---|---|
| P1.1 Gravador web não apaga a NVS | **Feito** | O CI falha se alguma parte cair na NVS. O `*-merged.bin` da release ainda apaga (aviso na release e em [uso.md](uso.md#atualizar-o-firmware)) |
| P1.2 Trava = modo torneio; menu só com OLED | **Feito** | Os combos de boot de SOCD e de direções também ficam bloqueados com a trava |
| P1.3 Rótulos de SOCD e tabela por evento | **Feito** | O CPT 2026 não foi conferido (página bloqueada) ([torneio.md](torneio.md)) |
| P1.4 USB: reenvio na remontagem, remote wakeup, desconectar antes de reiniciar | **Feito** | Sem teste em host real |
| P1.5 Watchdog, modo seguro, motivo do reset, configuração protegida | **Feito** | A tarefa do OLED fica fora do watchdog, de propósito: um display travado não deve derrubar o controle |
| P1.6 Build reproduzível e cadeia de suprimentos do CI | **Feito** | Sem `--require-hashes` no `requirements-ci.txt` (o PlatformIO puxa muitas dependências). O digest da imagem do KiCad é atualizado à mão. `pio check` não entrou |
| P1.7 CI confere os gerados; ensaio da release | **Parcial** | Feito: sketch, página, descritores, versão, `arduino-cli`, variantes do case, `dry_run`, corpo do CHANGELOG, `subir_versao.sh`. Falta: comparar o `.kicad_sch` por `git diff` (precisa de um passo no job do KiCad) |
| P1.8 Testes de propriedade, sanitizers, cobertura | **Feito** | `native_asan` e `native_cov` com gcovr (limites de 92 % das linhas e 82 % dos ramos) |
| P1.9 API do Wi-Fi | **Feito** | A senha aleatória aparece no OLED só como texto, sem QR code |
| P1.10 Backup no portal cativo | **Feito** | Sem teste num Android real |
| P1.11 Atualizar pela USB nativa com confirmação física | **Feito** | Só pelo configurador (não há combo nem item de menu para isso). Sem teste na placa |
| P1.12 PID próprio | **Parcial** | Constantes num lugar só e o texto do [pedido](pedido-pid.md) pronto. Falta o dono do repositório enviar o pedido; a regra udev só fica restrita depois |
| P1.13 Debounce contra ruído | **Parcial** | Feito: tempo configurável, confirmação opcional e contagem de pulsos rejeitados. Não feito: modo assimétrico e medir a trepidação por botão (ficaram para depois) |
| P1.14 Instrumentação de latência e pior caso | **Feito** | O IO47 inverte o nível em todo firmware, sem flag |
| P1.15 Descritores no CI e contrato C++/JS | **Feito** | O conferidor tem um decodificador HID próprio (sem `hid-tools`). O XInput não é comparado com descritor de referência |
| P1.16 Matriz de compatibilidade e Status | **Feito** | A matriz só se preenche com testes em hardware |
| P1.17 BOM completa | **Feito** | A maioria dos preços é estimativa; o estoque das peças LCSC não foi conferido |
| P1.18 Premissas erradas dos docs | **Feito** | |
| P1.19 Licenças por tipo de obra | **Feito** | `reuse lint` no CI |
| P1.20 Comunidade e segurança | **Parcial** | Arquivos prontos. Falta o dono ligar Discussions e Private Vulnerability Reporting, criar os rótulos e configurar descrição, topics e prévia social |

### P2

| Item | Situação | O que falta, e por quê |
|---|---|---|
| P2.1 Latência medida pelo firmware | **Parcial** | Histogramas de aperto e soltura feitos, mas medidos na callback de relatório completo (tarefa `usbd`), não no `xfer_isr`: o gancho só existe para drivers de classe próprios, e o HID é o driver da TinyUSB. A taxa de polling não é calculada (o relatório 8 não tem campo para ela) |
| P2.2 Bancada de latência aberta | **Parcial** | Documentada ([latencia.md](latencia.md)); falta montar e o script que lê o CSV |
| P2.3 Histograma do laço, pilha e heap | **Feito** | |
| P2.4 4 direções e espelhamento | **Feito** | A orientação (0..7) é global, não por perfil: é da montagem |
| P2.5 Validador de conformidade | **Feito** | `DIRECAO_E_ALAVANCA` fica reservado |
| P2.6 Layout HID Android/Linux | **Feito** | Sem teste no SDL |
| P2.7 Configurador: reconexão e não salvo | **Feito** | |
| P2.8 OLED: protetor, I2C, layouts | **Feito** | Há um terceiro layout, "Histórico" |
| P2.9 Histórico de entradas | **Feito** | |
| P2.10 LED visível e sem depender só de cor | **Feito** | Guia de luz no case. A posição do LED na YD-ESP32-S3 é estimativa. Piscadas por perfil/SOCD não foram feitas (eram secundárias) |
| P2.11 Modo teclado | **Parcial** | Mapa fixo feito; mapa editável fica para uma próxima versão do protocolo |
| P2.12 Capture e subtipo XInput | **Feito** | O subtipo precisa de teste com `XInputGetCapabilities` |
| P2.13 XInput composto | **Não feito** | O núcleo monta a interface HID antes da custom (o XInput não seria a interface 0); o MS OS 1.0 exigiria duplicar a tabela de strings do núcleo; o Windows casa o driver pelo VID/PID inteiro, então precisa do PID próprio (P1.12); e não há Windows nem placa para validar |
| P2.14 Carrier v2 | **Feito** (opcional) | ERC e DRC zerados; nunca fabricada. O padrão continua sendo a placa de bornes pronta. Case: `--carrier-v2` |
| P2.15 Fiação contra ruído | **Feito** | |
| P2.16 Case mais baixo e proteção dos auxiliares | **Parcial** | `--terminal-bandeira` e `--protecao-aux` feitos. Apoio de palma e inclinação não: a cunha mudaria todas as verificações, e com pés altos o case fica instável |
| P2.17 Case com alavanca | **Feito** | Alçapão, altura de montagem e régua. *Correção ao relatório:* neste case o rebaixo maior **sobe** a bola; para baixar, haste mais curta ou mais chapa acima da placa |
| P2.18 Massa, layouts em JSON, gabarito de arte | **Feito** | A referência de 1,7 kg é do Hit Box Beast Box, não do Ultra. Acrílico de 1,5 mm não foi feito |
| P2.19 Inglês e guia visual | **Parcial** | Feito: `README.en.md`, `t()` no gravador e na página do Wi-Fi, [uso.md](uso.md). Falta: inglês no configurador e as imagens dos passos de montagem |
| P2.20 Proveniência dos binários | **Parcial** | Atestação e conferência do manifest feitas. Publicar o Pages a partir da release só depois da primeira tag com o workflow novo |
| P2.21 Fuzzing | **Parcial** | Alvos e job semanal prontos. Aqui só rodou um substituto com gcc (sem guia de cobertura), porque não havia clang; o libFuzzer de verdade só roda no CI |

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
| 1 | SOCD padrão = Neutro nos dois eixos (antes era Up-priority) | EVO e Combo Breaker proíbem mandar direções opostas no mesmo frame. A regra da Capcom para leverless (só lida em matéria de imprensa) aponta para neutro | **Feito**. *Correção:* Neutro não vale em todo lugar; o Tekken do EWC 2026 exige Cima prioritário. Ver [torneio.md](torneio.md) |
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
| 14 | CHANGELOG, CONTRIBUTING, guia de montagem com fotos, BOM com links e preços em R$, lista de placas testadas | **Parcial**: CHANGELOG, CONTRIBUTING, guia, [BOM com preços](bom.md) (dezembro de 2026, parte estimada) e [matriz de compatibilidade](compatibilidade.md) feitos; **faltam as fotos e os testes que preenchem a matriz** |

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
| Botões Hall effect (rapid trigger). ~~O ESP32-S3 tem 20 canais de ADC, o que dá para 17 sensores sem multiplexador~~ | **Pendente**. *Correção:* a leitura contínua por DMA só funciona no ADC1, que tem 10 canais. O ADC2 divide recursos com o Wi-Fi e só faz leitura avulsa (oneshot). Para 17 sensores as opções são: multiplexador analógico; ADC1 contínuo mais ADC2 oneshot (GPIO11–18), medindo se cabe em 1 ms; ou um ADC externo. Os sensores também precisam respeitar os 5 ms depois do CHIP_PU antes da primeira leitura válida. Fonte: [soc_caps.h do ESP32-S3](https://raw.githubusercontent.com/espressif/esp-idf/release/v5.5/components/soc/esp32s3/include/soc/soc_caps.h) |
| PS4/PS5 | **Fora do escopo**. Sem chip licenciado o PS4 desconecta depois de uns 8 minutos. Repassar a autenticação de um controle original exige uma segunda porta USB host. *Correção:* a segunda porta é possível com um MAX3421E (host USB por SPI), mas isso pede uma placa nova, uma biblioteca fora do núcleo Arduino e um controle licenciado ligado dentro do case. Continua fora do escopo. Extrair chaves de controle original está descartado |
| Xbox 360 com autenticação (XSM3) | **Fora do escopo**: usaria chaves extraídas, o que a regra do projeto não permite. O modo XInput funciona no PC, onde não há autenticação |

### O que falta, em resumo

1. Testar numa placa real e num console: XInput, Switch, WebHID, gravação pelo navegador, modo Wi-Fi, LED de status, OLED e o menu do display.
2. Medir e publicar a latência.
3. Imprimir as peças de teste (`teste_encaixe`, `gabarito_alavanca`, `gabarito_oled`), depois o case, e conferir os encaixes.
4. Fotos da montagem e os testes que preenchem a [matriz de compatibilidade](compatibilidade.md).
5. Choc v2 e Hall effect.

## Regras de torneio (resumo)

Conferida nas fontes em 9 de dezembro de 2026. A tabela com os cinco modos do firmware, evento por evento, e o "teste do juiz" estão em [torneio.md](torneio.md).

| Evento | SOCD (modos do firmware aceitos) | Turbo/macro | Outros |
|---|---|---|---|
| EVO ([regras](https://evo.gg/rules/)) | Proibido enviar direções opostas. Aceita Neutro, Cima prioritário, Última vence e Primeira vence; Bypass não | Proibidos no hardware; macros do menu do jogo são permitidas | Um botão aciona um único comando. Exceção: um botão para Cima+Esq ou Cima+Dir. Com fio |
| Combo Breaker 2026 ([regras](https://combobreaker.org/?p=7441)) | Leverless é legal se tratar o SOCD "properly"; na dúvida, segue a EVO. Bypass não | Proibidos | Com fio. Um botão para LP+HP no mesmo frame é permitido; direção + ataque, não |
| Tekken 8 no EWC 2026 ([rulebook v1.4.2](https://cdn.esportsworldcup.com/resources/uploads/TEKKEN_8_at_2026_Esports_World_Cup_Rulebook_96eb65d7f9.pdf)) | Só **Cima prioritário** (Esq+Dir = neutro, Cima+Baixo = cima) | Proibidos | Com fio. Pausar ou Home = perde o round |
| Street Fighter 6 no EWC 2026 ([rulebook v1.4.2](https://cdn.esportsworldcup.com/resources/uploads/Street_Fighter_6_at_2026_Esports_World_Cup_Rulebook_7681407d17.pdf)) | Não define o modo; proíbe SOCD gerado por um único botão | Proibidos | Com fio. Pausar ou Home = perde o round |
| 2XKO, eventos da Riot ([periféricos](https://2xko.riotgames.com/en-us/news/announcements/2xko-competitive-permitted-peripherals/)) | **Neutro** ou **Cima prioritário**; Última vence, Primeira vence e Bypass proibidos | Proibidos | Proíbe dois botões para a mesma direção ou o mesmo ataque |
| SNK World Championship 2026 ([regulamento](https://www.snk-corp.co.jp/swc2026/rulebook_ver1_ptbr.pdf)) | **Neutro** ou **Bypass**; **Cima prioritário** só fora do Fatal Fury: City of the Wolves | Proibidos | Proíbe direções e ações duplicadas. Com fio |
| Tekken World Tour 2026 ([regras](https://www.bandainamcoent.com/legal/community-events/official-rules-twt)) | Não trata | Proibidos; direção + ataque no mesmo botão é proibido | Pausa ou desconexão = perde o round |
| Capcom Pro Tour 2026 | **(não verificado)**: a página oficial respondeu 403. Regulamentos de 2025 que citam o CPT pedem Cima+Baixo = neutro | Proibidos (não verificado) | — |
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
