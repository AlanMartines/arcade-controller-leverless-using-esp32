# Leverless Arcade Controller — ESP32-S3

**Português** · [English](README.en.md) · [Español](README.es.md)

[![Licenças: MIT · CERN-OHL-P-2.0 · CC BY 4.0](https://img.shields.io/badge/licen%C3%A7as-MIT%20%C2%B7%20CERN--OHL--P--2.0%20%C2%B7%20CC%20BY%204.0-blue)](#licença)
[![CI](https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/actions/workflows/ci.yml/badge.svg)](https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/actions/workflows/ci.yml)
[![GitHub Pages](https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/actions/workflows/pages.yml/badge.svg)](https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/actions/workflows/pages.yml)
[![OpenSSF Scorecard](https://api.scorecard.dev/projects/github.com/AlanMartines/arcade-controller-leverless-using-esp32/badge)](https://scorecard.dev/viewer/?uri=github.com/AlanMartines/arcade-controller-leverless-using-esp32)
<!-- Selo do OpenSSF Best Practices: quando o dono cadastrar o projeto em https://www.bestpractices.dev/pt-BR/projects/new, troque NNNN pelo número do projeto e tire o comentário:
[![OpenSSF Best Practices](https://www.bestpractices.dev/projects/NNNN/badge)](https://www.bestpractices.dev/projects/NNNN)
-->
[![Último commit](https://img.shields.io/github/last-commit/AlanMartines/arcade-controller-leverless-using-esp32?label=%C3%BAltimo%20commit)](https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/commits/main)
[![Modelo 3D](https://img.shields.io/badge/modelo%203D-abrir%20no%20navegador-6f42c1?logo=threedotjs&logoColor=white)](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/)
[![Gravar](https://img.shields.io/badge/gravar%20firmware-pelo%20navegador-c53030?logo=googlechrome&logoColor=white)](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/)
[![Configurar](https://img.shields.io/badge/configurar-WebHID-2b6cb0?logo=googlechrome&logoColor=white)](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/)

[![ESP32-S3](https://img.shields.io/badge/ESP32--S3-HID%20%C2%B7%20XInput%20%C2%B7%20Switch-E7352C?logo=espressif&logoColor=white)](docs/pinout.md)
[![PlatformIO](https://img.shields.io/badge/PlatformIO-firmware-F5822A?logo=platformio&logoColor=white)](firmware/)
[![Arduino IDE](https://img.shields.io/badge/Arduino%20IDE-.ino-00878F?logo=arduino&logoColor=white)](firmware/arduino/)
[![KiCad 9](https://img.shields.io/badge/KiCad-9-314CB0?logo=kicad&logoColor=white)](hardware/)
[![CadQuery](https://img.shields.io/badge/CadQuery-case%203D-1f6feb?logo=python&logoColor=white)](case/)
[![Three.js](https://img.shields.io/badge/Three.js-r187-000000?logo=threedotjs&logoColor=white)](docs/visualizador/)

> **Status (dezembro de 2026): sem teste em hardware.**
> O firmware compila, e a lógica tem testes no PC (com sanitizers e cobertura no CI). Mas **ninguém montou a placa ainda**: XInput, Switch, teclado, OLED, Wi-Fi, gravação pelo navegador e latência estão sem teste real. O case também não foi impresso.
> Veja a [matriz de compatibilidade](docs/compatibilidade.md), com o roteiro de teste. Montou um? [Conte como foi](docs/compatibilidade.md#como-relatar).
>
> **Firmware do site × este manual.** O README e os docs descrevem o firmware do branch `main`: a 2.1.0 mais as mudanças ainda não lançadas ([CHANGELOG](CHANGELOG.md)). O gravador web pode estar servindo um build anterior (protocolo 3), sem recursos descritos aqui, como `SEM RADIO` e `TRAVA CH`. Com ele, o configurador abre só para leitura e teste de botões, com o aviso para atualizar o firmware.

**[📖 Site do projeto](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/)** · **[🎮 Ver o modelo 3D interativo](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/)** · [Modelo aberto, com a eletrônica](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/?aberto=1) · **[⚡ Gravar o firmware pelo navegador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/)** · **[⚙️ Configurar o controle](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/)**

Controle estilo *leverless* (Hitbox) para jogos de luta: só botões. Também tem uma versão **arcade stick**, com alavanca (tabela abaixo). Usa uma **ESP32-S3**, que tem USB nativo: funciona como gamepad HID (DirectInput), como controle de Xbox 360 (**XInput**), como controle de **Nintendo Switch** ou como **teclado**, com polling de 1000 Hz. A limpeza SOCD padrão é **Neutro**, aceita na maioria dos torneios, mas não em todos: veja a [tabela por evento](docs/torneio.md).

**Duas versões no mesmo projeto, com o mesmo firmware e a mesma eletrônica:**

| | Leverless (padrão) | Arcade stick (com alavanca) |
|---|---|---|
| Direções | 4 botões (LEFT, DOWN, RIGHT, UP) | Alavanca Sanwa JLF-TP-8YT (chicote de 5 fios) |
| Botões de ação | 8, layout Hitbox | 8 de 30 mm, layout Vewlix |
| Case | `gerar_case.py` | `gerar_case.py --alavanca` |
| Ligação | 17 botões nos bornes | A alavanca ocupa os bornes das 4 direções (IO4–IO7) |

Ver [Versão com alavanca](#versão-com-alavanca-arcade-stick).

## Modelo 3D

| Fechado | Por dentro (sem o tampo) | Detalhe |
|---|---|---|
| [![Modelo 3D do controle fechado](docs/visualizador/capturas/visualizador_1280.png)](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/) | [![Montagem por dentro: botões, fios e placa](docs/visualizador/capturas/visualizador_1280_dentro.png)](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/?sem=tampo) | [![Detalhe da DevKit, dos bornes e dos fios](docs/visualizador/capturas/visualizador_1280_detalhe.png)](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/?sem=tampo) |

| **Arcade stick** | **Por dentro (sem o tampo)** | |
| [![Modelo 3D do arcade stick](docs/visualizador/capturas/visualizador_1280_alavanca.png)](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/?versao=alavanca) | [![Arcade stick por dentro: alavanca, chicote e placa](docs/visualizador/capturas/visualizador_1280_alavanca_dentro.png)](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/?versao=alavanca&sem=tampo) | |

**[Abrir o modelo 3D interativo](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/)** (o seletor no painel troca entre leverless e [arcade stick](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/?versao=alavanca)): gire, dê zoom, esconda o tampo ou use "Abrir" para ver a eletrônica por dentro. Funciona no celular. A montagem aparece por dentro, ilustrada:
- cada botão com o microswitch e os terminais crimpados;
- um fio colorido por botão, do terminal até o borne do GPIO dele, seguindo a tabela de [docs/pinout.md](docs/pinout.md);
- o GND preto passando de botão em botão;
- os bornes com parafuso;
- o display OLED opcional, com os 4 fios até os bornes;
- a DevKit com o módulo ESP32-S3, as portas USB-C, BOOT/RST, o LED e os chips.

No modo "Abrir", os fios esticam entre os botões e a placa. Para ver por dentro, desmarque *Tampo* ou use [`?sem=tampo`](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/?sem=tampo). Os detalhes pequenos são ilustrativos ([case/detalhes_web.py](case/detalhes_web.py)); as medidas que importam para o case vêm do gerador. Para abrir já com o tampo levantado: [`?aberto=1`](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/?aberto=1).

Arquivos do modelo:

| Arquivo | Para quê |
|---------|----------|
| [montagem_web.glb](case/saida/montagem_web.glb) | Montagem colorida (case, botões, placa de expansão, DevKit), para visualizadores 3D |
| [leverless.glb.gz](docs/visualizador/leverless.glb.gz) | A mesma montagem comprimida, usada pela página |
| [arcade_stick.glb.gz](docs/visualizador/arcade_stick.glb.gz) | A montagem do arcade stick, com a alavanca e o chicote (o `.glb` sem compressão fica em [case/saida/variantes/alavanca/](case/saida/variantes/alavanca/montagem_web.glb)) |
| [tampo.stl](case/saida/tampo.stl), [base.stl](case/saida/base.stl), [teste_encaixe.stl](case/saida/teste_encaixe.stl) | Peças para imprimir. Clique no arquivo para girá-lo no visualizador 3D do próprio GitHub |
| [pes_tpu.stl](case/saida/pes_tpu.stl) | 4 pés antiderrapantes, para imprimir em TPU 95A |
| [case/saida/variantes/](case/saida/variantes/) | Variantes: tampo de acrílico com ímãs (com gabarito DXF/SVG), USB-C de painel, case em duas metades, espaçamento de 31 mm, lados inclinados, terminais bandeira, proteção dos auxiliares, outros layouts e a PCB carrier v2 |
| [montagem_visualizacao.stl](case/saida/montagem_visualizacao.stl) | Montagem inteira em um STL só, para ver no GitHub |
| [case/saida/](case/saida/) | Todos os formatos: STL, 3MF, STEP e GLB |

O tampo tem uma grade de nervuras por baixo, e a base tem molduras para lastro (chapas de aço de 5 mm, 89 × 69 e 39,2 × 50,2 mm, longe da antena) e pés de TPU com haste em cogumelo, que travam sem cola. Com flags, o gerador cria as variantes: tampo de acrílico preso por ímãs, conector USB-C de painel com alívio de tensão, case em duas metades com encaixe tipo cauda de andorinha (para mesas a partir de 203 mm), espaçamento de 31 mm, grupos das mãos girados 12° em sentidos opostos, terminais bandeira (`--terminal-bandeira`, case mais baixo), arruela com anel em volta de Select/Start/Home (`--protecao-aux`), layouts em JSON (`--layout espelhado`, `compacto`, `mixbox` ou `polegar_duplo`), parafusos por baixo com o tampo liso (`--parafusos-por-baixo`), tapete de TPU (`--tapete`), chave de trava (`--chave-trava`), jacks P2 assistivos (`--jacks N`), bisel na frente (`--bisel-frente`), apoio de palma (`--apoio-palma`) e a PCB carrier v2 opcional (`--carrier-v2`, case de 248 × 249 mm com o USB-C da placa na frente). Uma guia de luz impressa leva o LED de status da DevKit até o tampo. O relatório de cada variante traz a massa e o centro de gravidade. As flags se combinam (por exemplo, arcade stick com acrílico e display). Detalhes e recomendações de impressão em [docs/case-variantes.md](docs/case-variantes.md). O modelo ainda não foi impresso nem montado.

Tudo é gerado por código: `cd case && ../.venv-cad/bin/python gerar_case.py` reconstrói as peças, as prévias, o GLB e a cópia `.glb.gz` do visualizador. Com `--so-web`, regera só o GLB e a cópia comprimida. O visualizador ([docs/visualizador/](docs/visualizador/)) usa o Three.js copiado na própria pasta, um leitor de GLB próprio e uma câmera orbital própria, sem CDN.

## O que tem aqui

| Pasta | Conteúdo |
|-------|----------|
| [firmware/](firmware/) | Firmware PlatformIO (Arduino), com testes da lógica no PC; sketches para a Arduino IDE em [firmware/arduino/](firmware/arduino/) (com abas ou num `.ino` único) |
| [hardware/](hardware/) | PCB *carrier* v2.2 no KiCad 9 (DevKitC-1 ou YD-ESP32-S3, bornes, proteção ESD, USB-C com TVS, conector da JLF e, opcionais, chave de trava, header Brook de 20 vias, jacks assistivos na borda da frente e pads de acesso para medição), placa de botão hot-swap e pacotes de fabricação. **Opcional**: o padrão é a placa de expansão de bornes pronta (ver [docs/wiring.md](docs/wiring.md)). A v2 nunca foi fabricada |
| [case/](case/) | Case impresso em 3D (tampo, base e peça de teste), gerado em CadQuery |
| [docs/visualizador/](docs/visualizador/) | Visualizador 3D web (publicado pelo GitHub Pages a partir de `docs/`) |
| [docs/gravar/](docs/gravar/) | Gravador de firmware pelo navegador (ESP Web Tools hospedado no próprio site, sem CDN) |
| [docs/configurar/](docs/configurar/) | Página de configuração por WebHID: modo USB, SOCD, perfis, remapeamento, trava, backup, estatísticas |
| [docs/overlay/](docs/overlay/) | Overlay de entradas para OBS e streams (WebHID, Gamepad API ou UART com fio) |
| [docs/treino/](docs/treino/) | Treino de execução com os tempos marcados pelo próprio firmware |
| [docs/uso.md](docs/uso.md) | **Manual de uso**: modos, combos de boot, atalhos, trava, menu do OLED, Wi-Fi, atualização |
| [docs/problemas.md](docs/problemas.md) | Problemas comuns, por sintoma |
| [docs/acessibilidade.md](docs/acessibilidade.md) | Acessibilidade: botão em modo alternar, entradas assistivas, retorno sem display |
| [docs/torneio.md](docs/torneio.md) | Regras de torneio por evento, modo torneio e "teste do juiz" |
| [docs/compatibilidade.md](docs/compatibilidade.md) | Matriz de compatibilidade e roteiro de teste em hardware |
| [docs/latencia.md](docs/latencia.md) | Latência: o que esperar e como medir em casa |
| [docs/montagem.md](docs/montagem.md) | Guia de montagem passo a passo |
| [docs/montagens.md](docs/montagens.md) | Galeria de montagens da comunidade (ainda vazia) |
| [docs/pesquisa-melhorias.md](docs/pesquisa-melhorias.md) | Pesquisa de firmwares, regras de torneio, consoles e projetos parecidos ([dez/2026](docs/pesquisa-melhorias-2026-12.md), [rodada 2](docs/pesquisa-melhorias-2026-12-r2.md)) |
| [.github/workflows/](.github/workflows/) | CI (testes, build, ERC/DRC, case, site) e release automática por tag |
| [mkdocs.yml](mkdocs.yml) | Site de documentação gerado a partir de `docs/*.md` |
| [docs/pinout.md](docs/pinout.md) | Mapa de pinos, **a fonte única** para firmware e PCB |
| [docs/wiring.md](docs/wiring.md) | Como ligar os botões: esquema, tabela botão → borne, GND em cadeia |
| [docs/bom.md](docs/bom.md) | Lista de peças por versão, com preços em R$ (dezembro de 2026) |
| [docs/pesquisa-case.md](docs/pesquisa-case.md) | Pesquisa de medidas: botões japoneses (Sanwa, Seimitsu, Qanba), placa de expansão, DevKit, lojas no Brasil |

## Recursos do firmware

Tudo abaixo compila e tem a lógica testada no PC, mas **nada foi testado numa placa ou num console** (ver [Limitações](#limitações-atuais)).

- **Modos USB**, escolhidos segurando um botão ao conectar (mesma convenção do GP2040-CE):
  - **HID / DirectInput** (padrão): gamepad genérico no PC, com configuração pelo navegador. No PS3, responde ao pedido que habilita o botão PS (sem teste no console);
  - **XInput**: controle de Xbox 360 no PC (reconhecido sem configuração pela maioria dos jogos no Windows). Mostra o número do jogador (P1–P4) no OLED e no LED. Uma opção liga o descritor completo de 4 interfaces, para adaptadores;
  - **Nintendo Switch**: como um controle com fio HORIPAD;
  - **Teclado**: teclado USB com o mapa de teclas do GP2040-CE.
  - **Minis retrô** (Astro City Mini, Egret II Mini, NEOGEO Mini, Mega Drive Mini, PC Engine Mini e PlayStation Classic), com os relatórios conferidos contra os do GP2040-CE. Estes não têm combo de boot: escolha no configurador, no menu do OLED ou pela página do Wi-Fi.
- **17 botões**: 4 direções, 8 de ação (B1–B4, L1, R1, L2, R2), Select, Start, Home, L3, R3.
- **5 modos SOCD** (direções opostas juntas): *Neutro* (padrão), *Cima prioritário*, *Última vence*, *Primeira vence* e *Bypass*. Cada torneio aceita modos diferentes: veja a [tabela por evento](docs/torneio.md).
- **4 perfis**, cada um com nome, SOCD, modo das direções (D-pad, analógico esquerdo ou direito), **remapeamento** 1:1, modo **4 direções** e **jogo-alvo** (SF6, Tekken 8, 2XKO, Fatal Fury e outros). Perfis podem ser desativados, e o atalho de troca pula os desativados. A **orientação** (giro de 90° em 90°, com ou sem espelho, para alavanca montada de lado) vale para todos os perfis.
- **Trava = modo torneio**: segura Select, Start e Home, desliga os atalhos e faz as páginas recusarem reiniciar, trocar o modo USB, desligar a trava, entrar no gravador e voltar ao padrão de fábrica. Com a trava, os combos de boot de modo USB só valem segurados por 1,5 s. Sai segurando `S1` + `S2` + `A1` por 2 s, ou por uma **chave física opcional** (IO21) que, em LOCK, nem esse atalho destrava.
- **Validador de conformidade** (só avisa): dois botões na mesma direção ou no mesmo ataque, modo 4 direções, SOCD fora da regra do jogo-alvo do perfil e botão em modo alternar. Os presets do configurador só aplicam modos permitidos pela [tabela de regras](docs/torneio.md).
- **Atalhos com o controle ligado** (Select+Start): trocar SOCD, perfil, D-pad e ligar a trava sem reconectar.
- **Estado sem display**: ao ligar, ao travar e ao mudar algo pelos atalhos, o LED pisca o SOCD (na cor do modo USB) e o perfil (em branco). Segurar `S1` + `A1` por 2 s repete, mesmo com a trava. Buzzer opcional com os mesmos padrões, mudo com a trava.
- **Configuração pelo navegador** (WebHID, Chrome/Edge), pelo cabo USB, sem instalar nada, com backup em JSON, em português ou inglês. Também **atualiza o firmware pela própria porta USB**, com confirmação física no controle.
- **Página própria no controle, pelo Wi-Fi** (segurando `S2` ao conectar): funciona no celular, sem internet e sem app, com os botões ao vivo, telemetria e toda a configuração. Ela só configura: o firmware nunca é atualizado pelo Wi-Fi. Jogando, o rádio fica desligado; no modo configuração, a potência de transmissão é reduzida. Uma opção desativa o Wi-Fi de vez (`SEM RADIO` no OLED).
- **Sem turbo nem macros, de propósito**: são proibidos pela EVO, Capcom Pro Tour, Tekken World Tour e Combo Breaker. Cada botão físico aciona no máximo um botão do jogo. O modo *alternar* (para acessibilidade) é por botão, desligado por padrão, avisado pelo validador e ignorado com a trava.
- **Debounce sem atraso**: o toque vale na hora; só as trepidações dos 3 ms seguintes são ignoradas. Tempo configurável, com confirmação opcional contra ruído.
- **Robustez**: watchdog, modo seguro depois de 3 travamentos seguidos, reenvio do estado quando o USB reconecta, gravação da configuração adiada para quando nenhum botão está apertado, cópia A/B da configuração em outra partição (restaurada se a NVS for apagada), reaplicação periódica dos pull-ups, aviso de botão preso e resumo do último travamento (core dump) no configurador.
- **Telemetria e latência**: repiques por botão, histograma do laço e do tempo até o USB (casado por número de sequência), taxa real de polling, histórico de entradas no OLED e um **modo de teste de polling** (só na RAM) para medidores como o Gamepadla.
- **Identificação do build**: o `git describe` do build e o `elf_sha256` aparecem no log, no configurador, na página do Wi-Fi e na tela *Sobre* do OLED (segure `S1` + `A1` por 2 s), para comparar com a release.
- **Nome USB personalizável** (o nome que o PC mostra), com efeito depois de reiniciar.
- **Extras opcionais**, sem biblioteca externa: LED RGB da DevKit mostrando o modo (sem o par vermelho/verde), display OLED SSD1306 com estado, histórico de entradas e um **menu de ajustes navegado pelos próprios botões**, buzzer e saída UART para o [overlay](docs/overlay/) de quem joga em console.
- **No navegador, além do configurador**: [overlay de entradas](docs/overlay/) para OBS e [treino de execução](docs/treino/) com os tempos marcados pelo firmware (só leitura: nada volta para o jogo).
- **Sem bibliotecas extras**: além do núcleo Arduino, só APIs nativas do ESP-IDF e da TinyUSB (descritores próprios, driver de classe XInput próprio, `nvs_*`, `esp_partition_*`, `esp_core_dump_*`, `gpio_config`, `esp_timer`, RMT, LEDC, `uart_*`, `Wire` e, só no modo configuração, `esp_wifi` e `esp_http_server`). O log sai pela classe `Serial` na porta `UART`, a 115200.

## Ligação

Os botões vão parafusados numa **placa de expansão de bornes** pronta, com a DevKit ESP32-S3 (clone YD-ESP32-S3) encaixada nela. Não é preciso soldar nem fabricar PCB.

![Esquema de ligação](docs/esquema_ligacao.svg)

- **Cada botão tem 2 terminais:** um vai ao borne do seu GPIO, o outro ao **GND**. O GND passa de botão em botão, em 2 ou 3 ramos (direções, ação, auxiliares), cada um num borne `GND`. Trance os lances longos com o GND, contra ruído ([wiring.md](docs/wiring.md#contra-ruído-botões-fantasma)).
- O firmware liga os pull-ups internos, então não há resistor nem alimentação nos botões.
- 15 botões usam a fileira de bornes **IO** (`IO4` a `IO18`); `L3` e `R3` usam `IO1` e `IO2`, na fileira **TX/RX**.

| Botão | UP | DOWN | LEFT | RIGHT | B1 | B2 | B3 | B4 | R1 | R2 | L1 | L2 | S1 | S2 | A1 | L3 | R3 |
|-------|----|------|------|-------|----|----|----|----|----|----|----|----|----|----|----|----|----|
| Borne | IO4 | IO5 | IO6 | IO7 | IO15 | IO16 | IO17 | IO18 | IO8 | IO9 | IO10 | IO11 | IO12 | IO13 | IO14 | IO1 | IO2 |

Os detalhes estão em [docs/wiring.md](docs/wiring.md): posição de cada borne, ordem do GND, bornes que devem ficar vazios e como encaixar a DevKit. O mapa completo de pinos fica em [docs/pinout.md](docs/pinout.md).

> A ordem da fileira TX/RX foi deduzida da pinagem da DevKit. Confira os nomes impressos na sua placa antes de ligar `L3` e `R3`.

## Display OLED (opcional)

Display **0,96" SSD1306 128×64 I²C** de 4 pinos, preso por baixo do tampo atrás de uma janela. Mostra o estado e o [menu de ajustes](docs/uso.md#menu-no-display-oled).

```bash
cd case
../.venv-cad/bin/python gerar_case.py --oled               # leverless: canto de trás, à esquerda
../.venv-cad/bin/python gerar_case.py --alavanca --oled    # arcade stick: na frente, entre as mãos
```

- **Ligação:** `GND` → `GND`, `VCC` → `3.3V`, `SCL` → `IO42`, `SDA` → `IO41`. Alguns módulos trocam `GND` e `VCC`: confira a serigrafia do seu. Detalhes em [docs/wiring.md](docs/wiring.md#display-oled-opcional).
- **Fixação:** 4 parafusos M2 × 5 auto-atarraxantes em pinos impressos no tampo. A distância entre os furos do módulo é estimativa: **imprima primeiro o `gabarito_oled`**.
- O firmware acha o display sozinho; sem ele, o controle funciona igual.

## Versão com alavanca (arcade stick)

[![Prévia do case com alavanca](case/saida/variantes/alavanca/previa.png)](case/saida/variantes/alavanca/)

```bash
cd case
../.venv-cad/bin/python gerar_case.py --alavanca
```

- **Alavanca Sanwa JLF-TP-8YT** à esquerda e **8 botões de 30 mm no layout Vewlix** à direita; Select, Start, Home, L3 e R3 (24 mm) numa fileira atrás. Os 4 botões de direção saem do tampo.
- **Modelo 3D:** [abrir a versão com alavanca no visualizador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/?versao=alavanca).
- **Ligação:** o chicote de 5 fios da JLF vai nos mesmos bornes das direções: GND no `GND`, e cima, baixo, esquerda e direita em `IO4`, `IO5`, `IO6` e `IO7`. O firmware não muda. Detalhes em [docs/wiring.md](docs/wiring.md#com-alavanca-arcade-stick).
- **Direções trocadas?** A placa da JLF vai girada 90° no case. Se o ↑ sair como → (ou outra direção), escolha a orientação (giro, com ou sem espelho) na página de configuração ou no menu do OLED. Ela vale para todos os perfis.
- **SOCD:** a alavanca não aperta direções opostas juntas, então o modo SOCD não muda nada nela.
- **Display OLED:** `gerar_case.py --alavanca --oled` põe a janela na frente, entre as mãos. No menu, escolha `TELA` → `STICK`.
- **Layout Vewlix:** as posições dos botões vêm do [FightStickLayoutProject](https://github.com/JasensCustoms/FightStickLayoutProject) (JasensCustoms, CC BY-SA 4.0), que por sua vez foi traçado dos diagramas do [slagcoin.com](https://www.slagcoin.com/joystick/layout.html). Usamos só as medidas; ver [Licença](#licença).
- **Medidas da JLF não verificadas.** A Sanwa não publica desenho; furação, corpo e altura vêm dos desenhos do vendedor, e o rebaixo da arruela de poeira é estimativa. **Imprima primeiro o `gabarito_alavanca`** e confira com a sua alavanca antes de imprimir o tampo. Ver [docs/case-variantes.md](docs/case-variantes.md#--alavanca-arcade-stick-com-sanwa-jlf-e-layout-vewlix).

## Uso e configuração

O manual completo está em **[docs/uso.md](docs/uso.md)**. O essencial:

| Segure ao conectar | Efeito |
|---|---|
| `B3` / `B2` / `B1` / `R2` | Modo HID (padrão) / XInput / Switch / teclado |
| `S2` + `←` `↑` `→` `↓` | SOCD Neutro / Cima prioritário / Última vence / Primeira vence |
| `S2` sozinho | Modo configuração por Wi-Fi |
| `S1` + `S2` + `A1` | Padrão de fábrica |

- **Atalhos:** com o controle ligado, segure `S1` + `S2` e aperte uma direção (SOCD), `B1`–`B4` (perfil), `R1` (modo das direções) ou `A1` (liga a trava). No Switch, `R3` é Capture.
- **Trava (modo torneio):** liga com `S1` + `S2` + `A1`; desliga segurando os três por 2 s. Ver [docs/torneio.md](docs/torneio.md).
- **Menu no OLED:** segure `S1` + `S2` por 2 s (só com o display).
- **Configurador pelo cabo:** [página de configuração](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/) (Chrome/Edge, modo HID). No Linux, precisa de uma [regra udev](docs/uso.md#configurar-pelo-navegador-webhid).
- **Pelo celular:** segure `S2` ao conectar e entre na rede `Leverless-XXXX`. Com display, a senha aparece na tela; sem display, é `leverless` e a página obriga a trocar no primeiro acesso.

[![Página de configuração](docs/configurar/captura.png)](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/)

## Como gravar

### Pelo navegador (mais fácil)

Abra o **[gravador web](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/)** no Chrome ou no Edge do computador (também no Firefox 151+ e no Chrome Android com cabo OTG; iPhone não funciona), ligue o cabo na porta USB-C **`COM`/`UART`** da placa e clique em *Conectar e gravar*. Se a placa não entrar em modo de gravação, segure **BOOT** e aperte **RST**.

Com o controle já montado, dá para atualizar **pela porta `USB`** sem abrir o case: no configurador, *Atualizar firmware*, e segure Start por 2 s no controle ([docs/uso.md](docs/uso.md#atualizar-o-firmware)).

O gravador grava as partes do firmware em separado e **não apaga a configuração**. Os arquivos são gerados por `firmware/tools/gerar_bin_web.sh`, e a placa precisa de 8 MB de flash ou mais.

### Pelo PlatformIO

1. Instale o [PlatformIO](https://platformio.org/install) (extensão do VS Code ou `pip install platformio`).
2. Ligue a DevKit (YD-ESP32-S3, a recomendada na [lista de peças](docs/bom.md#1-eletrônica-as-duas-versões), ou DevKitC-1) pela porta USB-C marcada **`UART`** (ou `COM`).
3. Na pasta `firmware/`:

   ```bash
   pio run -e esp32s3 -t upload
   ```

   Se a gravação não começar, segure o botão `BOOT`, aperte e solte `RST`, solte `BOOT` e tente de novo.
4. Passe o cabo para a porta marcada **`USB`**. O PC deve mostrar o dispositivo **"Leverless ESP32-S3"**.

### Pela Arduino IDE

Há dois sketches prontos: [firmware/arduino/leverless/](firmware/arduino/leverless/), com um arquivo por módulo (abas na IDE), e [firmware/arduino/leverless_unico/leverless_unico.ino](firmware/arduino/leverless_unico/leverless_unico.ino), com **tudo num arquivo só**. Os dois são gerados a partir das mesmas fontes do PlatformIO por `python3 firmware/arduino/gerar_sketch.py`, então não edite esses arquivos à mão.

1. Na Arduino IDE 2.x, instale o pacote de placas **esp32** da Espressif pelo Gerenciador de Placas. O CI compila com a versão **4.0.0**. Nenhuma biblioteca extra é necessária.
2. Abra `firmware/arduino/leverless/leverless.ino` (os outros arquivos aparecem como abas) ou o `leverless_unico.ino`.
3. Em *Ferramentas*, escolha:
   - Placa: **ESP32S3 Dev Module**
   - USB Mode: **USB-OTG (TinyUSB)**. Sem isso, o controle não aparece no PC.
   - USB CDC On Boot: **Disabled**
   - Upload Mode: **UART0 / Hardware CDC**
   - Flash Size: **8MB (64Mb)**
   - Partition Scheme: **8M with spiffs (3MB APP/1.5MB SPIFFS)**. O padrão da IDE é para 4 MB: o aplicativo já ocupa ~86 % dessa partição e logo deixa de caber, e a tabela de partições fica diferente da do gravador web e do PlatformIO (a cópia de segurança da configuração e o relatório de travamento mudam de lugar e se perdem na próxima atualização). É a mesma combinação que o CI compila (`FlashSize=8M,PartitionScheme=default_8MB`).
   - Porta: a da entrada **`UART`**
4. Clique em *Carregar* e depois passe o cabo para a porta **`USB`**, como no passo 4 acima.

Para testar: no Windows, `Win+R` → `joy.cpl`; em qualquer sistema, um testador de gamepad no navegador. No Steam, o controle aparece como "gamepad genérico" e pode ser mapeado em *Configurações → Controle*.

### Testes da lógica (no PC, sem placa)

```bash
cd firmware
pio test -e native          # lógica
pio test -e native_asan     # a mesma, com AddressSanitizer e UBSan
```

Para conferir tudo o que o CI confere nos arquivos gerados (versão, página, sketch, vetores, descritores, pinos, menu do OLED, protocolo do gravador, locks), rode `firmware/tools/conferir_gerados.sh`; `firmware/tools/conferir_tudo.sh` junta isso aos testes ([CONTRIBUTING](CONTRIBUTING.md)).

A cada push, o [CI](.github/workflows/ci.yml) roda esses testes (também com cobertura), confere os arquivos gerados, os descritores USB e os pinos (código × docs × netlist), testa o protocolo das páginas (também no navegador, com um WebHID simulado), confere os descritores HID no kernel Linux, compila o firmware e o sketch da Arduino IDE, confere ERC/DRC da PCB com o `kicad-cli`, gera o case, gera o site e roda o `reuse lint`. O fuzz roda a cada push no `main` que mexe no núcleo e toda semana, com corpus guardado. O job **"CI ok"** junta todos os outros. Uma tag `vX.Y.Z` (igual a [firmware/VERSION](firmware/VERSION)), num commit do `main` com o CI verde, publica uma release com as partes do firmware (com `flash_args`), o `*-merged.bin` (só para a primeira gravação ou para zerar: volta tudo ao padrão de fábrica, inclusive a cópia de segurança da configuração), as peças de impressão do case padrão (STL e 3MF, inclusive a peça de teste de fixação, os pés e a guia de luz) e um zip por variante do case (STL, 3MF, gabaritos e relatório), com somas SHA-256, atestação de proveniência e os [avisos de licença de terceiros](THIRD_PARTY_NOTICES.txt). Como conferir um binário: [SECURITY.md](SECURITY.md#conferir-um-binário). A release também pode ser ensaiada pelo botão, sem publicar (`dry_run`). As mudanças de cada versão ficam no [CHANGELOG](CHANGELOG.md), e o [CONTRIBUTING](CONTRIBUTING.md) explica como colaborar.

### Medir a latência

O firmware mede sozinho o intervalo do laço e, no modo HID com a medição contínua ligada, o tempo da leitura até o USB confirmar o envio (histogramas, no configurador). O `IO47` inverte o nível a cada relatório entregue à USB, sempre, para osciloscópio ou analisador lógico. O pior caso teórico é de uns 2 ms a 1000 Hz (4 ms no Mac). Método e bancada em [docs/latencia.md](docs/latencia.md). **Nenhum número foi medido ainda.**

## Limitações atuais

- **Sem teste em hardware.** Tudo compila e a lógica tem testes no PC, mas nada rodou numa placa real nem num console ([compatibilidade](docs/compatibilidade.md)).
- **PS4/PS5 não são suportados diretamente, de propósito.** Sem um chip licenciado, o PS4 desconecta depois de uns 8 minutos. Repassar a autenticação de um controle original exigiria uma segunda porta USB host: daria com um MAX3421E, mas isso pede placa nova, biblioteca fora do núcleo e um controle licenciado dentro do case. Extrair chaves de controle original está descartado. O caminho para jogar num PS4/PS5 é um conversor externo (como os da Brook): o guia, com o que cada torneio aceita, está em [docs/compatibilidade.md](docs/compatibilidade.md). Nenhum conversor foi testado com este controle.
- **Xbox 360 no console** (autenticação XSM3) também está fora, pela mesma regra de não usar chaves extraídas. O XInput é para PC.
- **IDs USB:** XInput e Switch usam IDs de outros fabricantes (045E:028E e 0F0D:0092), como o GP2040-CE, porque o Windows e o Switch só aceitam controles que conhecem. Para uso pessoal e de hobby; um produto comercial precisaria de avaliação jurídica. O modo HID ainda usa o ID provisório 303A:1001; o pedido de um PID próprio à Espressif e ao pid.codes (VID 1209) está preparado, ainda não enviado ([pedido-pid.md](docs/pedido-pid.md)). Os minis retrô também usam os IDs dos controles originais, só no modo que o usuário escolhe.
- **Versão com alavanca e display sem montagem real**: os cases foram conferidos só no gerador. As medidas da JLF e a furação do display não foram verificadas: imprima antes o `gabarito_alavanca` e o `gabarito_oled`.
- Sem Bluetooth: o projeto usa cabo de propósito, por causa da latência e das regras de torneio.
- Os modos dos minis retrô, o botão PS do PS3, a chave de trava, o buzzer e a saída UART do overlay só foram conferidos no código e nos testes no PC.
- **XInput composto** (XInput + configurador no mesmo modo) existe só num firmware compilado com `-D LV_XINPUT_COMPOSITO`, com o PID de teste 1209:0001: fica desligado até haver um PID próprio e um teste no Windows.
- O **menu do OLED** tem jogo-alvo, perfis ativados, limpar "alternar", Wi-Fi desativado, XInput completo, autoteste de curtos e *Sobre*, mas o nome do perfil, o nome USB e os botões do "alternar" só se editam no configurador ou na página do Wi-Fi.

## Regulatório (quem for vender)

Não é aconselhamento jurídico.

- **Uso próprio:** montar um controle para você mesmo, com a DevKit e o módulo ESP32-S3-WROOM-1 como vêm de fábrica, é o uso para o qual o projeto foi pensado.
- **Vender unidades montadas é outra coisa.** O módulo tem certificação própria (no Brasil, homologação Anatel; nos EUA, FCC ID), mas isso não dispensa a avaliação do produto final: no Brasil, um produto com radiofrequência vendido pronto precisa de homologação na Anatel, e outros países têm regras equivalentes (FCC, CE). Conte também com a segurança elétrica e com as marcas citadas (IDs USB de terceiros, nomes de consoles).
- **Sem Wi-Fi não resolve tudo.** Desativar o Wi-Fi pela configuração reduz o uso do rádio, mas o módulo continua lá: a avaliação continua necessária.
- Certificados do módulo: [página de certificados da Espressif](https://www.espressif.com/en/support/documents/certificates) e o [certificado Anatel do ESP32-S3-WROOM-1](https://www.espressif.com/sites/default/files/ESP32-S3-WROOM-1%20Anatel%20Certification.pdf).

## Próximos passos possíveis

- Testar e medir XInput, Switch e a latência em hardware real, publicando os resultados.
- PCB opcional com *hot-swap* para switches de teclado de perfil baixo (Kailh Choc v2).
- Versão com sensores Hall (rapid trigger). O ADC do ESP32-S3 não lê 17 canais em modo contínuo: vai precisar de multiplexador ou ADC externo ([pesquisa](docs/pesquisa-melhorias.md#p4--extras)).

## Referências

- [GP2040-CE](https://gp2040-ce.info/): firmware de referência (RP2040); a convenção de modos e o mapeamento XInput/Switch seguem o dele
- [espp/usb_device, exemplo XInput](https://components.espressif.com/components/espp/usb_device/examples/xinput_example): XInput com TinyUSB no ESP32-S3
- [ESP Web Tools](https://esphome.github.io/esp-web-tools/): gravação pelo navegador
- [Leverless Arcade Controller Using a Raspberry Pi Pico (Instructables)](https://www.instructables.com/Leverless-Arcade-Controller-Using-a-Raspberry-Pi-P/)
- [tommybee456/Esp32Fightpad](https://github.com/tommybee456/Esp32Fightpad): ESP32 clássico via Bluetooth
- [kj831ca/ESP32-S2_Hitbox](https://github.com/kj831ca/ESP32-S2_Hitbox): ESP32-S2 com USB nativo
- [Hall effect custom leverless (r/fightsticks)](https://www.reddit.com/r/fightsticks/comments/1m9za5s/hall_effect_custom_leverless/)
- [Modular arcade controller (frankylau5)](https://frankylau5.wordpress.com/2025/06/18/modular-arcade-controller/)
- [ESP32 button display controller (schematik.io)](http://schematik.io/projects/esp32-button-display-controller-9eys)

## Licença

Cada tipo de obra tem a sua licença. Todas são permissivas: dá para usar, modificar, fabricar e vender, inclusive em projetos fechados, desde que se mantenham os avisos e o crédito. O projeto é fornecido "no estado em que se encontra", sem garantia.

| O quê | Licença | Texto |
|---|---|---|
| Código: firmware, scripts geradores, páginas web | **MIT** | [LICENSE](LICENSE), [LICENSES/MIT.txt](LICENSES/MIT.txt) |
| Hardware e case: PCB (KiCad), arquivos de fabricação, peças 3D (STL, 3MF, STEP, GLB) | **CERN-OHL-P-2.0** | [LICENSES/CERN-OHL-P-2.0.txt](LICENSES/CERN-OHL-P-2.0.txt) |
| Documentação e imagens: README, `docs/*.md`, capturas, esquemas | **CC BY 4.0** | [LICENSES/CC-BY-4.0.txt](LICENSES/CC-BY-4.0.txt) |

O arquivo [REUSE.toml](REUSE.toml) diz a licença de cada caminho, e o CI confere com o `reuse lint`. Até a versão 2.1.0, tudo estava sob MIT; essas versões continuam valendo sob MIT.

**Terceiros** mantêm as próprias licenças:
- Three.js, em [docs/visualizador/vendor/](docs/visualizador/vendor/): MIT ([LICENSE-three.txt](docs/visualizador/vendor/LICENSE-three.txt)).
- ESP Web Tools, em [docs/gravar/vendor/](docs/gravar/vendor/): Apache-2.0.
- O firmware compilado (`docs/gravar/firmware/` e as releases) inclui o núcleo Arduino-ESP32 (LGPL-2.1-or-later) e o ESP-IDF com a TinyUSB (Apache-2.0 e MIT). O código-fonte de todos é público. A lista completa, com versões, fontes e como religar o núcleo, está no [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt), que vai junto de cada release.
- O teste diferencial do SOCD (`firmware/test/test_diferencial/`) contém uma cópia de uma função do [GP2040-CE](https://github.com/OpenStickCommunity/GP2040-CE) (MIT), só para os testes no PC.

**Crédito do layout Vewlix.** As posições dos 8 botões da versão arcade stick vêm do [FightStickLayoutProject](https://github.com/JasensCustoms/FightStickLayoutProject), de JasensCustoms (CC BY-SA 4.0), que traçou os diagramas do [slagcoin.com](https://www.slagcoin.com/joystick/layout.html). O projeto usa só as medidas (36 mm entre colunas, fileiras a 39 mm, 59 mm da alavanca ao primeiro botão), digitadas nos dados do case (`case/layouts/hitbox.json`); nenhum arquivo DXF ou SVG de lá foi copiado. Medidas são fatos, mas o crédito é devido: obrigado ao slagcoin e ao JasensCustoms.

Os nomes Sanwa, Seimitsu, Qanba, Espressif, Hit Box, Microsoft, Xbox, Nintendo, Switch, HORI e Sony citados na documentação pertencem aos respectivos donos.
