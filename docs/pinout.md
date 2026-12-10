# Mapa de pinos — ESP32-S3-DevKitC-1

Fonte única de verdade: o firmware ([firmware/include/pins.h](../firmware/include/pins.h)) e a PCB ([hardware/](../hardware/)) seguem esta tabela.

Cada botão liga **um terminal ao GPIO** e **o outro ao GND**. O firmware ativa o pull-up interno, então o botão pressionado lê `0` (ativo em nível baixo). Não precisa de resistor externo.

| Botão | Função (PC / XInput)  | Layout PS        | GPIO | Pino na DevKitC-1 |
|-------|-----------------------|------------------|------|-------------------|
| UP    | Cima (polegar)        | ↑                | 4    | J1-4              |
| DOWN  | Baixo                 | ↓                | 5    | J1-5              |
| LEFT  | Esquerda              | ←                | 6    | J1-6              |
| RIGHT | Direita               | →                | 7    | J1-7              |
| B1    | A                     | ✕                | 15   | J1-8              |
| B2    | B                     | ○                | 16   | J1-9              |
| B3    | X                     | □                | 17   | J1-10             |
| B4    | Y                     | △                | 18   | J1-11             |
| R1    | RB                    | R1               | 8    | J1-12             |
| R2    | RT                    | R2               | 9    | J1-15             |
| L1    | LB                    | L1               | 10   | J1-16             |
| L2    | LT                    | L2               | 11   | J1-17             |
| S1    | Back / Select         | Share            | 12   | J1-18             |
| S2    | Start                 | Options          | 13   | J1-19             |
| A1    | Guide / Home          | PS               | 14   | J1-20             |
| L3    | LS (clique)           | L3               | 1    | J3-4              |
| R3    | RS (clique)           | R3               | 2    | J3-5              |

Os números `J1-n` / `J3-n` contam a partir do lado da antena (pino 1 = 3V3 no J1, GND no J3) e seguem a pinagem oficial da Espressif (ESP32-S3-DevKitC-1 v1.1). **Confira com a serigrafia da sua placa antes de soldar**: há clones com ordem de pinos diferente. O clone YD-ESP32-S3 (VCC-GND Studio) usa a mesma ordem, com as fileiras a 25,4 mm em vez de 22,86 mm, e o LED RGB no GPIO48.

## Pinos que NÃO devem ser usados

| GPIO              | Motivo                                                        |
|-------------------|---------------------------------------------------------------|
| 0, 3, 45, 46      | Pinos de *strapping* (modo de boot): um botão pressionado no boot trava a placa |
| 19, 20            | USB D− / D+ nativos (é por eles que o controle fala com o PC). A PCB carrier v2 liga o USB-C dela a estes pinos (e o VBUS ao 5V) |
| 26–32             | Memória flash SPI                                             |
| 33–37             | PSRAM octal (módulos N8R8, N16R8, …)                          |
| 38 / 48           | LED RGB da placa (v1.0 usa o 48, v1.1 usa o 38)               |
| 43, 44            | UART0 (TX/RX): log serial pela porta "UART"                   |

## Extras opcionais

Todos são opcionais: sem nada ligado, o controle funciona igual. Os pinos ficam em [firmware/include/pins.h](../firmware/include/pins.h); `-1` desliga o recurso. Os marcados como "sugestão" vêm desligados (`-1`) no firmware: ponha o número do GPIO e grave de novo para usar.

| GPIO | Constante | Borne | Pino na DevKitC-1 | Uso |
|------|-----------|-------|-------------------|-----|
| 48 | `kStatusLed` | — (na DevKit) | — | LED RGB da placa: mostra o modo USB, a trava, o atalho ou menu em uso, o modo Wi-Fi, a espera da confirmação física, o modo seguro e as [piscadas de estado](uso.md#estado-sem-display-piscadas), sem usar o par vermelho/verde. Cores em [uso.md](uso.md#led-de-status). Na DevKitC-1 v1.1 oficial o LED fica no 38: mude `kStatusLed`. |
| 41 | `kOledSda` | IO41 | J3-7 | **SDA** do display OLED SSD1306 128×64 I²C (endereço 0x3C) |
| 42 | `kOledScl` | IO42 | J3-6 | **SCL** do display OLED |
| 47 | `kLatencyPin` | IO47 | J3-17 | Medição de latência: o nível inverte a cada relatório entregue à USB, sempre (sem flag de compilação). `-1` desliga. Ver [latencia.md](latencia.md) |
| 21 | `kLockSwitch` | IO21 | J3-18 | **Chave de trava (LOCK)**, já ativa no firmware (`kLockSwitch = 21`). Chave liga-desliga entre o `IO21` e o `GND` (pull-up interno; fechada = travado; debounce de 20 ms). Sem chave, o pino fica em 1 e nada muda. Ver [uso.md](uso.md#trava-modo-torneio) |
| 39 (sugestão) | `kBuzzer` | IO39 | J3-9 | **Buzzer piezo** passivo (por PWM, LEDC), entre o pino e o `GND`. Toca as [piscadas de estado](uso.md#estado-sem-display-piscadas) em bipes; mudo com a trava. `-1` no firmware |
| 40 (sugestão) | `kOverlayUartTx` | IO40 | J3-8 | **Saída serial para overlay** (só TX, 921600 baud, 3,3 V). Ligue no RX de um cabo USB-serial de 3,3 V, com o `GND` em comum. UART1, 8N1. A cada mudança da saída (depois do SOCD) sai um quadro de 6 bytes: `0xA5`, máscara dos botões (uint32, little-endian, bits de `buttons.h`) e o XOR dos 4 bytes da máscara (o `0xA5` não entra no XOR). A [página do overlay](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/overlay/) lê esse quadro pelo Web Serial e descarta quadro com erro. Sem mudança, o mesmo quadro sai de novo a cada 100 ms: um quadro perdido ou cortado corrige o overlay em até 0,1 s. `-1` no firmware |
| 40 (sugestão, alternativa) | `kHostReadPin` | IO40 | J3-8 | **Segundo pino de medição:** inverte o nível quando o host busca o relatório (fim da transferência, marcado na interrupção da USB). Tem de ser um GPIO **≥ 32** (o firmware escreve direto no registrador `GPIO_OUT1`). Usa o mesmo GPIO sugerido para a UART do overlay: **escolha um dos dois**, ou ponha a UART no 39 se não usar o buzzer (o 39 serve para a UART, que aceita qualquer GPIO livre). `-1` no firmware. Ver [latencia.md](latencia.md#2-osciloscópio-ou-analisador-lógico) |

Nenhum destes extras foi testado numa placa real. O GPIO de cada sugestão é escolha sua; o `pins.h` é a referência.

**Na carrier v2.2** ([hardware/README.md](../hardware/README.md)): a chave LOCK vai no conector `J7`, ao lado do SRV05-4 que o protege (U5); o display, no `EXP` (`J2`), na ordem do módulo: 1 GND, 2 3V3, 3 SCL, 4 SDA. A barra de pads de acesso `J9` (DNP, 2,54 mm) traz 1 GND, 2 IO47, 3 IO40, 4 IO39, 5 EN e 6 IO0, para o analisador lógico e para reset e modo de gravação (EN e IO0) com o case aberto. O gerador da carrier lê o GPIO da trava e do I²C desta tabela e confere com o `pins.h`.

Livres depois disso: nenhum dos GPIOs seguros. Os outros pinos da DevKit são de *strapping*, USB, flash, PSRAM, LED ou UART0 (tabela acima).

## Conferência automática

O script `firmware/tools/conferir_pinos.py` (roda no CI) compara o `pins.h` com esta página e com a netlist da carrier. Ele recusa:
- botão em pino de *strapping* ou de USB (0, 3, 45, 46, 19, 20), de flash/PSRAM (26–37), da UART0 (43, 44) ou acima de 31;
- botão no pino de medição (`kLatencyPin`);
- dois recursos no mesmo GPIO;
- pino que não existe no módulo ESP32-S3-MINI-1, ou o IO26 dele (para uma futura placa única).

Ele também confere as duas cópias do `pins.h` usadas pela Arduino IDE, a coluna "Pino na DevKitC-1" desta página contra o esquemático da carrier e os bornes `IOn` do [wiring.md](wiring.md).

Se você mudar um pino, mude esta página junto.
