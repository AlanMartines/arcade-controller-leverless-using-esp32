# Pedido de PID (Espressif e pid.codes)

Hoje o modo HID usa o ID **303A:1001**. É o mesmo ID do USB-Serial/JTAG da ROM do ESP32-S3. Isso confunde o sistema (que pode guardar o descritor errado em cache), impede uma regra udev só para o controle e é pré-requisito para entrar no banco de controles do SDL e para o SInput.

A Espressif dá PIDs gratuitos sob o VID dela (0x303A) para projetos com chip Espressif que usam a USB OTG. O pedido é por **formulário de issue** no repositório [espressif/usb-pids](https://github.com/espressif/usb-pids) (não por pull request).

**Status (dezembro de 2026): preparado, ainda não enviado.** Nenhum dos dois pedidos (Espressif e pid.codes) foi feito. **Quem envia:** o dono do repositório. O texto abaixo está pronto; só falta o campo do nome. Esta página é a única referência do status: quando um pedido for enviado, atualize esta linha com o link da issue ou do PR.

## Como enviar

1. Abra <https://github.com/espressif/usb-pids/issues/new?template=pid-request.yml>.
2. Preencha cada campo com o texto da seção abaixo.
3. Um robô comenta em poucos minutos. Se ele pedir mudança, edite a issue.
4. Quando um mantenedor aprovar, os PIDs aparecem num comentário.
5. Depois: troque `kPidHid` em `firmware/src/usb_saida.h` (e crie um `kPidTeclado` para o modo teclado, se vier o segundo PID), a regra udev em [uso.md](uso.md#configurar-pelo-navegador-webhid) e a tabela de [compatibilidade.md](compatibilidade.md). Registre no CHANGELOG: a troca de PID faz o sistema ver um dispositivo novo.

## Texto do formulário

**Title:** `PID request: Leverless ESP32-S3 open-source fight controller`

**What hardware will use the PID?**
`A third-party, non-Espressif (dev-)board`

**Company or maker name:**
`<seu nome ou apelido público; por exemplo, o usuário do GitHub>`

**Product name(s):**
```
Leverless ESP32-S3 fight controller (HID gamepad + configuration)
Leverless ESP32-S3 fight controller (keyboard mode)
```

**Chip:**
`ESP32-S3`

**Device description:**
```
Open-source fight game controller (leverless/"hitbox" style, or arcade stick with a lever),
built on an ESP32-S3 devkit (YD-ESP32-S3 clone) plugged into a screw-terminal breakout board.
17 buttons, wired USB only (no Bluetooth). Firmware, PCB and 3D-printed case are open source:
https://github.com/AlanMartines/arcade-controller-leverless-using-esp32
```

**Why do you need a custom PID?**
```
The default HID mode is a composite HID device built with TinyUSB: one gamepad input report
(report ID 1) plus vendor feature reports (report IDs 2-11, and the PS3 feature report 0)
used by a WebHID configuration page
(https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/).
Right now it reports 303A:1001, which is the PID of the ESP32-S3 ROM USB-Serial/JTAG.
That is wrong and causes problems:
- hosts may cache a descriptor for 303A:1001 that belongs to the ROM device;
- the Linux udev rule needed for WebHID cannot target the controller alone;
- we want to submit a mapping to SDL_GameControllerDB, which keys on VID:PID.

The second PID is for the optional USB keyboard mode (6KRO boot keyboard), which uses a
different report descriptor; a separate PID avoids Windows reusing a cached descriptor
when the user switches modes.

The XInput and Nintendo Switch modes keep their own IDs and are not part of this request.
```

**Website or URL:**
`https://github.com/AlanMartines/arcade-controller-leverless-using-esp32`

**Confirmation:** marque as duas caixas.

## Observações

- Hoje o modo teclado usa o mesmo ID do HID (303A:1001), com outro número de série (termina em `K`), para o Windows não reaproveitar o descritor do gamepad. O segundo PID resolve isso de vez. Se preferir pedir só um, apague a segunda linha do nome do produto e o último parágrafo do motivo.
- O PID não é um selo da Espressif. Não use o pedido como propaganda.
- Não troque o VID dos modos XInput (045E:028E) e Switch (0F0D:0092): o Windows e o Switch só aceitam controles que conhecem.

## PID pelo pid.codes (VID 1209)

O PID da Espressif resolve o HID e o teclado, mas não serve para um modo XInput próprio. O driver `xpad` do Linux só liga interfaces XInput (classe FF/5D/01) de VIDs que estão na lista `XPAD_XBOX360_VENDOR` dele. 0x303A (Espressif) não está; 0x1209 (pid.codes) está, ao lado do 0x045E da Microsoft. Com um PID 303A, um XInput composto (XInput + interface do configurador, modo 10 de [compatibilidade.md](compatibilidade.md#modos-usb)) funcionaria no Windows, mas ficaria sem driver no Linux, no Steam Deck e no MiSTer.

**Plano:**
- **303A:xxxx** (Espressif, pedido acima): HID e teclado.
- **1209:xxxx** (pid.codes): XInput composto. O Windows guarda a resposta do descritor 0xEE por VID:PID:versão (`UsbFlags\vvvvpppprrrr\osvc`), então o composto precisa de uma identidade própria, que não seja a do controle de Xbox 360.
- **045E:028E** continua sendo o padrão do modo XInput simples, que é o que os jogos e os adaptadores conhecem.

O projeto se qualifica: repositório público, código sob MIT e hardware sob CERN-OHL-P. A alternativa mais lenta seria mandar ao kernel um patch com `XPAD_XBOX360_VENDOR(0x303a)`.

### Como enviar (dono do repositório)

O pedido é um **pull request** no repositório [pidcodes/pidcodes.github.com](https://github.com/pidcodes/pidcodes.github.com), seguindo o [how-to](https://pid.codes/howto/):

1. Faça um fork e crie `org/<seu-apelido>/index.md` (sem espaços no nome da pasta), com `layout: org`, `title:` (seu nome público) e `site:` no cabeçalho, e uma frase sobre você.
2. Escolha um PID livre na [lista](https://pid.codes/1209/). Os blocos 0xxx e 1xxx são reservados. Crie a pasta `1209/<PID>/` com o `index.md` abaixo.
3. Abra o PR. Os mantenedores conferem a licença: o repositório precisa ter o arquivo LICENSE, e hardware e software precisam de licença aberta reconhecida (aqui, CERN-OHL-P e MIT).

Texto sugerido para `1209/<PID>/index.md`:

```markdown
---
layout: pid
title: Leverless ESP32-S3 fight controller
owner: <seu-apelido>
license: MIT AND CERN-OHL-P-2.0
site: https://github.com/AlanMartines/arcade-controller-leverless-using-esp32
source: https://github.com/AlanMartines/arcade-controller-leverless-using-esp32
---
Open-source fight game controller (leverless or arcade stick) built on an ESP32-S3.
This PID identifies the composite XInput mode (XInput interface + vendor HID
configuration interface), so the Linux xpad driver binds it and Windows caches
its MS OS descriptor separately from the plain Xbox 360 identity.
```

Depois que o PR for aceito: ponha o PID no descritor do modo composto (`firmware/include/descritores.h`), na tabela de [compatibilidade.md](compatibilidade.md#modos-usb) e no CHANGELOG.

## IDs de terceiros

Alguns modos usam o VID:PID de outra empresa, porque o console ou o sistema só aceita os controles que conhece:

| Modo | VID:PID | De quem | Por quê |
|---|---|---|---|
| XInput | 045E:028E | Microsoft (controle de Xbox 360) | O driver XInput do Windows e o `xpad` reconhecem sem instalar nada |
| Nintendo Switch | 0F0D:0092 | HORI (HORIPAD com fio) | O Switch só aceita controles com fio que conhece |
| Astro City Mini | 0CA3:0027 | SEGA | O mini console só aceita o próprio controle |
| Egret II Mini | 0AE4:0702 | TAITO | Idem |
| NEOGEO mini | 20BC:5500 | SNK | Idem |
| Mega Drive Mini | 0CA3:0024 | SEGA | Idem |
| PC Engine mini | 0F0D:0138 | HORI (para a Konami) | Idem |
| PlayStation Classic | 054C:0CDA | Sony | Idem |

Regras do projeto:
- **O ID próprio é o padrão.** O controle sai de fábrica no modo HID, com o ID da Espressif (e, quando houver, o PID próprio).
- **IDs de terceiros só em modos que o usuário escolhe**, para usar o controle num console ou sistema que exige aquele ID. Nenhum modo troca de identidade sozinho.
- **O PID do pid.codes só nos modos próprios** (o XInput composto). Nunca num modo que imita outra empresa.
- **Nada que sugira afiliação.** O nome do produto, as páginas e a documentação não dizem que o controle é da Microsoft, da HORI, da SEGA, da TAITO, da SNK ou da Sony, nem aprovado por elas. Os nomes aparecem só para dizer com o que o modo é compatível.
- **Sem autenticação copiada.** O projeto não usa chaves nem certificados extraídos de controles originais (ver [torneio.md](torneio.md#ps4ps5-e-conversores)).

Fontes: [USB-IF, Getting a Vendor ID](https://www.usb.org/getting-vendor-id) · [pid.codes, how-to](https://pid.codes/howto/) · [xpad.c](https://github.com/torvalds/linux/blob/master/drivers/input/joystick/xpad.c)
