# Medir a latência do controle

Nenhum número de latência foi medido ainda neste projeto. Esta página explica como medir em casa, para publicar resultados que outras pessoas possam reproduzir.

A pesquisa ([pesquisa-melhorias.md](pesquisa-melhorias.md)) não achou medições independentes de leverless (GP2040-CE, Hit Box, Brook, Snack Box). O GP2040-CE declara 0,76 ms em XInput, mas é um número do próprio projeto.

## O que o firmware já faz para ter pouca latência

- Lê os 17 botões numa única leitura de registrador (`GPIO_IN_REG`), a cada volta do `loop()`.
- O debounce é "ansioso": o primeiro contato vale na hora, e só as trepidações dos 3 ms seguintes são ignoradas.
- Só envia um relatório quando algo muda. O endpoint USB pede polling a cada 1 ms (`bInterval = 1`).
- LEDs e display rodam fora do caminho crítico: a fita WS2812 é transmitida pelo RMT em segundo plano, e o OLED fica numa tarefa no outro núcleo.
- Gravar na flash (atalhos, página web) só acontece quando a camada de atalhos fecha ou quando a página manda salvar.
- Wi-Fi e Bluetooth ficam desligados.

Limites conhecidos:
- **USB Full-Speed:** o ESP32-S3 é Full-Speed (12 Mbit/s), e o menor intervalo de polling é 1 ms. Na média, isso soma uns 0,5 ms entre o botão e o host.
- **Host:** o sistema operacional pode limitar o polling. Há relato de 500 Hz em Mac com Apple Silicon ([TinyUSB #1705](https://github.com/hathach/tinyusb/issues/1705)).

## 1. Estatística do loop (sem equipamento)

Compile com a flag de medição:

```bash
cd firmware
PLATFORMIO_BUILD_FLAGS="-D MEDIR_LATENCIA" pio run -e esp32s3 -t upload
pio device monitor
```

A cada 5 s o log da porta `UART` mostra quantas voltas o loop deu por segundo e o maior intervalo entre duas voltas. O maior intervalo é o pior atraso de leitura que o firmware acrescenta.

## 2. Osciloscópio ou analisador lógico (mais preciso)

Com `MEDIR_LATENCIA`, o pino **IO47** dá um pulso de 100 µs sempre que um relatório com mudança é entregue à pilha USB.

1. Canal 1 no fio do botão (cai para 0 V quando aperta).
2. Canal 2 no IO47.
3. Dispare no canal 1. O tempo até o pulso do canal 2 é a latência do firmware: leitura, debounce, SOCD e montagem do relatório.
4. Para incluir o USB, use um analisador USB, ou some até 1 ms do polling (na média, 0,5 ms).

Repita pelo menos 100 vezes e publique a média, o mínimo, o máximo e o desvio padrão.

## 3. LED + câmera lenta (de ponta a ponta, com o jogo)

1. Ligue um LED com resistor de 330 Ω em paralelo com o botão (pelo 3V3), de forma que acenda quando o botão fecha. Ou use a fita WS2812, que acende o LED do botão apertado; ela acrescenta até uns 0,6 ms.
2. Filme o LED e a tela juntos a 240 fps ou mais (muitos celulares fazem isso no modo câmera lenta).
3. Conte os quadros entre o LED acender e a reação na tela. Use um jogo ou um testador com resposta imediata.
4. Faça o mesmo, com o mesmo monitor e o mesmo jogo, com outro controle de referência (por exemplo, GP2040-CE num RP2040). Só a diferença entre os dois controles é comparável; o atraso absoluto inclui monitor e jogo.

Metodologia de referência: [Controller Input Lag — How to measure it? (WydD)](https://medium.com/@WydD/controller-input-lag-how-to-measure-it-1ebfd2c9d60).

## O que não serve para medir latência

Testadores de gamepad no navegador (incluindo o teste em [configurar](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/)) mostram se os botões funcionam, mas não medem o atraso de ponta a ponta.

## Publicar um resultado

Abra uma issue com:
- a versão do firmware;
- o modo USB (HID, XInput ou Switch);
- o sistema operacional;
- o método usado (seção 2 ou 3);
- o número de amostras, a média, o mínimo, o máximo e o desvio padrão;
- fotos ou um vídeo da montagem de medição.
