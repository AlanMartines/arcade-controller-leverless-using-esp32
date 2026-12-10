# Manual de uso

Como usar o controle depois de montado e gravado: modos, atalhos, trava, menu do OLED, Wi-Fi e atualização.

> **Ainda sem teste em hardware.** Tudo aqui foi compilado e a lógica foi testada no PC, mas nada rodou numa placa real. Se algo não funcionar como descrito, abra uma issue ([compatibilidade.md](compatibilidade.md#como-relatar)).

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

O modo escolhido fica salvo: da próxima vez, o controle sobe nele sem precisar segurar nada.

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
| `B3` / `B2` / `B1` / `R2` | Modo HID / XInput / Switch / teclado | Vale |
| `S1` + `←` / `↓` / `→` | Direções no D-pad (padrão) / analógico esquerdo / analógico direito | **Ignorado** |
| `S2` + `←` | SOCD Neutro (padrão) | **Ignorado** |
| `S2` + `↑` | SOCD Cima prioritário | **Ignorado** |
| `S2` + `→` | SOCD Última vence | **Ignorado** |
| `S2` + `↓` | SOCD Primeira vence | **Ignorado** |
| `S2` + `A1` | SOCD Bypass (sem limpeza) | **Ignorado** |
| `S2` sozinho | Modo configuração por Wi-Fi ([abaixo](#pelo-wi-fi-celular-ou-computador)) | **Ignorado** |
| `S1` + `S2` + `A1` | Volta tudo ao padrão de fábrica, inclusive a senha do Wi-Fi | **Ignorado** |

Com a trava ligada, só os combos de modo USB valem.

Qual modo SOCD usar em cada torneio: [torneio.md](torneio.md).

## Atalhos com o controle ligado

Segure **`S1` (Select) + `S2` (Start)** e aperte:

| Botão | Efeito |
|---|---|
| `←` / `↑` / `→` / `↓` | SOCD Neutro / Cima prioritário / Última vence / Primeira vence |
| `B1` / `B2` / `B3` / `B4` | Perfil 1 / 2 / 3 / 4 |
| `R1` | Próximo modo das direções (D-pad → analógico esq. → analógico dir.) |
| `A1` (Home) | Liga a trava (modo torneio) |
| `R3` | Capture (só no modo Switch) |

- Enquanto `S1` + `S2` estão segurados, o controle não envia nada ao jogo. Cada botão usado no atalho só volta a valer depois de solto.
- A mudança é salva na flash quando você solta `S1` ou `S2`.
- Com o display, a mudança aparece em letras grandes por um instante.
- **Com a trava ligada, nenhum atalho funciona.**

## Trava (modo torneio)

A trava protege a partida contra mudanças sem querer. Com ela ligada:

- `S1`, `S2` e `A1` não chegam ao jogo (nada de pausar sem querer);
- os atalhos com `S1` + `S2` não fazem nada;
- os combos de boot são ignorados, menos os de modo USB (`B3`, `B2`, `B1`, `R2`);
- o menu do OLED não abre;
- o configurador e a página do Wi-Fi não conseguem desligar a trava, reiniciar, trocar o modo USB, entrar no gravador nem voltar ao padrão de fábrica. O resto da configuração (SOCD, remapeamento etc.) continua editável por elas;
- *Sair* da página do Wi-Fi continua funcionando (só sai do modo Wi-Fi).

**Ligar:** `S1` + `S2` + `A1` (um aperto), pelo menu do OLED ou pelas páginas.
**Desligar:** segure `S1` + `S2` + `A1` por **2 segundos**. É o único jeito: as páginas e o menu não desligam a trava. Depois de ligar a trava pelo atalho, solte os três botões antes de começar a contar os 2 s.

Detalhes, regras por evento e o "teste do juiz": [torneio.md](torneio.md).

## Outras opções do perfil

Cada um dos 4 perfis tem: modo SOCD, modo das direções, remapeamento e 4 direções. Ajuste pelo configurador, pela página do Wi-Fi ou pelo menu do OLED.

- **Remapeamento:** cada botão físico pode virar outro botão do jogo, um para um. Dois botões no mesmo destino geram um aviso de conformidade (ver [torneio.md](torneio.md#validador-de-conformidade)).
- **4 direções:** para jogos antigos que não aceitam diagonal. A direção cardeal apertada por último vence; diagonal nunca sai.
Opções gerais (valem para todos os perfis):

- **Orientação:** giro de 0°, 90°, 180° ou 270°, com ou sem espelho (8 opções). Serve para alavanca montada de lado ou chicote com as cores trocadas: o que chega como ↑ passa a valer →, e assim por diante. É da montagem, por isso vale para os 4 perfis e para os atalhos.
- **Layout HID:** "PS3/DInput" (padrão) ou "Android/Linux". No Android, com o padrão, `R3` vira START e `L3` vira SELECT; o layout "Android/Linux" corrige isso.
- **Subtipo XInput:** gamepad (padrão) ou arcade stick. Alguns jogos de PC mostram ícones de stick com o segundo. Sem teste em hardware.
- **Debounce:** tempo em µs (padrão de 3 ms) e "confirmar leitura" (desligado por padrão), que lê o pino de novo ~30 µs depois antes de aceitar a mudança. Ligue só se aparecerem apertos fantasma ([wiring.md](wiring.md#contra-ruído-botões-fantasma)). Tempo 0 é só para sensores sem trepidação.

## LED de status

O LED RGB da DevKit não usa o par vermelho/verde, para quem tem daltonismo.

| LED | Significado |
|---|---|
| Azul | Modo HID |
| Ciano | Modo XInput |
| Amarelo | Modo Switch |
| Magenta | Modo teclado |
| Cor do modo, piscando devagar (1 vez por segundo) | Esperando o PC ou o console reconhecer o controle. Se não parar, o cabo pode ser só de carga |
| Branco | Atalho (`S1` + `S2`) ou menu em uso |
| Cor do modo com uma piscada curta a cada 2 s | Trava ligada |
| Branco piscando devagar | Modo configuração por Wi-Fi |
| Branco piscando rápido (5 vezes por segundo) | "Segure Start 2 s": o controle espera a confirmação de um comando do configurador ou da página do Wi-Fi ([abaixo](#pela-porta-usb-do-controle-sem-abrir-o-case)) |
| 3 piscadas em magenta ao ligar | Aviso: o SOCD Bypass está ativo |
| Vermelho e azul alternando | Modo seguro (abaixo) |

Quando dois estados valem ao mesmo tempo, vale o primeiro desta ordem: modo seguro, aviso de Bypass, "Segure Start 2 s", Wi-Fi, atalho/menu, esperando o USB, trava, cor do modo.

## Bypass e modo Switch

O Bypass manda direções opostas juntas ao jogo. Por isso:
- ao ligar com Bypass ativo, o LED pisca 3 vezes em magenta, o log avisa e o OLED mostra "BYPASS";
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

**Itens** (na ordem da tela):
- `PERFIL`, `SOCD`, `DIRECOES` (D-pad ou analógicos), `4 DIRECOES`, `ORIENTACAO` (0, 90, 180, 270 e os mesmos com espelho, `E 0` a `E 270`);
- `TRAVA` (só liga: o menu não abre com ela ligada), `MODO USB`, `LAYOUT HID`, `XINPUT` (subtipo);
- `DEBOUNCE` (tempo) e `CONFIRMA` (confirmação da leitura);
- `CONTRASTE`, `APAGA TELA` (minutos; `NUNCA` = 0, padrão 10) e `TELA` (layout: Leverless, Stick ou Histórico);
- `REMAPEAR`;
- `TELEMETRIA`: versão, leituras por segundo, intervalo do laço e, por botão, apertos e repiques (`←`/`→` passa de botão em botão, com o nome e o GPIO);
- `HISTORICO`: as últimas entradas em notação numérica (por exemplo, `236P`), com os milissegundos entre elas. O controle não sabe o frame do jogo: 1 frame ≈ 16,7 ms a 60 fps;
- `MODO WIFI` e `FABRICA` (os dois pedem confirmação) e `SAIR`.

Se o perfil ativo tem um aviso de conformidade, o topo do menu mostra `MENU !` e o texto curto (`DIR DUPLICADA`, `ATQ DUPLICADO`). A tela de jogo mostra o mesmo aviso na terceira linha.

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

1. **Segure `S2` (Start) sozinho enquanto conecta o cabo.** O controle entra no modo configuração. Neste modo **nada vai para o jogo**. Com a trava ligada, o combo é ignorado.
2. **Conecte o celular na rede `Leverless-XXXX`** (o final muda de placa para placa).
   - **Com display:** na primeira vez, o controle cria uma senha aleatória de 10 caracteres, grava e mostra na tela.
   - **Sem display:** a senha padrão é `leverless`.
3. **A página abre sozinha** na maioria dos celulares (como o login de Wi-Fi de hotel). Se não abrir, acesse **http://192.168.4.1**.
4. **Se a senha ainda for a padrão, a página pede para trocar antes de tudo.** Até trocar, ela só mostra o estado. Use 8 a 63 caracteres, sem acento.

A página segue o idioma do navegador (português ou inglês).

Na página:
- **Botões ao vivo:** o desenho acende o botão apertado e marca com um anel o que sairia para o jogo, depois do remapeamento, da trava e do SOCD.
- **Telemetria:** tempo ligado, temperatura do chip, leituras por segundo, intervalo do laço, memória livre e, por botão, apertos e **repiques**. Um botão com muitos repiques fica destacado: sinal de microswitch gasto ou terminal frouxo.
- **Configuração:** a mesma do configurador por cabo, com os avisos de conformidade.
- **Backup:** baixe o arquivo `leverless-backup.json`, ou use "Copiar backup" e guarde o texto. Para restaurar, cole o texto em "Colar backup" e clique em *Carregar o backup colado*: os valores vão para o formulário e só são gravados quando você salvar. Com a trava ligada, a trava e o modo USB do controle não mudam. O arquivo é o mesmo do configurador por cabo, e o backup antigo das versões 2.x também é aceito. Na janela de login de Wi-Fi do Android, baixar arquivo não funciona: a faixa no topo da página avisa para abrir http://192.168.4.1 no navegador.

Para sair, use *Sair* (funciona também com a trava ligada), desconecte o cabo ou deixe 10 minutos sem a página aberta. O controle reinicia no modo normal. O Wi-Fi **só existe nesse modo**; jogando, o rádio fica desligado.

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
3. Ajuste e salve. A página confere a gravação lendo tudo de volta. Também dá para exportar e importar o backup `leverless-backup.json` (o mesmo da página do Wi-Fi). Se o controle reconectar com alterações não salvas, elas continuam na página. *Esquecer este controle* tira a permissão dada ao navegador. Tudo fica salvo no controle: depois de configurado, ele funciona em qualquer PC ou console, sem a página.

**No Linux**, o sistema só deixa o root abrir dispositivos HID. Crie a regra uma vez e reconecte o controle:

```bash
echo 'SUBSYSTEM=="hidraw", ATTRS{idVendor}=="303a", TAG+="uaccess"' | sudo tee /etc/udev/rules.d/70-leverless.rules
sudo udevadm control --reload-rules && sudo udevadm trigger
```

A regra vale para todo dispositivo com o VID da Espressif. Quando o projeto tiver um PID próprio ([pedido-pid.md](pedido-pid.md)), ela vai ficar restrita ao controle.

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

**Cuidado com o `*-merged.bin` da release.** Ele é o binário único: gravado em 0x0, por qualquer ferramenta, **apaga a configuração**. Use-o só na primeira gravação ou para voltar tudo ao padrão. Para atualizar pelo `esptool`, use as partes da release, na pasta dos arquivos: `esptool --chip esp32s3 write-flash @leverless-esp32s3-vX.Y.Z-flash_args.txt`. Faça um backup antes, por garantia.
