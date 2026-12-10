# Manual de uso

Como usar o controle depois de montado e gravado: modos, atalhos, trava, menu do OLED, Wi-Fi e atualização.

> **Ainda sem teste em hardware.** Tudo aqui foi compilado e a lógica foi testada no PC, mas nada rodou numa placa real. Se algo não funcionar como descrito, veja primeiro a [solução de problemas](problemas.md) e depois abra uma issue ([compatibilidade.md](compatibilidade.md#como-relatar)).

> **Este manual descreve o firmware do branch `main`** (a 2.1.0 mais as mudanças ainda não lançadas, ver o [CHANGELOG](../CHANGELOG.md)). O gravador web pode estar servindo um build anterior (protocolo 3), sem alguns recursos daqui (`SEM RADIO`, `TRAVA CH`). Com ele, o [configurador](#configurar-pelo-navegador-webhid) abre só para leitura e teste de botões e mostra o aviso para atualizar.

Nomes dos botões usados aqui (a tabela completa está em [pinout.md](pinout.md)):

| Nome | Função |
|---|---|
| `↑ ↓ ← →` | Direções (UP, DOWN, LEFT, RIGHT) |
| `B1`–`B4`, `R1`, `R2`, `L1`, `L2` | Os 8 botões de ação |
| `S1` | Select / Back / Share |
| `S2` | Start / Options |
| `A1` | Home / Guide / PS |
| `L3`, `R3` | Clique dos analógicos |

## Modos USB

| Modo | Para quê | Como escolher (segure ao conectar o cabo) |
|---|---|---|
| **HID / DirectInput** (padrão) | PC, Linux, Android, Steam; é o único modo que o configurador por cabo enxerga | `B3` |
| **XInput** | Controle de Xbox 360 no PC. A maioria dos jogos de Windows reconhece sem configurar | `B2` |
| **Nintendo Switch** | Controle com fio, como o HORIPAD | `B1` |
| **Teclado** | Teclado USB (6 teclas ao mesmo tempo, modo boot). Para jogos e emuladores que só aceitam teclado | `R2` |
| **Mini consoles**: Astro City Mini, Egret II Mini, NEOGEO mini, Mega Drive Mini, PC Engine mini, PlayStation Classic | O controle se passa pelo controle original do mini console | Sem combo: pelo configurador, pelo menu do OLED (`MODO USB`) ou pela página do Wi-Fi |

O modo escolhido fica salvo: da próxima vez, o controle sobe nele sem precisar segurar nada. Com a [trava](#trava-modo-torneio) ligada, os combos de modo só valem se segurados por 1,5 s.

**Qual escolher:**
- **Steam e Steam Deck:** XInput. Para o layout Nintendo, Switch (no Steam, confira a opção "Use Nintendo button layout"). O modo HID não tem mapeamento pronto no Steam.
- **Android:** XInput primeiro. Se o aparelho não reconhecer, HID com o layout "Android/Linux".
- **Linux e MiSTer:** XInput (driver `xpad`) ou HID.
- **PS4/PS5:** não há modo próprio. Use um conversor Brook em XInput ([torneio.md](torneio.md#ps4ps5-e-conversores)).
- **PS3:** HID. O botão PS (`A1`) funciona porque o controle responde ao pedido especial do PS3 (não testado no console).
- **Adaptadores** (Brook, Mayflash): XInput com a opção **XInput completo** ligada (abaixo).

O teste em cada sistema e console está em [compatibilidade.md](compatibilidade.md).

### Modo teclado

Mapa fixo, o mesmo do GP2040-CE ([fonte](https://github.com/OpenStickCommunity/GP2040-CE/blob/main/configs/Pico/BoardConfig.h)):

| Botão | Tecla | Botão | Tecla |
|---|---|---|---|
| `↑` | Seta para cima | `R1` | Espaço |
| `↓` | Seta para baixo | `R2` | X |
| `←` | Seta para a esquerda | `L1` | C |
| `→` | Seta para a direita | `L2` | V |
| `B1` | Shift esquerdo | `S1` | 5 |
| `B2` | Z | `S2` | 1 |
| `B3` | Ctrl esquerdo | `A1` | 9 |
| `B4` | Alt esquerdo | `L3` / `R3` | = / - |

O remapeamento, o SOCD e a trava valem também no modo teclado. O mapa de teclas ainda não é editável. O modo teclado não contorna o limite de 500 Hz do Mac ([latencia.md](latencia.md)).

## Combos de boot

Segure ao conectar o cabo:

| Segure | Efeito | Com a trava ligada |
|---|---|---|
| `B3` / `B2` / `B1` / `R2` | Modo HID / XInput / Switch / teclado | Vale **se segurado por 1,5 s**; o LED pisca a cor do modo novo enquanto conta |
| `S1` + `←` / `↓` / `→` | Direções no D-pad (padrão) / analógico esquerdo / analógico direito | **Ignorado** |
| `S2` + `←` | SOCD Neutro (padrão) | **Ignorado** |
| `S2` + `↑` | SOCD Cima prioritário | **Ignorado** |
| `S2` + `→` | SOCD Última vence | **Ignorado** |
| `S2` + `↓` | SOCD Primeira vence | **Ignorado** |
| `S2` + `A1` | SOCD Bypass (sem limpeza) | **Ignorado** |
| `S2` sozinho | Modo configuração por Wi-Fi ([abaixo](#pelo-wi-fi-celular-ou-computador)) | **Ignorado** |
| `S1` + `S2` + `A1` | Volta tudo ao padrão de fábrica, inclusive a cópia de segurança e a senha do Wi-Fi | **Ignorado** |

Com a trava ligada, só os combos de modo USB valem, e só depois de 1,5 s segurados. Não apoie o dedo em nenhum botão ao conectar.

**Solte em até 5 s.** Os combos de boot (modo USB, direções, SOCD, padrão de fábrica e o `S2` do modo Wi-Fi) só valem se você soltar os botões em até 5 segundos depois de ligar. Um botão preso ou um fio em curto com o GND não grava nada nem entra no Wi-Fi a cada vez que o controle liga; ele vira um aviso de [entrada presa](#entrada-presa).

Qual modo SOCD usar em cada torneio: [torneio.md](torneio.md).

## Atalhos com o controle ligado

Segure **`S1` (Select) + `S2` (Start)** e aperte:

| Botão | Efeito |
|---|---|
| `←` / `↑` / `→` / `↓` | SOCD Neutro / Cima prioritário / Última vence / Primeira vence |
| `B1` / `B2` / `B3` / `B4` | Perfil 1 / 2 / 3 / 4 (perfis desativados são pulados) |
| `R1` | Próximo modo das direções (D-pad → analógico esq. → analógico dir.) |
| `A1` (Home) | Liga a trava (modo torneio) |
| `R3` | Capture (só no modo Switch) |

- Enquanto `S1` + `S2` estão segurados, o controle não envia nada ao jogo. Cada botão usado no atalho só volta a valer depois de solto.
- A mudança é salva na flash depois, sem atrapalhar o jogo ([gravação adiada](#onde-a-configuração-fica)).
- Com o display, a mudança aparece em letras grandes por um instante. Sem display, ao soltar o atalho o LED pisca o SOCD e o perfil ([piscadas](#estado-sem-display-piscadas)).
- **Com a trava ligada, nenhum atalho funciona.**

## Trava (modo torneio)

A trava protege a partida contra mudanças sem querer. Com ela ligada:

- `S1`, `S2` e `A1` não chegam ao jogo (nada de pausar sem querer);
- os atalhos com `S1` + `S2` não fazem nada;
- os combos de boot são ignorados, menos os de modo USB (`B3`, `B2`, `B1`, `R2`), que pedem 1,5 s;
- o menu do OLED não abre;
- o configurador e a página do Wi-Fi não conseguem desligar a trava, reiniciar, trocar o modo USB, entrar no gravador nem voltar ao padrão de fábrica. O resto da configuração (SOCD, remapeamento etc.) continua editável por elas;
- *Sair* da página do Wi-Fi continua funcionando (só sai do modo Wi-Fi);
- os botões em modo "alternar" voltam a funcionar como botões normais;
- o buzzer, se houver, fica mudo.

**Ligar:** `S1` + `S2` + `A1` (um aperto), pelo menu do OLED, pelas páginas ou pela chave física.
**Desligar:** segure `S1` + `S2` + `A1` por **2 segundos**. As páginas e o menu não desligam a trava. Depois de ligar a trava pelo atalho, solte os três botões antes de começar a contar os 2 s.

**Chave física LOCK (opcional).** Uma chave liga-desliga entre o borne `IO21` e o `GND` ([pinout.md](pinout.md#extras-opcionais)). Fechada, ela força a trava: o atalho de 2 s não destrava, e o configurador e a página do Wi-Fi mostram "trava pela chave". Com a chave aberta, vale a trava por software: se ela estiver ligada, destrave pelo atalho. Sem chave ligada, nada muda.

Detalhes, regras por evento e o "teste do juiz": [torneio.md](torneio.md).

## Outras opções do perfil

Cada um dos 4 perfis tem: nome, ativado ou não, jogo-alvo, modo SOCD, modo das direções, remapeamento, 4 direções e botões em modo "alternar". Ajuste tudo pelo configurador ou pela página do Wi-Fi. O menu do OLED muda SOCD, direções, 4 direções, jogo-alvo, perfis ativados e remapeamento, e limpa o "alternar" (marcar botões, só no configurador ou no Wi-Fi); o nome do perfil só aparece no menu (editar, só no configurador ou no Wi-Fi).

- **Nome:** até 11 letras sem acento (ASCII; espaço vale). Padrão: "Perfil 1" a "Perfil 4". Aparece no OLED, no configurador, na página do Wi-Fi e no backup.
- **Ativado:** um perfil desativado é pulado pelo atalho de troca. O perfil em uso nunca fica desativado.
- **Jogo-alvo:** Livre (padrão), SF6, Tekken 8, 2XKO, Fatal Fury, outros jogos na EVO ou outros SNK. Com um jogo escolhido, o validador avisa quando o SOCD ou o 4 direções não batem com a regra ([torneio.md](torneio.md#jogo-alvo-do-perfil)). Os presets do configurador escolhem jogo, SOCD e nome de uma vez, só com modos permitidos.
- **Remapeamento:** cada botão físico pode virar outro botão do jogo, um para um. Dois botões no mesmo destino geram um aviso de conformidade (ver [torneio.md](torneio.md#validador-de-conformidade)).
- **4 direções:** para jogos antigos que não aceitam diagonal. A direção cardeal apertada por último vence; diagonal nunca sai. Proibido no SF6/CPT e nos jogos SNK (Fatal Fury e outros, SNK World Championship 2026): com um desses jogos-alvo, gera o aviso `4 DIRECOES`. Com o jogo-alvo Livre ou num jogo que aceita, não há aviso.
- **Alternar (acessibilidade):** um botão marcado fica "ligado" no primeiro aperto e "desligado" no seguinte, para quem não consegue segurar. Desligado por padrão, ignorado com a trava e com o aviso `ALTERNAR`. Detalhes em [acessibilidade.md](acessibilidade.md).

Opções gerais (valem para todos os perfis):

- **Orientação:** giro de 0°, 90°, 180° ou 270°, com ou sem espelho (8 opções). Serve para alavanca montada de lado ou chicote com as cores trocadas: o que chega como ↑ passa a valer →, e assim por diante. É da montagem, por isso vale para os 4 perfis e para os atalhos.
- **Layout HID:** "PS3/DInput" (padrão) ou "Android/Linux". No Android, com o padrão, `R3` vira START e `L3` vira SELECT; o layout "Android/Linux" corrige isso.
- **Subtipo XInput:** gamepad (padrão) ou arcade stick. Alguns jogos de PC mostram ícones de stick com o segundo. Sem teste em hardware.
- **XInput completo:** desligado por padrão. Ligado, o modo XInput mostra as 4 interfaces do controle original de Xbox 360 (controle, áudio, plug-in e segurança), em vez de só a do controle. Serve para adaptadores que procuram a interface de segurança. O controle não responde à autenticação: as interfaces extras só existem.
- **Nome USB:** o nome que o PC mostra (até 19 letras ASCII). Vazio = nome padrão. Só vale depois de reiniciar. O VID:PID não muda.
- **Wi-Fi desativado:** o modo configuração por Wi-Fi não sobe mais (o combo `S2` é ignorado) e o OLED mostra `SEM RADIO`. Para quem quer garantir, num torneio, que o rádio nunca liga. Desfaça pelo configurador por cabo ou pelo item `SEM RADIO` do menu do OLED.
- **Debounce:** tempo em µs (padrão de 3 ms) e "confirmar leitura" (desligado por padrão), que lê o pino de novo ~30 µs depois antes de aceitar a mudança. Ligue só se aparecerem apertos fantasma ([wiring.md](wiring.md#contra-ruído-botões-fantasma)). Tempo 0 é só para sensores sem trepidação.

## LED de status

O LED RGB da DevKit não usa o par vermelho/verde, para quem tem daltonismo.

| LED | Significado |
|---|---|
| Azul | Modo HID |
| Ciano | Modo XInput |
| Amarelo | Modo Switch |
| Magenta | Modo teclado |
| Branco fraco | Modos de mini console (Astro City, Egret II, NEOGEO, Mega Drive, PC Engine, PS Classic) |
| Cor do modo, piscando devagar (1 vez por segundo) | Esperando o PC ou o console reconhecer o controle. Se não parar, o cabo pode ser só de carga |
| Branco | Atalho (`S1` + `S2`) ou menu em uso |
| Cor do modo com uma piscada curta a cada 2 s | Trava ligada |
| Branco piscando devagar | Modo configuração por Wi-Fi |
| Branco piscando rápido (5 vezes por segundo) | "Segure Start 2 s": o controle espera a confirmação de um comando do configurador ou da página do Wi-Fi ([abaixo](#pela-porta-usb-do-controle-sem-abrir-o-case)) |
| 3 piscadas em magenta (no lugar das piscadas do SOCD) | Aviso: o SOCD Bypass está ativo |
| N piscadas na cor do modo, pausa, M piscadas brancas | SOCD e perfil ([abaixo](#estado-sem-display-piscadas)) |
| Depois delas, 6 piscadas brancas rápidas | O perfil ativo está fora da regra (aviso do validador) |
| Cor do modo novo piscando rápido (4 vezes por segundo) ao ligar | Combo de boot reconhecido: solte os botões para aplicar. Com a trava, conta antes 1,5 s de um combo de modo USB. Branco no padrão de fábrica e nos combos que não trocam o modo |
| N piscadas ao conectar em XInput | Número do jogador que o Windows/console deu (1 a 4) |
| Vermelho e azul alternando | Modo seguro (abaixo) |

Quando dois estados valem ao mesmo tempo, vale o primeiro desta ordem: modo seguro, "Segure Start 2 s", Wi-Fi, atalho/menu, combo de boot, piscadas de estado ou do número do jogador, esperando o USB, trava, cor do modo. O Bypass não tem aviso contínuo no LED: ele aparece nas piscadas (3 em magenta) e no OLED (`BYPASS`).

## Estado sem display (piscadas)

Sem OLED, o LED conta o SOCD e o perfil:

- **Quando:** ao ligar, ao ativar a trava e ao soltar o atalho `S1` + `S2` depois de mudar algo.
- **Consulta:** segure **`S1` + `A1` por 2 s** (sem `S2`). Funciona também com a trava ligada. Com o display, o mesmo gesto mostra por 5 s a tela *Sobre*: versão, build id, `elf_sha256`, perfil, SOCD e trava (`TRAVA` ou `TRAVA CH`, pela chave) e o primeiro aviso (travamento, entrada presa, conformidade ou `SEM AVISOS`).
- **Sequência:** N piscadas na cor do modo USB (150 ms acesas, 150 ms apagadas), uma pausa de 600 ms e M piscadas brancas. As piscadas não atrasam a leitura dos botões.

| Piscadas na cor do modo | SOCD |
|---|---|
| 1 | Neutro |
| 2 | Cima prioritário |
| 3 | Última vence |
| 4 | Primeira vence |
| 3 em magenta | Bypass (aviso) |

Depois, M piscadas brancas = perfil M (1 a 4).

Se o perfil ativo tem um aviso de regra do [validador](torneio.md#validador-de-conformidade) (`SOCD x REGRA`, `4 DIRECOES`, `DIR DUPLICADA` ou `ATQ DUPLICADO`; o `ALTERNAR` não conta), vem outra pausa de 600 ms e **6 piscadas brancas rápidas** (50 ms): o perfil está fora da regra do jogo-alvo. Confira no configurador ou no OLED antes de jogar.

**Buzzer (opcional).** Um buzzer piezo num GPIO livre (sugestão: `IO39`, ver [pinout.md](pinout.md#extras-opcionais)) toca os mesmos padrões em bipes. Vem desligado no firmware (`kBuzzer = -1`): para usar, mude o `pins.h` e grave pelo PlatformIO ou pela Arduino IDE (o firmware do gravador web não tem o buzzer). Fica **mudo com a trava**. Útil para quem não enxerga bem o LED ([acessibilidade.md](acessibilidade.md)).

## Onde a configuração fica

- **Gravação adiada.** Uma mudança feita no controle (atalho, menu) ou pelas páginas é gravada na flash só depois de 1,5 s sem nenhum aperto ou soltura (contados desde a última entrada, não desde o pedido) e sem confirmação pendente. Um botão [preso](#entrada-presa) não segura a gravação. Assim a gravação não engasga o jogo. Ela acontece na hora quando o PC suspende o USB, ao sair do menu e antes de reiniciar ou voltar ao padrão de fábrica.
- **Cópia de segurança.** Depois de cada gravação bem-sucedida, o controle guarda uma cópia da configuração em outra área da flash, em dois setores que se alternam. Se a área principal (NVS) sumir, por exemplo numa formatação feita pelo núcleo do Arduino, o controle restaura a cópia no boot, registra no log e o configurador mostra "configuração restaurada". A senha do Wi-Fi **não** entra na cópia. O padrão de fábrica apaga a cópia também.

## Entrada presa

Uma vez por segundo, num momento ocioso, o controle reaplica a configuração dos pinos dos botões (entrada com pull-up) e conta quantas vezes achou algo diferente. Isso protege contra uma descarga eletrostática que muda um registrador sem reiniciar o chip. O contador aparece nas estatísticas.

Ele também avisa quando uma entrada parece presa:
- um botão está apertado desde que o controle ligou, sem ser um combo de boot válido; ou
- um botão ficou apertado sem mudar por mais de 10 minutos.

O aviso traz o nome do botão e o GPIO (no OLED, `PRESO <botão> IO<n>`, por exemplo `PRESO UP IO4`) e aparece no OLED, no configurador e na página do Wi-Fi. O botão continua indo ao jogo, mas fica de fora do resto: menu, atalhos, confirmação "Segure Start", gravação adiada, reaplicação dos pinos, autoteste e apagar o relatório de travamento seguem funcionando como se ele estivesse solto. O `S2` preso no boot também cai aqui: o controle não entra no Wi-Fi. Causa comum: fio de sinal encostado no GND ou microswitch travado ([problemas.md](problemas.md#botão-fantasma-preso-ou-morto)).

## Bypass e modo Switch

O Bypass manda direções opostas juntas ao jogo. Por isso:
- ao ligar com Bypass ativo, o LED pisca 3 vezes em magenta (no lugar das piscadas do SOCD), o log avisa e o OLED mostra "BYPASS";
- **no modo Switch o Bypass vale como Neutro** (a configuração salva não muda).

## Modo seguro

Se o controle reiniciar sozinho 3 vezes seguidas por erro (travamento, watchdog ou queda de energia), ele sobe em **modo seguro**:
- configuração de fábrica só na memória (a sua configuração salva não é apagada nem regravada);
- modo HID, sem OLED e sem Wi-Fi;
- LED alternando vermelho e azul.

No modo seguro os combos de boot não valem. O configurador por cabo funciona, mas "Salvar" só muda a memória.

Para sair, desconecte e conecte o cabo. Se o modo seguro voltar sempre, a causa pode ser a configuração gravada: use *Padrão de fábrica* no configurador e segure `S2` por 2 s no controle. É a única gravação feita no modo seguro (apaga a configuração e a senha do Wi-Fi). Depois, abra uma issue com o log da porta `UART`.

## Menu no display OLED

Só existe com o display ligado. Sem display, segurar `S1` + `S2` não abre nada.

Segure **`S1` + `S2` por 2 segundos**, sem outro botão, e o menu abre na tela:

| Botão | No menu |
|---|---|
| `↑` / `↓` | Escolhe o item (segurado, repete) |
| `←` / `→` | Muda o valor |
| `B1` | Confirma / entra |
| `B2` | Volta; no menu principal, sai |

**Itens**, na ordem da tela (`↓` a partir de `PERFIL`; a ordem é a de `kLabels` em `firmware/lib/core/src/menu.cpp`):

<!-- menu-oled:inicio (conferido contra menu.cpp) -->
| # | Item | O que faz |
|---|---|---|
| 1 | `PERFIL` | Perfil ativo (só os ativados) |
| 2 | `SOCD` | Modo SOCD do perfil ativo |
| 3 | `DIRECOES` | D-pad ou analógicos |
| 4 | `4 DIRECOES` | Modo 4 direções do perfil |
| 5 | `JOGO` | Jogo-alvo do perfil ([torneio.md](torneio.md#jogo-alvo-do-perfil)) |
| 6 | `ALTERNAR` | Mostra quantos botões alternam; `B1` limpa (marcar, só no configurador ou no Wi-Fi) |
| 7 | `ORIENTACAO` | 0, 90, 180, 270 e os mesmos com espelho (`E 0` a `E 270`) |
| 8 | `TRAVA` | Só liga: o menu não abre com ela ligada |
| 9 | `MODO USB` | Reinicia ao sair |
| 10 | `LAYOUT HID` | PS3/DInput ou Android/Linux |
| 11 | `XINPUT` | Subtipo XInput (gamepad ou arcade stick); reinicia ao sair |
| 12 | `XINPUT COMPLETO` | As 4 interfaces do controle de Xbox 360; reinicia ao sair |
| 13 | `DEBOUNCE` | Tempo do debounce |
| 14 | `CONFIRMA` | Confirmação da leitura |
| 15 | `CONTRASTE` | Contraste da tela |
| 16 | `APAGA TELA` | Minutos até apagar; `NUNCA` = 0, padrão 10 |
| 17 | `TELA` | Layout: Leverless, Stick ou Histórico |
| 18 | `SEM RADIO` | Wi-Fi desativado |
| 19 | `PERFIS ATIVADOS` | Liga e desliga cada perfil; o ativo não desliga |
| 20 | `REMAPEAR` | Remapeamento do perfil ativo (ver abaixo) |
| 21 | `HISTORICO` | As últimas entradas em notação numérica (por exemplo, `236P`), com os milissegundos entre elas. O controle não sabe o frame do jogo: 1 frame ≈ 16,7 ms a 60 fps |
| 22 | `TELEMETRIA` | Versão, leituras por segundo, intervalo do laço e, por botão, apertos e repiques (`←`/`→` passa de botão em botão, com o nome e o GPIO; `B1` zera) |
| 23 | `AUTOTESTE` | Roda o autoteste de curtos quando você solta os botões e mostra o resultado; `B1` repete |
| 24 | `SOBRE` | Versão, build id, `elf_sha256`, perfil e nome USB |
| 25 | `MODO WIFI` | Reinicia no modo Wi-Fi; pede confirmação |
| 26 | `FABRICA` | Padrão de fábrica; pede confirmação |
| 27 | `SAIR` | Fecha o menu |
<!-- menu-oled:fim -->

O nome do perfil e o nome USB só aparecem: para editar, use o configurador (ou a página do Wi-Fi). Com o Wi-Fi desativado, `MODO WIFI` não faz nada; com a trava, `TRAVA` (ligada de fora), `MODO WIFI` e `FABRICA` não fazem nada, e se a trava ligar com o menu aberto (chave física ou configurador) o menu fecha. A tela *Sobre* também abre fora do menu (segure `S1` + `A1` por 2 s).

Se o perfil ativo tem um aviso de conformidade, o topo do menu mostra `MENU !` e o texto curto (`DIR DUPLICADA`, `ATQ DUPLICADO`, `4 DIRECOES`, `SOCD x REGRA`, `ALTERNAR`). A tela de jogo mostra o mesmo aviso na terceira linha, e também o nome do perfil, `P1` a `P4` no XInput e `SEM RADIO` com o Wi-Fi desativado.

**Como funciona:**
- **Durante o menu, o jogo recebe tudo solto.** Ao sair, os botões ainda segurados só valem depois de soltos, e a configuração é salva uma vez. Trocar o modo USB ou o subtipo XInput reinicia o controle ao sair.
- **Com a trava ligada, o menu não abre.** Sem nenhum botão por 60 s, ele fecha sozinho.
- **Remapear:** aperte o botão físico que quer mudar (direções, `B1` e `B2` navegam, então para eles ande com `↑`/`↓`) e escolha o destino com `←`/`→`; `B1` volta ao padrão.
- **Protetor de tela:** a tela apaga depois do tempo escolhido sem mudança nos botões, e também quando o PC suspende o USB. O primeiro aperto acende a tela **e** vai para o jogo. A imagem se desloca alguns pixels de tempos em tempos, para não marcar o OLED.
- **Layout da tela:** "Leverless" desenha os botões na posição física; "Stick" desenha a alavanca e o Vewlix da versão arcade stick; "Histórico" mostra as últimas entradas ao vivo durante o jogo.
- **Display com defeito:** se o I2C parar de responder, o controle continua jogando e tenta religar a tela de tempos em tempos.
- Com a alavanca, `↑ ↓ ← →` seguem a orientação configurada.

## Pelo Wi-Fi (celular ou computador)

O controle guarda uma página própria e cria uma rede Wi-Fi só para ela. Não precisa de internet, de app nem de navegador específico.

1. **Segure `S2` (Start) sozinho enquanto conecta o cabo e solte em até 5 s.** O controle entra no modo configuração. Neste modo **nada vai para o jogo**. Com a trava ligada ou com o ajuste *Wi-Fi desativado*, o combo é ignorado. Se o `S2` não for solto (botão preso ou fio em curto com o GND), o controle segue no modo normal e mostra o aviso de [entrada presa](#entrada-presa), em vez de entrar no Wi-Fi a cada boot.
2. **Conecte o celular na rede `Leverless-XXXX`** (o final muda de placa para placa).
   - **Com display:** na primeira vez, o controle cria uma senha aleatória de 10 caracteres, grava e mostra na tela. A tela traz `WIFI 192.168.4.1`, o nome da rede (como é, sem maiúsculas forçadas) e a senha numa linha só dela. Depois que você troca a senha pela página, a tela mostra `(A ESCOLHIDA)`.
   - **Sem display:** a senha padrão é `leverless`.
3. **A página abre sozinha** na maioria dos celulares (como o login de Wi-Fi de hotel). Se não abrir, acesse **http://192.168.4.1**.
4. **Se a senha ainda for a padrão, a página pede para trocar antes de tudo.** Até trocar, ela só mostra o estado. Use 8 a 63 caracteres, sem acento. A rede troca de senha logo depois (cerca de 0,5 s): o celular cai e a senha antiga deixa de valer. Conecte de novo com a senha nova; a página avisa isso. Se a troca da rede falhar, o log avisa e a senha nova vale no próximo boot.

A página segue o idioma do navegador (português ou inglês).

Na página:
- **Botões ao vivo:** o desenho acende o botão apertado e marca com um anel o que sairia para o jogo, depois do remapeamento, da trava e do SOCD.
- **Telemetria:** tempo ligado, temperatura do chip, leituras por segundo, intervalo do laço, memória livre e, por botão, apertos e **repiques**. Um botão com muitos repiques fica destacado: sinal de microswitch gasto ou terminal frouxo.
- **Configuração:** a mesma do configurador por cabo (o formulário é o mesmo código), com os avisos de conformidade. *Salvar* só responde depois que o controle gravou na flash, e a página diz o resultado: gravado, recusado pela trava (inclusive a da chave `LOCK`, que aparece ao vivo), somente leitura (nada muda) ou falha da gravação. Se o controle não responder a tempo, a página avisa; ao abrir, ela tenta ler o controle algumas vezes antes de desistir. Com a aba escondida, a telemetria pausa.
- **Backup:** baixe o arquivo `leverless-backup.json`, ou use "Copiar backup" e guarde o texto. Para restaurar, cole o texto em "Colar backup" e clique em *Carregar o backup colado*: os valores vão para o formulário e só são gravados quando você salvar. Com a trava ligada, a trava e o modo USB do controle não mudam. O arquivo é o mesmo do configurador por cabo, e o backup antigo das versões 2.x também é aceito. Na janela de login de Wi-Fi do Android, baixar arquivo não funciona: a faixa no topo da página avisa para abrir http://192.168.4.1 no navegador.

Para sair, use *Sair* (funciona também com a trava ligada), desconecte o cabo ou deixe 10 minutos sem usar a página. Só contam os pedidos aceitos da própria página: os testes automáticos de conexão do celular e do Windows (portal cativo) e os pedidos recusados não renovam o prazo. Ainda assim, prefira *Sair*. O controle reinicia no modo normal. O Wi-Fi **só existe nesse modo**; jogando, o rádio fica desligado.

O rádio sobe com a potência reduzida (8,5 dBm), o bastante para um celular na mesma mesa. Menos potência quer dizer menos pico de corrente, e menos risco de o controle reiniciar numa porta USB fraca ou num cabo longo. Se a página cair longe do controle, chegue mais perto.

Segurança (detalhes em [SECURITY.md](../SECURITY.md)):
- a rede usa WPA2/WPA3 e aceita **um aparelho por vez**;
- a página só aceita pedidos vindos dela mesma (endereço e origem conferidos);
- a página **não atualiza o firmware**, de propósito.

O padrão de fábrica também pode ser pedido pela página: o controle mostra "Segure Start 2 s" e só apaga se você segurar `S2` por 2 s em até 10 s.

Esqueceu a senha? O padrão de fábrica (`S1` + `S2` + `A1` ao conectar, com a trava desligada) apaga a senha. Com display, uma senha aleatória nova aparece na próxima vez; sem display, volta a ser `leverless`.

## Configurar pelo navegador (WebHID)

Pelo cabo USB, sem Wi-Fi. Funciona no Chrome e no Edge do computador. Firefox, Safari, iPhone e Android não têm WebHID: nesses, use a [página do Wi-Fi](#pelo-wi-fi-celular-ou-computador).

1. Ligue o controle pela porta **`USB`** (a nativa) no **modo HID** (segure `B3` ao conectar). Nos modos XInput, Switch e teclado a página não enxerga o controle.
2. Abra **[o configurador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/)** e clique em *Conectar*. Escolha o controle na lista e permita.
3. Ajuste e salve. O controle grava na flash só quando nenhum botão está apertado ([gravação adiada](#onde-a-configuração-fica)): a página espera essa gravação (até 12 s) e só então diz "salvo", ou mostra o erro com o motivo (falha da NVS, modo seguro, somente leitura). Depois ela confere lendo tudo de volta. Se a configuração mudou no controle depois do envio (menu, atalho ou outra página), nada é gravado: a página relê o controle e pede para conferir e salvar de novo.
4. **Backup:** exporte e importe o `leverless-backup.json` (o mesmo da página do Wi-Fi). O configurador exporta o que está **gravado no controle**; alterações não salvas ficam de fora (salve antes para incluí-las). Um backup com campo inválido não é exportado.
5. **Mudanças feitas no controle aparecem sozinhas.** A página relê o controle a cada segundo e ao reconectar. Sem alterações pendentes, ela mostra a configuração nova do controle (inclusive a trava ligada pela chave `LOCK`). Com alterações pendentes, ela avisa o conflito: *Salvar* grava a sua versão por cima, *Descartar* mostra a do controle.

*Esquecer este controle* tira a permissão dada ao navegador. Tudo fica salvo no controle: depois de configurado, ele funciona em qualquer PC ou console, sem a página. O configurador abre em português ou inglês (`?lang=en`).

**Firmware antigo (protocolo 3).** O configurador abre um controle com o firmware de protocolo 3 (o que o gravador web serve hoje como "2.1.0") **só para leitura**: mostra o estado e o teste de botões, não edita nem salva, e mostra a faixa "firmware antigo" com o botão *Atualizar firmware*. O protocolo 2 e anteriores são recusados. O build experimental do XInput composto (modo 10) também abre sem salvar.

**No Linux**, o sistema só deixa o root abrir dispositivos HID. Crie a regra uma vez e reconecte o controle:

```bash
echo 'SUBSYSTEM=="hidraw", ATTRS{idVendor}=="303a", TAG+="uaccess"' | sudo tee /etc/udev/rules.d/70-leverless.rules
sudo udevadm control --reload-rules && sudo udevadm trigger
```

A regra vale para todo dispositivo com o VID da Espressif. Quando o projeto tiver um PID próprio ([pedido-pid.md](pedido-pid.md)), ela vai ficar restrita ao controle.

### Estatísticas, diagnóstico e testes

Na seção de estatísticas do configurador (modo HID):
- **Laço e latência:** intervalo do laço de leitura e, com a *medição contínua* ligada, o tempo leitura → conclusão USB, a parte ISR → tarefa USB e a **taxa de polling** (pollings por segundo e p99 do intervalo). Detalhes em [latencia.md](latencia.md).
- **Teste de polling:** liga um modo em que cada relatório muda um bit de um eixo sem uso, para ferramentas como evhz e Gamepadla medirem a taxa. Só no modo HID, só até reiniciar. Não mede latência ([latencia.md](latencia.md#teste-de-polling-para-ferramentas-de-terceiros)).
- **Robustez:** pior pausa causada por uma gravação na flash, divergências dos pinos reaplicados, [entrada presa](#entrada-presa) e "configuração restaurada" da cópia de segurança.
- **Relatório de travamento:** se o controle travou alguma vez, o configurador mostra um resumo (tarefa, endereço e até 8 endereços da pilha). Clique em *Copiar* e cole na issue. Se o relatório veio de outro firmware (o `elf_sha256` gravado com ele não bate com o do firmware atual), a página avisa qual `.elf` usar. Só depois use *Apagar relatório de travamento*: o controle nunca apaga sozinho, espera até 10 s por um momento sem botão apertado (se não houver, o pedido expira) e recusa o pedido com a trava ligada. O apagamento para a leitura por uns instantes. Na página do Wi-Fi, o mesmo resumo aparece e pode ser apagado.
- **Versão:** a versão, o build id (o `git describe` do código compilado, por exemplo `v2.1.0-12-gabc1234`) e o `elf_sha256` (16 dígitos). Os três aparecem no log, no configurador, na página do Wi-Fi e na tela *Sobre* do OLED (segure `S1` + `A1` por 2 s). O `elf_sha256` identifica o binário exato. Para ler os endereços do relatório de travamento é preciso o `.elf` do mesmo build. A partir da próxima release, ele é publicado e atestado junto dos binários (`*-firmware.elf`, com o mesmo `elf_sha256`). Quem compilou usa `firmware/.pio/build/esp32s3/firmware.elf`. O comando é `xtensa-esp32s3-elf-addr2line -pfiaC -e firmware.elf <endereços>`.

### Autoteste de curtos

Pelo configurador (seção de diagnóstico), pela página do Wi-Fi ou pelo item `AUTOTESTE` do menu do OLED. Cada GPIO de botão solto vira saída em nível baixo por ~50 µs, e o firmware anota quais outras entradas caem junto. Se duas caem juntas, há um curto entre os fios desses botões. É seguro, porque os botões só ligam ao GND. O teste para a leitura por uns 3 ms. Botões apertados durante o teste ficam como "não testados": não aperte nada. Com a trava ligada, o autoteste é recusado. O resultado aparece no configurador, na página do Wi-Fi e, pedido pelo menu, na tela do menu.

### Treino e overlay

Duas páginas extras usam o que o configurador já lê:
- **Treino de execução** ([abrir](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/treino/)): lê o histórico de entradas do controle (até 10 por leitura, ~16 leituras por segundo; avisa se perdeu alguma) com os tempos marcados pelo próprio firmware, e treina 236, 214, 623, 41236, dash, plink e reação, com exportação em CSV. Só lê; nada volta ao jogo. Só no modo HID.
- **Overlay para OBS** ([abrir](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/overlay/)): desenha os botões apertados numa cena de stream, pelo WebHID (modo HID), pela Gamepad API (XInput) ou por um cabo USB-serial ligado à saída UART opcional, para quem joga em console ([pinout.md](pinout.md#extras-opcionais)). Pela Gamepad API com o controle no modo HID, marque "layout Android/Linux" (ou `?layout_hid=1` no endereço) se o controle usa esse layout HID.

Treino, overlay e visualizador 3D estão em português e inglês: `?lang=en` no endereço (no overlay, o idioma vai junto no endereço para o OBS). O gravador também respeita `?lang=`.

## Atualizar o firmware

### Pela porta USB do controle (sem abrir o case)

Vale a partir da primeira versão depois da 2.1.0. Na 2.1.0 e antes, use a porta UART.

1. No [configurador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/), conectado em modo HID, clique em *Atualizar firmware*.
2. O controle mostra "SEGURE START 2 S" no OLED, com uma barra e o prazo; o LED pisca branco rápido. **Segure só `S2` por 2 segundos em até 10 segundos.** Sem isso, nada acontece: nenhum programa no PC consegue regravar o controle sem você no controle. Enquanto ele espera, nada vai para o jogo; se o prazo acabar, os botões ainda segurados só valem depois de soltos.
3. O controle reinicia no modo de gravação da ROM, na própria porta `USB`.
4. O configurador mostra o link do [gravador web](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/). Clique em *Conectar e gravar* e escolha a porta serial que apareceu.

Com a trava ligada, o comando é recusado. "Padrão de fábrica" pelo configurador pede a mesma confirmação e funciona também no modo seguro.

### Pela porta UART (sempre funciona)

Ligue o cabo na porta **`COM`/`UART`** da DevKit e use o [gravador web](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/). Se a placa não entrar em modo de gravação, segure **BOOT** e aperte **RST**. Para PlatformIO e Arduino IDE, veja o [README](../README.md#como-gravar).

Navegadores do gravador: Chrome e Edge no computador; Firefox a partir da versão 151 (tem Web Serial); Chrome no Android com cabo OTG. iPhone e iPad não funcionam. Nada disso foi testado com a placa ainda ([compatibilidade.md](compatibilidade.md#ferramentas-no-navegador)).

O gravador grava o bootloader, a tabela de partições, o `boot_app0` e o aplicativo em separado, sem tocar na área onde fica a configuração (NVS, 0x9000–0xDFFF). A configuração e a senha do Wi-Fi continuam lá depois de atualizar.

**Cuidado com o `*-merged.bin` da release.** Ele é o binário único: gravado em 0x0, por qualquer ferramenta, **volta tudo ao padrão de fábrica**. Ele cobre com `0xFF` a configuração (NVS), a [cópia de segurança](#onde-a-configuração-fica) e a senha do Wi-Fi, então nada é restaurado no boot. Use-o só na primeira gravação ou para zerar o controle. Para atualizar pelo `esptool`, use as partes da release, na pasta dos arquivos: `esptool --chip esp32s3 write-flash @leverless-esp32s3-vX.Y.Z-flash_args.txt`. Faça um backup antes, por garantia.

Para zerar o controle sem regravar o firmware: `S1` + `S2` + `A1` ao conectar (com a trava desligada) ou *Padrão de fábrica* no configurador. As duas formas apagam a configuração, a cópia de segurança e a senha. No gravador web, *apagar o dispositivo* apaga a flash inteira e também zera tudo.

> Até a 2.1.0 não existia a cópia de segurança, e o merged apagava a NVS, que era a configuração inteira. Num firmware com a cópia, um merged que só cobrisse a NVS seria desfeito no boot: o controle mostraria "configuração restaurada", com tudo igual, inclusive a trava.
