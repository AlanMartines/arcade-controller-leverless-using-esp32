# Pedido de PID à Espressif

Hoje o modo HID usa o ID **303A:1001**. É o mesmo ID do USB-Serial/JTAG da ROM do ESP32-S3. Isso confunde o sistema (que pode guardar o descritor errado em cache), impede uma regra udev só para o controle e é pré-requisito para entrar no banco de controles do SDL e para o SInput.

A Espressif dá PIDs gratuitos sob o VID dela (0x303A) para projetos com chip Espressif que usam a USB OTG. O pedido é por **formulário de issue** no repositório [espressif/usb-pids](https://github.com/espressif/usb-pids) (não por pull request).

**Quem envia:** o dono do repositório. O texto abaixo está pronto; só falta o campo do nome.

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
The default HID mode is a composite HID device built with TinyUSB: one gamepad report plus
vendor feature reports (report IDs 2-8) used by a WebHID configuration page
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
