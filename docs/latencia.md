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

- Lê os 17 botões numa única leitura de registrador (`GPIO_IN_REG`), numa tarefa própria, sem dividir o laço com a pilha USB.
- O debounce é "ansioso": o primeiro contato vale na hora; só as trepidações dos 3 ms seguintes são ignoradas. O tempo é configurável, e há uma confirmação opcional (desligada por padrão) que lê o pino de novo ~30 µs depois, contra ruído.
- Só envia um relatório quando algo muda (menos com a medição contínua ligada, que envia sempre que o USB aceita).
- LED e display rodam fora do caminho crítico: o LED só é escrito quando a cor muda, e o OLED fica numa tarefa no outro núcleo.
- Gravar na flash só acontece quando a camada de atalhos fecha, quando o menu fecha ou quando a página manda salvar.
- Wi-Fi e Bluetooth ficam desligados durante o jogo.

## 1. Medições do próprio firmware (sem equipamento)

O firmware mede e mostra no configurador (seção de estatísticas, lida umas 16 vezes por segundo pelo relatório de feature 8, só no modo HID) e no JSON `/api/estado` da página do Wi-Fi (`laco_us`, `heap_min`, `pilha_min`, `rejeitados`):

| Medida | O que é |
|---|---|
| Intervalo do laço de leitura | Histograma em potências de 2 (log2), com p50, p99, máximo e número de amostras, mais as voltas por segundo. O máximo é o pior atraso de leitura que o firmware acrescenta |
| Leitura → conclusão USB | Tempo entre a leitura que mudou o estado e a confirmação de que o host buscou o relatório. Aperto e soltura em separado. Só com a **medição contínua** ligada (caixa no configurador) e só no modo HID. Na página do Wi-Fi não há USB, então esses campos (`latencia_aperto_us`, `latencia_soltura_us`) ficam zerados |
| Pilha mínima de cada tarefa (laço, USB, OLED, Wi-Fi) e heap mínimo | Para achar estouro de memória antes que ele vire travamento |
| Pulsos rejeitados | Mudanças cortadas pela confirmação do debounce (só com ela ligada) |

Limites:
- "Leitura → conclusão USB" mede o firmware e a espera pelo polling. Não mede o sistema nem o jogo.
- O fim da medida é a callback de relatório completo da TinyUSB, que roda na tarefa `usbd`, não na interrupção. O número inclui o atraso até essa tarefa rodar (ela tem a prioridade mais alta, mas não é zero).
- Os percentis são o limite de cima do balde log2: o erro pode chegar a 2× para cima.
- A taxa de polling do host não é calculada nem mostrada.

## 2. Osciloscópio ou analisador lógico

Não precisa compilar nada especial: o pino **IO47 inverte o nível** a cada relatório entregue à pilha USB, em todo firmware (sem `delay`, sem flag de compilação). Não há pulso com atraso fixo: cada borda (subida ou descida) é um relatório. Para desligar, ponha `-1` em `kLatencyPin` (`firmware/include/pins.h`).

1. Canal 1 no fio do botão (cai para 0 V quando aperta).
2. Canal 2 no IO47.
3. Dispare no canal 1. O tempo até a próxima borda do canal 2 é a latência do firmware: leitura, debounce, SOCD e montagem do relatório.
4. Para incluir o USB, some o tempo até o host buscar o relatório (até 1 ms a 1000 Hz), ou use a bancada da seção 3.

Repita pelo menos 100 vezes, aperto e soltura em separado, e publique a média, o mínimo, o máximo e o desvio padrão.

## 3. Bancada aberta (proposta, ainda não montada)

Uma bancada barata, que qualquer pessoa pode repetir:

**Etapa 1: analisador lógico fx2lafw e sigrok-cli.** Os analisadores USB de 8 canais e 24 MHz baseados no Cypress FX2 custam pouco e funcionam com o firmware livre fx2lafw.

```bash
# 10 s de captura a 24 MHz: D0 no botão, D1 no IO47
sigrok-cli -d fx2lafw --config samplerate=24m --channels D0,D1 --time 10s -o captura.sr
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

## O que não serve para medir latência

Testadores de gamepad no navegador (incluindo o teste do [configurador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/)) mostram se os botões funcionam, mas não medem o atraso de ponta a ponta.

## Publicar um resultado

Abra uma issue com o formulário **"Medição de latência"** no GitHub. Ele pede:
- a versão do firmware;
- o modo USB (HID, XInput, Switch ou teclado);
- o sistema operacional ou console, e se havia hub;
- o método (seção 1, 2, 3 ou 4);
- o número de amostras, a média, o mínimo, o máximo e o desvio padrão, com aperto e soltura em separado;
- fotos ou vídeo da montagem de medição.

Fontes: [inputlag.science](https://inputlag.science/controller/results) · [On the latency of USB-connected input devices (Universidade de Regensburg, 2019)](https://hci.uni-regensburg.de/publications/on_the_latency_of_usb-connected_input_devices_2019) · [esp-usb-latency-test](https://github.com/finger563/esp-usb-latency-test) · [sigrok-cli](https://sigrok.org/wiki/Sigrok-cli)
