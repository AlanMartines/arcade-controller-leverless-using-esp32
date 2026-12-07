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

## Com a placa de expansão de bornes (padrão)

A DevKit (clone YD-ESP32-S3, fileiras a 25,4 mm) encaixa no par **interno** de barramentos fêmea da placa de expansão. O par externo repete os mesmos sinais ("GPIO 1 into 2") e fica livre. Cada GPIO tem um borne de parafuso com o nome impresso (`IO4`, `IO5`…).

- **Sinal:** o fio de cada botão vai ao borne do GPIO da tabela em [pinout.md](pinout.md). Os botões usam `IO1`, `IO2` e `IO4`…`IO18`; os bornes de `IO1` e `IO2` ficam na fileira do lado do `TX/RX`.
- **GND:** um fio só, em cadeia, passando pelo segundo terminal de todos os botões e chegando a um borne `GND`. Se preferir dividir, use dois fios até dois bornes `GND`.
- Fio AWG 22–24 desencapado 5 mm, de preferência com ponteira (ilhós) ou ponta estanhada. Aperte sem forçar: o borne de 3,5 mm é pequeno.
- Não ligue nada em `5V`, `3.3V` ou `RST`.
- Encaixe a DevKit com as portas USB-C viradas para o lado dos bornes `GND/5V`.

## Com a PCB carrier (opcional, pasta `hardware/`)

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
