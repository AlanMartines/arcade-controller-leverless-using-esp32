# Pesquisa de melhorias — rodada 2 (dezembro de 2026)

Base: commit `05d5894` (versão 2.1.0 + melhorias não lançadas). Este relatório complementa `docs/pesquisa-melhorias-2026-12.md`, cujos itens já foram aplicados. Só entram aqui coisas novas, aprofundamentos ou correções do que foi feito. Nada foi testado em hardware: toda afirmação sobre comportamento no aparelho é de código, documentação ou fonte externa.

Confiança: **alta** = conferido no código local e em fonte primária; **média** = fonte primária plausível, ainda não conferida no aparelho ou com trecho não confirmado; **baixa** = inferência ou fonte secundária.

## Resumo executivo

1. A medição de latência leitura→conclusão USB tem uma **corrida** que pode gerar amostras falsas no balde mais baixo e puxar o p50 para baixo. Além disso, `docs/latencia.md` está errado: a ISR da USB e a tarefa `usbd` dividem o núcleo 1 com o laço de leitura.
2. **Torneio:** pelo CPT 2026 (v2.00), no SF6 só o Neutro passa. A tabela atual libera modos proibidos na EVO, no Combo Breaker e na EVO Japan. O modo 4 direções não gera aviso no validador. Os eventos grandes rodam em PS5 e só aceitam conversor Brook.
3. **Robustez:** `saveConfig()` pausa a leitura e a USB no meio do jogo. O núcleo Arduino pode formatar a NVS inteira sem avisar, e o core dump que já é gravado na flash nunca é lido.
4. **Release:** o gravador web serve um build local que se diz 2.1.0 e não pode ser verificado. O framework e o esptool não estão fixados, e as dependências Python transitivas não têm hash. Os binários saem sem os avisos de licença LGPL/Apache.
5. **Comunidade:** o link de Discussions dá 404. O Pages entrega Markdown cru. Falta uma FAQ por sintoma.
6. **Hardware, case e web:** recomendar ponteira em vez de ponta estanhada, fechar o case por baixo, travar os pés de verdade, ter peça de teste para insertos e ímãs, tornar o importar backup acessível pelo teclado e corrigir 3 erros do teste de botões.

## Tabela de prioridades

| ID | Título | Esforço | Frente |
|---|---|---|---|
| R2-P1.1 | Corrida na medição leitura→conclusão USB (casar por número de sequência) | P | latência-usb |
| R2-P1.2 | PID pelo pid.codes (VID 1209) para o xpad do Linux ligar o XInput | P | consoles |
| R2-P1.3 | Botão PS no PS3: GET_REPORT de feature 0x0300 com bytes mágicos | P | consoles |
| R2-P1.4 | Tabela de torneio: CPT 2026 (SF6 só Neutro) e divisão por jogo na EVO, CB e EVO Japan | P | torneio-socd |
| R2-P1.5 | PS4/PS5 e conversores: plataforma dos eventos, Brook e por que não ter dongle interno | P | torneio-socd + consoles |
| R2-P1.6 | Aviso MODO_4_DIRECOES no validador de conformidade | P | torneio-socd |
| R2-P1.7 | Gravação da configuração adiada e agrupada, longe da partida | P | robustez-firmware |
| R2-P1.8 | Cópia A/B da configuração na partição spiffs contra a formatação da NVS pelo núcleo | M | robustez-firmware |
| R2-P1.9 | Diagnóstico de campo: resumo do core dump, ELF na release e elf_sha256 exposto | P | robustez + release |
| R2-P1.10 | Conformidade HID no kernel Linux via uhid no CI | M | testes-qa |
| R2-P1.11 | Corpus do fuzz persistente e fuzz em PR (cache ou ClusterFuzzLite) | P | testes-qa |
| R2-P1.12 | Testes de interface com Playwright, WebHID falso e axe-core | M | testes-qa + web |
| R2-P1.13 | `conferir_pinos.py`: pins.h × pinout.md × netlist × strapping × MINI-1 | P | testes-qa |
| R2-P1.14 | Ponteira, não ponta estanhada, no borne de parafuso | P | pcb-hardware |
| R2-P1.15 | Case fechado por baixo, tampo sem parafusos | M | case |
| R2-P1.16 | Antiderrapante: pé travado, mais área e material com mais atrito | P | case |
| R2-P1.17 | Peça de teste para insertos, furos-guia, ímã, cauda de andorinha e pé | P | case |
| R2-P1.18 | "Importar backup" inacessível pelo teclado | P | web |
| R2-P1.19 | Teste de botões: modo Teclado, pads[0] e layout não salvo | P | web |
| R2-P1.20 | Gravador web: publicar só os binários da release atestada | M | release |
| R2-P1.21 | Fixar framework-arduinoespressif32 e tool-esptool (snapshot no CI) | P | release |
| R2-P1.22 | Dependências Python com lock e `--require-hashes` | P | release |
| R2-P1.23 | Discussions 404 e metadados vazios do repositório | P | docs-comunidade |
| R2-P1.24 | Site de documentação de verdade (Zensical/MkDocs por Actions) | M | docs-comunidade |
| R2-P1.25 | Avisos de licença de terceiros (LGPL-2.1/Apache-2.0) junto dos binários | P | docs-comunidade |
| R2-P1.26 | FAQ de solução de problemas por sintoma | P | docs-comunidade |
| R2-P2.1 | USB no núcleo 1: corrigir a doc e fazer o experimento A/B pela única via possível | P | latência-usb |
| R2-P2.2 | Fim da medição na ISR com `tud_event_hook_cb` | M | latência-usb |
| R2-P2.3 | Segundo pino marcador em "relatório lido pelo host" | P | latência-usb |
| R2-P2.4 | Taxa real de polling no modo de medição contínua | P | latência-usb |
| R2-P2.5 | Modo "teste de polling" para Gamepadla, evhz e Gamepad API | P | latência-usb |
| R2-P2.6 | Desbloquear o XInput composto (P2.13 anterior), com modo AUTO como futuro | M | consoles |
| R2-P2.7 | XInput com o descritor completo de 4 interfaces para adaptadores | P | consoles |
| R2-P2.8 | Recomendar Switch/XInput no Steam e no Steam Deck (SDL já reconhece) | P | consoles |
| R2-P2.9 | Android: recomendar XInput (keylayout próprio no AOSP) | P | consoles |
| R2-P2.10 | Modos para minis retrô (Astro City, Egret II, NEOGEO, MD, PCE, PS Classic) e OG Xbox depois | M | consoles |
| R2-P2.11 | Chave física de trava (modo torneio) no IO21 | M | concorrentes |
| R2-P2.12 | Formato v4: nome e jogo-alvo por perfil, presets por jogo validados pela tabela de regras | M | torneio + concorrentes + extras |
| R2-P2.13 | Aviso de firmware desatualizado no configurador | P | web |
| R2-P2.14 | Brasil: Evo Brazil 2027 e CPT World Warrior Brasil na tabela | P | torneio-socd |
| R2-P2.15 | Estado visível sem display: piscadas por SOCD/perfil e buzzer opcional | P | torneio + extras |
| R2-P2.16 | Combos de boot de modo USB com a trava: tempo mínimo ou só na sessão | P | torneio-socd |
| R2-P2.17 | Fontes de regulamento com trecho literal e cópia no Wayback | P | torneio-socd |
| R2-P2.18 | Análise estática (`pio check`) e -Werror no código do projeto | P | robustez-firmware |
| R2-P2.19 | Wi-Fi do modo configuração com potência de TX reduzida | P | robustez-firmware |
| R2-P2.20 | ESD/EMI: reaplicar GPIOs, detectar entrada presa e exigir soltura nos combos | M | robustez-firmware |
| R2-P2.21 | bMaxPower de 500 mA: medir e declarar um valor realista | P | robustez-firmware |
| R2-P2.22 | Bancada HIL self-hosted (Pi + uhubctl + micro apertando botões) | G | testes-qa |
| R2-P2.23 | Teste diferencial do SOCD contra o GP2040-CE | P | testes-qa |
| R2-P2.24 | Simulação do firmware real (Wokwi CI ou QEMU) | M | testes-qa |
| R2-P2.25 | PCB: DRC da JLCPCB, regeneração conferida, BOM/CPL × placa, diff visual | M | testes-qa |
| R2-P2.26 | VBUS: TVS, bulk amortecido e PTC opcional | P | pcb-hardware |
| R2-P2.27 | SRV05-4: resistor no pino 5 em vez de ligação direta ao 3V3 | P | pcb-hardware |
| R2-P2.28 | Header Brook de 20 vias e JST de 4 vias em paralelo com os bornes | M | pcb-hardware |
| R2-P2.29 | CPL com correção de rotação e de centro por footprint | P | pcb-hardware |
| R2-P2.30 | Bisel maior na borda da frente | P | case |
| R2-P2.31 | Layouts Mixbox e polegar duplo; tampões para furos sem uso | P | case |
| R2-P2.32 | Apoio de palma como peça separada | M | case |
| R2-P2.33 | Guia de material por uso (PETG/ASA/PLA) e temperatura do inserto | P | case |
| R2-P2.34 | Teste ao vivo pelo WebHID (`inputreport`) com o SVG do Wi-Fi | M | web |
| R2-P2.35 | Trusted Types na CSP | P | web |
| R2-P2.36 | Erros por campo (aria-invalid) e regiões ao vivo comedidas | P | web |
| R2-P2.37 | i18n do configurador WebHID (pt/en; es-419 opcional) | M | web + docs |
| R2-P2.38 | SBOM CycloneDX atestado na release | M | release |
| R2-P2.39 | Release imutável, rascunho antes de publicar e bundle de assinatura | P | release |
| R2-P2.40 | OpenSSF Scorecard, CodeQL sem build e rulesets de main e de tags | P | release |
| R2-P2.41 | Pré-releases -rc.N e identificação do commit no binário | P | release |
| R2-P2.42 | ESP Web Tools e three.js vendorizados com versão e hash | P | release |
| R2-P2.43 | Diagrama de fiação interativo no teste de botões | M | docs-comunidade |
| R2-P2.44 | Vídeos curtos e GIFs gerados por script | M | docs-comunidade |
| R2-P2.45 | Galeria "Mostre seu controle" e checklist para o OpenStickCommunity/Hardware | P | docs-comunidade |
| R2-P2.46 | Overlay de entradas para OBS (WebHID + Gamepad API) | M | recursos-extras |
| R2-P2.47 | Overlay jogando em console: UART com fio + Web Serial | M | recursos-extras |
| R2-P2.48 | Treino de execução com tempos marcados pelo firmware (feature 9) | M | recursos-extras |
| R2-P2.49 | Entradas assistivas P2 (3,5 mm) em paralelo aos botões | M | recursos-extras |
| R2-P3.1 | Métrica "% on time" do inputlag.science | P | latência-usb |
| R2-P3.2 | Tirar formatação e varredura de pilhas do laço; caminho quente em IRAM | M | latência-usb |
| R2-P3.3 | Documentar que não dá para trocar relatório já armado (sem `dcd_edpt_abort_xfer`) | P | latência-usb |
| R2-P3.4 | Switch 2: botão C e modo Pro Controller | G | consoles |
| R2-P3.5 | Saída DB15 (Neo Geo/Supergun) com SN74LVC07A | G | consoles |
| R2-P3.6 | MiSTer: nota de polling e autosuspend | P | consoles |
| R2-P3.7 | Número do jogador (P1–P4) do XInput no OLED e no LED | P | concorrentes |
| R2-P3.8 | Nome do produto USB personalizável | P | concorrentes |
| R2-P3.9 | Build ou ajuste "sem rádio" para torneio | M | torneio-socd |
| R2-P3.10 | L3/R3 no ATAQUE_DUPLICADO | P | torneio-socd |
| R2-P3.11 | OTA: registrar a decisão e os requisitos de rollback | P | robustez-firmware |
| R2-P3.12 | Volta a HID por uma sessão quando o modo não enumera | M | robustez-firmware |
| R2-P3.13 | Case: fatiar no CI (PrusaSlicer) e testar parâmetros com Hypothesis | M | testes-qa |
| R2-P3.14 | Autoteste da matriz de curtos entre linhas de botão | P | testes-qa |
| R2-P3.15 | Bornes plugáveis de 3,5 mm | P | pcb-hardware |
| R2-P3.16 | Placa por botão com socket hot-swap e aba de 2,8 × 0,5 mm | M | pcb-hardware |
| R2-P3.17 | Placa única com ESP32-S3-MINI-1 sem remapear o firmware | G | pcb-hardware |
| R2-P3.18 | Custo da PCBA: peças Preferred Extended | P | pcb-hardware |
| R2-P3.19 | Blindagem do USB-C com opção de RC | P | pcb-hardware |
| R2-P3.20 | Furos horizontais em gota | P | case |
| R2-P3.21 | Mais lastro | P | case |
| R2-P3.22 | Antena do módulo × metal do case (lastro, ímãs, insertos) | P | case |
| R2-P3.23 | PWA do configurador com file_handlers | M | web |
| R2-P3.24 | Firefox/Safari: aviso que diferencia gravador e configurador | P | web |
| R2-P3.25 | Zips reproduzíveis do case e Gerbers da carrier na release | P | release |
| R2-P3.26 | Verificação de links externos e âncoras (lychee) | P | docs-comunidade |
| R2-P3.27 | Plano de divulgação por etapa | P | docs-comunidade |
| R2-P3.28 | Regulatório: Anatel/FCC para quem vende unidades | P | docs-comunidade |
| R2-P3.29 | Política de uso de VID/PID de terceiros | P | consoles |
| R2-P3.30 | Botão em modo "alternar" para acessibilidade, bloqueado com a trava | M | recursos-extras |
| R2-P3.31 | Analógico emulado com modificador de meia inclinação | P | recursos-extras |
| R2-P3.32 | LEDs reativos: só como futuro, com regras | M | recursos-extras |

Total: 26 P1, 49 P2, 32 P3.

---

## P1

### R2-P1.1 — Corrida na medição leitura→conclusão USB
*Esforço P · confiança alta*

**Problema.** Na TinyUSB, `usbd_process_event` limpa os bits BUSY e CLAIMED do endpoint antes de chamar `xfer_cb`. Por isso `tud_hid_ready()` já volta true antes de `tud_hid_report_complete_cb` rodar. A tarefa `usbd` não tem afinidade de núcleo (`xTaskCreate` em esp32-hal-tinyusb.c:1011). Com a medição contínua ligada, o laço pode ver o endpoint livre nessa janela, gravar `gLatPending=true` e `gLatScanUs=now` e armar o relatório N+1. Depois a callback do relatório N consome a marca e registra poucos µs, e a conclusão real do N+1 se perde. O resultado são amostras falsas no balde mais baixo, que puxam o p50 para baixo. Ninguém nota, porque o número parece bom.
**Proposta.** Casar cada conclusão com o seu envio por número de sequência. O laço incrementa `gArmSeq` a cada `tud_hid_report` aceito e guarda `gLatSeq` quando o envio é medido. A callback incrementa `gDoneSeq` e só registra a amostra se `gDoneSeq == gLatSeq`. Os contadores são zerados numa nova montagem. Um teste nativo em `lib/core` simula a ordem "limpa busy → laço arma → callback velha". Isso é pré-requisito do R2-P2.1 e do R2-P2.2.
**Arquivos.** `firmware/src/usb_saida.cpp` (214-296), `firmware/lib/core/src/latency_stats.*`, `docs/latencia.md`.
**Fontes.** https://raw.githubusercontent.com/hathach/tinyusb/master/src/device/usbd.c · https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/system/freertos_idf.html

### R2-P1.2 — PID pelo pid.codes (VID 1209)
*Esforço P · confiança alta*

**Problema.** O xpad do Linux só liga interfaces XInput (FF/5D/01) de VIDs que estão na lista `XPAD_XBOX360_VENDOR`. 0x303A (Espressif), o VID do PID pedido no P1.12, não está nela. 0x1209 (pid.codes) está. Com um PID da Espressif, o XInput composto (R2-P2.6) funcionaria no Windows, mas ficaria sem driver no Linux, no Steam Deck e no MiSTer.
**Proposta.** Pedir também um PID 1209:xxxx por PR ao repositório pid-codes. O projeto se qualifica: repositório público, MIT e CERN-OHL-P. Usar esse PID na identidade do XInput composto e deixar o PID da Espressif no HID e no teclado. Registrar a escolha em `docs/pedido-pid.md`. A alternativa mais lenta é mandar um patch ao xpad com `XPAD_XBOX360_VENDOR(0x303a)`.
**Arquivos.** `docs/pedido-pid.md`, `firmware/src/usb_saida.cpp`.
**Fontes.** https://github.com/torvalds/linux/blob/master/drivers/input/joystick/xpad.c · https://pid.codes/howto/

### R2-P1.3 — Botão PS no PS3: feature 0x0300 com bytes mágicos
*Esforço P · confiança média (falta testar no console)*

**Problema.** O PS3 pede um GET_REPORT de feature com wValue 0x0300 e espera os 8 bytes `{0x21,0x26,0x01,0x07,0,0,0,0}` para liberar o botão PS em pads HID genéricos. O GP2040-CE v0.7.0 fazia isso. Aqui, `tud_hid_get_report_cb` (usb_saida.cpp:265-271) passa o ID 0 para `gEp.get`, que não casa com nada, e a TinyUSB responde STALL. O A1 (botão 13) não funciona no PS3. Há um risco a mais: o gamepad usa Report ID 1, e o descritor do GP2040 que funcionava no PS3 não tinha ID.
**Proposta.** Em `tud_hid_get_report_cb`, com modo HID, tipo FEATURE e ID 0, devolver os 8 bytes antes de chamar `gEp.get`. O WebHID não usa o ID 0, então o protocolo não muda. Acrescentar um teste e o passo "botão PS" no roteiro do PS3. Se o PS3 rejeitar o relatório com ID, criar uma opção "HID PS3" com o gamepad sem Report ID e as features numa segunda interface.
**Arquivos.** `firmware/src/usb_saida.cpp`, `firmware/lib/core/src/feature.cpp`, `docs/compatibilidade.md`.
**Fontes.** https://github.com/OpenStickCommunity/GP2040-CE/blob/v0.7.0/lib/TinyUSB_Gamepad/src/hid_driver.cpp · https://github.com/OpenStickCommunity/GP2040-CE/blob/main/headers/drivers/hid/HIDDescriptors.h

### R2-P1.4 — Tabela de torneio: CPT 2026 e divisão por jogo
*Esforço P · confiança média (o texto de 2026 não foi conferido nesta rodada: a página deu 403)*

**Problema.** O `docs/torneio.md` marca o CPT como "não verificado" e libera Cima prioritário, Última vence e Primeira vence na EVO e no Combo Breaker para todos os jogos. Segundo o achado, o regulamento CPT 2026 v2.00 (Anexo C, 4.2.3) exige que, com direções opostas, "both inputs must be maintained or both inputs must be rejected". Ou seja, no SF6 só o Neutro, ou o Bypass pelo texto do CPT. O CPT vale para as Premiers (Combo Breaker, CEO, Evo, EVO Japan e outras), e a própria EVO ressalva os "pro tour rulesets". Regulamentos de terceiros de 2025 confirmam "CPT Up+Down = Neutral". O comentário de `socd.h:10-17` também está desatualizado.
**Proposta.** (1) Linha do CPT 2026 v2.00: Neutro ✔; Cima prioritário, Última e Primeira ✘; Bypass ✔ pelo CPT mas ✘ pela regra geral da EVO, então recomendar Neutro. (2) Dividir EVO, CB e EVO Japan em "SF6 (segue o CPT)" e "outros jogos". (3) Corrigir o "Resumo prático" e o `socd.h`. (4) Citar as outras exigências do Anexo C: no máximo 4 entradas de movimento e 11 de ataque, configuração trocada só antes da BATTLE, 5 minutos para arrumar o controle reserva. (5) Antes de publicar, salvar o texto literal e uma cópia no Wayback (R2-P2.17). Recomendar Neutro no SF6 já é o conselho atual, então a correção é prudente mesmo antes da conferência.
**Arquivos.** `docs/torneio.md`, `firmware/lib/core/src/socd.h`, `docs/configurar/index.html`, `firmware/web/index.html`.
**Fontes.** https://sf.esports.capcom.com/cpt/rules/ · https://www.evojapan.gg/en/rules/sf6 · https://evo.gg/rules/ · https://evobrazil.gg/regras.html

### R2-P1.5 — PS4/PS5 e conversores (fusão de dois achados)
*Esforço P · confiança média*

**Problema.** Na Evo 2026, na EVO Japan 2027 e na Evo Brazil 2027, os torneios rodam em PS5 e cada jogador leva o controle. A EVO só permite conversores Brook e proíbe Cronus e Titan. O firmware não tem modo PS4/PS5. O guia de torneio não fala de plataforma nem de conversor, e os documentos dizem só "fora do escopo: exige autenticação". Um conversor com turbo ligado deixa o conjunto irregular. Pela Brook, o conversor não limpa SOCD. O caminho de um dongle interno é caro: precisa de porta host (o S3 tem uma só OTG), no PS5 cada relatório é assinado pelo dongle e o console reautentica a cada ~30 s. Sem autenticação, o PS4 derruba o controle em 8 minutos.
**Proposta.** Uma seção "PS4/PS5 e conversores" em `docs/torneio.md` e `docs/compatibilidade.md`: (1) coluna "Plataforma" na tabela; (2) caminho recomendado: Brook Wingman FGC 2 com o controle em XInput (segurar B2 ao conectar), turbo, macro e remap do conversor desligados, aviso de latência extra; (3) passo "conversor sem turbo" no teste do juiz; (4) por que não haverá dongle interno (MAX3421E, assinatura por relatório, quebra a cada atualização) e recusa explícita de chaves extraídas de DS4; (5) priorizar o teste do Wingman FGC 2 na matriz e não prometer compatibilidade antes dele.
**Arquivos.** `docs/torneio.md`, `docs/compatibilidade.md`, `docs/uso.md`, `README.md`.
**Fontes.** https://evo.gg/events/evo2026/ · https://evo.gg/rules/ · https://evobrazil.gg/regras.html · https://www.evojapan.gg/en/rules · https://www.evojapan.gg/en/rules/ggst · https://www.brookaccessory.com/products/wingmanfgc2/index.html · https://www.brookaccessory.com/faq/Wingman_FGC_2/ · https://github.com/OpenStickCommunity/GP2040-CE/blob/main/headers/drivers/ps5/auth/P5GeneralDongle.h · https://github.com/OpenStickCommunity/GP2040-CE/blob/main/src/drivers/ps5/PS5AuthDetector.cpp · https://gp2040-ce.info/faq/faq-console-compatibility/

### R2-P1.6 — Aviso MODO_4_DIRECOES no validador
*Esforço P · confiança alta no código; média na leitura da regra*

**Problema.** O CPT (Anexo C 4.2.3) proíbe "functions ... to disable input information for attacking or moving actions", e o modo 4 direções descarta diagonais de propósito. `checkConformity` (conformity.cpp) ignora `fourWay`, e `kFourWay` só aparece em menu.cpp. Fora da trava, segurar S1+S2 também zera a saída, e o guia não liga uma coisa à outra.
**Proposta.** Novo aviso `conformity::kFourWay` (`MODO_4_DIRECOES`, no OLED "4 DIRECOES") no bit 3 do byte de flags, sem mudar o formato, com teste e vetor em `protocolo.js`. No guia: 4 direções é proibido no SF6/CPT; no CPT a trava é obrigatória. No teste do juiz, o passo "diagonal sai".
**Arquivos.** `firmware/lib/core/src/conformity.{h,cpp}`, `firmware/lib/core/src/hotkeys.cpp`, `firmware/web/protocolo.js`, `docs/torneio.md`.
**Fontes.** https://sf.esports.capcom.com/cpt/rules/ · https://evo.gg/rules/

### R2-P1.7 — Gravação da configuração adiada e agrupada
*Esforço P · confiança alta*

**Problema.** `saveConfig()` roda no laço de leitura (main.cpp: `applyFromPc` ~l.502, fechamento da camada ~l.846, Wi-Fi ~l.664, menu ~l.408/415). Enquanto a flash é apagada ou gravada, o cache fica desligado, o outro núcleo espera e as interrupções fora da IRAM ficam paradas. Uma NVS cheia pode apagar setores, o que leva de dezenas a centenas de ms. Se um configurador WebHID gravar durante uma partida, a leitura e a USB travam.
**Proposta.** Trocar por `requestSave()`: marca a config como suja e só grava sem nenhum botão físico apertado, ≥1,5 s depois da última mudança e sem confirmação ativa. Com a USB suspensa ou na saída do menu, grava na hora. Gravar o pendente antes de `restartNow` e `factoryReset`. A decisão vira função pura em lib/core, com teste. Medir `saveStallUs` na telemetria. `CONFIG_SPI_FLASH_AUTO_SUSPEND` fica como futuro, porque exige sdkconfig próprio.
**Arquivos.** `firmware/src/main.cpp`, `firmware/lib/core/src/hotkeys.cpp`, `firmware/lib/core/src/telemetry.h`.
**Fontes.** https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/spi_flash/spi_flash_concurrency.html · https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/storage/nvs_flash.html

### R2-P1.8 — Cópia A/B da configuração na partição spiffs
*Esforço M · confiança alta*

**Problema.** Em `initArduino()` (esp32-hal-misc.c:336-339 do core 4.0.0), se `nvs_flash_init()` devolve NO_FREE_PAGES ou NEW_VERSION_FOUND, o núcleo apaga a partição NVS inteira antes do `setup()`. Somem perfis, mapeamento e senha. Uma queda de energia durante um apagamento pode levar a esse estado, e `CONFIG_NVS_FLASH_VERIFY_ERASE` está desligado no sdkconfig pré-compilado. A tabela `default_8MB.csv` tem 1,5 MB de `spiffs` que o firmware não usa e o gravador web não toca.
**Proposta.** Espelhar o blob `cfg` em 2 setores de 4 KB no início da `spiffs`, alternando A/B, com cabeçalho {magic, seq, len, CRC32}, por `esp_partition_erase_range` e `esp_partition_write`, só depois de um `nvs_commit` OK. No boot, se a NVS não tem `cfg` mas há cópia válida, restaurar e avisar no log e no configurador. O padrão de fábrica apaga as duas cópias. A codificação e a escolha A/B ficam em lib/core e entram no fuzz. A senha do Wi-Fi fica fora da cópia. A tabela de partições não muda.
**Arquivos.** `firmware/src/main.cpp`, `firmware/lib/core/src/config.{h,cpp}`.
**Fontes.** https://github.com/espressif/arduino-esp32/blob/master/cores/esp32/esp32-hal-misc.c · https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/storage/nvs_flash.html · https://github.com/espressif/arduino-esp32/blob/master/tools/partitions/default_8MB.csv

### R2-P1.9 — Diagnóstico de campo: core dump, ELF e elf_sha256 (fusão de três achados)
*Esforço P · confiança média (o resumo do core dump precisa ser conferido no aparelho)*

**Problema.** O sdkconfig pré-compilado já liga `CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH` e `CHECK_BOOT`, e a tabela tem `coredump` de 64 KB. Todo pânico já fica gravado, mas o firmware não lê o dump (nenhum `esp_core_dump_*` em src/ ou lib/). A release não publica `firmware.elf`, então nenhum backtrace pode ser decodificado. Nada expõe `esp_app_get_elf_sha256`, e o usuário não consegue saber se o firmware gravado é o da release. Isso vale para controle de segunda mão ou emprestado e para o caso do gravador (R2-P1.20).
**Proposta.** (1) No `setup()`, se `esp_core_dump_image_check()==ESP_OK`, ler `esp_core_dump_get_summary()` (tarefa, PC, até 8 endereços) e expor no relatório de feature 8, no JSON do Wi-Fi e no OLED, com o botão "Copiar relatório de travamento". Depois de copiado, `esp_core_dump_image_erase()`. (2) Na release, anexar e atestar o `.elf` e o `.map`, e gravar `elf_sha256:` no BUILDINFO. (3) Expor os 8 primeiros hex do `app_elf_sha256` no log, no WebHID, no Wi-Fi e na tela Sobre. O configurador compara com a lista das releases e mostra "oficial vX.Y.Z" ou "build local". (4) Em `docs/uso.md`, o comando `xtensa-esp32s3-elf-addr2line -pfiaC -e firmware.elf <endereços>`. (5) Avisar no SECURITY.md que o hash detecta erro e build trocado, mas não ataque.
**Arquivos.** `firmware/src/main.cpp`, `firmware/lib/core/src/feature.{h,cpp}`, `firmware/web/protocolo.js`, `.github/workflows/release.yml`, `SECURITY.md`, `docs/uso.md`.
**Fontes.** https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/core_dump.html · https://sourcevu.sysprogs.com/espressif/esp-idf/files/components/espcoredump/include/esp_core_dump.h · https://sourcevu.sysprogs.com/espressif/esp-idf/symbols/esp_app_get_elf_sha256 · https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/misc_system_api.html#app-version · https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/fatal-errors.html

### R2-P1.10 — Conformidade HID no kernel Linux via uhid
*Esforço M · confiança média (o uhid pode não carregar no runner hospedado)*

**Problema.** O CI confere os bytes dos descritores, mas não o que o kernel faz com eles: BTN_*/ABS_*, hat com faixa -1..1, ordem dos botões, eventos gerados pelos relatórios de `report.cpp` e `consoles.cpp`.
**Proposta.** Job `hid-kernel` no ubuntu-24.04: `linux-modules-extra-$(uname -r)` e `modprobe uhid`, e um pytest com hid-tools ou python-evdev. O teste cria dispositivos virtuais com `kHidReportDesc` e `kSwitchReportDesc` (do snapshot), injeta os vetores dos testes nativos e confere capacidades, um evento por botão e nenhum fantasma. Sem uhid, o passo é pulado, não reprovado. O teclado entra do mesmo jeito. O XInput fica para o HIL.
**Arquivos.** `firmware/tools/conferir_descritores.py`, `firmware/tools/descritores.snapshot.txt`, `firmware/lib/core/src/report.cpp`, `firmware/lib/core/src/consoles.cpp`, `.github/workflows/ci.yml`.
**Fontes.** https://pypi.org/project/hid-tools · https://www.kernel.org/doc/html/latest/hid/uhid.html · https://man.archlinux.org/man/hid-replay.1.en · https://www.github.com/libusb/hidapi/issues/591

### R2-P1.11 — Corpus do fuzz persistente e fuzz em PR
*Esforço P · confiança alta*

**Problema.** O fuzz.yml semanal roda em runner efêmero, sem cache nem upload do corpus, e toda execução recomeça das sementes. Também não há fuzz em PR.
**Proposta.** A: `actions/cache` para `firmware/.pio/fuzz/*/corpus`, `-merge=1` no fim e o corpus como artefato. B, mais completa: ClusterFuzzLite com `code-change` (300–600 s) nos PRs que mexem em lib/core, `batch` semanal e `prune`, com o corpus num storage-repo. O modo code-change só aponta crashes novos.
**Arquivos.** `.github/workflows/fuzz.yml`, `firmware/tools/fuzz.sh`, `firmware/test/fuzz/corpus`.
**Fontes.** https://google.github.io/clusterfuzzlite/running-clusterfuzzlite/github-actions/ · https://google.github.io/clusterfuzzlite/running-clusterfuzzlite · https://llvm.org/docs/LibFuzzer.html#corpus

### R2-P1.12 — Testes de interface com Playwright (fusão)
*Esforço M · confiança média (o WebHID falso é escrito à mão)*

**Problema.** Só o `protocolo.js` tem testes. Nenhuma das três páginas (configurador WebHID, Wi-Fi, gravador) tem teste de interface, e as duas cópias de `app.js` já divergem. Os erros de acessibilidade do R2-P1.18 passaram despercebidos. O "controle simulado" das capturas não está no repositório.
**Proposta.** `@playwright/test` (Chromium) e um job `web-e2e`. (1) Wi-Fi: `page.route` para `/api/*`, conferindo `X-Leverless`, a recusa com a trava, a troca da senha padrão e o restaurar. (2) WebHID: um `navigator.hid` falso, injetado por `addInitScript`, respondendo aos relatórios 2–8 pelos vetores de `firmware/test/vetores/protocolo3.json` (ou pelo lib/core em WebAssembly). Cenários: conectar, salvar com conferência, trava, SIT.magico, backup antigo, desconectar e reconectar. (3) Gravador: o manifest só grava em 0x0/0x8000/0xe000/0x10000. (4) `@axe-core/playwright` nas três páginas e um teste só de teclado. O mesmo simulador serve para refazer as capturas do README.
**Arquivos.** `firmware/web/package.json`, `firmware/web/test/`, `docs/configurar/app.js`, `firmware/web/app.js`, `docs/gravar/manifest.json`, `.github/workflows/ci.yml`.
**Fontes.** https://playwright.dev/docs/mock-browser-apis · https://playwright.dev/docs/mock · https://playwright.dev/docs/accessibility-testing · https://wicg.github.io/webhid · https://github.com/dequelabs/axe-core-npm/tree/develop/packages/playwright

### R2-P1.13 — `conferir_pinos.py`: uma fonte de verdade para os pinos (fusão)
*Esforço P · confiança alta*

**Problema.** `firmware/include/pins.h` e a cópia Arduino têm só o comentário "mantenha em sincronia com docs/pinout.md". Um GPIO trocado passaria por todo o CI, com ERC e DRC zerados.
**Proposta.** Um único `firmware/tools/conferir_pinos.py`, no job "gerados", que: (1) extrai botão→GPIO do pins.h; (2) confere com a tabela do pinout.md (reaproveitando `parse_pinout` de gen_schematic.py) e com as tabelas de wiring.md e do README, ou as gera entre marcadores; (3) no job KiCad, confere pela netlist (`kicad-cli sch export netlist`) que cada rede de botão chega ao pino certo nos dois footprints de DevKit; (4) recusa botões em pinos de strapping ou USB (0, 3, 45, 46, 19, 20) e no kLatencyPin; (5) confere que todo GPIO usado existe no MINI-1 e não é o IO26 (R2-P3.17).
**Arquivos.** `firmware/include/pins.h`, `firmware/arduino/leverless/pins.h`, `docs/pinout.md`, `docs/wiring.md`, `hardware/scripts/gen_schematic.py`, `.github/workflows/ci.yml`.
**Fontes.** https://docs.kicad.org/9.0/en/cli/cli.html · https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/peripherals/gpio.html · https://documentation.espressif.com/esp32-s3-mini-1_mini-1u_datasheet_en.pdf

### R2-P1.14 — Ponteira, não ponta estanhada, no borne de parafuso
*Esforço P · confiança alta*

**Problema.** `docs/wiring.md:120` aceita "ponta estanhada". Sob a pressão do parafuso, a solda sofre fluência a frio, a conexão afrouxa e vira botão intermitente.
**Proposta.** Em wiring.md, montagem.md e bom.md: tirar a ponta estanhada; recomendar ponteira isolada para AWG 22–24 (0,34–0,5 mm²); pôr o alicate de ponteira na lista de ferramentas; reapertar depois das primeiras horas.
**Arquivos.** `docs/wiring.md`, `docs/montagem.md`, `docs/bom.md`.
**Fontes.** https://assets.phoenixcontact.com/file/a819277e-2077-48d0-a5c2-0e7183fef5d9/media/original · https://hackaday.com/2018/04/12/to-ferrule-or-not-to-ferrule/ · https://www.arrow.com/en/research-and-events/articles/what-are-ferrules-and-why-should-you-use-them

### R2-P1.15 — Case fechado por baixo
*Esforço M · confiança alta*

**Problema.** O tampo fecha com 7 parafusos M3×8 por cima, onde as palmas apoiam, e a arte precisa de furos para eles. O Hit Box comercial abre pelo fundo e deixa a face de cima lisa.
**Proposta.** Flag `--parafusos-por-baixo` (ou padrão): ressaltos com inserto na face de baixo do tampo e furos passantes com rebaixo na base, escondidos sob os pés ou as tiras. O gabarito da arte perde os furos. Novas verificações: ressalto × envelope dos botões e × lastro, e comprimento do parafuso dentro de tamanhos M3 comuns.
**Arquivos.** `case/gerar_case.py` (193-197, 1465-1466), `case/README.md`, `docs/case-variantes.md`.
**Fontes.** https://www.hitboxarcade.com/blogs/support/replacing-buttons-and-acrylic

### R2-P1.16 — Antiderrapante de verdade
*Esforço P · confiança média*

**Problema.** O pino do pé de TPU tem 0,7 mm úteis e só fica preso com cola. São 4 sapatas Ø16, pouca área para jogar no colo. O Bumpon SJ5744 (PU) tem atrito cinético de 1,1 pelo fabricante. O 0,70–0,80 citado para o TPU 95A não tem método de teste.
**Proposta.** (1) Pino em cogumelo ou com rebarba, num furo de 3–4 mm feito num ressalto local. (2) Opção de rebaixos rasos para tiras de PU ou silicone, ou um tapete de TPU 85A de 1,2 mm com o contorno do fundo. (3) PU adesivo e TPU 85A na BOM. (4) Área de contato e distância dos pés ao CG no relatorio.json.
**Arquivos.** `case/gerar_case.py` (277, 297-300, 1256-1290), `docs/bom.md`, `case/README.md`.
**Fontes.** https://uk.rs-online.com/web/p/anti-slip-pads/2032396 · https://qidi3d.com/ja/blogs/print-lab/tpu-furniture-feet-stop-sliding · https://www.hitboxarcade.com/products/cross-up

### R2-P1.17 — Peça de teste de fixação
*Esforço P · confiança alta*

**Problema.** `teste_encaixe` só calibra os furos e a chapa dos botões. O inserto (4,0 mm), os furos-guia M2 e M3 (o M3 de 2,5 mm está marcado como ESTIMATIVA), o ímã, a cauda de andorinha e o rebaixo do pé só são conferidos depois de imprimir base e tampo inteiros.
**Proposta.** `teste_fixacao`: ressaltos com furos de 4,0/4,1/4,2 mm; furos-guia M2 de 1,6/1,7/1,8 e M3 de 2,4/2,5/2,6; ímã com 3 folgas; macho e fêmea de cauda de andorinha com 0,15/0,2/0,25 mm; rebaixo do pé. Tudo com a medida gravada em relevo, e o README explica como ajustar as constantes a partir dela.
**Arquivos.** `case/gerar_case.py` (173, 194, 1584-1602), `case/README.md`.
**Fontes.** https://qidi3d.com/blogs/guides/heat-set-inserts-3d-prints · https://www.prusa3d.com/product/heat-set-inserts-m3-standard-100-pcs/

### R2-P1.18 — "Importar backup" inacessível pelo teclado
*Esforço P · confiança alta*

**Problema.** O `<input type=file>` está com `display:none` dentro de um `<label>`, então sai da ordem de foco. Isso falha no WCAG 2.1.1 (A). No configurador WebHID não há outro caminho. Os botões `.botao`, `.secundario` e `.perigo` não mostram foco visível.
**Proposta.** Classe `.visualmente-oculto` (o input continua focável) com `:focus-within` no label, ou um `<button>` que chama `input.click()`. Pôr `:focus-visible` em todos os `.botao`.
**Arquivos.** `docs/configurar/estilo.css:11`, `docs/configurar/index.html:145`, `firmware/web/estilo.css:68`, `docs/gravar/estilo.css:67`.
**Fontes.** https://www.w3.org/WAI/WCAG22/Understanding/keyboard · https://opensource.ebay.com/evo-web/components/file-input/accessibility · https://hidde.blog/how-to-customise-a-file-upload-control/

### R2-P1.19 — Teste de botões: três erros
*Esforço P · confiança alta*

**Problema.** (1) O texto diz que o teste "funciona em qualquer modo", mas no modo Teclado a Gamepad API não vê o controle. (2) `testar()` usa sempre `pads[0]`, e com outro controle ligado mostra o errado. (3) Os nomes vêm do `cfg.layout_hid` em edição, não do `base.layout_hid` que está gravado.
**Proposta.** (1) No modo Teclado, ouvir keydown/keyup (`e.code`) e corrigir o texto. (2) Preferir o pad com "303a" no id, ou o último que mudou, e mostrar um seletor quando houver vários. (3) Usar `base.layout_hid`.
**Arquivos.** `docs/configurar/app.js:450-475`, `docs/configurar/index.html:188`.
**Fontes.** https://developer.mozilla.org/en-US/docs/Web/API/Gamepad_API/Using_the_Gamepad_API · https://developer.mozilla.org/en-US/docs/Web/API/KeyboardEvent/code

### R2-P1.20 — Gravador web: só binários da release atestada
*Esforço M · confiança alta (o hash local foi conferido; o da release, segundo o achado, é 94cffe06…)*

**Problema.** `docs/gravar/firmware/leverless-esp32s3-app.bin` tem SHA-256 499573e4…, diferente do app.bin da release v2.1.0. Foi compilado localmente com código posterior à tag, mas o manifest diz 2.1.0, e a API de atestações não o conhece. A P2.20 anterior ("Pages a partir do .bin da release") não foi feita. O R2-P2.13 (aviso de versão) depende deste item.
**Proposta.** (1) Mudar a fonte do Pages para GitHub Actions. (2) `pages.yml` disparado por `release: published` e workflow_dispatch: `gh release download` da última release estável, `gh attestation verify` em cada .bin (falha se algum não passar), gerar o manifest com `gerar_bin_web.sh --sem-build` e publicar com upload-pages-artifact e deploy-pages. (3) Tirar `docs/gravar/firmware/*.bin` do git. (4) Até lá, um passo no CI que falha se os sha256 não estiverem no SHA256SUMS da versão do manifest.
**Arquivos.** `docs/gravar/firmware/`, `docs/gravar/manifest.json`, `firmware/tools/gerar_bin_web.sh`, `.github/workflows/ci.yml`, novo `.github/workflows/pages.yml`.
**Fontes.** https://docs.github.com/en/pages/getting-started-with-github-pages/using-custom-workflows-with-github-pages · https://github.com/actions/deploy-pages · https://cli.github.com/manual/gh_attestation_verify · https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/releases/download/v2.1.0/SHA256SUMS-firmware.txt

### R2-P1.21 — Fixar framework e esptool
*Esforço P · confiança alta*

**Problema.** O platform.json do espressif32 9.0.0 usa `~4.40000.0` para o framework-arduinoespressif32 e `~2.50400.0` para o tool-esptool. Um patch novo no registro entra sozinho no próximo build da release, que roda sem cache.
**Proposta.** `platform_packages` com as versões exatas de hoje. Um snapshot `firmware/tools/pacotes.snapshot.txt` (saída de `pio pkg list -e esp32s3`) conferido no CI e na release.
**Arquivos.** `firmware/platformio.ini`, `.github/workflows/ci.yml`, `.github/workflows/release.yml`.
**Fontes.** https://raw.githubusercontent.com/platformio/platform-espressif32/develop/platform.json · https://docs.platformio.org/en/latest/projectconf/sections/env/options/platform/platform_packages.html

### R2-P1.22 — Dependências Python com hash
*Esforço P · confiança média*

**Problema.** `requirements-ci.txt` e `case/requirements.txt` fixam só as dependências diretas. As transitivas são resolvidas na hora, inclusive na release. reuse e zizmor são instalados inline, fora do Dependabot.
**Proposta.** Arquivos `.in` e `.txt` gerados com `uv pip compile --generate-hashes` (ou pip-compile), instalados com `pip install --require-hashes`. reuse e zizmor num `ferramentas-ci.in`. Instruções no CONTRIBUTING.
**Arquivos.** `firmware/requirements-ci.txt`, `case/requirements.txt`, `.github/workflows/*.yml`, `.github/dependabot.yml`, `CONTRIBUTING.md`.
**Fontes.** https://pip.pypa.io/en/stable/topics/secure-installs/ · https://pydevtools.com/handbook/how-to/how-to-pin-dependencies-with-hashes-in-uv/ · https://github.com/ossf/scorecard/blob/main/docs/checks.md#pinned-dependencies

### R2-P1.23 — Discussions 404 e metadados vazios
*Esforço P · confiança alta*

**Problema.** `.github/ISSUE_TEMPLATE/config.yml` desliga as issues em branco e manda dúvidas para /discussions, que dá 404. Pela API: `has_discussions:false`, `topics:[]`, `homepage:null` e descrição só em inglês. O P1.20 anterior foi feito no código, mas não nas configurações do GitHub.
**Proposta.** Ligar as Discussions (Perguntas Q&A, Mostre seu controle, Ideias, Anúncios). Homepage do Pages, ~10 tópicos (fightstick, leverless, hitbox, arcade-stick, esp32-s3, tinyusb, xinput, nintendo-switch, open-source-hardware, fgc) e descrição bilíngue. Até lá, apontar o contact_link para outro lugar.
**Arquivos.** `.github/ISSUE_TEMPLATE/config.yml`, `CONTRIBUTING.md`.
**Fontes.** https://api.github.com/repos/AlanMartines/arcade-controller-leverless-using-esp32 · https://docs.github.com/en/communities/using-templates-to-encourage-useful-issues-and-pull-requests/configuring-issue-templates-for-your-repository · https://repos.ecosyste.ms/topics/fightstick

### R2-P1.24 — Site de documentação
*Esforço M · confiança média*

**Problema.** Com `docs/.nojekyll`, o Pages entrega os .md como texto cru, e a landing manda tudo para o github.com/blob. Não há busca, menu nem troca de idioma. O GP2040-CE tem site em Docusaurus. O Material for MkDocs entrou em manutenção. Segundo o anúncio, as correções críticas iam até 5/11/2026 (conferir antes de citar). O Zensical, sucessor, lê o mesmo `mkdocs.yml`.
**Proposta.** Zensical, ou MkDocs + Material fixado, a partir de `docs/*.md`, publicado pelo mesmo workflow de Pages do R2-P1.20. `gravar/`, `configurar/` e `visualizador/` vão como estáticos nos mesmos caminhos. i18n por sufixo `.en.md`, conferindo antes a compatibilidade do plugin com o Zensical.
**Arquivos.** `docs/index.html`, `docs/.nojekyll`, `docs/*.md`.
**Fontes.** https://squidfunk.github.io/mkdocs-material/blog/2025/11/05/zensical/ · https://zensical.org/compatibility/ · https://github.com/OpenStickCommunity/Site · https://pypi.org/project/mkdocs-static-i18n/

### R2-P1.25 — Avisos de licença de terceiros junto dos binários
*Esforço P · confiança média (não é aconselhamento jurídico)*

**Problema.** O REUSE.toml declara o firmware como MIT AND LGPL-2.1-or-later AND Apache-2.0, mas a release e o gravador distribuem só os .bin, sem aviso nem cópia das licenças. A LGPL-2.1 §6 e a Apache-2.0 §4a pedem isso. O `LICENSE` da raiz, só MIT, confunde quem procura a licença do hardware.
**Proposta.** `THIRD_PARTY_NOTICES.txt` (arduino-esp32, ESP-IDF, TinyUSB, FreeRTOS, newlib…) e os textos de `LICENSES/` na release e no gravador. Indicar nas notas a fonte (a tag), que pode ser religada. Uma linha no topo do LICENSE remetendo ao REUSE.toml. Combinar com o SBOM do R2-P2.38.
**Arquivos.** `.github/workflows/release.yml`, `REUSE.toml`, `LICENSE`, `docs/gravar/`.
**Fontes.** https://www.gnu.org/licenses/old-licenses/lgpl-2.1.html · https://www.apache.org/licenses/LICENSE-2.0 · https://reuse.software/spec-3.3/

### R2-P1.26 — FAQ por sintoma
*Esforço P · confiança alta*

**Problema.** As soluções estão espalhadas (udev, teste de fantasma, merged.bin, portas da DevKit, modo seguro). O GP2040-CE tem uma Troubleshooting por grupo de sintoma.
**Proposta.** `docs/problemas.md` com o formato sintoma → causa → passos: não aparece no host, botão fantasma ou morto, L3/R3 no Android, SOCD ou perfil mudou, configurador não conecta, configuração perdida, gravador não acha a porta, Wi-Fi não abre, LED piscando devagar. Ligar a FAQ ao formulário `1-bug.yml` e à landing.
**Arquivos.** `docs/problemas.md` (novo), `docs/uso.md`, `docs/wiring.md`, `.github/ISSUE_TEMPLATE/1-bug.yml`, `docs/index.html`.
**Fontes.** https://gp2040-ce.info/faq/faq-troubleshooting · https://gp2040-ce.info/faq/faq-general/

---

## P2

### R2-P2.1 — USB no núcleo 1: corrigir a doc e fazer o A/B pela única via possível
*P · confiança média · inclui o achado novo da crítica sobre afinidade*

**Problema.** `docs/latencia.md:19` diz que a leitura roda "sem dividir o laço com a pilha USB". No código, o DWC2 (dwc2_esp32.h:101) aloca a interrupção com `ESP_INTR_FLAG_LOWMED`, fora da IRAM, no núcleo de quem chama a inicialização. Esse núcleo é o 1, da loopTask (`CONFIG_ARDUINO_RUNNING_CORE=1`). A `usbd` tem prioridade máxima e não tem afinidade. A flag `ESP_INTR_CPU_AFFINITY_0` existe, mas não chega ao `esp_intr_alloc` pré-compilado.
**Proposta.** Corrigir a doc. Experimento A/B: chamar a inicialização USB de uma tarefa `xTaskCreatePinnedToCore(...,0)` que avisa e se apaga. Conferir com `esp_intr_dump` em que CPU a interrupção ficou. Comparar p99 e máximo do intervalo do laço e a medida leitura→conclusão, e só adotar se melhorar. Fazer só depois do R2-P1.1.
**Arquivos.** `docs/latencia.md`, `firmware/src/usb_saida.cpp`, `firmware/src/main.cpp`.
**Fontes.** https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/system/intr_alloc.html · https://docs.espressif.com/projects/esp-idf/en/v6.1/api-reference/peripherals/spi_flash/spi_flash_concurrency.html

### R2-P2.2 — Fim da medição na ISR com `tud_event_hook_cb`
*M · média*
**Problema.** A medida termina na tarefa `usbd` e inclui o atraso até ela rodar. A TinyUSB do core (master db48be663) declara o gancho fraco `tud_event_hook_cb`, chamado dentro da ISR em `queue_event()`, e o core não o define.
**Proposta.** Definir o gancho e, em `DCD_EVENT_XFER_COMPLETE` com medição pendente, guardar `esp_timer_get_time()`. A diferença para a callback vira a métrica "ISR→usbd". O EP0 também gera eventos: usar fila curta casada em ordem, ou descartar a amostra se houver pedido de controle na mesma janela. Poucas instruções na ISR e nenhum log.
**Arquivos.** `firmware/src/usb_saida.cpp`, `docs/latencia.md`.
**Fontes.** https://raw.githubusercontent.com/hathach/tinyusb/master/src/device/usbd.c · https://github.com/hathach/tinyusb/releases

### R2-P2.3 — Segundo pino marcador em "lido pelo host"
*P · média*
**Problema.** O IO47 marca "relatório armado". O fx2lafw a 24 MHz não decodifica Full-Speed com segurança, então o trecho até o host buscar o relatório continua estimado.
**Proposta.** Inverter um GPIO livre ≥32 (IO40, a confirmar no pins.h; ver também o R2-P2.47) em `GPIO_OUT1_W1TS/W1TC`, dentro do gancho do R2-P2.2. Três canais medem botão → armado → lido, com ~42 ns de resolução, e mostram a taxa real de polling. Desligável com -1.
**Arquivos.** `firmware/src/usb_saida.cpp`, `firmware/include/pins.h`, `docs/latencia.md`.
**Fontes.** https://sigrok.org/wiki/Sigrok-cli · https://www.sigrok.org/wiki/Braintechnology_USB-LPS

### R2-P2.4 — Taxa real de polling
*P · alta*
**Problema.** `docs/latencia.md:41` admite que a taxa de polling não é calculada. Com a medição contínua, cada conclusão já é um polling. O limite de 500 Hz no Mac com Apple Silicon (TinyUSB #1705) nunca foi medido neste controle.
**Proposta.** Contar as conclusões e montar um Log2Histogram do intervalo entre elas. Publicar pollings/s e p99 no relatório 8 e no JSON. Opcional: `tud_sof_cb_enable(true)` só durante a medição, para a razão pollings/quadro. Preencher os valores por sistema em compatibilidade.md.
**Arquivos.** `firmware/src/usb_saida.cpp`, `firmware/lib/core/src/feature.cpp`, `firmware/web/protocolo.js`, `docs/latencia.md`, `docs/compatibilidade.md`.
**Fontes.** https://github.com/hathach/tinyusb/issues/1705 · https://raw.githubusercontent.com/hathach/tinyusb/master/src/device/usbd.c

### R2-P2.5 — Modo "teste de polling" para ferramentas de terceiros
*P · média*
**Problema.** Gamepadla, Polling e evhz medem relatórios que mudam. O evdev e a Gamepad API descartam relatórios repetidos, então ninguém consegue verificar o 1000 Hz com ferramenta de terceiros.
**Proposta.** Desligado por padrão e só no HID: alternar o LSB de um eixo sem uso (rz/ry, 0x80/0x81) a cada relatório durante a medição. Documentar evhz, Polling/gamepadla-plus e o teste do navegador, e publicar no banco do Gamepadla. Deixar claro que isso mede taxa de relatórios, não latência.
**Arquivos.** `firmware/src/usb_saida.cpp`, `docs/latencia.md`, `docs/configurar`.
**Fontes.** https://gamepadla.com/test/ · https://gamepadla.itch.io/polling · https://pypi.org/project/gamepadla-plus/ · https://github.com/geefr/evhz

### R2-P2.6 — Desbloquear o XInput composto
*M · média (MSFT100/XUSB10 ainda precisam ser conferidos no código do GP2040)*
**Problema.** `docs/pesquisa-melhorias.md:71` dá o P2.13 como bloqueado por três motivos. O GP2040-CE fez o composto no PR #1691 (mergeado em 22/11/2026, junto com o Host Lighting): "The composite answers string 0xEE ahead of the string table's bound".
**Proposta.** (1) Ordem das interfaces: no composto, registrar só USB_INTERFACE_CUSTOM, com um loader que grava XInput (itf 0) e depois HID com 0xFF00 (itf 1); o hidd abre qualquer interface de classe 0x03. (2) String 0xEE: `-Wl,--wrap=tud_descriptor_string_cb`, e o pedido de fabricante vai em `tinyusb_vendor_control_request_cb` (esp32-hal-tinyusb.c:498). (3) Identidade: VID/PID ou bcdDevice próprio do composto, porque o Windows guarda a resposta da 0xEE em `UsbFlags\vvvvpppprrrr\osvc`. Usar o PID 1209 do R2-P1.2. O padrão continua 045E:028E com uma interface. Futuro: um modo AUTO que troca de identidade (o achado "modo automático" dos concorrentes foi fundido aqui), com as limitações de cache do Windows e o risco de laço de reconexão.
**Arquivos.** `firmware/src/usb_saida.cpp`, `firmware/include/descritores.h`, `firmware/platformio.ini`, `docs/pesquisa-melhorias.md`.
**Fontes.** https://github.com/OpenStickCommunity/GP2040-CE/pull/1691 · https://github.com/OpenStickCommunity/GP2040-CE/blob/main/src/usbfunctionmanager.cpp · https://github.com/OpenStickCommunity/GP2040-CE/blob/main/headers/drivers/xinput/XInputDescriptors.h · https://learn.microsoft.com/en-us/windows-hardware/drivers/usbcon/microsoft-defined-usb-descriptors · https://www.mixboxarcade.com/blogs/techs/how-to-connect-different-consoles-with-mixbox-universal-controller-in-manuel-mode

### R2-P2.7 — XInput com as 4 interfaces do controle original
*P · baixa*
**Problema.** O firmware monta só a interface de controle (39 bytes). Um 360 real tem 4 interfaces (controle, áudio, plug-in, segurança). Adaptadores agem como console e podem procurar a interface de segurança.
**Proposta.** Oferecer o descritor completo do GP2040 (MIT) como padrão do modo XInput. O driver reivindica as interfaces extras e responde STALL ao XSM3. Testar no joy.cpl e com um adaptador, e guardar o descritor no snapshot.
**Arquivos.** `firmware/src/usb_saida.cpp`, `firmware/tools/conferir_descritores.py`, `docs/compatibilidade.md`.
**Fontes.** https://github.com/OpenStickCommunity/GP2040-CE/blob/main/headers/drivers/xinput/XInputDescriptors.h · https://gp2040-ce.info/faq/faq-console-compatibility/

### R2-P2.8 — Steam e Steam Deck: recomendar XInput ou Switch
*P · alta*
**Problema.** O SDL reconhece 0F0D:0092 como SwitchInputOnlyController (HORI Pokken) e o 045E:028E como Xbox 360. O modo HID (303A) não tem mapeamento. A linha do Steam Deck na matriz está vazia.
**Proposta.** Recomendar XInput, ou Switch para o layout Nintendo (avisando da opção "Use Nintendo button layout"), e conferir no roteiro como o Steam identifica o controle.
**Arquivos.** `docs/compatibilidade.md`, `docs/uso.md`.
**Fontes.** https://github.com/libsdl-org/SDL/blob/main/src/joystick/controller_list.h · https://github.com/libsdl-org/SDL/blob/main/src/joystick/hidapi/SDL_hidapi_switch.c

### R2-P2.9 — Android: XInput primeiro
*P · média*
**Problema.** O AOSP tem `Vendor_045e_Product_028e.kl`, mas não tem um keylayout para 0F0D:0092, que cai no Generic.kl.
**Proposta.** Recomendar XInput primeiro e o HID "Android/Linux" para kernels sem xpad. Incluir `getevent -lp` no roteiro de teste.
**Arquivos.** `docs/compatibilidade.md`, `docs/uso.md`.
**Fontes.** https://android.googlesource.com/platform/frameworks/base/+/refs/heads/main/data/keyboards/ · https://android.googlesource.com/platform/frameworks/base/+/refs/heads/main/data/keyboards/Generic.kl

### R2-P2.10 — Modos para minis retrô (fusão), OG Xbox numa segunda etapa
*M · média*
**Problema.** Astro City Mini (0CA3:0027), Egret II Mini (0AE4:0702), NEOGEO mini (20BC:5500), MD mini (0CA3:0024), PCE mini (0F0D:0138) e PS Classic (054C:0CDA) só aceitam o próprio ID e relatório. O GP2040-CE e o Mixbox têm esses modos. Para a versão arcade stick, o Astro e o Egret são o uso natural.
**Proposta.** Novos valores no fim do enum `InputMode`. `build*Report` puros em consoles.cpp com teste contra os bytes do GP2040, descritores no snapshot e escolha pelo configurador ou numa tabela "combo → modo". Começar pelo Astro e pelo Egret. OG Xbox (XID) depois. Tudo "não testado" na matriz. Ver o R2-P3.29 sobre IDs de terceiros.
**Arquivos.** `firmware/include/descritores.h`, `firmware/lib/core/src/consoles.{h,cpp}`, `firmware/lib/core/src/config.h`, `firmware/src/usb_saida.cpp`, `docs/compatibilidade.md`.
**Fontes.** https://github.com/OpenStickCommunity/GP2040-CE/tree/main/src/drivers · https://github.com/OpenStickCommunity/GP2040-CE/blob/main/headers/drivers/astro/AstroDescriptors.h · https://github.com/OpenStickCommunity/GP2040-CE/blob/main/headers/drivers/egret/EgretDescriptors.h · https://github.com/OpenStickCommunity/GP2040-CE/blob/main/headers/drivers/neogeo/NeoGeoDescriptors.h · https://github.com/OpenStickCommunity/GP2040-CE/blob/main/headers/drivers/mdmini/MDMiniDescriptors.h · https://github.com/OpenStickCommunity/GP2040-CE/blob/main/headers/drivers/pcengine/PCEngineDescriptors.h · https://github.com/OpenStickCommunity/GP2040-CE/blob/main/headers/drivers/psclassic/PSClassicDescriptors.h · https://gp2040-ce.info/usage/

### R2-P2.11 — Chave física de trava no IO21
*M · alta*
**Problema.** No Razer Kitsune e no Victrix Pro FS, a trava é física e visível para o juiz. Aqui ela só existe em software e não é verificável de fora.
**Proposta.** `lockSwitchPin=21`, livre e abaixo de 32. Com a chave em LOCK, `lockMenu` fica forçado e o atalho não destrava. Debounce próprio de ~20 ms. Case com furo para SS12D00 e rótulo LOCK. Footprint de 2 pinos na carrier, com resistor série e ESD. O configurador mostra "trava pela chave". Evitar o IO3 (strapping).
**Arquivos.** `firmware/lib/core/src/config.h`, `firmware/lib/core/src/hotkeys.cpp`, `firmware/src/main.cpp`, `case/gerar_case.py`, `hardware/scripts`.
**Fontes.** https://mysupport.razer.com/app/answers/detail/a_id/14082 · https://www.razer.com/newsroom/product-news/razer-kitsune-firmware-2-0-update · https://pcgamer.com/victrix-pro-fs-arcade-fightstick-review

### R2-P2.12 — Formato v4: nome e jogo-alvo por perfil, presets validados (fusão de quatro achados)
*M · alta*
**Problema.** Os perfis não têm nome (o GP2040 0.7.10 já tem nomes e permite desativar perfis; o 0.7.12 tem 6 perfis). As regras de 2026 se excluem entre si: o Tekken 8/EWC exige Cima prioritário; o SF6/CPT proíbe Cima, Última e Primeira; o 2XKO proíbe Última e "Baixo" em Cima+Baixo; o SNK proíbe Cima no Fatal Fury; a EVO proíbe Bypass. O validador não sabe qual é o jogo. A condição do P1.3 anterior (existir validador e trava) já foi cumprida.
**Proposta.** Subir `kFormatVersion` uma vez só, mantendo a leitura v3: `name[12]` ASCII, `enabled` e `targetGame` (1 byte) por perfil. Uma tabela constexpr `ruleset.h`, datada e com fontes, dos modos permitidos por jogo-alvo (SOCD, 4 direções, Bypass). Novo aviso `SOCD_FORA_DA_REGRA`, só aviso. O nome aparece no OLED, no configurador, no Wi-Fi e no backup. O atalho de troca pula perfis desativados. 6 perfis é opcional. Presets só em JS (`regras.json` gerado ou conferido contra `docs/torneio.md`) aplicam SOCD, nome e trava num perfil. Um `node --test` garante que nenhum preset usa modo proibido. Validar o nome em `web_api.cpp`.
**Arquivos.** `firmware/lib/core/src/config.{h,cpp}`, `firmware/lib/core/src/conformity.cpp`, `firmware/lib/core/src/feature.{h,cpp}`, `firmware/lib/core/src/hotkeys.cpp`, `firmware/lib/core/src/web_api.cpp`, `firmware/src/oled.cpp`, `firmware/web/protocolo.js`, `docs/configurar/app.js`, `docs/torneio.md`.
**Fontes.** https://github.com/OpenStickCommunity/GP2040-CE/releases · https://sf.esports.capcom.com/cpt/rules/ · https://cdn.esportsworldcup.com/resources/uploads/TEKKEN_8_at_2026_Esports_World_Cup_Rulebook_96eb65d7f9.pdf · https://2xko.riotgames.com/en-us/news/announcements/2xko-competitive-permitted-peripherals/ · https://www.snk-corp.co.jp/swc2026/rulebook_ver1_eng.pdf · https://evo.gg/rules/

### R2-P2.13 — Aviso de firmware desatualizado (fusão)
*P · alta · depende do R2-P1.20*
**Problema.** O configurador mostra só "firmware X". O `docs/gravar/manifest.json` está na mesma origem, e a CSP `connect-src 'self'` já permite buscá-lo. O GP2040 mostra a versão atual e a mais recente.
**Proposta.** `fetch('../gravar/manifest.json',{cache:'no-cache'})` e uma comparação semver em `protocolo.js` com testes. Faixa "há X.Y.Z", com link para o CHANGELOG e para o botão de atualizar. Se o controle estiver na frente, avisar que a página pode estar velha. Sem rede, falhar em silêncio. Enquanto o Pages servir o build local, o resultado sai falso.
**Arquivos.** `docs/configurar/app.js:240`, `docs/configurar/index.html`, `docs/gravar/manifest.json`, `firmware/web/protocolo.js`.
**Fontes.** https://gp2040-ce.info/web-configurator/menu-pages/home/ · https://developer.mozilla.org/en-US/docs/Web/HTTP/Reference/Headers/Content-Security-Policy/connect-src

### R2-P2.14 — Brasil: Evo Brazil 2027 e CPT World Warrior Brasil
*P · alta (a parte do 2XKO tem confiança baixa)*
**Problema.** O `docs/torneio.md` diz "nenhum regulamento encontrado" para o Brasil. A Evo Brazil 2027 (26 a 28/03/2027, São Paulo) publicou regras em PT-BR: SOCD como na EVO, PS5 com o controle do jogador, só Brook, 60 s entre games, pausa = perda do round. O CPT World Warrior tem região BRAZIL. A EVO Japan dá prioridade ao TWT no Tekken 8.
**Proposta.** Trocar a linha brasileira por "Evo Brazil 2027" e "CPT World Warrior Brasil (SF6): regras do CPT". Pôr no guia o limite de 60 s. Anotar o TWT na EVO Japan. O relato de fim do desenvolvimento ativo do 2XKO precisa ser conferido antes de entrar.
**Arquivos.** `docs/torneio.md`.
**Fontes.** https://evobrazil.gg/regras.html · https://evobrazil.gg/ · https://www.gaming.net/evo-brazil-2027-opens-ticket-sales-with-eight-fighting-games-on-slate/ · https://www.evojapan.gg/en/rules/tk8

### R2-P2.15 — Estado visível sem display (fusão)
*P · média*
**Problema.** Numa estação PS5 não há WebHID, e com a trava o Wi-Fi não liga. Sem OLED, o juiz não vê o SOCD: o LED só mostra o Bypass. Trocar perfil ou SOCD pela camada não dá retorno. Quem tem baixa visão não confere o modo.
**Proposta.** N piscadas na cor do modo ao ligar, ao ativar a trava e ao fechar a camada depois de uma mudança (N = SOCD 1–4 ou perfil 1–4; o Bypass continua magenta), sem bloquear o laço. Um gesto de consulta que funciona com a trava (ex.: S1+A1 por 2 s) e não conflita com o destravar. Buzzer piezo opcional no GPIO39 (`kBuzzer=-1`) por LEDC, silencioso com a trava. Lógica das sequências em lib/core, com teste. Tabela em uso.md e no teste do juiz.
**Arquivos.** `firmware/src/leds.{h,cpp}`, `firmware/src/main.cpp`, `firmware/include/pins.h`, `docs/torneio.md`, `docs/uso.md`.
**Fontes.** https://evobrazil.gg/regras.html · https://2xko.riotgames.com/en-us/news/announcements/2xko-competitive-permitted-peripherals/ · https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/ledc.html · https://dotesports.com/streaming/news/a-blind-player-reached-the-top-rank-in-street-fighter-6-just-by-using-sound

### R2-P2.16 — Combos de modo USB com a trava
*P · média*
**Problema.** `applyBootCombo` (config.cpp:89-96) troca e grava o modo com B1, B2, B3 ou R2 mesmo com a trava ligada. Um dedo apoiado ao conectar no evento tira o controle do ar.
**Proposta.** Com a trava, exigir ~1,5 s segurando depois do boot, com o LED piscando a cor do modo novo, ou aplicar o modo só naquela sessão, sem gravar. Teste nativo. No guia: "não apoie o dedo ao conectar".
**Arquivos.** `firmware/lib/core/src/config.cpp`, `firmware/src/main.cpp`, `docs/torneio.md`.
**Fontes.** https://evobrazil.gg/regras.html · https://sf.esports.capcom.com/cpt/rules/

### R2-P2.17 — Fontes de regulamento com trecho literal e Wayback (novo)
*P · alta*
**Problema.** As páginas de regras bloqueiam robôs (o CPT deu 403 de novo) e mudam todo ano. Sem o trecho literal e sem uma cópia arquivada, cada ✔/✘ não pode ser conferido.
**Proposta.** Por linha: data de acesso, 1–2 frases literais e um link do Wayback salvo na hora. O lychee (R2-P3.26) exclui os domínios com 403 e confere o arquivado. Um script lista as linhas com mais de 6 meses.
**Arquivos.** `docs/torneio.md`, `.github/workflows/ci.yml`.
**Fontes.** https://web.archive.org/save · https://lychee.cli.rs/

### R2-P2.18 — Análise estática e -Werror no código do projeto
*P · alta*
**Problema.** Não há cppcheck, clang-tidy nem `pio check`. O código que só compila para o chip (main, usb_saida, web_mode, oled) não passa por nenhuma verificação, e o -Werror só vale no native_asan. Alguns retornos de `esp_err_t` são ignorados (`nvs_erase_key`, `esp_wifi_set_storage`).
**Proposta.** `[env:check]` com cppcheck e clangtidy (`bugprone-*, cert-*, clang-analyzer-*, performance-*`) e `pio check --fail-on-defect=medium` no CI. `build_src_flags` com -Wall -Wextra -Wshadow -Wformat=2 -Werror só para o código do projeto. O addon MISRA só como relatório. Um subconjunto de regras documentado (sem alocação depois do setup, `esp_err_t` sempre conferido).
**Arquivos.** `firmware/platformio.ini`, `.github/workflows/ci.yml`, `SECURITY.md`.
**Fontes.** https://docs.platformio.org/en/latest/advanced/static-code-analysis/index.html · https://docs.platformio.org/en/latest/projectconf/sections/env/options/check/index.html · https://docs.platformio.org/en/latest/advanced/static-code-analysis/tools/cppcheck.html

### R2-P2.19 — Potência de TX do Wi-Fi reduzida
*P · média*
**Problema.** O AP sobe com 20 dBm. Os picos de corrente em porta fraca ou cabo longo podem causar brownout, que conta para o modo seguro.
**Proposta.** `esp_wifi_set_max_tx_power(34)` (8,5 dBm) depois de `esp_wifi_start()`, conferindo o retorno. Registrar à parte o brownout no modo Wi-Fi. Pôr no roteiro o teste com hub sem fonte e com a extensão de painel.
**Arquivos.** `firmware/src/web_mode.cpp`, `docs/compatibilidade.md`.
**Fontes.** https://docs.espressif.com/projects/esp-techpedia/en/latest/esp-friends/advanced-development/performance/modify-tx-power.html · https://sourcevu.sysprogs.com/espressif/esp-idf/symbols/esp_wifi_set_max_tx_power · https://github.com/espressif/esp32-arduino-lib-builder/pull/185

### R2-P2.20 — ESD/EMI: reaplicar GPIOs, detectar entrada presa e exigir soltura (absorve o "botão preso" do autoteste)
*M · média*
**Problema.** Os GPIOs são configurados uma vez só (main.cpp:126). Uma ESD pode alterar registradores sem resetar o chip. Um fio em curto com o GND aparece como botão apertado: no boot dispara combos e grava a NVS a cada ligação; no jogo vira direção presa sem diagnóstico.
**Proposta.** (1) A cada ~1 s, em momento ocioso, reaplicar pull-up e entrada por REG_WRITE e contar divergências na telemetria. (2) Detector de entrada presa (ativa desde o boot sem ser combo, ou sem mudança por mais de 10 min), com aviso de GPIO e nome no OLED e no configurador. (3) Combos que gravam ou apagam só valem se os botões forem soltos em até 5 s. Lógica em lib/core com teste.
**Arquivos.** `firmware/src/main.cpp`, `firmware/include/pins.h`, `firmware/lib/core/src/telemetry.h`, `firmware/lib/core/src/hotkeys.cpp`, `firmware/lib/core/src/config.cpp`.
**Fontes.** https://www.st.com/resource/en/application_note/an1015-software-techniques-for-improving-microcontrollers-emc-performance-stmicroelectronics.pdf · https://www.st.com/resource/en/application_note/an1709-emc-design-guide-for-stm8-stm32-and-legacy-mcus-stmicroelectronics.pdf

### R2-P2.21 — bMaxPower de 500 mA (novo)
*P · média*
**Problema.** `usb_saida.cpp:312` declara `usb_power_ma = 500`. Um hub alimentado pelo barramento dá 100 mA por porta e não configura o dispositivo. iPad e Android OTG podem recusar com "acessório usa muita energia". O consumo real em jogo, sem Wi-Fi, deve ser bem menor.
**Proposta.** Medir a corrente em jogo e no Wi-Fi e declarar um valor realista com margem, ou um valor por modo. Pôr os testes "hub sem fonte" e "iPad/Android OTG" no roteiro.
**Arquivos.** `firmware/src/usb_saida.cpp`, `docs/compatibilidade.md`.
**Fontes.** https://www.usb.org/document-library/usb-20-specification · https://support.apple.com/en-us/102341

### R2-P2.22 — Bancada HIL self-hosted
*G · média*
**Problema.** Nada é testado em hardware. Enumeração nos 4 modos, remount, combos de boot e modo seguro não têm teste automático.
**Proposta.** Seguir o modelo do HIL da TinyUSB: um Pi 4 ou 5 com hub uhubctl (as portas do Pi 4 desligam todas juntas), esptool, um RP2040 ou outro S3 apertando os bornes por dreno aberto ou optoacoplador, e pytest. Testes: VID/PID e driver por modo, cada botão e SOCD por evdev, remount com botão segurado, modo seguro forçado, latência com n ≥ 1000 e reprovação se o p99 piorar. Runner só em push na main, workflow_dispatch ou label aprovada, nunca em PR de fork.
**Arquivos.** `.github/workflows`, `docs/latencia.md`, `docs/compatibilidade.md`.
**Fontes.** https://pigweed.googlesource.com/third_party/github/hathach/tinyusb/+/565263ef1c8744232561ce297dabbdff3e3d284c/docs/reference/hardware-in-the-loop.md · https://github.com/mvp/uhubctl/ · https://www.github.com/raspberrypi/linux/issues/3079 · https://ferrous-systems.com/blog/gha-hil-tests/ · https://docs.github.com/en/actions/hosting-your-own-runners/managing-self-hosted-runners/about-self-hosted-runners

### R2-P2.23 — Teste diferencial do SOCD contra o GP2040-CE
*P · alta*
**Problema.** Os testes de propriedade garantem invariantes, mas não que o comportamento bata com a referência de fato (Last Win e First Win em sequências de aperto e soltura).
**Proposta.** Em `firmware/test/test_diferencial`, uma cópia fixada por commit de `runSOCDCleaner` do GP2040 (MIT, com o cabeçalho, registrada no REUSE.toml), comparada modo a modo em todas as sequências de até 6 eventos. Cada diferença é documentada em torneio.md.
**Arquivos.** `firmware/lib/core/src/socd.cpp`, `firmware/test/`, `REUSE.toml`, `docs/torneio.md`.
**Fontes.** https://github.com/OpenStickCommunity/GP2040-CE/blob/main/src/gamepad/GamepadState.cpp · https://github.com/OpenStickCommunity/GP2040-CE/blob/main/LICENSE

### R2-P2.24 — Simulação do firmware real (Wokwi CI ou QEMU)
*M · média*
**Problema.** main.cpp, o menu no SSD1306, os combos de boot, o LED e o modo seguro só compilam no CI.
**Proposta.** A: Wokwi CI com diagram.json e cenários YAML (apertar botões, esperar log, screenshot do OLED contra PNG de referência). Exige token, e os termos para projetos abertos não foram confirmados. B: QEMU da Espressif (`-machine esp32s3`), livre, para boot, NVS e modo seguro (3 abort()). Nenhum dos dois simula USB.
**Arquivos.** `firmware/src/main.cpp`, `firmware/lib/core/src/menu.cpp`, `firmware/lib/core/src/safe_mode.cpp`, `.github/workflows/ci.yml`.
**Fontes.** https://docs.wokwi.com/wokwi-ci/github-actions · https://docs.wokwi.com/wokwi-ci/automation-scenarios · https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/tools/qemu.html

### R2-P2.25 — PCB: DRC da fábrica, regeneração conferida, BOM/CPL × placa, diff visual
*M · média*
**Problema.** O DRC usa regras genéricas. Ninguém confere se os arquivos versionados são os que os scripts geram, nem se fab/ bate com a placa. O revisor de um PR não vê a placa.
**Proposta.** (1) `.kicad_dru` da JLCPCB (kicad-druid). (2) Job que roda build.sh e export_fab.sh no kicad 9.0.8 e compara netlist e posições, não o .kicad_pcb, cujos KIIDs são instáveis. (3) Cruzar referências da CPL e da BOM com os footprints. (4) KiRI ou `pcb export svg` antes e depois como artefato.
**Arquivos.** `hardware/leverless_carrier.kicad_pro`, `hardware/scripts/build.sh`, `hardware/scripts/export_fab.sh`, `hardware/fab/*.csv`, `.github/workflows/ci.yml`.
**Fontes.** https://github.com/Cimos/kicad-druid · https://jlcpcb.com/capabilities/pcb-capabilities · https://github.com/leoheck/kiri · https://docs.kicad.org/9.0/en/cli/cli.html

### R2-P2.26 — VBUS com TVS e bulk amortecido
*P · média*
**Problema.** O VBUS do J5 tem só 100 nF, o pino do USBLC6 e o SS14. No hot-plug, o LC do cabo pode passar do dobro da tensão nominal (a TI documenta 7–8 V), e esse pico chega ao LDO da DevKit.
**Proposta.** TVS SMAJ5.0A ou SMF5.0A junto ao J5, 4,7 µF em série com 1–3,3 Ω (total < 10 µF) e PTC de 500 mA opcional. Validar com osciloscópio usando cabos de 1 m e 3 m.
**Arquivos.** `hardware/scripts/gen_schematic.py` (170-194), `hardware/scripts/gen_board.py`, `hardware/README.md`.
**Fontes.** https://ti.com/lit/SLLY019 · https://ti.com/lit/pdf/sluaal8 · https://e2e.ti.com/support/interface-group/interface/f/interface-forum/1633108/tpd4e001-vbus-line-overshoot-caused-by-adding-a-capacitor-to-tpd4e001

### R2-P2.27 — SRV05-4: resistor no pino 5
*P · média*
**Problema.** O pino 5 dos 5 SRV05-4 vai direto ao +3V3. Uma ESD positiva joga corrente no trilho do ESP32-S3 e do OLED, preso só pela zener interna (Vc de 12,5 V a 1 A). O datasheet mostra a alternativa com 100 kΩ em série.
**Proposta.** 100 kΩ 0603 entre o pino 5 e o +3V3. Explicar a troca: a referência sobe para ~6 V, e os 330 Ω limitam a ~7 mA a corrente nos diodos do GPIO. Manter footprint para 0 Ω.
**Arquivos.** `hardware/scripts/gen_schematic.py` (154-163), `hardware/README.md`.
**Fontes.** https://mm.digikey.com/Volume0/opasdata/d220001/medias/docus/7158/5272_SRV05-4.pdf · https://elcodis.com/parts/6387450/SRV05-4_08_p5.html

### R2-P2.28 — Header Brook de 20 vias e JST de 4 vias
*M · média*
**Problema.** O chicote de 20 vias padrão Brook, com QD de 2,8 mm, é o mais vendido para stick. As placas oficiais do GP2040 trazem esse header e um JST de 4 vias (A2/L3/R3) em paralelo com os bornes. A carrier v2 não aceita esses chicotes.
**Proposta.** Header 2×10 de 2,54 mm e JST PH de 4 vias nas redes `BTN_*_EXT`, com a pinagem das placas oficiais. Pinos 19 e 20 (VCC no padrão Brook) sem ligação. Se não couber, placa-filha. Documentar os chicotes que encaixam.
**Arquivos.** `hardware/scripts/gen_schematic.py`, `hardware/scripts/gen_board.py`, `docs/wiring.md`, `hardware/README.md`.
**Fontes.** https://www.github.com/OpenStickCommunity/Hardware/blob/main/Boards/GP2040-CE%20Official%20Boards/RP2040%20Basic%20Breakout%20Board/RP2040%20Basic%20Breakout%20Board/README.md · https://www.github.com/OpenStickCommunity/Hardware/blob/main/Boards/GP2040-CE%20Official%20Boards/RP2040%20Advanced%20Breakout%20Board/RP2040%20Advanced%20Breakout%20Board%20-%20Passthrough/README.md · https://focusattack.com/20-pin-joystick-button-harness/

### R2-P2.29 — CPL com correção por footprint
*P · média*
**Problema.** A CPL sai do kicad-cli sem correção. SOT-23-6 sai girado com frequência. Seis SOT-23-6, o J5 e o D1 girados errado estragam a placa.
**Proposta.** Uma tabela de rotação e deslocamento por footprint, no modelo do Fabrication-Toolkit. O CI exige uma entrada (mesmo zero) para cada footprint. Registrar as capturas da pré-visualização da JLCPCB. Pino 1 do SRV05-4 pelo datasheet da UMW (C2687126).
**Arquivos.** `hardware/scripts/export_fab.sh`, `hardware/scripts/gen_schematic.py`, `hardware/fab/cpl-jlcpcb.csv`, `hardware/README.md`.
**Fontes.** https://github.com/bennymeg/Fabrication-Toolkit · https://www.github.com/Bouni/kicad-jlcpcb-tools · https://www.github.com/matthewlai/JLCKicadTools

### R2-P2.30 — Bisel maior na frente
*P · média*
**Problema.** São 2 mm de chanfro em todo o contorno, e os pulsos apoiam numa aresta quase viva a ~52 mm de altura.
**Proposta.** `CHANFRO_FRENTE` de 6–10 mm a 45°, só na frente e no início das laterais. Verificar a distância ao UP, acompanhar no gabarito da arte e oferecer raio maior nas quinas da frente.
**Arquivos.** `case/gerar_case.py` (232-233, 1525).
**Fontes.** https://www.denix.osd.mil/ergo-wg/denix-files/sites/58/2016/04/FS18-2.pdf · https://ph.health.mil/PHC%20Resource%20Library/ergo-computer-keyboard.pdf

### R2-P2.31 — Layouts Mixbox e polegar duplo; tampões
*P · média*
**Problema.** Só existem hitbox, espelhado e compacto. O Mixbox (WASD) e os botões de polegar são tendência nos leverless comerciais de 2025–2026.
**Proposta.** `layouts/mixbox.json`, `layouts/polegar_duplo.json` (remap no configurador) e uma peça "tampão" de 24/30 mm. Todos validados pelas verificações de folga.
**Arquivos.** `case/layouts/`, `case/gerar_case.py`, `docs/case-variantes.md`.
**Fontes.** https://thearcadestick.com/mixbox/ · https://thearcadestick.com/top-mixboxes/

### R2-P2.32 — Apoio de palma separado
*M · média*
**Problema.** O apoio está registrado como "não feito" em `docs/case-variantes.md:89-91`.
**Proposta.** `apoio_palma` em metades com menos de 256 mm, face de cima no plano do tampo com 2–3° de queda, preso por cauda de andorinha ou ímãs 10×3, com pés próprios. Não muda nenhuma verificação do case.
**Arquivos.** `case/gerar_case.py`, `docs/case-variantes.md`.
**Fontes.** https://ph.health.mil/PHC%20Resource%20Library/ergo-computer-keyboard.pdf · https://thearcadestick.com/top-ergonomic-controllers/

### R2-P2.33 — Guia de material e temperatura do inserto
*P · média*
**Problema.** Painéis de carro ao sol chegam a ~69 °C em média, no limite do PETG, e os ressaltos com inserto sofrem fluência. O README fala em inserto a "10–20 °C acima"; a Prusa indica +10 °C.
**Proposta.** Tabela com PETG (padrão), ASA/ABS (carro e sol, só impressora fechada) e PLA (não recomendado). Aviso para não deixar no carro. Inserto a +10 °C e ressalto com 4–5 perímetros.
**Arquivos.** `case/README.md`, `docs/pesquisa-case.md`.
**Fontes.** https://www.livescience.com/62651-how-hot-cars-get.html · https://www.goodprints3d.com/blogs/3d/petg-vs-asa-for-3d-printed-enclosures-which-filament-makes-more-sense · https://www.prusa3d.com/product/heat-set-inserts-m3-standard-100-pcs/

### R2-P2.34 — Teste ao vivo pelo WebHID (`inputreport`)
*M · média (falta confirmar que o Chrome entrega esses relatórios)*
**Problema.** A Gamepad API perde toques mais curtos que ~16 ms. O HIDDevice aberto pelo configurador já recebe os relatórios do gamepad (ID 1) por evento. O SVG ao vivo só existe na página do Wi-Fi.
**Proposta.** Ouvir `inputreport` com ID 1 e contar transições por botão, o que mostra repique e fantasmas. Levar o SVG para firmware/web e copiá-lo para docs/configurar. Opcional: 3 bytes de estado cru no relatório 8 (protocolo 4), para "aperte para achar a linha do remapeamento". A Gamepad API fica como reserva.
**Arquivos.** `docs/configurar/app.js`, `firmware/web/app.js`, `firmware/web/index.html`, `firmware/src/usb_saida.cpp`, `firmware/lib/core/src/feature.h`.
**Fontes.** https://developer.chrome.com/docs/capabilities/hid · https://microsoftedge.github.io/MSEdgeExplainers/GamepadEventDrivenInputAPI/explainer.html · https://github.com/WICG/webhid/issues/12

### R2-P2.35 — Trusted Types na CSP
*P · média (datas do Firefox 148 a conferir)*
**Problema.** `require-trusted-types-for 'script'` virou Baseline com o Firefox 148. O configurador não usa innerHTML. A página do Wi-Fi usa uma vez (app.js:397).
**Proposta.** No configurador, `require-trusted-types-for 'script'; trusted-types 'none'`. No Wi-Fi, montar com nós do DOM e pôr a diretiva no cabeçalho (web_mode.cpp:148). No gravador, testar a lit antes.
**Arquivos.** `docs/configurar/index.html`, `firmware/src/web_mode.cpp`, `firmware/web/app.js`, `docs/gravar/app.js`.
**Fontes.** https://developer.mozilla.org/en-US/docs/Web/HTTP/Reference/Headers/Content-Security-Policy/require-trusted-types-for · https://developer.mozilla.org/Firefox/Releases/148 · https://hacks.mozilla.org/2026/02/goodbye-innerhtml-hello-sethtml-stronger-xss-protection-in-firefox-148/

### R2-P2.36 — Erros por campo e regiões ao vivo
*P · alta*
**Problema.** O erro ao salvar é genérico e não marca o campo (WCAG 3.3.1). O "Prazo: N s" é reescrito a cada 200 ms num role=status. As linhas `.ruim` só se distinguem pela cor. Os erros vão para role=status em vez de alert.
**Proposta.** `aria-invalid` com `aria-describedby` (ARIA21) e foco no primeiro campo inválido. Anunciar a contagem só em 10/5/3/2/1. Texto escondido "conflito com X" nas linhas `.ruim`. Um elemento role=alert separado para erros.
**Arquivos.** `docs/configurar/app.js`, `docs/configurar/estilo.css`, `firmware/web/app.js`.
**Fontes.** https://www.w3.org/WAI/WCAG22/Techniques/aria/ARIA21 · https://www.w3.org/WAI/WCAG22/Understanding/error-identification · https://www.w3.org/WAI/WCAG22/Understanding/use-of-color

### R2-P2.37 — i18n do configurador WebHID (fusão)
*M · alta*
**Problema.** O P2.19 previa i18n no gravador e no configurador. O gravador e o Wi-Fi têm pt/en, mas o configurador WebHID e a landing continuam só em pt.
**Proposta.** `data-t` e um dicionário. Textos comuns num `firmware/web/textos.js`, copiado por gerar_pagina.py. `<html lang>` atualizado e `?lang=`. Teste de chaves faltando. es-419 como extensão opcional (README.es.md resumido). Hosted Weblate (Libre) opcional.
**Arquivos.** `docs/configurar/{index.html,app.js}`, `docs/index.html`, `firmware/web/app.js`, `firmware/tools/gerar_pagina.py`.
**Fontes.** https://www.w3.org/International/questions/qa-html-language-declarations · https://github.com/OpenStickCommunity/GP2040-CE/tree/main/www/src/Locales · https://weblate.org/hosting/

### R2-P2.38 — SBOM CycloneDX atestado
*M · alta*
**Problema.** A release não tem SBOM, e o esp-idf-sbom precisa do project_description.json, que este build não gera. O `versions.txt` das libs traz `esp-idf v6.1.1 051e4c4eb20`, `tinyusb master db48be663` e uns 48 componentes.
**Proposta.** `firmware/tools/gerar_sbom.py`, só com a biblioteca padrão, a partir de `pio pkg list` e do versions.txt, com purl/CPE, incluindo esp-web-tools 10.5.2 e three.js. `actions/attest@v4` com sbom-path. osv-scanner semanal.
**Arquivos.** `.github/workflows/release.yml`, `firmware/tools/`.
**Fontes.** https://github.com/espressif/esp-idf-sbom · https://github.com/actions/attest · https://cyclonedx.org/specification/overview/ · https://google.github.io/osv-scanner/

### R2-P2.39 — Release imutável, rascunho e bundle
*P · alta*
**Problema.** A v2.1.0 está com `immutable:false`. A atestação não vira asset, então o check Signed-Releases do Scorecard não a encontra.
**Proposta.** Ligar a imutabilidade. Criar a release com `--draft`, conferir e publicar. Usar `actions/attest@v4` com subject-checksums e anexar o `.sigstore.json`. Documentar `gh release verify` no SECURITY.md.
**Arquivos.** `.github/workflows/release.yml`, `SECURITY.md`.
**Fontes.** https://github.blog/changelog/2025-10-28-immutable-releases-are-now-generally-available/ · https://docs.github.com/en/code-security/concepts/supply-chain-security/immutable-releases · https://github.com/actions/attest · https://github.com/ossf/scorecard/blob/main/docs/checks.md#signed-releases

### R2-P2.40 — Scorecard, CodeQL e rulesets
*P · alta*
**Problema.** Não há Scorecard, CodeQL nem regras que impeçam force push na main ou tags v* indevidas. Para C++, o Scorecard só reconhece fuzz de OSS-Fuzz ou ClusterFuzzLite.
**Proposta.** `scorecard.yml` e selo no README. `codeql.yml` com c-cpp (build-mode none) e javascript. Rulesets da main e das tags `v*`. Questionário do bestpractices.dev.
**Arquivos.** `.github/workflows/`, `README.md`.
**Fontes.** https://github.com/ossf/scorecard-action · https://github.blog/changelog/2025-10-14-codeql-scanning-rust-and-c-c-without-builds-is-now-generally-available · https://docs.github.com/en/repositories/configuring-branches-and-merges-in-your-repository/managing-rulesets/about-rulesets · https://www.bestpractices.dev/en/criteria/0

### R2-P2.41 — Pré-releases e identificação do commit
*P · alta*
**Problema.** `conferir_versao.py` não aceita `-rc`, mas `gerar_bin_web.sh` aceita. Todo build entre tags se diz 2.1.0.
**Proposta.** Aceitar SemVer com pré-release e usar `--prerelease` quando a tag tiver "-". O pages.yml ignora pré-releases. `FW_BUILD` gerado com `git describe --tags --dirty` por extra_script, mostrado no log, no WebHID e no Wi-Fi. Política de MAJOR no CONTRIBUTING.
**Arquivos.** `firmware/tools/conferir_versao.py`, `firmware/tools/gerar_bin_web.sh`, `.github/workflows/release.yml`, `firmware/lib/core/src/version.h`, `CONTRIBUTING.md`.
**Fontes.** https://semver.org/lang/pt-BR/#spec-item-9 · https://cli.github.com/manual/gh_release_create · https://docs.platformio.org/en/latest/scripting/actions.html

### R2-P2.42 — Vendor com versão e hash
*P · alta*
**Problema.** O `docs/gravar/vendor/esp-web-tools` é a 10.5.2 exata (comparado com o npm), mas nada registra isso. O three.js está no mesmo caso.
**Proposta.** `docs/vendor.json` com versão, integrity e sha256 por arquivo. Script `atualizar_vendor.sh` com `npm pack`. Conferência no CI e Dependabot npm.
**Arquivos.** `docs/gravar/vendor/`, `docs/visualizador/vendor/`, `REUSE.toml`, `.github/dependabot.yml`.
**Fontes.** https://registry.npmjs.org/esp-web-tools/latest · https://github.com/esphome/esp-web-tools/releases · https://docs.npmjs.com/cli/v10/commands/npm-pack

### R2-P2.43 — Diagrama de fiação interativo
*M · alta (a conferência de pinos foi para o R2-P1.13)*
**Problema.** O teste de botões é só texto. Quem acabou de montar não vê qual GPIO, pino J1 ou borne corresponde a cada botão.
**Proposta.** O `docs/esquema_ligacao.svg` ganha `id` e `<title>` por botão (GPIO, J1-n, borne). O configurador acende o botão apertado, um clique mostra os detalhes e um botão aceso sozinho vira alerta de fantasma.
**Arquivos.** `case/gerar_case.py`, `docs/esquema_ligacao.svg`, `docs/configurar/{index.html,app.js}`.
**Fontes.** https://developer.mozilla.org/en-US/docs/Web/SVG/Element/title · https://gp2040-ce.info/faq/faq-troubleshooting

### R2-P2.44 — Vídeos e GIFs gerados por script
*M · média*
**Problema.** Só há imagens estáticas, e vídeos feitos à mão ficam desatualizados.
**Proposta.** `recordVideo` do Playwright em 4 roteiros (visualizador abrindo o tampo, versão alavanca, configurador simulado, gravador), convertidos com ffmpeg para WebM e GIF de até 2–3 MB. Rodar no workflow que já refaz as capturas.
**Arquivos.** `docs/visualizador/capturas/`, `.github/workflows/case-variantes.yml`, `README.md`.
**Fontes.** https://playwright.dev/docs/videos · https://ffmpeg.org/ffmpeg-filters.html#palettegen

### R2-P2.45 — Galeria e checklist para o OpenStickCommunity/Hardware
*P · alta*
**Problema.** Não há onde mostrar montagens. A submissão ao OpenStickCommunity/Hardware tem requisitos: dono do copyright, LICENSE e pasta com README.
**Proposta.** `.github/DISCUSSION_TEMPLATE/mostre-seu-controle.yml`, uma página "Montagens" curada e um checklist de submissão no CONTRIBUTING (licenças e atribuição do Vewlix CC-BY-SA). Depende do R2-P1.23.
**Arquivos.** `.github/DISCUSSION_TEMPLATE/`, `CONTRIBUTING.md`.
**Fontes.** https://docs.github.com/en/discussions/managing-discussions-for-your-community/syntax-for-discussion-category-forms · https://github.com/OpenStickCommunity/Hardware

### R2-P2.46 — Overlay para OBS (fusão)
*M · média*
**Problema.** Streamers dependem de programas de terceiros. Nenhum fabricante oferece overlay com o layout exato do próprio produto.
**Proposta.** `docs/overlay/`: WebHID `inputreport` no modo HID e Gamepad API no XInput. Layouts tirados de `case/layouts/*.json` (incluindo espelhado, compacto e Vewlix), fundo transparente ou verde, histórico em notação numérica (porte de `input_history` para JS). Documentar a fonte de navegador (instável em algumas versões) e a captura de janela, que é o único caminho com WebHID.
**Arquivos.** `docs/configurar/app.js`, `docs/configurar/protocolo.js`, `firmware/lib/core/src/input_history.h`, `case/layouts`.
**Fontes.** https://www.hitboxarcade.com/blogs/support/hit-box-stream-overlay-for-pc · https://developer.chrome.com/docs/capabilities/hid · https://obsproject.com/forum/threads/gamepadviewer-browser-source-error-has-reoccurred.196788/ · https://www.github.com/GCHS/TinyControllerWebDisplay

### R2-P2.47 — Overlay jogando em console: UART + Web Serial
*M · média*
**Problema.** No console, o PC do stream não vê o controle. Não encontrei firmware aberto que resolva isso com fio.
**Proposta.** Opcional (`kOverlayUartTx=-1`): TX no GPIO40 a 921600 baud, num cabo USB-TTL. Quadro de 6 bytes a cada mudança da máscara depois do SOCD, enviado por `uart_tx_chars()`, que não bloqueia. Fonte "Serial" no overlay (Chrome/Edge e Firefox 151+). GND comum e 1 kΩ em série. Medir o p99 do laço antes de anunciar. Coordenar o uso do GPIO40 com o R2-P2.3.
**Arquivos.** `firmware/include/pins.h`, `firmware/src/main.cpp`, `docs/pinout.md`, `docs/latencia.md`.
**Fontes.** https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/uart.html · https://developer.mozilla.org/en-US/docs/Web/API/Web_Serial_API · https://hacks.mozilla.org/2026/05/web-serial-support-in-firefox/

### R2-P2.48 — Treino de execução com tempos do firmware
*M · alta*
**Problema.** `Gamepad.timestamp` não é suportado, e o rAF limita a resolução a ~16 ms. O `InputHistory` já tem `dtMs`, mas só o OLED mostra.
**Proposta.** Feature ID 9, só GET: 16 entradas em µs mais a revisão, lidas a ~16 Hz. Exige subir `kProtocol` e atualizar o snapshot. Página `docs/treino/`: tempo de 236/623/41236/66, consistência do plink, reação, CSV. Nada volta ao jogo, sem macro.
**Arquivos.** `firmware/lib/core/src/feature.{h,cpp}`, `firmware/lib/core/src/input_history.h`, `docs/configurar/protocolo.js`, `docs/torneio.md`.
**Fontes.** https://developer.mozilla.org/en-US/docs/Web/API/Gamepad/timestamp · https://gp2040-ce.info/add-ons/input-history/

### R2-P2.49 — Entradas assistivas P2 (3,5 mm)
*M · média*
**Problema.** O Xbox Adaptive Controller e o PlayStation Access usam jacks de 3,5 mm para chaves de contato seco. A leitura com pull-up para o GND já aceita chave em paralelo sem gastar GPIO.
**Proposta.** `--jacks N` no case com a tabela jack→botão. Footprint opcional na carrier, ligado depois do resistor série e do SRV05-4. `docs/acessibilidade.md`, com o aviso de que em torneio isso pode contar como "dois mecanismos para um input".
**Arquivos.** `case/gerar_case.py`, `hardware/`, `docs/wiring.md`.
**Fontes.** https://www.playstation.com/en-us/support/hardware/access-expansion/ · https://www.wikipedia.org/wiki/Xbox_Adaptive_Controller · https://learn.adafruit.com/diy-adaptive-game-controllers?view=all

---

## P3

### R2-P3.1 — "% on time" do inputlag.science (P · alta)
Calcular "% on time" no configurador a partir do histograma de aperto, com o erro dos baldes anotado; se o log2 for grosso demais, usar baldes lineares de 250 µs. Apresentar os resultados no formato da tabela pública. Listar Arduino + USB Host Shield como bancada alternativa. Arquivos: `firmware/web/protocolo.js`, `docs/latencia.md`, `firmware/lib/core/src/latency_stats.h`. Fontes: https://inputlag.science/controller/methodology · https://inputlag.science/controller/results · https://medium.com/@WydD/controller-input-lag-how-to-measure-it-1ebfd2c9d60

### R2-P3.2 — Tirar trabalho do laço e pôr o caminho quente em IRAM (M · média)
Depois de cada mudança, o laço monta `OledGame`, roda `conformityFlags`, faz `snprintf` do histórico (main.cpp:565-616) sob spinlock e, uma vez por segundo, executa `updateStacks()`. Proposta: mandar o estado cru para a tarefa do OLED e formatar lá; mover `updateStacks`; marcar `readRaw`, debounce, SOCD e `usbSend` com `IRAM_ATTR` depois de conferir a IRAM livre; medir p99 e máximo. O ganho é de µs, polimento de jitter. Arquivos: `firmware/src/main.cpp`, `firmware/src/oled.cpp`, `firmware/lib/core/src/{debounce,socd}.cpp`. Fontes: https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/performance/speed.html

### R2-P3.3 — Sem como trocar relatório armado (P · alta)
`dcd_edpt_abort_xfer` só existe como símbolo fraco no libarduino_tinyusb.a. Sem ele, o caminho de reserva é STALL + CLEAR_STALL, que aparece no barramento. Documentar que o pior caso de 2 intervalos é inerente e conferir com `nm` no CI a cada troca de plataforma. Arquivos: `docs/latencia.md`, `firmware/src/usb_saida.cpp`. Fontes: https://raw.githubusercontent.com/hathach/tinyusb/master/src/device/usbd.c

### R2-P3.4 — Switch 2 (G · baixa)
(a) Agora: incluir no roteiro "Comunicação com fio do Pro Controller" e testar no dock e no console. (b) Subtipo "Switch 2 input-only" com o botão C, mas só a partir da captura de um Turtle Beach real. (c) Futuro: Pro Controller (057E:2009) informando versão 0.0.0 e ignorando o comando 0x0D de atualização (GP2040 PR #1787), ciente da issue #1569. Arquivos: `firmware/include/descritores.h`, `firmware/lib/core/src/consoles.cpp`, `docs/compatibilidade.md`. Fontes: https://github.com/libsdl-org/SDL/blob/main/src/joystick/controller_list.h · https://github.com/OpenStickCommunity/GP2040-CE/pull/1787 · https://github.com/OpenStickCommunity/GP2040-CE/issues/1569 · https://github.com/OpenStickCommunity/GP2040-CE/pull/1745

### R2-P3.5 — Saída DB15 opcional (G · média)
Módulo com 2× SN74LVC07A (open-drain, tolera 5,5 V) que espelha a máscara depois do SOCD para Neo Geo e Supergun. Opcional/futuro: conferir antes a pinagem e os GPIOs livres. Arquivos: `hardware/`, `firmware/include/pins.h`. Fonte: https://www.ti.com/product/SN74LVC07A

### R2-P3.6 — MiSTer: nota (P · baixa)
O controle já pede 1 ms. Se usar jspoll, manter `usbcore.autosuspend=-1 usbhid.jspoll=1 xpad.cpoll=1` e conferir com `systool`. Testar o XInput primeiro. Arquivo: `docs/compatibilidade.md`. Fontes: https://www.misterfpga.org/viewtopic.php?p=33853 · https://github-wiki-see.page/m/MiSTer-devel/Wiki_MiSTer/wiki/Lag-Explained

### R2-P3.7 — Número do jogador do XInput (P · média)
Interpretar a mensagem de LED (tipo 0x01, padrões 0x02–0x05) com uma função pura em consoles.cpp e mostrar "P1" no OLED e N piscadas no LED. A vibração continua ignorada. Arquivos: `firmware/src/usb_saida.cpp:126`, `firmware/lib/core/src/consoles.cpp`, `firmware/src/oled.cpp`, `firmware/src/leds.cpp`. Fontes: https://github.com/OpenStickCommunity/GP2040-CE · https://santroller.com/

### R2-P3.8 — Nome do produto USB personalizável (P · alta)
`usbName[20]` como iProduct, validado em `web_api.cpp` e incluído no backup, com efeito só depois de reiniciar. O VID/PID continua fixo. Pode ir no formato v4 (R2-P2.12). Arquivos: `firmware/src/usb_saida.cpp`, `firmware/lib/core/src/config.h`, `firmware/lib/core/src/web_api.cpp`. Fontes: https://gp2040-ce.info/web-configurator/menu-pages/settings/

### R2-P3.9 — Build ou ajuste "sem rádio" (M · baixa)
O CPT B.2.8 pune "Wi-Fi", provavelmente se referindo à rede do jogo, e a EVO proíbe controles sem fio. Proposta: env `esp32s3_sem_wifi` sem web_mode e esp_wifi, oferecido como opção "torneio" no gravador, ou um ajuste persistente "Wi-Fi desativado" com "SEM RADIO" no OLED. No guia: o rádio só liga no modo configuração. Arquivos: `firmware/platformio.ini`, `firmware/src/web_mode.cpp`, `docs/torneio.md`, `docs/gravar/`. Fontes: https://sf.esports.capcom.com/cpt/rules/ · https://evo.gg/rules/ · https://www.evojapan.gg/en/rules

### R2-P3.10 — L3/R3 no ATAQUE_DUPLICADO (P · baixa)
`kAttacks` (conformity.cpp:6-7) não tem L3 e R3. Incluir, com teste e vetor, e explicar que o validador não enxerga o mapeamento feito no jogo. Arquivos: `firmware/lib/core/src/conformity.cpp`, `firmware/web/protocolo.js`. Fontes: https://sf.esports.capcom.com/cpt/rules/ · https://2xko.riotgames.com/en-us/news/announcements/2xko-competitive-permitted-peripherals/

### R2-P3.11 — OTA: registrar a decisão (P · alta)
O core chama `esp_ota_mark_app_valid_cancel_rollback()` antes do `setup()`, então um OTA que trave nunca volta à versão anterior. Registrar no SECURITY.md o "não" e os requisitos para um futuro: `verifyRollbackLater` só valida depois de `usbMounted` e de 30 s estáveis, confirmação física, recusa com a trava, lista de elf_sha256, sem anti-rollback por eFuse. Arquivos: `SECURITY.md`. Fontes: https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html · https://github.com/espressif/arduino-esp32/blob/master/cores/esp32/esp32-hal-misc.c

### R2-P3.12 — Volta a HID quando o modo não enumera (M · baixa)
Opcional e desligado: se não houver montagem em 8 s mas houver atividade no barramento, reiniciar em HID só nesta sessão (flag em `RTC_NOINIT_ATTR`, sem gravar). Validar no hardware se dá para distinguir host de carregador. Arquivos: `firmware/src/main.cpp`, `firmware/src/usb_saida.cpp`, `firmware/lib/core/src/safe_mode.h`. Fontes: https://docs.tinyusb.org/en/latest/reference/getting_started.html · https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/misc_system_api.html

### R2-P3.13 — Case: fatiar no CI e Hypothesis (M · média)
PrusaSlicer CLI fixado, com perfil de 0,4 mm PLA: falha se não fatiar e compara tempo e filamento com um baseline (±10%). Hypothesis sorteia parâmetros e exige malha válida ou erro claro. Arquivos: `case/gerar_case.py`, `.github/workflows/case-variantes.yml`, `case/saida/relatorio.json`. Fontes: https://manpages.ubuntu.com/manpages/jammy/man1/prusa-slicer.1.html · https://hypothesis.readthedocs.io/en/latest/ · https://forum.prusa3d.com/forum/prusaslicer/how-to-get-duration-and-filament-usage-on-cli/

### R2-P3.14 — Autoteste da matriz de curtos (P · média)
Só a matriz: cada GPIO vira saída baixa por ~50 µs e o firmware registra quais entradas caem junto. É seguro, porque os botões só ligam ao GND. Interpretação em lib/core com teste. Chamado pelo menu e pelo configurador, com resultado no relatório de feature e no `/api/estado`. O "botão preso" foi para o R2-P2.20. Arquivos: `firmware/src/main.cpp`, `firmware/include/pins.h`, `docs/wiring.md`, `firmware/lib/core/src/menu.cpp`. Fontes: https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/peripherals/gpio.html · https://www.analog.com/en/resources/technical-articles/boundaryscan-testing-and-the-ieee-11491-standard.html

### R2-P3.15 — Bornes plugáveis (P · média)
`--bornes-plugaveis` com header 15EDGRC de 3,5 mm (ex.: C5188295), com o pino 1 na mesma posição. Conferir a altura com o plugue. Opção de headers de 7 e 10 vias. Arquivos: `hardware/scripts/gen_board.py`, `hardware/scripts/gen_schematic.py`, `case/`. Fontes: https://www.lcsc.com/product-detail/C5188295.html · https://lcsc.com/datasheet/lcsc_datasheet_2411221127_DEGSON-15EDGRC-3-5-05P-14-00A-H_C7603439.pdf

### R2-P3.16 — Placa por botão com socket hot-swap e aba de 2,8 × 0,5 mm (M · média)
Placa redonda de ~22 mm e 1,2 mm de espessura, socket MX (C2803348) ou Choc, e duas abas THT de 2,8 × 0,5 mm (Keystone 4903, TE 735187-2; as de 0,8 mm abrem demais o terminal). Suporte impresso de 24/30 mm. Arquivos: `hardware/`, `case/`, `docs/bom.md`. Fontes: https://makerworld.com/en/models/1454555 · https://github.com/Armastardo/OSBCH · https://www.digikey.com.br/en/products/detail/keystone-electronics/4906/303922 · https://www.lcsc.com/product-image/C2803348.html

### R2-P3.17 — Placa única com MINI-1 (G · média até conferir o IO26 nas variantes R2)
Pela tabela 3-1, todos os GPIOs usados existem no MINI-1, e o IO26 (PSRAM no N4R2) não é usado. Proposta: MINI-1-N8 (C2913206), LDO de 500 mA ou mais, RC no EN (10 kΩ/1 µF), BOOT no GPIO0 e área livre sob a antena. A checagem fica no R2-P1.13. Arquivos: `firmware/include/pins.h`, `docs/pinout.md`, `hardware/scripts/gen_schematic.py`. Fontes: https://documentation.espressif.com/esp32-s3-mini-1_mini-1u_datasheet_en.pdf · https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/schematic-checklist.html

### R2-P3.18 — Custo da PCBA (P · média)
Procurar equivalentes Preferred Extended ou Basic para o USBLC6 (C7519) e o USB-C (C165948). Registrar a classe e a data de cada peça e refazer a cotação (120×88 mm passa do limite de 100×100 da promoção). Arquivos: `hardware/README.md`, `hardware/fab/bom-jlcpcb.csv`. Fontes: https://jlcpcb.com/help/article/98-pcb-assembly-faqs · https://jlcpcb.com/partdetail/C7519 · https://jlcpcb.com/partdetail/C165948 · https://jlcpcb.com/news/jlcpcb-fr4-pcb-price-adjustment-august2026

### R2-P3.19 — Blindagem do USB-C com opção de RC (P · baixa)
0 Ω 0805 montado entre a carcaça e o GND, com footprints não montados para 1 MΩ e 4,7 nF/200 V. Arquivos: `hardware/scripts/gen_schematic.py:171`, `gen_board.py`. Fontes: https://www.st.com/resource/ja/application_note/an4871-usb-typec-protection-and-filtering-stmicroelectronics.pdf · https://www.we-online.com/catalog/media/o109031v410%20AppNotes_ANP024_TheUSBInterfaceFromEMCPointOfView_EN.pdf · https://electrical.codidact.com/posts/279876?sort=age

### R2-P3.20 — Furos horizontais em gota (P · alta)
`furo_gota_x()` com ponta de 45° nos parafusos do USB de painel (gerar_case.py:1483) e uma verificação que lista furos horizontais redondos. Fontes: https://all3dp.com/2/3d-printing-holes-screw-guide/ · https://www.digikey.at/en/maker/blogs/2026/10-smart-3d-printing-tips-tolerances-holes-and-slicer-tricks

### R2-P3.21 — Mais lastro (P · média)
O case pesa ~730–870 g; o Hit Box Ultra pesa 1,7 kg e o Mixbox ~2,5 kg. Proposta: 2–3 cavidades, chapa de 4–5 mm quando couber ou compartimento para esferas de aço, com massa e CG no relatório. Respeitar o R2-P3.22. Arquivo: `case/gerar_case.py` (293-295). Fontes: https://www.hitboxarcade.com/pages/hit-box-ultra · https://thearcadestick.com/mixbox/

### R2-P3.22 — Antena × metal do case (novo · P · média)
O case conhece a posição da antena (`DEVKIT_V_ANTENA`), mas não confere a distância até o lastro, os ímãs e os insertos. Proposta: verificação "antena" com limite configurável (ex.: ≥15 mm do lastro) no relatorio.json, aviso no README e medição de RSSI no roteiro. Arquivos: `case/gerar_case.py`, `case/README.md`, `docs/compatibilidade.md`. Fontes: https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/pcb-layout-design.html · https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf

### R2-P3.23 — PWA do configurador (M · média)
`manifest.webmanifest` com `file_handlers` para .json e `launch_handler`, `sw.js` com cache versionado (sem os binários do gravador), CSP com manifest-src e worker-src. Arquivos: `docs/configurar/`. Fontes: https://developer.chrome.com/docs/capabilities/web-apis/file-handling · https://developer.mozilla.org/en-US/docs/Web/Progressive_web_apps/Manifest/Reference/file_handlers · https://developer.chrome.com/docs/web-platform/launch-handler

### R2-P3.24 — Firefox/Safari: aviso que diferencia gravador e configurador (P · média)
Com `'serial' in navigator`, dizer "seu navegador grava o firmware, mas não configura por USB: use o Wi-Fi ou Chrome/Edge". No celular, mandar direto ao Wi-Fi. Um canal CDC-ACM fica como futuro, não recomendado agora. Arquivos: `docs/configurar/index.html:37`, `docs/configurar/app.js:494-497`. Fontes: https://hacks.mozilla.org/2026/05/web-serial-support-in-firefox/ · https://connect.mozilla.org/t5/ideas/webhid-api-support-please/idi-p/4780

### R2-P3.25 — Zips reproduzíveis e Gerbers na release (P · média)
`SOURCE_DATE_EPOCH`, `touch` e `zip -X -D` em ordem fixa, conferindo se os 3MF carregam data. Job `hardware` que empacota o fab da carrier v2 com SHA256SUMS e atestação. Arquivos: `.github/workflows/release.yml`, `hardware/fab/`. Fontes: https://reproducible-builds.org/docs/source-date-epoch/ · https://reproducible-builds.org/docs/archives/

### R2-P3.26 — lychee (P · alta)
Job semanal e em PRs de docs, com `--include-fragments`, cache e exclusões (ver R2-P2.17), que abre issue se algo quebrar. Action fixada por SHA. Fontes: https://github.com/lycheeverse/lychee-action · https://lychee.cli.rs/

### R2-P3.27 — Divulgação por etapa (P · baixa)
Fase 0: diário no Hackaday.io. Fase 1: Printables e MakerWorld (a CERN-OHL-P não está confirmada nos formulários; se faltar, STL sob CC BY 4.0). Fase 2: r/fightsticks (regras atuais não confirmadas), Lemmy !arcadesticks e tip line do Hackaday. Kit com social.png, GIF, fotos e texto em pt/en/es. Fontes: https://hackaday.io/ · https://hackaday.com/submit-a-tip/ · https://old.lemmy.world/c/arcadesticks · https://blog.prusa3d.com/open-community-license-v1-1-the-new-plugin-system-more-examples-and-your-questions-answered_137202/

### R2-P3.28 — Regulatório Anatel/FCC (novo · P · média)
O módulo WROOM-1 tem certificado Anatel, mas vender unidades montadas exige homologação do produto. Seção curta no README ou em bom.md: uso próprio × venda, o build sem Wi-Fi reduz o escopo mas não dispensa a avaliação, links para os certificados. Não é aconselhamento jurídico. Fontes: https://www.espressif.com/sites/default/files/ESP32-S3-WROOM-1%20Anatel%20Certification.pdf · https://espressif.com/en/support/documents/certificates

### R2-P3.29 — Política de VID/PID de terceiros (novo · P · média)
Seção "IDs de terceiros" em `docs/pedido-pid.md`: quais modos usam IDs alheios e por quê, restritos a modos escolhidos pelo usuário; o ID próprio é o padrão; o PID do pid.codes só nos modos próprios; nada que sugira afiliação. Fontes: https://www.usb.org/getting-vendor-id · https://pid.codes/howto/

### R2-P3.30 — Modo "alternar" para acessibilidade (M · média)
Um bit por botão no perfil, aplicado depois do remapeamento e antes do SOCD, num módulo puro com teste. Desligado por padrão. Ignorado com a trava, com o aviso `TOGGLE_ATIVO`. Turbo e macro continuam fora. Arquivos: `firmware/lib/core/src/config.h`, `firmware/lib/core/src/conformity.h`, `docs/torneio.md`. Fontes: https://playstation.com/accessories/access-controller · https://www.bandainamcoent.com/legal/community-events/official-rules-twt

### R2-P3.31 — Analógico com meia inclinação (P · média)
Só se houver pedido: um valor lógico "MOD" reduz a magnitude nos modos LeftStick e RightStick, com diagonais normalizadas, ignorado com a trava. Testes de propriedade. Arquivos: `firmware/lib/core/src/report.{h,cpp}`. Fontes: https://github.com/OpenStickCommunity/GP2040-CE/releases · https://github.com/JonnyHaystack/HayBox

### R2-P3.32 — LEDs reativos só como futuro (M · média)
Não implementar, porque a fita foi removida no 25b16af. Se voltar: RMT assíncrono no núcleo 0, máscara depois do SOCD, brilho limitado pelo orçamento USB, apagado com a USB suspensa e p99 do laço medido. Arquivo: `firmware/src/leds.cpp`. Fontes: https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/rmt.html

---

## Diferenciais para ser o melhor projeto publicado

1. **Conformidade de torneio no próprio controle (já estamos à frente).** Nenhum concorrente pesquisado (GP2040-CE, Kitsune, Victrix, Brook) tem validador de conformidade nem tabela de regras por evento, datada e com fonte. Com o R2-P1.4, o R2-P1.6, o R2-P2.12 (jogo-alvo e presets) e o R2-P2.17 (trecho literal + Wayback), o projeto seria o único em que o controle avisa "este SOCD é proibido no SF6/CPT". Ressalva honesta: a tabela ainda tem um erro (CPT) e uma lacuna (Brasil) que precisam ser corrigidos antes de virar argumento.
2. **Latência medida pelo próprio firmware (à frente no método, atrás na prova).** O GP2040-CE não tem histograma interno. Aqui ele existe, mas tem a corrida do R2-P1.1 e uma doc errada sobre núcleos (R2-P2.1). Com a correção, o carimbo na ISR, o pino "lido pelo host" e a taxa de polling (R2-P2.2 a P2.4), o projeto passa a medir ponta a ponta com um analisador de 24 MHz barato. O inputlag.science já publica números de Brook, Hori e Qanba, e nós ainda não temos nenhum medido em hardware.
3. **Engenharia de software verificável (à frente).** Testes nativos, sanitizers, fuzz, vetores compartilhados C++/JS e snapshot de descritores já superam o GP2040-CE em verificação automática. Os próximos passos que nenhum projeto semelhante tem: uhid no kernel (R2-P1.10), Playwright com WebHID falso (R2-P1.12), diferencial contra o GP2040 (R2-P2.23) e, depois, HIL (R2-P2.22).
4. **Cadeia de suprimentos e proveniência (à frente na intenção; hoje com uma falha real).** Atestação de build é rara em firmware de fightstick. Mas hoje o gravador serve um binário não atestado (R2-P1.20), e o framework e o esptool flutuam (R2-P1.21). Corrigido isso, com SBOM, release imutável e elf_sha256 visível no controle, o projeto seria referência no nicho.
5. **Hardware e case 100% gerados por código (à frente).** Case CadQuery com verificações e carrier KiCad por script, com ERC e DRC no CI, não têm equivalente no GP2040-CE, cujas placas oficiais são projetos KiCad tradicionais. Falta fechar a parte de fabricação (CPL corrigida, DRC da JLCPCB, R2-P2.25/P2.29), a proteção elétrica (R2-P2.26/P2.27) e a compatibilidade com chicotes Brook (R2-P2.28).
6. **Compatibilidade com consoles (atrás).** O GP2040-CE tem PS4/PS5 com dongle, Xbox One, OG Xbox, minis retrô, Switch Pro e XInput composto. Aqui há HID, XInput, Switch (HORI) e teclado, e nada testado em hardware. O caminho honesto: desbloquear o composto (R2-P2.6 com R2-P1.2), os minis (R2-P2.10), o botão PS no PS3 (R2-P1.3) e documentar PS4/PS5 por conversor (R2-P1.5), sem prometer o que não foi testado.
7. **Comunidade e documentação (atrás).** O GP2040-CE tem site com busca, 9 idiomas, FAQ, Discord e milhares de usuários. Aqui o link de Discussions está quebrado e o Pages mostra Markdown cru. R2-P1.23, P1.24, P1.26, P2.37 e P2.45 são baratos e fecham a maior parte da distância visível.
8. **Acessibilidade e stream (oportunidade aberta).** Nenhum firmware aberto pesquisado tem overlay por UART para quem joga em console (R2-P2.47), entradas assistivas de 3,5 mm (R2-P2.49) nem retorno sonoro opcional (R2-P2.15). São diferenciais reais e de baixo custo, desde que fiquem desligados por padrão e bloqueados com a trava.

## Descartados e por quê

- **Teste de mutação (Mull).** Já foi descartado de forma explícita na rodada anterior (`docs/pesquisa-melhorias-2026-12.md:466`), e não há argumento novo. Só se reabre para socd.cpp e conformity.cpp, se o dono quiser.
- **Errata USBOTG-4289 (botão "Atualizar firmware").** A premissa está errada. No S3, `usb_persist_restart(RESTART_BOOTLOADER)` chama `usb_switch_to_cdc_jtag()` (esp32-hal-tinyusb.c:733-735), e a ROM sobe pela USB-Serial-JTAG, que a errata diz não ser afetada. No máximo cabe uma linha de documentação.
- **Fundidos (não descartados no mérito):**
  - Minis retrô e OG Xbox dos concorrentes → R2-P2.10.
  - Versão atual/mais recente dos concorrentes → R2-P2.13, que depende do R2-P1.20.
  - Perfis com nome, presets por jogo, nomes nos perfis e jogo-alvo → R2-P2.12, uma única mudança de formato v4.
  - Overlay dos concorrentes → R2-P2.46.
  - Os dois achados de Playwright → R2-P1.12.
  - i18n + es-419 → R2-P2.37.
  - ELF e SHA-256 da release, core dump e SHA da frente de robustez → R2-P1.9.
  - Conferência de pinos (testes, docs, MINI-1) → R2-P1.13.
  - "Botão preso" do autoteste → R2-P2.20 (a matriz de curtos ficou no R2-P3.14).
  - Modo automático de console → subitem futuro do R2-P2.6.
  - Piscadas de SOCD/perfil e buzzer → R2-P2.15.
  - PS4/PS5 por dongle e plataforma dos eventos → R2-P1.5.
  - Experimento de afinidade da USB (achado novo) → incorporado ao R2-P2.1.

## Ações que só o dono pode fazer

**Contas e configurações do GitHub**
- Ligar Discussions; definir homepage, tópicos e descrição bilíngue (R2-P1.23).
- Mudar a fonte do Pages para GitHub Actions e criar a variável do repositório `PAGES_POR_ACTIONS = true`, que liga o `pages.yml` (R2-P1.20, P1.24).
- Ligar a imutabilidade das releases (R2-P2.39) e criar os rulesets da main e das tags `v*` (R2-P2.40).
- Responder ao questionário do bestpractices.dev (R2-P2.40).
- Decidir sobre o token do Wokwi CI (R2-P2.24) e o Hosted Weblate (R2-P2.37).

**Identidade USB**
- Abrir o PR no repositório pid-codes pedindo um PID 1209 e manter o pedido à Espressif (R2-P1.2, R2-P3.29).

**Compras**
- Ponteiras isoladas AWG 22–24 e alicate de ponteira (R2-P1.14).
- Brook Wingman FGC 2 para a matriz e o guia de torneio (R2-P1.5).
- Medidor USB de corrente (R2-P2.21).
- Bumpon/PU adesivo e TPU 85A (R2-P1.16).
- Se for montar o HIL: Raspberry Pi 4/5, hub compatível com uhubctl e um RP2040 (R2-P2.22).
- Opcionais: chave SS12D00 (R2-P2.11), buzzer piezo (R2-P2.15), cabo USB-TTL (R2-P2.47), jacks P2 (R2-P2.49) e chicote Brook de 20 vias (R2-P2.28).

**Testes físicos (nada disto foi feito)**
- PS3: botão PS antes e depois do R2-P1.3.
- Switch 2 com "Comunicação com fio do Pro Controller" (R2-P3.4).
- Steam e Steam Deck nos modos XInput e Switch (R2-P2.8).
- Android com `getevent` (R2-P2.9).
- MiSTer (R2-P3.6).
- Hub sem fonte e iPad/Android OTG (R2-P2.21).
- Corrente em jogo e no Wi-Fi (R2-P2.21) e brownout com a extensão de painel (R2-P2.19).
- Hot-plug no osciloscópio com cabos de 1 m e 3 m (R2-P2.26).
- Bancada fx2lafw com três canais (R2-P2.3) e A/B de afinidade da USB (R2-P2.1).
- Taxa de polling no Windows, Linux, macOS e Switch (R2-P2.4).
- Resumo do core dump no aparelho (R2-P1.9).
- Imprimir a peça de teste de fixação (R2-P1.17).
- RSSI do AP com e sem lastro (R2-P3.22).
- Pré-visualização da JLCPCB para a CPL (R2-P2.29) e nova cotação (R2-P3.18).

**Fontes que o ambiente não conseguiu abrir**
- Salvar, pelo navegador, o texto do regulamento CPT 2026 v2.00 (Anexo C 4.2.3 e B.2.8) com uma cópia no Wayback, para confirmar o R2-P1.4 e o R2-P1.6 (R2-P2.17).
- Confirmar o status do 2XKO (R2-P2.14).

**Decisões**
- Se o modo HID composto e o PID 1209 entram (R2-P2.6).
- Se haverá build "sem rádio" (R2-P3.9).
- Se a venda de unidades montadas está nos planos, por causa da homologação Anatel (R2-P3.28).
- Se a fita de LEDs volta algum dia (R2-P3.32).

## Estado da aplicação

Situação em 10/12/2026, depois da rodada que aplicou este relatório e das correções seguintes (detalhes no [CHANGELOG](../CHANGELOG.md), seção *Não lançado*). **Nada foi testado em hardware**: "feito" quer dizer implementado, compilado e, quando dá, testado no PC.

Legenda: **feito** · **parcial** (o que falta está na nota) · **fora do escopo** (só documentado como futuro) · **dono** (depende de conta, compra, medição ou decisão do dono do repositório).

### P1

| ID | Estado | Nota |
|---|---|---|
| R2-P1.1 | feito | Casamento por sequência em `usb_timing`, com teste da ordem "libera → arma → callback velha". Medir no aparelho: dono |
| R2-P1.2 | parcial · dono | Guia do PR ao pid.codes em `docs/pedido-pid.md`; o modo composto usa o PID de teste 1209:0001 atrás de flag. Abrir o PR: dono |
| R2-P1.3 | feito | Feature 0 no modo HID. Testar num PS3: dono |
| R2-P1.4 | feito | `docs/torneio.md` refeito; CPT 2026 conferido numa cópia do Wayback |
| R2-P1.5 | feito · dono | Guia de conversor Brook; comprar e testar o Wingman: dono |
| R2-P1.6 | feito | `MODO_4_DIRECOES` |
| R2-P1.7 | feito | `SaveScheduler`, pausa de gravação medida |
| R2-P1.8 | feito | Cópia A/B na partição `spiffs`, alvo de fuzz |
| R2-P1.9 | parcial | Resumo do core dump, `elf_sha256` e build id expostos; apagar só por comando. A release publica e atesta o `*-firmware.elf` e o `*-firmware.map`, confere que o SHA-256 do `.elf` é o `app_elf_sha256` gravado no app e escreve o `elf_sha256` no `BUILDINFO`. **Falta**: o configurador comparar o `elf_sha256` com a lista das releases |
| R2-P1.10 | feito | Job `hid-kernel` com `uhid` |
| R2-P1.11 | parcial | Cache e artefato do corpus, fuzz em PR, sementes novas. ClusterFuzzLite não; libFuzzer não rodou localmente |
| R2-P1.12 | feito | Playwright + WebHID falso + axe-core (41 testes) |
| R2-P1.13 | feito | `conferir_pinos.py` (também a checagem do MINI-1) |
| R2-P1.14 | feito · dono | Ponteira nos docs; comprar ponteiras e alicate: dono |
| R2-P1.15 | parcial | `--parafusos-por-baixo` existe, mas não é o padrão até uma impressão validar o pilar de 43 mm |
| R2-P1.16 | feito | Pé com haste em cogumelo, rebaixo para PU, `--tapete`. Medir o atrito: dono |
| R2-P1.17 | feito · dono | `teste_fixacao`; imprimir e calibrar: dono |
| R2-P1.18 | feito | Configurador e Wi-Fi. Foco visível do gravador (`docs/gravar/estilo.css`) em botões, `summary`, `select`, campos e links |
| R2-P1.19 | feito | Os três erros do teste de botões |
| R2-P1.20 | parcial · dono | `pages.yml` publica só a release estável atestada. Falta uma release nova com as partes (a v2.1.0 só tem app e merged), trocar o Pages para "GitHub Actions" e tirar os `.bin` do git. Até lá o job `gravador` do CI falha |
| R2-P1.21 | feito | `platform_packages` fixos e snapshot conferido no CI |
| R2-P1.22 | feito | Três locks com hash, `--require-hashes` em todos os workflows |
| R2-P1.23 | parcial · dono | Links do formulário corrigidos e modelo de Discussion pronto. Ligar as Discussions, homepage, tópicos e descrição: dono |
| R2-P1.24 | parcial · dono | MkDocs + Material com `--strict` passando. Trocar a fonte do Pages: dono |
| R2-P1.25 | feito | `THIRD_PARTY_NOTICES.txt`, zip de licenças na release e `gravar/licencas/` no Pages |
| R2-P1.26 | feito | `docs/problemas.md` |

### P2

| ID | Estado | Nota |
|---|---|---|
| R2-P2.1 | parcial · dono | Doc corrigida e flag `USB_INIT_NUCLEO_0` com `esp_intr_dump`. O experimento A/B precisa da placa |
| R2-P2.2 | feito | `tud_event_hook_cb` e métrica ISR → tarefa |
| R2-P2.3 | feito · dono | `kHostReadPin` (GPIO ≥ 32); bancada de 3 canais: dono |
| R2-P2.4 | feito | Pollings/s e p99 no relatório 8 e no JSON |
| R2-P2.5 | feito | Comandos 8/9, LSB do `rz` |
| R2-P2.6 | parcial · dono | Implementado atrás de `-D LV_XINPUT_COMPOSITO` com PID de teste. Ligar depende do PID próprio e de teste no Windows. Env `esp32s3_xinput_composito` compilado no CI (só compila; não vai para a release nem para o gravador) |
| R2-P2.7 | parcial | 4 interfaces montadas; a interface de segurança responde STALL (XSM3 fora, por decisão) |
| R2-P2.8 | feito | Recomendação em uso.md e compatibilidade.md. Testar no Steam Deck: dono |
| R2-P2.9 | feito | Idem, Android |
| R2-P2.10 | feito | 6 minis retrô (valores 4–9). OG Xbox: fora do escopo |
| R2-P2.11 | feito | Firmware (IO21), case (`--chave-trava`) e carrier v2.1 (J7) |
| R2-P2.12 | feito | Formato v4, `ruleset.h` = `docs/regras.json`, presets; menu do OLED com jogo-alvo, perfis ativados e alternar |
| R2-P2.13 | feito | Aviso de firmware novo pelo manifest do gravador |
| R2-P2.14 | feito · dono | Evo Brazil e CPT World Warrior Brasil. Status do 2XKO: dono |
| R2-P2.15 | feito | Piscadas, gesto `S1` + `A1`, buzzer opcional |
| R2-P2.16 | feito | `BootComboGate` (1,5 s com a trava) |
| R2-P2.17 | feito | Tabela de fontes com trecho e Wayback; `regras_idade.py` e `links.yml`. A fonte F11 já aparece como vencida: salvar cópia nova (dono) |
| R2-P2.18 | feito | `pio check` e `-Werror` no código do projeto |
| R2-P2.19 | feito | TX de 8,5 dBm |
| R2-P2.20 | feito | Reaplicação dos GPIOs, entrada presa, soltura em 5 s |
| R2-P2.21 | dono | Mantidos os 500 mA; medir a corrente e decidir |
| R2-P2.22 | parcial · dono | Estrutura do HIL (`firmware/tools/hil/`, `hil.yml`); bancada e runner: dono |
| R2-P2.23 | feito | Teste diferencial, nenhuma diferença |
| R2-P2.24 | parcial | `qemu.yml` manual; nunca rodou (o QEMU não emula a USB OTG). Wokwi: não feito (token = decisão do dono) |
| R2-P2.25 | feito | DRC da JLCPCB, `conferir_regeneracao.py`, `conferir_fab.py` e ERC/DRC da placa hot-swap no `hardware.yml`; em PR, SVG da carrier antes (base) e depois (head) como artefato |
| R2-P2.26 | feito · dono | TVS, bulk amortecido, posição de PTC. Osciloscópio: dono |
| R2-P2.27 | feito | 100 kΩ no pino 5 |
| R2-P2.28 | feito | Header 2×10 e JST PH 4 vias. Conferir o chicote: dono |
| R2-P2.29 | feito · dono | `cpl_correcoes.csv`. Conferir na prévia da JLCPCB: dono |
| R2-P2.30 | feito | Chanfro de ~25° (45° não cabe num tampo de 4 mm) |
| R2-P2.31 | feito | Mixbox, polegar duplo, tampões |
| R2-P2.32 | feito | `--apoio-palma` |
| R2-P2.33 | feito | case/README.md e `docs/pesquisa-case.md` |
| R2-P2.34 | feito · dono | `inputreport` com o desenho ao vivo. Confirmar num Chrome real: dono |
| R2-P2.35 | feito | Trusted Types nas duas páginas (na do Wi-Fi pelo `<meta>`; o cabeçalho CSP do `web_mode.cpp` não ganhou a diretiva) |
| R2-P2.36 | feito | `aria-invalid`, foco, regiões ao vivo |
| R2-P2.37 | feito | pt/en no configurador, `README.es.md`, landing em 3 idiomas. es-419 no configurador e Weblate: não (opcionais) |
| R2-P2.38 | feito | SBOM CycloneDX atestado, `osv.yml` |
| R2-P2.39 | parcial · dono | Rascunho conferido e bundles. Imutabilidade das releases: dono |
| R2-P2.40 | parcial · dono | Scorecard e CodeQL. Rulesets e bestpractices.dev: dono |
| R2-P2.41 | feito | `-rc.N` e build id |
| R2-P2.42 | feito | `docs/vendor.json` e `conferir_vendor.py` |
| R2-P2.43 | feito | Esquema de ligação interativo |
| R2-P2.44 | parcial · dono | Roteiros (`npm run videos`) prontos e testados; `videos.yml` (só à mão) gera os .webm/.gif como artefato. Disparar e fazer o commit em `docs/visualizador/capturas/`: dono |
| R2-P2.45 | parcial · dono | Galeria e formulário; depende de ligar as Discussions |
| R2-P2.46 | feito | `docs/overlay/`. Testar no OBS: dono |
| R2-P2.47 | feito | UART + Web Serial. Testar com cabo: dono |
| R2-P2.48 | feito | `docs/treino/`. Relatório 9 com 10 entradas de 24 bits (não 16 de 32), pelo limite de 64 bytes |
| R2-P2.49 | feito | Docs, `--jacks N`, jacks na carrier |

### P3

| ID | Estado | Nota |
|---|---|---|
| R2-P3.1 | feito | "% on time" como faixa no configurador; texto em latencia.md |
| R2-P3.2 | parcial | Formatação e pilhas fora do laço; IRAM não (sem medida que justifique) |
| R2-P3.3 | feito | Comentário e conferência no CI (`nm`) |
| R2-P3.4 | parcial · fora do escopo · dono | (a) feito: "Comunicação com fio do Pro Controller" no roteiro de compatibilidade.md; testar: dono. (b) botão C e (c) Pro Controller: fora do escopo |
| R2-P3.5 | fora do escopo | DB15 |
| R2-P3.6 | feito | Nota do MiSTer |
| R2-P3.7 | feito | P1–P4 no OLED e no LED |
| R2-P3.8 | feito | Nome USB |
| R2-P3.9 | feito | Ajuste *Wi-Fi desativado* (não um build separado) |
| R2-P3.10 | feito | L3/R3 no ATAQUE_DUPLICADO |
| R2-P3.11 | feito | Decisão e requisitos no SECURITY.md |
| R2-P3.12 | fora do escopo | Volta automática a HID |
| R2-P3.13 | parcial · dono | `case/testes` (Hypothesis, com os lentos) no `case-variantes.yml`, variantes numa matriz paralela e fatiamento pelo `case/fatiar.py`. O PrusaSlicer não rodou localmente; sem `case/fatiamento_base.json` o job grava a base como artefato na primeira execução. Conferir e fazer o commit da base: dono |
| R2-P3.14 | feito | Autoteste de curtos (configurador, Wi-Fi e menu do OLED) |
| R2-P3.15 | feito | BOM de bornes plugáveis |
| R2-P3.16 | feito | `hardware/botao_hotswap/` |
| R2-P3.17 | fora do escopo | Só a checagem do MINI-1 no `conferir_pinos.py` (feita) |
| R2-P3.18 | feito · dono | Classe e estoque LCSC anotados; cotação: dono |
| R2-P3.19 | feito | Blindagem com opção de RC |
| R2-P3.20 | feito | Furos em gota |
| R2-P3.21 | feito | Até 3 molduras de 5 mm |
| R2-P3.22 | feito · dono | Verificação de antena; RSSI: dono |
| R2-P3.23 | feito | PWA com `file_handlers` |
| R2-P3.24 | feito | Aviso para Firefox/Safari |
| R2-P3.25 | feito | Zips reproduzíveis e fab da carrier na release |
| R2-P3.26 | feito | `links.yml` (não rodou localmente) |
| R2-P3.27 | feito | `docs/divulgacao.md` |
| R2-P3.28 | feito | Seção regulatória no README |
| R2-P3.29 | feito | IDs de terceiros em `docs/pedido-pid.md` |
| R2-P3.30 | feito | Modo alternar (também no menu do OLED) |
| R2-P3.31 | fora do escopo | Analógico com meia inclinação |
| R2-P3.32 | fora do escopo | LEDs reativos |

### Pendências entre áreas

Fechadas depois da primeira versão desta seção: menu do OLED com os ajustes novos (`menu.cpp`), env do XInput composto compilado no CI, `.elf`/`.map` atestados na release, `hardware.yml` com os scripts do HW e a placa hot-swap, `case/testes` e matriz das variantes no CI, workflow dos vídeos, `:focus-visible` no gravador, `.kicad_dru` no `REUSE.toml` e no `THIRD_PARTY_NOTICES.txt`, `.gitignore` da raiz.

- O configurador mostrar "oficial vX.Y.Z" ou "build local" comparando o `elf_sha256` com o `BUILDINFO` das releases (R2-P1.9).
- Refazer `docs/configurar/captura.png`; disparar o `videos.yml` e fazer o commit dos .webm/.gif (R2-P2.44).
- `case/fatiamento_base.json`: sai como artefato do job `fatiar` na primeira execução; conferir e fazer o commit (R2-P3.13).
- `web_mode.cpp`: `require-trusted-types-for 'script'; trusted-types 'none'` também no cabeçalho CSP (hoje só no `<meta>`).
- `case/testes/requirements.txt` com hashes (`pip-compile --generate-hashes`), como os outros locks; hoje o CI instala só com as versões fixadas.
