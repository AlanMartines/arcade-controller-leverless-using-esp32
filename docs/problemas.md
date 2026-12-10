# Solução de problemas

Procure pelo sintoma. Cada item diz a causa provável e os passos, do mais simples ao mais trabalhoso. Nada disto foi testado numa placa real ainda: são as causas que o código e a montagem permitem prever. Se nada resolver, abra uma issue com o formulário **"Bug"** e diga quais passos você já fez.

Atalhos: [não aparece](#o-controle-não-aparece-no-pc-ou-no-console) · [botão fantasma ou morto](#botão-fantasma-preso-ou-morto) · [L3/R3 no Android](#l3-e-r3-trocados-com-select-e-start-no-android) · [SOCD ou perfil mudou](#o-socd-ou-o-perfil-mudou-sozinho) · [configurador](#o-configurador-não-conecta) · [configuração perdida](#a-configuração-sumiu) · [gravador](#o-gravador-não-acha-a-porta) · [Wi-Fi](#a-rede-wi-fi-não-aparece-ou-a-página-não-abre) · [LED](#o-que-o-led-quer-dizer) · [console](#funciona-no-pc-mas-não-no-console) · [travou](#o-controle-travou-ou-reiniciou-sozinho)

## O controle não aparece no PC ou no console

**LED na cor do modo, piscando devagar (1 vez por segundo):** o controle ligou, mas o host ainda não o reconheceu.

1. **Porta certa da DevKit.** O cabo do controle vai na porta `USB` (a nativa). A porta `UART`/`COM` serve só para gravar e ver o log ([wiring.md](wiring.md#portas-usb-da-devkit)). Com a carrier v2, use o USB-C da carrier e deixe a porta `USB` da DevKit livre.
2. **Cabo com dados.** Muitos cabos USB-C só carregam. Teste o cabo com um celular no PC.
3. **Sem hub.** Ligue direto no PC. Hubs sem fonte podem recusar o controle, que declara 500 mA.
4. **Modo certo.** O console pode exigir outro modo: Switch → `B1`; Xbox 360/PC → `B2`; HID → `B3`. Segure o botão ao conectar ([uso.md](uso.md#modos-usb)). Com a trava ligada, segure por 1,5 s. Se o LED continua piscando devagar na cor do modo depois de uns 5 s (com o display, aparece `SEM USB` depois de 3 s), o host não configurou o controle: cabo só de carga ou modo que o host não aceita (por exemplo, um controle em XInput ligado num Switch). Confira o cabo e troque o modo. O controle não distingue os dois casos, nem percebe um host que configurou mas não lê.
5. **Linux:** `dmesg -w` mostra se o dispositivo enumerou e com qual VID:PID.
6. **LED apagado:** a placa não está recebendo energia, o LED da sua DevKit fica em outro GPIO (38 em vez de 48, [pinout.md](pinout.md#extras-opcionais)) ou, na YD-ESP32-S3, a ponte de solda `RGB` perto do LED está aberta (há relatos; [montagem.md](montagem.md#3-gravar-o-firmware-antes-de-fechar)). Se o PC reconhece o controle, a gravação deu certo: o problema é só o LED.

## Botão fantasma, preso ou morto

**Fantasma** (aperto que ninguém fez):
1. Abra a telemetria (configurador, página do Wi-Fi ou menu do OLED) e faça o [teste de fantasma](wiring.md#contra-ruído-botões-fantasma).
2. Divida o GND em 2 ou 3 ramos e trance os fios longos.
3. Só depois ligue a "confirmação de leitura" do debounce ([uso.md](uso.md#outras-opções-do-perfil)).

**Preso** (o jogo vê o botão sempre apertado, ou aparece o aviso de **entrada presa**):
1. O aviso traz o nome do botão e o GPIO ([uso.md](uso.md#entrada-presa)). Desligue o fio de sinal desse borne: se o aviso some, o problema está no fio ou no botão.
2. Causa comum: o fio de sinal encosta no GND (descascado demais, terminal torto) ou o microswitch travou.
3. Rode o **autoteste de curtos** ([uso.md](uso.md#autoteste-de-curtos)) para achar dois fios de sinal encostados.

**Morto** (um botão não faz nada):
1. Confira o borne na tabela de [wiring.md](wiring.md#tabela-de-ligação) e o GND do ramo.
2. Reaperte o parafuso do borne. Ponta estanhada afrouxa com o tempo: troque por ponteira ([wiring.md](wiring.md#passo-a-passo)).
3. Teste o botão com o multímetro em continuidade.
4. Confira o remapeamento: o botão pode estar mandando outro destino. *Padrão* no remapeamento volta ao original.

**Funciona, mas sai trocado:** corrija a fiação, use o remapeamento ou a orientação (alavanca girada).

## L3 e R3 trocados com Select e Start no Android

Com o layout HID padrão (PS3/DInput), o Android lê `R3` como START e `L3` como SELECT. Use o modo **XInput** (`B2` ao conectar), que o Android reconhece direto, ou mude o **Layout HID** para "Android/Linux" ([uso.md](uso.md#outras-opções-do-perfil)).

## O SOCD ou o perfil mudou sozinho

1. **Atalho sem querer.** `S1` + `S2` + uma direção troca o SOCD; `S1` + `S2` + `B1`..`B4` troca o perfil. Em torneio, ligue a [trava](uso.md#trava-modo-torneio).
2. **Combo de boot.** Um dedo em `S2` + direção ao conectar troca o SOCD (só sem a trava e só se você soltar em até 5 s).
3. **Perfil com outro SOCD.** Cada perfil tem o seu. Confira o perfil ativo (OLED, configurador ou [piscadas](uso.md#estado-sem-display-piscadas): segure `S1` + `A1` por 2 s).
4. **Modo Switch:** o Bypass vale como Neutro na saída, de propósito.

## O configurador não conecta

1. **Navegador:** só Chrome ou Edge no computador. Firefox, Safari, iPhone e Android não têm WebHID: use a [página do Wi-Fi](uso.md#pelo-wi-fi-celular-ou-computador).
2. **Modo HID.** Nos outros modos o configurador não enxerga o controle. Segure `B3` ao conectar.
3. **Linux:** crie a regra udev e reconecte ([uso.md](uso.md#configurar-pelo-navegador-webhid)).
4. **Outra aba ou programa** com o controle aberto (outra aba do configurador, Steam com "suporte a configuração de controle genérico"). Feche e tente de novo.
5. *Esquecer este controle* e *Conectar* de novo refaz a permissão do navegador.

## A configuração sumiu

1. **Modo seguro** (LED alternando vermelho e azul): a configuração salva não é apagada, só não é usada. Desconecte e conecte de novo ([uso.md](uso.md#modo-seguro)).
2. **Gravou o `*-merged.bin` em 0x0, ou apagou a flash pelo gravador?** Os dois voltam tudo ao padrão de fábrica: configuração, cópia de segurança e senha do Wi-Fi ([uso.md](uso.md#pela-porta-uart-sempre-funciona)). Importe o backup `leverless-backup.json` pelo configurador.
3. **Mudou e desligou logo?** A gravação é adiada até 1,5 s sem botão apertado ([uso.md](uso.md#onde-a-configuração-fica)). Desligar o cabo antes disso perde a última mudança.
4. **"Configuração restaurada"** no configurador: a área principal (NVS) sumiu e o controle usou a cópia de segurança, que pode ser **mais nova** que o seu backup em arquivo. Confira os ajustes (inclusive a trava e o modo USB) e salve. Só importe um `.json` antigo por cima se a cópia restaurada estiver errada. A senha do Wi-Fi não entra na cópia: ela volta ao padrão.

## O gravador não acha a porta

1. Use a porta **`UART`/`COM`** da DevKit (ou a `USB`, depois de *Atualizar firmware* no configurador).
2. Navegador: Chrome ou Edge no computador; Firefox a partir da 151; Chrome no Android com OTG. iPhone e iPad não gravam.
3. **Windows:** a porta `UART` usa um chip USB-serial (CH343 ou CP2102, conforme a placa). Se não aparecer no Gerenciador de Dispositivos, instale o driver do fabricante do chip.
4. **Linux:** seu usuário precisa estar no grupo `dialout` (ou `uucp`, conforme a distribuição). Saia e entre de novo depois.
5. A placa não entra em modo de gravação: segure **BOOT** e aperte **RST**, solte BOOT e tente de novo.

## A rede Wi-Fi não aparece ou a página não abre

1. **Combo certo:** segure só `S2` ao conectar o cabo e solte em até 5 s. O LED fica branco piscando devagar. Se o `S2` continuar apertado (botão preso), o controle segue no modo normal e mostra o aviso de [entrada presa](uso.md#entrada-presa).
2. **Trava ligada ou Wi-Fi desativado:** o combo é ignorado. O OLED mostra `SEM RADIO` no segundo caso. Desligue pelo configurador por cabo.
3. **Modo seguro:** sem Wi-Fi.
4. **Senha:** com display, a senha aparece na tela (`(A ESCOLHIDA)` se você já trocou pela página); sem display, a padrão é `leverless`. Depois de trocar a senha pela página, a rede cai e volta com a senha nova: conecte de novo. Esqueceu? O padrão de fábrica apaga ([uso.md](uso.md#pelo-wi-fi-celular-ou-computador)).
5. **A página não abre sozinha:** acesse **http://192.168.4.1**. Desligue os dados móveis se o celular insistir em usar a internet.
6. **A página cai longe do controle:** o rádio usa pouca potência de propósito. Chegue o celular mais perto.
7. **O controle reinicia no modo Wi-Fi:** porta USB fraca ou cabo longo. Ligue direto no PC ou num carregador bom.

## O que o LED quer dizer

A tabela completa está em [uso.md](uso.md#led-de-status). Os casos que mais confundem:

| LED | Quer dizer | O que fazer |
|---|---|---|
| Cor do modo piscando devagar | O host ainda não reconheceu o controle | [Não aparece](#o-controle-não-aparece-no-pc-ou-no-console) |
| Vermelho e azul alternando | Modo seguro (3 travamentos seguidos) | Desconecte e conecte; se voltar, veja [travou](#o-controle-travou-ou-reiniciou-sozinho) |
| Branco piscando rápido | Esperando você segurar `S2` por 2 s | Segure `S2`, ou espere 10 s para cancelar |
| 3 piscadas magenta ao ligar | SOCD Bypass ativo | Troque o SOCD se não for de propósito |
| Piscadas na cor do modo e depois brancas | SOCD e perfil ([tabela](uso.md#estado-sem-display-piscadas)) | Nada: é informativo |
| Depois delas, 6 piscadas brancas rápidas | O perfil ativo está fora da regra do jogo-alvo | Confira os avisos no configurador ou no OLED |
| Cor do modo com uma piscada curta a cada 2 s | Trava ligada | Nada; para destravar, segure `S1` + `S2` + `A1` por 2 s |

## Funciona no PC, mas não no console

- **PS4/PS5:** não há modo próprio. Use um conversor Brook em XInput ([torneio.md](torneio.md#ps4ps5-e-conversores)).
- **PS3:** modo HID. Se o botão PS não abrir o menu, relate ([compatibilidade.md](compatibilidade.md#como-relatar)).
- **Switch e Switch 2:** modo Switch (`B1`). No Switch 2, teste a opção *Comunicação com fio do Pro Controller*.
- **Mini consoles:** escolha o modo do console pelo configurador ou pelo Wi-Fi (não há combo).
- **Steam/Steam Deck:** prefira XInput ou Switch; o HID não tem mapeamento no Steam.
- **Adaptadores:** XInput com a opção *XInput completo* ligada.

## O controle travou ou reiniciou sozinho

1. Abra o configurador (modo HID): se houver um **relatório de travamento**, clique em *Copiar* e cole na issue, com a versão, o build id e o `elf_sha256` ([uso.md](uso.md#estatísticas-diagnóstico-e-testes)). Só depois apague o relatório.
2. Ligue o cabo também na porta `UART` e abra um monitor serial a 115200: o log mostra o motivo do reset (watchdog, queda de energia, travamento).
3. **Queda de energia (brownout):** cabo longo, hub sem fonte ou porta fraca, principalmente no modo Wi-Fi. Troque o cabo ou a porta. Com a carrier v2, o 5 V da DevKit passa ainda pelo fusível F1 e pelo diodo SS14, que somam uma queda de tensão: numa porta que já entrega pouco (4,4 V num hub, por exemplo), o Wi-Fi pode derrubar a placa. Três reinícios seguidos levam ao modo seguro, que parece defeito de firmware mas é energia. Ligue direto no PC, com cabo curto. As contas da queda estão no [orçamento do 5V](../hardware/README.md#orçamento-do-5v-a-p363) da carrier.
4. **Modo seguro que sempre volta:** a configuração gravada pode ser a causa. Use *Padrão de fábrica* no configurador e segure `S2` por 2 s ([uso.md](uso.md#modo-seguro)).

## Ainda não resolveu

Abra uma issue com o formulário **"Bug"** no GitHub. Mande a versão e o build id, o modo USB, o sistema ou console, a placa (YD-ESP32-S3 ou outra), o que o LED faz e os passos desta página que você já tentou.
