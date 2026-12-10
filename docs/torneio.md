# Regras de torneio e modo torneio

Este guia diz qual modo SOCD usar em cada evento, como deixar o controle conforme, como levar o controle a um evento em PS5 e como mostrar tudo isso a um juiz.

> **Aviso.** Regulamentos mudam a cada temporada, e o organizador sempre tem a palavra final. Leia o regulamento do seu evento antes de jogar. As fontes abaixo foram abertas em **9 de dezembro de 2026**. Cada uma tem a data de acesso, o trecho literal e uma cópia no Wayback ([fontes](#fontes-com-trecho-literal)). O que não conseguimos abrir está marcado como **(não verificado)**. Nada deste guia foi testado em hardware nem conferido por um juiz.

## O que é SOCD

SOCD é apertar direções opostas ao mesmo tempo (Esquerda + Direita, ou Cima + Baixo). Numa alavanca isso é impossível. Num leverless é só apertar dois botões. Por isso o firmware "limpa" a combinação antes de mandar ao jogo. Os modos do firmware:

| Modo | Esquerda + Direita | Cima + Baixo |
|---|---|---|
| **Neutro** (padrão) | neutro | neutro |
| **Cima prioritário** | neutro | cima |
| **Última vence** | vale a última apertada | vale a última apertada |
| **Primeira vence** | vale a primeira apertada | vale a primeira apertada |
| **Bypass** | as duas passam | as duas passam |

Na versão arcade stick, o modo SOCD não muda nada: a alavanca não aperta direções opostas.

## Resumo prático

- **Street Fighter 6** (CPT 2026, e por isso EVO, Combo Breaker, EVO Japan, Evo Brazil e CPT World Warrior Brasil): **só Neutro**. Desligue o modo 4 direções.
- **Tekken 8** (EWC 2026 e TWT): **Cima prioritário**.
- **2XKO** (eventos da Riot): Neutro ou Cima prioritário.
- **Fatal Fury: City of the Wolves** (SNK World Championship 2026): Neutro (ou Bypass). Cima prioritário é proibido.
- **Outros jogos na EVO, na Evo Brazil e na EVO Japan**: qualquer modo menos Bypass.
- **Neutro** (o padrão de fábrica) passa em todos, menos no Tekken 8.
- **Bypass** nunca é recomendado em torneio. Use só fora dele, em jogos que limpam o SOCD sozinhos.
- Para não decorar isso, escolha o **jogo-alvo** de cada perfil ([abaixo](#jogo-alvo-do-perfil)): o controle avisa quando o SOCD não bate com a regra do jogo.

## Tabela por evento

✔ = permitido · ✘ = proibido · — = o regulamento não trata · ? = não verificado

| Evento | Jogo | Plataforma | Neutro | Cima prioritário | Última vence | Primeira vence | Bypass | Fonte |
|---|---|---|---|---|---|---|---|---|
| **Capcom Pro Tour 2026** (Premiers: EVO, Combo Breaker, CEO, EVO Japan e outras) | SF6 | ? | ✔ | ✘ | ✘ | ✘ | ✔ pelo texto, ✘ na EVO | v2.00, de 21/09/2026, Anexo C, 4.2.3: Cima + Baixo e Esquerda + Direita, "both inputs must be maintained or both inputs must be rejected" [F8]. A página bloqueia robôs (403); o texto foi lido na cópia do Wayback |
| **EVO** (2026) | SF6 | PS5, cada um leva o controle (segundo a pesquisa) | ✔ | ✘ | ✘ | ✘ | ✘ | Segue o CPT: a própria EVO ressalva os "pro tour rulesets" [F1] |
| **EVO** (2026) | outros | idem | ✔ | ✔ | ✔ | ✔ | ✘ | [F1] |
| **Combo Breaker 2026** | SF6 | ? | ✔ | ✘ | ✘ | ✘ | ✘ | Premier do CPT; para o resto segue a EVO [F2] |
| **Combo Breaker 2026** | outros | ? | ✔ | ✔ | ✔ | ✔ | ✘ | Exige tratar SOCD "properly" [F2] |
| **EVO Japan 2027** | SF6 | PS5, cada um leva o controle | ✔ | ✘ | ✘ | ✘ | ✘ | Cima + Baixo: as duas valem ou nenhuma vale [F10]; Bypass cai pela regra geral [F11] |
| **EVO Japan 2027** | Tekken 8 | PS5, cada um leva o controle | ✘ | ✔ | ✘ | ✘ | ✘ | "TEKKEN World Tour rules will supersede these rules" [F12]: siga o TWT/EWC |
| **EVO Japan 2027** | outros | PS5, cada um leva o controle | ✔ | ✔ | ✔ | ✔ | ✘ | Regra geral [F11] |
| **Evo Brazil 2027** (26 a 28/03/2027, São Paulo) | SF6 | PS5, cada um leva o controle | ✔ | ✘ | ✘ | ✘ | ✘ | Regras em PT-BR iguais às da EVO, com a mesma ressalva do pro tour [F9] |
| **Evo Brazil 2027** | outros | PS5, cada um leva o controle | ✔ | ✔ | ✔ | ✔ | ✘ | [F9] |
| **CPT World Warrior Brasil** | SF6 | ? | ✔ | ✘ | ✘ | ✘ | ✘ | Etapa regional do CPT: regras do CPT [F8]. A página da etapa não foi aberta **(não verificado)** |
| **Tekken 8 no EWC 2026** | Tekken 8 | ? | ✘ | ✔ | ✘ | ✘ | ✘ | Esquerda + Direita tem de dar neutro e Cima + Baixo tem de dar cima [F3] |
| **Street Fighter 6 no EWC 2026** | SF6 | ? | ✔ | ✔ | ✔ | ✔ | — | Não define o modo; só proíbe SOCD gerado por um único botão [F4]. Use Neutro, como no CPT |
| **2XKO** (eventos da Riot) | 2XKO | ? | ✔ | ✔ | ✘ | ✘ | ✘ | Esquerda + Direita tem de dar neutro; Cima + Baixo, cima ou neutro [F5] |
| **SNK World Championship 2026** | Fatal Fury: CotW | ? | ✔ | ✘ | ✘ | ✘ | ✔ | As duas valem ou nenhuma vale, nos dois eixos [F6] |
| **SNK World Championship 2026** | outros SNK | ? | ✔ | ✔ | ✘ | ✘ | ✔ | Cima + Baixo pode dar só cima [F6] |
| **Tekken World Tour 2026** | Tekken 8 | ? | — | — | — | — | — | Não fala de SOCD; proíbe controle programável e turbo [F7]. Na prática, siga o EWC (Cima prioritário) |

O modo **4 direções** descarta as diagonais de propósito. O CPT proíbe isso: "Do not add functions other than the above to disable input information for attacking or moving actions. For example, do not add a button to force a neutral state." [F8]. O SNK tem uma regra parecida ("Any function other than the above that invalidates input information must not be added" [F6]), lida aqui como proibição do 4 direções nos jogos SNK. Deixe o 4 direções desligado em qualquer torneio.

## Jogo-alvo do perfil

Cada um dos 4 perfis guarda um **jogo-alvo**. O validador compara o SOCD do perfil com a regra do jogo e mostra o aviso `SOCD_FORA_DA_REGRA` (no OLED, `SOCD x REGRA`) quando não bate. Ele **só avisa**: não muda nem bloqueia nada.

| Jogo-alvo | SOCD permitido | 4 direções | Base |
|---|---|---|---|
| Livre (padrão) | todos | sim | sem regra, sem aviso |
| Street Fighter 6 (CPT 2026) | Neutro | **não** | CPT 2026 v2.00, Anexo C 4.2.3 |
| Tekken 8 (TWT/EWC 2026) | Cima prioritário | sim | EWC 2026 v1.4.2 |
| 2XKO | Neutro, Cima prioritário | sim | Riot, 15/05/2026 |
| Fatal Fury: CotW (SNK SWC 2026) | Neutro, Bypass | **não** | SNK SWC 2026 ver. 1 |
| Outros jogos na EVO | todos menos Bypass | sim | evo.gg/rules |
| Outros jogos SNK | Neutro, Cima prioritário, Bypass | **não** | SNK SWC 2026 ver. 1 |

A mesma tabela está em [regras.json](regras.json), lida pelos presets do configurador, e em `firmware/lib/core/src/ruleset.h`. Um teste confere que as duas batem. Os **presets** do configurador só aplicam um modo permitido para o jogo escolhido. A coluna "4 direções" vale para o validador: o aviso `MODO_4_DIRECOES` só aparece quando o 4 direções está ligado **e** o jogo-alvo diz "não" (SF6/CPT, Fatal Fury e outros SNK). No Livre e nos jogos que dizem "sim", não há aviso. Mesmo assim, a recomendação é deixá-lo desligado em torneio (ver acima).

## PS4/PS5 e conversores

A EVO 2026, a EVO Japan 2027 e a Evo Brazil 2027 rodam em **PS5**, e cada jogador leva o próprio controle. **Este firmware não tem modo PS4 nem PS5**, e não vai ter dongle interno (motivos abaixo). O caminho é um conversor.

**O que os regulamentos dizem:** "the only currently tournament legal converters are Brook Converters. The Chronus Max Plus and Titan One converters are outright banned" [F1]. A Evo Brazil e a EVO Japan repetem a regra [F9, F11].

**Caminho recomendado (não testado):**
1. **Brook Wingman FGC 2**, feito para jogos de luta no PS5.
2. Controle em **XInput**: no Wingman, o modo de entrada é "PS5 / PC (X-Input)". Escolha o XInput pelo configurador ou pelo combo de boot (segure `B2` ao conectar o controle no conversor) e confira a cor do LED (ciano).
3. **Turbo, macro e remapeamento do conversor desligados.** O Wingman tem essas funções. Um conversor com turbo ligado deixa o conjunto irregular, mesmo com o controle conforme.
4. O SOCD continua sendo limpo pelo firmware. Não conte com o conversor para isso.
5. O conversor acrescenta latência. Quanto, ninguém mediu com este controle.
6. Atualize o firmware do Wingman antes do evento e teste em casa num PS5.

Ainda não testamos o Wingman FGC 2 com este controle. Ele é o primeiro item da [matriz de compatibilidade](compatibilidade.md#ps4ps5-por-conversor) a ser testado. Até lá, **não há promessa de compatibilidade**.

**Por que não haverá dongle interno:**
- O PS4 e o PS5 exigem autenticação. Sem ela, o PS4 derruba o controle em uns 8 minutos.
- Autenticar precisa de um controle oficial ou de um dongle ligado a uma **porta host**. O ESP32-S3 tem uma só porta USB OTG, já usada como dispositivo. Seria preciso um MAX3421E ou chip parecido.
- No PS5, cada relatório é assinado pelo dongle, e o console reautentica a cada ~30 s. Uma atualização do console pode quebrar tudo.
- **Não vamos usar chaves extraídas de controles DualShock 4**, nem aceitar contribuição que faça isso.

## Outras regras que valem em quase todos os eventos

Conferidas nas mesmas fontes:
- **Sem turbo e sem macro de hardware.** O firmware não tem nenhum dos dois, de propósito. O modo "alternar" de acessibilidade ([acessibilidade.md](acessibilidade.md)) é ignorado com a trava ligada e gera o aviso `TOGGLE_ATIVO` enquanto houver botão marcado.
- **Um botão aciona um comando.** Nenhum botão pode gerar Esquerda + Direita, nem direção + ataque. O remapeamento do firmware é 1:1: cada botão físico vai para no máximo um botão do jogo.
- **Botões duplicados.** O 2XKO e o SNK proíbem dois botões para a mesma direção ou para o mesmo ataque. O [validador](#validador-de-conformidade) avisa quando o remapeamento faz isso.
- **CPT 2026, Anexo C** [F8]:
  - no máximo 4 entradas digitais de movimento e 11 de ataque, sem repetir a mesma ação em duas entradas (o validador avisa as repetições);
  - nada que desative entradas ou force o neutro. A camada de atalhos (`S1` + `S2` segurados zeram a saída) é exatamente isso: **no CPT, a trava é obrigatória**, porque ela desliga a camada;
  - sem macro e sem turbo;
  - controle quebrado ou irregular: 5 minutos para trazer o reserva.
- **CPT 2026, 2.8:** "Wireless connectivity (Wi-Fi) is prohibited" [F8]. O controle só liga o Wi-Fi no modo configuração; para garantir, use o ajuste *Wi-Fi desativado*.
- **Pausar custa o round** (EVO, Evo Brazil, EVO Japan, Combo Breaker, EWC, SNK, TWT). Use a trava.
- **60 segundos entre games** na Evo Brazil: "O intervalo entre games não deve passar de 60 segundos" [F9]. Deixe o perfil certo pronto antes de sentar.
- **Com fio.** EVO, Combo Breaker, EWC e SNK exigem cabo. O controle só funciona com cabo. O Wi-Fi só liga no modo configuração; para não ligar nunca, use o ajuste **Wi-Fi desativado** (o OLED mostra `SEM RADIO`).
- **Conversor:** só Brook (ver acima).

## Como deixar o controle conforme

1. **Escolha o jogo-alvo e o modo SOCD** de cada perfil que vai usar (tabela acima). Pelo [configurador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/) (os presets fazem isso de uma vez), pela página do Wi-Fi, pelo menu do OLED (`SOCD`, `JOGO` e `PERFIS ATIVADOS`) ou, só o SOCD, pelo atalho `S1` + `S2` + direção. Desative os perfis que não vai usar: o atalho de troca pula perfis desativados.
2. **Desligue o 4 direções** e confira o remapeamento. O validador não pode mostrar avisos (ver abaixo).
3. **Ligue a trava (modo torneio)** pelo atalho ou pela **chave física LOCK**, se o seu case tiver. No CPT ela é obrigatória: sem ela, `S1` + `S2` forçam o neutro, o que o Anexo C proíbe.
4. **Não apoie o dedo em nenhum botão ao conectar o cabo.** Com a trava ligada, os combos de modo USB só valem se segurados por 1,5 s, mas evite o risco.
5. **Faça o teste do juiz** (abaixo) antes de chegar ao setup.

## Trava = modo torneio

A trava existe para que nada mude sem querer no meio de uma partida. Ela pode ser ligada por software ou por uma **chave física** opcional (ver [pinout.md](pinout.md#extras-opcionais)). Com ela ligada:

- `S1` (Select), `S2` (Start) e `A1` (Home) **não chegam ao jogo**. Pausar sem querer fica impossível.
- **A camada de atalhos não faz nada.** `S1` + `S2` + qualquer botão não troca SOCD nem perfil e não zera a saída.
- **Os combos de boot são ignorados**: Wi-Fi (`S2`), Bypass (`S2` + `A1`), padrão de fábrica (`S1` + `S2` + `A1`), SOCD (`S2` + direção) e direções (`S1` + direção).
- **Os combos de modo USB** (`B1`, `B2`, `B3`, `R2`) continuam valendo, porque o console pode exigir outro modo, mas só se forem **segurados por 1,5 s** depois de ligar. Enquanto conta, o LED pisca a cor do modo novo. Soltou antes? Nada muda. Assim um dedo apoiado ao conectar não tira o controle do ar.
- **O modo "alternar"** de acessibilidade é ignorado.
- **O buzzer** (se houver) fica mudo.
- **O menu do OLED não abre.**
- Pelo configurador (WebHID) e pela página do Wi-Fi, o controle **recusa** desligar a trava, reiniciar, trocar o modo USB, entrar no gravador e voltar ao padrão de fábrica. A página mostra o erro "travado". Os outros ajustes (SOCD, remapeamento etc.) continuam editáveis por elas. *Sair* do modo Wi-Fi continua valendo.

**Ligar:** `S1` + `S2` + `A1` (um aperto) com o controle ligado, pelo menu do OLED, pelas páginas ("Trava (modo torneio)") ou colocando a chave em **LOCK**.
**Desligar:** segure `S1` + `S2` + `A1` por **2 segundos**. As páginas e o menu não desligam a trava. Se você acabou de ligar a trava pelo atalho, solte os três botões antes; só então a contagem dos 2 s começa.

**Chave física LOCK** (opcional, no `IO21`): com a chave fechada, a trava fica forçada. O atalho `S1` + `S2` + `A1` **não** destrava, e o configurador mostra "trava pela chave". Com a chave aberta, vale a trava por software: se ela estiver ligada, destrave pelo atalho. O juiz vê a posição da chave de fora.

## Estado visível sem display

Num setup de PS5 não há configurador, e com a trava o Wi-Fi não liga. Sem OLED, o LED mostra o estado em piscadas:

- **Quando:** ao ligar, ao ativar a trava e ao fechar a camada de atalhos depois de uma mudança.
- **Consulta a qualquer hora, inclusive com a trava:** segure `S1` + `A1` por 2 s (sem `S2`, para não confundir com a trava).
- **Sequência:** N piscadas na cor do modo USB (o SOCD), uma pausa, e M piscadas brancas (o perfil).

| Piscadas na cor do modo | SOCD |
|---|---|
| 1 | Neutro |
| 2 | Cima prioritário |
| 3 | Última vence |
| 4 | Primeira vence |
| 3 em **magenta** | Bypass (aviso) |

Depois, 1 a 4 piscadas brancas = perfil 1 a 4. Se o perfil ativo tem aviso do [validador](#validador-de-conformidade) (SOCD fora da regra, 4 direções proibido, direção ou ataque duplicado; o `ALTERNAR` não conta), vem outra pausa e **6 piscadas brancas rápidas**: o perfil está fora da regra. Com um buzzer instalado, os bipes seguem o mesmo padrão, mas ficam mudos com a trava. A tabela completa do LED está em [uso.md](uso.md#led-de-status).

## Validador de conformidade

O firmware confere os perfis e mostra avisos no configurador (os 4 perfis, com as linhas repetidas do remapeamento destacadas), na página do Wi-Fi e no OLED (perfil ativo, texto curto). Ele **só avisa**: não bloqueia nada, porque o regulamento muda de evento para evento.

| Aviso | Texto no OLED | Quando aparece | Por que importa |
|---|---|---|---|
| `DIRECAO_DUPLICADA` | `DIR DUPLICADA` | Dois botões físicos mandam a mesma direção | Proibido no 2XKO e no SNK World Championship |
| `ATAQUE_DUPLICADO` | `ATQ DUPLICADO` | Dois botões físicos mandam o mesmo botão de ataque (`B1`–`B4`, `L1`, `R1`, `L2`, `R2`, `L3`, `R3`) | Proibido no 2XKO e no SNK World Championship |
| `DIRECAO_E_ALAVANCA` | (nenhum) | Nunca: o bit fica reservado de propósito e não será reusado para outro aviso | Só o nome existe, para páginas antigas |
| `MODO_4_DIRECOES` | `4 DIRECOES` | O perfil está com o modo 4 direções ligado **e** o jogo-alvo proíbe (SF6/CPT, Fatal Fury, outros SNK) | Descarta diagonais. Com o jogo-alvo Livre não avisa: confira você |
| `SOCD_FORA_DA_REGRA` | `SOCD x REGRA` | O SOCD do perfil não está entre os permitidos do jogo-alvo | Ver a [tabela](#jogo-alvo-do-perfil) |
| `TOGGLE_ATIVO` | `ALTERNAR` | Há botão em modo "alternar" no perfil | Pode contar como função programável; a trava desliga o efeito |

`L3` e `R3` entram no `ATAQUE_DUPLICADO` porque muitos jogos os usam como atalho de ataque. O validador não enxerga o mapeamento feito **dentro do jogo**: dois botões diferentes do controle mapeados para o mesmo golpe nas opções do jogo não geram aviso.

Sem jogo-alvo (Livre), o validador não sabe qual modo SOCD o seu evento pede. Isso continua sendo com você.

## Teste do juiz

Um juiz pode pedir para ver o controle funcionando. Este roteiro leva uns 3 minutos e usa a visão ao vivo que já existe: a seção *Testar os botões* do [configurador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/) (cabo, modo HID) ou os *Botões ao vivo* da página do Wi-Fi (celular). As duas mostram o botão físico e, com um anel, o que sai para o jogo. Num setup de PS5, sem PC, use o modo de treino do jogo com o histórico de entradas e as piscadas do LED.

1. **Modo SOCD e perfil.** Mostre o modo do perfil ativo na página ou no OLED. Sem display: segure `S1` + `A1` por 2 s e conte as piscadas ([tabela](#estado-visível-sem-display)).
2. **Esquerda + Direita.** Segure as duas. No Neutro e no Cima prioritário, nenhuma direção sai (sem anel).
3. **Cima + Baixo.** Segure as duas. No Neutro, nada sai; no Cima prioritário, só Cima sai.
4. **Diagonal sai.** Segure Baixo + Direita: a diagonal tem de aparecer. Se não aparecer, o modo 4 direções está ligado.
5. **Um botão, um comando.** Aperte cada botão sozinho: cada um acende um único anel.
6. **Sem turbo.** Segure um ataque por 3 segundos: o anel fica aceso, sem piscar.
7. **Conversor sem turbo.** Se houver conversor (Brook), mostre que turbo, macro e remapeamento dele estão desligados e repita o passo 6 pelo conversor, no jogo.
8. **Validador.** Mostre que não há avisos de conformidade.
9. **Trava.** Com a trava ligada (ou a chave em LOCK), aperte Start: nada sai. Aperte `S1` + `S2` + `→`: o modo SOCD não muda.

No próprio jogo, o modo de treino com o histórico de entradas mostra o mesmo.

## Fontes com trecho literal

Acesso em 09/12/2026 para todas. "Cópia" é o Wayback Machine; as de 10/12/2026 (horário UTC) foram salvas na hora do acesso. Quando a cópia é anterior ao acesso, confira se o texto é o mesmo.

| Ref. | Fonte | Trecho literal | Cópia |
|---|---|---|---|
| F1 | [EVO, Rules](https://evo.gg/rules/) | "All SOCD methods that prevent the controller from inputting simultaneous opposite cardinal directions. This includes such standard SOCD cleaning methods as Neutral (Up + Down = Neutral), First Input Priority (Up then Down = Up), and Last Input Priority (Down then Up = Up) unless otherwise specified on a game by game basis by pro tour Rulesets." · "Brook Converters are allowed." | [10/12/2026](https://web.archive.org/web/20261210015410/https://evo.gg/rules/) |
| F2 | [Combo Breaker 2026](https://combobreaker.org/?p=7441) (hoje redireciona para /tournaments/) | "Leverless devices that handle SOCD (Simultaneous Operation of Cardinal Direction) properly are not considered to cause impossible behavior and are tournament legal." | [10/12/2026](https://web.archive.org/web/20261210014904/https://combobreaker.org/tournaments/) |
| F3 | [Tekken 8 no EWC 2026, v1.4.2](https://cdn.esportsworldcup.com/resources/uploads/TEKKEN_8_at_2026_Esports_World_Cup_Rulebook_96eb65d7f9.pdf), de 19/06/2026 | "First priority: when Left (L) + Right (R) inputs are introduced — The output must default to Neutral (N)" · "Last priority: when Up (U) + Down (D) inputs are introduced — The output must default to Up (U)" (9.2.3) | [10/12/2026](https://web.archive.org/web/20261210014910/https://cdn.esportsworldcup.com/resources/uploads/TEKKEN_8_at_2026_Esports_World_Cup_Rulebook_96eb65d7f9.pdf) |
| F4 | [Street Fighter 6 no EWC 2026, v1.4.2](https://cdn.esportsworldcup.com/resources/uploads/Street_Fighter_6_at_2026_Esports_World_Cup_Rulebook_7681407d17.pdf), de 19/06/2026 | "controllers supporting the SOCD function [...] are allowed to be used, as long as the only scenario in which the SOCD function may be activated is upon pressing more than one (1) button." | [11/07/2026](https://web.archive.org/web/20260711051410/https://cdn.esportsworldcup.com/resources/uploads/Street_Fighter_6_at_2026_Esports_World_Cup_Rulebook_7681407d17.pdf) |
| F5 | [2XKO, Permitted peripherals](https://2xko.riotgames.com/en-us/news/announcements/2xko-competitive-permitted-peripherals/), de 15/05/2026 | "Up input priority and neutral SOCD cleaning is okay. “Last Input Wins” is not." · "When both up and down directional inputs are engaged simultaneously, the controller must output either up (absolute up priority) or neutral." | [02/11/2026](https://web.archive.org/web/20261102054517/https://2xko.riotgames.com/en-us/news/announcements/2xko-competitive-permitted-peripherals/) |
| F6 | [SNK World Championship 2026, ver. 1 (EN)](https://www.snk-corp.co.jp/swc2026/rulebook_ver1_eng.pdf) ([PT-BR](https://www.snk-corp.co.jp/swc2026/rulebook_ver1_ptbr.pdf); a versão em inglês prevalece) | "When the left and right directional keys or buttons are pressed simultaneously, both inputs must be valid or both inputs must be invalid." · "FATAL FURY: City of the Wolves: Both inputs must be valid or both inputs must be invalid. [...] Other titles: Both inputs must be valid, both inputs must be invalid, or only the “Up” direction must be valid." | [EN, 10/12/2026](https://web.archive.org/web/20261210014914/https://www.snk-corp.co.jp/swc2026/rulebook_ver1_eng.pdf) · [PT-BR, 21/01/2026](https://web.archive.org/web/20260121134623/https://www.snk-corp.co.jp/swc2026/rulebook_ver1_ptbr.pdf) |
| F7 | [Official Rules TWT 2026](https://www.bandainamcoent.com/legal/community-events/official-rules-twt), vigente desde 28/06/2026 | "A Player may not program functions on a controller using methods outside the basic functions of the Game, including, but not limited to, programmable and turbo controllers." | [14/11/2026](https://web.archive.org/web/20261114031305/https://www.bandainamcoent.com/legal/community-events/official-rules-twt) |
| F8 | [Capcom Pro Tour 2026, Official Regulations v2.00](https://sf.esports.capcom.com/cpt/rules/), de 21/09/2026 (a página responde 403 a robôs; lido na cópia) | Anexo C, 4.2.3: "If up and down directions are input at the same time. Both inputs must be maintained or both inputs must be rejected. [...] If left and right directions are input simultaneously. Both inputs must be maintained or both inputs must be rejected." · "Do not add functions other than the above to disable input information for attacking or moving actions." | [10/12/2026](https://web.archive.org/web/20261210015044/https://sf.esports.capcom.com/cpt/rules/) |
| F9 | [Evo Brazil 2027, Regras](https://evobrazil.gg/regras.html) | "Todos os métodos SOCD que impedem o controle de enviar comandos simultâneos em direções cardinais opostas [...] a menos que especificado de outra forma, caso a caso, pelas regras dos torneios profissionais." · "O intervalo entre games não deve passar de 60 segundos." · "Conversores Brook são permitidos." | [10/12/2026](https://web.archive.org/web/20261210015201/https://evobrazil.gg/regras.html) |
| F10 | [EVO Japan 2027, Street Fighter 6](https://www.evojapan.gg/en/rules/sf6) | "If up and down directions are input simultaneously, both inputs must be maintained or both inputs must be rejected." · "Keyboard is prohibited." | [07/07/2026](https://web.archive.org/web/20260707132517/https://www.evojapan.gg/en/rules/sf6) |
| F11 | [EVO Japan 2027, General](https://www.evojapan.gg/en/rules) | "The controller may not send simultaneous opposite cardinal directions (SOCD) game inputs." · "the only converters currently available in the tournament are those manufactured by Brook." | [27/03/2026](https://web.archive.org/web/20260327163848/https://www.evojapan.gg/en/rules) (edição anterior) |
| F12 | [EVO Japan 2027, Tekken 8](https://www.evojapan.gg/en/rules/tk8) | "TEKKEN World Tour rules will supersede these rules (in case of any conflicts)." | [07/07/2026](https://web.archive.org/web/20260707132518/https://www.evojapan.gg/en/rules/tk8) |

Pendente de conferência: a plataforma do EWC, da EVO 2026 e do CPT World Warrior Brasil, e o status do 2XKO (há relato de fim do desenvolvimento ativo, não confirmado). As cópias F4, F10, F11 e F12 são anteriores ao acesso.

## Para quem mantém o projeto

- Os rótulos das páginas não dizem "legal em torneio". Eles apontam para esta página.
- Ao atualizar uma linha: data de acesso, 1 ou 2 frases literais e uma cópia nova no Wayback (`https://web.archive.org/save/<url>`). Atualize também [regras.json](regras.json) e `firmware/lib/core/src/ruleset.h` juntos: o teste falha se divergirem.
- Linhas com mais de 6 meses precisam ser conferidas de novo. O script `firmware/tools/regras_idade.py` lista as entradas de `regras.json` com `data` antiga.
- Fontes da pesquisa: [pesquisa-melhorias-2026-12.md](pesquisa-melhorias-2026-12.md) (P1.3, P2.5) e [pesquisa-melhorias-2026-12-r2.md](pesquisa-melhorias-2026-12-r2.md) (R2-P1.4, P1.5, P1.6, P2.14, P2.15, P2.16, P2.17).
