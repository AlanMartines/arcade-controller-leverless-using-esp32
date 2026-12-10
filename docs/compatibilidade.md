# Compatibilidade

**Nada nesta página foi testado ainda.** O firmware compila e a lógica tem testes no PC, mas ninguém montou a placa. Todas as células começam como "não testado". Elas só mudam com um relato de teste real (veja [como relatar](#como-relatar)).

Legenda: **não testado** · ✔ funciona · ⚠ funciona com ressalva (explicar na nota) · ✘ não funciona · — não se aplica

## Modos USB

| Modo | Como escolher (segure ao conectar) | VID:PID | Observação |
|---|---|---|---|
| HID / DirectInput | `B3` (padrão) | 303A:1001 | ID provisório, o mesmo do USB-Serial/JTAG da ROM do ESP32-S3. Um PID próprio foi pedido à Espressif ([pedido-pid.md](pedido-pid.md)) |
| XInput | `B2` | 045E:028E | ID do controle de Xbox 360, como o GP2040-CE |
| Nintendo Switch | `B1` | 0F0D:0092 | ID do HORIPAD com fio, como o GP2040-CE |
| Teclado (6KRO, boot) | `R2` | 303A:1001 | O mesmo ID provisório do HID, com outro número de série (termina em `K`), para o Windows não confundir os dois. Mapa fixo do GP2040-CE, ver [uso.md](uso.md#modo-teclado) |

## Matriz

| Sistema ou console | HID | XInput | Switch | Teclado | Notas |
|---|---|---|---|---|---|
| Windows 10/11 | não testado | não testado | — | não testado | XInput deve funcionar sem driver |
| Linux (desktop) | não testado | não testado | não testado | não testado | WebHID precisa da regra udev ([uso.md](uso.md#configurar-pelo-navegador-webhid)) |
| Steam Deck | não testado | não testado | não testado | não testado | |
| Android | não testado | não testado | não testado | não testado | Com a ordem de botões padrão (PS3/DInput), R3 vira START e L3 vira SELECT; use o layout HID "Android/Linux" |
| macOS | não testado | — | não testado | não testado | O macOS pode limitar o polling a 500 Hz ([latencia.md](latencia.md)) |
| MiSTer | não testado | não testado | — | não testado | |
| Nintendo Switch | — | — | não testado | — | Capture: `S1` + `S2` + `R3` |
| Nintendo Switch 2 | — | — | não testado | — | Depende de o Switch 2 aceitar o HORIPAD 0F0D:0092 |
| PlayStation 3 | não testado | — | — | — | Testar o botão PS (`A1`) em especial |
| PlayStation 4/5 | — | — | — | — | Fora do escopo: exige autenticação ([README](../README.md#limitações-atuais)) |
| Adaptadores (Brook Wingman, Mayflash e similares) | não testado | não testado | não testado | — | Anotar o modelo e a versão do adaptador |

## Ferramentas no navegador

| Ferramenta | Chrome/Edge (PC) | Firefox (PC) | Safari (Mac) | Chrome Android | iPhone/iPad |
|---|---|---|---|---|---|
| [Gravador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/) (Web Serial) | não testado | não testado (Web Serial a partir do Firefox 151) | ✘ (sem Web Serial) | não testado (com cabo OTG) | ✘ |
| [Configurador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/) (WebHID) | não testado | ✘ (sem WebHID) | ✘ (sem WebHID) | ✘ (sem WebHID) | ✘ |
| Página do Wi-Fi (no próprio controle) | não testado | não testado | não testado | não testado | não testado |

Onde não há WebHID, use a página do Wi-Fi: ela funciona em qualquer navegador, inclusive no celular.

## Roteiro de teste em hardware

Siga na ordem. Anote o resultado de cada passo. Leve uns 30 minutos por sistema.

### Preparação

1. Grave o firmware ([uso.md](uso.md#atualizar-o-firmware)) e anote a versão (log da porta `UART`, configurador ou página do Wi-Fi).
2. Tenha à mão: um cabo USB-C com dados, um hub USB (de preferência sem fonte própria) e um PC com Linux ou Windows para os passos de enumeração.
3. No Linux, deixe `dmesg -w` aberto num terminal. No Windows, deixe o Gerenciador de Dispositivos aberto.

### 1. Boot e enumeração

1. **Dupla enumeração da ROM.** Ligue o cabo na porta `USB` (a nativa). No ESP32-S3, a ROM pode aparecer por um instante como "USB JTAG/serial debug unit" (303A:1001) antes de o firmware assumir a porta. Anote:
   - se o dispositivo da ROM aparece;
   - quanto tempo passa até o controle aparecer;
   - se o sistema ou o console estranha a troca (erro, aviso de dispositivo desconhecido, controle que não aparece).
2. Repita 10 vezes, desconectando e conectando. Anote quantas vezes o controle **não** apareceu.
3. Repita os passos 1 e 2 **com o hub** no meio.

### 2. Reinício pelo firmware (`esp_restart`)

O firmware desconecta do USB e espera 100 ms antes de reiniciar. Teste com cabo direto e com hub:

1. Pelo configurador, troque o modo USB e salve (isso reinicia o controle). O host tem de ver o controle sair e voltar no modo novo.
2. Pelo menu do OLED, troque o modo USB e saia do menu.
3. Pelo configurador, use *Atualizar firmware* e confirme no controle (segure `S2` 2 s): a ROM tem de aparecer como porta serial.
4. Anote, para cada caso: o controle voltou sozinho? Precisou desconectar o cabo? Apareceu um dispositivo "fantasma"?

### 3. Estado depois de reconectar

1. Segure um botão de ataque e desconecte e reconecte o cabo (ou reinicie o host). Solte o botão. O jogo não pode ficar com o botão "preso".
2. Coloque o PC em suspensão com o controle ligado. Aperte um botão: anote se o PC acorda (remote wakeup).
3. Ao voltar da suspensão, segure um botão: ele tem de aparecer no testador.

### 4. Botões e modos

Em cada modo e sistema, com um testador (no Windows, `Win+R` → `joy.cpl`; no Linux, `evtest` ou `jstest-gtk`; no navegador, o teste do configurador):

1. Aperte os 17 botões, um de cada vez. Anote os que faltam ou saem trocados.
2. Direções no D-pad, no analógico esquerdo e no direito (`S1` + `←`/`↓`/`→` ao conectar).
3. SOCD: Esquerda + Direita e Cima + Baixo, em cada modo SOCD.
4. `A1` (Home/Guide/PS) sozinho. No PS3, confira se o botão PS abre o menu do console.
5. No Switch, Capture: `S1` + `S2` + `R3`.
6. Modo teclado: abra um editor de texto e confira a tabela de teclas de [uso.md](uso.md#modo-teclado).

### 5. Trava (modo torneio)

1. Ligue a trava. Confira que `S1`, `S2` e `A1` não chegam ao jogo.
2. Tente trocar o SOCD pelo atalho: não pode mudar.
3. Desconecte e conecte segurando `S2`: o controle **não** pode entrar no modo Wi-Fi. Segurando `S2` + `←`, o SOCD não pode mudar.
4. Desconecte e conecte segurando `B2`: o modo USB **muda** (troca de modo vale com a trava).
5. No configurador, tente desligar a trava ou usar *Atualizar firmware*: a página tem de recusar.
6. Segure `S1` + `S2` + `A1` por 2 s: a trava desliga.

### 6. Modo seguro e confirmação física

1. Pelo configurador, peça *Padrão de fábrica* e não toque no controle: depois de 10 s, nada pode mudar. Os botões segurados nesse tempo não podem chegar ao jogo.
2. Peça de novo e segure `S2` por 2 s: o controle volta ao padrão e a página reconecta.
3. Anote o LED (branco piscando rápido durante a espera) e o OLED.

O modo seguro (3 travamentos seguidos) é difícil de provocar de propósito. Se ele aparecer, anote o motivo do reset que o log da porta `UART` mostra.

### 7. Latência (opcional)

Siga [latencia.md](latencia.md). Publique aperto e soltura separados.

## Como relatar

Abra uma issue com o formulário **"Relato de hardware"** no GitHub. Ele pede:
- a versão do firmware e o modo USB;
- a placa (YD-ESP32-S3 ou outra, e a memória: N8R2, N8R8, N16R8);
- o sistema ou o console, com a versão;
- cabo direto ou hub (e qual);
- o resultado de cada passo do roteiro.

Com o relato, a célula da matriz muda para ✔, ⚠ ou ✘, com um link para a issue.

## Fontes

- [FAQ de compatibilidade do GP2040-CE](https://gp2040-ce.info/faq/faq-console-compatibility/)
- [Guia de controles do Pokémon Automation](https://pokemonautomation.github.io/SetupGuide/ControllerGuide.html) (Switch e HORIPAD)
- [Web Serial no Firefox (Mozilla Hacks, maio de 2026)](https://hacks.mozilla.org/2026/05/web-serial-support-in-firefox)
