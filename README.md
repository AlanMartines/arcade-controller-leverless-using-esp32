# Leverless Arcade Controller — ESP32-S3

Controle estilo *leverless* (Hitbox) para jogos de luta: só botões, sem alavanca. Usa uma **ESP32-S3**, que tem USB nativo: o PC enxerga o controle como um gamepad USB comum, com polling de 1000 Hz.

## O que tem aqui

| Pasta | Conteúdo |
|-------|----------|
| [firmware/](firmware/) | Firmware PlatformIO (Arduino), com testes da lógica no PC |
| [hardware/](hardware/) | PCB *carrier* no KiCad 9 (a DevKitC-1 encaixa nela) e pacote de fabricação |
| [case/](case/) | Case impresso em 3D (tampo, base e peça de teste), gerado em CadQuery |
| [docs/pinout.md](docs/pinout.md) | Mapa de pinos, **a fonte única** para firmware e PCB |
| [docs/wiring.md](docs/wiring.md) | Como ligar os botões e o layout físico |
| [docs/bom.md](docs/bom.md) | Lista de peças, opções de botão e de case |
| [docs/pesquisa-case.md](docs/pesquisa-case.md) | Pesquisa de medidas para o case impresso em 3D (botão americano, layout, materiais) |

## Recursos do firmware

- **17 botões**: 4 direções, 8 de ação (B1–B4, L1, R1, L2, R2), Select, Start, Home, L3, R3.
- **Limpeza SOCD** (direções opostas juntas):
  - *Cima prioritário* (padrão): Esq+Dir = neutro, Cima+Baixo = cima. É o comportamento Hitbox aceito em torneios.
  - *Neutro*: os dois eixos vão a neutro.
  - *Última vence*: a direção apertada por último vale (proibido em vários torneios).
- **Direções como** D-pad (padrão), analógico esquerdo ou analógico direito.
- **Debounce sem atraso**: o toque vale na hora; só as trepidações dos 3 ms seguintes são ignoradas.
- Leitura de todos os botões com **uma única leitura de registrador**, e o relatório USB só é enviado quando algo muda.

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
- Display OLED no conector `EXP` (GPIO41/42) mostrando o modo SOCD.
- Página de configuração por Wi-Fi para remapear botões sem regravar.
- PCB completa com *hot-swap* para switches de teclado (dispensa a fiação).

## Referências

- [Leverless Arcade Controller Using a Raspberry Pi Pico (Instructables)](https://www.instructables.com/Leverless-Arcade-Controller-Using-a-Raspberry-Pi-P/)
- [tommybee456/Esp32Fightpad](https://github.com/tommybee456/Esp32Fightpad): ESP32 clássico via Bluetooth
- [kj831ca/ESP32-S2_Hitbox](https://github.com/kj831ca/ESP32-S2_Hitbox): ESP32-S2 com USB nativo
- [Hall effect custom leverless (r/fightsticks)](https://www.reddit.com/r/fightsticks/comments/1m9za5s/hall_effect_custom_leverless/)
- [Modular arcade controller (frankylau5)](https://frankylau5.wordpress.com/2025/06/18/modular-arcade-controller/)
- [ESP32 button display controller (schematik.io)](http://schematik.io/projects/esp32-button-display-controller-9eys)
