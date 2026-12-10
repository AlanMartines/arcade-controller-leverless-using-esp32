# Acessibilidade

O que o controle oferece para quem tem pouca força, pouca mobilidade, baixa visão ou daltonismo, e o que muda em torneio. Nada disto foi testado em hardware nem com usuários ainda. Se você usa uma destas opções, seu relato ajuda muito ([compatibilidade.md](compatibilidade.md#como-relatar)).

## Resumo

| Recurso | Para quem | Padrão | Com a trava |
|---|---|---|---|
| [Entradas de 3,5 mm](#entradas-assistivas-de-35-mm) em paralelo com os botões | Quem usa chaves adaptadas (botão grande, chave de sopro, de queixo, de pé) | sem jack | continuam valendo (são o mesmo botão) |
| [Modo "alternar"](#modo-alternar) por botão | Quem não consegue segurar um botão | desligado | **ignorado** |
| [Remapeamento](uso.md#outras-opções-do-perfil) 1:1 e orientação | Quem precisa do botão em outra posição | — | vale |
| [Piscadas e bipes de estado](#retorno-visual-e-sonoro) | Quem não vê o OLED; baixa visão | piscadas ligadas; buzzer sem instalar | piscadas valem; buzzer **mudo** |
| Cores do LED sem vermelho/verde | Daltonismo | ligado | vale |
| Layout dos botões impresso sob medida (case) | Mãos de tamanhos diferentes, uso com uma mão | layout padrão | — |

## Entradas assistivas de 3,5 mm

Controles adaptados como o Xbox Adaptive Controller e o PlayStation Access usam jacks de 3,5 mm para ligar chaves externas de contato seco. Este controle faz o mesmo sem gastar nenhum GPIO: cada botão já é só um contato entre o GPIO e o GND, com o pull-up interno. Uma chave externa ligada **em paralelo** com um botão aperta aquele botão.

**Como ligar:**
1. Escolha os botões que vão ganhar um jack (por exemplo, `B1` a `B4`).
2. Para cada um, um jack fêmea de 3,5 mm de painel: a **ponta** (tip) no borne do botão e a **luva** (sleeve) no `GND`. Num jack estéreo, deixe o anel (ring) sem ligar.
3. Pronto: a chave externa com plugue P2 mono fecha o contato, igual ao botão.

Não precisa de resistor nem de alimentação: chaves assistivas comuns são contato seco. **Não ligue chaves que mandam tensão** (com bateria ou fonte) nesses jacks.

**Jacks de painel no case (`--jacks N`):** o gerador do case abre até 8 furos para jacks de painel (rosca M6) e põe a tabela jack → botão no relatório (ver [case-variantes.md](case-variantes.md)). Cada jack é ligado por fio, como no passo a passo acima, ao borne do botão. É o caminho que funciona com qualquer placa e com qualquer quantidade de botões.

**Jacks na carrier v2.2 (opcionais, não montados):** a placa tem lugar para **3** jacks de 3,5 mm de placa, J30, J31 e J32, ligados a `B1`, `B2` e `B3`. Eles ficam no lado externo de cada canal (rede `BTN_B1_EXT` a `BTN_B3_EXT`), em paralelo com o borne do botão, **antes** da proteção ESD e do resistor série de 330 Ω, com um SRV05-4 próprio (U7) ao lado deles. Assim a chave externa passa pela mesma proteção do botão. Cuidados:
- o footprint é o do Switronic ST-005-G, de **4 terminais**. O PJ-307 de 3 terminais não encaixa: confira com o [hardware/README.md](../hardware/README.md) antes de comprar;
- na v2.2 os jacks ficam na borda de baixo da placa (a do USB-C, que é a parede da frente do case), com a boca **para fora**. O case `--carrier-v2` abre na parede da frente uma janela única de 27,7 × 9 mm para os três (medidas estimadas; confira com o jack comprado). Na v2.1 a boca ficava virada para dentro da caixa e os jacks não serviam com esse case;
- se preferir jacks em outro lugar, os de painel (`--jacks N`) ligados aos bornes continuam valendo;
- a placa nunca foi fabricada nem testada.

**Em torneio:** uma chave externa e o botão do controle mandam o mesmo comando. Isso pode contar como "dois mecanismos para um input", que o 2XKO, o SNK e o CPT proíbem ([torneio.md](torneio.md#outras-regras-que-valem-em-quase-todos-os-eventos)). O validador não enxerga os jacks, porque eles são o mesmo fio. Fale com o organizador antes: muitos eventos aceitam adaptações com aviso prévio. O CPT 2026, por exemplo, permite personalização além da DualSense quando "há um motivo especial" ligado a características físicas.

## Modo "alternar"

Um botão em modo "alternar" fica apertado no primeiro toque e solto no seguinte. Serve para quem não consegue manter um botão segurado (guarda, corrida, carregar golpe).

- É por perfil e por botão (até os 17). Escolha pelo configurador (coluna "Alternar" do remapeamento) ou pela página do Wi-Fi; o menu do OLED só mostra quantos botões alternam e limpa a máscara (item `ALTERNAR`).
- Vale **depois do remapeamento e antes do SOCD**: se você alterna a Esquerda e aperta a Direita, o SOCD limpa normalmente.
- **Desligado por padrão.** Enquanto houver botão marcado, o validador mostra o aviso `TOGGLE_ATIVO` (`ALTERNAR` no OLED).
- **Com a trava ligada, é ignorado:** todos os botões voltam a funcionar como botões normais. Em torneio, o alternar pode ser visto como função programável.
- O firmware continua sem turbo e sem macro, de propósito.

## Retorno visual e sonoro

- **LED:** as cores evitam o par vermelho/verde. O estado (SOCD e perfil) é contado em piscadas ao ligar, ao fechar a camada de atalhos depois de uma mudança e quando você segura `S1` + `A1` por 2 s ([uso.md](uso.md#estado-sem-display-piscadas)).
- **Buzzer (opcional):** um buzzer piezo passivo num GPIO livre (sugestão: `IO39`) toca os mesmos padrões em bipes: N bipes para o SOCD, pausa, M bipes para o perfil. Precisa ligar o pino no `pins.h` e gravar ([pinout.md](pinout.md#extras-opcionais)). Fica **mudo com a trava**, para não incomodar em evento.
- **OLED:** letras grandes quando algo muda; o perfil pode ter um nome curto que aparece na tela.
- **Página do Wi-Fi e configurador:** seguem o idioma do navegador (português ou inglês) e foram escritos para funcionar pelo teclado e com leitor de tela, mas ninguém testou com um leitor de tela ainda. Relatos são bem-vindos.

## O que ainda não existe

- Analógico emulado com meia inclinação: só se alguém pedir.
- Mapa de teclas editável no modo teclado.
- Perfis com mais de 4 posições.

Fontes: [PlayStation Access](https://www.playstation.com/en-us/support/hardware/access-expansion/) · [Xbox Adaptive Controller](https://www.wikipedia.org/wiki/Xbox_Adaptive_Controller) · [DIY Adaptive Game Controllers (Adafruit)](https://learn.adafruit.com/diy-adaptive-game-controllers?view=all) · [Regras oficiais do TWT](https://www.bandainamcoent.com/legal/community-events/official-rules-twt) · [Jogador cego no topo do SF6 (Dot Esports)](https://dotesports.com/streaming/news/a-blind-player-reached-the-top-rank-in-street-fighter-6-just-by-using-sound)
