# Guia de montagem

Este guia monta o controle com a placa de expansão de bornes, sem solda. Com a PCB carrier v2 opcional, a ligação muda: veja [wiring.md](wiring.md#com-a-pcb-carrier-v2-opcional). Ainda não tem fotos: elas entram quando a primeira unidade for montada e testada. Até lá, use o [esquema de ligação](esquema_ligacao.svg) e o [modelo 3D aberto](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/?aberto=1).

**Tempo estimado:** 2 a 3 horas de montagem, mais a impressão.
**Ferramentas:** chave de fenda pequena (bornes de 3,5 mm), alicate de crimpar terminais de aba de 2,8 mm, alicate de ponteira (para as ponteiras dos bornes), alicate de corte e desencapador, ferro de solda só para os insertos térmicos M3.

## 1. Separar as peças

Siga a [lista de peças](bom.md). Antes de imprimir o case, confira três medidas com o paquímetro, porque elas vieram de fotos e de datasheets:
- o diâmetro do corpo dos botões;
- a furação da placa de expansão;
- a posição das portas USB-C da DevKit.

## 2. Imprimir

1. Imprima primeiro a **peça de teste de encaixe** (`case/saida/teste_encaixe.stl`). Ela tem furos de 24,1, 24,3 e 24,5 mm e de 30,3 mm, e chapas de 2 e 3 mm. Veja em qual furo e em qual chapa o botão trava firme.
   Junto, imprima a **peça de teste de fixação** (`case/saida/teste_fixacao.stl` e `teste_fixacao_macho.stl`), no mesmo material do case. Nela você treina os insertos térmicos (passo 5) antes de arriscar a base, e confere os furos-guia dos parafusos, os ímãs e o furo do pé ([case/README.md](../case/README.md#antes-de-imprimir-o-tampo)).
2. Se for preciso, ajuste os parâmetros em `case/gerar_case.py` e gere de novo (`cd case && ../.venv-cad/bin/python gerar_case.py`).
3. Imprima o tampo e a base em **PETG**:
   - brim de 5 a 8 mm, com o lado maior apoiado na mesa;
   - 4 paredes;
   - 25 % de preenchimento giroide.
   
   Se a mesa da impressora for menor que a peça, veja as variantes em [case-variantes.md](case-variantes.md).
4. Imprima a **guia de luz** (`guia_luz`) em PETG natural ou transparente, com 100 % de preenchimento, e encaixe no tubo sob o tampo. Ela leva o LED da DevKit até a face de cima. A posição do LED na YD-ESP32-S3 é estimativa: confira na sua placa.
5. Coloque os **insertos térmicos M3** com o ferro de solda na **temperatura de impressão do material + ~10 °C** (PETG: ~245 °C, para uma impressão a ~235 °C). Deixe o inserto descer quase pelo próprio peso, no prumo, sem forçar, e espere esfriar antes de apertar. Treine antes na peça de teste de fixação: inserto torto ou ressalto rachado custa uma base nova.

## 3. Gravar o firmware (antes de fechar)

Grave pelo [gravador web](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/), pela porta `COM`/`UART` da DevKit (outras formas em [uso.md](uso.md#atualizar-o-firmware)). Depois ligue o cabo na porta `USB`. O LED da placa fica **azul** (modo HID); piscando devagar, ele ainda espera o PC reconhecer o controle. Testar agora, antes da fiação, evita desmontar tudo se a placa tiver defeito.

**LED apagado não quer dizer gravação falha.** Há relatos de unidades da YD-ESP32-S3 vendidas com a ponte de solda marcada **`RGB`**, perto do LED, aberta: assim o LED do GPIO48 não acende. Isso ainda não foi conferido numa placa do projeto. Antes de concluir que a gravação falhou, confira se o PC reconhece o controle (no Windows, o Gerenciador de Dispositivos mostra um controle de jogo; no Linux, `lsusb`) ou abra o [configurador](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/). Se o controle aparece e o LED não, feche a ponte `RGB` com uma gota de solda ou siga sem o LED. Na DevKitC-1 v1.1 o LED fica no GPIO38 ([pinout.md](pinout.md#extras-opcionais)).

## 4. Botões

1. Encaixe os 17 botões no tampo pelo lado de cima, até ouvir o clique das travas. A posição de cada um está no esquema: o UP de 30 mm fica embaixo, para o polegar.
2. Se um botão ficar solto, a chapa está fina demais para a trava dele. Use a medida que a peça de teste indicou.

## 5. Fiação

Siga a tabela botão → borne em [wiring.md](wiring.md).

1. Crimpe um terminal de aba de 2,8 mm em cada ponta de fio que vai ao botão.
2. **Sinal:** um fio de cada botão até o borne do GPIO dele. Na ponta do borne, crimpe uma **ponteira isolada** (0,34 mm² para AWG 22, 0,25 mm² para AWG 24). Não estanhe a ponta: a solda afrouxa sob o parafuso com o tempo ([wiring.md](wiring.md#passo-a-passo)).
3. **GND em 2 ou 3 ramos:** cada ramo passa pelo segundo terminal de um grupo de botões (direções, ação, auxiliares) e termina num borne `GND` próprio. Uma cadeia só também funciona, mas pega mais ruído. Detalhes em [wiring.md](wiring.md#contra-ruído-botões-fantasma).
4. **Trance os lances longos** (mais de ~15 cm) de sinal com o GND do mesmo ramo.
5. **Não use** os bornes IO0, IO3, IO45, IO46, IO19, IO20, RX, TX, 5V, 3.3V nem RST. São de boot, de USB ou de alimentação.
6. Opcional: **display OLED** no IO41 (SDA) e IO42 (SCL), mais 3V3 e GND. Detalhes em [wiring.md](wiring.md#display-oled-opcional).
7. Opcional: **chave de trava LOCK** entre o `IO21` e o `GND` ([wiring.md](wiring.md#extras-opcionais)).
8. Prenda os fios com abraçadeiras, longe dos parafusos e da porta USB.

## 6. Testar antes de fechar

1. Ligue o cabo na porta `USB` e abra a [página de configuração](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/). Na seção *Testar os botões*, aperte cada botão e confira se o número certo acende.
2. Teste o SOCD: segure Esquerda + Direita. A direção tem que ficar neutra (padrão de fábrica).
3. Teste um atalho: segure Select + Start. O LED da placa fica **branco**. As outras cores estão em [uso.md](uso.md#led-de-status).
4. **Teste de fantasma:** abra a telemetria, esfregue os feixes de fio por 30 s e encoste uma fonte chaveada (carregador de celular) no case por 1 minuto, sem apertar nada. Nenhum contador de apertos pode subir. Ver [wiring.md](wiring.md#contra-ruído-botões-fantasma).
5. **Autoteste de curtos:** rode pelo menu do OLED ou pelo configurador. Nenhum par pode aparecer.

Se um botão não responde, confira o borne e o GND em cadeia. Se dois botões respondem trocados, corrija a fiação ou use o remapeamento da página. Mais casos em [problemas.md](problemas.md).

## 7. Fechar

1. Prenda a placa de expansão nos suportes da base com 4 parafusos M2 × 6.
2. Passe o cabo USB-C pela abertura da parede.
3. Feche o tampo com os parafusos M3, apertando em cruz e sem forçar o inserto.
4. Ponha os pés antiderrapantes e, se quiser, o lastro: chapas de aço de **5 mm**, uma por moldura do fundo (as molduras têm 5,5 mm de altura). No leverless padrão são duas, de até 89 × 69 mm e 39,2 × 50,2 mm; no arcade stick, 89 × 69 mm e **33,9 × 39 mm**. Outras variantes mudam as medidas: veja a [lista de peças](bom.md#5-opcionais) e o bloco `lastro` do `relatorio.json` da sua variante.
5. No arcade stick, o gate da alavanca se troca pelo alçapão do fundo (4 parafusos M3 × 6), sem abrir o tampo.
6. Depois das primeiras horas de uso, abra e **reaperte os parafusos dos bornes**: os fios se acomodam.

## 8. Escolher o modo

Segure um botão ao ligar o cabo:
- **B3:** HID, para PC e para configurar;
- **B2:** XInput, para jogos de PC que esperam um controle de Xbox;
- **B1:** Nintendo Switch;
- **R2:** teclado.

Os outros ajustes (atalhos, trava, menu do OLED, Wi-Fi) estão no [manual de uso](uso.md). Para torneio, veja [torneio.md](torneio.md).
