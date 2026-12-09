# Changelog

Formato baseado em [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/). As versões seguem [SemVer](https://semver.org/lang/pt-BR/) e valem para o firmware ([firmware/VERSION](firmware/VERSION)).

## [Não lançado]

### Adicionado
- **Mais combinações de variantes do case**: `--oled` passa a combinar com `--acrilico` e com `--duas-metades`, e `--alavanca` com `--acrilico` e `--usb-painel`. O `--variantes` gera também `acrilico_oled`, `duas_metades_oled`, `acrilico_alavanca_oled` e `usb_painel_alavanca_oled`.
  - Com acrílico, o display fica sob o acrílico inteiro. O gabarito marca a área visível na camada `MARCACAO_DISPLAY`, para recortar a arte.
  - No arcade stick com acrílico, o acrílico tem o furo do botão (30,3 / 24,3 mm), a aba apoia nele e a trava pega 1 mm de tampo + 2 mm de acrílico. O acrílico cobre os parafusos do tampo e tem o furo da haste. A placa da JLF entra 1 mm no tampo, para que tampo + acrílico acima dela não passem de 5 mm (haste comum).
  - Os ímãs e a emenda das metades desviam da placa da alavanca e do módulo do display.
- **Release mais completa**: além dos STL do case padrão (agora com os pés de TPU), um zip por variante com STL, 3MF, gabaritos (alavanca, display, DXF/SVG do acrílico), relatório e prévias. O workflow gera e verifica todas as variantes antes de publicar e grava `SHA256SUMS-case.txt`.

### Alterado
- Capturas do visualizador no README refeitas (detalhe, aberto e celular), com o seletor de versão e o display.
- `--alavanca` não combina com `--duas-metades`: o arcade stick já cabe numa mesa de 256 mm, e a alavanca e o Vewlix não deixam linha livre para a emenda. Também não combina com `--espacamento-31` nem `--lados-inclinados` (o Vewlix é fixo). O gerador para com uma mensagem clara.

### Corrigido
- O rebaixo da arruela da alavanca ficava 2 mm abaixo do lugar quando o tampo tinha acrílico.
- O `gabarito_alavanca` passa a ter o rebaixo da placa, quando há (arcade stick com acrílico).
- Uma variante recusada não deixa mais uma pasta vazia em `case/saida/variantes/`.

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
