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
| 19, 20            | USB D− / D+ nativos (é por eles que o controle fala com o PC) |
| 26–32             | Memória flash SPI                                             |
| 33–37             | PSRAM octal (módulos N8R8, N16R8, …)                          |
| 38 / 48           | LED RGB da placa (v1.0 usa o 48, v1.1 usa o 38)               |
| 43, 44            | UART0 (TX/RX): log serial pela porta "UART"                   |

## Extras opcionais (firmware 2.0)

Todos são opcionais: sem nada ligado, o controle funciona igual. Os pinos ficam em [firmware/include/pins.h](../firmware/include/pins.h); `-1` desliga o recurso.

| GPIO | Borne | Uso |
|------|-------|-----|
| 48 | — (na DevKit) | LED RGB da placa: azul = HID, verde = XInput, vermelho = Switch, laranja = trava ligada, branco = atalho em uso. Na DevKitC-1 v1.1 oficial o LED fica no 38: mude `kStatusLed`. |
| 21 | IO21 | Dados de uma fita **WS2812** com 17 LEDs, um embaixo de cada botão, na ordem da tabela acima (UP, DOWN, LEFT, RIGHT, B1…). Alimente a fita pelo 5V e ligue o GND junto. |
| 41 | IO41 | **SDA** do display OLED SSD1306 128×64 I²C (endereço 0x3C) |
| 42 | IO42 | **SCL** do display OLED |
| 47 | IO47 | Pulso de medição de latência (só com `-D MEDIR_LATENCIA`), ver [latencia.md](latencia.md) |

Livres: GPIO 39 e 40.
