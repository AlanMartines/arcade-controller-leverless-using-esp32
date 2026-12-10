# Changelog

Formato baseado em [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/). As versões seguem [SemVer](https://semver.org/lang/pt-BR/) e valem para o firmware ([firmware/VERSION](firmware/VERSION)).

## [Não lançado]

Nada desta versão foi testado em hardware: tudo compila e a lógica tem testes no PC.

### Adicionado
#### Rodada 2 (pesquisa de dezembro de 2026, [relatório](docs/pesquisa-melhorias-2026-12-r2.md))

**Firmware**
- **Chave física de trava** opcional no `IO21` (`pins::kLockSwitch`, pull-up, debounce de 20 ms). Fechada, força a trava e o atalho `S1` + `S2` + `A1` não destrava; o OLED mostra `TRAVA CH` e as páginas, "trava pela chave".
- **Combos de boot mais seguros**: só valem se os botões forem soltos em até 5 s. Com a trava, só os de modo USB, segurados por 1,5 s. Enquanto o combo espera, o LED pisca a cor do modo novo (4 Hz).
- **Estado sem display**: ao ligar, ao ativar a trava e ao fechar a camada de atalhos com mudança, o LED pisca N vezes na cor do modo (SOCD: 1 Neutro, 2 Cima prioritário, 3 Última vence, 4 Primeira vence; Bypass = 3 em magenta) e M vezes em branco (perfil). Segurar `S1` + `A1` por 2 s repete, também com a trava; com o OLED, o gesto mostra a tela *Sobre* por 5 s (versão, build id, `elf_sha256`, perfil, SOCD, trava e aviso). Buzzer piezo opcional (`kBuzzer`, LEDC, desligado por padrão) com os mesmos padrões, mudo com a trava.
- **Formato da configuração v4**: por perfil, nome (até 11 letras ASCII), ativado (o atalho de troca pula perfis desativados; o perfil em uso nunca fica desativado), jogo-alvo (Livre, SF6, Tekken 8, 2XKO, Fatal Fury, outros jogos na EVO, outros SNK) e botões em modo **alternar** (acessibilidade; ignorados com a trava). Globais: nome USB (iProduct, até 19 letras, vale depois de reiniciar), **Wi-Fi desativado** (`SEM RADIO` no OLED) e **XInput completo**. As versões 1 a 3 são lidas e convertidas.
- **Tabela de regras de torneio** no firmware (`ruleset.h`) e em `docs/regras.json`, com um teste que confere as duas. O validador ganhou `MODO_4_DIRECOES` (`4 DIRECOES`), `SOCD_FORA_DA_REGRA` (`SOCD x REGRA`, pelo jogo-alvo) e `TOGGLE_ATIVO` (`ALTERNAR`); `L3`/`R3` passam a contar no `ATAQUE_DUPLICADO`.
- **Modos de mini console** (valores 4 a 9): Astro City Mini, Egret II Mini, NEOGEO mini, Mega Drive Mini, PC Engine mini e PlayStation Classic, com IDs, descritores e relatórios do GP2040-CE (MIT, commit `8d1d58a`). Sem combo de boot; LED branco fraco.
- **PS3**: no modo HID, o pedido de feature 0 recebe os bytes que liberam o botão PS.
- **XInput**: número do jogador (`P1`–`P4`) no OLED e em piscadas; opção **XInput completo** com as 4 interfaces do controle original (a autenticação XSM3 não é respondida). O **XInput composto** (XInput + configurador, valor 10) existe só compilando com `-D LV_XINPUT_COMPOSITO`, com o PID de teste 1209:0001; no firmware publicado o valor é recusado.
- **Menu do OLED**: itens novos JOGO (jogo-alvo do perfil), ALTERNAR (mostra quantos botões; B1 limpa), XINPUT COMPLETO, SEM RADIO, PERFIS ATIVADOS (o perfil ativo não desliga), AUTOTESTE (roda com os botões soltos) e SOBRE (versão, build, `elf_sha256`, nome USB). Com a trava, TRAVA, MODO WIFI e FABRICA não fazem nada; fechar a chave LOCK fecha o menu.
- **Gravação adiada**: mudanças do controle e das páginas vão para a flash só sem botão apertado, 1,5 s depois da última mudança e sem confirmação pendente (na hora com o USB suspenso, ao sair do menu e antes de reiniciar). A pior pausa causada por uma gravação é medida.
- **Cópia A/B da configuração** em dois setores da partição `spiffs` (cabeçalho `LVCF`, número de sequência e CRC-32). Se a NVS perder a configuração, o boot restaura a cópia e avisa "configuração restaurada". A senha do Wi-Fi fica fora; o padrão de fábrica apaga as duas cópias.
- **Robustez contra ESD/EMI**: uma vez por segundo, ocioso, o firmware confere e reaplica a configuração dos pinos dos botões e conta as divergências. **Entrada presa** (apertada desde o boot sem ser combo, ou sem mudar por 10 min) vira aviso no OLED (`PRESO <botão> IO<n>`), no configurador e na página do Wi-Fi.
- **Autoteste de curtos** entre os fios dos botões (comando do configurador e `POST /api/autoteste` no Wi-Fi; recusado com a trava).
- **Relatório de travamento**: resumo do core dump (tarefa, PC e até 8 endereços) no log, no configurador, na página do Wi-Fi e na tela *Sobre*. Só é apagado por comando explícito.
- **Identificação do build**: `git describe` (`FW_BUILD`, gerado por `firmware/tools/build_id.py`) e os 8 primeiros bytes do `elf_sha256` no log, no configurador, no JSON do Wi-Fi e na tela *Sobre*.
- **Medição de latência**: casamento por número de sequência (corrige amostras falsas quando a callback de conclusão chega atrasada), fim da medida na interrupção da USB (`tud_event_hook_cb`) com a métrica "ISR → tarefa USB", taxa real de polling (pollings/s e p99 do intervalo) e **teste de polling** (só HID, só na RAM: alterna o bit mais baixo do eixo `rz`) para evhz, Gamepadla e a Gamepad API. Segundo pino opcional "lido pelo host" (`kHostReadPin`, GPIO ≥ 32).
- **Saída UART para overlay** (`kOverlayUartTx`, desligada por padrão; UART1, 921600 8N1, só TX): quadro de 6 bytes `0xA5` + máscara uint32 LE + XOR dos 4 bytes da máscara.
- **Histórico de entradas para treino** (relatório de feature 9): até 10 entradas por leitura, com máscara e intervalo em µs, e um número de revisão para detectar perdas.
- **Protocolo WebHID 4**: info de 44 bytes, perfis de 38, estatísticas de 63 (polling e ISR → tarefa), histórico (9), diagnóstico (10: entrada presa, autoteste, pior pausa de gravação, divergências de GPIO, `elf_sha256`, build id) e travamento (11). Comandos novos: teste de polling liga/desliga, autoteste de curtos e apagar o relatório de travamento.
- Wi-Fi do modo configuração com potência de transmissão de 8,5 dBm. A formatação do histórico do OLED saiu do laço de leitura, e as pilhas e os GPIOs são lidos só no tempo ocioso.
- `USB_INIT_NUCLEO_0` (desligado) para o experimento de iniciar a USB no núcleo 0, com `esp_intr_dump` no log.
- Análise estática: `pio check -e check` (cppcheck + clang-tidy) e `-Wall -Wextra -Wshadow -Wformat=2 -Werror` no código do projeto. Pacotes do núcleo fixados (`framework-arduinoespressif32 @ 4.40000.0`, `tool-esptool @ 2.50400.0`) com snapshot em `firmware/tools/pacotes.snapshot.txt`.
- Testes no PC: teste diferencial do SOCD contra o GP2040-CE (todas as sequências de até 6 varreduras, nenhuma diferença), vetores do protocolo 4 (`firmware/test/vetores/protocolo4.json`, gerados em Python independente), alvos de fuzz novos (`fuzz_backup_slot`, `fuzz_pure_r2`) e cobertura mínima subida para 95 % de linhas e 86 % de ramos.

**Páginas**
- **Configurador** no protocolo 4: nome, ativado, jogo-alvo e coluna "Alternar" por perfil; nome USB, Wi-Fi desativado, XInput completo e os 10 modos USB; **presets por jogo** que só aplicam modos permitidos pela tabela de regras (teste em node); SOCD proibido pela regra marcado na lista.
- Configurador em **português e inglês** (`?lang=pt|en`, textos comuns em `firmware/web/textos.js`).
- **Teste de botões pelo WebHID** (`inputreport`) com o **esquema de ligação interativo**: o botão e o fio apertados acendem no `docs/esquema_ligacao.svg`, o clique mostra GPIO, pino da DevKit e borne, e um botão aceso sozinho por mais de 3 s gera o aviso de botão preso ou curto. Contagem de transições por botão.
- Aviso de **firmware mais novo** que o do controle (pelo manifest do gravador).
- Estatísticas novas (pollings/s, p99 do intervalo, ISR → tarefa, "% on time" a 60 Hz como faixa, pior pausa de gravação, divergências de GPIO), teste de polling, autoteste de curtos, entrada presa, "configuração restaurada" e **relatório de travamento** com *Copiar* (o *Apagar* só habilita depois de copiar). O mesmo na página do Wi-Fi.
- **PWA** do configurador (instalável; abre um backup `.json` pelo sistema) e aviso específico para Firefox/Safari com Web Serial.
- **Trusted Types** na CSP do configurador e da página do Wi-Fi; nenhuma das páginas usa mais `innerHTML`.
- Acessibilidade: erros por campo com `aria-invalid` e foco no primeiro campo errado, regiões ao vivo comedidas, foco visível.
- **Overlay para OBS** (`docs/overlay/`): Gamepad API (XInput), WebHID (modo HID) ou Web Serial (a saída UART, para quem joga em console); layouts do case (`case/layouts/*.json`) e arcade stick; fundos para chroma key; histórico em notação numérica; URL com as opções e modo limpo.
- **Treino de execução** (`docs/treino/`): lê o histórico do firmware (relatório 9), sem enviar nada ao controle; exercícios 236, 214, 623, 41236, dash, plink e reação, com tempos em ms e quadros a 60 Hz e exportação em CSV.

**Testes e CI**
- Testes de interface com **Playwright**, WebHID/Gamepad/Serial falsos e **axe-core** (41 testes: configurador, página do Wi-Fi, gravador, overlay e treino, com teste só de teclado) e roteiros que gravam vídeos e GIFs das páginas.
- **Conformidade HID no kernel Linux** via `uhid` (job `hid-kernel`): eixos, botões, hat, tabela do Android e teclas do modo teclado.
- **Corpus de fuzz persistente** (cache e artefato) e fuzz de 120 s por alvo nos PRs que mexem no núcleo.
- `firmware/tools/conferir_pinos.py`: `pins.h` × cópias da Arduino IDE × `docs/pinout.md` × `docs/wiring.md` × netlist da carrier; recusa pinos de strapping, USB, flash/PSRAM, UART0 e o de medição, e confere o ESP32-S3-MINI-1.
- **Locks Python com hash** (`firmware/requirements-ci`, `firmware/ferramentas-ci`, `case/requirements`, gerados por `uv pip compile --generate-hashes`) e `pip install --require-hashes` em todos os workflows.
- **Site de documentação** com MkDocs + Material (`mkdocs.yml`, `docs_links.py`) publicado pelo `pages.yml`, que só põe no gravador os binários da **última release estável atestada** (`gh attestation verify`) e publica os avisos de licença em `gravar/licencas/`.
- Release: **SBOM CycloneDX** atestado, rascunho conferido antes de publicar, bundles de assinatura (`*-proveniencia.sigstore.json`, `*-sbom.sigstore.json`), `THIRD_PARTY_NOTICES` e zip de licenças, zips reproduzíveis, pacote de fabricação da carrier e **pré-releases** `-rc.N` (`conferir_versao.py` e `subir_versao.sh` seguem o SemVer).
- Release: `*-firmware.elf` e `*-firmware.map` publicados e atestados, com o `elf_sha256` no BUILDINFO (conferido contra o gravado no `app.bin`). O CI compila também o env `esp32s3_xinput_composito`. `videos.yml` (manual) grava os vídeos e GIFs das páginas.
- Workflows novos: `codeql.yml`, `scorecard.yml` (OpenSSF), `osv.yml`, `links.yml` (lychee semanal + `firmware/tools/regras_idade.py`, que aponta regras de torneio com mais de 6 meses), `hardware.yml` (regeneração da PCB conferida), `hil.yml` (bancada self-hosted, manual) e `qemu.yml` (simulação, manual). HIL e QEMU são só a estrutura: nunca rodaram.
- `docs/vendor.json` com versão, integridade e sha256 de cada arquivo do ESP Web Tools 10.5.2 e do three.js r187, conferidos por `firmware/tools/conferir_vendor.py`.
- Conferência de que o núcleo continua sem `dcd_edpt_abort_xfer` forte (premissa da latência) e job que fatia o case no PrusaSlicer (informativo até a primeira execução).

**Case**
- `--parafusos-por-baixo` (tampo liso, 6 M3 × 12 por baixo; não é o padrão até uma impressão validar), pés de TPU com **haste em cogumelo** que travam sem cola, rebaixo para pé adesivo de PU, `--tapete` de TPU 85A e relatório de apoio na mesa.
- **Peça de teste de fixação** (`teste_fixacao` e o macho): insertos, furos-guia de M2/M3, ímãs, furo do pé, M3 passante e caudas de andorinha em 3 medidas.
- `--chave-trava` (berço da SS12D00 com "LOCK"), `--jacks N` (1 a 8 jacks P2 assistivos), `--bisel-frente`, `--apoio-palma` (duas metades presas por ímãs), layouts `mixbox` e `polegar_duplo`, tampões de 24 e 30 mm.
- Lastro em até 3 molduras de 5 mm, verificação de distância entre o metal e a antena, furos horizontais em gota (o gerador falha com furo redondo) e testes Hypothesis em `case/testes/`.
- `docs/esquema_ligacao.svg` com `id`, `data-*` e `<title>` por botão, fio e borne (usado pelo configurador); formato de `case/layouts/*.json` documentado; guia de material por uso e temperatura do inserto.

**Hardware**
- **Carrier v2.1**: conector da chave de trava (GPIO21, via SRV05-4 e 330 Ω), header Brook de 20 vias e JST PH de 4 vias em paralelo com os bornes, jacks assistivos de 3,5 mm (B1–B3), TVS SMAJ5.0A, bulk amortecido e posição para PTC no VBUS, 100 kΩ no pino 5 dos SRV05-4, blindagem do USB-C com opção de RC. Regras de DRC da JLCPCB, CPL com correção de rotação por footprint, `conferir_fab.py` (BOM × CPL × placa) e `conferir_regeneracao.py`, BOM alternativa de bornes plugáveis. Nunca fabricada.
- **Placa de botão hot-swap** (`hardware/botao_hotswap/`): Ø22 mm, soquete Kailh MX e abas de 2,8 mm. Nunca fabricada.

**Documentação e comunidade**
- `docs/torneio.md` refeito: CPT 2026 (SF6 só Neutro, sem 4 direções, Wi-Fi proibido) conferido no texto do regulamento, divisão por jogo na EVO, Combo Breaker e EVO Japan, Evo Brazil 2027 e CPT World Warrior Brasil, PS4/PS5 por conversor Brook, jogo-alvo e tabela de fontes com trecho literal e cópia no Wayback.
- Novos: `docs/problemas.md` (solução de problemas por sintoma), `docs/acessibilidade.md` (jacks P2, modo alternar, buzzer), `docs/regras.json`, `docs/montagens.md` (galeria), `docs/divulgacao.md`, `README.es.md` (resumo em espanhol), `THIRD_PARTY_NOTICES.txt` e formulário de Discussions "Mostre seu controle".
- `docs/pedido-pid.md`: PID pelo pid.codes (VID 1209), que o `xpad` do Linux reconhece, e política de IDs de terceiros.
- `docs/latencia.md`: a USB divide o núcleo 1 com o laço, o método novo de medição, o segundo pino, a taxa de polling, o teste de polling e o "% on time".
- `docs/compatibilidade.md`: modos 0 a 10, Steam/Steam Deck e Android (XInput primeiro), MiSTer, energia, Wi-Fi e robustez no roteiro de teste.
- Ponteira (não ponta estanhada) nos bornes de parafuso, com as bitolas corrigidas, em `wiring.md`, `montagem.md` e `bom.md`.
- `SECURITY.md`: como conferir um binário (`gh release verify`, `gh attestation verify`) e a decisão de não ter OTA. `CONTRIBUTING.md`: política de versões, locks com hash e checklist para o OpenStickCommunity/Hardware. README: seção regulatória e selo do Scorecard.

#### Rodada 1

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
- **Documentação nova**: manual de uso (`docs/uso.md`), regras de torneio por evento (`docs/torneio.md`, fontes abertas em 9/12/2026; o CPT foi conferido na rodada 2), matriz de compatibilidade com roteiro de teste (`docs/compatibilidade.md`), texto do pedido de PID (`docs/pedido-pid.md`), relatório da segunda pesquisa (`docs/pesquisa-melhorias-2026-12.md`) e `README.en.md`.
- **Comunidade**: formulários de issue, modelo de pull request, `CODE_OF_CONDUCT.md` (Contributor Covenant 2.1) e `SECURITY.md` (modelo de ameaças e decisão sobre secure boot).
- `docs/index.html` virou uma página inicial, com Open Graph e a imagem `docs/social.png`.

### Alterado
- Regras de torneio: o modo 4 direções passa a contar como proibido nos jogos SNK (Fatal Fury e outros do SWC 2026), pelo item 7 do regulamento (`ruleset.h`, `docs/regras.json`, configurador e `docs/torneio.md`).
- **Formato da configuração v4** e **protocolo WebHID 4** (a rodada 1 tinha chegado ao v3/protocolo 3, nunca lançados). A configuração das versões 1 a 3 é lida e convertida sozinha (o giro vira a orientação equivalente; nomes "Perfil 1" a "Perfil 4", perfis ativados, jogo-alvo Livre). O relatório de comando (ID 7) tem o número mágico `'L','V'` e a versão do protocolo; perfis passam a 38 bytes e a configuração inteira a 186. Páginas antigas são recusadas.
- **LED**: o aviso de Bypass virou as 3 piscadas em magenta da sequência de estado (no lugar das piscadas do SOCD), sem aviso contínuo. Os combos de boot piscam a cor do modo novo enquanto esperam a soltura. Prioridade: modo seguro > "Segure Start" > Wi-Fi > atalho/menu > combo de boot > piscadas > sem USB > trava > cor do modo.
- O combo de boot do Wi-Fi (`S2`) é ignorado com o ajuste *Wi-Fi desativado*.
- `docs/gravar/`: o gravador do Pages passa a ser montado pelo `pages.yml` a partir da release atestada; o README aponta o selo do Pages para esse workflow.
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
- **Medição de latência**: a callback de conclusão atrasada de um relatório podia fechar a medida do relatório seguinte, com poucos µs, e puxar o p50 para baixo. Agora o casamento é por número de sequência.
- **Teste de botões do configurador**: no modo Teclado ouve o teclado; não pega mais sempre o primeiro gamepad (prefere o controle, com seletor quando há mais de um); usa o layout HID gravado, não o da edição.
- Sketch de arquivo único da Arduino IDE: não compilava no arduino-cli, porque os protótipos gerados pela IDE saíam errados para `T const*` e antes dos tipos do núcleo. As declarações explícitas agora são idênticas às definições.
- Revisão da rodada 2, antes de lançar:
  - o relógio em ms do laço dava a volta a cada ~71,6 min (gerava "entrada presa" falsa e gravação fora de hora);
  - a chave LOCK podia ser desfeita pelo menu, não fechava o menu e era ignorada no modo seguro;
  - o modo alternar vazava para o jogo com o menu aberto ou durante a confirmação física;
  - apagar o relatório de travamento não respeitava a trava e apagava flash com botão apertado;
  - o teste de polling seguia ligado depois de travar;
  - `POST /api/config` recusava o formato v3;
  - um quadro cortado na UART do overlay deixava o estado velho na tela.
- **"Importar backup" pelo teclado**: virou um botão de verdade (o campo de arquivo ficava fora do Tab).
- `docs/wiring.md`, `docs/montagem.md`, `docs/bom.md`: bitolas (0,34 mm² = AWG 22, 0,25 mm² = AWG 24).
- Formulário de issue: o link de Discussions (que dava 404) saiu; os links de ajuda apontam para `docs/problemas.md` e `docs/uso.md`.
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
