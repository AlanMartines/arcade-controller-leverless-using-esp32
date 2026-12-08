# Guia de montagem

Este guia monta o controle com a placa de expansão de bornes, sem solda. Ainda não tem fotos: elas entram quando a primeira unidade for montada e testada. Até lá, use o [esquema de ligação](esquema_ligacao.svg) e o [modelo 3D aberto](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/?aberto=1).

**Tempo estimado:** 2 a 3 horas de montagem, mais a impressão.
**Ferramentas:** chave de fenda pequena (bornes de 3,5 mm), alicate de crimpar terminais de aba de 2,8 mm, alicate de corte e desencapador, ferro de solda só para os insertos térmicos M3.

## 1. Separar as peças

Siga a [lista de peças](bom.md). Antes de imprimir o case, confira três medidas com o paquímetro, porque elas vieram de fotos e de datasheets:
- o diâmetro do corpo dos botões;
- a furação da placa de expansão;
- a posição das portas USB-C da DevKit.

## 2. Imprimir

1. Imprima primeiro a **peça de teste de encaixe** (`case/saida/teste_encaixe.stl`). Ela tem furos de 24,1, 24,3 e 24,5 mm e de 30,3 mm, e chapas de 2 e 3 mm. Veja em qual furo e em qual chapa o botão trava firme.
2. Se for preciso, ajuste os parâmetros em `case/gerar_case.py` e gere de novo com `python3 case/gerar_case.py`.
3. Imprima o tampo e a base em **PETG**:
   - brim de 5 a 8 mm, com o lado maior apoiado na mesa;
   - 4 paredes;
   - 25 % de preenchimento giroide.
   
   Se a mesa da impressora for menor que a peça, veja as variantes em [case-variantes.md](case-variantes.md).
4. Coloque os **insertos térmicos M3** com o ferro de solda a ~220 °C. Empurre devagar e no prumo, e deixe esfriar antes de apertar.

## 3. Gravar o firmware (antes de fechar)

Grave pelo [gravador web](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/), pela porta `COM`/`UART` da DevKit. Depois ligue o cabo na porta `USB`. O LED da placa fica **azul** (modo HID). Testar agora, antes da fiação, evita desmontar tudo se a placa tiver defeito.

## 4. Botões

1. Encaixe os 17 botões no tampo pelo lado de cima, até ouvir o clique das travas. A posição de cada um está no esquema: o UP de 30 mm fica embaixo, para o polegar.
2. Se um botão ficar solto, a chapa está fina demais para a trava dele. Use a medida que a peça de teste indicou.

## 5. Fiação

Siga a tabela botão → borne em [wiring.md](wiring.md).

1. Crimpe um terminal de aba de 2,8 mm em cada ponta de fio que vai ao botão.
2. **Sinal:** um fio de cada botão até o borne do GPIO dele.
3. **GND em cadeia:** um fio passa pelo segundo terminal de todos os botões, na ordem de [wiring.md](wiring.md), e termina num borne GND.
4. **Não use** os bornes IO0, IO3, IO45, IO46, IO19, IO20, RX, TX, 5V, 3.3V nem RST. São de boot, de USB ou de alimentação.
5. Opcionais:
   - **OLED** no IO41 (SDA) e IO42 (SCL), mais 3V3 e GND;
   - **fita WS2812** no IO21, mais 5V e GND.
   
   Detalhes em [pinout.md](pinout.md).
6. Prenda os fios com abraçadeiras, longe dos parafusos.

## 6. Testar antes de fechar

1. Ligue o cabo na porta `USB` e abra a [página de configuração](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/). Na seção *Testar os botões*, aperte cada botão e confira se o número certo acende.
2. Teste o SOCD: segure Esquerda + Direita. A direção tem que ficar neutra (padrão de fábrica).
3. Teste um atalho: segure Select + Start. O LED da placa fica **branco**.

Se um botão não responde, confira o borne e o GND em cadeia. Se dois botões respondem trocados, corrija a fiação ou use o remapeamento da página.

## 7. Fechar

1. Prenda a placa de expansão nos suportes da base com 4 parafusos M2 × 6.
2. Passe o cabo USB-C pela abertura da parede.
3. Feche o tampo com os parafusos M3, apertando em cruz e sem forçar o inserto.
4. Ponha os pés antiderrapantes e, se quiser, o lastro. Veja em [case-variantes.md](case-variantes.md).

## 8. Escolher o modo

Segure um botão ao ligar o cabo:
- **B3:** HID, para PC e para configurar;
- **B2:** XInput, para jogos de PC que esperam um controle de Xbox;
- **B1:** Nintendo Switch.

Os outros ajustes estão no [README](../README.md#configuração).
