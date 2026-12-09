# Leverless Arcade Controller — ESP32-S3

[![Licença: MIT](https://img.shields.io/github/license/AlanMartines/arcade-controller-leverless-using-esp32?label=licen%C3%A7a)](LICENSE)
[![CI](https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/actions/workflows/ci.yml/badge.svg)](https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/actions/workflows/ci.yml)
[![GitHub Pages](https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/actions/workflows/pages/pages-build-deployment/badge.svg)](https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/actions/workflows/pages/pages-build-deployment)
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

**[🎮 Ver o modelo 3D interativo](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/)** · [Modelo aberto, com a eletrônica](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/?aberto=1) · **[⚡ Gravar o firmware pelo navegador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/)** · **[⚙️ Configurar o controle](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/)**

Controle estilo *leverless* (Hitbox) para jogos de luta: só botões. Também tem uma versão **arcade stick**, com alavanca (tabela abaixo). Usa uma **ESP32-S3**, que tem USB nativo: funciona como gamepad HID (DirectInput), como controle de Xbox 360 (**XInput**) ou como controle de **Nintendo Switch**, com polling de 1000 Hz. A limpeza SOCD padrão é **Neutro**, a opção mais segura nas regras de torneio atuais (ver [docs/pesquisa-melhorias.md](docs/pesquisa-melhorias.md)).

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
| [case/saida/variantes/](case/saida/variantes/) | Variantes: tampo de acrílico com ímãs (com gabarito DXF/SVG), USB-C de painel, case em duas metades, espaçamento de 31 mm e lados inclinados |
| [montagem_visualizacao.stl](case/saida/montagem_visualizacao.stl) | Montagem inteira em um STL só, para ver no GitHub |
| [case/saida/](case/saida/) | Todos os formatos: STL, 3MF, STEP e GLB |

O tampo tem uma grade de nervuras por baixo, e a base tem uma moldura para lastro (chapa de aço de até 89 × 69 × 3 mm) e encaixes para os pés de TPU. Com flags, o gerador cria as variantes: tampo de acrílico preso por ímãs, conector USB-C de painel com alívio de tensão, case em duas metades com encaixe tipo cauda de andorinha (para mesas a partir de 203 mm), espaçamento de 31 mm e grupos das mãos girados 12° em sentidos opostos. As flags se combinam (por exemplo, arcade stick com acrílico e display). Detalhes e recomendações de impressão em [docs/case-variantes.md](docs/case-variantes.md). O modelo ainda não foi impresso nem montado.

Tudo é gerado por código: `cd case && ../.venv-cad/bin/python gerar_case.py` reconstrói as peças, as prévias, o GLB e a cópia `.glb.gz` do visualizador. Com `--so-web`, regera só o GLB e a cópia comprimida. O visualizador ([docs/visualizador/](docs/visualizador/)) usa o Three.js copiado na própria pasta, um leitor de GLB próprio e uma câmera orbital própria, sem CDN.

## O que tem aqui

| Pasta | Conteúdo |
|-------|----------|
| [firmware/](firmware/) | Firmware PlatformIO (Arduino), com testes da lógica no PC; sketches para a Arduino IDE em [firmware/arduino/](firmware/arduino/) (com abas ou num `.ino` único) |
| [hardware/](hardware/) | PCB *carrier* no KiCad 9 e pacote de fabricação. **Opcional**: o padrão agora é a placa de expansão de bornes pronta (ver [docs/wiring.md](docs/wiring.md)) |
| [case/](case/) | Case impresso em 3D (tampo, base e peça de teste), gerado em CadQuery |
| [docs/visualizador/](docs/visualizador/) | Visualizador 3D web (publicado pelo GitHub Pages a partir de `docs/`) |
| [docs/gravar/](docs/gravar/) | Gravador de firmware pelo navegador (ESP Web Tools hospedado no próprio site, sem CDN) |
| [docs/configurar/](docs/configurar/) | Página de configuração por WebHID: modo USB, SOCD, perfis, remapeamento, trava, backup |
| [docs/latencia.md](docs/latencia.md) | Como medir a latência do controle em casa |
| [docs/montagem.md](docs/montagem.md) | Guia de montagem passo a passo |
| [docs/pesquisa-melhorias.md](docs/pesquisa-melhorias.md) | Pesquisa de firmwares, regras de torneio, consoles e projetos parecidos |
| [.github/workflows/](.github/workflows/) | CI (testes, build, ERC/DRC, case) e release automática por tag |
| [docs/pinout.md](docs/pinout.md) | Mapa de pinos, **a fonte única** para firmware e PCB |
| [docs/wiring.md](docs/wiring.md) | Como ligar os botões: esquema, tabela botão → borne, GND em cadeia |
| [docs/bom.md](docs/bom.md) | Lista de peças, opções de botão e de case |
| [docs/pesquisa-case.md](docs/pesquisa-case.md) | Pesquisa de medidas: botões japoneses (Sanwa, Seimitsu, Qanba), placa de expansão, DevKit, lojas no Brasil |

## Recursos do firmware

- **3 modos USB**, escolhidos segurando um botão ao conectar (mesma convenção do GP2040-CE):
  - **HID / DirectInput** (padrão): gamepad genérico no PC, com configuração pelo navegador;
  - **XInput**: controle de Xbox 360 no PC (reconhecido sem configuração pela maioria dos jogos no Windows);
  - **Nintendo Switch**: como um controle com fio HORIPAD.
- **17 botões**: 4 direções, 8 de ação (B1–B4, L1, R1, L2, R2), Select, Start, Home, L3, R3.
- **5 modos SOCD** (direções opostas juntas):
  - *Neutro* (padrão): Esq+Dir e Cima+Baixo vão a neutro. É o mais seguro em torneio: EVO e Combo Breaker proíbem enviar direções opostas juntas.
  - *Cima prioritário*: Esq+Dir = neutro, Cima+Baixo = cima (Hit Box clássico).
  - *Última vence* e *Primeira vence*: vale a direção apertada por último ou primeiro.
  - *Bypass*: sem limpeza, para jogos que limpam sozinhos (ilegal na maioria dos torneios).
- **4 perfis**, cada um com SOCD, modo das direções (D-pad, analógico esquerdo ou direito) e **remapeamento** de botões.
- **Atalhos com o controle ligado** (Select+Start): trocar SOCD, perfil, D-pad e trava sem reconectar.
- **Giro das direções** em passos de 90°, para alavanca montada de lado (o que chega como ↑ passa a valer →, e assim por diante). Fica salvo no controle, não no perfil.
- **Trava de Select/Start/Home** contra pausa acidental (no Tekken World Tour, pausar custa o round).
- **Configuração pelo navegador** (WebHID, Chrome/Edge), pelo cabo USB, sem instalar nada, com backup em JSON.
- **Página própria no controle, pelo Wi-Fi** (modo configuração, segurando `S2` ao conectar): funciona no celular, sem internet e sem app, com os botões ao vivo, telemetria (leituras por segundo, temperatura, apertos e repiques por botão) e toda a configuração. Ela só configura: o firmware é atualizado sempre pela USB. O Wi-Fi só liga nesse modo; jogando, o rádio fica desligado.
- **Sem turbo nem macros, de propósito**: são proibidos pela EVO, Capcom Pro Tour, Tekken World Tour e Combo Breaker. Cada botão físico aciona no máximo um botão do jogo.
- **Debounce sem atraso**: o toque vale na hora; só as trepidações dos 3 ms seguintes são ignoradas.
- Leitura de todos os botões com **uma única leitura de registrador**; o relatório USB só sai quando algo muda.
- **Extras opcionais**, sem biblioteca externa: LED RGB da DevKit mostrando o modo, display OLED SSD1306 com modo, SOCD, perfil e botões apertados e um **menu de ajustes navegado pelos próprios botões** (numa tarefa separada, sem atrasar a leitura), e pulso de medição de latência.
- **Sem bibliotecas extras**: além do núcleo Arduino, só APIs nativas do ESP-IDF e da TinyUSB (descritores próprios, driver de classe XInput próprio, `nvs_*`, `gpio_config`, `esp_timer`, RMT, `Wire` e, só no modo configuração, `esp_wifi` e `esp_http_server`). O log sai pela classe `Serial` na porta `UART`, a 115200.

## Ligação

Os botões vão parafusados numa **placa de expansão de bornes** pronta, com a DevKit ESP32-S3 (clone YD-ESP32-S3) encaixada nela. Não é preciso soldar nem fabricar PCB.

![Esquema de ligação](docs/esquema_ligacao.svg)

- **Cada botão tem 2 terminais:** um vai ao borne do seu GPIO, o outro ao fio de **GND em cadeia**, que passa por todos os botões e termina num borne `GND`.
- O firmware liga os pull-ups internos, então não há resistor nem alimentação nos botões.
- 15 botões usam a fileira de bornes **IO** (`IO4` a `IO18`); `L3` e `R3` usam `IO1` e `IO2`, na fileira **TX/RX**.

| Botão | UP | DOWN | LEFT | RIGHT | B1 | B2 | B3 | B4 | R1 | R2 | L1 | L2 | S1 | S2 | A1 | L3 | R3 |
|-------|----|------|------|-------|----|----|----|----|----|----|----|----|----|----|----|----|----|
| Borne | IO4 | IO5 | IO6 | IO7 | IO15 | IO16 | IO17 | IO18 | IO8 | IO9 | IO10 | IO11 | IO12 | IO13 | IO14 | IO1 | IO2 |

Os detalhes estão em [docs/wiring.md](docs/wiring.md): posição de cada borne, ordem do GND, bornes que devem ficar vazios e como encaixar a DevKit. O mapa completo de pinos fica em [docs/pinout.md](docs/pinout.md).

> A ordem da fileira TX/RX foi deduzida da pinagem da DevKit. Confira os nomes impressos na sua placa antes de ligar `L3` e `R3`.

## Display OLED (opcional)

Display **0,96" SSD1306 128×64 I²C** de 4 pinos, preso por baixo do tampo atrás de uma janela. Mostra o estado e o [menu de ajustes](#menu-no-display-oled).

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
- **Direções trocadas?** A placa da JLF vai girada 90° no case. Se o ↑ sair como → (ou outra direção), escolha o giro em "Girar as direções" na página de configuração. Fica salvo no controle.
- **SOCD:** a alavanca não aperta direções opostas juntas, então o modo SOCD não muda nada nela.
- **Display OLED:** `gerar_case.py --alavanca --oled` põe a janela na frente, entre as mãos (ver abaixo).
- **Medidas da JLF não verificadas.** A Sanwa não publica desenho; furação, corpo e altura vêm dos desenhos do vendedor, e o rebaixo da arruela de poeira é estimativa. **Imprima primeiro o `gabarito_alavanca`** e confira com a sua alavanca antes de imprimir o tampo. Ver [docs/case-variantes.md](docs/case-variantes.md#--alavanca-arcade-stick-com-sanwa-jlf-e-layout-vewlix).

## Configuração

### Ao conectar o cabo (combos de boot)

| Segure | Efeito |
|--------|--------|
| `B3` | Modo **HID / DirectInput** (padrão) |
| `B2` | Modo **XInput** (Xbox 360 no PC) |
| `B1` | Modo **Nintendo Switch** |
| `S1` + `←` / `↓` / `→` | Direções no D-pad (padrão) / analógico esquerdo / analógico direito |
| `S2` + `←` | SOCD **Neutro** (padrão) |
| `S2` + `↑` | SOCD Cima prioritário |
| `S2` + `→` | SOCD Última vence |
| `S2` + `↓` | SOCD Primeira vence |
| `S2` + `A1` | SOCD Bypass (sem limpeza) |
| `S2` sozinho | **Modo configuração por Wi-Fi** (página no próprio controle; ver abaixo) |
| `S1` + `S2` + `A1` | Volta tudo ao padrão de fábrica, inclusive a senha do Wi-Fi |

### Atalhos

Com o controle ligado, segure **`S1` (Select) + `S2` (Start)** e aperte:

| Botão | Efeito |
|-------|--------|
| `←` / `↑` / `→` / `↓` | SOCD Neutro / Cima prioritário / Última vence / Primeira vence |
| `B1` / `B2` / `B3` / `B4` | Perfil 1 / 2 / 3 / 4 |
| `R1` | Próximo modo das direções (D-pad → analógico esq. → analógico dir.) |
| `A1` (Home) | Liga/desliga a trava de Select, Start e Home |

Enquanto Select+Start estão segurados, o controle não envia nada ao jogo, e cada botão usado no atalho só volta a valer depois de solto. A mudança é salva na flash quando você solta Select ou Start. O LED da DevKit fica azul (HID), verde (XInput) ou vermelho (Switch); laranja com a trava ligada, branco durante um atalho ou no menu e roxo no modo configuração por Wi-Fi.

### Menu no display OLED

Com o display (opcional), segure **`S1` + `S2` por 2 segundos**, sem outro botão, e o menu abre na tela. Dá para ajustar tudo sem computador:

| Botão | No menu |
|-------|---------|
| `↑` / `↓` | Escolhe o item (segurado, repete) |
| `←` / `→` | Muda o valor |
| `B1` | Confirma / entra |
| `B2` | Volta; no menu principal, sai |

- **Itens:** perfil, SOCD, direções (D-pad ou analógicos), giro das direções, trava, modo USB, remapear, telemetria (versão, leituras por segundo, maior intervalo, apertos e repiques, com o botão que mais repica), modo Wi-Fi e padrão de fábrica (os dois pedem confirmação).
- **Remapear:** aperte o botão físico que quer mudar (direções, `B1` e `B2` navegam, então para eles ande com `↑`/`↓`) e escolha o destino com `←`/`→`; `B1` volta ao padrão.
- **Durante o menu o jogo recebe tudo solto.** Ao sair, os botões ainda segurados só valem depois de soltos, e a configuração é salva uma vez. Trocar o modo USB reinicia o controle ao sair.
- **Com a trava ligada, o menu não abre**, para não abrir sem querer numa partida. Sem nenhum botão por 60 s, ele fecha sozinho.
- Com a alavanca, `↑ ↓ ← →` seguem o giro configurado.

### Pelo Wi-Fi do próprio controle (celular ou computador)

O controle guarda uma página própria e cria uma rede Wi-Fi só para ela. Não precisa de internet, de app nem de navegador específico: funciona no celular (Android ou iPhone) e no computador.

1. **Segure `S2` (Start) sozinho enquanto conecta o cabo USB.** O controle entra no modo configuração: o LED da DevKit fica roxo e, se houver display OLED, ele mostra o nome da rede. Neste modo **nada vai para o jogo**.
2. **Conecte o celular na rede `Leverless-XXXX`** (o final muda de placa para placa). A senha padrão é **`leverless`**.
3. **A página abre sozinha** na maioria dos celulares (como o login de Wi-Fi de hotel). Se não abrir, acesse **http://192.168.4.1**.

Na página:

- **Botões ao vivo:** o desenho do controle acende o botão apertado e marca com um anel o que sairia para o jogo, depois do remapeamento, da trava e do SOCD. Com SOCD Neutro, por exemplo, Esquerda + Direita acendem sem anel.
- **Telemetria:** tempo ligado, temperatura do chip, leituras por segundo, maior intervalo entre leituras, e aparelhos conectados. Uma tabela mostra o GPIO de cada botão, quantos apertos e quantos **repiques** ele teve. Repique é quando o contato trepida e o debounce segura; um botão com muitos repiques fica em vermelho, sinal de microswitch gasto ou terminal frouxo.
- **Configuração:** a mesma da página por cabo (modo USB, trava, perfis, SOCD, direções, remapeamento, backup em JSON).
- **Senha da rede:** troque a senha padrão por uma sua (8 a 63 caracteres, sem acento). Ela vale a partir da próxima vez que entrar no modo. Se esquecer, o padrão de fábrica (`S1` + `S2` + `A1` ao conectar) volta a senha para `leverless`.

Para sair, use o botão *Sair* da página, desconecte o cabo ou deixe 10 minutos sem a página aberta: o controle reinicia no modo normal. O Wi-Fi **só existe nesse modo**; jogando, o rádio fica desligado, então a latência não muda.

> Segurança: a rede usa WPA2 e aceita até 2 aparelhos. As ações que mudam algo (salvar, senha, padrão de fábrica) só são aceitas vindas da própria página. A página **não atualiza o firmware**, de propósito: toda gravação é pela USB ([Como gravar](#como-gravar)), então ninguém na rede consegue trocar o firmware do controle. Troque a senha padrão se for usar o modo perto de outras pessoas.

### Pelo navegador, com cabo (WebHID)

Aqui a configuração é feita **pelo cabo USB**, sem Wi-Fi. A página fica no GitHub Pages e conversa com o controle pelo WebHID, uma função do Chrome e do Edge no computador (Firefox, Safari, iPhone e Android não têm).

1. Ligue o controle pela porta **`USB`** (a nativa) no **modo HID**: segure **B3** enquanto conecta o cabo. O LED fica azul. Nos modos XInput e Switch não dá para configurar, porque esses formatos não têm canal de configuração.
2. Abra **[a página de configuração](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/)** e clique em *Conectar*. O navegador mostra o controle numa lista; escolha e permita.
3. Ajuste e salve. Dá para escolher o modo USB, a trava, o giro das direções, o perfil ativo e, em cada perfil, SOCD, direções e remapeamento. Também dá para exportar e importar um backup em JSON. Tudo fica salvo na flash do controle: depois de configurado, ele funciona em qualquer PC ou console, sem a página.

**No Linux**, o sistema só deixa o root abrir dispositivos HID, e a conexão falha sem uma regra udev. Crie a regra uma vez e reconecte o controle (no Windows e no macOS não precisa):

```bash
echo 'SUBSYSTEM=="hidraw", ATTRS{idVendor}=="303a", TAG+="uaccess"' | sudo tee /etc/udev/rules.d/70-leverless.rules
sudo udevadm control --reload-rules && sudo udevadm trigger
```

[![Página de configuração](docs/configurar/captura.png)](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/)

## Como gravar

### Pelo navegador (mais fácil)

Abra o **[gravador web](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/)** no Chrome ou no Edge do computador, ligue o cabo na porta USB-C **`COM`/`UART`** da placa (a porta **`USB`** nativa roda o controle) e clique em *Conectar e gravar*. Se a placa não entrar em modo de gravação, segure **BOOT** e aperte **RST**. O binário publicado é gerado por `firmware/tools/gerar_bin_web.sh` e precisa de uma placa com 8 MB de flash ou mais.

### Pelo PlatformIO

1. Instale o [PlatformIO](https://platformio.org/install) (extensão do VS Code ou `pip install platformio`).
2. Ligue a DevKitC-1 pela porta USB-C marcada **`UART`** (ou `COM`).
3. Na pasta `firmware/`:

   ```bash
   pio run -e esp32s3 -t upload
   ```

   Se a gravação não começar, segure o botão `BOOT`, aperte e solte `RST`, solte `BOOT` e tente de novo.
4. Passe o cabo para a porta marcada **`USB`**. O PC deve mostrar o dispositivo **"Leverless ESP32-S3"**.

### Pela Arduino IDE

Há dois sketches prontos: [firmware/arduino/leverless/](firmware/arduino/leverless/), com um arquivo por módulo (abas na IDE), e [firmware/arduino/leverless_unico/leverless_unico.ino](firmware/arduino/leverless_unico/leverless_unico.ino), com **tudo num arquivo só**. Os dois são gerados a partir das mesmas fontes do PlatformIO por `python3 firmware/arduino/gerar_sketch.py`, então não edite esses arquivos à mão.

1. Na Arduino IDE 2.x, instale o pacote de placas **esp32** da Espressif (versão 3.x ou mais nova) pelo Gerenciador de Placas. Nenhuma biblioteca extra é necessária.
2. Abra `firmware/arduino/leverless/leverless.ino` (os outros arquivos aparecem como abas) ou o `leverless_unico.ino`.
3. Em *Ferramentas*, escolha:
   - Placa: **ESP32S3 Dev Module**
   - USB Mode: **USB-OTG (TinyUSB)**. Sem isso, o controle não aparece no PC.
   - USB CDC On Boot: **Disabled**
   - Upload Mode: **UART0 / Hardware CDC**
   - Porta: a da entrada **`UART`**
4. Clique em *Carregar* e depois passe o cabo para a porta **`USB`**, como no passo 4 acima.

Para testar: no Windows, `Win+R` → `joy.cpl`; em qualquer sistema, um testador de gamepad no navegador. No Steam, o controle aparece como "gamepad genérico" e pode ser mapeado em *Configurações → Controle*.

### Testes da lógica (no PC, sem placa)

```bash
cd firmware
pio test -e native
```

A cada push, o [CI](.github/workflows/ci.yml) roda esses testes, compila o firmware, confere ERC/DRC da PCB com o `kicad-cli` e gera o case. Uma tag `vX.Y.Z` (igual a [firmware/VERSION](firmware/VERSION)) publica uma release com o `.bin` unificado, os STL do case padrão e um zip por variante do case (STL, 3MF, gabaritos e relatório). As mudanças de cada versão ficam no [CHANGELOG](CHANGELOG.md), e o [CONTRIBUTING](CONTRIBUTING.md) explica como colaborar.

### Medir a latência

Compile com `-D MEDIR_LATENCIA` para ter um pulso no `IO47` a cada relatório USB e a estatística do loop no log. O método completo, com LED e câmera ou com osciloscópio, está em [docs/latencia.md](docs/latencia.md). Nenhum número de latência foi medido ainda neste projeto.

## Limitações atuais

- **PS4/PS5 não são suportados, de propósito.** Sem um chip licenciado, o PS4 desconecta depois de uns 8 minutos. Usar um controle original na autenticação exigiria uma segunda porta USB host, e o ESP32-S3 só tem uma porta OTG. Extrair chaves de controle original está descartado.
- **XInput e Switch usam IDs de outros fabricantes** (0x045E:0x028E e 0x0F0D:0x0092), como o GP2040-CE, porque o Windows e o Switch só aceitam controles que conhecem. Para uso pessoal e de hobby; um produto comercial precisaria de avaliação jurídica.
- **Versão com alavanca e display sem montagem real**: os cases foram conferidos só no gerador. As medidas da JLF e a furação do display não foram verificadas: imprima antes o `gabarito_alavanca` e o `gabarito_oled`.
- **Validação em hardware pendente**: XInput, Switch, o LED de status, o OLED com o menu de ajustes, o giro das direções e o modo configuração por Wi-Fi foram compilados e a lógica foi testada no PC, mas ainda não foram testados numa placa real e num console.
- Sem Bluetooth: o projeto usa cabo de propósito, por causa da latência.

## Próximos passos possíveis

- Testar e medir XInput, Switch e a latência em hardware real, publicando os resultados.
- PCB opcional com *hot-swap* para switches de teclado de perfil baixo (Kailh Choc v2).
- Versão com sensores Hall (rapid trigger) usando o ADC do ESP32-S3.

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

Este projeto usa a [licença MIT](LICENSE). Ela cobre o firmware, a PCB (KiCad), o case 3D, os scripts geradores, a documentação e as imagens. Você pode usar, copiar, modificar, distribuir e vender, inclusive em projetos fechados, desde que mantenha o aviso de copyright e o texto da licença. O projeto é fornecido "no estado em que se encontra", sem garantia.

Componentes de terceiros mantêm as próprias licenças: o Three.js em [docs/visualizador/vendor/](docs/visualizador/vendor/) também é MIT ([LICENSE-three.txt](docs/visualizador/vendor/LICENSE-three.txt)), e o ESP Web Tools em [docs/gravar/vendor/](docs/gravar/vendor/) é Apache-2.0. Os nomes Sanwa, Seimitsu, Qanba, Espressif, Hit Box, Microsoft, Xbox, Nintendo, Switch e HORI citados na documentação pertencem aos respectivos donos.
