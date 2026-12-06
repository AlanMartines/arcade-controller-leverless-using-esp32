# Ligação dos botões

## Princípio

```
            ESP32-S3-DevKitC-1
          ┌────────────────────┐
 botão ───┤ GPIO (pull-up int.)│   pressionado  -> GPIO = 0 V  -> "1" no firmware
   │      │                    │   solto        -> GPIO = 3,3 V
   └──────┤ GND                │
          └────────────────────┘
```

- Cada botão tem **2 terminais**: um vai ao GPIO da tabela em [pinout.md](pinout.md), o outro ao **GND**.
- O GND pode ser **um fio só em cadeia** (daisy chain) passando por todos os botões e voltando a um pino GND da placa. É assim que os kits de fiação de arcade vêm.
- Não use resistores nem a alimentação de 3V3/5V nos botões: o firmware liga os pull-ups internos.
- Botões arcade (Sanwa/Seimitsu/Crown) têm 2 terminais de 2,8 mm (*quick disconnect*) ou 4,8 mm: use os terminais certos no kit de cabos.
- Switches de teclado (MX/Choc): os 2 pinos do switch são o "botão"; o lado não importa.

## Layout físico sugerido (padrão Hitbox, visto de cima)

```
   [S1] [S2] [A1] [L3] [R3]                         <- botões auxiliares (topo)

                                     [B3] [B4] [R1] [L1]
  [LEFT] [DOWN] [RIGHT]           [B1] [B2] [R2] [L2]

                  [UP]                                <- polegar esquerdo
```

`UP` fica embaixo para o polegar. As colunas da mão direita seguem o arco natural dos dedos (cada coluna um pouco mais alta ou mais baixa); use um template de leverless (há vários de licença aberta) para a furação exata.

## Com a PCB carrier (pasta `hardware/`)

A DevKitC-1 encaixa nos dois barramentos fêmea da PCB. Cada botão tem um conector JST-XH de 2 pinos com o nome na serigrafia:

- pino 1 = sinal (vai ao GPIO);
- pino 2 = GND.

O conector `EXP` (3V3, GND, GPIO41/SDA, GPIO42/SCL) fica reservado para um display OLED I²C no futuro.

## Sem PCB (protótipo)

Dá para soldar fios direto nos pinos da DevKitC-1 ou usar uma protoboard com jumpers Dupont fêmea. Funciona, mas os jumpers soltam com a vibração: para uso definitivo, solde ou use a PCB.

## Portas USB da DevKitC-1

A placa tem **duas** portas USB-C:

| Porta              | Para quê                                         |
|--------------------|--------------------------------------------------|
| `UART` (ou `COM`)  | Gravar o firmware e ver o log serial             |
| `USB`              | **Cabo do controle**: é por ela que o PC/console vê o gamepad |

Depois de gravado, só a porta `USB` precisa ficar ligada.
