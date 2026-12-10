# Compatibilidade

**Nada nesta página foi testado ainda.** O firmware compila e a lógica tem testes no PC, mas ninguém montou a placa. Todas as células começam como "não testado". Elas só mudam com um relato de teste real (veja [como relatar](#como-relatar)).

Legenda: **não testado** · ✔ funciona · ⚠ funciona com ressalva (explicar na nota) · ✘ não funciona · — não se aplica

## Modos USB

| Valor | Modo | Como escolher | VID:PID | LED | Observação |
|---|---|---|---|---|---|
| 0 | HID / DirectInput | `B3` ao conectar (padrão) | 303A:1001 | azul | ID provisório, o mesmo do USB-Serial/JTAG da ROM do ESP32-S3. O pedido de um PID próprio à Espressif está preparado, ainda não enviado ([pedido-pid.md](pedido-pid.md)). No PS3, responde ao pedido de feature 0x0300 que libera o botão PS |
| 1 | XInput | `B2` ao conectar | 045E:028E | ciano | ID do controle de Xbox 360, como o GP2040-CE. Opção **XInput completo** (4 interfaces) para adaptadores |
| 2 | Nintendo Switch | `B1` ao conectar | 0F0D:0092 | amarelo | ID do HORIPAD com fio, como o GP2040-CE |
| 3 | Teclado (6KRO, boot) | `R2` ao conectar | 303A:1001 | magenta | O mesmo ID provisório do HID, com outro número de série (termina em `K`), para o Windows não confundir os dois. Mapa fixo do GP2040-CE, ver [uso.md](uso.md#modo-teclado) |
| 4 | Astro City Mini | configurador, menu ou Wi-Fi | 0CA3:0027 | branco fraco | Mini console da SEGA |
| 5 | Egret II Mini | configurador, menu ou Wi-Fi | 0AE4:0702 | branco fraco | Mini console da TAITO |
| 6 | NEOGEO mini | configurador, menu ou Wi-Fi | 20BC:5500 | branco fraco | |
| 7 | Mega Drive Mini | configurador, menu ou Wi-Fi | 0CA3:0024 | branco fraco | |
| 8 | PC Engine mini | configurador, menu ou Wi-Fi | 0F0D:0138 | branco fraco | |
| 9 | PlayStation Classic | configurador, menu ou Wi-Fi | 054C:0CDA | branco fraco | |
| 10 | XInput composto (XInput + configurador) | só num firmware compilado com `-D LV_XINPUT_COMPOSITO` | 1209:0001 (PID de teste do pid.codes) | ciano | Desligado no firmware publicado: sem a flag, a validação recusa o valor. Com a flag, XInput na interface 0 e o HID de configuração na 1 (descritor MS OS 1.0, compatible ID `XUSB10`). Nunca testado no Windows. Estatísticas, histórico e diagnóstico seguem o canal de configuração; o configurador mostra a configuração mas não salva (aviso de build experimental). Só deve ser ligado com um PID próprio ([pedido-pid.md](pedido-pid.md#pid-pelo-pidcodes-vid-1209)) |

Os modos 4 a 9 imitam o controle original de cada mini console, com o ID e o relatório dele (a partir dos descritores do GP2040-CE, licença MIT). Não têm combo de boot: escolha pelo configurador, pelo menu do OLED ou pela página do Wi-Fi. Por que usamos IDs de outras empresas: [pedido-pid.md](pedido-pid.md#ids-de-terceiros).

O configurador por cabo (WebHID) só enxerga o controle no modo HID. Nos outros modos, use a página do Wi-Fi ou volte ao HID com `B3`.

## Matriz

| Sistema ou console | HID | XInput | Switch | Teclado | Polling medido | Notas |
|---|---|---|---|---|---|---|
| Windows 10/11 | não testado | não testado | — | não testado | não medido | XInput deve funcionar sem driver |
| Linux (desktop) | não testado | não testado | não testado | não testado | não medido | WebHID precisa da regra udev ([uso.md](uso.md#configurar-pelo-navegador-webhid)). O driver `xpad` só liga o XInput de VIDs da lista dele: 045E está, 303A não, 1209 está |
| Steam e Steam Deck | não testado | não testado | não testado | não testado | não medido | **Use XInput**, ou Switch para o layout Nintendo. O SDL reconhece 045E:028E como Xbox 360 e 0F0D:0092 como controle de Switch só de entrada; o HID (303A) não tem mapeamento no SDL. No Switch, o Steam pode trocar A/B e X/Y ("Use Nintendo button layout") |
| Android | não testado | não testado | não testado | não testado | não medido | **Use XInput primeiro**: o Android tem keylayout próprio para 045E:028E. O 0F0D:0092 cai no `Generic.kl`. Para kernels sem `xpad`, use o HID com o layout "Android/Linux" (com o padrão PS3/DInput, R3 vira START e L3 vira SELECT) |
| macOS | não testado | — | não testado | não testado | não medido | O macOS com Apple Silicon pode limitar o polling a 500 Hz ([latencia.md](latencia.md)) |
| MiSTer | não testado | não testado | — | não testado | não medido | Teste o XInput primeiro. Ver [nota do MiSTer](#mister) |
| Nintendo Switch | — | — | não testado | — | não medido | Capture: `S1` + `S2` + `R3` |
| Nintendo Switch 2 | — | — | não testado | — | não medido | Depende de o Switch 2 aceitar o HORIPAD 0F0D:0092. Teste também com "Comunicação com fio do Pro Controller" ligada e desligada |
| PlayStation 3 | não testado | — | — | — | não medido | Botão PS (`A1`): o firmware responde ao pedido de feature 0x0300 que o PS3 faz a controles HID genéricos. Testar em especial |
| PlayStation 4/5 | — | — | — | — | — | Sem modo próprio: use um conversor ([abaixo](#ps4ps5-por-conversor)) |
| Adaptadores (Brook Wingman, Mayflash e similares) | não testado | não testado | não testado | — | — | Anotar o modelo e a versão do adaptador. Para adaptadores, ligue o **XInput completo** |

### Mini consoles

| Console | Modo | Resultado |
|---|---|---|
| Astro City Mini | 4 | não testado |
| Egret II Mini | 5 | não testado |
| NEOGEO mini | 6 | não testado |
| Mega Drive Mini | 7 | não testado |
| PC Engine mini | 8 | não testado |
| PlayStation Classic | 9 | não testado |

### PS4/PS5 por conversor

O firmware não tem modo PS4 nem PS5, e não vai ter dongle interno (motivos em [torneio.md](torneio.md#ps4ps5-e-conversores)). Os eventos grandes de 2026 e 2027 rodam em PS5 e só aceitam conversor **Brook**.

| Conversor | Modo do controle | Resultado | Notas |
|---|---|---|---|
| Brook Wingman FGC 2 | XInput (`B2`) | não testado | **Prioridade 1 da matriz.** Turbo, macro e remapeamento do conversor desligados. Anote a versão de firmware do Wingman e se o SOCD continua certo pelo conversor |
| Brook Wingman FGC 2 | HID (`B3`) | não testado | Só se o XInput não funcionar |

Não prometa compatibilidade com PS4/PS5 antes de um relato com o Wingman.

### MiSTer

O controle já pede polling de 1 ms (`bInterval = 1`). Se o seu MiSTer usa `jspoll`, mantenha `usbcore.autosuspend=-1 usbhid.jspoll=1 xpad.cpoll=1` na linha do kernel e confira com `systool -m usbhid -av` que os valores pegaram. Teste o XInput primeiro. Nada disso foi testado com este controle.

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
4. **Hub sem fonte e celular/tablet.** O controle declara 500 mA no descritor (`bMaxPower`). Um hub alimentado só pelo barramento dá 100 mA por porta e pode recusar o controle; iPad e Android com cabo OTG podem dizer "acessório usa muita energia". Teste num hub sem fonte, num iPad (USB-C) e num Android com OTG, e anote o que aparece. O valor só muda depois de medir a corrente real (passo 8).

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
7. **Steam e Steam Deck.** Em XInput e em Switch, abra *Configurações → Controle* e anote o nome com que o Steam identifica o controle e se os botões batem. No Switch, teste com "Use Nintendo button layout" ligado e desligado.
8. **Android.** Com `adb shell getevent -lp`, anote o nome, o VID:PID e os códigos de cada botão, em XInput e em HID (layout "Android/Linux").
9. **Switch 2.** No HORIPAD (modo Switch), teste com *Comunicação com fio do Pro Controller* ligada e desligada, no console e no dock.
10. **Mini consoles** (modos 4 a 9). Escolha o modo pelo configurador ou pelo Wi-Fi, ligue no console e confira os botões e o menu do console.
11. **XInput no PC.** O número do jogador aparece no OLED (`P1` a `P4`) e o LED pisca N vezes quando o Windows avisa. Teste com dois controles ligados.
12. **XInput completo** (4 interfaces). Ligue a opção, confira no `joy.cpl` e com um adaptador (Brook, Mayflash). Anote se o adaptador reconhece com e sem a opção.
13. **PS4/PS5 pelo Brook Wingman FGC 2** (prioridade). Controle em XInput, turbo/macro/remapeamento do conversor desligados. Confira os 17 botões, o SOCD e o botão PS no jogo.

### 5. Trava (modo torneio)

1. Ligue a trava. Confira que `S1`, `S2` e `A1` não chegam ao jogo.
2. Tente trocar o SOCD pelo atalho: não pode mudar.
3. Desconecte e conecte segurando `S2`: o controle **não** pode entrar no modo Wi-Fi. Segurando `S2` + `←`, o SOCD não pode mudar.
4. Desconecte e conecte segurando `B2` por menos de 1,5 s: o modo **não** muda. Repita segurando por mais de 1,5 s: o LED pisca ciano enquanto conta e o modo USB muda.
5. No configurador, tente desligar a trava ou usar *Atualizar firmware*: a página tem de recusar.
6. Segure `S1` + `S2` + `A1` por 2 s: a trava desliga.
7. **Chave LOCK** (se instalada no `IO21`): com a chave fechada, o atalho de 2 s **não** destrava e o configurador mostra "trava pela chave". Abra a chave e destrave pelo atalho.
8. **Piscadas.** Segure `S1` + `A1` por 2 s, com e sem a trava: o LED pisca o SOCD e o perfil ([uso.md](uso.md#estado-sem-display-piscadas)). Com um buzzer, os bipes só tocam com a trava desligada.

### 6. Modo seguro e confirmação física

1. Pelo configurador, peça *Padrão de fábrica* e não toque no controle: depois de 10 s, nada pode mudar. Os botões segurados nesse tempo não podem chegar ao jogo.
2. Peça de novo e segure `S2` por 2 s: o controle volta ao padrão e a página reconecta.
3. Anote o LED (branco piscando rápido durante a espera) e o OLED.

O modo seguro (3 travamentos seguidos) é difícil de provocar de propósito. Se ele aparecer, anote o motivo do reset que o log da porta `UART` mostra.

### 7. Latência e polling (opcional)

Siga [latencia.md](latencia.md). Publique aperto e soltura separados. Para a coluna "Polling medido" da matriz, ligue a medição contínua no configurador e anote os pollings por segundo e o p99 do intervalo em cada sistema (Windows, Linux, macOS, Switch). Com o "teste de polling" ligado, ferramentas de terceiros (evhz, Gamepadla) também medem a taxa ([latencia.md](latencia.md#teste-de-polling-para-ferramentas-de-terceiros)).

### 8. Energia e Wi-Fi

1. **Corrente.** Com um medidor USB em série, anote a corrente em jogo (sem Wi-Fi), com o OLED ligado e desligado, e no modo Wi-Fi com a página aberta. O controle declara 500 mA; o valor só muda com essa medição.
2. **Brownout no Wi-Fi.** O rádio sobe com a potência reduzida a 8,5 dBm. Entre no modo Wi-Fi por um hub sem fonte e pela extensão USB-C de painel (se usar). Abra a página e deixe 5 minutos. Anote se o controle reinicia; o motivo do reset aparece no log da porta `UART`.
3. **Alcance.** Anote o sinal (RSSI) do Wi-Fi no celular a 1 m e a 3 m, com e sem a chapa de lastro e os ímãs no case.
4. **Wi-Fi desativado.** Ligue o ajuste: `S2` ao conectar não pode subir a rede, e o OLED mostra `SEM RADIO`.

### 9. Robustez

1. **Entrada presa.** Ligue o controle com um botão segurado (sem ser combo) e mantenha: o aviso de entrada presa tem de aparecer no OLED, no configurador e na página do Wi-Fi.
2. **Combo de boot sem soltar.** Ligue segurando `S2` + `←` e não solte por mais de 5 s: o SOCD **não** pode mudar.
3. **Gravação adiada.** Troque o perfil pelo atalho e continue apertando botões: a gravação só acontece 1,5 s depois de tudo solto. O jogo não pode engasgar.
4. **Cópia da configuração.** Mude algo, salve e reinicie. Depois, pelo gravador, apague só a NVS (0x9000–0xDFFF) e ligue: o controle restaura a configuração da cópia e o configurador mostra "configuração restaurada".
5. **Autoteste de curtos.** Rode pelo configurador ou pela página do Wi-Fi (com a trava desligada), com a fiação completa. Ele não pode apontar curto. Depois encoste de propósito dois fios de **sinal** um no outro (nunca num borne de `3.3V` ou `5V`) e rode de novo: o teste tem de achar o par.
6. **Relatório de travamento.** Se o controle travar sozinho alguma vez, o configurador mostra o resumo do core dump. Copie e anexe na issue antes de apagar.

## Como relatar

O jeito mais curto: no [configurador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/), conectado em modo HID, use **Copiar diagnóstico** (versão, build id, `elf_sha256`, modo, polling e diagnóstico num texto só) e **Relatar no GitHub**, que abre o formulário já preenchido em outra aba. Revise antes de enviar.

Ou abra a issue à mão com o formulário **"Relato de hardware"** no GitHub. Ele pede:
- a versão do firmware e o modo USB;
- a placa (YD-ESP32-S3 ou outra, e a memória: N8R2, N8R8, N16R8);
- o sistema ou o console, com a versão;
- cabo direto ou hub (e qual);
- o resultado de cada passo do roteiro;
- o build id e o `elf_sha256` (configurador, tela *Sobre* ou página do Wi-Fi).

Com o relato, a célula da matriz muda para ✔, ⚠ ou ✘, com um link para a issue.

## Fontes

- [FAQ de compatibilidade do GP2040-CE](https://gp2040-ce.info/faq/faq-console-compatibility/)
- [Guia de controles do Pokémon Automation](https://pokemonautomation.github.io/SetupGuide/ControllerGuide.html) (Switch e HORIPAD)
- [Web Serial no Firefox (Mozilla Hacks, maio de 2026)](https://hacks.mozilla.org/2026/05/web-serial-support-in-firefox)
- [Driver xpad do Linux](https://github.com/torvalds/linux/blob/master/drivers/input/joystick/xpad.c) (lista `XPAD_XBOX360_VENDOR`, que inclui 0x1209)
- [Lista de controles do SDL](https://github.com/libsdl-org/SDL/blob/main/src/joystick/controller_list.h)
- [Keylayouts do Android](https://android.googlesource.com/platform/frameworks/base/+/refs/heads/main/data/keyboards/)
- [Brook Wingman FGC 2](https://www.brookaccessory.com/products/wingmanfgc2/index.html) e [FAQ](https://www.brookaccessory.com/faq/Wingman_FGC_2/)
- [MiSTer: polling e autosuspend](https://www.misterfpga.org/viewtopic.php?p=33853)
