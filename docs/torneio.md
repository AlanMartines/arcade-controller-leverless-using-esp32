# Regras de torneio e modo torneio

Este guia diz qual modo SOCD usar em cada evento, como deixar o controle conforme e como mostrar isso a um juiz.

> **Aviso.** Regulamentos mudam a cada temporada, e o organizador sempre tem a palavra final. Leia o regulamento do seu evento antes de jogar. As fontes abaixo foram abertas em **9 de dezembro de 2026**. O que não conseguimos abrir está marcado como **(não verificado)**.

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

## Tabela por evento

✔ = permitido · ✘ = proibido · — = o regulamento não trata

| Evento | Neutro | Cima prioritário | Última vence | Primeira vence | Bypass | Fonte |
|---|---|---|---|---|---|---|
| **EVO** | ✔ | ✔ | ✔ | ✔ | ✘ | [evo.gg/rules](https://evo.gg/rules/), sem data na página (rodapé de 2025, eventos de 2026 listados) |
| **Combo Breaker 2026** | ✔ | ✔ | ✔ | ✔ | ✘ | [combobreaker.org/?p=7441](https://combobreaker.org/?p=7441), alterada em 21/05/2026. Exige tratar SOCD "properly" e segue a EVO em caso de dúvida |
| **Tekken 8 no EWC 2026** | ✘ | ✔ | ✘ | ✘ | ✘ | [Rulebook v1.4.2](https://cdn.esportsworldcup.com/resources/uploads/TEKKEN_8_at_2026_Esports_World_Cup_Rulebook_96eb65d7f9.pdf), de 19/06/2026. Esquerda + Direita tem de dar neutro e Cima + Baixo tem de dar cima |
| **Street Fighter 6 no EWC 2026** | ✔ | ✔ | ✔ | ✔ | — | [Rulebook v1.4.2](https://cdn.esportsworldcup.com/resources/uploads/Street_Fighter_6_at_2026_Esports_World_Cup_Rulebook_7681407d17.pdf), de 19/06/2026. Não define o modo; só proíbe SOCD gerado por um único botão. Na dúvida, use Neutro |
| **2XKO** (eventos da Riot) | ✔ | ✔ | ✘ | ✘ | ✘ | [Permitted peripherals](https://2xko.riotgames.com/en-us/news/announcements/2xko-competitive-permitted-peripherals/), de 15/05/2026. Esquerda + Direita tem de dar neutro; Cima + Baixo, cima ou neutro. Vale só para eventos da Riot |
| **SNK World Championship 2026** | ✔ | ✔ (exceto Fatal Fury) | ✘ | ✘ | ✔ | [Regulamento ver. 1 (PT-BR)](https://www.snk-corp.co.jp/swc2026/rulebook_ver1_ptbr.pdf), de 19/12/2025. As duas direções valem ou nenhuma vale; nos títulos que não são Fatal Fury: City of the Wolves, Cima + Baixo pode dar cima. A versão em inglês prevalece |
| **Tekken World Tour 2026** | — | — | — | — | — | [Official Rules TWT 2026](https://www.bandainamcoent.com/legal/community-events/official-rules-twt), vigente desde 28/06/2026. Não fala de SOCD; proíbe controle programável e turbo |
| **Capcom Pro Tour 2026** | ✔ | ? | ? | ? | ? | **(não verificado)**: a página oficial respondeu 403. Regulamentos de eventos de 2025 que citam o CPT pedem Cima + Baixo = neutro ("Capcom SOCD"). Use **Neutro** até conferir |
| **Torneios brasileiros** | ? | ? | ? | ? | ? | Nenhum regulamento encontrado. Pergunte ao organizador |

Resumo prático:
- **Neutro** (o padrão de fábrica) passa em todos os eventos da tabela, menos no Tekken do EWC.
- **Cima prioritário** passa em todos, menos no Fatal Fury do SNK World Championship e, talvez, no CPT.
- **Última vence** e **Primeira vence** só valem na EVO, no Combo Breaker e no SF6 do EWC.
- **Bypass** só é aceito no SNK World Championship. Use para jogos que limpam o SOCD sozinhos, fora de torneio.

## Outras regras que valem em quase todos os eventos

Conferidas nas mesmas fontes:
- **Sem turbo e sem macro de hardware.** O firmware não tem nenhum dos dois, de propósito.
- **Um botão aciona um comando.** Nenhum botão pode gerar Esquerda + Direita, nem direção + ataque. O remapeamento do firmware é 1:1: cada botão físico vai para no máximo um botão do jogo.
- **Botões duplicados.** O 2XKO e o SNK proíbem dois botões para a mesma direção ou para o mesmo ataque. O [validador](#validador-de-conformidade) avisa quando o remapeamento faz isso.
- **Pausar custa o round** (EVO, Combo Breaker, EWC, SNK, TWT). Use a trava.
- **Com fio.** EVO, Combo Breaker, EWC e SNK exigem cabo. O controle só funciona com cabo.

## Como deixar o controle conforme

1. **Escolha o modo SOCD** do evento (tabela acima). Pelo [configurador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/), pela página do Wi-Fi, pelo menu do OLED ou pelo atalho `S1` + `S2` + direção. Se usa perfis, confira o modo **de cada perfil** que pretende usar.
2. **Confira o remapeamento.** O validador não pode mostrar avisos (ver abaixo).
3. **Ligue a trava (modo torneio).** Ela segura `S1`, `S2` e `A1` e desliga os atalhos.
4. **Faça o teste do juiz** (abaixo) antes de chegar ao setup.

## Trava = modo torneio

A trava existe para que nada mude sem querer no meio de uma partida. Com ela ligada:

- `S1` (Select), `S2` (Start) e `A1` (Home) **não chegam ao jogo**. Pausar sem querer fica impossível.
- **A camada de atalhos não faz nada.** `S1` + `S2` + qualquer botão não troca SOCD nem perfil e não zera a saída.
- **Os combos de boot são ignorados**: Wi-Fi (`S2`), Bypass (`S2` + `A1`), padrão de fábrica (`S1` + `S2` + `A1`), SOCD (`S2` + direção) e direções (`S1` + direção). Só os de modo USB (`B1`, `B2`, `B3`, `R2`) continuam valendo, porque o console pode exigir outro modo.
- **O menu do OLED não abre.**
- Pelo configurador (WebHID) e pela página do Wi-Fi, o controle **recusa** desligar a trava, reiniciar, trocar o modo USB, entrar no gravador e voltar ao padrão de fábrica. A página mostra o erro "travado". Os outros ajustes (SOCD, remapeamento etc.) continuam editáveis por elas. *Sair* do modo Wi-Fi continua valendo.

**Ligar:** `S1` + `S2` + `A1` (um aperto) com o controle ligado, ou pelo menu do OLED, ou pelas páginas ("Trava (modo torneio)").
**Desligar:** segure `S1` + `S2` + `A1` por **2 segundos**. É a única saída: as páginas e o menu não desligam a trava. Se você acabou de ligar a trava pelo atalho, solte os três botões antes; só então a contagem dos 2 s começa.

## Validador de conformidade

O firmware confere os perfis e mostra avisos no configurador (os 4 perfis, com as linhas repetidas do remapeamento destacadas), na página do Wi-Fi e no OLED (perfil ativo, texto curto: `DIR DUPLICADA`, `ATQ DUPLICADO`, `DIR+ALAVANCA`). Ele **só avisa**: não bloqueia nada, porque o regulamento muda de evento para evento.

| Aviso | Quando aparece | Por que importa |
|---|---|---|
| `DIRECAO_DUPLICADA` | Dois botões físicos mandam a mesma direção | Proibido no 2XKO e no SNK World Championship |
| `ATAQUE_DUPLICADO` | Dois botões físicos mandam o mesmo botão de ataque | Proibido no 2XKO e no SNK World Championship |
| `DIRECAO_E_ALAVANCA` | Reservado para quando houver entrada direcional dupla (alavanca + botões) | Hoje não aparece |

O validador não sabe qual modo SOCD o seu evento pede. Isso continua sendo com você (tabela acima).

## Teste do juiz

Um juiz pode pedir para ver o controle funcionando. Este roteiro leva uns 2 minutos e usa a visão ao vivo que já existe: a seção *Testar os botões* do [configurador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/) (cabo, modo HID) ou os *Botões ao vivo* da página do Wi-Fi (celular). As duas mostram o botão físico e, com um anel, o que sai para o jogo.

1. **Modo SOCD.** Mostre o modo do perfil ativo na página ou no OLED.
2. **Esquerda + Direita.** Segure as duas. No Neutro e no Cima prioritário, nenhuma direção sai (sem anel).
3. **Cima + Baixo.** Segure as duas. No Neutro, nada sai; no Cima prioritário, só Cima sai.
4. **Um botão, um comando.** Aperte cada botão sozinho: cada um acende um único anel.
5. **Sem turbo.** Segure um ataque por 3 segundos: o anel fica aceso, sem piscar.
6. **Validador.** Mostre que não há avisos de conformidade.
7. **Trava.** Com a trava ligada, aperte Start: nada sai. Aperte `S1` + `S2` + `→`: o modo SOCD não muda.

No próprio jogo, o modo de treino com o histórico de entradas mostra o mesmo.

## Para quem mantém o projeto

- Os rótulos das páginas não dizem "legal em torneio". Eles apontam para esta página.
- Ao atualizar esta tabela, registre a data em que abriu cada fonte e a versão do documento.
- Fontes da pesquisa: [pesquisa-melhorias-2026-12.md](pesquisa-melhorias-2026-12.md), itens P1.3 e P2.5.
