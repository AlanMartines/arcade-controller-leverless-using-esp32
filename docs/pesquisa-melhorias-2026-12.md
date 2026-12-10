# Pesquisa de melhorias — dezembro de 2026

Segunda rodada de pesquisa, feita em dezembro de 2026, sobre o firmware 2.1.0. Foram 13 frentes (regras de torneio, consoles, concorrentes, latência, robustez, qualidade, segurança, web, display, PCB, case, arcade e documentação), e cada sugestão passou por uma revisão cética antes de entrar aqui.

- A primeira rodada, com a lista original de prioridades, está em [pesquisa-melhorias.md](pesquisa-melhorias.md).
- O que foi implementado a partir daqui fica registrado no [CHANGELOG](../CHANGELOG.md).
- A tabela de regulamentos por evento, conferida nas fontes, está em [torneio.md](torneio.md).
- **P** = prioridade: P1 é robustez e o que falta para competir, P2 são diferenciais, P3 é futuro (fora do escopo desta rodada).


## 1. Posicionamento

Na engenharia em volta do firmware, o projeto é o leverless/arcade stick aberto mais completo que achamos: case paramétrico verificado, PCB por código, testes nativos, WebHID, Wi-Fi e OLED. Mas ele ainda não foi testado em hardware. Perde para o GP2040-CE em quantidade de modos USB, em Hall effect e no jeito de atualizar. E tem bugs de robustez baratos de corrigir.

> Aviso de ambiente: o projeto diz usar o core Arduino-ESP32 3.x, mas o que está instalado é espressif32 9.0.0 com core 4.x e ESP-IDF 6.1.1. Como a plataforma não tem versão fixa, isso já está mudando sem nenhum commit (ver P1.6).

## 2. Onde já está à frente

- Case paramétrico com verificações automáticas: interferência, malha, ponte do acrílico, mesa. Os outros publicam STL fixo.
- PCB gerada por código, com ERC e DRC no CI e conferência do pinout.
- Lógica em `lib/core` com 51 testes nativos, limpos sob ASan e UBSan.
- Três vias de configuração: WebHID, Wi-Fi pelo celular sem app e menu no OLED.
- Telemetria de repique por botão. Nenhum concorrente tem.
- Debounce ansioso em µs, com holdoff de 3 ms. O GP2040-CE usa resolução de 1 ms e padrão de 5 ms.
- A varredura roda numa tarefa própria, sem `tud_task` no mesmo laço.
- Remap 1:1, que impede macro por construção. Não há turbo.
- Wi-Fi só sob demanda, sem OTA, com CSP e o cabeçalho X-Leverless contra CSRF.
- Visualizador 3D, gravador e configurador sem CDN. Documentação em PT-BR honesta sobre o que não foi testado.

## 3. Melhorias priorizadas

As duplicatas entre frentes foram juntadas, e cada item cita as frentes de onde veio. Nos itens com veredito parcial, vale a correção do revisor.

### P1: robustez, correção e o que falta para competir

**P1.1 O gravador web apaga a configuração e a senha do Wi-Fi a cada atualização** (robustez)
- Problema: o `merged.bin` gravado em 0x0 preenche 0x9000–0xDFFF (a NVS) com 0xFF. Isso foi conferido no próprio `.bin` publicado.
- O que fazer:
  - Publicar as partes separadas (bootloader, partitions, boot_app0 e app) em `docs/gravar/manifest.json` → `parts`, com os offsets tirados do `pio project metadata` em `firmware/tools/gerar_bin_web.sh`.
  - No CI, falhar se alguma part cair em 0x9000–0xDFFF.
  - Avisar na release (`release.yml`) e no CHANGELOG. Quem grava o `-merged.bin` pelo esptool tem o mesmo problema.
- Por quê: o primeiro usuário que atualizar perde toda a configuração.
- Impacto alto · esforço pequeno · não precisa de hardware.
- Fontes: https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html · https://esphome.github.io/esp-web-tools/

**P1.2 A trava passa a ser um modo torneio de verdade, e o menu some sem OLED** (regras, concorrentes, display)
- Problemas:
  - Com `lockMenu` ligado, S1+S2+→ ainda troca o SOCD para Última vence, e segurar S1+S2 zera a saída (`hotkeys.cpp`, executado antes de `applyLock` em `main.cpp:381/409`).
  - Os combos de boot ignoram a trava (`config.cpp:24-49`, `main.cpp:327`): S2 sozinho entra no Wi-Fi, S2+A1 liga o Bypass e S1+S2+A1 volta ao padrão de fábrica.
  - `menu.process()` roda mesmo sem display (`main.cpp:377`), então quem não tem OLED pode abrir um menu invisível que corta o jogo.
- O que fazer:
  - Com a trava ligada, `Hotkeys::process` deixa tudo passar.
  - Destravar só segurando S1+S2+A1 por cerca de 2 s.
  - Com a trava ligada, os combos de boot de Wi-Fi, Bypass e fábrica ficam bloqueados.
  - No modo Switch, recusar o Bypass ou tratá-lo como Neutro, como faz o GP2040-CE.
  - Chamar o menu só se `oledBegin()` deu certo.
  - Testes em `firmware/test`.
- Se um byte novo for gravado, subir `kFormatVersion` e manter a leitura do formato atual. Um byte "no fim do bloco global" desloca os perfis.
- Por quê: uma troca silenciosa de SOCD ou de modo num torneio custa o round. A EVO proíbe o Bypass.
- Impacto alto · esforço pequeno · não precisa de hardware.
- Fontes: https://gp2040-ce.info/web-configurator/menu-pages/settings/ · https://evo.gg/rules/

**P1.3 Remover os rótulos "Neutro = legal em torneio" e montar uma tabela de regulamentos com os modos que já existem** (regras)
- Tabela:
  - Tekken EWC 2026: Cima prioritário.
  - 2XKO: Neutro ou Cima prioritário; Última vence e Primeira vence são proibidas.
  - SNK SWC 2026: Neutro, Bypass ou Cima prioritário (Fatal Fury sem Up).
  - EVO: tudo menos Bypass.
  - CPT: Neutro, e Bypass como "interpretação". O texto de 2026 não foi acessível (403).
- Onde: `socd.h:12-13`, `docs/configurar/index.html:65`, `firmware/web/index.html:77` e README.
- Atualizar também a tabela de `docs/pesquisa-melhorias.md:100` com EWC, 2XKO, SNK, TWT e Combo Breaker 2026.
- Avisar no boot (LED ou log) quando o Bypass estiver ativo.
- Um módulo `ruleset` e o formato v3 só entram se o validador ou o modo torneio forem implementados.
- Impacto alto · esforço pequeno · não precisa de hardware.
- Fontes: https://cdn.esportsworldcup.com/resources/uploads/TEKKEN_8_at_2026_Esports_World_Cup_Rulebook_96eb65d7f9.pdf · https://2xko.riotgames.com/en-us/news/announcements/2xko-competitive-permitted-peripherals/

**P1.4 USB: reenviar o estado depois de reset ou remount, implementar o remote wakeup e desconectar antes de reiniciar** (consoles, robustez, display)
- Problema: os estáticos `last` e `sent` de `usb_saida.cpp:338-388` nunca são zerados, então um botão segurado se perde depois de uma reenumeração.
- O que fazer:
  - Detectar as transições lendo `tud_mounted()` e `tud_suspended()` em `usbSend`. Não redefinir `tud_*_cb`: o `USB.cpp` do núcleo já os define com símbolo forte, e o link daria "multiple definition".
  - Zerar `sent` a cada nova montagem.
  - Chamar `tud_remote_wakeup()` se estiver suspenso e o estado mudou. Se o wakeup não for feito, tirar `REMOTE_WAKEUP` do descritor.
  - Chamar `tud_disconnect()` e esperar 50–100 ms antes de cada `esp_restart` (`main.cpp:260/404`).
  - Mostrar "sem dados no cabo" se não montar em cerca de 3 s.
- Impacto alto · esforço pequeno · precisa de hardware para validar.
- Fontes: https://github.com/OpenStickCommunity/GP2040-CE/blob/main/headers/drivers/shared/USBReportScheduler.h · https://raw.githubusercontent.com/hathach/tinyusb/master/examples/device/hid_composite/src/main.c

**P1.5 Watchdog do laço, modo seguro, motivo do reset e configuração protegida** (robustez, regras)
- Watchdog: `enableLoopWDT()` em `setup()`, uma API nativa do núcleo que hoje não é usada. Se for baixar o timeout para 1–2 s com `esp_task_wdt_reconfigure`, manter `idle_core_mask=(1<<0)`. A tarefa do OLED só entra no watchdog depois do P1.9.
- Modo seguro: um contador em `RTC_NOINIT_ATTR` com `esp_reset_reason()`. Depois de 3 resets por pânico ou watchdog, o controle sobe com `Config{}` só na RAM, em HID, sem OLED nem Wi-Fi, e sem `saveConfig`. A decisão fica numa função pura em `lib/core`, com teste.
- Diagnóstico: `esp_reset_reason` e o resumo do core dump no log e no JSON do Wi-Fi. Publicar `firmware.elf` na release.
- Configuração (`config.cpp` e `main.cpp:114-124`):
  - se o blob tiver versão maior que `kFormatVersion`, marcar como "somente leitura" e não gravar;
  - checar os retornos de `nvs_set_blob` e `nvs_commit`;
  - não gravar quando o blob for igual;
  - recuperar perfil a perfil;
  - blobs "golden" (fixos) nos testes.
- No WebHID, com a trava ligada, recusar o reboot e a troca de modo.
- Impacto alto · esforço médio · não precisa de hardware.
- Fontes: https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/misc_system_api.html · https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/core_dump.html

**P1.6 Build reproduzível e cadeia de suprimentos do CI** (robustez, qualidade, segurança)
- Fixar `platform = espressif32@9.0.0`, que é a versão em uso, e `platformio==X.Y.Z` num `requirements-ci.txt` que entra na chave do cache.
- Tirar o cache de `~/.platformio` do `release.yml`, ou pelo menos o `restore-keys` genérico.
- Fixar todas as actions por SHA, com `persist-credentials: false`.
- Criar `.github/dependabot.yml` para github-actions e pip, e rodar o zizmor no CI.
- Publicar um `BUILDINFO.txt` com a saída do `pio pkg list`. Mostrar a versão do FW e do core no log de boot.
- O hash bit a bit é opcional: `CONFIG_APP_REPRODUCIBLE_BUILD` não vale no core pré-compilado.
- Impacto alto · esforço pequeno · não precisa de hardware.
- Fontes: https://adnanthekhan.com/2024/05/06/the-monsters-in-your-build-cache-github-actions-cache-poisoning/ · https://docs.github.com/en/actions/reference/security/secure-use

**P1.7 O CI gera e confere tudo o que é gerado, e a release passa por um ensaio** (qualidade, documentação)
- `gerar_sketch.py --conferir` e `arduino-cli compile` do `.ino`.
- `--variantes` do case no CI, só quando `case/**` mudar.
- `workflow_dispatch` com `dry_run` no `release.yml`, que ainda nunca rodou.
- No KiCad, comparar com `git diff` só o `.kicad_sch`. O `.kicad_pcb` tem KIIDs aleatórios, e o `fab/` não se compara byte a byte.
- Corpo da release tirado da seção do CHANGELOG (`body_path`).
- Checagem de coerência entre `VERSION`, `version.h`, `manifest.json` e CHANGELOG, mais um script `subir_versao.sh`.
- Impacto alto · esforço pequeno · não precisa de hardware.
- Fontes: https://arduino.github.io/arduino-cli/latest/commands/arduino-cli_compile/ · https://keepachangelog.com/pt-BR/1.1.0/

**P1.8 Testes de propriedade, de conformidade e sanitizers** (qualidade, regras, segurança)
- Criar `firmware/test/test_propriedades` com:
  - um laço exaustivo das 2^17 combinações: fora do Bypass, a saída nunca tem LEFT+RIGHT nem UP+DOWN;
  - as direções da saída como subconjunto das direções da entrada;
  - os 18 valores de remap × 4 giros;
  - os relatórios só com eixos em {mín, centro, máx}, cobrindo o `RightStick` (`consoles.cpp:69-72/109-112`), que hoje não roda em nenhum teste;
  - sequências com semente fixa para First Win, Last Win e para os atalhos (hoje `SocdNeutral`, `SocdLast` e `SocdFirst` nunca rodam);
  - a ida e volta encode/decode;
  - "com a trava, a camada não zera a saída".
- Criar o env `native_asan` com `-O1 -Werror`. Antes, corrigir o `-Wformat-truncation` de `menu.cpp:326` (até 26 bytes num buffer de 22).
- Cobertura com gcovr, com o limite começando abaixo do valor medido (cerca de 80% das linhas e 65% dos ramos).
- `pio check` só como aviso no começo.
- Impacto alto · esforço pequeno · não precisa de hardware.
- Fontes: https://gcovr.com/en/stable/guide/thresholds.html · https://cdn.esportsworldcup.com/resources/uploads/Street_Fighter_6_at_2026_Esports_World_Cup_Rulebook_7681407d17.pdf

**P1.9 API do Wi-Fi: `webRecvAll` sem limite, Host validado e senha padrão** (qualidade, segurança, web)
- `web_mode.cpp:65-75` repete para sempre no timeout. Limitar a 2–3 timeouts e responder 408. Definir `recv_wait_timeout` e `send_wait_timeout` em cerca de 3 s.
- Validar o Host (`192.168.4.1` com ou sem `:80`) e o Origin nos POST. A regra fica pura em `web_api.cpp`, com teste. Impacto médio.
- Senha "leverless", publicada no README:
  - enquanto a senha for a padrão, só GET e POST `/api/senha` são aceitos;
  - na variante `--oled`, gerar uma senha aleatória (`esp_random`), gravar na NVS e mostrar com QR. Não derivar a senha do MAC, porque o MAC é o BSSID e qualquer um vê.
- Trocar o authmode para `WIFI_AUTH_WPA2_WPA3_PSK` (o SAE do softAP está habilitado no sdkconfig) e usar `max_connection=1`.
- Impacto médio-alto · esforço pequeno · o WPA3 precisa de hardware.
- Fontes: https://github.com/nccgroup/singularity/wiki/Preventing-DNS-Rebinding-Attacks · https://www.etsi.org/deliver/etsi_en/303600_303699/303645/02.00.00_20/en_303645v020000a.pdf

**P1.10 Backup no portal cativo do Android** (web)
- Problema: o export por `blob:` e o import por `input file` não funcionam no CaptivePortalLogin (conferido no código do AOSP).
- O que fazer:
  - rota `GET /api/backup.json` com `Content-Disposition`, gerando o JSON em `web_api.cpp`, com teste;
  - `<textarea>` "colar backup" e botão "copiar";
  - faixa no topo com "abra http://192.168.4.1 no navegador".
- Impacto alto · esforço pequeno · precisa de hardware para validar.
- Fonte: https://android.googlesource.com/platform/packages/modules/CaptivePortalLogin/+/refs/heads/main/src/com/android/captiveportallogin/DownloadService.java

**P1.11 Atualizar pela porta USB nativa, com confirmação física** (web, concorrentes, segurança)
- Comando 4 no relatório 7, também acessível por menu ou combo: `usb_persist_restart(RESTART_BOOTLOADER)`, que já existe no core (`esp32-hal-tinyusb.c:726-738`).
- Botão "Atualizar firmware" no configurador.
- Corrigir `docs/gravar/index.html:47-49`, que diz que a porta USB não serve para gravar.
- O comando 4 e o de fábrica só executam depois de o jogador segurar Start no controle por cerca de 2 s. Senão, qualquer programa no PC regrava o controle, o que contradiz o README:226.
- Número mágico (ex.: 'L','V') mais a versão no relatório 7.
- Manter a instrução pela porta UART como alternativa.
- A issue 10857 não prova o bug citado na pesquisa. Testar na placa.
- Impacto alto · esforço médio · precisa de hardware.
- Fontes: https://gp2040-ce.info/usage/ · https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/usb-serial-jtag-console.html

**P1.12 PID próprio** (consoles, concorrentes)
- Problema: o modo HID usa 303A:1001, o mesmo ID do USB-Serial/JTAG da ROM.
- O que fazer:
  - pedir um PID pelo formulário de issue do `espressif/usb-pids` (não é por PR);
  - usar `kVidHid`/`kPidHid` em `usb_saida.cpp`;
  - restringir a regra udev ao PID. O filtro do WebHID pode ficar como está.
- Não prometer reconhecimento automático no Steam: para isso falta o PR ao SDL_GameControllerDB, depois de testar em hardware.
- O pedido é pré-requisito do SInput (P2).
- Impacto médio-alto · esforço pequeno · não precisa de hardware.
- Fonte: https://github.com/espressif/usb-pids

**P1.13 Debounce resistente a ruído e holdoff configurável** (latência, PCB)
- No `Debouncer`, uma confirmação opcional (padrão desligada): o nível novo precisa se repetir numa leitura 20–50 µs depois. Avaliar a confirmação também na soltura das direções.
- Contar na telemetria os pulsos curtos.
- Modo assimétrico como opção.
- O glitch filter de pino do S3 pode entrar porque é de graça, mas só corta pulsos de dezenas de ns. Não prometer imunidade.
- `kDebounceUs` vira um campo da `Config` (o `setHoldoff` já existe), com aviso de que 0 é só para Hall ou ótico. Subir `kProtocol` para 3.
- Medir por botão quanto dura a trepidação.
- Impacto alto · esforço pequeno-médio · não precisa de hardware.
- Fontes: https://docs.qmk.fm/feature_debounce_type · https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/peripherals/gpio.html

**P1.14 Instrumentação de latência que não altera o que mede, e documentação do pior caso** (latência)
- Em `latencyLoop` (`main.cpp:151-153`), trocar o `esp_rom_delay_us(100)` por inverter o nível do IO47 a cada relatório.
- Em `docs/latencia.md`:
  - documentar o pior caso de cerca de 2 bInterval (2 ms a 1 kHz, 4 ms no Mac);
  - corrigir a linha 5: há medições independentes de placas de luta (inputlag.science), só não de leverless.
- Impacto médio · esforço pequeno · não precisa de hardware.
- Fonte: https://inputlag.science/controller/results

**P1.15 Descritores testados no CI e contrato entre C++ e os dois JavaScripts** (qualidade, consoles, web)
- Extrair `kHidReportDesc` e `kSwitchReportDesc` para um header `constexpr`. Decodificar no CI com `hid-decode` e guardar um snapshot. Conferir o tamanho dos relatórios contra o que o descritor declara.
- No XInput, que não é HID, comparar os bytes com um descritor de referência.
- Extrair `getFeature`/`setFeature` para `lib/core/src/feature.cpp`, com testes Unity.
- Criar vetores fixos do formato v2 e rodar `node --test` sobre um `protocolo.js` comum aos dois `app.js`.
- Impacto médio · esforço médio · não precisa de hardware.
- Fontes: https://pypi.org/project/hid-tools · https://nodejs.org/api/test.html

**P1.16 Matriz de compatibilidade, "Status" no README e roteiro de teste em hardware** (consoles, documentação, concorrentes)
- Criar `docs/compatibilidade.md` com todas as células como "não testado": Windows, Linux, Steam Deck, Android, macOS, MiSTer, Switch, Switch 2 (HORIPAD 0F0D:0092), PS3 e adaptadores.
- Caixa de status logo abaixo dos badges do README.
- O roteiro inclui a dupla enumeração da ROM no boot e o `esp_restart` com cabo direto e com hub.
- Testar o HID atual no PS3, incluindo o botão PS, antes de pensar num driver DS3.
- Impacto alto · esforço pequeno · precisa de hardware para preencher.
- Fontes: https://gp2040-ce.info/faq/faq-console-compatibility/ · https://pokemonautomation.github.io/SetupGuide/ControllerGuide.html

**P1.17 BOM completa e com custo** (documentação, PCB)
- Faltam na BOM: 7 insertos M3 e 7 parafusos M3×8, TPU dos pés, lastro de 89×69×3 mm, ímãs 10×3 mm, acrílico, abraçadeiras, e as quantidades de botões de 30 e de 24 mm.
- Separar por versão, com preço em R$ datado e links. Os preços de `pesquisa-case.md` podem migrar para cá.
- Preencher os códigos LCSC em `hardware/fab/bom-jlcpcb.csv`.
- Impacto alto · esforço pequeno · não precisa de hardware.
- Fonte: https://learn.adafruit.com/leverless-controller/overview

**P1.18 Corrigir premissas erradas dos docs** (PCB, concorrentes, consoles, web)
- `pesquisa-melhorias.md:82`: o ADC contínuo/DMA só funciona no ADC1, que tem 10 canais. As opções para 17 sensores são multiplexador, ADC1 contínuo mais ADC2 oneshot (GPIO11–18, medindo se cabe em 1 ms) ou ADC externo. Também vale a regra dos 5 ms após o CHIP_PU.
- PS4/PS5: um MAX3421E daria a segunda porta host, mas exige placa nova, biblioteca fora do núcleo e controle licenciado. Continua fora do escopo.
- Xbox 360 com XSM3: fora do escopo pela regra de não usar chaves extraídas.
- Gravador: o Firefox 151+ tem Web Serial; o gravador também funciona no Chrome Android com cabo OTG; o iOS não funciona.
- Configurador: sem WebHID, apontar para o modo Wi-Fi.
- Impacto médio · esforço pequeno · não precisa de hardware.
- Fontes: https://raw.githubusercontent.com/espressif/esp-idf/release/v5.5/components/soc/esp32s3/include/soc/soc_caps.h · https://hacks.mozilla.org/2026/05/web-serial-support-in-firefox

**P1.19 Licenças separadas por tipo de obra** (documentação, arcade)
- MIT no código, CERN-OHL-P-2.0 no hardware e no case, CC BY 4.0 nas docs (permissiva, de acordo com a intenção atual).
- Pasta `LICENSES/`, `REUSE.toml` excluindo `vendor/`, e `reuse lint` no CI.
- Resolver o Vewlix, que vem de fonte CC-BY-SA: tirar as cotas do slagcoin ou dar a atribuição.
- Registrar a troca no CHANGELOG.
- Impacto alto · esforço pequeno · não precisa de hardware.
- Fontes: https://certification.oshwa.org/process/hardware.html · https://github.com/JasensCustoms/FightStickLayoutProject

**P1.20 Comunidade e segurança mínimas** (documentação, segurança)
- Issue forms em YAML (bug, relato de hardware, latência, recurso), PR template, CODE_OF_CONDUCT.
- SECURITY.md com o modelo de ameaças e a decisão de não ligar secure boot nem flash encryption, sem citar números de regravação. Ligar o Private Vulnerability Reporting.
- Topics, homepage, prévia social de 1280×640 e Open Graph.
- Trocar o meta refresh de `docs/index.html` por uma landing page.
- Ligar as Discussions.
- Impacto alto · esforço pequeno · não precisa de hardware.
- Fontes: https://docs.github.com/en/communities/using-templates-to-encourage-useful-issues-and-pull-requests/syntax-for-issue-forms · https://developers.google.com/search/docs/crawling-indexing/301-redirects

### P2: diferenciais fortes

**P2.1 Latência medida pelo próprio firmware, com histograma** (latência, web)
- Marcar o tempo da conclusão via o gancho `xfer_isr` (a callback em tarefa soma o atraso da tarefa usbd).
- Histograma log2 em `lib/core/src/latency_stats`, com p50, p99 e máximo, separando aperto e soltura.
- Medir a taxa de polling só com envio contínuo ligado pelo comando de medição, porque o firmware só envia na mudança.
- Expor o estado e as estatísticas num feature report lido a cerca de 16 Hz. Não usar input report: ele disputa o endpoint IN com o gamepad.
- Vale só no modo HID.
- Impacto alto · esforço médio · precisa de hardware.
- Fonte: https://hci.uni-regensburg.de/publications/on_the_latency_of_usb-connected_input_devices_2019

**P2.2 Bancada de latência aberta** (latência, qualidade)
- Começar com um analisador fx2lafw e `sigrok-cli` sobre o pulso do IO47.
- Depois, um segundo ESP32-S3 como host (esp-usb-latency-test).
- Publicar aperto e soltura separados, n ≥ 1000, e o GP2040-CE na mesma bancada.
- O Pico como host fica para depois da primeira placa. Tirar o item "IN tokens", que mede o host e não o controle.
- Impacto alto · esforço médio · precisa de hardware.
- Fontes: https://github.com/finger563/esp-usb-latency-test · https://sigrok.org/wiki/Sigrok-cli

**P2.3 Histograma do intervalo do laço** (latência)
- Trocar o `maxGapUs` por um histograma log2 com p99.
- Somar na telemetria a marca d'água de stack de cada tarefa e `esp_get_minimum_free_heap_size`.
- Mover a ISR do USB para outro núcleo só se a medição mostrar picos causados por ela.
- Impacto médio · esforço pequeno · precisa de hardware para medir.

**P2.4 Modo 4 direções e espelhamento de eixo** (arcade, concorrentes)
- Criar `filterFourWay` (a cardinal mais recente vence), aplicado depois do remap e da trava e antes do SOCD, com estado zerado ao trocar de perfil.
- `applyOrientation` 0..7 cobre giro mais espelho. O byte já cabe, mas é preciso mudar a validação no web_api e no configurador.
- Corrige chicote com cores trocadas sem refazer o remap nos 4 perfis.
- Impacto médio · esforço pequeno · não precisa de hardware.
- Fonte: https://github.com/OpenStickCommunity/GP2040-CE/blob/main/src/gamepad/GamepadState.cpp

**P2.5 Validador de conformidade do perfil** (regras)
- Avisos de DIRECAO_DUPLICADA, ATAQUE_DUPLICADO e DIRECAO_E_ALAVANCA, mostrados no WebHID, no Wi-Fi e no OLED.
- O limite de 11 ataques fica de fora até ler o CPT 2026.
- Criar `docs/torneio.md` e um "teste do juiz" na visão ao vivo que já existe.
- Impacto alto · esforço pequeno · não precisa de hardware.
- Fonte: https://www.snk-corp.co.jp/swc2026/rulebook_ver1_ptbr.pdf

**P2.6 Ordem dos botões no HID para Android e Linux, como opção** (consoles)
- Campo `layout HID`: PS3/DInput, o padrão de hoje, ou Android/Linux.
- Com a ordem atual, no Android R3 vira START e L3 vira SELECT.
- Duas tabelas em `report.cpp`, subir `kProtocol` e testar no SDL.
- Impacto médio · esforço pequeno · não precisa de hardware.
- Fonte: https://android.googlesource.com/platform/frameworks/base/+/refs/heads/main/data/keyboards/Generic.kl

**P2.7 Configurador WebHID: reconexão e alterações não salvas** (web)
- `getDevices()` e o evento `connect` para reabrir depois do padrão de fábrica ou de reconectar o cabo.
- Avisar que, depois de trocar para XInput ou Switch, a página só volta a ver o controle no modo HID.
- Estado "não salvo", `beforeunload`, leitura de volta comparada byte a byte e `forget()`.
- Impacto alto · esforço pequeno · não precisa de hardware.
- Fonte: https://developer.chrome.com/docs/capabilities/hid

**P2.8 OLED: protetor de tela, recuperação de I2C e desenho certo para cada versão** (display, robustez)
- Contraste no menu.
- Apagar depois de N minutos, mandando o primeiro aperto ao jogo.
- Deslocamento horizontal pela origem do desenho.
- Desligar a tela com o USB suspenso. A lógica de tempo fica em `lib/core`.
- Checar o retorno de `endTransmission`. Depois de N erros, `Wire.end/begin` e reenviar a init, com tentativas espaçadas. Usar `setTimeOut` curto.
- Layout STICK (alavanca com 8 Vewlix) desenhado a partir da máscara já girada.
- Aviso 2x ampliado ao aplicar um atalho.
- Na telemetria, percorrer os 17 botões com ←/→, com nome e GPIO.
- Impacto alto · esforço pequeno · não precisa de hardware.
- Fontes: https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf · https://github.com/OpenStickCommunity/GP2040-CE/blob/main/proto/config.proto

**P2.9 Histórico de entradas no OLED** (display, concorrentes)
- `InputHistory` em `lib/core`, alimentado pela máscara depois do SOCD, em notação numérica (236P).
- Intervalo em ms, com os frames como aproximação. O controle não sabe o frame do jogo.
- Impacto médio · esforço médio · não precisa de hardware.
- Fonte: https://gp2040-ce.info/add-ons/input-history/

**P2.10 LED de status visível e sem depender só de cor** (display)
- Antes de tudo, garantir que o LED apareça: furo ou guia de luz no case, ou só com `--acrilico`.
- Paleta sem o par vermelho/verde.
- Piscar devagar enquanto `!tud_mounted()`.
- As piscadas de confirmação por perfil ou SOCD são secundárias.
- Atualizar as tabelas de cores do README e de `montagem.md`.
- Impacto médio · esforço médio · precisa de hardware.
- Fonte: https://jfly.uni-koeln.de/color/

**P2.11 Modo teclado (6KRO boot)** (consoles, concorrentes)
- Uma interface com `TUD_HID_REPORT_DESC_KEYBOARD`, mapa fixo no padrão do GP2040-CE e R2 no boot.
- Mapa editável no perfil numa segunda etapa, com nova versão do protocolo.
- Não promete ganho no Mac.
- Impacto médio · esforço médio · não precisa de hardware.
- Fonte: https://github.com/OpenStickCommunity/GP2040-CE/tree/main/src/drivers/keyboard

**P2.12 Capture no Switch e subtipo de arcade stick no XInput** (consoles)
- Capture: ação da camada S1+S2 num botão livre (L2, R2, L3 ou R3), só no modo Switch. Não usar S1+A1.
- Subtipo do XInput: `ARCADE_STICK` (0x03), como opção, testado com `XInputGetCapabilities` antes de virar padrão.
- Impacto médio · esforço pequeno · o subtipo precisa de hardware.
- Fonte: https://github.com/OpenStickCommunity/GP2040-CE/blob/main/headers/drivers/xinput/XInputDescriptors.h

**P2.13 XInput composto, para configurar sem sair do XInput** (consoles)
- Opção fora do padrão: XInput com uma interface HID 0xFF00 e MS OS 1.0 com compatible ID `XUSB10`.
- Usar o PID próprio do P1.12, e não o VID da PowerA.
- O modo "auto" fica para depois.
- Impacto alto · esforço médio · precisa de hardware no Windows.
- Fonte: https://github.com/OpenStickCommunity/GP2040-CE/blob/main/src/usbfunctionmanager.cpp

**P2.14 Carrier v2 com proteção** (PCB)
- Barramentos duplos para placas a 22,86 e a 25,4 mm (YD-ESP32-S3).
- Bornes no lugar dos JST-XH, furação M3 e `--carrier` no case.
- Por canal: resistor em série de 220–470 Ω, footprint de pull-up externo e de 1 nF (τ≈45 µs só com o pull-up interno), e SRV05-4 com o VCC no 3V3.
- USB-C na carrier com USBLC6-2SC6 e 5,1 kΩ no CC. Os resistores de 22–33 Ω não vão na carrier (ou só como footprint de 0 Ω).
- Conector JST-NH de 5 pinos para a JLF, com footprint gerado por código, porque o KiCad não tem NH.
- Impacto alto · esforço médio · precisa de hardware.
- Fontes: https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/schematic-checklist.html · https://paradisearcadeshop.com/products/jst-nh-5pos-conn-h-5p-shf-aa

**P2.15 Fiação contra ruído** (PCB)
- Em `wiring.md` e `montagem.md`: GND em 2–3 ramos e trançado nos lances longos.
- Teste de fantasma com a telemetria aberta, friccionando os fios e com uma fonte chaveada por perto. Sem acendedor piezoelétrico.
- Impacto médio · esforço pequeno · precisa de hardware.

**P2.16 Case: abaixar a altura e proteger os auxiliares** (case)
- `--terminal bandeira`, com `FOLGA_TERMINAIS` de 10–12 mm. O terminal é sem isolamento e o 141352-1 está em falta, então citar um alternativo.
- Anel elevado ou rebaixo só em S1, S2 e A1, com verificação de distância. L3 e R3 ficam de fora, porque são botões de jogo.
- Apoio de palma e inclinação só como opção, com 0° como padrão.
- Impacto alto · esforço médio · precisa de hardware.
- Fontes: https://www.te.com/en/product-141352-1.html · https://evo.gg/rules/

**P2.17 Case: alavanca** (case, arcade)
- Alçapão no fundo para trocar o gate, verificado contra o lastro, as nervuras e os pés. Citar o GT-8F para a JLF silenciosa.
- `altura_montagem_mm` no relatório, com aviso fora de 22–26 mm, e régua no gabarito.
- Para baixar a bola, usar rebaixo maior ou haste mais curta. Espaçador sobe a bola e passa do `JLF_PAINEL_MAX`.
- Impacto alto · esforço pequeno-médio · precisa de hardware.
- Fontes: https://www.slagcoin.com/joystick/mounting_layering.html · https://focusattack.com/jlf-gt-y-octagonal-restrictor-plate-insert

**P2.18 Case: massa, layouts em JSON e gabarito de arte** (case, arcade)
- Massa e centro de gravidade no relatório, com o Hit Box Ultra (1,7 kg) como referência.
- `BOTOES` vira JSON, com os presets hitbox, espelhado e compacto. O preset Kitsune fica de fora até haver medida.
- Gabarito de arte com sangria e zona segura de 3 mm.
- Acrílico de 1,5 mm só se a trava for recalculada.
- Impacto médio · esforço pequeno · não precisa de hardware.
- Fonte: https://www.hitboxarcade.com/blogs/support/art-template-downloads

**P2.19 Inglês e guia visual** (documentação, web)
- `README.en.md` resumido, descrição do repositório bilíngue e i18n leve (`t()`) só no gravador e no configurador.
- Na página embutida, no máximo pt-BR + en escolhidos por `navigator.language`.
- 3 a 5 imagens dos passos de montagem a partir das capturas do visualizador.
- Mover o manual do usuário para `docs/uso.md`.
- Impacto alto · esforço médio · não precisa de hardware.
- Fonte: https://github.com/OpenStickCommunity/GP2040-CE/tree/main/www/src/Locales

**P2.20 Proveniência dos binários** (segurança)
- `attest-build-provenance` na release.
- No CI, comparar `manifest.json` com `VERSION`.
- Publicar o Pages a partir do `.bin` da release só depois da primeira tag.
- Impacto médio · esforço pequeno · não precisa de hardware.
- Fonte: https://docs.github.com/en/actions/how-tos/secure-your-work/use-artifact-attestations/use-artifact-attestations

**P2.21 Fuzzing** (qualidade, segurança)
- Depois de extrair o `feature.cpp`, um job agendado com `clang -fsanitize=fuzzer,address` sobre `decodeConfig`, o caminho de `setFeature`, `dnsAnswer` e o JSON.
- O ClusterFuzzLite é opcional.
- Impacto médio · esforço médio · não precisa de hardware.
- Fonte: https://llvm.org/docs/LibFuzzer.html

### P3: futuro e itens grandes

- **Hall effect.**
  - Começar pelo módulo puro: calibração, setores, histerese, 4-way e rapid trigger desligado por padrão.
  - Protótipo de 4 sensores no ADC1, para medir a amostragem.
  - Alavanca analógica (SASI) como modo de entrada à parte: IO4 e IO5 viram ADC sem pull-up, e as microchaves saem do chicote.
  - Na placa HE: RC por sensor antes do multiplexador e alimentação dos sensores ligada depois do boot.
  - A saída tem de ser sempre digital no modo torneio (EWC proíbe "linear inputs"). A legalidade do rapid trigger está em aberto.
  - Impacto alto · esforço grande · precisa de hardware.
  - Fontes: https://github.com/tomatoesong/HE_Leverless · https://github.com/Sharp-02/JLF-Sharp-Analog-Snap-In
- **Choc v1/v2 e switches MX.**
  - Placas de botão hot-swap (CPG135001S30, footprint híbrido v1/v2).
  - `--switch mx` com placa impressa e peça de calibração do recorte (13,8 a 14,1 mm).
  - Altura alvo de 28–32 mm. O limite real é a eletrônica.
  - Impacto alto · esforço grande · precisa de hardware.
  - Fonte: https://jlcpcb.com/partdetail/Kailh-CPG135001S30/C5333465
- **SInput.** Só depois do PID próprio e do registro no SDL e na HHL. Não usar o VID da Raspberry Pi. Impacto médio · esforço médio · precisa de hardware. Fonte: https://docs.handheldlegend.com/s/sinput/doc/sinput-hid-protocol-dev-SNSaEw36nc
- **Switch Pro (057E:2009) e Switch 2 Pro.** Esforço grande. Usa IDs da Nintendo e não aceita SOCD None. Fonte: https://github.com/OpenStickCommunity/GP2040-CE/tree/main/src/drivers/switchpro
- **Modo PS3/DS3.** Só se o teste do P1.16 mostrar falha do botão PS. Fonte: https://github.com/OpenStickCommunity/GP2040-CE/blob/main/src/drivers/ps3/PS3Driver.cpp
- **SOCD por eixo com "segunda entrada sem reativação" (estilo HayBox).** Os regulamentos cabem nos 5 modos atuais. Só fazer se houver demanda, com formato versionado. Fonte: https://github.com/JonnyHaystack/HayBox
- **Entrada direcional dupla (alavanca + botões).** O núcleo puro primeiro. Faltam pinos abaixo de 32 (só o 21 e o 3); exigiria ler `GPIO_IN1_REG` ou um expansor. Fonte: https://github.com/OpenStickCommunity/GP2040-CE/blob/main/src/addons/dualdirectional.cpp
- **Placa adaptadora de alavanca.** Primeiro JLF e Hayabusa, num rebaixo, com tampo restante + adaptadora ≤ 5 mm. Layout Astro City e versão canhota.
- **Placa integrada com ESP32-S3-MINI-1.** Longo prazo, depois da carrier v2. Fonte: https://jlcpcb.com/partdetail/C2913206
- **Variante com ESP32-P4 e USB High-Speed (125 µs).** Muda a placa e tira o Wi-Fi. Fonte: https://docs.espressif.com/projects/esp-usb/en/latest/esp32p4/usb_device.html
- **Switch: armar o relatório perto do próximo polling.** Experimento desligado por padrão, só depois de medir o polling real.
- **Tabela de partições própria.** NVS em 0x9000 com 0x5000, otadata em 0xE000, app único de 2–3 MB e coredump de 64 KB, tudo em 4 MB. Zera a configuração uma vez; anunciar no CHANGELOG.
- **Outros itens menores:**
  - DHCP opção 114, mantendo NODATA para AAAA e HTTPS;
  - PWA só para `docs/`, com `:focus-visible` e tema escuro;
  - teste de fumaça no Wokwi com o USB trocado por um stub;
  - certificação OSHWA depois da primeira unidade;
  - divulgação no r/fightsticks e no OpenStickCommunity/Hardware depois do primeiro teste real.

## 4. Duplicatas juntadas

- USB (remount, wakeup, suspend): consoles 3, robustez 6, display 4 → P1.4
- PID próprio: consoles 2, concorrentes 3 → P1.12
- Trava, boot lock e Bypass: regras 3 e 6, concorrentes 1, display 1 → P1.2
- Gravar pela USB e confirmação física: web 2 e 6, concorrentes 2, segurança 8 → P1.11
- `webRecvAll`: qualidade 10, segurança 3 → P1.9
- Plataforma fixa e cache: robustez 8, qualidade 1, segurança 5 e 6 → P1.6
- Sanitizers e fuzzing: qualidade 4 e 5, segurança 10 → P1.8 e P2.21
- Descritores e contrato JS: consoles 12a, qualidade 6 e 7, web 9 → P1.15
- Matriz de compatibilidade: consoles 8b e 12b, documentação 6, concorrentes 8 → P1.16
- Debounce: latência 3 e 4, PCB 5 → P1.13
- Telemetria ao vivo no WebHID: latência 1 e 7, web 3 → P2.1
- 4-way: arcade 1, concorrentes 10 → P2.4
- Histórico de entradas: display 5, concorrentes 6 → P2.9
- OLED I2C: robustez 9, display 3 → P2.8
- Gate e altura da bola: case 4 e 5, arcade 5 e 8 → P2.17
- Hall effect e ADC: PCB 1 e 8, concorrentes 11, arcade 3, regras 10 → P1.18 e P3
- Teclado: consoles 9, concorrentes 5
- Senha Wi-Fi: segurança 1, web 6
- SECURITY.md: segurança 9, documentação 3
- Licenças: documentação 1, arcade 10
- Reset reason: robustez 4, regras 7
- i18n: web 7, documentação 5
- Layouts: case 7, arcade 9

## 5. Descartadas

**Fracas:**
- SOCD por eixo para cumprir regulamentos (regras 5): todos os regulamentos cabem nos modos atuais.
- Compartilhar a configuração por link ou QR (web 11): não resolve o portal cativo e custa flash.
- Teste de mutação (qualidade 11): os testes de propriedade e a cobertura já dão o mesmo sinal.
- Modo plataforma estilo HayBox (concorrentes 9): fora do escopo, e a fonte é GPL-3.
- Menu com uma mão e Home longo (display 9): a confirmação já existe e o Home longo vaza para o jogo.
- Atalhos configuráveis (display 10): custo alto para benefício baixo.

**Incorretas ou já feitas (partes de sugestões):**
- Redefinir `tud_mount_cb` e demais callbacks: dá erro de "multiple definition".
- Soltar o claim dos endpoints em `xReset`: a TinyUSB já zera.
- Medir o polling pelas conclusões sem envio contínuo: o firmware só envia na mudança.
- Prometer que o glitch filter de pino filtra ruído de µs: ele corta só pulsos de dezenas de ns.
- Resistores de 22–33 Ω na carrier: a recomendação é junto ao chip.
- Espaçador para baixar a bola: faz o contrário.
- "O projeto não cumpre o Tekken": o modo Cima prioritário já atende.
- Teste pela Gamepad API: já existe no configurador.
- Isolar o cache por evento de PR: o GitHub já isola.
- NXDOMAIN para AAAA e HTTPS: quebraria o portal; o NODATA atual está certo.
- Senha derivada do MAC: o MAC é público (BSSID).
- "Web Serial só existe em Chromium": o Firefox 151 já tem.
- Teclado para contornar os 500 Hz do Mac: o limite vale para HID em geral.
- Preset de layout Kitsune: as medidas seriam palpite.
- Limite de 11 ataques: o texto do CPT 2026 não pôde ser conferido.
- Hash bit a bit pelo `CONFIG_APP_REPRODUCIBLE_BUILD`: não vale no core pré-compilado.
- Comparar o `.kicad_pcb` e o `fab/` byte a byte: têm IDs e datas que mudam a cada geração.

## 6. Próximos passos sugeridos

1. **P1.1:** corrigir o gravador web para usar `parts` e não apagar mais a NVS, e avisar na release.
2. **Um commit de correções baratas:** P1.2 (trava e menu sem OLED), o limite do `webRecvAll`, a troca do delay de 100 µs por inversão de nível, o `tud_disconnect` antes do `esp_restart` e o aviso de `menu.cpp:326`.
3. **P1.6 e P1.7:** fixar a plataforma, o PlatformIO e as actions, tirar o cache da release, conferir o sketch e as variantes no CI e fazer o ensaio da release. Tudo isso antes da primeira tag.
4. **P1.8 e P1.15:** testes de propriedade e conformidade, `native_asan`, extração do `feature.cpp`, descritores e contrato JS.
5. **P1.4, P1.5 e P1.16:** reenvio do estado USB e wakeup, watchdog e motivo do reset, proteção da configuração. Em seguida, a primeira montagem com o roteiro de teste preenchendo a matriz de compatibilidade e a primeira medição de latência (P1.14, depois P2.2).

Nenhum arquivo do projeto foi editado.
