# Leverless Arcade Controller — ESP32-S3

[![Licença: MIT](https://img.shields.io/github/license/AlanMartines/arcade-controller-leverless-using-esp32?label=licen%C3%A7a)](LICENSE)
[![GitHub Pages](https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/actions/workflows/pages/pages-build-deployment/badge.svg)](https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/actions/workflows/pages/pages-build-deployment)
[![Último commit](https://img.shields.io/github/last-commit/AlanMartines/arcade-controller-leverless-using-esp32?label=%C3%BAltimo%20commit)](https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/commits/main)
[![Modelo 3D](https://img.shields.io/badge/modelo%203D-abrir%20no%20navegador-6f42c1?logo=threedotjs&logoColor=white)](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/)

[![ESP32-S3](https://img.shields.io/badge/ESP32--S3-USB%20HID-E7352C?logo=espressif&logoColor=white)](docs/pinout.md)
[![PlatformIO](https://img.shields.io/badge/PlatformIO-firmware-F5822A?logo=platformio&logoColor=white)](firmware/)
[![Arduino IDE](https://img.shields.io/badge/Arduino%20IDE-.ino-00878F?logo=arduino&logoColor=white)](firmware/arduino/)
[![KiCad 9](https://img.shields.io/badge/KiCad-9-314CB0?logo=kicad&logoColor=white)](hardware/)
[![CadQuery](https://img.shields.io/badge/CadQuery-case%203D-1f6feb?logo=python&logoColor=white)](case/)
[![Three.js](https://img.shields.io/badge/Three.js-r187-000000?logo=threedotjs&logoColor=white)](docs/visualizador/)

**[🎮 Ver o modelo 3D interativo](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/)** · [Modelo aberto, com a eletrônica](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/?aberto=1)

Controle estilo *leverless* (Hitbox) para jogos de luta: só botões, sem alavanca. Usa uma **ESP32-S3**, que tem USB nativo: o PC enxerga o controle como um gamepad USB comum, com polling de 1000 Hz.

## Modelo 3D

[![Modelo 3D interativo do controle](docs/visualizador/capturas/visualizador_1280.png)](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/)

**[Abrir o modelo 3D interativo](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/)**: gire, dê zoom, esconda o tampo ou use "Abrir" para ver a eletrônica por dentro. Funciona no celular. Para abrir já com o tampo levantado: [`?aberto=1`](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/?aberto=1).

Arquivos do modelo:

| Arquivo | Para quê |
|---------|----------|
| [montagem_web.glb](case/saida/montagem_web.glb) | Montagem colorida (case, botões, placa de expansão, DevKit), para visualizadores 3D |
| [leverless.glb.gz](docs/visualizador/leverless.glb.gz) | A mesma montagem comprimida, usada pela página |
| [tampo.stl](case/saida/tampo.stl), [base.stl](case/saida/base.stl), [teste_encaixe.stl](case/saida/teste_encaixe.stl) | Peças para imprimir. Clique no arquivo para girá-lo no visualizador 3D do próprio GitHub |
| [montagem_visualizacao.stl](case/saida/montagem_visualizacao.stl) | Montagem inteira em um STL só, para ver no GitHub |
| [case/saida/](case/saida/) | Todos os formatos: STL, 3MF, STEP e GLB |

Tudo é gerado por código: `cd case && ../.venv-cad/bin/python gerar_case.py` reconstrói as peças, as prévias, o GLB e a cópia `.glb.gz` do visualizador. Com `--so-web`, regera só o GLB e a cópia comprimida. O visualizador ([docs/visualizador/](docs/visualizador/)) usa o Three.js copiado na própria pasta, um leitor de GLB próprio e uma câmera orbital própria, sem CDN.

## O que tem aqui

| Pasta | Conteúdo |
|-------|----------|
| [firmware/](firmware/) | Firmware PlatformIO (Arduino), com testes da lógica no PC; sketches para a Arduino IDE em [firmware/arduino/](firmware/arduino/) (com abas ou num `.ino` único) |
| [hardware/](hardware/) | PCB *carrier* no KiCad 9 e pacote de fabricação. **Opcional**: o padrão agora é a placa de expansão de bornes pronta (ver [docs/wiring.md](docs/wiring.md)) |
| [case/](case/) | Case impresso em 3D (tampo, base e peça de teste), gerado em CadQuery |
| [docs/visualizador/](docs/visualizador/) | Visualizador 3D web (publicado pelo GitHub Pages a partir de `docs/`) |
| [docs/pinout.md](docs/pinout.md) | Mapa de pinos, **a fonte única** para firmware e PCB |
| [docs/wiring.md](docs/wiring.md) | Como ligar os botões: esquema, tabela botão → borne, GND em cadeia |
| [docs/bom.md](docs/bom.md) | Lista de peças, opções de botão e de case |
| [docs/pesquisa-case.md](docs/pesquisa-case.md) | Pesquisa de medidas: botões japoneses (Sanwa, Seimitsu, Qanba), placa de expansão, DevKit, lojas no Brasil |

## Recursos do firmware

- **17 botões**: 4 direções, 8 de ação (B1–B4, L1, R1, L2, R2), Select, Start, Home, L3, R3.
- **Limpeza SOCD** (direções opostas juntas):
  - *Cima prioritário* (padrão): Esq+Dir = neutro, Cima+Baixo = cima. É o comportamento Hitbox aceito em torneios.
  - *Neutro*: os dois eixos vão a neutro.
  - *Última vence*: a direção apertada por último vale (proibido em vários torneios).
- **Direções como** D-pad (padrão), analógico esquerdo ou analógico direito.
- **Debounce sem atraso**: o toque vale na hora; só as trepidações dos 3 ms seguintes são ignoradas.
- Leitura de todos os botões com **uma única leitura de registrador**, e o relatório USB só é enviado quando algo muda.
- **Sem bibliotecas extras**: além do núcleo Arduino, só APIs nativas do ESP-IDF e da TinyUSB (descritor HID próprio, `nvs_*`, `gpio_config`, `esp_timer`). O log sai pela classe `Serial` na porta `UART`, a 115200.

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

## Configuração (segure ao conectar o cabo)

| Segure | Efeito |
|--------|--------|
| `S1` + `←` | Direções no D-pad (padrão) |
| `S1` + `↓` | Direções no analógico esquerdo |
| `S1` + `→` | Direções no analógico direito |
| `S2` + `↑` | SOCD Cima prioritário (padrão) |
| `S2` + `←` | SOCD Neutro |
| `S2` + `→` | SOCD Última vence |

A escolha fica salva na flash.

## Como gravar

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

## Limitações atuais

- **Só PC (DirectInput/HID genérico).** PS4/PS5 exigem um chip de autenticação, e o Switch usa outro protocolo. O XInput (modo "controle de Xbox", reconhecido sem configuração em mais jogos no Windows) ainda não foi implementado.
- Sem Bluetooth: o projeto usa cabo de propósito, por causa da latência.

## Próximos passos possíveis

- Modo XInput.
- Display OLED I²C nos bornes `IO41`/`IO42` mostrando o modo SOCD.
- Página de configuração por Wi-Fi para remapear botões sem regravar.
- PCB completa com *hot-swap* para switches de teclado (dispensa a fiação).

## Referências

- [Leverless Arcade Controller Using a Raspberry Pi Pico (Instructables)](https://www.instructables.com/Leverless-Arcade-Controller-Using-a-Raspberry-Pi-P/)
- [tommybee456/Esp32Fightpad](https://github.com/tommybee456/Esp32Fightpad): ESP32 clássico via Bluetooth
- [kj831ca/ESP32-S2_Hitbox](https://github.com/kj831ca/ESP32-S2_Hitbox): ESP32-S2 com USB nativo
- [Hall effect custom leverless (r/fightsticks)](https://www.reddit.com/r/fightsticks/comments/1m9za5s/hall_effect_custom_leverless/)
- [Modular arcade controller (frankylau5)](https://frankylau5.wordpress.com/2025/06/18/modular-arcade-controller/)
- [ESP32 button display controller (schematik.io)](http://schematik.io/projects/esp32-button-display-controller-9eys)

## Licença

Este projeto usa a [licença MIT](LICENSE). Ela cobre o firmware, a PCB (KiCad), o case 3D, os scripts geradores, a documentação e as imagens. Você pode usar, copiar, modificar, distribuir e vender, inclusive em projetos fechados, desde que mantenha o aviso de copyright e o texto da licença. O projeto é fornecido "no estado em que se encontra", sem garantia.

Componentes de terceiros mantêm as próprias licenças: o Three.js em [docs/visualizador/vendor/](docs/visualizador/vendor/) também é MIT ([LICENSE-three.txt](docs/visualizador/vendor/LICENSE-three.txt)). Os nomes Sanwa, Seimitsu, Qanba, Espressif e Hit Box citados na documentação pertencem aos respectivos donos.
