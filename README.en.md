# Leverless Arcade Controller — ESP32-S3

[Português](README.md) · **English**

This is a short English summary. The full documentation is in Brazilian Portuguese; issues and pull requests in English are welcome.

> **Status (December 2026): not tested on hardware.**
> The firmware builds and its logic has host-side tests (with sanitizers and coverage in CI), but **nobody has assembled the board yet**. XInput, Switch, keyboard mode, OLED, Wi-Fi, browser flashing and latency are untested on real hardware, and the case has not been printed. See the [compatibility matrix](docs/compatibilidade.md) (in Portuguese) and its hardware test plan.

**[3D model](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/)** · **[Flash from the browser](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/)** · **[Configure (WebHID)](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/)**

## What it is

An open fight-game controller built on an **ESP32-S3** devkit, which has native USB. Firmware, PCB and 3D-printed case are all generated from code.

- **USB modes** (hold a button while plugging in, GP2040-CE convention): HID/DirectInput (`B3`, default), XInput (`B2`), Nintendo Switch (`B1`, as a HORIPAD) and keyboard (`R2`, GP2040-CE key map). 1000 Hz polling.
- **SOCD cleaning:** Neutral (default), Up priority, Last wins, First wins, Bypass. Each tournament allows different modes: see the [per-event table](docs/torneio.md).
- **4 profiles** with SOCD, D-pad/analog mode, 1:1 remapping and 4-way mode. Orientation (rotation and mirror, 8 options) is global.
- **Tournament lock:** blocks Select/Start/Home, disables hotkeys and every boot combo except the USB mode ones, and makes the config pages refuse to unlock, reboot, change the USB mode, enter the bootloader or reset to defaults. Hold `S1`+`S2`+`A1` for 2 s to unlock (the only way).
- **Configuration** over the USB cable (WebHID, Chrome/Edge), over the controller's own Wi-Fi page (any phone, no app), or with the optional OLED menu.
- **Firmware update over the native USB port** from the WebHID page, confirmed on the controller (hold Start for 2 s).
- **Safe mode** after 3 crashes in a row, watchdog, and on-device latency histograms.
- **No turbo, no macros**, by design.
- Minimal dependencies: only the Arduino core plus native ESP-IDF and TinyUSB APIs.

## Two versions

| | Leverless (default) | Arcade stick |
|---|---|---|
| Directions | 4 buttons | Sanwa JLF-TP-8YT lever |
| Action buttons | 8, Hitbox layout | 8 × 30 mm, Vewlix layout |
| Case | `gerar_case.py` | `gerar_case.py --alavanca` |

Same board, same firmware, same wiring: the lever harness goes to the four direction terminals (IO4–IO7).

The optional carrier PCB v2 in [hardware/](hardware/) (never fabricated) takes a DevKitC-1 or a YD-ESP32-S3 and has screw terminals, ESD protection, its own USB-C and a JST NH lever connector. Its case is `gerar_case.py --carrier-v2`.

## Build it

1. **Parts:** [docs/bom.md](docs/bom.md). A YD-ESP32-S3 devkit (8 MB flash or more) on a screw-terminal breakout board: no soldering, no custom PCB needed.
2. **Case:** `cd case && ../.venv-cad/bin/python gerar_case.py` (CadQuery). Print the `teste_encaixe` fit test first. Variants: [docs/case-variantes.md](docs/case-variantes.md).
3. **Wiring:** one wire per button to its GPIO terminal, ground in 2–3 branches. Pin map: [docs/pinout.md](docs/pinout.md), wiring: [docs/wiring.md](docs/wiring.md).
4. **Assembly guide:** [docs/montagem.md](docs/montagem.md).

## Flash it

- **Browser:** open the [web flasher](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/) in Chrome or Edge (also Firefox 151+, and Chrome on Android with an OTG cable), connect the devkit's `UART`/`COM` port and click *Connect*. It writes the parts separately and keeps your settings.
- **PlatformIO:** `cd firmware && pio run -e esp32s3 -t upload`.
- **Arduino IDE:** sketches in [firmware/arduino/](firmware/arduino/) (board package esp32 4.0.0, USB Mode "USB-OTG (TinyUSB)").
- Then plug the cable into the devkit's native `USB` port.

## Configure it

- **Cable (WebHID):** [configuration page](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/), HID mode only. Linux needs a udev rule (see [docs/uso.md](docs/uso.md#configurar-pelo-navegador-webhid)).
- **Wi-Fi:** hold `S2` while plugging in, join `Leverless-XXXX` and open http://192.168.4.1. With an OLED, the password is random and shown on screen; without one it is `leverless` and the page forces you to change it first.
- **Hotkeys:** hold `S1`+`S2` and press a direction (SOCD), `B1`–`B4` (profile), `R1` (D-pad mode) or `A1` (lock).
- User manual (Portuguese): [docs/uso.md](docs/uso.md).

## Links

- [Tournament rules and SOCD](docs/torneio.md) · [Latency](docs/latencia.md) · [Changelog](CHANGELOG.md) · [Contributing](CONTRIBUTING.md) · [Security](SECURITY.md)

## License

Code under **MIT**, hardware and case under **CERN-OHL-P-2.0**, documentation and images under **CC BY 4.0**. Third-party files keep their own licenses. Details in the [README](README.md#licença) and [REUSE.toml](REUSE.toml).
