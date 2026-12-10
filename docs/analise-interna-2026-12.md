# Análise interna do projeto (dezembro de 2026)

Base: commit `b519374` (versão 2.1.0 mais as rodadas 1 e 2, ainda não lançadas). Fontes: código, testes, documentação, CI, saídas do case, hardware, CHANGELOG e os relatórios `docs/pesquisa-melhorias-2026-12.md` e `-r2.md`. Doze frentes de análise e dois verificadores. Entram aqui só os achados confirmados pelos verificadores e as lacunas que eles acrescentaram. **Nada foi testado em hardware.** Toda evidência vem de leitura de código, de builds e testes nativos, de harnesses no scratchpad (`/tmp/claude-0/s/454577967746/scratchpad/analise/`) e de consultas públicas ao site e à API do GitHub.

## Resumo executivo

- O núcleo puro (`lib/core`) está maduro: 143 testes nativos, cobertura de 97,2% em linhas e 88,3% em ramos, fuzz, vetores C++ x JS (diferencial de 20 mil blobs sem divergência de conteúdo), releases atestadas, SBOM e geração de hardware e case por código.
- Os riscos se concentram **fora** do núcleo testado. `main.cpp`, `web_mode.cpp` e `usb_saida.cpp` (3.833 linhas sem teste no PC) guardam a ordem da cadeia de entrada, a trava e a gravação. Foi ali que apareceram os bugs de interação: orientação x menu, alternar x camada, entrada presa travando a gravação e a reaplicação dos GPIOs.
- **Hoje o caminho de um usuário novo no site está quebrado.** O gravador grava um build local de protocolo 3 rotulado 2.1.0, e o configurador publicado só aceita o protocolo 4. Há também links 404 na landing e no aviso de licenças.
- Robustez da configuração: a cópia A/B pode ser contaminada pelo blob cru da NVS. Um único enum desconhecido no bloco global descarta os 4 perfis. O merged.bin não zera a configuração, ao contrário do que a documentação diz. E as respostas "executado" e 204 chegam antes de qualquer confirmação de gravação.
- Release e CI: a release não exige que o commit tenha passado no CI e publica só 4 das 10 peças do case. Fuzz e checagem de links nunca rodam no fluxo real (push direto no main).
- Integração placa x case: o case não modela os conectores da carrier v2.1 (Brook, jacks, trava). Os jacks J30–J32 ficariam virados para dentro.
- Total: **130 itens** (8 P1, 48 P2 e 74 P3), mais 16 descartados ou fundidos.

## Tabela de prioridades

| ID | Título | Tipo | Esforço | Frente |
|---|---|---|---|---|
| A-P1.1 | S2 preso prende o controle num laço eterno de modo Wi-Fi, sem aviso de entrada presa | robustez | P | nucleo-logica |
| A-P1.2 | Site sem saída: o gravador grava protocolo 3 ("2.1.0") e o configurador exige protocolo 4 | bug | M | docs-consistencia / produto |
| A-P1.3 | "O merged.bin apaga a configuração" é falso: a cópia A/B restaura tudo, inclusive a trava | inconsistencia | P | produto-sugestoes |
| A-P1.4 | Configurador: ao reconectar, a config nova do controle vira "não salva" e Salvar a sobrescreve | bug | P | web-paginas |
| A-P1.5 | Links 404 no Pages publicado (landing e licenças do gravador) | bug | P | web-paginas |
| A-P1.6 | A release publica só 4 das 10 peças de impressão do case padrão | bug | P | ci-release |
| A-P1.7 | release.yml não exige CI verde nem repete as conferências de gerados | robustez | M | ci-release |
| A-P1.8 | O case não modela os conectores da carrier v2.1, e os jacks J30–J32 ficam virados para dentro | inconsistencia | M | case-mecanica |
| A-P2.1 | Entrada presa bloqueia gravação, reaplicação de GPIO (ESD), autoteste, apagar crash e menu | robustez | M | nucleo-logica |
| A-P2.2 | Mudar a ORIENTACAO no menu tira o cursor do item | bug | P | nucleo-logica |
| A-P2.3 | ScreenSaver em µs de 32 bits: "120 min" nunca apaga e a tela reacende a cada 71,6 min | bug | P | nucleo-logica |
| A-P2.4 | Não há teste da cadeia completa do laço (ordem dos estágios só em main.cpp, duplicada no Wi-Fi) | teste | M | nucleo-logica |
| A-P2.5 | A gravação adiada pode cair no meio da partida (quietude contada desde o pedido) | robustez | P | nucleo-logica (lacuna) |
| A-P2.6 | Cópia A/B contaminada pelo blob cru da NVS, e NVS inválida não tenta restaurar | bug | M | config-protocolo |
| A-P2.7 | Enum desconhecido no bloco global descarta a config inteira (4 perfis) | robustez | M | config-protocolo |
| A-P2.8 | "Executado"/204 sem gravação confirmada; falha de NVS, modo seguro e somente leitura invisíveis | robustez | M | config-protocolo |
| A-P2.9 | Latência "leitura → conclusão USB" subestimada com a medição contínua | bug | P | plataforma-usb |
| A-P2.10 | Trocar a senha padrão libera a API, mas o AP aceita a senha antiga até reiniciar | seguranca | P | plataforma-perifericos |
| A-P2.11 | Inatividade do Wi-Fi renovada por qualquer pedido HTTP (portal cativo, fundo) | inconsistencia | P | plataforma-perifericos |
| A-P2.12 | Regras de Host/Origin (anti DNS rebinding) sobrevivem a mutantes; invariante do fuzz é tautológico | teste | P | testes-cobertura |
| A-P2.13 | Caminho "conclusão perdida" do UsbTiming sem teste, e um desencontro zera a medição | teste | P | testes-cobertura |
| A-P2.14 | Só o S1+S2+↑ dos atalhos de SOCD é testado | teste | P | testes-cobertura |
| A-P2.15 | "Exportar backup" grava a edição não salva, mesmo inválida | bug | P | web-paginas |
| A-P2.16 | Treino: reconexão depois de reinício acusa ~65 mil "entradas perdidas" | bug | P | web-paginas |
| A-P2.17 | Overlay via Gamepad API no modo HID ignora o hat e fixa o layout HID 0 | bug | M | web-paginas |
| A-P2.18 | Estado da trava velho nas duas páginas, e o erro "travado" do Wi-Fi ignora a chave LOCK | inconsistencia | P | web-paginas |
| A-P2.19 | Formulário e lógica de edição duplicados (Wi-Fi x WebHID), já divergentes | manutencao | M | web-paginas |
| A-P2.20 | Lacunas no Playwright; o Wi-Fi é testado contra a fonte crua e um CSP copiado | teste | M | web-paginas |
| A-P2.21 | Dependabot do /case sem versão de Python do lock; numpy 2.5 exige 3.12, e o .venv-cad é 3.11 | bug | P | ci-release |
| A-P2.22 | subir_versao.sh contradiz o fluxo do gravador e sai com 0 quando falha | inconsistencia | P | ci-release |
| A-P2.23 | Release que falha depois do rascunho não pode ser reexecutada | robustez | P | ci-release |
| A-P2.24 | Fuzz, links e SVG só em pull_request, e o projeto não usa PR | teste | P | ci-release |
| A-P2.25 | hid-kernel, gravador e fatiar ficam verdes sem testar nada | robustez | P | ci-release |
| A-P2.26 | "4 direções proibido nos jogos SNK" ausente de uso.md e dos textos do validador | inconsistencia | P | docs-consistencia |
| A-P2.27 | Lastro: espessura, quantidade e massa divergentes; a 2ª chapa não cabe no arcade stick | inconsistencia | P | docs-consistencia |
| A-P2.28 | Instruções da Arduino IDE sem Flash Size e Partition Scheme (CI usa 8 MB) | documentacao | P | docs-consistencia |
| A-P2.29 | SECURITY.md afirma que o binário do gravador vem do Actions; hoje é um build local | seguranca | P | docs-consistencia |
| A-P2.30 | Flag digitada errada no gerar_case.py é ignorada e regenera o padrão | bug | P | case-mecanica |
| A-P2.31 | --carrier-v2 --apoio-palma falha com mensagem enganosa (o apoio tapa o USB-C) | robustez | P | case-mecanica |
| A-P2.32 | case/saida ocupa 81% do histórico; STL duplica o 3MF e o STEP muda a cada geração | manutencao | M | case-mecanica |
| A-P2.33 | Nada confere que a saída versionada do case é a que o gerador produz | robustez | M | case-mecanica |
| A-P2.34 | carrier_v2 sem prévia; usb_painel_alavanca_oled só mostra a base | bug | P | case-mecanica |
| A-P2.35 | Massas e contagens de parafusos e insertos nos docs divergem dos relatórios | documentacao | P | case-mecanica |
| A-P2.36 | Blindagem do USB-C ligada ao GND por 34 mm de trilha de 0,25 mm e um 0 Ω | robustez | P | hardware-pcb |
| A-P2.37 | TVS do VBUS e C20 a 10–16 mm do J5, e os docs dizem "no conector" | inconsistencia | M | hardware-pcb |
| A-P2.38 | Conectores opcionais da v2.1 a 47–86 mm do SRV05-4 que os protege | robustez | M | hardware-pcb |
| A-P2.39 | Ordem do EXP é o inverso da do módulo OLED dos docs (cabo reto inverte a alimentação) | bug | P | hardware-pcb |
| A-P2.40 | conferir_regeneracao não compara trilhas, zonas nem Gerbers; a release usa o fab/ versionado | teste | M | hardware-pcb |
| A-P2.41 | LOCK (IO21) e I2C (41/42) fixos no gerador, sem conferência contra o pins.h | teste | P | hardware-pcb |
| A-P2.42 | Gerados versionados sem .gitattributes: 2 booleanos viram um diff de 2.000 linhas | manutencao | M | arquitetura-manutencao |
| A-P2.43 | JSON do Wi-Fi sem contrato comum; nomes divergem (primeiro_par x par_a/par_b) | inconsistencia | M | arquitetura-manutencao |
| A-P2.44 | Sketch da Arduino IDE depende de listas manuais e hacks de protótipo | manutencao | M | arquitetura-manutencao |
| A-P2.45 | Buzzer, UART do overlay e LED da DevKitC-1 v1.1 só funcionam recompilando | sugestao | M | produto-sugestoes |
| A-P2.46 | Sem OLED, nada avisa que o perfil está fora da regra quando a trava liga | sugestao | P | produto-sugestoes |
| A-P2.47 | Treino de execução só funciona no modo HID; o modo recomendado no PC é XInput | sugestao | M | produto-sugestoes |
| A-P2.48 | Relato de hardware sem atalho: o configurador tem os dados e o usuário copia à mão | sugestao | P | produto-sugestoes |
| A-P3.1 | Alternar continua indo ao jogo durante a camada S1+S2 | inconsistencia | P | nucleo-logica |
| A-P3.2 | FourWayFilter com estado velho ao religar o 4 direções no mesmo perfil | robustez | P | nucleo-logica |
| A-P3.3 | Ligar a trava pela camada mostra o estado duas vezes, e a 1ª sequência é cortada | inconsistencia | P | nucleo-logica |
| A-P3.4 | Constantes duplicadas (kBits = 17, `% 3`, `% 4`) sem static_assert | manutencao | P | nucleo-logica |
| A-P3.5 | Leitura A/B limitada a 256 bytes sem static_assert; planWrite volta a seq = 1 | bug | P | config-protocolo |
| A-P3.6 | Modo 10 (XInput composto): configurador não salva, e estatísticas e histórico congelados | inconsistencia | P | config-protocolo |
| A-P3.7 | Protocolo 4 sem campo de capacidades (máximos aceitos pelo firmware) | sugestao | M | config-protocolo |
| A-P3.8 | fuzz_backup_slot quase nunca chega a restore()/decodeConfig | teste | P | config-protocolo |
| A-P3.9 | C++ aceita bloco com bytes a mais e o JS recusa | inconsistencia | P | config-protocolo |
| A-P3.10 | fuzz_set_feature sem os IDs 10/11, sem publish externo e com 2 sementes | teste | P | config-protocolo |
| A-P3.11 | staged_ do WebHID sobrevive a mudanças feitas no controle | robustez | P | config-protocolo |
| A-P3.12 | parseBackupBlob é código morto, duplicado na cópia Arduino | manutencao | P | config-protocolo |
| A-P3.13 | pedido-pid.md cita os report IDs 2-8 (o real é 0 e 2-11) | documentacao | P | config-protocolo |
| A-P3.14 | Cópia A/B regravada no boot com blob v1-v3 cru | inconsistencia | P | config-protocolo (lacuna) |
| A-P3.15 | Relatório de travamento sem o elf_sha256 do firmware que travou | robustez | P | plataforma-usb |
| A-P3.16 | O pino "lido pelo host" inverte em toda conclusão (EP0, OUT), e a doc o usa como polling | inconsistencia | P | plataforma-usb |
| A-P3.17 | UsbTiming::onIsrComplete é código morto testado; a regra real não tem teste | manutencao | M | plataforma-usb |
| A-P3.18 | Build composto: string descriptor própria perde strings e corta em 63 caracteres | bug | P | plataforma-usb |
| A-P3.19 | Decisões "só HID" usam config.mode e não o modo enumerado | robustez | P | plataforma-usb |
| A-P3.20 | Apagar o core dump sem quietude nem prazo, e 64 KB sem alimentar o WDT | robustez | P | plataforma-usb |
| A-P3.21 | Config (196 B) construído e spinlock tomado em toda volta do laço | desempenho | P | plataforma-usb |
| A-P3.22 | bcdDevice quebra com MINOR ou PATCH ≥ 10 | robustez | P | plataforma-usb |
| A-P3.23 | Tela Wi-Fi do OLED corta senhas de 16-23 letras e põe o SSID em maiúsculas | bug | P | plataforma-perifericos |
| A-P3.24 | Fábrica apaga a NVS antes da cópia A/B (queda de energia desfaz) | robustez | P | plataforma-perifericos |
| A-P3.25 | Retorno de httpd_register_uri_handler ignorado com folga de 2 handlers | robustez | P | plataforma-perifericos |
| A-P3.26 | Origin com mais de 95 caracteres tratado como ausente (falha aberta) | seguranca | P | plataforma-perifericos |
| A-P3.27 | rgbLedWrite bloqueia o laço e inicializa o RMT na 1ª volta | desempenho | P | plataforma-perifericos |
| A-P3.28 | UART do overlay sem reenvio periódico | sugestao | P | plataforma-perifericos |
| A-P3.29 | Sem partição spiffs, a cópia A/B some sem aviso | robustez | P | plataforma-perifericos |
| A-P3.30 | Tarefas criadas sem checar o retorno; DNS gira sem pausa em erro | robustez | P | plataforma-perifericos |
| A-P3.31 | LED, buzzer e telas do OLED sem teste no PC | teste | M | plataforma-perifericos |
| A-P3.32 | Código morto (ledsPlanActive, oledPresent) e status 202/204 divergente na doc | manutencao | P | plataforma-perifericos |
| A-P3.33 | Propriedade de ida e volta não sorteia os campos do v4 | teste | P | testes-cobertura |
| A-P3.34 | Sementes de fuzz desatualizadas ou ausentes; o driver gcc ignora o corpus | teste | P | testes-cobertura |
| A-P3.35 | Menu: menor cobertura de ramos (82%) e fora de fuzz e propriedade | teste | P | testes-cobertura |
| A-P3.36 | Volta do relógio de µs testada só no debounce e na telemetria | teste | P | testes-cobertura |
| A-P3.37 | quatro_direcoes/fourWayAllowedBy é dado morto (o commit d00965f não muda comportamento) | inconsistencia | P | testes-cobertura / arquitetura |
| A-P3.38 | Teste regras.json x ruleset.h ignorado em silêncio sem o arquivo | robustez | P | testes-cobertura |
| A-P3.39 | Limites de cobertura frouxos e nenhum limite no JS | manutencao | P | testes-cobertura |
| A-P3.40 | Overlay, treino e visualizador só em pt; gravador ignora ?lang= | inconsistencia | M | web-paginas |
| A-P3.41 | Página do Wi-Fi: fetch sem timeout, sem nova tentativa e polling com aba escondida | robustez | P | web-paginas |
| A-P3.42 | Treino (reação): "Cedo demais!" falso e antecipação não detectada fora do HID | bug | P | web-paginas |
| A-P3.43 | Conexão WebHID copiada em 3 páginas com critérios diferentes | manutencao | M | web-paginas |
| A-P3.44 | Service worker com lista e VERSAO à mão, sem teste | robustez | P | web-paginas |
| A-P3.45 | pages.yml junta o configurador do main com o firmware da release sem checar o protocolo | inconsistencia | M | ci-release |
| A-P3.46 | Cache do PlatformIO com a mesma chave nos jobs native e ESP32 | desempenho | P | ci-release |
| A-P3.47 | Conferências copiadas entre ci.yml e release.yml já divergem; sem pipefail | manutencao | P | ci-release |
| A-P3.48 | SBOM perde ESP-IDF e TinyUSB sem avisar | robustez | P | ci-release |
| A-P3.49 | pages.yml escolhe a "última estável" pela data de criação | robustez | P | ci-release |
| A-P3.50 | Versões fixadas fora do Dependabot (KiCad, arduino-cli, osv, case/testes) | manutencao | M | ci-release |
| A-P3.51 | CI sem filtro de caminho nem timeout; release gera 38 variantes em série | desempenho | M | ci-release |
| A-P3.52 | Conferência do rascunho da release só verifica o SHA do -app.bin | robustez | P | ci-release (lacuna) |
| A-P3.53 | Menu do OLED no uso.md fora de ordem e incompleto | documentacao | P | docs-consistencia |
| A-P3.54 | acessibilidade.md trata os jacks como "proposta" e erra o ponto de ligação | inconsistencia | P | docs-consistencia / hardware |
| A-P3.55 | CONTRIBUTING aponta o gerador de vetores do protocolo 3 e omite suítes | documentacao | P | docs-consistencia |
| A-P3.56 | Temperatura do inserto contraditória (220 °C x impressão + 10 °C) | inconsistencia | P | docs-consistencia |
| A-P3.57 | Status do PID contraditório entre três documentos | inconsistencia | P | docs-consistencia |
| A-P3.58 | "folga_eletronica_ao_tampo_mm" é tautologia (sempre 3,0) | teste | P | case-mecanica |
| A-P3.59 | Recusas de combinação sem teste; a emenda ignora chave e jacks | teste | M | case-mecanica |
| A-P3.60 | --variantes sequencial (~30 min) e para na 1ª falha | desempenho | P | case-mecanica |
| A-P3.61 | Docstring do gerador e README desatualizados quanto às flags | documentacao | P | case-mecanica |
| A-P3.62 | Valor, LCSC e descrição da BOM em três lugares sem conferência | manutencao | P | hardware-pcb |
| A-P3.63 | 5V da DevKit sem orçamento de queda (SS14, PTC, capacitância) | robustez | P | hardware-pcb |
| A-P3.64 | Pads de acesso para IO47, IO39/40 e EN/IO0 na carrier | sugestao | P | hardware-pcb |
| A-P3.65 | Três enums de comando e a política da trava espalhada em 5 lugares | manutencao | M | arquitetura-manutencao |
| A-P3.66 | Testes organizados por rodada, não por módulo | teste | M | arquitetura-manutencao |
| A-P3.67 | Não há um comando único de conferência local | manutencao | P | arquitetura-manutencao |
| A-P3.68 | Ordem dos botões e fios do visualizador repetidos sem teste de igualdade | teste | P | arquitetura-manutencao |
| A-P3.69 | gerar_case.py: 4.272 linhas com estado global mutável | manutencao | G | arquitetura-manutencao |
| A-P3.70 | TinyUSB com todas as classes (~29 KB de RAM) e 5 KB fixos do web_mode | desempenho | G | arquitetura-manutencao |
| A-P3.71 | Ponte "RGB" do YD-ESP32-S3 não documentada | documentacao | P | produto-sugestoes |
| A-P3.72 | Sem dica de modo USB errado quando o host não configura | sugestao | M | produto-sugestoes |
| A-P3.73 | Bit de conformidade DIRECAO_E_ALAVANCA reservado e nunca gerado | manutencao | P | produto-sugestoes |
| A-P3.74 | README cita a DevKitC-1 nos passos de gravação (a BOM recomenda o YD) | documentacao | P | produto-sugestoes |

## P1

### A-P1.1 S2 preso prende o controle num laço eterno de modo Wi-Fi
- **Evidência:** `web_api.cpp:10-12` (isWebConfigCombo testa `held == btn::S2`) é avaliado com o `readRaw()` do boot em `main.cpp:1327-1330`, sem passar pelo BootComboGate. O gate de 5 s só existe em `bootCombos()` (`main.cpp:1333`). `comboMask = held` (`main.cpp:1330`) tira o S2 de `gStuck.begin` (`main.cpp:1341`). O modo Wi-Fi reinicia sozinho depois de 10 min (`web_mode.h:56`). `docs/uso.md:75` promete aviso de entrada presa.
- **Cenário:** o Start cola ou o fio do S2 encosta no GND. Em todo boot o controle sobe no modo Wi-Fi (sem USB de jogo), reinicia depois de 10 min e volta ao Wi-Fi, para sempre, sem aviso de PRESO.
- **Proposta:** aceitar o combo do Wi-Fi só se o S2 for solto em até `kComboReleaseUs` (usar o BootComboGate). Se não for solto, seguir no modo normal com `comboMask = 0`, para o S2 ser marcado SinceBoot. Teste nativo do gate.
- **Arquivos:** `firmware/lib/core/src/web_api.cpp`, `firmware/src/main.cpp`, `firmware/lib/core/src/boot_gate.h`, `docs/uso.md`.

### A-P1.2 Site sem saída: o gravador grava protocolo 3 ("2.1.0") e o configurador exige protocolo 4
- **Evidência:** o site no ar serve `configurar/protocolo.js` com `PROTOCOLO = 4` (`docs/configurar/protocolo.js:20`), que recusa qualquer outro (`:289-293`, "firmware antigo (protocolo N)"). Os `.bin` de `docs/gravar/firmware/` vieram de 05d5894, quando `feature.h` tinha `kProtocol = 3`. O manifest diz `2.1.0`. O catch de `app.js:365-367` zera `disp`, e o painel com "Atualizar firmware" (`index.html:223-227`) fica escondido. `strings` no app.bin não acha `SEM RADIO` nem `TRAVA CH`, que README e uso.md descrevem como atuais. O Pages ainda serve docs/ do branch (`pages.yml:48` depende de `PAGES_POR_ACTIONS`).
- **Cenário:** o usuário segue o montagem.md, grava pelo site e abre o configurador, que recusa o firmware. Atualizar só regrava o mesmo binário, e o aviso de versão nova não aparece (os dois dizem 2.1.0). Não consegue configurar nem testar a fiação.
- **Proposta:** (a) publicar uma 2.2.0-rc com o firmware do main e mudar o Pages para Actions; ou (b) configurador aceitar o protocolo 3 em modo só leitura e teste de botões, e mostrar o painel de manutenção quando o protocolo for antigo. Avisar no topo do README e do uso.md que o manual descreve o firmware não lançado. Teste no CI comparando o protocolo do `.bin` servido com `PROTOCOLO`.
- **Arquivos:** `docs/gravar/manifest.json`, `docs/gravar/firmware/*`, `docs/configurar/protocolo.js`, `docs/configurar/app.js`, `.github/workflows/pages.yml`, `README.md`, `docs/uso.md`, `docs/montagem.md`.

### A-P1.3 "O merged.bin apaga a configuração" é falso: a cópia A/B restaura tudo
- **Evidência:** a tabela publicada põe a spiffs (cópia A/B) em 0x670000. `gerar_bin_web.sh:263-277` recusa merged maior que 4 MB, então o merged nunca alcança a spiffs. `main.cpp:1324-1325` chama `restoreFromBackup()` com a NVS vazia (`main.cpp:575-586` restaura a Config inteira, inclusive `lockMenu` e `mode`). Mesmo assim, `release.yml:159/170`, `uso.md:338` e `problemas.md:60` dizem que o merged "volta tudo ao padrão" ou "apaga a configuração".
- **Cenário:** o jogador grava o merged para zerar perfis estranhos ou a trava, e o controle volta com tudo igual ("configuração restaurada"). O problemas.md manda importar um .json antigo por cima de uma config restaurada mais nova (itens 2 e 4 separados).
- **Proposta:** corrigir os textos (o merged zera só a NVS e a senha). Para zerar de verdade: S1+S2+A1, "Padrão de fábrica" ou "apagar dispositivo" no gravador. Ou o merged leva setores 0xFF sobre a cópia A/B. Juntar os itens 2 e 4 do problemas.md e mostrar o seq da cópia restaurada na faixa do configurador.
- **Arquivos:** `firmware/tools/gerar_bin_web.sh`, `firmware/src/main.cpp`, `.github/workflows/release.yml`, `docs/uso.md`, `docs/problemas.md`.

### A-P1.4 Configurador: ao reconectar, a config nova do controle vira "não salva"
- **Evidência:** `docs/configurar/app.js:350-354` faz `base = lido` antes de `if (!naoSalvo() || !cfg)`. Por isso `naoSalvo()` compara o cfg velho com o controle novo. Reproduzido em `scratchpad/analise/web-paginas/reconecta.mjs` (Chrome com WebHID falso): sem edição, `nao-salvo hidden` vai de `true` a `false`, e o debounce continua 2500 mesmo com o controle já em outro valor.
- **Cenário:** o usuário muda algo pelo menu, pelo Wi-Fi ou por atalho, ou pluga outro controle. Ao reconectar, a página mostra a config antiga como alteração pendente, e Salvar sobrescreve o controle com dados velhos ou de outro aparelho.
- **Proposta:** calcular `sujo = cfg && base && hex(cfg) !== hex(base)` antes de trocar `base`, e manter o cfg só se `sujo` for verdadeiro. Se o controle mudou e havia edição, avisar e oferecer Descartar. Spec e2e "reconecta com relatório 2 diferente".
- **Arquivos:** `docs/configurar/app.js`, `firmware/web/test/e2e/configurador.spec.ts`.

### A-P1.5 Links 404 no Pages publicado
- **Evidência:** `docs/index.html:45-52` aponta para `uso/`, `problemas/`, `compatibilidade/`... (estilo MkDocs, que não existem em docs/). `docs/gravar/index.html:111` e `docs/gravar/app.js:80-82` apontam para `licencas/`, que só o `pages.yml:108-112` cria. Por curl: `uso/` e `gravar/licencas/THIRD_PARTY_NOTICES.txt` → 404, `uso.md` → 200.
- **Cenário:** "Manual de uso" e "Problemas comuns" dão 404. O aviso de licenças de terceiros (o core Arduino é LGPL-2.1) prometido pelo gravador não está disponível.
- **Proposta:** usar links que funcionem nos dois deploys (`uso.md` ou o GitHub) ou versionar `docs/gravar/licencas/`. Checagem de links relativos da landing e do gravador no links.yml.
- **Arquivos:** `docs/index.html`, `docs/gravar/index.html`, `docs/gravar/app.js`, `.github/workflows/pages.yml`.

### A-P1.6 A release publica só 4 das 10 peças do case padrão
- **Evidência:** `release.yml:230` copia só `tampo base teste_encaixe pes_tpu`. `gerar_case.py:4216-4231` exporta também teste_fixacao (e o macho dela), tampao_24, tampao_30 e guia_luz. `case/README.md:20` manda imprimir o teste_fixacao, e `docs/bom.md:68` lista a guia_luz. A v2.1.0 publicada levou só 3 STL. Os 3MF do padrão também ficam de fora.
- **Cenário:** quem monta pela release atestada fica sem a peça de calibração dos insertos e ímãs e sem a guia de luz, e precisa baixar do git sem atestação.
- **Proposta:** copiar `case/saida/*.stl` e `*.3mf` (menos montagem_visualizacao) ou ler a lista de peças de um `relatorio.json`. Conferir contra as tabelas do README.
- **Arquivos:** `.github/workflows/release.yml`, `case/gerar_case.py`, `case/README.md`, `docs/bom.md`.

### A-P1.7 release.yml não exige CI verde nem repete as conferências de gerados
- **Evidência:** o job firmware (`release.yml:52-118`) não roda `gerar_pagina.py --conferir`, `gerar_sketch.py --conferir`, `conferir_descritores.py`, `conferir_pinos.py` nem `conferir_vendor.py` (job `gerados`, `ci.yml:33-47`). O gatilho é `push: tags`, sem `needs` nem consulta de status, e nada confere se a tag está no main. `hardware/fab/*` vai para o zip sem regenerar (`release.yml:281`).
- **Cenário:** web_page.h desatualizado, CI vermelho no main, e mesmo assim a tag gera uma release imutável com a página velha embutida no `.bin`.
- **Proposta:** no início do job, `git merge-base --is-ancestor $GITHUB_SHA origin/main`, rodar as cinco conferências (ou reaproveitar o ci.yml via `workflow_call`), ou consultar os check-runs do commit e falhar se algum não estiver em success.
- **Arquivos:** `.github/workflows/release.yml`, `.github/workflows/ci.yml`.

### A-P1.8 O case não modela os conectores da carrier v2.1, e os jacks ficam virados para dentro
- **Evidência:** `partes_eletronica_v2` (`gerar_case.py:2441-2464`) modela só bornes, NH, EXP, USB-C, barras e DevKit. O grep por J30, Brook ou J6 no case é vazio. `recalcular_alturas` (`:537`) usa max(9,2; 14,9; 8,5), e o Brook com plugue tem ~17,5 mm (`hardware/README.md:83`). Os jacks J30–J32 têm a boca em y = 0 (`README:86`). Com `ADAPT_SV = -1` (`:139-145`, `:788`), essa borda fica virada para dentro do case. As cotas da carrier estão copiadas à mão de `gen_board.py:35-76` (hoje batem com o .kicad_pcb, mas sem nenhuma conferência).
- **Cenário:** quem monta os jacks da placa não consegue plugar a chave assistiva, porque a boca fica dentro da caixa, entre os conectores dos botões. Plugue do Brook ou do J8 junto das nervuras sem que `verificar()` perceba. Uma mudança de cota na carrier deixa o case velho sem nenhum CI acusar.
- **Proposta:** acrescentar os corpos de J6 (com plugue), J7, J8 e J30–J32 (com o envelope do P2) a `partes_eletronica_v2` e a `verificar()`/`Z_TOPO_ELETRONICA`. Documentar que J30–J32 não servem com o case, ou movê-los para a borda da frente na v2.2. Script `conferir_carrier_case.py` que lê o `.kicad_pcb` e compara com as constantes do case, rodando em hardware.yml e case-variantes.yml.
- **Arquivos:** `case/gerar_case.py`, `hardware/scripts/gen_board.py`, `hardware/README.md`, `docs/case-variantes.md`, `docs/acessibilidade.md`.

## P2

### A-P2.1 Entrada presa bloqueia gravação, reaplicação de GPIO (ESD), autoteste, apagar crash e menu
- **Evidência:** o StuckInputDetector só avisa e não tira nada de `physical`. Pontos afetados: `main.cpp:1493` com `save_scheduler.h:33` (gravação adiada nunca roda); `main.cpp:1497` e `:1198` (IdleTicker e `reapplyGpio`, `main.cpp:214-232`, só com `physical == 0`, e `updateStacks()` congela junto); `main.cpp:1426` (autoteste do menu preso em "SOLTE OS BOTOES"); `main.cpp:937` (clearCrashLoop); `menu.cpp:331` e `hold_confirm.cpp:18` (igualdade exata).
- **Cenário:** uma ESD deixa um GPIO "apertado". O detector mostra PRESO, mas a reaplicação que consertaria o pino nunca roda. Com um fio em curto, as mudanças por atalho ou WebHID nunca gravam e se perdem ao desligar. Menu, TELEMETRIA e AUTOTESTE ficam inacessíveis.
- **Proposta:** `quiet = physical & ~gStuck.mask()` em gSave.due, IdleTicker, gMenuShortTest e clearCrashLoop. No IdleTicker, forçar a conferência dos pinos da máscara presa (ler os registradores não custa nada). Menu e HoldConfirm recebem a máscara já sem os bits presos. Testes nativos.
- **Arquivos:** `firmware/src/main.cpp`, `firmware/lib/core/src/save_scheduler.h`, `menu.cpp`, `hold_confirm.cpp`, `stuck_input.{h,cpp}`.

### A-P2.2 Mudar a ORIENTACAO no menu tira o cursor do item
- **Evidência:** `main.cpp:1404/1420` entregam ao menu a entrada `applyOrientation(physical, config.orientation)` recalculada a cada volta. `menu.cpp:227-228/247` muda a orientação na hora. A direção ainda segurada chega girada e `menu.cpp:351-353` a conta como aperto novo. Harness `analise/nucleo-logica/t2.cpp`: em 16 de 16 toques o cursor cai em TRAVA ou ALTERNAR.
- **Cenário:** para chegar a 90°, o jogador precisa voltar ao item várias vezes. Com o cursor em TRAVA, um toque liga a trava sem querer.
- **Proposta:** depois de mudar kOrientation, `ignore_ |= btn::DIRECTIONS` (ou usar a orientação de `gBeforeMenu` com o menu aberto). Teste que simula o laço com a orientação realimentada.
- **Arquivos:** `firmware/lib/core/src/menu.cpp`, `firmware/src/main.cpp`, `firmware/test/test_core/test_main.cpp`.

### A-P2.3 ScreenSaver em µs de 32 bits: "120 min" nunca apaga e a tela reacende a cada 71,6 min
- **Evidência:** `screen_saver.cpp:13-14` subtrai em uint32 (máximo de 4,29e9 µs) e compara com `sleepMin * 60000000ull`. `kSleepSteps` oferece 120 (`menu.cpp:69`, `config.h:135`). Harness: `120min: NUNCA dormiu em 300 min`. Com 10 min a tela acorda sozinha aos 71,6, 143,2 e 214,8 min. Mesmo defeito em `input_log.cpp:12` e `input_history.cpp:39`: a saturação 0xFFFFFF nunca é atingida.
- **Cenário:** OLED aceso ~14% do tempo num setup parado, contrariando o protetor de burn-in. No treino, uma pausa de 2 h aparece como ~48 min.
- **Proposta:** usar ms derivados do relógio de 64 bits (`nowMs` já existe) ou só acordar com atividade. Saturar o dt do histórico. Testes de 150 min e de 4 h.
- **Arquivos:** `firmware/lib/core/src/screen_saver.cpp`, `input_log.cpp`, `input_history.cpp`, `firmware/src/main.cpp`.

### A-P2.4 Não há teste da cadeia completa do laço
- **Evidência:** a ordem debounce → orientação → confirmação → menu → hotkeys → remap → lock → toggle → Capture → 4 direções → SOCD só existe em `main.cpp:1400-1470`, com uma segunda cópia diferente em `webModeLoop` (`main.cpp:1113-1116`). A máquina da chave LOCK (`main.cpp:446-451`, `675-733`, `1416`, `1436`) e o `clockMs` (`main.cpp:159-161`), correções da R2, também ficam em src/, fora do `gcovr.cfg` (que filtra só lib/core). A-P2.2 e A-P3.1 só aparecem quando a cadeia é simulada.
- **Cenário:** reordenar estágios, alterar só uma das cópias ou voltar a `static_cast<uint32_t>(esp_timer_get_time())/1000` passa nos 143 testes.
- **Proposta:** extrair para lib/core `InputPipeline::step(...)` (usada pelos dois laços), `LockSwitch` (boot, poll, enforce, forStorage) e `msFromUs64`, com propriedades: nunca opostos na saída (exceto Bypass); camada, menu ou confirmação ⇒ saída 0 exceto CAPTURE; com 4 direções, nunca diagonal; chave fechada ⇒ lockMenu.
- **Arquivos:** `firmware/src/main.cpp`, `firmware/lib/core/src/` (novos), `firmware/test/test_propriedades/`.

### A-P2.5 A gravação adiada pode cair no meio da partida (lacuna do verificador)
- **Evidência:** `save_scheduler.h:22-34`: `due()` só confere `nowMs - lastChangeMs_ >= 1500` (contado a partir do pedido) e `physicalHeld == 0` naquela volta. Não guarda a última atividade. `test_r2:110-125` não cobre esse caso.
- **Cenário:** troca de perfil entre rounds. 1,5 s depois, numa volta sem botão apertado entre dois golpes, roda `nvs_commit` e o erase A/B, e o laço para de dezenas a centenas de ms em plena luta.
- **Proposta:** `noteInput(nowMs, physical)` e exigir `nowMs - max(lastChange, lastInput) >= kSaveQuietMs`. Teste com botões alternando a cada 100 ms. Combinar com A-P2.1.
- **Arquivos:** `firmware/lib/core/src/save_scheduler.h`, `firmware/src/main.cpp`, `firmware/test/test_r2/test_main.cpp`.

### A-P2.6 Cópia A/B contaminada pelo blob cru da NVS, e NVS inválida não tenta restaurar
- **Evidência:** `main.cpp:474-476`: LoadStatus::Invalid conta como found, então `restoreFromBackup()` (`main.cpp:1324`) não roda. Em seguida `main.cpp:1338` grava `gStored` cru como a cópia mais nova. Simulação em `analise/config-protocolo/load.cpp`: o boot grava o blob inválido no setor B (seq 6), a gravação seguinte põe o padrão no A (seq 7), e o restore devolve o padrão (os perfis "Tekken" somem).
- **Cenário:** voltar do env composto (modo 10) ou fazer downgrade apaga em definitivo as duas cópias boas. A R2-P1.8 marcada como "feito" não cobre esse caso.
- **Proposta:** restaurar também com Invalid (exceto Newer). Gravar na cópia só `encodeConfig(configForStorage())` de uma config com status Ok. Levar a decisão do boot para uma função pura testada (Empty, Invalid, Recovered, Newer, cópia corrompida).
- **Arquivos:** `firmware/src/main.cpp`, `firmware/lib/core/src/config_backup.{h,cpp}`.

### A-P2.7 Enum desconhecido no bloco global descarta a config inteira
- **Evidência:** `decodeGlobal` (`config.cpp:78`) falha com qualquer campo inválido, e `loadConfig` (`config.cpp:340-349`) responde Invalid sem tentar os perfis. `load.cpp`: modo=10, oled_layout=3 e hid_layout=2 dão status 3 (Invalid) com os perfis perdidos. Um enum ruim dentro de um perfil só reinicia aquele perfil.
- **Cenário:** um 2.2 acrescenta um valor de enum sem subir o formato e o jogador volta ao 2.1: perde remaps, nomes e SOCD dos 4 perfis, e na próxima gravação a perda fica permanente.
- **Proposta:** global tolerante campo a campo (fallback com o bit `badGlobal` e status Recovered). Regra em `config.h`: enum novo ⇒ subir `kFormatVersion` ou aceitar fallback. Vetor "modo 10 mantém os perfis".
- **Arquivos:** `firmware/lib/core/src/config.{h,cpp}`, `firmware/test/vetores/`.

### A-P2.8 "Executado"/204 sem gravação confirmada
- **Evidência:** `main.cpp:959-967`: Apply responde Done depois de só pedir a gravação. SaveReboot chama `flushSave`, que descarta o retorno de `saveConfig` (`main.cpp:544-551`). `saveConfig` devolve false no modo seguro, em somente leitura e com erro de NVS (`main.cpp:505-533`). No Wi-Fi, `webPostConfig` responde 204 (`web_mode.cpp:235-239`) e o laço descarta em silêncio se `configChangeAllowed` falhar (`main.cpp:1168-1174`). Os bytes de flags (`feature.h:155-162`) estão cheios. LoadStatus e badProfiles não chegam às páginas.
- **Cenário:** NVS cheia: a página diz sucesso, o controle reinicia no modo antigo. No modo seguro, o reinício por software zera o contador (`safe_mode.cpp`) e o controle volta com a config que travava. Em somente leitura, a página do Wi-Fi confirma "salvo".
- **Proposta:** `flushSave` devolver o resultado. SaveReboot com falha responde um status explícito e não reinicia. Recusar no handler do Wi-Fi quando readOnly. Publicar o resultado da última gravação e o LoadStatus do boot nos bits livres do diagnóstico (ID 10) e em `/api/estado`. As páginas esperam essa confirmação.
- **Arquivos:** `firmware/src/main.cpp`, `firmware/src/web_mode.cpp`, `firmware/lib/core/src/feature.h`, `docs/configurar/app.js`, `firmware/web/app.js`.

### A-P2.9 Latência "leitura → conclusão USB" subestimada com a medição contínua
- **Evidência:** `usb_saida.cpp:821-845`: com o endpoint ocupado, a mudança retorna em `:823` sem guardar a hora. Na volta aceita, `onArmed(scanUs)` recebe o `now` dessa volta (`main.cpp:1469`). `docs/latencia.md:33-35` promete medir a partir da leitura que mudou.
- **Cenário:** com 1 kHz, a espera média de ~0,5 ms pelo relatório em voo some da amostra (viés de ~30%), e o "% on time" fica otimista.
- **Proposta:** guardar `gChangeSeenUs` na primeira volta com `base != gLastHid` e passá-lo a `onArmed`. Documentar. Teste com uma simulação de endpoint ocupado.
- **Arquivos:** `firmware/src/usb_saida.cpp`, `firmware/src/main.cpp`, `docs/latencia.md`.

### A-P2.10 Trocar a senha padrão libera a API, mas o AP aceita a senha antiga até reiniciar
- **Evidência:** `web_mode.cpp:256` (`gWebDefaultPw = isDefault; // a rede troca no próximo boot`). O AP configurado em `web_mode.cpp:382` não é reconfigurado. O bloqueio `NeedNewPassword` (`web_api.cpp:84-90`) só olha a flag. `uso.md:256-258` não avisa.
- **Cenário:** o dono troca a senha e o celular sai da rede (a vaga única fica livre). Qualquer pessoa conecta com `leverless` e tem a API inteira (config, fábrica, backup).
- **Proposta:** reconfigurar o AP (`esp_wifi_set_config` + deauth) ou reiniciar depois do 204, ou manter o bloqueio até o boot. Atualizar uso.md e SECURITY.md.
- **Arquivos:** `firmware/src/web_mode.cpp`, `firmware/web/app.js`, `docs/uso.md`, `SECURITY.md`.

### A-P2.11 Inatividade do Wi-Fi renovada por qualquer pedido HTTP
- **Evidência:** `web_mode.cpp:71` (webGuard, antes da checagem de Host) e `:287` (webRedirect, `/*`) renovam `gWebLastUseUs`. O DNS próprio responde todo nome com 192.168.4.1. `uso.md:268` promete "10 minutos sem a página aberta". `web_mode.h:72` diz "sem nenhum pedido HTTP". A página também faz polling com a aba escondida (A-P3.41).
- **Cenário:** testes de portal cativo do Android e do Windows mantêm o rádio ligado indefinidamente e ampliam a janela de A-P2.10.
- **Proposta:** renovar só em pedidos Allow para `/api/*` e assets com Host 192.168.4.1, e não no redirect. Alinhar comentários e doc.
- **Arquivos:** `firmware/src/web_mode.{cpp,h}`, `docs/uso.md`.

### A-P2.12 Regras de Host/Origin sobrevivem a mutantes
- **Evidência:** gcovr por ramo: `web_api.cpp:42` [0,45], `:57` e `:52` têm ramos nunca tomados. Mutantes (sameName sem o `return false`, memcmp → true, `s[i+2] != '0'` → `== 0`) passam os 143 testes. O invariante de `fuzz_web_api.cpp:28` é tautológico (chama a própria `isAllowedHost`). O código atual está certo.
- **Cenário:** uma refatoração que aceite `Host: 203.0.113.9` (mesmo comprimento) ou `:81` reabre DNS rebinding contra `/api/config` e `/api/senha`, e o CI fica verde.
- **Proposta:** casos negativos com o mesmo comprimento ('leverlesx.local', '192.168.4.2'), portas erradas (':81', ':8080', ':8', ':8a', ':') e Origins https/IP vizinho. Oráculo independente no fuzz.
- **Arquivos:** `firmware/test/test_v3/test_main.cpp`, `firmware/test/fuzz/fuzz_web_api.cpp`.

### A-P2.13 Caminho "conclusão perdida" do UsbTiming sem teste, e um desencontro zera a medição
- **Evidência:** `usb_timing.cpp:65-66` nunca executa. `test_r2:72-81` arma 3 envios, chama reset e não afirma nada sobre `lost` (mutante sobrevive). Sonda `analise/testes-cobertura/t_lost.cpp`: com 2 conclusões a mais que os envios, `lost=5 press=0`. Depois de um desencontro, toda amostra é perdida até o próximo reset.
- **Cenário:** uma regressão no casamento por seq (já corrigido uma vez, CHANGELOG:146) passa no CI. Uma conclusão extra zera a medição sem aviso.
- **Proposta:** testar a corrida "conclusão antes de onArmed" e o excesso de conclusões. Ressincronizar em `onArmed` descartando pendentes com `seq <= doneSeq`.
- **Arquivos:** `firmware/lib/core/src/usb_timing.cpp`, `firmware/test/test_r2/test_main.cpp`.

### A-P2.14 Só o S1+S2+↑ dos atalhos de SOCD é testado
- **Evidência:** `hotkeys.cpp:123-134` (SocdNeutral, SocdLast, SocdFirst) sem execução. O mutante que troca → e ↓ em `kBindings` (`hotkeys.cpp:14`) sobrevive. `uso.md:67` documenta a tabela.
- **Cenário:** uma reorganização da tabela troca "Última vence" por "Primeira vence" sem nenhum teste falhar, o que é crítico para torneio.
- **Proposta:** teste orientado por tabela percorrendo toda a `kBindings` pela camada, comparando com a tabela do uso.md (ou com um vetor compartilhado com o JS).
- **Arquivos:** `firmware/lib/core/src/hotkeys.cpp`, `firmware/test/test_core/test_main.cpp`, `docs/uso.md`.

### A-P2.15 "Exportar backup" grava a edição não salva, mesmo inválida
- **Evidência:** `docs/configurar/app.js:530-531` chama `P.gerarBackup(cfg, ...)` sem `camposInvalidos`/`configValida`. `bk.mjs`/`bk2.mjs`: com o nome "Ação!" ou debounce -1, o arquivo é gerado e o `lerBackup` da própria página o recusa. No Wi-Fi o backup vem do que está gravado. `uso.md:287` diz que os dois são iguais.
- **Cenário:** o .json baixado não pode ser importado depois de um padrão de fábrica, e o backup se perde.
- **Proposta:** exportar `base` (o que está no controle) e avisar se houver edição pendente, ou validar antes. `gerarBackup` lançar erro com config inválida. Teste e2e.
- **Arquivos:** `docs/configurar/app.js`, `firmware/web/protocolo.js`, `docs/uso.md`.

### A-P2.16 Treino: reconexão depois de reinício acusa ~65 mil "entradas perdidas"
- **Evidência:** `docs/treino/app.js:24` cria `linha` uma vez, e `abrir()` não zera a âncora. `treino.js:54` calcula `delta = (rev - this.revisao) & 0xffff`. `linha.mjs`: 510 → 3 dá 65026 perdidas.
- **Cenário:** o cabo sai no meio do treino, e a sessão e o CSV ficam sujos com uma perda fictícia.
- **Proposta:** `linha.revisao = null` ao abrir. Tratar delta > 0x8000 como reinício. Teste.
- **Arquivos:** `docs/treino/app.js`, `docs/treino/treino.js`, `firmware/web/test/e2e/overlay-treino.test.mjs`.

### A-P2.17 Overlay via Gamepad API no modo HID ignora o hat e fixa o layout HID 0
- **Evidência:** `docs/overlay/app.js:133-141` (`mascaraDoPad`) usa `P.LAYOUT_HID[0]` e só `axes[0..1]`. No HID o D-pad vai no hat (`protocolo.js:408-412`). A Gamepad API é a fonte padrão e a única que funciona no OBS (`overlay/index.html:69-70`). `overlay.spec.ts:49` só testa o mapping standard.
- **Cenário:** streamer em HID no OBS: os botões acendem e nenhuma direção aparece. Com `layout_hid=1`, os botões aparecem trocados.
- **Proposta:** decodificar o hat como eixo (passos de 2/7), aceitar `?layout_hid=`, ou documentar a limitação. Spec com `mapping: ""`.
- **Arquivos:** `docs/overlay/app.js`, `docs/overlay/overlay.js`, `firmware/web/test/e2e/overlay.spec.ts`.

### A-P2.18 Estado da trava velho nas duas páginas, e o erro "travado" do Wi-Fi ignora a chave LOCK
- **Evidência:** `firmware/web/app.js:271` avalia `travado` só em `marcarEstado()`, e `mostrarEstado()` (`:183-231`, 16 Hz) não a chama. No WebHID, `travaChave()` vem de `info`, relido só em `lerTudo` (`docs/configurar/app.js:101-105, 142-143`). O texto "travado" do Wi-Fi (`app.js:33`) não fala da chave, e o do configurador (`textos-configurador.js:91`) fala.
- **Cenário:** o jogador fecha a chave LOCK com a página aberta, troca o modo, recebe 403 e a instrução errada (S1+S2+A1). No sentido inverso, os campos ficam bloqueados até recarregar a página.
- **Proposta:** chamar `marcarEstado()` quando `trava` ou `trava_chave` mudarem. No WebHID, atualizar pelo bit das estatísticas. Unificar o texto. Spec no wifi.spec.ts.
- **Arquivos:** `firmware/web/app.js`, `docs/configurar/app.js`, `firmware/web/test/e2e/wifi.spec.ts`.

### A-P2.19 Formulário e lógica de edição duplicados (Wi-Fi x WebHID)
- **Evidência:** `firmware/web/index.html:95-185` x `docs/configurar/index.html:47-167`. `marcarEstado`, `montarRemap`, `mostrarPerfil`, `marcarInvalidos` e `textoAutoteste` copiados nos dois `app.js`. Divergências: rótulo de 270°, opções sem `data-t` no Wi-Fi (ficam fixas em pt), conflito de remap anunciado ao leitor de tela só no configurador (`app.js:216`), `marcarInvalidos` do Wi-Fi sem nomear o campo (`:384`).
- **Cenário:** cada campo novo precisa ser feito duas vezes. Um usuário cego no Wi-Fi não fica sabendo do conflito de remap.
- **Proposta:** módulo comum `formulario.js` copiado pelo `gerar_pagina.py` (como protocolo, textos e controle) e `<option>` geradas a partir de tabelas em textos.js.
- **Arquivos:** `firmware/web/app.js`, `firmware/web/index.html`, `docs/configurar/app.js`, `docs/configurar/index.html`, `firmware/tools/gerar_pagina.py`.

### A-P2.20 Lacunas no Playwright; o Wi-Fi é testado contra a fonte crua e um CSP copiado
- **Evidência:** sem specs para fábrica e gravador, `salvarReiniciar`, autoteste, travamento, reconexão com dados diferentes, Wi-Fi offline ou sair, Gamepad não-standard, nem para visualizador e landing com axe. `serviceWorkers: "block"`. `wifi.spec.ts:10` copia à mão o CSP de `web_mode.cpp:149-151`, e `servir()` entrega os `.js` crus, não o conteúdo enxugado de `web_page.h`.
- **Cenário:** A-P1.4, A-P2.15, A-P2.16 e A-P2.17 passaram pelos 41 testes. Uma quebra do `enxugar()` (template literal de várias linhas) ou do CSP só aparece no aparelho.
- **Proposta:** servir no wifi.spec os assets descompactados de `web_page.h` e ler o CSP de `web_mode.cpp` por regex. Acrescentar os specs listados.
- **Arquivos:** `firmware/web/test/e2e/*.spec.ts`, `firmware/web/playwright.config.ts`, `firmware/tools/gerar_pagina.py`.

### A-P2.21 Dependabot do /case sem versão de Python do lock
- **Evidência:** `case/requirements.txt` virou um lock do `uv pip compile --python-version 3.12` em 87b48bf, e o job do Dependabot "pip in /case for numpy" falhou nesse commit (run 48545872172). Não há `.python-version`. numpy 2.5.5 exige Python ≥ 3.12 (reproduzido com o uv: 3.11 dá "unsatisfiable"). O `.venv-cad` é 3.11.2 e `case/README.md:183` não diz a versão mínima. A causa exata da falha no Dependabot não foi confirmada.
- **Cenário:** as atualizações do case falham toda semana. Se o dono aplicar à mão, quem usa Debian 12 (3.11) não consegue mais instalar.
- **Proposta:** `case/.python-version` e `firmware/.python-version` com 3.12, Python mínimo documentado, `.venv-cad` recriado. Ou um `ignore` numpy>=2.5. Conferir no CI o comando do cabeçalho dos locks.
- **Arquivos:** `case/requirements.{in,txt}`, `.github/dependabot.yml`, `case/README.md`.

### A-P2.22 subir_versao.sh contradiz o fluxo do gravador e sai com 0 quando falha
- **Evidência:** `subir_versao.sh:106-113` (`--com-bin`, a dica para rodar `gerar_bin_web.sh`) contra o job gravador (`ci.yml:63-74`), que exige o SHA da release atestada. `:110-114` não tem `exit 1`. O commit de versão chega ao main antes da tag, e a release ainda não existe (`ci.yml:72-73`). Hoje isso não aparece por causa do continue-on-error.
- **Cenário:** quando o continue-on-error sair, todo commit de versão fica vermelho duas vezes. Uma automação não percebe a falha.
- **Proposta:** tirar `--com-bin`, `exit 1` na falha. O job gravador emite aviso quando a release da versão do manifest ainda não existe. Rodar os `--conferir` no fim.
- **Arquivos:** `firmware/tools/subir_versao.sh`, `.github/workflows/ci.yml`.

### A-P2.23 Release que falha depois do rascunho não pode ser reexecutada
- **Evidência:** `release.yml:342-349`: `gh release create --draft` sem checar se a release já existe. Se a conferência (`:350-360`) falhar, o re-run para no create.
- **Cenário:** um upload falha de forma intermitente e o dono precisa apagar o rascunho à mão. Um re-run completo recompila (FW_BUILD novo) e deixa atestações órfãs.
- **Proposta:** apagar o rascunho existente da tag antes do create. Falhar com mensagem clara se a release já estiver publicada.
- **Arquivos:** `.github/workflows/release.yml`.

### A-P2.24 Fuzz, links e SVG só em pull_request, e o projeto não usa PR
- **Evidência:** `fuzz.yml:11-20`, `links.yml:102-111` e o job svg de `hardware.yml:89` não têm `push`. `git log --merges` = 0 em 36 commits diretos no main.
- **Cenário:** uma regressão em `socd.cpp` só passa pelo fuzz na segunda-feira seguinte, e um link quebrado só aparece na quarta.
- **Proposta:** `push: branches: [main]` com paths nos três, ou regra de branch exigindo PR (decisão do dono).
- **Arquivos:** `.github/workflows/fuzz.yml`, `links.yml`, `hardware.yml`.

### A-P2.25 hid-kernel, gravador e fatiar ficam verdes sem testar nada
- **Evidência:** `ci.yml:189-195` só emite `::warning::` sem uhid. `test_hid_kernel.py:38` usa `skipif` no módulo inteiro, e um pytest com tudo pulado sai com 0. `continue-on-error` em `ci.yml:58` e `case-variantes.yml:131`, com a condição de remoção só em comentário.
- **Cenário:** uma troca de kernel no runner desliga para sempre a conformidade HID, com o check verde.
- **Proposta:** no CI, falhar se nenhum teste rodar (`HID_KERNEL_OBRIGATORIO=1`). Aviso visível quando um job com continue-on-error falhar, e condição objetiva de remoção.
- **Arquivos:** `.github/workflows/ci.yml`, `.github/workflows/case-variantes.yml`, `firmware/tools/hid_kernel/test_hid_kernel.py`.

### A-P2.26 "4 direções proibido nos jogos SNK" ausente de uso.md e dos textos do validador
- **Evidência:** `ruleset.h` tem FatalFury e SnkOther com `fourWayAllowed = false`, e `torneio.md:56/166` já diz SNK. Mas `uso.md:124`, `firmware/web/textos.js:46-47` e `docs/configurar/textos.js:48-49` dizem só "SF6/CPT".
- **Cenário:** um jogador de Fatal Fury lê o aviso, entende que no SNK pode, e o regulamento SWC 2026 proíbe.
- **Proposta:** corrigir os três textos (pt e en). Melhor: gerar o texto a partir de `regras.json` e testar no node. Ver também A-P3.37.
- **Arquivos:** `docs/uso.md`, `firmware/web/textos.js`, `docs/configurar/textos.js`.

### A-P2.27 Lastro: espessura, quantidade e massa divergentes, e a 2ª chapa não cabe no arcade stick
- **Evidência:** `montagem.md:65` fala em "89 × 69 × 3 mm" e uma só chapa. README:75, `bom.md:89` e `case/README.md:49` falam em duas chapas de 5 mm. `CHANGELOG.md:109` dá ~730/~874 g, e o relatório dá 735/1053 g. Na variante alavanca a 2ª moldura é 33,9 × 39 (`variantes/alavanca/relatorio.json`), mas a BOM manda 39,2 × 50,2 sem exceção.
- **Cenário:** chapa de 3 mm solta na moldura de 5,5 mm. Chapa do arcade stick cortada grande demais. As notas da release vão publicar 874 g.
- **Proposta:** corrigir montagem.md, BOM por versão e CHANGELOG. Gerar a tabela de chapas a partir dos `relatorio.json`.
- **Arquivos:** `docs/montagem.md`, `docs/bom.md`, `CHANGELOG.md`, `README.md`, `case/README.md`.

### A-P2.28 Instruções da Arduino IDE sem Flash Size e Partition Scheme
- **Evidência:** `README.md:232-239` e o cabeçalho de `leverless.ino:9-13` não citam esses campos. `ci.yml:295` usa `FlashSize=8M,PartitionScheme=default_8MB`. O padrão da IDE é 4 MB, com app de 0x140000 = 1.310.720 B, e o app atual tem 1.131.360 B (86%). Com 4 MB, a spiffs e o coredump mudam de offset.
- **Cenário:** "Sketch too big" daqui a poucas funções, com o CI verde. A tabela de partições muda na primeira atualização pelo gravador, e a cópia A/B e o core dump ficam órfãos.
- **Proposta:** acrescentar os dois campos ao README e ao `gerar_sketch.py`. Passo no CI que avisa se o app passar de ~1,2 MB.
- **Arquivos:** `README.md`, `firmware/arduino/gerar_sketch.py`, `.github/workflows/ci.yml`.

### A-P2.29 SECURITY.md afirma que o binário do gravador vem do Actions
- **Evidência:** `SECURITY.md:56`. Os `.bin` de `docs/gravar` são um build local de 05d5894 (sha 499573e4…, sem atestação), e o `pages.yml` está desligado. O próprio relatório r2 (linha 12) admite isso.
- **Cenário:** `gh attestation verify` falha para o binário do site, e o leitor não sabe se houve adulteração.
- **Proposta:** frase condicional com o sha atual até `PAGES_POR_ACTIONS`, ou apontar o gravador para os assets da release.
- **Arquivos:** `SECURITY.md`, `.github/workflows/pages.yml`.

### A-P2.30 Flag digitada errada no gerar_case.py é ignorada e regenera o padrão
- **Evidência:** `gerar_case.py:3976` filtra por `FLAGS_VARIANTE` sem avisar. Reproduzido: `ler_args(['--acrilic'])` devolve `([], 'hitbox', 0)`, e `--jacks 3 --jacks 9` fica 3. `--so-web` ignora flags além de `--alavanca` (`:4199-4204`).
- **Cenário:** um erro de digitação faz a geração completa (~2,5 min) e sobrescreve `case/saida`, o `esquema_ligacao.svg` e o GLB do site sem ninguém pedir.
- **Proposta:** argparse com `store_true`, `choices` de layouts e `--jacks` entre 1 e 8. Recusar argumentos desconhecidos e combinações sem sentido.
- **Arquivos:** `case/gerar_case.py`.

### A-P2.31 --carrier-v2 --apoio-palma falha com mensagem enganosa
- **Evidência:** reproduzido: rc=1, "sem lugar para os ímãs na parede da frente". `gerar_apoio_palma` (`:1574`) é um bloco cheio diante da parede onde fica o USB-C da carrier v2. `verificar_apoio` (`:3328`) não considera o cabo. `case-variantes.md:277` diz que as outras combinações funcionam.
- **Cenário:** se as cotas dos ímãs mudarem, o gerador entrega um apoio que tapa o USB.
- **Proposta:** recusar explicitamente em `gerar_variante`, ou abrir um canal de cabo com verificação de volume. Corrigir a doc.
- **Arquivos:** `case/gerar_case.py`, `docs/case-variantes.md`.

### A-P2.32 case/saida ocupa 81% do histórico
- **Evidência:** 250,6 de 307,7 MB de blobs. STL 104,8 MB duplica o 3MF (20,7 MB). GLB sem compressão duplica o `.glb.gz` do visualizador. O `FILE_NAME` do STEP traz a data (`2026-12-09T22:06:54`). Não há `.gitattributes` nem LFS.
- **Cenário:** cada regeneração soma dezenas de MB ao clone e gera diffs falsos no STEP.
- **Proposta:** versionar só 3MF, PNG, SVG/DXF e relatório. STL, STEP e GLB vão para a release. Data fixa no STEP (SOURCE_DATE_EPOCH). `git filter-repo` opcional. Ver A-P2.42.
- **Arquivos:** `case/gerar_case.py`, `.gitignore`, `README.md`, `case/README.md`.

### A-P2.33 Nada confere que a saída versionada do case é a que o gerador produz
- **Evidência:** `ci.yml:411` e `case-variantes.yml` só sobem artefatos. `gerar_variante` (`:4029`) não limpa a pasta. `variantes/alavanca/montagem_web.glb` só é refeito por `--so-web --alavanca`, mas `release.yml:220-239` zipa a pasta inteira. O relatório não tem o hash do gerador.
- **Cenário:** arquivos velhos e GLB de outra geometria vão nos zips "reproduzíveis" da release.
- **Proposta:** limpar a pasta da variante. Gravar no relatório o sha256 do gerador, dos layouts e do `detalhes_web` mais a versão do CadQuery, e conferir no CI (ou `git diff --exit-code` nos arquivos determinísticos). Na release, regerar ou excluir o GLB.
- **Arquivos:** `case/gerar_case.py`, `.github/workflows/ci.yml`, `.github/workflows/release.yml`.

### A-P2.34 carrier_v2 sem prévia; usb_painel_alavanca_oled só mostra a base
- **Evidência:** a cascata `elif` de `gerar_variante` (`:4137-4169`) não tem ramo para v2. `ls variantes/carrier_v2` não mostra nenhum `previa*.png`. Em `usb_painel_alavanca_oled` o ramo `usb` vence e faltam as prévias de tampo, fundo e gabarito.
- **Cenário:** a seção da carrier v2 em case-variantes.md e o zip da release saem sem imagem.
- **Proposta:** renders aditivos por flag, com `previa.png` sempre gerada. Teste "toda variante tem prévia".
- **Arquivos:** `case/gerar_case.py`, `docs/case-variantes.md`.

### A-P2.35 Massas e contagens de parafusos e insertos nos docs divergem dos relatórios
- **Evidência:** `case-variantes.md:160-161` dá 984/1056 g e o relatório dá 986/1097 g. `bom.md:66-67` fala em "7 / 5" insertos, mas bisel_frente e alavanca_carrier_v2 têm 6. `bom.md:90` diz 6 M3 × 12 e alavanca_oled_parafusos_por_baixo tem 5 (contado por `len(ressaltos)` nas 38 pastas).
- **Cenário:** compra errada de peças e lastro dimensionado com 41 g de erro. A divergência cresce a cada rodada.
- **Proposta:** gerar as tabelas a partir dos `relatorio.json`, ou testar os números citados nos docs contra os relatórios.
- **Arquivos:** `docs/case-variantes.md`, `docs/bom.md`.

### A-P2.36 Blindagem do USB-C ligada ao GND por 34 mm de trilha de 0,25 mm e um 0 Ω
- **Evidência:** pcbnew: a rede USB_SHIELD tem 33,9 mm de trilha de 0,25 mm e nenhuma via. O R48 (0 Ω, `gen_board.py:240-244`) é o único caminho, a 13–20 mm dos pads da direita. `gen_schematic.py:226-231`. O README só diz "rede própria". Risco de projeto ainda não medido em bancada.
- **Cenário:** numa ESD de 8 kV na carcaça, a indutância da trilha (~15–30 nH) gera centenas de volts, e o arco pode pular para D+, D- ou CC contornando o USBLC6. A v2.0 ligava a carcaça direto ao plano.
- **Proposta:** ilha de cobre ou trilhas de ≥1 mm unindo os 4 pads S1. R48, C31 e R49 colados num pad, com várias vias para o GND. Ou dois pads direto ao plano. Checagem de largura e comprimento no `gen_board.py`.
- **Arquivos:** `hardware/scripts/gen_board.py`, `hardware/scripts/gen_schematic.py`, `hardware/README.md`.

### A-P2.37 TVS do VBUS e C20 a 10–16 mm do J5, e os docs dizem "no conector"
- **Evidência:** D2 em `gen_board.py:231/239` fica a ~16,4 mm dos pads de VBUS, e C20 (`:223/227`) a ~10 mm. VBUS tem 34 mm de trilha e 4 vias. `hardware/README.md:13` e a nota do esquemático (`gen_schematic.py:471`) dizem "no conector".
- **Cenário:** o pico do hot-plug chega ao USBLC6 e ao conector antes do grampo. A validação de bancada mediria uma placa diferente da descrita.
- **Proposta:** pôr D2 e C20 junto dos pads A4/B9 com vias de GND próprias, ou corrigir a doc. Checagem de distância máxima.
- **Arquivos:** `hardware/scripts/gen_board.py`, `hardware/scripts/gen_schematic.py`, `hardware/README.md`.

### A-P2.38 Conectores opcionais da v2.1 a 47–86 mm do SRV05-4 que os protege
- **Evidência:** pcbnew: J30 → U3 86,4 mm, J6 → U4 ~75 mm, J7 → U5 ≈ 47 mm. `LOCK_EXT` com 104,7 mm e 6 vias. Os bornes ficam a 12–15 mm. Os jacks e o Brook ligam em `BTN_*_EXT` (`gen_schematic.py:211-221`).
- **Cenário:** uma faísca no jack ou no chicote percorre 7–8 cm sem grampo ao lado da DevKit.
- **Proposta:** SRV05-4 dedicado (DNP) junto do J6 e dos jacks, ou mover o U5 para perto do J7. No mínimo, documentar. Relatório de distância conector → SRV no gerador.
- **Arquivos:** `hardware/scripts/gen_schematic.py`, `hardware/scripts/gen_board.py`, `hardware/README.md`.

### A-P2.39 Ordem do EXP é o inverso da do módulo OLED dos docs
- **Evidência:** `gen_schematic.py:152` liga J2 como 3V3, GND, SDA, SCL. `wiring.md:64` diz que o módulo das fotos é GND, VCC, SCL, SDA, e só traz um aviso genérico. `wiring.md:155` e `hardware/README.md:82` não falam do cruzamento.
- **Cenário:** um Dupont 4 vias reto inverte a alimentação do SSD1306. Pode queimar o módulo ou causar brownout.
- **Proposta:** reordenar J2 para GND, 3V3, SCL, SDA (a serigrafia segue sozinha, `gen_board.py:373-376`). Atualizar wiring, README e `EXP_V` do case. Ou pôr um aviso em destaque na doc e na serigrafia.
- **Arquivos:** `hardware/scripts/gen_schematic.py`, `docs/wiring.md`, `hardware/README.md`, `case/gerar_case.py`.

### A-P2.40 conferir_regeneracao não compara trilhas, zonas nem Gerbers
- **Evidência:** `conferir_regeneracao.py:52-60, 86-110` compara esquemático, netlist, posições e CSV, e ignora `botao_hotswap` (`:69`). A placa regenerada no scratchpad tem as 990 trilhas idênticas (o roteador é determinístico). `release.yml:281` copia `fab/` sem regenerar. `build.sh` não confere a versão 9.0.8 do kicad-cli.
- **Cenário:** muda-se a largura de uma trilha ou a serigrafia, esquece-se o `export_fab.sh`, e a release sai com Gerbers antigos.
- **Proposta:** comparar trilhas (rede, camada, pontos, largura), vias, contorno e Gerbers sem as linhas de data. Incluir o hotswap. Conferir a versão do kicad-cli.
- **Arquivos:** `hardware/scripts/conferir_regeneracao.py`, `hardware/scripts/build.sh`, `.github/workflows/hardware.yml`, `release.yml`.

### A-P2.41 LOCK (IO21) e I2C (41/42) fixos no gerador, sem conferência contra o pins.h
- **Evidência:** `gen_schematic.py:142-143, 206` e a serigrafia "LOCK IO21" (`gen_board.py:394`). `conferir_pinos.py` tem 0 ocorrências de LOCK, I2C, kLock ou kOled.
- **Cenário:** mudam `kLockSwitch` no pins.h, o CI passa e a carrier fabricada liga a chave no pino errado.
- **Proposta:** conferir LOCK e I2C no `conferir_netlist`, ler os GPIOs de uma fonte única e gerar a serigrafia a partir dela.
- **Arquivos:** `firmware/tools/conferir_pinos.py`, `hardware/scripts/gen_schematic.py`, `hardware/scripts/gen_board.py`.

### A-P2.42 Gerados versionados sem .gitattributes: 2 booleanos viram um diff de 2.000 linhas
- **Evidência:** `git show --stat d00965f` dá 13 arquivos, +1019/-1006, dos quais 657 linhas em cada `web_page.h` (gzip em hex) e 663 no `leverless_unico.ino`. Não existe `.gitattributes`.
- **Cenário:** dois PRs em `firmware/web/` sempre conflitam em 3 arquivos de bytes, e a revisão se perde no hex.
- **Proposta:** `.gitattributes` com `linguist-generated=true -diff` (e merge=ours nos de bytes). Depois, gerar o `web_page.h` no build (`extra_scripts`, como o `build_id.py`). Case: ver A-P2.32.
- **Arquivos:** `firmware/src/web_page.h`, `firmware/arduino/**`, `docs/configurar/*.js`, `firmware/tools/gerar_pagina.py`.

### A-P2.43 JSON do Wi-Fi sem contrato comum, e os nomes já divergem
- **Evidência:** `web_api.cpp:249-250` emite `primeiro_par`, e `protocolo.js:352` usa `par_a`/`par_b`. `textoAutoteste` tem lógicas diferentes (`firmware/web/app.js:173-181` x `docs/configurar/app.js:612-623`). `wifi.spec.ts:21-30, 57` monta o mock à mão, sem `primeiro_par`.
- **Cenário:** uma chave renomeada em `formatStatusJson` passa no C++ e no Playwright e quebra só no aparelho.
- **Proposta:** golden `firmware/test/vetores/wifi4.json` gerado pelo teste nativo e usado pelo wifi.spec. Alinhar os nomes e levar `textoAutoteste` para `controle.js`.
- **Arquivos:** `firmware/lib/core/src/web_api.cpp`, `firmware/web/protocolo.js`, os dois `app.js`, `firmware/web/test/e2e/wifi.spec.ts`.

### A-P2.44 Sketch da Arduino IDE depende de listas manuais e hacks de protótipo
- **Evidência:** `gerar_sketch.py:63-83` (`_CORE_H`/`_CORE_CPP` com a ordem à mão; `conferir_ordem`, `:127-133`, não confere a ordem), `REDECLARAR` (`:157-190`) e `_DEFINICAO` (`:95-103`). O erro só aparece no arduino-cli do CI (`ci.yml:318-319`).
- **Cenário:** um header novo com argumento padrão quebra só no CI, com erro de protótipo que não aponta a causa.
- **Proposta:** usar `<sketch>/src/` (compilado como C++ normal, sem gerar protótipos) e tirar REDECLARAR e a ordem manual. Repensar o `leverless_unico`.
- **Arquivos:** `firmware/arduino/gerar_sketch.py`, `firmware/arduino/leverless*/`, `.github/workflows/ci.yml`.

### A-P2.45 Buzzer, UART do overlay e LED da DevKitC-1 v1.1 só funcionam recompilando
- **Evidência:** `pins.h:29` (`kStatusLed = 48`), `:48` (`kBuzzer = -1`), `:54` (`kOverlayUartTx = -1`). `uso.md:179`, `overlay/index.html:71` e `pinout.md:37/46` (a DevKitC-1 v1.1 usa o 38). A carrier aceita a DevKitC-1, e o gravador web é o caminho "sem compilar" (inclui o achado original 95).
- **Cenário:** quem depende do buzzer (acessibilidade) ou do overlay por UART precisa instalar o PlatformIO. Com a DevKitC-1 v1.1, sem OLED, o LED fica apagado e somem as piscadas de estado e a confirmação "segure Start".
- **Proposta:** bloco global "extras" na Config (GPIO do LED, buzzer e TX do overlay, de uma lista branca validada por `conferir_pinos.py`), editável nas páginas e no menu e aplicado no boot. Só gpio/LEDC/UART, sem biblioteca. Até lá, aviso no wiring.md.
- **Arquivos:** `firmware/include/pins.h`, `firmware/lib/core/src/config.{h,cpp}`, `docs/pinout.md`, `docs/uso.md`, `docs/wiring.md`.

### A-P2.46 Sem OLED, nada avisa que o perfil está fora da regra quando a trava liga
- **Evidência:** `status_blink.{h,cpp}` não referencia conformidade. Os avisos (`conformity.h`) só aparecem no OLED (`main.cpp:664, 1079`) e nas páginas.
- **Cenário:** o jogador liga a trava num perfil SNK com 4 direções (proibido) e só descobre com o juiz.
- **Proposta:** padrão de piscadas de aviso distinto (sem o par vermelho/verde) ao fim do `statusPlan` quando houver aviso, e um bipe se houver buzzer. Testável no PC.
- **Arquivos:** `firmware/lib/core/src/status_blink.{h,cpp}`, `firmware/src/main.cpp`.

### A-P2.47 Treino de execução só funciona no modo HID
- **Evidência:** `docs/treino/app.js:132-136, 159` só ouve o `inputreport` do WebHID. `uso.md:314` ("Só no modo HID") e `uso.md:31-33` recomendam XInput no PC e no Android. O overlay já tem caminho pela Gamepad API (`overlay/app.js:123`).
- **Cenário:** para treinar, o jogador precisa trocar de modo duas vezes, e se esquecer entra no jogo em HID.
- **Proposta:** modo de reserva pela Gamepad API (precisão de ±1 quadro avisada), reaproveitando o mapeamento do overlay.
- **Arquivos:** `docs/treino/app.js`, `docs/overlay/app.js`, `docs/uso.md`.

### A-P2.48 Relato de hardware sem atalho
- **Evidência:** `compatibilidade.md:171-181` pede dados (build, elf, modo, polling, diagnóstico) que o configurador já lê. `grep issue docs/configurar/app.js` não acha nada. O README:24-26 diz que o projeto depende do primeiro relato em hardware.
- **Cenário:** o primeiro montador desiste, ou manda um relato incompleto.
- **Proposta:** botão "Relatar no GitHub" com uma URL `issues/new?template=2-relato-hardware.yml&...` pré-preenchida, e "Copiar diagnóstico".
- **Arquivos:** `docs/configurar/app.js`, `.github/ISSUE_TEMPLATE/2-relato-hardware.yml`, `docs/compatibilidade.md`.

## P3

### A-P3.1 Alternar continua indo ao jogo durante a camada S1+S2
- **Evidência:** `main.cpp:1464` (`gameBlocked` só considera o menu e a confirmação). Na camada, Hotkeys devolve 0 e `ToggleFilter::apply(0, mask)` mantém `latched_` (`toggle.h:15-21`), contrariando `hotkeys.h:11-13`. Harness `t3.cpp`. Ressalva do verificador: na troca de perfil, `latched_ &= mask` solta o bit se o perfil novo não tiver o botão em alternar.
- **Cenário:** B1 travado em alternar continua apertado no jogo enquanto o jogador segura a camada ou troca para um perfil que também alterna o B1.
- **Proposta:** incluir `hotkeys.layerActive()` em `gameBlocked`, ou `gToggle.reset()` ao abrir a camada e ao trocar de perfil. Propriedade na cadeia (A-P2.4).
- **Arquivos:** `firmware/src/main.cpp`, `firmware/lib/core/src/toggle.h`.

### A-P3.2 FourWayFilter com estado velho ao religar o 4 direções
- **Evidência:** `main.cpp:1468` só chama `apply` com o filtro ligado. `configChanged()` (`main.cpp:620-623`) só reseta quando muda o perfil ativo.
- **Cenário:** desliga e religa o 4 direções pelo configurador, e o último aperto não é reconhecido até soltar.
- **Proposta:** `reset()` quando `p.fourWay` mudar, ou chamar `apply` em todo frame e descartar o resultado.
- **Arquivos:** `firmware/src/main.cpp`, `firmware/lib/core/src/fourway.h`.

### A-P3.3 Ligar a trava pela camada mostra o estado duas vezes
- **Evidência:** `main.cpp:1443` e `:1448-1451` chamam `showStatus` duas vezes. `ledsShowPlan` (`leds.cpp:111-116`) recomeça o plano sem checar se há um em curso.
- **Cenário:** a sequência é cortada, e o jogador conta 2 piscadas (Cima prioritário) em vez de 1 (Neutro).
- **Proposta:** chamar `showStatus` só no `takeSaveRequest`, ou ignorar um plano igual ao que está em curso. Teste.
- **Arquivos:** `firmware/src/main.cpp`, `firmware/src/leds.cpp`.

### A-P3.4 Constantes duplicadas sem static_assert
- **Evidência:** `stuck_input.h:37/43` (`kBits = 17`), `hotkeys.cpp:145` (`% 3`), `status_blink.cpp:30` (`% 4`), Profile1..4 fixos.
- **Cenário:** um 18º botão ou um modo de D-pad novo fica ignorado em silêncio.
- **Proposta:** usar `kButtons`, `kProfiles` e um `kLastDpadMode`, ou `static_assert`. CycleDpad com `stepEnum`.
- **Arquivos:** `stuck_input.h`, `hotkeys.cpp`, `status_blink.cpp`, `menu.cpp`.

### A-P3.5 Leitura A/B limitada a 256 bytes; planWrite volta a seq = 1
- **Evidência:** `main.cpp:404` (`kHeaderSize + 256`) sem `static_assert(kConfigSize <= 256)`. `config_backup.cpp:61-64` devolve {0,1} com as duas cópias inválidas. Erro de leitura vira 0xFF (`main.cpp:411-412`).
- **Cenário:** um firmware futuro com carga maior, ou uma falha transitória de leitura, faz o seq recomeçar, e a cópia antiga "ganha" na volta.
- **Proposta:** ler `len` a partir do cabeçalho, ou pôr o `static_assert`. seq = max(lidos) + 1 quando o magic for válido. Não gravar após erro de leitura.
- **Arquivos:** `firmware/src/main.cpp`, `firmware/lib/core/src/config_backup.cpp`.

### A-P3.6 Modo 10 (XInput composto): configurador não salva, e estatísticas e histórico congelados
- **Evidência:** `protocolo.js:62-65` (`MODO_MAX = 9`), `app.js:27` aceita o VID 0x1209, e `salvar()` sai em `app.js:439-441`. `main.cpp:1474/1486` publicam só com `mode == Hid`, embora o composto exponha os relatórios 8-11 (`usb_saida.cpp:600, 612`). Inclui o achado 29.
- **Cenário:** no env experimental, nada salva, e os relatórios 8/9/10 ficam com os valores do boot.
- **Proposta:** `usbConfigChannel()` exportado. O JS aceita 10 quando a info indicar o build composto, ou mostra "modo experimental". Vetor de info com modo 10.
- **Arquivos:** `firmware/web/protocolo.js`, `docs/configurar/app.js`, `firmware/src/main.cpp`, `firmware/src/usb_saida.cpp`.

### A-P3.7 Protocolo 4 sem campo de capacidades
- **Evidência:** a página valida com constantes próprias (`JOGO_MAX`, `MODO_MAX`, `protocolo.js:96`). A info usa 44 de 63 bytes. Uma recusa vira um `Status::Invalid` genérico.
- **Cenário:** a página nova oferece um jogo-alvo que o firmware antigo recusa, com "dados fora da faixa" sem dizer o campo.
- **Proposta:** máximos aceitos nos bytes 44..62 da info. A página limita os `<select>`. Índice do 1º byte recusado no diagnóstico.
- **Arquivos:** `firmware/lib/core/src/feature.{h,cpp}`, `firmware/web/protocolo.js`.

### A-P3.8 fuzz_backup_slot quase nunca chega a restore()/decodeConfig
- **Evidência:** o CRC barra as mutações (`config_backup.cpp:47`). As 4 sementes são cargas v4 válidas.
- **Cenário:** regressão com carga v1-v3 ou v5 na restauração passa pelo fuzz semanal.
- **Proposta:** alvo estruturado que monta os setores com `encodeSlot` e corrompe às vezes. Sementes v1, v2, v3 e v5. Invariantes de seq.
- **Arquivos:** `firmware/test/fuzz/fuzz_backup_slot.cpp`, `corpus/fuzz_backup_slot`.

### A-P3.9 C++ aceita bloco com bytes a mais e o JS recusa
- **Evidência:** diferencial com 20.010 blobs (`dif.mjs` + `dif.cpp`): 5 divergências, todas de tamanho. `config.cpp:54` (`len < need`) x `protocolo.js:249` (`!==`). Hoje o POST filtra por tamanho exato (`web_mode.cpp:226`).
- **Cenário:** um v1 com 1 byte a mais (81 = tamanho do v2) é aceito como v1, e um v4 "estendido" é truncado em silêncio.
- **Proposta:** tamanho exato em `decodeConfig` (loadConfig pode seguir tolerante e marcar Recovered). Vetores novos. Levar o diferencial para o CI.
- **Arquivos:** `firmware/lib/core/src/config.cpp`, `firmware/web/protocolo.js`, `firmware/test/vetores/protocolo4.json`.

### A-P3.10 fuzz_set_feature limitado
- **Evidência:** `fuzz_set_feature.cpp:25` (`g < 10`). Publish só depois de Apply/SaveReboot do próprio fuzz (`:36-39`). 2 sementes.
- **Cenário:** uma regressão em encodeDiag/encodeCoreDump ou na regra "trava ligada depois do SET" (`feature.cpp:269`) não é pega.
- **Proposta:** ler os IDs até 11. Byte de "publish externo". Invariante sobre `lockMenu`. Mais sementes.
- **Arquivos:** `firmware/test/fuzz/fuzz_set_feature.cpp`, `corpus/fuzz_set_feature`.

### A-P3.11 staged_ do WebHID sobrevive a mudanças feitas no controle
- **Evidência:** `feature.h:240` (publish não descarta staged). `feature.cpp:245, 276-282`.
- **Cenário:** uma troca de perfil pelo atalho entre os SETs e o Apply é desfeita pelo Apply.
- **Proposta:** descartar `staged_` em publish com mudança, ou recusar com status "Desatualizado" pela revisão.
- **Arquivos:** `firmware/lib/core/src/feature.{h,cpp}`.

### A-P3.12 parseBackupBlob é código morto
- **Evidência:** só aparece na definição (`web_api.cpp:332`, e na cópia Arduino), em `test_v3:1077-1092` e em `fuzz_web_api.cpp:31`. O "Colar backup" é feito no JS. Com gc-sections, o ganho de flash é praticamente nulo.
- **Cenário:** um parser C++ duplicado que diverge do JS (backup legado) e consome teste e fuzz.
- **Proposta:** remover a função, o teste e o trecho do fuzz, ou documentar o propósito e alinhar com `lerBackup`.
- **Arquivos:** `firmware/lib/core/src/web_api.cpp`, `firmware/arduino/leverless/web_api.cpp`.

### A-P3.13 pedido-pid.md cita os report IDs 2-8
- **Evidência:** `docs/pedido-pid.md:47`. `feature.h:9-81` define 0, 2-11.
- **Cenário:** o texto do PR do pid.codes não bate com o descritor real.
- **Proposta:** "vendor feature reports (IDs 2-11, plus PS3 report 0)", gerado a partir do snapshot de descritores.
- **Arquivos:** `docs/pedido-pid.md`.

### A-P3.14 Cópia A/B regravada no boot com blob v1-v3 cru (lacuna do verificador)
- **Evidência:** `main.cpp:1338` grava `gStored` sem reencodar. Um v3 válido (93 bytes) vira a cópia mais nova até a próxima gravação, que fica adiada.
- **Cenário:** se a NVS for apagada antes da 1ª gravação v4, a restauração traz o v3 sem os campos novos.
- **Proposta:** gravar `encodeConfig(configForStorage())`. Chamar `saveConfig()` já no boot quando `configNeedsWrite`. Teste de ordem com partição falsa. Resolve junto com A-P2.6.
- **Arquivos:** `firmware/src/main.cpp`, `firmware/lib/core/src/config.cpp`.

### A-P3.15 Relatório de travamento sem o elf_sha256 do firmware que travou
- **Evidência:** `main.cpp:376-377` imprime `app_elf_sha256` só no Serial. CoreDump (`feature.h:211-217`) não tem o campo e usa 54 de 63 bytes. A partição coredump sobrevive à atualização.
- **Cenário:** o dump da 2.1 é decodificado com o .elf da versão nova, e as funções saem sem sentido.
- **Proposta:** 8 bytes do sha no relatório 11 e no JSON. A página avisa quando o dump é de outro firmware.
- **Arquivos:** `firmware/src/main.cpp`, `firmware/lib/core/src/feature.{h,cpp}`, `firmware/include/descritores.h`, `docs/configurar/app.js`.

### A-P3.16 O pino "lido pelo host" inverte em toda conclusão
- **Evidência:** `usb_saida.cpp:556-566` não filtra o endpoint. `docs/latencia.md:63` trata as bordas como taxa de polling. Só afeta quem configura `kHostReadPin`.
- **Cenário:** na bancada com o configurador aberto, o EP0 gera bordas extras e as medidas saem erradas.
- **Proposta:** inverter só no modo HID sem SETUP intermediário, ou mover para `tud_hid_report_complete_cb`. Documentar as condições da bancada.
- **Arquivos:** `firmware/src/usb_saida.cpp`, `docs/latencia.md`.

### A-P3.17 UsbTiming::onIsrComplete é código morto testado
- **Evidência:** não é chamado em src/. A regra real fica em `usb_saida.cpp:484-501, 624-627`, sem teste. `usb_timing.h:12-15` engana.
- **Cenário:** uma regressão no descarte de janelas com EP0 passa pelo CI.
- **Proposta:** levar a regra de contagem e SETUP para UsbTiming e testá-la (recomendado), ou apagar o método.
- **Arquivos:** `firmware/lib/core/src/usb_timing.{h,cpp}`, `firmware/src/usb_saida.cpp`, `firmware/test/test_r2/`.

### A-P3.18 Build composto: string descriptor própria
- **Evidência:** `usb_saida.cpp:634-649` (só com `LV_XINPUT_COMPOSITO`): `out[64]` corta em 63 caracteres (a XSM3 tem 88), e índices fora de `gUsbStr` voltam nullptr. Não conferido em hardware.
- **Cenário:** STALL no iConfiguration e string de segurança truncada no XInput completo desse build.
- **Proposta:** `-Wl,--wrap=tud_descriptor_string_cb` chamando `__real_` fora do 0xEE, como o R2 previa.
- **Arquivos:** `firmware/src/usb_saida.cpp`, `firmware/platformio.ini`.

### A-P3.19 Decisões "só HID" usam config.mode
- **Evidência:** `main.cpp:1474/1486/1521` x `gMode` fixado em `usbBegin` (`usb_saida.cpp:667`). `applyFromPc` (`main.cpp:945-951`) aceita a troca de modo sem reiniciar.
- **Cenário:** uma ferramenta de terceiros manda Apply com modo XInput, e estatísticas e histórico param enquanto o controle segue em HID.
- **Proposta:** `usbActiveMode()`. Apply que muda o modo enumerado vira SaveReboot ou Invalid.
- **Arquivos:** `firmware/src/main.cpp`, `firmware/src/usb_saida.{h,cpp}`.

### A-P3.20 Apagar o core dump sem quietude nem prazo
- **Evidência:** `clearCrashLoop` (`main.cpp:929-941`) só exige `physical == 0` naquela volta, e o pedido não expira. Apaga 64 KB com o WDT de 2 s (`main.cpp:84, 1213-1224`). O risco de WDT depende da flash.
- **Cenário:** horas depois do clique, o controle congela ~0,5 s entre dois golpes numa partida.
- **Proposta:** quietude igual à do SaveScheduler, expiração em ~10 s, apagar setor a setor com `esp_task_wdt_reset()`.
- **Arquivos:** `firmware/src/main.cpp`, `docs/uso.md`.

### A-P3.21 Config (196 B) e spinlock em toda volta do laço
- **Evidência:** `main.cpp:953-955` constrói Config a cada volta (o construtor não é trivial). `usbTakeCommand` entra em `portENTER_CRITICAL(&gCfgMux)` (`usb_saida.cpp:974-979`). O impacto no p99 não foi medido.
- **Cenário:** com a página aberta, o laço disputa o spinlock com a tarefa usbd.
- **Proposta:** flag atômica `usbCommandPending()`, Config estático. Medir pelo histograma.
- **Arquivos:** `firmware/src/main.cpp`, `firmware/src/usb_saida.cpp`.

### A-P3.22 bcdDevice quebra com MINOR ou PATCH ≥ 10
- **Evidência:** `usb_saida.cpp:675` monta `(MAJOR<<8)|(MINOR<<4)|PATCH` sem `static_assert`.
- **Cenário:** 2.16.0 vira 0x0300, igual a 3.0.0.
- **Proposta:** BCD de verdade com `static_assert`, ou `(MAJOR<<8)|MINOR`.
- **Arquivos:** `firmware/src/usb_saida.cpp`, `firmware/lib/core/src/version.h`.

### A-P3.23 Tela Wi-Fi do OLED corta senhas e põe o SSID em maiúsculas
- **Evidência:** `oled.cpp:543` aceita até 23 letras, e `:376-378` só mostra 15 depois de "SENHA ". `:538` passa o SSID para maiúsculas (o real é "Leverless-AB12", `web_mode.cpp:377`). `web_mode.h:13-15` diz que só a senha aleatória aparece.
- **Cenário:** quem digita a senha ou o SSID à mão a partir da tela erra.
- **Proposta:** senha em linha própria (21 colunas), SSID como está, comentário corrigido. Teste de largura (A-P3.31).
- **Arquivos:** `firmware/src/oled.cpp`, `firmware/src/web_mode.h`.

### A-P3.24 Fábrica apaga a NVS antes da cópia A/B
- **Evidência:** `main.cpp:556-571` faz erase e commit da NVS e só depois `backupErase()`. O boot restaura quando a NVS está vazia (`:1324`).
- **Cenário:** uma queda de energia nessa janela de dezenas de ms desfaz o padrão de fábrica em silêncio.
- **Proposta:** inverter a ordem, ou invalidar os cabeçalhos antes. Teste de ordem.
- **Arquivos:** `firmware/src/main.cpp`.

### A-P3.25 Retorno de httpd_register_uri_handler ignorado
- **Evidência:** `web_mode.cpp:296` (`max_uri_handlers = 20`) com 18 em uso. O retorno é ignorado (`:307-314`), e o `/*` é registrado por último.
- **Cenário:** três assets a mais derrubam o portal cativo sem log.
- **Proposta:** calcular o limite com `static_assert` e conferir cada registro.
- **Arquivos:** `firmware/src/web_mode.cpp`, `firmware/tools/gerar_pagina.py`.

### A-P3.26 Origin com mais de 95 caracteres tratado como ausente
- **Evidência:** `web_mode.cpp:62-66, 72-74` (truncado → false → nullptr). `web_api.cpp:69-70` aceita nullptr. Hoje o `X-Leverless` com preflight segura.
- **Cenário:** se alguém relaxar o cabeçalho, um CSRF de domínio longo passa.
- **Proposta:** distinguir NOT_FOUND de RESULT_TRUNC e responder 403 no segundo. Teste.
- **Arquivos:** `firmware/src/web_mode.cpp`, `firmware/lib/core/src/web_api.cpp`.

### A-P3.27 rgbLedWrite bloqueia o laço
- **Evidência:** `leds.cpp:117-120`. O núcleo faz `rmtInit` na 1ª escrita e `RMT_WAIT_FOR_EVER` (`esp32-hal-rgb-led.c:37, 94`). `ledsBegin` não inicializa o LED.
- **Cenário:** dezenas de µs de parada a cada mudança de cor afetam o p99 publicado.
- **Proposta:** inicializar em `ledsBegin` e usar `rmtWriteAsync`, ou mover o LED para a tarefa do núcleo 0.
- **Arquivos:** `firmware/src/leds.cpp`.

### A-P3.28 UART do overlay sem reenvio periódico
- **Evidência:** `main.cpp:307-314` sai cedo quando nada mudou. O leitor descarta quadros com erro (`overlay.js:100-129`). A RX está ligada à toa no núcleo 1.
- **Cenário:** o overlay fica com o estado errado até a próxima mudança.
- **Proposta:** reenviar a cada ~100 ms e chamar `uart_disable_rx_intr`. Documentar.
- **Arquivos:** `firmware/src/main.cpp`, `docs/pinout.md`.

### A-P3.29 Sem partição spiffs, a cópia A/B some sem aviso
- **Evidência:** `main.cpp:397-417, 423, 577` saem sem log. O sketch da IDE não fixa o esquema de partições.
- **Cenário:** quem usa um esquema FATFS fica sem a R2-P1.8 sem saber.
- **Proposta:** log no boot, um bit no diagnóstico, esquema indicado no cabeçalho do sketch.
- **Arquivos:** `firmware/src/main.cpp`, `firmware/arduino/gerar_sketch.py`.

### A-P3.30 Tarefas criadas sem checar o retorno; DNS sem pausa
- **Evidência:** `web_mode.cpp:415`, `oled.cpp:520` (e `gOledPresent = true` antes da criação). `web_mode.cpp:353-354`: `if (n <= 0) continue;` sem pausa, com o IDLE0 vigiado pelo WDT.
- **Cenário:** com erro contínuo no socket, o núcleo 0 fica ocupado, o WDT dispara, e o reset conta para o modo seguro.
- **Proposta:** conferir os retornos e pôr `vTaskDelay(10 ms)` em `n < 0`.
- **Arquivos:** `firmware/src/web_mode.cpp`, `firmware/src/oled.cpp`.

### A-P3.31 LED, buzzer e telas do OLED sem teste no PC
- **Evidência:** `Rgb::forStatus` (`leds.cpp:58-96`), buzzer (`:122-127`) e `drawHeader`/`drawWeb` (`oled.cpp:276-317, 371-382`) ficam em namespaces anônimos de src/.
- **Cenário:** mudar a ordem de prioridade contraria a tabela do uso.md sem nenhum teste falhar.
- **Proposta:** funções puras em lib/core (`ledColorFor`, `buzzerHz`, `formatWebScreen`) com teste de prioridade e de 21 colunas.
- **Arquivos:** `firmware/src/leds.cpp`, `firmware/src/oled.cpp`, `firmware/lib/core/src/`.

### A-P3.32 Código morto e status divergente na doc da API
- **Evidência:** `ledsPlanActive` e `oledPresent` sem uso. `web_mode.h:41-42` diz 204, e `web_mode.cpp:263-270` responde 202.
- **Cenário:** quem escreve um cliente pela doc trata 202 como erro.
- **Proposta:** remover as duas funções (ou usá-las no lugar de `gOledOk`) e corrigir para 202.
- **Arquivos:** `firmware/src/leds.{h,cpp}`, `firmware/src/oled.{h,cpp}`, `firmware/src/web_mode.h`.

### A-P3.33 Propriedade de ida e volta não sorteia os campos do v4
- **Evidência:** `test_propriedades:265-310` (`mode = rng.below(4)`, `b[0] = 1 + rng.below(3)`). Gerador completo `rt4.cpp`: 50 mil configurações sem divergência (não há bug hoje).
- **Cenário:** um erro futuro no encode do `targetGame` ou do `toggleMask` não é pego.
- **Proposta:** sortear todos os campos e incluir as versões 4 e 5 no lixo.
- **Arquivos:** `firmware/test/test_propriedades/test_main.cpp`.

### A-P3.34 Sementes de fuzz desatualizadas ou ausentes
- **Evidência:** as 12 sementes de `fuzz_decode_config` são todas v1-v3. Não há corpus nem `.dict` para `fuzz_web_api` (24% das linhas em 2,8 milhões de execuções). `gcc/driver.cpp` não lê corpus. Nenhum CI regenera os vetores.
- **Cenário:** o fuzz de PR gasta os 120 s redescobrindo o formato v4.
- **Proposta:** gerar sementes a partir do `protocolo4.json` (com conferência no CI), corpus e dicionário para web_api, driver lendo diretório.
- **Arquivos:** `firmware/test/fuzz/`, `firmware/test/vetores/gerar_vetores4.py`, `.github/workflows/fuzz.yml`.

### A-P3.35 Menu fora de fuzz e propriedade
- **Evidência:** `menu.cpp` com 82% dos ramos (71 sem cobertura, por exemplo `:215-217`, `:276-295`, `:662-674`). Harness `menu_prop2.cpp` (ASan+UBSan) passou em todos os invariantes.
- **Cenário:** um item novo estoura 21 colunas ou muda o modo com a trava ligada, e só se descobre no aparelho.
- **Proposta:** levar o harness para `test_propriedades` e criar `fuzz_menu.cpp`. `kGlyphs` em lib/core.
- **Arquivos:** `firmware/lib/core/src/menu.cpp`, `firmware/test/`.

### A-P3.36 Volta do relógio de µs testada só no debounce e na telemetria
- **Evidência:** só `test_core:79` e `:451` cruzam 2^32 µs. A sonda `wrap.cpp` mostrou comportamento correto (lacuna de teste, não bug).
- **Cenário:** uma comparação `now >= start + k` reintroduz o bug de 71 min.
- **Proposta:** origem `kT0` perto da volta nos testes de Menu, Hotkeys, HoldConfirm, ScreenSaver e InputHistory.
- **Arquivos:** `firmware/test/test_core/test_main.cpp`.

### A-P3.37 quatro_direcoes/fourWayAllowedBy é dado morto
- **Evidência:** `fourWayAllowedBy` (`ruleset.h:91`) não tem chamadas. `conformity.cpp:24` e `protocolo.js:448` marcam kFourWay sempre. Copiado em ruleset.h, regras.json, protocolo.js e `gerar_vetores4.py:29-38`. O d00965f só mudou dados (inclui o achado 120).
- **Cenário:** Tekken 8 (permitido) recebe o mesmo aviso que o SF6, e quem edita a tabela acha que mudou alguma coisa.
- **Proposta:** dar efeito (bit `kFourWayOutOfRule` separado, em C++, JS e Python, com vetores) ou remover a coluna e documentar. `gerar_vetores4.py` lendo `regras.json`.
- **Arquivos:** `firmware/lib/core/src/ruleset.h`, `conformity.cpp`, `firmware/web/protocolo.js`, `docs/regras.json`, `docs/torneio.md`.

### A-P3.38 Teste regras.json x ruleset.h ignorado em silêncio
- **Evidência:** `test_r2:504` usa `TEST_IGNORE_MESSAGE`. Numa cópia sem docs/, o resultado foi "1 skipped" com saída 0.
- **Cenário:** mover o arquivo desliga a conferência sem o CI ficar vermelho.
- **Proposta:** `TEST_FAIL_MESSAGE` e a mesma busca de caminhos do `test_vetores`.
- **Arquivos:** `firmware/test/test_r2/test_main.cpp`.

### A-P3.39 Limites de cobertura frouxos e nenhum limite no JS
- **Evidência:** `gcovr.cfg` com limite de 86% para ramos medidos em 88,3% (cerca de 45 ramos de folga) e comentário desatualizado. `textos.js` com 79% das linhas e 68% dos ramos. `ci.yml:92` roda o npm test sem cobertura.
- **Cenário:** lógica nova sem teste passa verde.
- **Proposta:** limites de 96 (linhas) e 88 (ramos). `--experimental-test-coverage` com limites no Node 22. Teste de `preencher()`.
- **Arquivos:** `firmware/gcovr.cfg`, `.github/workflows/ci.yml`, `firmware/web/package.json`.

### A-P3.40 Overlay, treino e visualizador só em português
- **Evidência:** grep por `lang|idioma` dá 0 nos três `app.js`. `docs/gravar/app.js:87` só usa `navigator.language` e ignora `?lang=`. A seção English da landing (`docs/index.html:66`) indica essas páginas.
- **Cenário:** um streamer de língua inglesa encontra a interface só em pt.
- **Proposta:** reusar `escolherIdioma`, `criarT` e `traduzirPagina` de `textos.js`, repassar `?lang=` nos links, specs com axe em en. Ou avisar na landing que essas páginas estão só em português.
- **Arquivos:** `docs/overlay/app.js`, `docs/treino/app.js`, `docs/visualizador/app.js`, `docs/gravar/app.js`, `docs/index.html`.

### A-P3.41 Página do Wi-Fi: fetch sem timeout, sem nova tentativa e polling com aba escondida
- **Evidência:** `firmware/web/app.js:131-153, 240-252` não usam AbortSignal. `iniciar()` (`:504-521`) tenta uma vez só. Não há `document.hidden`. Salvar não bloqueia o botão.
- **Cenário:** formulário que nunca aparece depois de uma falha inicial. O rádio fica ligado com a aba em segundo plano (soma com A-P2.11). Envio duplo.
- **Proposta:** `AbortSignal.timeout(2000)`, novas tentativas com espera crescente, pausa por visibilidade, botões desabilitados durante o POST.
- **Arquivos:** `firmware/web/app.js`.

### A-P3.42 Treino (reação): "Cedo demais!" falso e antecipação não detectada fora do HID
- **Evidência:** `docs/treino/app.js:124-128`: o callback não zera `reacaoEspera`, e o ramo da `:141` dispara. `:96-99` ignora apertos antes do sinal fora do HID.
- **Cenário:** mensagem errada depois de uma tentativa válida. Tempos irreais em XInput.
- **Proposta:** zerar `reacaoEspera` no callback e cancelar quando houver aperto antecipado. Specs.
- **Arquivos:** `docs/treino/app.js`, `firmware/web/test/e2e/treino.spec.ts`.

### A-P3.43 Conexão WebHID copiada em 3 páginas com critérios diferentes
- **Evidência:** o configurador usa `ehConfigurador` (VID e coleção 0xff00, `app.js:343`). Overlay (`:325, 329`) e treino (`:225, 228`) conferem só o VID. `nossoHid` (`app.js:804`) não inclui 1209.
- **Cenário:** com várias interfaces do mesmo VID permitidas, o treino abre a errada ("Não conectou").
- **Proposta:** módulo `docs/configurar/hid.js` com `conectarAuto` comum. Corrigir o `nossoHid`.
- **Arquivos:** `docs/configurar/app.js`, `docs/overlay/app.js`, `docs/treino/app.js`.

### A-P3.44 Service worker com lista e VERSAO à mão
- **Evidência:** `docs/configurar/sw.js:6-10`, sem nenhum teste. O Playwright bloqueia service workers.
- **Cenário:** um módulo novo fora de `ARQUIVOS` deixa o PWA em branco sem rede, num evento.
- **Proposta:** teste node que confere imports e `<script>` contra `ARQUIVOS`. VERSAO por hash no `gerar_pagina.py`.
- **Arquivos:** `docs/configurar/sw.js`, `firmware/tools/gerar_pagina.py`.

### A-P3.45 pages.yml junta o configurador do main com o firmware da release sem checar o protocolo
- **Evidência:** `pages.yml:57` faz checkout do main, e `:68` pega a última release. O configurador exige o protocolo 4, e a v2.1.0 fala 1/2. Hoje o deploy falha antes de publicar (a release não tem as partes, `pages.yml:17-19, 79-81`), por isso P3.
- **Cenário:** depois da próxima release, qualquer mudança de protocolo no main quebra o par gravador + configurador do site.
- **Proposta:** montar gravar/ e configurar/ a partir da tag, ou comparar `kProtocol` da tag com `PROTOCOLO`.
- **Arquivos:** `.github/workflows/pages.yml`, `docs/configurar/protocolo.js`.

### A-P3.46 Cache do PlatformIO com a mesma chave nos jobs native e ESP32
- **Evidência:** `ci.yml:155` e `:216` usam a mesma chave, sem restore-keys. Os efeitos dependem de qual job termina primeiro.
- **Cenário:** o job firmware baixa a toolchain de novo (centenas de MB) e falha se o registro estiver fora do ar.
- **Proposta:** chaves `pio-native-` e `pio-esp32-` com `restore-keys`.
- **Arquivos:** `.github/workflows/ci.yml`.

### A-P3.47 Conferências copiadas entre ci.yml e release.yml já divergem; sem pipefail
- **Evidência:** a conferência TinyUSB do `release.yml:113-118` não tem a guarda `[ -n "$lib" ]` nem a checagem do símbolo W (`ci.yml:241-249`). O teste `lib=""` passou em silêncio. Sem `defaults.run.shell: bash` não há pipefail: `sha256sum ... ./naoexiste | sed` dá rc=0.
- **Cenário:** a release perde a conferência da premissa de latência. A SHA256SUMS sai incompleta com o passo verde.
- **Proposta:** `defaults: run: shell: bash` em todos os workflows, script comum `conferir_plataforma.sh`, composite action para o apt.
- **Arquivos:** `.github/workflows/release.yml`, `.github/workflows/ci.yml`.

### A-P3.48 SBOM perde ESP-IDF e TinyUSB sem avisar
- **Evidência:** `release.yml:123-125` (`${versions:+...}`), `gerar_sbom.py:158-161` (entradas opcionais), e o corpo da release (`:176-177`) afirma que estão lá.
- **Cenário:** uma plataforma nova move o `versions.txt`, e o SBOM atestado sai incompleto.
- **Proposta:** falhar sem o `versions.txt`. `--exigir esp-idf,tinyusb,...`.
- **Arquivos:** `.github/workflows/release.yml`, `firmware/tools/gerar_sbom.py`.

### A-P3.49 pages.yml escolhe a "última estável" pela data de criação
- **Evidência:** `pages.yml:68-69` (`gh release list --limit 1`). O release.yml não passa `--latest`.
- **Cenário:** uma correção 2.2.1 publicada depois da 2.3.0 rebaixa o gravador público.
- **Proposta:** `gh release view` (latest) e `--latest=false` quando a versão não for a maior.
- **Arquivos:** `.github/workflows/pages.yml`, `.github/workflows/release.yml`.

### A-P3.50 Versões fixadas fora do Dependabot
- **Evidência:** a imagem `kicad/kicad:9.0.8@sha256` (`ci.yml:359`, `hardware.yml:46, 93`), arduino-cli, core ESP32, PrusaSlicer e osv-scanner. `case/testes/requirements.txt` (pytest 8.3.4) contra `ferramentas-ci.in` (9.2.0).
- **Cenário:** correções de segurança e de DRC não chegam ao CI. Os pytest divergem.
- **Proposta:** ecossistema docker com um Dockerfile mínimo, um `.github/versoes.env` com checagem de idade, incluir `/case/testes`.
- **Arquivos:** `.github/dependabot.yml`, workflows, `case/testes/requirements.txt`.

### A-P3.51 CI sem filtro de caminho nem timeout; release gera 38 variantes em série
- **Evidência:** `ci.yml:3-7` sem paths, nenhum `timeout-minutes`. `release.yml:223` roda `--variantes` em série: 42-61 s por variante, ~30-35 min.
- **Cenário:** um commit só de docs gasta o mesmo que um de firmware. Um job travado ocupa até 6 h.
- **Proposta:** `timeout-minutes` por job, filtro de caminhos com um job "ok" obrigatório, matriz de variantes na release (reaproveitando o case-variantes).
- **Arquivos:** `.github/workflows/ci.yml`, `.github/workflows/release.yml`.

### A-P3.52 Conferência do rascunho da release só verifica o SHA do -app.bin (lacuna do verificador)
- **Evidência:** `release.yml:350-360` baixa só as SHA256SUMS e os `*-app.bin`. O merged, as partes, os zips e o SBOM são conferidos só pelo nome.
- **Cenário:** um upload truncado de outro asset é publicado numa release imutável, e o `sha256sum -c` do usuário falha.
- **Proposta:** baixar todos os assets e rodar `sha256sum -c` com as duas listas inteiras.
- **Arquivos:** `.github/workflows/release.yml`.

### A-P3.53 Menu do OLED no uso.md fora de ordem e incompleto
- **Evidência:** a ordem real está em `menu.cpp:49-53`. `uso.md:226` diz "na ordem da tela" e deixa de fora 7 itens, que estão no parágrafo "Itens novos" (`:238`).
- **Cenário:** quem conta os toques de ↓ pelo manual cai no item errado.
- **Proposta:** tabela única na ordem de `kItemNames`, conferida por script.
- **Arquivos:** `docs/uso.md`, `firmware/lib/core/src/menu.cpp`.

### A-P3.54 acessibilidade.md trata os jacks como "proposta" e erra o ponto de ligação
- **Evidência:** `acessibilidade.md:27` ("proposta", "depois do resistor e da ESD"). Na placa, J30–J32 ligam em `BTN_B1..B3_EXT`, antes do SRV e do 330 Ω (`gen_schematic.py:77, 218-221`). O exemplo da `:21` fala em B1-B4, e a placa tem 3 jacks. `hardware/README.md:86/196` sugere o PJ-307 de 3 terminais para um footprint de 4 pads (inclui o achado 117).
- **Cenário:** quem precisa de entrada assistiva ignora a carrier, espera 4 jacks ou compra um jack incompatível.
- **Proposta:** reescrever o parágrafo (case `--jacks N`; carrier com J30–J32 = B1–B3 no lado externo; limitação do case de A-P1.8) e corrigir o modelo de jack no README.
- **Arquivos:** `docs/acessibilidade.md`, `hardware/README.md`.

### A-P3.55 CONTRIBUTING aponta o gerador de vetores do protocolo 3
- **Evidência:** `CONTRIBUTING.md:44-46` cita `gerar_vetores.py`, cujo cabeçalho diz protocolo 3, e omite test_r2 e test_diferencial. Não há `--conferir` de vetores no CI (hoje o resultado é idêntico).
- **Cenário:** o colaborador edita o vetor histórico e deixa o `protocolo4.json` velho.
- **Proposta:** citar `gerar_vetores4.py`, listar as suítes, passo `--conferir` no CI.
- **Arquivos:** `CONTRIBUTING.md`, `.github/workflows/ci.yml`.

### A-P3.56 Temperatura do inserto contraditória
- **Evidência:** `montagem.md:26` (~220 °C) contra `case/README.md:44` (impressão + 10 °C, o que dá 240–260 °C para PETG).
- **Cenário:** inserto torto ou ressalto rachado, com reimpressão da base.
- **Proposta:** regra única ("temperatura de impressão + ~10 °C, PETG ~245 °C") e treino no teste_fixacao.
- **Arquivos:** `docs/montagem.md`, `case/README.md`.

### A-P3.57 Status do PID contraditório
- **Evidência:** `compatibilidade.md:11` ("foi pedido"), `README.md:263` ("está sendo pedido"), `pedido-pid.md:7` (ainda não enviado).
- **Cenário:** pedido duplicado ou espera de um PID que nunca foi solicitado.
- **Proposta:** "preparado, ainda não enviado", com uma única referência ao `pedido-pid.md`.
- **Arquivos:** `docs/compatibilidade.md`, `README.md`, `docs/pedido-pid.md`.

### A-P3.58 "folga_eletronica_ao_tampo_mm" é tautologia
- **Evidência:** `gerar_case.py:2993-3001` usa o zmin do tampo inteiro, que é o tubo da guia (`z_tubo_guia = Z_TOPO_ELETRONICA + 3,0`, `:1000-1001`). Dá 3,0 em todas as variantes, até na terminal_bandeira.
- **Cenário:** nervura que desce sobre a placa não muda o número. Só a interferência volumétrica (das peças modeladas) acusa.
- **Proposta:** medir só sobre `ret_placa` sem o tubo, ou a distância entre as nervuras e cada parte. A guia em campo separado.
- **Arquivos:** `case/gerar_case.py`.

### A-P3.59 Recusas de combinação sem teste; a emenda ignora chave e jacks
- **Evidência:** `test_hypothesis.py` não cobre `gerar_variante` nem `ler_args`. 6 de 8 combinações fora da matriz passaram e 2 falharam (A-P2.31). `corte_base` (`:2525-2538`) não usa `zonas_parede_rets()`; hoje não colidem por acaso.
- **Cenário:** uma mudança em `chave_trava_pos` põe a chave sobre a emenda de `--duas-metades` sem nenhuma falha.
- **Proposta:** proibir as zonas de parede na emenda. Teste rápido das recusas (~4 s, antes do CAD). Combinações novas na matriz.
- **Arquivos:** `case/gerar_case.py`, `case/testes/test_hypothesis.py`.

### A-P3.60 --variantes sequencial e para na 1ª falha
- **Evidência:** `gerar_case.py:4188-4192`, 42-61 s por variante, `sys.exit` na primeira falha.
- **Cenário:** uma falha por ciclo de ~30 min.
- **Proposta:** `concurrent.futures` com `-j N`, juntar todas as falhas, `timeout-minutes: 60` na release.
- **Arquivos:** `case/gerar_case.py`, `.github/workflows/release.yml`.

### A-P3.61 Docstring do gerador e README desatualizados quanto às flags
- **Evidência:** o docstring (`:17-41`) vai só até `--layout` e não cita mixbox nem polegar_duplo. `--so-web` e `--so-esquema` faltam no `case/README.md` (o `--so-esquema` aparece só no wiring.md).
- **Cenário:** o leitor do gerador vê um terço das opções.
- **Proposta:** `--help` do argparse (A-P2.30) como fonte única e tabela completa no README.
- **Arquivos:** `case/gerar_case.py`, `case/README.md`.

### A-P3.62 Valor, LCSC e descrição da BOM em três lugares
- **Evidência:** `gen_schematic.py:171-173, 244-261` (valor e lcsc separados). `gerar_bom_cpl.py:24-41, 97` (`DESC.get(v, v)` sem avisar). `conferir_fab.py:62-78` só confere o formato. A tabela do README é mantida à mão.
- **Cenário:** muda o valor e o LCSC fica, e a JLCPCB monta o resistor errado com o CI verde.
- **Proposta:** tabela única (valor, footprint) → (LCSC, descrição), e o gerador de BOM falha quando falta uma entrada.
- **Arquivos:** `hardware/scripts/gen_schematic.py`, `gerar_bom_cpl.py`, `conferir_fab.py`, `hardware/README.md`.

### A-P3.63 5V da DevKit sem orçamento de queda
- **Evidência:** caminho VBUS → F1 → SS14 → +5V (`gen_schematic.py:252-263`). A conta dos 10 µF (`README:13`) ignora a capacitância da DevKit. Não há doc de queda de tensão.
- **Cenário:** VBUS de 4,4 V num hub mais a queda do SS14 leva a brownout no Wi-Fi, e após 3 resets o modo seguro, que parece defeito de firmware.
- **Proposta:** tabela de orçamento no README, avaliar um Schottky de Vf menor, medir o 5V com o Wi-Fi ligado na checklist de bancada.
- **Arquivos:** `hardware/README.md`, `hardware/scripts/gen_schematic.py`, `docs/problemas.md`.

### A-P3.64 Pads de acesso para IO47, IO39/40 e EN/IO0 na carrier
- **Evidência:** pads de J3 e J1-3 "unconnected" na netlist. `latencia.md:56-75` e `pinout.md` pedem esses pinos.
- **Cenário:** medir latência ou ligar o buzzer e o overlay exige soldar na DevKit.
- **Proposta:** barra 1x6 DNP (IO47, IO40, IO39, EN, IO0, GND) fora da zona da antena, com serigrafia, e pinout.md atualizado.
- **Arquivos:** `hardware/scripts/gen_schematic.py`, `gen_board.py`, `docs/pinout.md`, `docs/latencia.md`.

### A-P3.65 Três enums de comando e a política da trava espalhada em 5 lugares
- **Evidência:** `feature::Command`, `WebCommand` e `MenuCommand`. As checagens de trava estão em `feature.cpp:123-126`, `web_mode.cpp:263-276`, `main.cpp:917, 929, 1180`. Hoje as decisões coincidem.
- **Cenário:** um comando novo esquecido num dos caminhos funciona com a trava ligada.
- **Proposta:** `Action` único e uma tabela `ActionPolicy` testada em lib/core.
- **Arquivos:** `firmware/lib/core/src/feature.cpp`, `firmware/src/web_mode.cpp`, `firmware/src/main.cpp`.

### A-P3.66 Testes organizados por rodada, não por módulo
- **Evidência:** test_core (803 linhas), test_r2 (1071) e test_v3 (1357) incluem os mesmos headers. O ruleset só é testado no test_r2. `CONTRIBUTING.md:45`.
- **Cenário:** testes duplicados ou perdidos e mais conflitos de merge.
- **Proposta:** migrar aos poucos para `test_<módulo>` e atualizar o CONTRIBUTING.
- **Arquivos:** `firmware/test/*`, `CONTRIBUTING.md`.

### A-P3.67 Não há um comando único de conferência local
- **Evidência:** `CONTRIBUTING.md:19-36` lista ~14 comandos com ordem implícita e omite `conferir_pinos` e `conferir_vendor` (`ci.yml:41-44`). Não há Makefile nem pre-commit.
- **Cenário:** o PR reprova no CI ou leva um sketch com a página velha.
- **Proposta:** `gerar_tudo.sh` e `conferir_tudo.sh`, chamados também pelo ci.yml.
- **Arquivos:** `CONTRIBUTING.md`, `.github/workflows/ci.yml`, `firmware/tools/`.

### A-P3.68 Ordem dos botões e fios do visualizador repetidos sem teste de igualdade
- **Evidência:** BOTOES literal em `overlay.js:15`, `treino.js:19`, `bancada.py:17` e outros. O teste `overlay-treino.test.mjs:49` compara listas ordenadas. `visualizador/app.js:36-37` copia `detalhes_web.py:35-36`.
- **Cenário:** trocar L1/R1 no overlay acende o botão errado no stream sem nenhum teste falhar.
- **Proposta:** importar BOTOES de `protocolo.js` e comparar com `deepEqual`. Constantes dos fios em `extras` do GLB.
- **Arquivos:** `docs/overlay/overlay.js`, `docs/treino/treino.js`, `docs/visualizador/app.js`, `case/detalhes_web.py`.

### A-P3.69 gerar_case.py com estado global mutável
- **Evidência:** 4.272 linhas, 16 funções com `global` e a ordem das variantes só nos docstrings (`:740, 751, 812`). `aplicar_oled()` é chamada de novo depois de exportar (`:4266`).
- **Cenário:** uma variante nova chamada fora de ordem desalinha as peças sem erro.
- **Proposta:** separar em módulos, `Geometria` imutável e `montar_geometria()`, com hashes de `case/saida` como golden.
- **Arquivos:** `case/gerar_case.py`, `case/testes/`.

### A-P3.70 TinyUSB com todas as classes e 5 KB fixos do web_mode
- **Evidência:** pelo `.map`, ~29,6 KB de `.bss` em classes TinyUSB sem uso. `web_mode.cpp:181` (3072 B) e `:212` (2048 B) estáticos. RAM em 28,4%.
- **Cenário:** recursos futuros reduzem o `heap_min` sem que se perceba a origem.
- **Proposta:** alocar os buffers do web_mode só no modo Wi-Fi. Guardar `size -A` no CI com limite. `custom_sdkconfig` só se faltar RAM (decisão do dono).
- **Arquivos:** `firmware/src/web_mode.cpp`, `firmware/platformio.ini`.

### A-P3.71 Ponte "RGB" do YD-ESP32-S3 não documentada
- **Evidência:** grep por jumper ou ponte de solda não acha nada nos docs. `montagem.md:30` usa o LED como teste e `bom.md:25` recomenda o YD. Relatos de fórum citam unidades com a ponte aberta (não conferido em hardware).
- **Cenário:** o usuário acha que a gravação falhou e devolve a placa.
- **Proposta:** aviso no montagem.md, no problemas.md e na BOM. Conferir a enumeração no PC como teste alternativo.
- **Arquivos:** `docs/montagem.md`, `docs/bom.md`, `docs/problemas.md`.

### A-P3.72 Sem dica de modo USB errado
- **Evidência:** o modo vem só do combo de boot (`config.cpp:163-166`). Não há indicação quando o host não configura o controle (`problemas.md:7` trata só por texto).
- **Cenário:** um controle em XInput levado a um Switch fica mudo sem pista.
- **Proposta:** depois de ~5 s sem configuração do host, dica no OLED ou padrão de LED documentado. Lógica pura e testável.
- **Arquivos:** `firmware/src/main.cpp`, `firmware/src/leds.cpp`, `docs/problemas.md`.

### A-P3.73 Bit DIRECAO_E_ALAVANCA reservado e nunca gerado
- **Evidência:** `conformity.h:28` (`kDirectionAndLever`, reservado). Os textos dele continuam em `conformity.cpp:34, 48`.
- **Cenário:** textos e traduções mantidos para um aviso que nunca aparece.
- **Proposta:** remover (sempre 0) ou implementar. Documentar a escolha.
- **Arquivos:** `firmware/lib/core/src/conformity.{h,cpp}`.

### A-P3.74 README cita a DevKitC-1 nos passos de gravação
- **Evidência:** `README.md:218` e `platformio.ini:3`, enquanto `bom.md:25` recomenda o YD porque a DevKitC-1 não encaixa na placa de expansão. A parte sobre a "PCB hot-swap" foi refutada: o item pede Choc v2, diferente da placa MX que já existe.
- **Cenário:** um iniciante compra a placa errada.
- **Proposta:** "a DevKit (YD-ESP32-S3 ou DevKitC-1)".
- **Arquivos:** `README.md`, `firmware/platformio.ini`.

## Sugestões de evolução

Todas respeitam as decisões fixas: ESP32-S3, USB com fio, botões mecânicos e poucas bibliotecas.

1. **Núcleo de entrada testável (`InputPipeline` + `LockSwitch` em lib/core).** Reduz main.cpp a E/S e permite testar por propriedade a cadeia inteira, incluindo menu, camada, trava e 4 direções. É a mudança que mais protege o torneio (A-P2.4, A-P3.1, A-P2.2).
2. **Política de entrada presa de ponta a ponta.** Uma máscara `quiet` usada por gravação, menu, autoteste e reaplicação de GPIO, mais o gate de soltura em todos os combos de boot (A-P1.1, A-P2.1, A-P2.5).
3. **Configuração à prova de versões.** Global tolerante campo a campo, cópia A/B sempre canônica, decisão de boot pura e testada, e campo de capacidades na info, para a página e o firmware negociarem faixas (A-P2.6, A-P2.7, A-P3.7).
4. **Confirmação real de gravação.** Resultado da última gravação e LoadStatus no diagnóstico (ID 10) e em `/api/estado`. As páginas só dizem "salvo" depois de confirmar (A-P2.8).
5. **Bloco "extras" configurável em runtime** (LED, buzzer, TX do overlay) com lista branca de GPIOs. Leva acessibilidade e streaming ao caminho sem compilar, usando só gpio, LEDC e UART (A-P2.45).
6. **Aviso de conformidade sem OLED** e dica de modo USB errado por padrões de LED documentados, testáveis no PC (A-P2.46, A-P3.72).
7. **Fonte única de dados entre camadas.** O `.kicad_pcb` alimenta o case, `regras.json` alimenta C++, JS, Python e textos, `protocolo4.json` alimenta overlay, treino e HIL, e os `relatorio.json` alimentam BOM e docs. Cada uma com uma conferência no CI (A-P1.8, A-P3.37, A-P3.68, A-P2.35).
8. **Repositório leve.** `.gitattributes` para gerados, web_page.h gerado no build, STL, STEP e GLB só na release (A-P2.32, A-P2.42).
9. **Botão "Relatar no GitHub" no configurador.** Facilita o primeiro relato em hardware real, de que o projeto depende (A-P2.48).
10. **Carrier v2.2.** Blindagem e TVS junto do J5, SRV próximos dos conectores opcionais, ordem do EXP igual à do módulo, jacks na borda da frente e barra de pads de teste (A-P2.36 a A-P2.39, A-P3.64).

## Plano de execução sugerido

Os lotes podem ser aplicados juntos, na ordem abaixo.

1. **Lote 0: destravar o site (imediato, sem firmware novo).** A-P1.5 (links), A-P1.3 (textos do merged), A-P2.29 (SECURITY.md), A-P2.26 (textos SNK), A-P2.27 e A-P2.35 (lastro e números), A-P2.28 (Arduino IDE). Depois, decidir A-P1.2: publicar uma rc com o firmware do main e ligar o Pages por Actions, ou fazer o configurador aceitar o protocolo 3 só para leitura.
2. **Lote 1: release e CI seguros (antes da próxima tag).** A-P1.7, A-P1.6, A-P2.23, A-P3.52, A-P3.47 (pipefail e TinyUSB), A-P3.48, A-P2.22, A-P2.24, A-P2.25, A-P2.21, A-P3.46, A-P3.51.
3. **Lote 2: firmware, robustez do laço.** A-P1.1, A-P2.1, A-P2.5, A-P2.2, A-P2.3, A-P3.1 a A-P3.4, A-P3.20, A-P3.27. Junto, a extração do A-P2.4 com testes de cadeia e os testes A-P2.14 e A-P3.36.
4. **Lote 3: firmware, configuração e gravação.** A-P2.6, A-P3.14, A-P2.7, A-P3.5, A-P3.24, A-P2.8 (com as páginas), A-P3.9, A-P3.11, A-P3.29, e os fuzz e testes A-P3.8, A-P3.10, A-P3.33, A-P3.34.
5. **Lote 4: Wi-Fi e segurança.** A-P2.10, A-P2.11, A-P3.41, A-P3.26, A-P3.25, A-P3.30, A-P3.23, A-P3.32 e os testes A-P2.12 e A-P2.43.
6. **Lote 5: USB e medição.** A-P2.9, A-P2.13, A-P3.17, A-P3.16, A-P3.15, A-P3.19, A-P3.21, A-P3.22, A-P3.6, A-P3.18.
7. **Lote 6: páginas web.** A-P1.4, A-P2.15 a A-P2.20, A-P3.40, A-P3.42 a A-P3.44, A-P3.68, A-P2.48.
8. **Lote 7: case.** A-P2.30 (argparse) primeiro, depois A-P2.31, A-P2.33, A-P2.34, A-P3.58 a A-P3.61, A-P1.8 (modelagem dos conectores e conferência contra o .kicad_pcb) e A-P2.32. A-P3.69 por último, em PRs pequenos.
9. **Lote 8: hardware (carrier v2.2).** A-P2.39, A-P2.36, A-P2.37, A-P2.38, A-P2.41, A-P2.40, A-P3.62 a A-P3.64, A-P3.54. Tudo sujeito a validação em bancada pelo dono.
10. **Lote 9: manutenção e evolução.** A-P2.42, A-P2.44, A-P3.65 a A-P3.67, A-P3.70, A-P2.45 a A-P2.47, A-P3.72, A-P3.73 e docs menores (A-P3.13, A-P3.53, A-P3.55 a A-P3.57, A-P3.71, A-P3.74).

## Descartados

- **#96** (menu corta o nome do perfil em 8 letras): refutado. O código bate com o comentário ("P1 " + 8 = 11 colunas), e o prefixo P1/P2 distingue os perfis.
- **#21** (reaplicação de GPIO bloqueada): duplicado de #1, incorporado em A-P2.1.
- **#27** (gravação adiada com entrada presa): duplicado de #1, incorporado em A-P2.1.
- **#23** (SaveReboot "executado" sem gravar): duplicado de #12, incorporado em A-P2.8 (inclusive o caso do modo seguro).
- **#36** (POST /api/config 204 antes de gravar): duplicado de #12, incorporado em A-P2.8 (recusa no handler com readOnly).
- **#29** (modo composto, estatísticas e configurador): duplicado de #13, incorporado em A-P3.6.
- **#49** (correções da R2 sem teste em src/): duplicado de #5, incorporado em A-P2.4 (LockSwitch e msFromUs64).
- **#123** (main.cpp concentra o pipeline e a trava): duplicado de #5, incorporado em A-P2.4.
- **#112** (case sem os conectores da v2.1, frente hardware): duplicado de #98, incorporado em A-P1.8.
- **#121** (case copia as cotas da PCB sem conferência): duplicado de #98, incorporado em A-P1.8 (proposta de conferência).
- **#117** (acessibilidade.md e o ponto de ligação dos jacks): duplicado de #91, incorporado em A-P3.54.
- **#120** (coluna fourWayAllowed morta, frente arquitetura): duplicado de #55, incorporado em A-P3.37.
- **#131** (site: protocolo 4 x gravador de protocolo 3): duplicado de #85, incorporado em A-P1.2.
- **#137** (Arduino IDE sem Flash Size e Partition Scheme): duplicado de #88, incorporado em A-P2.28.
- **#140** (a cópia A/B restaura trava e modo após o merged): duplicado de #132, incorporado em A-P1.3.
- **#95** (LED fixo no GPIO48): confirmado, mas é a mesma proposta de #133, fundido em A-P2.45.
- **#142 (parte "PCB hot-swap")**: refutada (o item pede Choc v2, diferente da placa MX existente). A parte da DevKitC-1 ficou em A-P3.74.

## Estado da aplicação

Situação de cada item depois da rodada "aplicar todos" (10/12/2026). Nada foi testado em hardware: "feito" quer dizer código, testes no PC e documentação. Dono = área que fez (ou deve fazer) o item: FW1 (núcleo e laço), FW2 (plataforma), WEB (páginas), CI (workflows e ferramentas), DOC (documentação), CASE, HW (carrier) e SYNC (conferência final dos docs); "dono" sozinho é o mantenedor do repositório.

Resumo: 115 feito, 11 parcial, 4 fora (130 itens), já contando as correções da revisão.

| ID | Estado | Dono | Nota |
|---|---|---|---|
| A-P1.1 | feito | FW1, DOC | `planBootCombo`: todo combo de boot, inclusive o `S2` do Wi-Fi, passa pelo portão de soltura; S2 preso vira entrada presa. Teste em test_pipeline; uso.md e problemas.md |
| A-P1.2 | feito (opção b) | WEB, CI, DOC; dono | configurador abre o protocolo 3 só para leitura (`PROTOCOLOS_SO_LEITURA`); manifest com `protocolo` e `conferir_protocolo.py`; caminho (a) no CONTRIBUTING. Tag 2.2.0 e Pages pelo Actions: dono |
| A-P1.3 | feito | CI, DOC, SYNC | merged.bin cobre a cópia A/B com 0xFF (zera de verdade); uso.md, problemas.md, README, release.yml e CHANGELOG |
| A-P1.4 | feito | WEB | `receber()` novo/mantido/conflito; e2e de reconexão |
| A-P1.5 | feito | DOC, WEB | links da landing para o GitHub; licenças do gravador para THIRD_PARTY_NOTICES/LICENSES no GitHub. A pasta `gravar/licencas/` do pages.yml ficou redundante (CI decide) |
| A-P1.6 | feito | CI, CASE | release copia todas as `pecas_impressao` (STL e 3MF) e falha se faltar alguma essencial |
| A-P1.7 | feito | CI | job `conferir`: commit no branch padrão, CI verde, `conferir_gerados.sh`; fab só depois de `conferir_fab` + `conferir_regeneracao` |
| A-P1.8 | feito | CASE, HW, DOC, CI | case modela Brook/J7/J8/jacks; jacks da v2.2 na borda da frente com abertura; `conferir_carrier_case.py` 86/86, rodado pelo `conferir_gerados.sh` no CI, com a placa nos filtros de caminho |
| A-P2.1 | feito | FW1 | máscara `quiet = físico & ~preso` |
| A-P2.2 | feito | FW1 | `Menu::afterValueChange` ignora as direções até soltar |
| A-P2.3 | feito | FW1 | acumulador de 64 bits no ScreenSaver |
| A-P2.4 | feito | FW1 | `InputPipeline` em lib/core e 20 testes da cadeia |
| A-P2.5 | feito | FW1 | `SaveScheduler::noteInput` |
| A-P2.6 | feito | FW1 | `planBoot` puro; cópia A/B sempre com o blob v4 canônico |
| A-P2.7 | feito | FW1 | `decodeGlobal` campo a campo (Recovered, `badGlobal`) |
| A-P2.8 | feito | FW1, FW2, WEB | Done/SaveFailed/Stale no WebHID; 204/403/409/500/503 no Wi-Fi; diag [19], [60]–[62]; páginas mostram o resultado |
| A-P2.9 | feito | FW2, SYNC | `ChangeClock`; latencia.md |
| A-P2.10 | feito | FW2, WEB, SYNC | AP reconfigurado ~0,5 s depois e deauth; aviso na página; uso.md e SECURITY.md. Não testado em hardware |
| A-P2.11 | feito | FW2, SYNC | só `WebVerdict::Allow` renova; uso.md e SECURITY.md |
| A-P2.12 | feito | FW1, FW2 | casos negativos e oráculo independente no fuzz; cabeçalho longo |
| A-P2.13 | feito | FW1 | UsbTiming ressincroniza |
| A-P2.14 | feito | FW1 | todos os atalhos da camada testados |
| A-P2.15 | feito | WEB, SYNC | exporta a `base`; uso.md |
| A-P2.16 | feito | WEB | `LinhaDoTempo.reancorar()` |
| A-P2.17 | feito | WEB | `direcoesDoHat` e `?layout_hid=1`; posição do hat não conferida num aparelho real |
| A-P2.18 | feito | WEB | `sincronizar()` a cada 1 s; `recusaTrava` cita a chave LOCK |
| A-P2.19 | feito | WEB | `firmware/web/formulario.js` comum |
| A-P2.20 | feito | WEB | wifi.spec serve o `web_page.h` com a CSP do firmware; e2e novos |
| A-P2.21 | feito | CI, CASE; dono | `.python-version` 3.12 e `conferir_locks.py`; case/README. Dono: recriar o `.venv-cad` em 3.12 |
| A-P2.22 | feito | CI, SYNC | `--com-bin` saiu, sai com 1 se conferência falhar; CONTRIBUTING |
| A-P2.23 | feito | CI | rascunho existente é apagado antes do create |
| A-P2.24 | feito | CI | fuzz, links e SVG também em push no main |
| A-P2.25 | feito | CI | `HID_KERNEL_OBRIGATORIO`, gravador sem continue-on-error, fatiar condicionado |
| A-P2.26 | feito | DOC, WEB | uso.md, torneio.md e textos do validador |
| A-P2.27 | feito | DOC, CASE, SYNC | montagem.md, bom.md, case/README, case-variantes e CHANGELOG com 5 mm, uma chapa por moldura e massas do relatório |
| A-P2.28 | feito | DOC, FW2, CI | README, cabeçalho do sketch e aviso de tamanho do app no CI |
| A-P2.29 | feito | DOC | SECURITY.md condicional |
| A-P2.30 | feito | CASE | argparse com recusas antes da geometria |
| A-P2.31 | feito | CASE | `recusa_combinacao` com a explicação certa |
| A-P2.32 | parcial | CASE; dono | STEP com data fixa feito. Falta decidir a política de versionamento de `case/saida` (.gitignore, `git rm --cached`, filter-repo): dono e CI |
| A-P2.33 | feito | CASE, CI | `origem` no relatório, `conferir_saida.py`, release gera cada variante em pasta vazia; `conferir_saida.py` e `tabelas_docs.py --conferir` rodam no `conferir_gerados.sh` do CI |
| A-P2.34 | feito | CASE | prévias aditivas em todas as variantes |
| A-P2.35 | parcial | CASE, DOC, SYNC | tabela gerada "Fixação, lastro e massa" em case-variantes (com `--conferir`); bom.md aponta para ela e foi corrigido à mão. Falta teste automático dos números do bom.md (CI/DOC) |
| A-P2.36 | feito | HW | trilhas de 1 mm, 0 Ω junto do pad |
| A-P2.37 | feito | HW | D2 a 5,4 mm do VBUS |
| A-P2.38 | feito | HW | U7 junto dos jacks, J7 junto do U5; Brook (J6) só documentado |
| A-P2.39 | feito | HW, CASE, SYNC | EXP 1 GND, 2 3V3, 3 SCL, 4 SDA; wiring.md e pinout.md |
| A-P2.40 | feito | HW, CI | conferir_regeneracao compara trilhas, zonas, Gerbers e o botão; release roda o conferidor |
| A-P2.41 | feito | HW, CI | o gerador lê pinout.md e confere com o pins.h; `conferir_pinos.py --kicad` confere na netlist LOCK, I2C_SDA, I2C_SCL, o pino de latência e a ordem do J2 |
| A-P2.42 | parcial | CI, FW2 | `.gitattributes` feito. Falta gerar o `web_page.h` no build e tirá-lo do git (FW2) |
| A-P2.43 | feito | WEB, FW1, FW2 | contrato por fonte em `test/wifi-json.test.js`; `textoAutoteste` aceita os dois nomes. Golden nativo opcional |
| A-P2.44 | parcial | FW2 | ordem dos headers pelos `#include`; faltam `<sketch>/src/` e repensar o arquivo único |
| A-P2.45 | fora (adiado) | FW2, DOC | bloco "extras" em runtime muda o v4, as páginas e o menu; aviso no wiring.md e uso.md |
| A-P2.46 | feito | FW1, SYNC | 6 piscadas brancas rápidas; uso.md, torneio.md e problemas.md |
| A-P2.47 | fora (adiado) | WEB | treino pela Gamepad API pede desenho próprio |
| A-P2.48 | feito | WEB, SYNC | `relato.js`, "Copiar diagnóstico" e "Relatar no GitHub"; compatibilidade.md |
| A-P3.1 | feito | FW1 | alternar recebe máscara 0 com a camada |
| A-P3.2 | feito | FW1 | `fourWay_.apply` sempre |
| A-P3.3 | feito | FW1, FW2 | sem showStatus duplo; `samePlan` em leds.cpp |
| A-P3.4 | feito | FW1 | `kLastDpadMode`, `% kProfiles` e static_asserts |
| A-P3.5 | feito | FW1 | `SlotInfo.magic`, static_assert de kConfigSize |
| A-P3.6 | feito | FW2, WEB | canal de configuração no composto; página mostra sem salvar |
| A-P3.7 | fora (adiado) | FW1 | capacidades mudam o layout da info: protocolo 5 |
| A-P3.8 | feito | FW1 | fuzz_backup_slot estruturado |
| A-P3.9 | feito | FW1 | tamanho exato no estrito; byte a mais = Recovered |
| A-P3.10 | feito | FW1 | IDs 0..12, mudança externa e 17 sementes |
| A-P3.11 | feito | FW1, WEB | `Endpoint::publish` marca stale; Status 10 |
| A-P3.12 | feito | FW1 | parseBackupBlob removido |
| A-P3.13 | feito | DOC | pedido-pid.md: ID 1 + 2–11 e o 0 do PS3 |
| A-P3.14 | feito | FW1 | boot regrava a cópia A/B com o v4 canônico |
| A-P3.15 | feito | FW2, WEB | ID 11 com 58 bytes e `elf`; aviso de outro firmware |
| A-P3.16 | feito | FW2, SYNC | pino só sem SETUP desde a última conclusão; latencia.md |
| A-P3.17 | feito | FW2 | regra em `UsbTiming::onHook*`, com testes |
| A-P3.18 | feito | FW2 | `--wrap=tud_descriptor_string_cb`; não testado no Windows |
| A-P3.19 | feito | FW2 | `usbActiveMode`/`usbConfigChannel` |
| A-P3.20 | feito | FW1 | quietude, prazo de 10 s e setores de 4 KB |
| A-P3.21 | feito | FW2; dono | flag volátil e Config global; medir o p99 numa placa: dono |
| A-P3.22 | feito | FW2 | BCD com static_assert |
| A-P3.23 | feito | FW2, SYNC | `formatWifiScreen`; uso.md |
| A-P3.24 | feito | FW1 | cópia A/B apagada antes da NVS |
| A-P3.25 | feito | FW2 | handlers contados e conferidos |
| A-P3.26 | feito | FW2, SYNC | `kWebHeaderTooLong` = 403; SECURITY.md |
| A-P3.27 | feito | FW2 | RMT assíncrono |
| A-P3.28 | feito | FW2, SYNC | reenvio a cada 100 ms; pinout.md |
| A-P3.29 | feito | FW1, FW2 | `kDiagNoBackup` e partição no sketch |
| A-P3.30 | feito | FW2 | retornos conferidos; DNS com pausa |
| A-P3.31 | parcial | FW2 | `status_led` e `wifi_screen` testados; as outras telas do OLED continuam em src/ |
| A-P3.32 | feito | FW2 | código morto removido; web_mode.h corrigido |
| A-P3.33 | feito | FW1 | ida e volta sorteia todos os campos v4 |
| A-P3.34 | feito | FW1 | `gerar_sementes.py`, corpus e dicionário. O CI ainda não regera as sementes antes do fuzz (opcional) |
| A-P3.35 | feito | FW1 | passeio aleatório de 200 mil passos |
| A-P3.36 | feito | FW1 | volta do relógio testada nos módulos |
| A-P3.37 | feito | FW1, WEB, SYNC | `fourWayAllowedBy` no validador; torneio.md e uso.md |
| A-P3.38 | feito | FW1 | TEST_FAIL_MESSAGE sem o regras.json |
| A-P3.39 | feito | FW1, WEB, CI | gcovr 96/88 e `npm run test:cobertura`, que o job web do CI passa a rodar |
| A-P3.40 | feito | WEB, DOC | páginas em pt/en e `?lang=`; docs/index.html não diz mais que treino, overlay e visualizador são só em português |
| A-P3.41 | feito | WEB | timeout, novas tentativas, pausa e botões desligados |
| A-P3.42 | feito | WEB | `cedoDemais()` e antecipação fora do HID |
| A-P3.43 | feito | WEB | `docs/configurar/hid.js` |
| A-P3.44 | feito | WEB | VERSAO pelo hash e teste da lista |
| A-P3.45 | feito | CI | pages.yml confere o protocolo da release |
| A-P3.46 | feito | CI | chaves de cache separadas |
| A-P3.47 | feito | CI | `shell: bash`, `conferir_plataforma.sh`, action comum |
| A-P3.48 | feito | CI | `--exigir` no SBOM |
| A-P3.49 | feito | CI | Latest pela maior estável |
| A-P3.50 | parcial | CI | Dockerfile do KiCad, `versoes-fixadas.json` e `conferir_versoes_fixas.py`. Falta alinhar `case/testes/requirements.txt` (pytest 8.3.4) ao 9.2.0 (CI; hoje só aviso) |
| A-P3.51 | feito | CI | filtro de caminhos, timeouts, "CI ok", matriz de variantes |
| A-P3.52 | feito | CI | todos os assets comparados e as 3 SHA256SUMS |
| A-P3.53 | feito | DOC, CI | tabela única entre marcadores; `conferir_menu_doc.py` no conferir_gerados |
| A-P3.54 | feito | DOC, HW, SYNC | acessibilidade.md e hardware/README na v2.2 |
| A-P3.55 | feito | DOC, CI | CONTRIBUTING e cmp dos vetores no conferir_gerados |
| A-P3.56 | feito | DOC, CASE | temperatura + ~10 °C |
| A-P3.57 | feito | DOC | pedido-pid.md é a fonte única |
| A-P3.58 | feito | CASE | folga medida por parte |
| A-P3.59 | feito | CASE | emenda desvia de chave e jacks; testes das recusas |
| A-P3.60 | feito | CASE, CI | `--variantes -j N`; timeouts no CI |
| A-P3.61 | feito | CASE | docstring, `--help` e README conferidos por teste |
| A-P3.62 | feito | HW | `pecas.py` como tabela única |
| A-P3.63 | feito | HW, DOC, SYNC | orçamento do 5V no hardware/README; problemas.md |
| A-P3.64 | feito | HW, SYNC | J9 DNP; pinout.md, latencia.md, wiring.md e bom.md |
| A-P3.65 | fora (adiado) | FW1 | ActionPolicy mexe na página e no Wi-Fi |
| A-P3.66 | parcial | FW1, SYNC | suítes por módulo novas; migração das suítes por rodada é incremental |
| A-P3.67 | feito | CI, SYNC | `conferir_gerados.sh`, `conferir_tudo.sh`, `gerar_tudo.sh`; CONTRIBUTING e README |
| A-P3.68 | feito | CASE, WEB | extras no GLB e BOTOES de protocolo.js |
| A-P3.69 | parcial | CASE | 1º passo (carrier_v2.py, origem.py, CLI pura); plano em pesquisa-case.md §26 |
| A-P3.70 | parcial | FW2, CI; dono | JSON do Wi-Fi em malloc (RAM 27,0 %). Falta o CI guardar `size -A` com limite e decidir as classes da TinyUSB (`custom_sdkconfig`, dono) |
| A-P3.71 | feito | DOC | ponte RGB em montagem, bom e problemas |
| A-P3.72 | parcial | FW2, SYNC | LED devagar + `SEM USB` (já existia), problemas.md. "Configurou mas não lê" não é detectado |
| A-P3.73 | feito | FW1, SYNC | bit reservado documentado; torneio.md |
| A-P3.74 | parcial | DOC, FW1 | README corrigido. Falta o comentário do `firmware/platformio.ini` (linha 3, "da DevKitC-1") |

### Pendências entre áreas

Pedidos que ficaram abertos no fim da rodada (nenhum muda o comportamento do firmware publicado):

- **CI**
  - Teste automático dos números do bom.md (A-P2.35).
  - Guardar `size -A` do `firmware.elf` com limite (A-P3.70).
  - Alinhar `case/testes/requirements.txt` (pytest 8.3.4) ao `ferramentas-ci` (9.2.0) (A-P3.50).
  - Opcional: `fuzz.yml` rodar `firmware/test/fuzz/gerar_sementes.py` (A-P3.34); `links.yml` deixar de excluir `gravar/licencas` e decidir se a pasta `gravar/licencas/` do `pages.yml` sai (A-P1.5).
- **FW1:** comentário da linha 3 do `firmware/platformio.ini` ("DevKit: YD-ESP32-S3 ou DevKitC-1") (A-P3.74).
- **FW2:** gerar o `web_page.h` no build (A-P2.42, passo 2); `<sketch>/src/` no gerador do sketch (A-P2.44); telas do OLED em lib/core (A-P3.31).
- **Adiados para uma rodada própria:** A-P2.45 (extras em runtime), A-P2.47 (treino pela Gamepad API), A-P3.7 (capacidades no protocolo 5) e A-P3.65 (ActionPolicy).
- **Dono:**
  - publicar a 2.2.0 (rc opcional) e passar o Pages para o GitHub Actions (`PAGES_POR_ACTIONS`), roteiro no CONTRIBUTING (A-P1.2); depois disso, decidir se `PROTOCOLOS_SO_LEITURA` continua com o 3;
  - exigir o check "CI ok" na proteção do branch `main`;
  - recriar o `.venv-cad` em Python 3.12 (A-P2.21);
  - política de versionamento de `case/saida` (A-P2.32);
  - classes da TinyUSB via `custom_sdkconfig` (A-P3.70);
  - testes de bancada listados nas notas de cada área: S2 preso no boot, gravação adiada pelo configurador, troca de senha do Wi-Fi, LED pelo RMT, pino "lido pelo host" com o configurador aberto, build composto no Windows, overlay por UART, p99 do laço, piscadas de aviso, hat da Gamepad API, plugues e jacks da carrier no case, 5V com Wi-Fi ligado.
