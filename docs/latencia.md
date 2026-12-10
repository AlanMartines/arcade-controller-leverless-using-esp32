# Latência do controle

**Nenhum número de latência foi medido ainda neste projeto.** Esta página explica o que esperar pela teoria, o que o firmware mede sozinho e como medir em casa, para publicar resultados que outras pessoas possam reproduzir.

Já existem medições independentes de placas de controle de luta, feitas com o mesmo método para todas, no [inputlag.science](https://inputlag.science/controller/results) (placas Brook, Hori, Razer, Qanba, PS360+, DualShock 4 e outras; a melhor da lista tem 1,0 ms de média). Não achamos medição independente de um leverless deste tipo. O GP2040-CE declara 0,76 ms em XInput, mas é um número do próprio projeto.

## O que esperar (teoria, não medição)

O caminho de um aperto é: contato do botão → leitura do firmware → relatório USB na fila → o host pede o relatório (polling) → sistema → jogo.

- **Polling de 1 ms.** O ESP32-S3 é USB Full-Speed, e o endpoint pede `bInterval = 1` (1000 Hz). O relatório pronto espera o próximo pedido do host: de 0 a 1 ms, uns 0,5 ms na média.
- **Pior caso de uns 2 intervalos de polling.** Se o botão fecha logo depois de o relatório anterior sair, o novo estado pode perder um pedido e esperar o seguinte. Somando a leitura e a fila, o pior caso fica perto de **2 ms a 1000 Hz**.
- **Mac.** Há relato de que o macOS com Apple Silicon limita o polling a 500 Hz ([TinyUSB #1705](https://github.com/hathach/tinyusb/issues/1705)). Aí o pior caso fica perto de **4 ms**. Isso vale para HID em geral: o modo teclado não contorna o limite.
- **Firmware.** A leitura dos 17 botões é uma única leitura de registrador. O debounce é "ansioso": o primeiro contato vale na hora. O tempo do firmware deve ser pequeno perto do polling, mas isso também precisa ser medido.
- **Depois do USB:** sistema, jogo e monitor somam muito mais que o controle. Só uma comparação na mesma bancada, com outro controle, diz algo útil.

## O que o firmware já faz para ter pouca latência

- Lê os 17 botões numa única leitura de registrador (`GPIO_IN_REG`), num laço que só faz isso e montar o relatório.
- **O laço divide o núcleo 1 com a USB.** A interrupção da USB (DWC2) é alocada no núcleo de quem inicia a USB, que é o núcleo 1, o mesmo da `loopTask` do Arduino (`CONFIG_ARDUINO_RUNNING_CORE=1`). A tarefa `usbd` da TinyUSB tem a prioridade mais alta e não tem afinidade de núcleo, então também pode rodar no 1. O laço de leitura pode ser interrompido por elas por alguns µs. O OLED e o Wi-Fi ficam no núcleo 0.
- O debounce é "ansioso": o primeiro contato vale na hora; só as trepidações dos 3 ms seguintes são ignoradas. O tempo é configurável, e há uma confirmação opcional (desligada por padrão) que lê o pino de novo ~30 µs depois, contra ruído.
- Só envia um relatório quando algo muda (menos com a medição contínua ligada, que envia sempre que o USB aceita).
- LED e display rodam fora do caminho crítico: o LED só é escrito quando a cor muda, e o OLED fica numa tarefa no outro núcleo.
- Gravar na flash pausa a leitura e a USB por alguns ms. Por isso a gravação é **adiada**: só acontece com nenhum botão apertado, 1,5 s depois da última mudança (ou na hora, com a USB suspensa, ao sair do menu e antes de reiniciar). A pior pausa medida aparece nas estatísticas (`saveStallUs`).
- Wi-Fi e Bluetooth ficam desligados durante o jogo.

## 1. Medições do próprio firmware (sem equipamento)

O firmware mede e mostra no configurador (seção de estatísticas, lida umas 16 vezes por segundo pelo relatório de feature 8, só no modo HID) e no JSON `/api/estado` da página do Wi-Fi (`laco_us`, `latencia_aperto_us`, `latencia_soltura_us`, `isr_usbd_us`, `pollings_s`, `polling_p99_us`, `gravacao_max_us`, `heap_min`, `pilha_min`, `rejeitados`):

| Medida | O que é |
|---|---|
| Intervalo do laço de leitura | Histograma em potências de 2 (log2), com p50, p99, máximo e número de amostras, mais as voltas por segundo. O máximo é o pior atraso de leitura que o firmware acrescenta |
| Leitura → conclusão USB | Tempo entre a leitura que mudou o estado e a confirmação de que o host buscou o relatório. Aperto e soltura em separado. Só com a **medição contínua** ligada (caixa no configurador) e só no modo HID. Na página do Wi-Fi não há USB, então esses campos (`latencia_aperto_us`, `latencia_soltura_us`) ficam zerados |
| ISR → tarefa USB (p50, p99) | Atraso entre a interrupção que marcou o fim da transferência e a callback na tarefa `usbd`. Mostra quanto da medida acima é espera pela tarefa, não pelo host |
| Taxa de polling | Pollings por segundo e p99 do intervalo entre duas conclusões. Com a medição contínua, cada conclusão é um polling do host. A 1000 Hz, o esperado é ~1000/s e p99 perto de 1 ms; num Mac com Apple Silicon, talvez 500/s |
| Pior pausa de gravação | O maior tempo que uma gravação na flash parou o laço (`saveStallUs`) |
| "% on time" a 60 Hz (aperto) | Calculado pelo configurador a partir da medida leitura → conclusão, como no [inputlag.science](https://inputlag.science/controller/results): a média de max(0, 1 − latência / 16 667 µs). Como o firmware só manda p50, p99 e máximo de baldes log2, a página mostra uma **faixa** (mínimo e máximo possíveis), não um número exato |
| Pilha mínima de cada tarefa (laço, USB, OLED, Wi-Fi) e heap mínimo | Para achar estouro de memória antes que ele vire travamento |
| Pulsos rejeitados | Mudanças cortadas pela confirmação do debounce (só com ela ligada) |

Como a medida é feita:
- **Casamento por número de sequência.** A TinyUSB libera o endpoint (limpa o "ocupado") *antes* de chamar a callback de relatório completo. Nessa janela, o laço pode armar o relatório seguinte, e a callback atrasada do anterior "fecharia" a medida errada, com poucos µs. Isso gerava amostras falsas no balde mais baixo e puxava o p50 para baixo. Agora cada envio aceito ganha um número, a callback conta as conclusões e só registra a amostra se o número da conclusão é o do envio medido. Os contadores zeram a cada nova montagem. Um teste no PC simula a ordem "libera → laço arma → callback velha".
- **Fim na interrupção.** O gancho `tud_event_hook_cb` da TinyUSB roda dentro da interrupção e guarda a hora do fim da transferência. A medida leitura → conclusão termina ali, e a diferença até a callback vira a métrica "ISR → tarefa USB". Pedidos de controle no EP0 na mesma janela descartam a amostra.

Limites:
- "Leitura → conclusão USB" mede o firmware e a espera pelo polling. Não mede o sistema nem o jogo.
- **Começo da amostra.** A amostra começa na primeira varredura que viu a mudança, também quando o endpoint ainda está ocupado com o relatório anterior: a espera pelo relatório em voo (em média ~0,5 ms a 1 kHz) entra na conta. Com o USB suspenso, a mudança pendente é descartada da medida. Antes disso (até a 2.1.0 e na rodada 2), a conta começava só quando o envio era aceito e o "% on time" saía otimista.
- Os percentis são o limite de cima do balde log2: o erro pode chegar a 2× para cima.
- O "% on time" do configurador é uma estimativa a partir dos baldes; para comparar com a tabela do inputlag.science, use uma bancada externa (seções 2 a 4). Uma bancada alternativa barata é um Arduino com USB Host Shield, que fecha o botão e lê o relatório USB ([metodologia do inputlag.science](https://inputlag.science/controller/methodology)).
- Nada disso foi medido numa placa ainda.

**Experimento pendente (USB no núcleo 0).** A flag que escolheria o núcleo da interrupção não chega à função pré-compilada do núcleo Arduino. A única via é iniciar a USB de uma tarefa presa ao núcleo 0 (`xTaskCreatePinnedToCore(..., 0)`), que avisa e se apaga. O experimento A/B: conferir com `esp_intr_dump` em que CPU a interrupção ficou, comparar o p99 e o máximo do intervalo do laço e a medida leitura → conclusão, e só adotar se melhorar. Ainda não foi feito: precisa da placa.

## 2. Osciloscópio ou analisador lógico

Não precisa compilar nada especial: o pino **IO47 inverte o nível** a cada relatório entregue à pilha USB ("armado"), em todo firmware (sem `delay`, sem flag de compilação). Não há pulso com atraso fixo: cada borda (subida ou descida) é um relatório. Para desligar, ponha `-1` em `kLatencyPin` (`firmware/include/pins.h`).

**Segundo pino, "lido pelo host" (opcional).** Com `kHostReadPin` num GPIO livre (sugestão: IO40, o mesmo sugerido para a UART do overlay; escolha um dos dois, ver [pinout.md](pinout.md#extras-opcionais)), o firmware inverte esse pino dentro da interrupção que marca o fim da transferência, por escrita direta no registrador. Um analisador de 24 MHz não decodifica a USB Full-Speed com segurança, mas consegue ver esse pino (resolução de ~42 ns).

1. Canal 1 no fio do botão (cai para 0 V quando aperta).
2. Canal 2 no IO47 (armado).
3. Canal 3 no pino "lido pelo host", se ligado.
4. Dispare no canal 1. O tempo até a próxima borda do canal 2 é a latência do firmware: leitura, debounce, SOCD e montagem do relatório. O tempo até a borda seguinte do canal 3 é a espera pelo polling do host.
5. O intervalo entre bordas do canal 3 é a taxa de polling real.

**Condições da bancada.** O pino "lido pelo host" só inverte no modo HID e só numa conclusão sem pedido de controle (SETUP no EP0) desde a última conclusão do gamepad: as transferências do configurador não geram bordas. Em troca, a primeira conclusão do gamepad depois de um pedido de controle também não gera borda, e o canal 3 perde uma borda de vez em quando com o configurador aberto. Para uma taxa de polling limpa, feche o configurador e qualquer outra página WebHID durante a medida.

**Na carrier v2.2**, o IO47, o IO40 e o IO39 saem na barra de pads de acesso `J9` (DNP; 1 GND, 2 IO47, 3 IO40, 4 IO39, 5 EN, 6 IO0): ligue as pontas do analisador ali, sem soldar na DevKit ([hardware/README.md](../hardware/README.md)).

Repita pelo menos 100 vezes, aperto e soltura em separado, e publique a média, o mínimo, o máximo e o desvio padrão.

## 3. Bancada aberta (proposta, ainda não montada)

Uma bancada barata, que qualquer pessoa pode repetir:

**Etapa 1: analisador lógico fx2lafw e sigrok-cli.** Os analisadores USB de 8 canais e 24 MHz baseados no Cypress FX2 custam pouco e funcionam com o firmware livre fx2lafw.

```bash
# 10 s de captura a 24 MHz: D0 no botão, D1 no IO47 (armado), D2 no pino "lido pelo host"
sigrok-cli -d fx2lafw --config samplerate=24m --channels D0,D1,D2 --time 10s -o captura.sr
# Exportar as bordas para analisar numa planilha ou num script
sigrok-cli -i captura.sr -O csv > captura.csv
```

O script que calcula a latência a partir do CSV ainda não existe no projeto.

**Etapa 2: um segundo ESP32-S3 como host USB.** O [esp-usb-latency-test](https://github.com/finger563/esp-usb-latency-test) usa um ESP32-S3 como host: ele aciona o botão por um GPIO e mede quando o relatório chega. Isso mede de ponta a ponta até o USB, sem PC.

Para publicar:
- aperto e soltura em separado;
- pelo menos 1000 amostras;
- o GP2040-CE (ou outro controle) na mesma bancada, para comparar.

Não meça "IN tokens" no barramento: isso mede o host, não o controle.

## 4. LED + câmera lenta (de ponta a ponta, com o jogo)

1. Ligue um LED com resistor de 330 Ω em paralelo com o botão (pelo 3V3), de forma que acenda quando o botão fecha.
2. Filme o LED e a tela juntos a 240 fps ou mais (muitos celulares fazem isso no modo câmera lenta).
3. Conte os quadros entre o LED acender e a reação na tela. Use um jogo ou um testador com resposta imediata.
4. Faça o mesmo, com o mesmo monitor e o mesmo jogo, com outro controle de referência (por exemplo, GP2040-CE num RP2040). Só a diferença entre os dois controles é comparável; o atraso absoluto inclui monitor e jogo.

Metodologia de referência: [Controller Input Lag — How to measure it? (WydD)](https://medium.com/@WydD/controller-input-lag-how-to-measure-it-1ebfd2c9d60).

## Teste de polling para ferramentas de terceiros

Gamepadla, Polling, evhz e a Gamepad API do navegador medem a taxa contando relatórios que **mudam**. O evdev do Linux e a Gamepad API descartam relatórios repetidos, então um controle parado parece ter taxa zero.

O **teste de polling** resolve isso. Ligue no configurador (modo HID). Enquanto ele está ligado, cada relatório troca o bit mais baixo do eixo `rz`, que não é usado. O jogo vê uma variação mínima num eixo parado. O teste vale só na memória: reiniciar desliga.

- **Linux:** `evhz` ([geefr/evhz](https://github.com/geefr/evhz)) mostra a taxa por dispositivo.
- **Windows e outros:** [Polling](https://gamepadla.itch.io/polling) ou `gamepadla-plus` ([PyPI](https://pypi.org/project/gamepadla-plus/)), que publica no banco do [Gamepadla](https://gamepadla.com/test/).
- **Navegador:** qualquer testador da Gamepad API que mostre a taxa de atualização.

Isso mede a **taxa de relatórios**, não a latência. Desligue o teste antes de jogar.

## O que não serve para medir latência

Testadores de gamepad no navegador (incluindo o teste do [configurador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/)) mostram se os botões funcionam, mas não medem o atraso de ponta a ponta. O teste de polling (acima) mede só a taxa.

## Publicar um resultado

Abra uma issue com o formulário **"Medição de latência"** no GitHub. Ele pede:
- a versão do firmware;
- o modo USB (HID, XInput, Switch ou teclado);
- o sistema operacional ou console, e se havia hub;
- o método (seção 1, 2, 3 ou 4);
- o número de amostras, a média, o mínimo, o máximo e o desvio padrão, com aperto e soltura em separado;
- fotos ou vídeo da montagem de medição.

Fontes: [TinyUSB, usbd.c](https://raw.githubusercontent.com/hathach/tinyusb/master/src/device/usbd.c) · [ESP-IDF, alocação de interrupções](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/system/intr_alloc.html) · [TinyUSB #1705](https://github.com/hathach/tinyusb/issues/1705) · [evhz](https://github.com/geefr/evhz) · [inputlag.science](https://inputlag.science/controller/results) · [On the latency of USB-connected input devices (Universidade de Regensburg, 2019)](https://hci.uni-regensburg.de/publications/on_the_latency_of_usb-connected_input_devices_2019) · [esp-usb-latency-test](https://github.com/finger563/esp-usb-latency-test) · [sigrok-cli](https://sigrok.org/wiki/Sigrok-cli)
