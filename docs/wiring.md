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
- A placa da JLF vai **girada 90°** no case. Se as direções saírem trocadas, escolha a orientação (giro de 90° em 90°, com ou sem espelho) no configurador ou no menu do OLED, em vez de refazer a ligação. O espelho também corrige um chicote com duas cores trocadas.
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

1. **Fio de GND em cadeia:** um fio só, que sai do borne `GND` da fileira IO (posição 1) e passa pelo segundo terminal de todos os botões. Ordem sugerida no desenho, em zigue-zague: `LEFT → DOWN → RIGHT → UP → B1 → B3 → B2 → B4 → R2 → R1 → L2 → L1 → R3 → L3 → A1 → S2 → S1`. Kits de fiação arcade já vêm com essa cadeia pronta. **Melhor ainda:** divida em 2 ou 3 ramos, cada um no seu borne `GND` (ver [Contra ruído](#contra-ruído-botões-fantasma)).
2. **Sinal:** um fio do primeiro terminal de cada botão até o borne da tabela. Os terminais do botão são intercambiáveis: tanto faz qual é o sinal e qual é o GND.
3. **Fio:** AWG 22–24 com **ponteira isolada** (ilhós) crimpada na ponta que vai ao borne. Use a ponteira do tamanho do fio (0,34 mm² para AWG 22, 0,25 mm² para AWG 24; tubo de 6 a 8 mm) e o alicate de ponteira. Aperte o parafuso sem forçar: o borne de 3,5 mm é pequeno. Reaperte todos depois das primeiras horas de uso.
   - **Não estanhe a ponta do fio.** Sob a pressão do parafuso, a solda escoa aos poucos (fluência a frio), a conexão afrouxa e o botão começa a falhar de vez em quando.
   - Sem ponteira, o fio desencapado (5 mm, pernas torcidas) é melhor que a ponta estanhada.
4. **Não ligue nada** em `5V`, `3.3V`, `RST`, `IO0`, `IO3`, `IO45`, `IO46`, `IO19`, `IO20`, `RX` e `TX`.
5. Deixe ~15 mm de folga na frente de cada fileira de bornes para os fios dobrarem. O case já reserva esse espaço.

### Contra ruído (botões "fantasma")

Cada entrada usa só o pull-up interno do ESP32-S3, que é fraco (dezenas de kΩ). Um fio longo funciona como antena: perto de uma fonte chaveada ou de um cabo de força, ele pode captar ruído e gerar um aperto que ninguém fez. Três cuidados baratos:

1. **GND em 2 ou 3 ramos, não numa cadeia só.** Por exemplo: um ramo para as direções, um para os 8 botões de ação e um para os auxiliares (`S1`, `S2`, `A1`, `L3`, `R3`). Cada ramo vai a um borne `GND` diferente (há `GND` na fileira IO e na fileira TX/RX). Assim o caminho de volta de cada botão fica mais curto.
2. **Trance os lances longos.** Quando o fio de sinal de um botão passa de uns 15 cm, trance-o com o fio de GND do mesmo ramo (umas 2 voltas a cada 5 cm). Isso diminui a área que capta ruído.
3. **Fios longe da porta USB e do cabo**, e sem sobra enrolada dentro do case.

O firmware também ajuda: o tempo de debounce é configurável, e há uma confirmação opcional que lê o pino de novo ~30 µs depois antes de aceitar a mudança (desligada por padrão; ligue se aparecerem fantasmas). Ela não substitui uma fiação bem feita.

**Teste de fantasma.** Com o controle montado e a telemetria aberta (página do Wi-Fi, configurador ou menu do OLED):
1. Zere os contadores, ou anote os valores.
2. Sem apertar nada, passe a mão e esfregue os feixes de fio por 30 s.
3. Deixe um carregador de celular ou outra fonte chaveada ligada encostada no case por 1 minuto.
4. Nenhum contador de apertos pode subir. Se subir, refaça o ramo do botão que contou (GND, trança, terminal frouxo) antes de ligar a confirmação no firmware.

Não use acendedor piezoelétrico nem outra fonte de faísca: o pulso pode danificar o ESP32-S3.

**Autoteste de curtos.** Depois de montar, rode o autoteste pelo configurador ou pela página do Wi-Fi ([uso.md](uso.md#autoteste-de-curtos)). Ele acha dois fios de sinal encostados um no outro. Um fio de sinal encostado no GND aparece como [entrada presa](uso.md#entrada-presa). Outros sintomas e soluções: [problemas.md](problemas.md).

## Com a PCB carrier v2 (opcional)

A placa de expansão pronta continua sendo o padrão. A carrier v2 (revisão v2.2) da pasta [hardware/](../hardware/) é uma alternativa que **nunca foi fabricada nem testada**. O case dela é `gerar_case.py --carrier-v2`.

- **DevKit:** serve a **DevKitC-1** (fileira interna, marcada "C1") e a **YD-ESP32-S3** (fileira externa, marcada "YD"). As duas usam a mesma fileira J1.
- **Botões:** cada um tem um **borne de parafuso de 2 vias** com o nome na serigrafia: 1 = sinal, 2 = GND. São 2 fios por botão, sem GND em cadeia. Os bornes ficam nas bordas da placa, com a entrada dos fios para fora; os parafusos ficam por cima.
- **USB:** o cabo do controle vai no **USB-C da carrier**, na parede da frente do case. Ele chega à USB nativa da DevKit pelos pinos (GPIO19/20). **Não ligue a porta `USB` da DevKit ao mesmo tempo.** A porta `UART` da DevKit continua livre para log e gravação.
- **Alavanca:** a JLF entra no conector **JST NH** de 5 vias (`JLF`), em paralelo com os bornes das direções. O chicote precisa do housing H5P-SHF-AA na ponta da placa. Ordem adotada na placa: 1 GND, 2 Baixo, 3 Cima, 4 Direita, 5 Esquerda (Arcade Otaku Wiki). As fontes divergem (compare com a tabela do vendedor [acima](#com-alavanca-arcade-stick)): **confira com o multímetro**. Se sair trocado, a orientação ou o remapeamento resolvem sem mexer no fio.
- **Pull-up e 1 nF:** os lugares existem na placa, mas vêm vazios. Monte os dois juntos, e só se houver ruído.
- **Display:** o conector `EXP` (`J2`) é o do display OLED I²C, na v2.2 na ordem do módulo: 1 GND, 2 3V3, 3 SCL (GPIO42), 4 SDA (GPIO41). Um cabo reto de 4 vias do módulo das fotos liga pino a pino. Na v2.1 a ordem era a inversa (3V3, GND, SDA, SCL): um cabo reto inverteria a alimentação. Confira a serigrafia da sua placa ([Display OLED](#display-oled-opcional)).
- **Conectores opcionais** (não montados; pinagem em [hardware/README.md](../hardware/README.md)): JST PH de 2 vias para a chave de trava (`J7`, ao lado do SRV05-4 U5; pino 1 = sinal, vai ao `IO21`; pino 2 = GND); barra 2×10 para o chicote de 20 vias da Brook e JST PH de 4 vias (L3, R3), em paralelo com os bornes; 3 jacks de 3,5 mm (4 terminais, ST-005-G) para `B1`, `B2` e `B3` (ponta = sinal, corpo = GND), na borda da frente, com a boca para fora e um SRV05-4 próprio (U7); barra de pads de acesso `J9` (GND, IO47, IO40, IO39, EN, IO0). O VCC do chicote Brook não é ligado. **Confira o chicote com o multímetro.**

## Extras opcionais

Todos ligam aos bornes da mesma placa de expansão. Os GPIOs estão em [pinout.md](pinout.md#extras-opcionais).

> **Buzzer, saída serial do overlay e LED da DevKitC-1 v1.1 pedem firmware recompilado.** O firmware do gravador web vem com o buzzer e a saída serial desligados (`-1` no `pins.h`) e com o LED de status no GPIO48 (YD-ESP32-S3 e DevKitC-1 v1.0). Para usar qualquer um deles, mude o `pins.h` e grave pelo PlatformIO ou pela Arduino IDE ([README](../README.md#como-gravar)). Na DevKitC-1 v1.1, sem isso, o LED fica apagado e somem as piscadas de estado e o aviso "segure Start"; com o display OLED, a tela mostra o mesmo. A chave de trava e os jacks funcionam com o firmware do gravador.

| Extra | Borne do sinal | Outro terminal | Observação |
|---|---|---|---|
| Chave de trava LOCK (ex.: SS12D00, liga-desliga) | `IO21` | `GND` | Dois terminais da chave: o comum e um dos lados. Fechada = travado. Sem chave, nada muda |
| Buzzer piezo passivo (sugestão) | `IO39` | `GND` | Precisa pôr `kBuzzer = 39` no `pins.h` e gravar. Use buzzer **passivo** (sem oscilador interno) de 3 V |
| Saída serial do overlay (sugestão) | `IO40` → RX do cabo USB-serial | `GND` do cabo | Cabo USB-TTL de **3,3 V**. Não ligue o VCC do cabo. Precisa pôr `kOverlayUartTx = 40` e gravar |
| Jack de 3,5 mm para acessibilidade | o borne do botão que ele aciona | `GND` | Em paralelo com o botão. Ver [acessibilidade.md](acessibilidade.md) |

A chave LOCK fica visível no case para o juiz. O borne `IO21` é vizinho dos pinos da USB (`IO19`, `IO20`): confira duas vezes antes de apertar.

## Sem PCB (protótipo)

Dá para soldar fios direto nos pinos da DevKit ou usar uma protoboard com jumpers Dupont fêmea. Funciona, mas os jumpers soltam com a vibração: para uso definitivo, solde ou use a PCB.

## Portas USB da DevKit

A placa tem **duas** portas USB-C:

| Porta              | Para quê                                         |
|--------------------|--------------------------------------------------|
| `UART` (ou `COM`)  | Gravar o firmware e ver o log serial             |
| `USB`              | **Cabo do controle**: é por ela que o PC/console vê o gamepad |

Depois de gravado, só a porta `USB` precisa ficar ligada.
