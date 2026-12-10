# Bancada HIL (hardware no circuito)

Estrutura para testar o firmware gravado num controle de verdade, sem mãos
(R2-P2.22). **Nada disto foi montado nem rodado pelo projeto ainda**: os
testes existem, mas só valem depois que alguém montar a bancada e rodar.
Modelo: o HIL da TinyUSB (Pi + hub com controle de energia por porta + pytest).

## Peças

| Peça | Para quê |
|------|----------|
| Raspberry Pi 4 ou 5 (Linux, runner self-hosted do GitHub) | roda o pytest, lê o evdev, grava pelo esptool |
| Hub USB compatível com `uhubctl` (lista em github.com/mvp/uhubctl) | liga e desliga a porta do controle (reconexão, combos de boot). As portas do próprio Pi 4 desligam todas juntas: use um hub externo |
| RP2040 (Raspberry Pi Pico) com MicroPython | "apertador": fecha cada borne de botão para o GND (dreno aberto ou optoacoplador), comandado pela serial |
| Cabo USB-serial na UART0 da DevKit (opcional) | log do firmware e gravação pelo esptool |

Ligação do apertador: o GPIO `n` do Pico vai ao borne do botão de bit `n` de
`firmware/lib/core/src/buttons.h` (UP = bit 0 ... A1 = bit 16), com o GND do
Pico no GND do controle. O Pico nunca põe 3,3 V no borne: o pino só fica como
entrada (solto) ou saída em 0 V (apertado). Com optoacoplador (PC817 ou
similar), o coletor vai ao borne e o emissor ao GND do controle.

## Rodar

```
# no Pi, com o apertador em /dev/ttyACM0 e o controle na porta 2 do hub 1-1:
export HIL_APERTADOR=/dev/ttyACM0 HIL_HUB=1-1 HIL_HUB_PORTA=2
sudo -E python3 -m pytest -v firmware/tools/hil
```

Sem `HIL_APERTADOR`, todos os testes são pulados. Variáveis:

| Variável | Padrão | Uso |
|----------|--------|-----|
| `HIL_APERTADOR` | — | porta serial do Pico (obrigatória) |
| `HIL_HUB`, `HIL_HUB_PORTA` | — | localização no `uhubctl`; sem elas, os testes de reconexão e de combo de boot são pulados |
| `HIL_LATENCIA_N` | 1000 | amostras do teste de latência |
| `HIL_LATENCIA_BASE` | `firmware/tools/hil/latencia_base.json` | p99 de referência; o teste reprova se piorar mais de 20 % |

## O que os testes cobrem

- `test_enumeracao.py`: VID/PID e driver em cada modo USB, escolhido pelo
  combo de boot (`B3` HID, `B2` XInput, `B1` Switch, `R2` teclado, segurados
  1,5 s), e reconexão com botão segurado.
- `test_botoes.py`: cada botão gera um evento (evdev) no modo HID, sem fantasma;
  SOCD em Neutro com esquerda + direita.
- `test_latencia.py`: n ≥ 1000 apertos, do comando ao evento no evdev (inclui a
  serial do Pico: serve para comparar versões, não como número absoluto).

## Workflow

`.github/workflows/hil.yml` só roda à mão (`workflow_dispatch`), num runner
self-hosted com o rótulo `leverless-hil`, e nunca em PR (um PR de fork não
pode rodar código na bancada). Registrar o runner é ação do dono.
