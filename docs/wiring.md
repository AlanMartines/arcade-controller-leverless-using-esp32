# Ligação dos botões

## Princípio

```
            DevKit ESP32-S3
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

## Com alavanca (arcade stick)

Na versão com alavanca (`gerar_case.py --alavanca`), as 4 direções vêm da **Sanwa JLF**, e os botões LEFT, DOWN, RIGHT e UP não existem. O resto da ligação é igual.

```
   [S1] [S2] [A1] [L3] [R3]              <- auxiliares (24 mm)

                [B4] [R1] [L1]
          [B3]
  (alavanca)    [B2] [R2] [L2]
          [B1]                           <- Vewlix: a 1ª coluna fica mais baixa
```

O chicote de 5 fios da JLF tem um conector numa ponta e fios soltos na outra. No desenho do vendedor da JLF-TP-8YT (Mercado Livre), a ordem no conector é esta:

| Ordem no conector | Cor | Função | Borne |
|---|---|---|---|
| 1 | Vermelho | Cima | `IO4` (UP) |
| 2 | Laranja | Baixo | `IO5` (DOWN) |
| 3 | Amarelo | Direita | `IO7` (RIGHT) |
| 4 | Verde | Esquerda | `IO6` (LEFT) |
| 5 | Preto | GND | `GND` (qualquer um; no modelo 3D, o 1º da fileira TX/RX) |

Atenção à ordem: direita vem antes da esquerda no conector, mas os bornes são `IO6` para a esquerda e `IO7` para a direita.

- **Confira com um multímetro** em modo continuidade: as cores mudam entre fabricantes de chicote (a Paradise Arcade, por exemplo, usa verde para cima e vermelho para a direita). Com o GND numa ponta, cada fio deve fechar só quando a alavanca vai para a direção dele.
- A placa da JLF vai **girada 90°** no case. Se as direções saírem trocadas, use "Girar as direções" na página de configuração (passos de 90°) em vez de refazer a ligação.
- Os botões auxiliares e de ação seguem a tabela abaixo, sem mudança.

## Display OLED (opcional)

Display 0,96" SSD1306 128×64 I²C, de 4 pinos. Pela frente, com os pinos em cima, a ordem do módulo das fotos é `GND`, `VCC`, `SCL`, `SDA` (na serigrafia, `VSS VDD SCK SDA`). **Alguns módulos trocam `GND` e `VCC`:** confira a serigrafia do seu antes de ligar.

| Pino do display | Borne | Fileira |
|---|---|---|
| `GND` (`VSS`) | `GND` | TX/RX (qualquer `GND` serve) |
| `VCC` (`VDD`) | `3.3V` | IO |
| `SCL` (`SCK`) | `IO42` | TX/RX |
| `SDA` | `IO41` | TX/RX |

- Alimente com **3,3 V**. O módulo também aceita 5 V, mas aí o I²C sobe para 5 V nos pinos do ESP32-S3, que não toleram isso.
- O endereço I²C é `0x3C`, o padrão desses módulos. O firmware procura o display no boot; sem ele, nada muda.
- No case com `--oled`, o módulo fica preso por baixo do tampo com 4 parafusos M2 × 5. Os pinos ficam do lado de trás (para o texto ficar de pé) e os fios descem até os bornes.

## Com a placa de expansão de bornes (padrão)

![Esquema de ligação com a placa de expansão](esquema_ligacao.svg)

O desenho está em escala, com as posições reais dos botões e da placa dentro do case. É gerado por [case/gerar_case.py](../case/gerar_case.py) a partir de [pinout.md](pinout.md) (`../.venv-cad/bin/python gerar_case.py --so-esquema`, dentro de `case/`).

### Montagem da DevKit

- A DevKit (clone YD-ESP32-S3, fileiras a 25,4 mm) encaixa no par **interno** de barramentos fêmea. O par externo repete os mesmos sinais ("GPIO 1 into 2") e fica livre.
- As portas USB-C ficam viradas para o lado dos bornes `GND` / `5V`, que é o lado da abertura USB do case.
- Visto de cima, com as portas à esquerda, a fileira de bornes **IO** (`GND`, `5V`, `IO14` … `IO4`, `RST`, `3.3V`) fica atrás, virada para os botões. A fileira **TX/RX** fica na frente.

### Tabela de ligação

Posição = número do borne contando a partir do lado das portas USB-C.

| Botão | GPIO | Borne | Fileira | Posição |
|-------|------|-------|---------|---------|
| UP    | 4  | `IO4`  | IO    | 19 |
| DOWN  | 5  | `IO5`  | IO    | 18 |
| LEFT  | 6  | `IO6`  | IO    | 17 |
| RIGHT | 7  | `IO7`  | IO    | 16 |
| B1    | 15 | `IO15` | IO    | 15 |
| B2    | 16 | `IO16` | IO    | 14 |
| B3    | 17 | `IO17` | IO    | 13 |
| B4    | 18 | `IO18` | IO    | 12 |
| R1    | 8  | `IO8`  | IO    | 11 |
| R2    | 9  | `IO9`  | IO    | 8  |
| L1    | 10 | `IO10` | IO    | 7  |
| L2    | 11 | `IO11` | IO    | 6  |
| S1    | 12 | `IO12` | IO    | 5  |
| S2    | 13 | `IO13` | IO    | 4  |
| A1    | 14 | `IO14` | IO    | 3  |
| L3    | 1  | `IO1`  | TX/RX | 19 |
| R3    | 2  | `IO2`  | TX/RX | 18 |
| GND (cadeia) | — | `GND` | IO | 1 |

Os bornes `IO3` e `IO46`, que ficam no meio da fileira IO, **ficam vazios**: são pinos de *strapping*, e um botão ligado neles pode travar o boot. Os nomes da fileira TX/RX foram deduzidos da pinagem da DevKit, porque não aparecem na foto do anúncio. **Confira os nomes impressos na sua placa** antes de ligar `L3` e `R3`.

### Passo a passo

1. **Fio de GND em cadeia:** um fio só, que sai do borne `GND` da fileira IO (posição 1) e passa pelo segundo terminal de todos os botões. Ordem sugerida no desenho, em zigue-zague: `LEFT → DOWN → RIGHT → UP → B1 → B3 → B2 → B4 → R2 → R1 → L2 → L1 → R3 → L3 → A1 → S2 → S1`. Kits de fiação arcade já vêm com essa cadeia pronta. Se quiser dividir em dois fios, use também um `GND` da fileira TX/RX.
2. **Sinal:** um fio do primeiro terminal de cada botão até o borne da tabela. Os terminais do botão são intercambiáveis: tanto faz qual é o sinal e qual é o GND.
3. **Fio:** AWG 22–24, desencapado 5 mm, de preferência com ponteira (ilhós) ou ponta estanhada. Aperte o parafuso sem forçar: o borne de 3,5 mm é pequeno.
4. **Não ligue nada** em `5V`, `3.3V`, `RST`, `IO0`, `IO3`, `IO45`, `IO46`, `IO19`, `IO20`, `RX` e `TX`.
5. Deixe ~15 mm de folga na frente de cada fileira de bornes para os fios dobrarem. O case já reserva esse espaço.

## Com a PCB carrier (opcional, pasta `hardware/`)

A DevKitC-1 encaixa nos dois barramentos fêmea da PCB. Cada botão tem um conector JST-XH de 2 pinos com o nome na serigrafia:

- pino 1 = sinal (vai ao GPIO);
- pino 2 = GND.

O conector `EXP` (3V3, GND, GPIO41/SDA, GPIO42/SCL) é o do display OLED I²C (ver [Display OLED](#display-oled-opcional)).

## Sem PCB (protótipo)

Dá para soldar fios direto nos pinos da DevKit ou usar uma protoboard com jumpers Dupont fêmea. Funciona, mas os jumpers soltam com a vibração: para uso definitivo, solde ou use a PCB.

## Portas USB da DevKit

A placa tem **duas** portas USB-C:

| Porta              | Para quê                                         |
|--------------------|--------------------------------------------------|
| `UART` (ou `COM`)  | Gravar o firmware e ver o log serial             |
| `USB`              | **Cabo do controle**: é por ela que o PC/console vê o gamepad |

Depois de gravado, só a porta `USB` precisa ficar ligada.
