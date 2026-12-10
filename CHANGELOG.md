# Changelog

Formato baseado em [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/). As versões seguem [SemVer](https://semver.org/lang/pt-BR/) e valem para o firmware ([firmware/VERSION](firmware/VERSION)).

## [Não lançado]

Nada desta versão foi testado em hardware: tudo compila e a lógica tem testes no PC.

### Adicionado
- **Trava = modo torneio.** Com a trava ligada, `S1`, `S2` e `A1` não chegam ao jogo, a camada de atalhos não faz nada e só os combos de boot de modo USB valem. O configurador e a página do Wi-Fi recusam desligar a trava, reiniciar, trocar o modo USB, entrar no gravador e voltar ao padrão de fábrica. Só desliga segurando `S1` + `S2` + `A1` por 2 s.
- **Validador de conformidade do perfil**: avisa quando o remapeamento põe dois botões na mesma direção (`DIRECAO_DUPLICADA`) ou no mesmo ataque (`ATAQUE_DUPLICADO`). Aparece no configurador, na página do Wi-Fi e no OLED. Só avisa.
- **Modo teclado** (6KRO, modo boot): segure `R2` ao conectar. Mapa fixo do GP2040-CE.
- **Modo 4 direções**, por perfil: a cardeal mais recente vence, diagonal nunca sai.
- **Orientação com espelho**: 8 opções (giro de 0/90/180/270°, com ou sem espelho), no lugar do giro de 4. Vale para todos os perfis.
- **Opções novas**: tempo de debounce (0 a 10 ms) e confirmação da leitura (~30 µs depois) contra ruído; layout HID "Android/Linux"; subtipo XInput "arcade stick"; contraste, tempo para apagar e layout da tela do OLED (Leverless, Stick ou Histórico).
- **Capture no Switch**: `S1` + `S2` + `R3`.
- **Atualizar o firmware pela porta USB do controle**: botão *Atualizar firmware* no configurador. Só executa se o jogador segurar Start (`S2`) por 2 s em até 10 s. O padrão de fábrica pelo configurador e pela página do Wi-Fi pede a mesma confirmação.
- **Modo seguro**: depois de 3 reinícios seguidos por pânico, watchdog ou queda de energia, o controle sobe com a configuração de fábrica só na memória, em HID, sem OLED nem Wi-Fi, e pisca vermelho/azul. Sai ao reconectar o cabo. O padrão de fábrica confirmado no controle funciona também nele, como saída de um laço de travamentos.
- **Watchdog** de 2 s no laço de leitura. A tarefa do OLED fica fora dele, de propósito.
- **Configuração protegida**: um bloco de versão mais nova não é sobrescrito (o controle fica em "somente leitura"); a gravação só acontece se algo mudou, e os erros da NVS vão para o log.
- **Log de boot** com a versão do firmware, do núcleo Arduino, do ESP-IDF e o motivo do último reset.
- **Medições no firmware**: histograma do intervalo do laço, tempo da leitura até a conclusão USB (aperto e soltura, no modo HID com a medição contínua ligada), pilha mínima das tarefas, heap mínimo e pulsos rejeitados. No configurador (relatório de feature 8, ~16 Hz) e no JSON do Wi-Fi.
- **OLED**: protetor de tela (o aperto que acorda vai para o jogo), deslocamento de 0 a 3 px contra marcas, apaga com o USB suspenso, recuperação do I2C, layouts "Stick" e "Histórico", aviso ampliado ao aplicar um atalho, telemetria navegável por botão (nome e GPIO), histórico de entradas em notação numérica, tela "SEGURE START 2 S" e marcas "BYPASS" e "SEM USB".
- **Wi-Fi**: com display, senha aleatória de 10 caracteres na primeira vez, mostrada na tela. Com a senha padrão, a página só deixa trocar a senha. Backup por `GET /api/backup.json`, campo "Colar backup" e botão "Copiar backup". Aviso para abrir http://192.168.4.1 no navegador quando a página está no portal cativo. Página em inglês quando o navegador não é pt.
- **Configurador (WebHID)**: todos os campos novos; reconexão automática; aviso de alterações não salvas e "Descartar alterações"; leitura de volta comparada byte a byte; "Esquecer este controle"; estatísticas ao vivo; avisos de modo seguro, somente leitura e Bypass.
- **Backup `leverless-backup.json`**, o mesmo no configurador e na página do Wi-Fi. O backup antigo das páginas 2.x continua aceito.
- **`firmware/web/protocolo.js`**: um só módulo do protocolo para as duas páginas, testado com `node --test` contra vetores fixos compartilhados com os testes em C++.
- **CI**: sanitizers (`native_asan`), cobertura (`native_cov` + gcovr), conferência dos gerados (página, sketch, versão) e dos descritores USB contra um snapshot, contrato do protocolo das páginas, compilação do sketch com o arduino-cli (core esp32 4.0.0), variantes do case quando `case/**` muda, `reuse lint`, zizmor, Dependabot e fuzz semanal (`firmware/tools/fuzz.sh`).
- **Release**: ensaio pelo botão (`dry_run`), corpo tirado do CHANGELOG, partes do firmware com `flash_args`, `BUILDINFO` e atestação de proveniência.
- `firmware/tools/subir_versao.sh` e `firmware/tools/conferir_versao.py`.
- **Gravador web**: versão em inglês, seção "Atualizar pela porta USB" e lista de navegadores (Firefox 151+, Chrome Android com OTG; iPhone e Safari não).
- **Guia de luz** no case (`guia_luz`): leva o LED de status da DevKit até o tampo. A posição do LED na YD-ESP32-S3 é estimativa.
- **Case com alavanca**: alçapão no fundo para trocar o gate (tampa com 4 insertos e 4 M3 × 6), altura de montagem da bola no relatório (com aviso fora de 22–26 mm) e régua no `gabarito_alavanca`.
- **Variantes do case**: `--terminal-bandeira` (terminais bandeira de 2,8 mm, case 8 mm mais baixo), `--protecao-aux` (arruela com anel em volta de Select, Start e Home) e `--layout hitbox|espelhado|compacto` (layouts em `case/layouts/*.json`).
- **Massa e centro de gravidade** no relatório de cada variante (leverless padrão: ~730 g, ~874 g com lastro) e **gabarito de arte** em SVG 1:1, com sangria e zona segura de 3 mm.
- **PCB carrier v2** (opcional; o padrão continua a placa de bornes pronta): DevKitC-1 e YD-ESP32-S3 na mesma placa, bornes de parafuso, ESD SRV05-4 e resistor série por canal, USB-C com USBLC6-2SC6, conector JST NH para a JLF, BOM da JLCPCB com códigos LCSC e `bom-manual.csv`. ERC e DRC zerados; nunca fabricada. Case: `gerar_case.py --carrier-v2` (248 × 249 mm).
- **Mais combinações de variantes do case**: `--oled` passa a combinar com `--acrilico` e com `--duas-metades`, e `--alavanca` com `--acrilico` e `--usb-painel`. O `--variantes` gera também essas combinações, as flags novas e `carrier_v2` / `alavanca_carrier_v2`.
  - Com acrílico, o display fica sob o acrílico inteiro. O gabarito marca a área visível na camada `MARCACAO_DISPLAY`, para recortar a arte.
  - No arcade stick com acrílico, o acrílico tem o furo do botão (30,3 / 24,3 mm), a aba apoia nele e a trava pega 1 mm de tampo + 2 mm de acrílico. O acrílico cobre os parafusos do tampo e tem o furo da haste. A placa da JLF entra 1 mm no tampo, para que tampo + acrílico acima dela não passem de 5 mm (haste comum).
  - Os ímãs e a emenda das metades desviam da placa da alavanca e do módulo do display.
- **Release mais completa**: além dos STL do case padrão (agora com os pés de TPU), um zip por variante com STL, 3MF, gabaritos (alavanca, display, DXF/SVG do acrílico), relatório e prévias. O workflow gera e verifica todas as variantes antes de publicar e grava `SHA256SUMS-case.txt`.
- **Documentação nova**: manual de uso (`docs/uso.md`), regras de torneio por evento (`docs/torneio.md`, fontes abertas em 9/12/2026; CPT não verificado), matriz de compatibilidade com roteiro de teste (`docs/compatibilidade.md`), texto do pedido de PID (`docs/pedido-pid.md`), relatório da segunda pesquisa (`docs/pesquisa-melhorias-2026-12.md`) e `README.en.md`.
- **Comunidade**: formulários de issue, modelo de pull request, `CODE_OF_CONDUCT.md` (Contributor Covenant 2.1) e `SECURITY.md` (modelo de ameaças e decisão sobre secure boot).
- `docs/index.html` virou uma página inicial, com Open Graph e a imagem `docs/social.png`.

### Alterado
- **Formato da configuração v3** e **protocolo WebHID 3**. A configuração das versões 1 e 2 é lida e convertida sozinha (o giro vira a orientação equivalente). O relatório de comando (ID 7) ganha o número mágico `'L','V'` e a versão do protocolo; perfis passam a 20 bytes. Páginas antigas são recusadas.
- **Rótulos de SOCD**: as páginas não dizem mais "legal em torneio". O padrão aparece como "Neutro (padrão; veja docs/torneio.md)".
- **Bypass no Switch** vale como Neutro (a configuração salva não muda). Com Bypass ativo, o LED pisca 3 vezes em magenta ao ligar e o OLED mostra "BYPASS".
- **LED de status sem o par vermelho/verde**: azul = HID, ciano = XInput, amarelo = Switch, magenta = teclado. Pisca devagar enquanto o computador não reconhece o controle; branco piscando rápido = "Segure Start 2 s". Tabela em `docs/uso.md`.
- **Menu do OLED só existe com o display**: sem display, segurar `S1` + `S2` não abre mais um menu invisível.
- **Wi-Fi**: WPA2/WPA3, um aparelho por vez, `Host` conferido em todo pedido e `Origin` nos que mudam algo.
- **IO47**: inverte o nível a cada relatório entregue à USB, em todo firmware, sem o pulso de 100 µs que atrasava o laço.
- **USB**: VID/PID do modo HID num lugar só (`kVidHid`/`kPidHid`). O modo teclado usa o mesmo ID, com outro número de série.
- **Gravador web**: grava 4 partes separadas (`docs/gravar/firmware/`), com offsets lidos do build.
- **Build reproduzível**: `espressif32@9.0.0`, PlatformIO, esptool e gcovr com versão exata (`firmware/requirements-ci.txt`); actions fixadas por SHA, `persist-credentials: false` e permissões mínimas; a release não usa cache.
- **Licenças por tipo de obra**: código continua MIT; hardware e case passam a CERN-OHL-P-2.0; documentação e imagens passam a CC BY 4.0. Textos em `LICENSES/`, licença de cada caminho no `REUSE.toml`. As versões até a 2.1.0 continuam valendo sob MIT.
- Crédito do layout Vewlix ao FightStickLayoutProject (JasensCustoms, CC BY-SA 4.0) e ao slagcoin.com.
- O manual saiu do README para `docs/uso.md`; o README ganhou a caixa **Status**.
- `docs/bom.md` refeita por versão, com quantidades do gerador do case e preços em R$ (a maioria estimativa); seção da carrier v2.
- `docs/latencia.md`: pior caso teórico (~2 ms a 1000 Hz, ~4 ms no Mac), medições do firmware e bancada aberta.
- `docs/wiring.md` e `docs/montagem.md`: GND em 2 ou 3 ramos, fios longos trançados, teste de fantasma e a ligação da carrier v2.
- Correções de premissas nos docs: o ADC contínuo do ESP32-S3 não lê 17 canais; PS4/PS5 e Xbox 360 com XSM3 continuam fora do escopo; navegadores do gravador e do configurador.
- Capturas do visualizador no README refeitas (detalhe, aberto e celular), com o seletor de versão e o display. A captura do configurador foi refeita com um controle simulado.
- `--alavanca` não combina com `--duas-metades`, `--espacamento-31`, `--lados-inclinados`, `--protecao-aux` nem `--terminal-bandeira`; `--carrier-v2` não combina com `--usb-painel`. O gerador para com uma mensagem clara.

### Corrigido
- **O gravador web não apaga mais a configuração.** Ele gravava um binário único a partir de `0x0`, que cobria a NVS (`0x9000`–`0xDFFF`) com `0xFF` e apagava perfis, mapeamento, SOCD e a senha do Wi-Fi a cada atualização. Agora grava as partes separadas (bootloader em `0x0`, partições em `0x8000`, boot_app0 em `0xe000` e aplicação em `0x10000`) e não toca na NVS. O CI falha se alguma parte cair na NVS.
  - **Atenção:** o `*-merged.bin` da release continua sendo o binário único. Gravado em `0x0`, pelo esptool ou por outra ferramenta, **ele apaga a configuração**. Para atualizar um controle já configurado, use o gravador web ou as partes da release (`esptool --chip esp32s3 write-flash @leverless-esp32s3-vX.Y.Z-flash_args.txt`, rodado na pasta dos arquivos). O `*-merged.bin` serve para a primeira gravação ou para voltar tudo ao padrão.
- Com a trava ligada, `S1` + `S2` + `→` ainda trocava o SOCD, segurar `S1` + `S2` zerava a saída e os combos de boot ignoravam a trava.
- Depois de uma reconexão USB, um botão segurado podia se perder: o próximo relatório sai a cada nova montagem. Com o USB suspenso, uma mudança pede o remote wakeup. O controle desconecta do USB (e espera 100 ms) antes de todo reinício.
- A página do Wi-Fi podia esperar para sempre um cliente lento: agora há tempo limite de 3 s e, depois de 3 tentativas, 408.
- Se o servidor da página do Wi-Fi não subir, o rádio é desligado.
- Salvar com troca de modo USB espera 300 ms antes de reiniciar, para a resposta sair.
- O que estava segurado quando a confirmação "Segure Start 2 s" expira não vaza mais para o jogo.
- Mudar ajustes sem relação com o SOCD não solta mais as direções seguradas.
- O configurador (GET do WebHID) recebe sempre a configuração em uso, não a edição pendente.
- Importar um backup com a trava ligada mantém a trava e o modo USB do controle.
- `-Wformat-truncation` no menu do OLED (linha de até 26 bytes num buffer de 22).
- O rebaixo da arruela da alavanca ficava 2 mm abaixo do lugar quando o tampo tinha acrílico.
- O `gabarito_alavanca` passa a ter o rebaixo da placa, quando há (arcade stick com acrílico).
- Uma variante recusada não deixa mais uma pasta vazia em `case/saida/variantes/`.

### Removido
- Flag de compilação `-D MEDIR_LATENCIA` (o IO47 agora sempre inverte o nível).
- O binário único `leverless-esp32s3.bin` do gravador web e a opção `--saida` de `firmware/tools/gerar_bin_web.sh`.
- A action `softprops/action-gh-release` (a release usa `gh release create --verify-tag`).
- Combos de boot de SOCD e de direções com a trava ligada.

## [2.1.0] - 2026-12-08

### Adicionado
- **Menu no display OLED**, navegado pelos próprios botões: segure Select + Start por 2 s (não abre com a trava ligada). Ajusta perfil, SOCD, direções, giro, trava, modo USB e remapeamento; mostra a telemetria; entra no modo Wi-Fi e volta ao padrão de fábrica, com confirmação. O jogo recebe tudo solto enquanto o menu está aberto, nada vaza ao sair, e a configuração é salva uma vez. Lógica em `lib/core/src/menu.*`, com testes no PC. A telemetria passa a rodar também no modo de jogo (só contadores).
- **Variante de case `--oled`**: janela com chanfro e 4 pinos M2 por baixo do tampo para o display 0,96". No leverless fica no canto de trás, à esquerda; com `--alavanca`, na frente, entre as mãos. Gabarito `gabarito_oled`. O visualizador 3D mostra o display e os fios nas duas versões.
- **Giro das direções** (0°, 90°, 180° ou 270°), para alavanca montada de lado. Aplicado logo depois do debounce, antes dos atalhos e do remapeamento; LEDs, OLED e telemetria continuam mostrando os botões como estão ligados. Configurável nas duas páginas.
- **Modo configuração por Wi-Fi**: segurando S2 ao conectar, o controle cria a rede `Leverless-XXXX` (WPA2, senha padrão `leverless`, trocável pela página) e serve uma página própria em `http://192.168.4.1`, com portal cativo. A página mostra os botões ao vivo (físico e o que sairia para o jogo), telemetria (leituras por segundo, maior intervalo, temperatura, apertos e repiques por botão) e toda a configuração. A página só configura: o firmware é atualizado sempre pela USB. O Wi-Fi só liga nesse modo, sem USB de controle; desliga sozinho depois de 10 minutos sem a página aberta. Só APIs do ESP-IDF (`esp_wifi`, `esp_http_server`). Sem teste em hardware.
- `firmware/tools/gerar_pagina.py`: compacta `firmware/web/` em `firmware/src/web_page.h`; o CI confere se está em dia.
- **Arcade stick no visualizador 3D** (`?versao=alavanca`, com um seletor no painel): alavanca ilustrada (placa, carcaça, microswitches, conector, haste e bola), chicote de 5 fios até os bornes e camada própria, que sobe com o tampo no "Abrir".
- **Versão arcade stick (`gerar_case.py --alavanca`)**: alavanca Sanwa JLF-TP-8YT e 8 botões de 30 mm no layout Vewlix, mesmo firmware e mesma eletrônica (o chicote da alavanca vai nos bornes das 4 direções). Case de 248 × 224 mm, placa da JLF girada 90° e presa por 4 M4 escareados, e um `gabarito_alavanca` para conferir as medidas da JLF, que não foram verificadas. README, ligação e lista de peças explicam as duas versões.
- **Variante de case `--lados-inclinados`**: o grupo da mão esquerda gira 12° no sentido horário e o da direita 12° no anti-horário, com a mesma folga entre abas do layout padrão. Não combina com `--duas-metades`.

### Removido
- **Ressalto com inserto M3 da peça de teste** (`teste_encaixe`): a peça agora é só a placa com os furos.
- **Fita WS2812 por botão** (um LED embaixo de cada botão, no IO21): saiu do firmware e da documentação. O LED RGB da DevKit continua mostrando o modo. O IO21 fica livre.

### Mudado
- Medidas da JLF pelos desenhos do vendedor: rasgos de 82,5 × 40 mm, placa de 54 × 95 mm, corpo de 62 × 65 × 34 mm e 69 mm até o topo da bola. O tampo ganha um rebaixo para a arruela de poeira. A ordem das cores do chicote segue o desenho do vendedor.
- Formato da configuração na flash passa para a versão 2 (com o giro). A configuração gravada pelo firmware 2.0 é lida e convertida sozinha. O relatório de informação do WebHID passa a ter 9 bytes (protocolo 2); a página de configuração continua funcionando com controles na 2.0, sem o campo do giro.
- O sketch de arquivo único da Arduino IDE leva todos os `#include` externos no topo.
- O padrão de fábrica (S1 + S2 + A1 ao conectar) também apaga a senha do Wi-Fi.

### Documentação
- README e página de configuração explicam que a configuração é pelo cabo USB (WebHID), sem Wi-Fi, e trazem a regra udev necessária no Linux. A página abre essa ajuda sozinha quando a conexão falha no Linux.

## [2.0.0] - 2026-12-08

### Adicionado
- **Modo XInput** (controle de Xbox 360 no PC), com um driver de classe TinyUSB próprio, sem biblioteca externa.
- **Modo Nintendo Switch**: controle com fio, no formato HORIPAD.
- **Escolha do modo no boot**: segurar B3 dá HID, B2 dá XInput e B1 dá Switch, a mesma convenção do GP2040-CE.
- **Modos SOCD** *Primeira vence* e *Bypass*.
- **4 perfis**, cada um com SOCD, modo das direções e **remapeamento de botões**.
- **Atalhos com o controle ligado** (Select+Start + botão) para SOCD, perfil, D-pad e trava. Os botões usados no atalho não vazam para o jogo.
- **Trava de Select/Start/Home** contra pausa acidental.
- **Configuração pelo navegador** (WebHID) em `docs/configurar/`, com backup e restauração em JSON.
- **Padrão de fábrica**: segurar S1+S2+A1 no boot, ou pelo navegador.
- **Gravação do firmware pelo navegador** em `docs/gravar/`, com o ESP Web Tools hospedado no próprio site.
- **LED de status** da DevKit, que muda de cor conforme o modo.
- **Fita WS2812 opcional**, com um LED por botão, pelo RMT.
- **Display OLED SSD1306 opcional**, numa tarefa separada.
- **Pulso de medição de latência** (`-D MEDIR_LATENCIA`) e o guia `docs/latencia.md`.
- **CI no GitHub Actions** (testes, build, ERC/DRC, case) e release automática por tag.
- Novos documentos: `CONTRIBUTING.md`, `docs/montagem.md` e `docs/pesquisa-melhorias.md`.

### Mudado
- **O SOCD padrão agora é Neutro** (era Cima prioritário). EVO e Combo Breaker proíbem enviar direções opostas juntas, então neutro nos dois eixos é a opção mais segura.
- Os combos de boot de SOCD mudaram: `S2+←` é Neutro e `S2+↑` é Cima prioritário.
- A configuração fica salva na NVS num bloco versionado. A configuração do firmware 1.x (SOCD e D-pad) migra sozinha para o perfil 1.
- O relatório HID agora usa report IDs: o gamepad é o ID 1, e os IDs 2 a 7 são de configuração.

## [1.0.0] - 2026-12-07

### Adicionado
- Firmware HID (DirectInput) com 17 botões, SOCD (Cima prioritário, Neutro, Última vence), D-pad ou analógicos, debounce ansioso de 3 ms e combos de boot salvos na NVS.
- Sketches para a Arduino IDE: com abas, e num arquivo único.
- Placa de expansão de bornes (sem solda) como padrão, com a PCB carrier como alternativa.
- Case paramétrico em CadQuery, com verificações automáticas.
- Visualizador 3D no navegador.
- Esquema de ligação.
- Licença MIT.
