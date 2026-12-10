# Leverless Arcade Controller — ESP32-S3

[Português](README.md) · **English** · [Español](README.es.md)

This is a short English summary. The full documentation is in Brazilian Portuguese; issues and pull requests in English are welcome.

> **Status (December 2026): not tested on hardware.**
> The firmware builds and its logic has host-side tests (with sanitizers and coverage in CI), but **nobody has assembled the board yet**. XInput, Switch, keyboard mode, OLED, Wi-Fi, browser flashing and latency are untested on real hardware, and the case has not been printed. See the [compatibility matrix](docs/compatibilidade.md) (in Portuguese) and its hardware test plan.
>
> The docs describe the firmware on `main` (2.1.0 plus unreleased changes). The web flasher may still serve an older build (protocol 3); with it, the configurator opens read-only (status and button test) and asks you to update.

**[Project site](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/)** · **[3D model](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/visualizador/)** · **[Flash from the browser](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/)** · **[Configure (WebHID)](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/)**

## What it is

An open fight-game controller built on an **ESP32-S3** devkit, which has native USB. Firmware, PCB and 3D-printed case are all generated from code.

Everything below builds and has host-side tests, but **none of it has been tested on a board or a console**.

- **USB modes** (hold a button while plugging in, GP2040-CE convention): HID/DirectInput (`B3`, default; answers the PS3 request that enables the PS button), XInput (`B2`; shows the player number P1–P4; optional full 4-interface descriptor for adapters), Nintendo Switch (`B1`, as a HORIPAD) and keyboard (`R2`, GP2040-CE key map). 1000 Hz polling.
- **Retro mini consoles** (Astro City Mini, Egret II Mini, NEOGEO Mini, Mega Drive Mini, PC Engine Mini, PlayStation Classic), with reports checked against GP2040-CE. Selected from the configurator, the OLED menu or the Wi-Fi page (no boot combo).
- **SOCD cleaning:** Neutral (default), Up priority, Last wins, First wins, Bypass. Each tournament allows different modes: see the [per-event table](docs/torneio.md).
- **4 profiles** with a name, SOCD, D-pad/analog mode, 1:1 remapping, 4-way mode and a **target game** (SF6, Tekken 8, 2XKO, Fatal Fury...). Profiles can be disabled. Orientation (rotation and mirror, 8 options) is global.
- **Tournament lock:** blocks Select/Start/Home, disables hotkeys, and makes the config pages refuse to unlock, reboot, change the USB mode, enter the bootloader or reset to defaults. With the lock on, USB-mode boot combos must be held for 1.5 s. Hold `S1`+`S2`+`A1` for 2 s to unlock, or use the **optional physical lock switch** (IO21), which overrides the hotkey.
- **Conformity checker** (warnings only): duplicated directions or attacks, 4-way mode, SOCD outside the target game's rule, toggle buttons.
- **State without a display:** the LED blinks the SOCD mode (in the USB-mode color) and the profile number (in white) at power-up, when locking and after hotkey changes; hold `S1`+`A1` for 2 s to repeat it, even when locked. Optional buzzer, muted when locked.
- **Robustness:** deferred config saves (never mid-input), A/B config copy restored if NVS is wiped, periodic pull-up re-apply, stuck-input warning, crash (core dump) summary in the configurator, build id (`git describe`) and `elf_sha256` shown in the log, the configurator, the Wi-Fi page and the OLED *About* screen.
- **Configuration** over the USB cable (WebHID, Chrome/Edge, Portuguese or English, installable as a PWA, with per-game presets), over the controller's own Wi-Fi page (any phone, no app), or with the optional OLED menu (it has target game, enabled profiles, clearing toggle, Wi-Fi disabled, full XInput, the short self-test and *About*; profile name, USB name and the toggle buttons are edited only in the configurator or on the Wi-Fi page).
- **Firmware update over the native USB port** from the WebHID page, confirmed on the controller (hold Start for 2 s).
- **Safe mode** after 3 crashes in a row, watchdog, on-device latency histograms, real polling-rate measurement and a RAM-only polling test mode for tools like Gamepadla.
- **Browser extras:** an [input overlay](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/overlay/) for OBS (WebHID, Gamepad API or a wired UART for console players) and an [execution trainer](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/treino/) using firmware timestamps (read-only).
- **Wi-Fi** only in config mode, with reduced TX power; can be disabled entirely.
- **No turbo, no macros**, by design. A per-button *toggle* mode exists for accessibility: off by default, flagged by the checker and ignored with the lock on.
- Minimal dependencies: only the Arduino core plus native ESP-IDF and TinyUSB APIs.

## Two versions

| | Leverless (default) | Arcade stick |
|---|---|---|
| Directions | 4 buttons | Sanwa JLF-TP-8YT lever |
| Action buttons | 8, Hitbox layout | 8 × 30 mm, Vewlix layout |
| Case | `gerar_case.py` | `gerar_case.py --alavanca` |

Same board, same firmware, same wiring: the lever harness goes to the four direction terminals (IO4–IO7).

The optional carrier PCB v2.2 in [hardware/](hardware/) (never fabricated) takes a DevKitC-1 or a YD-ESP32-S3 and has screw terminals, ESD protection, its own USB-C with TVS on VBUS, a JST NH lever connector and optional connectors for a lock switch (IO21), a Brook 20-pin harness, 3.5 mm assistive jacks on the front edge (they line up with an opening in the case) and test pads (IO47, IO40, IO39, EN, IO0). Its case is `gerar_case.py --carrier-v2`.

## Build it

1. **Parts:** [docs/bom.md](docs/bom.md). A YD-ESP32-S3 devkit (8 MB flash or more) on a screw-terminal breakout board: no soldering, no custom PCB needed.
2. **Case:** `cd case && ../.venv-cad/bin/python gerar_case.py` (CadQuery). Print the `teste_encaixe` fit test first. Variants: [docs/case-variantes.md](docs/case-variantes.md).
3. **Wiring:** one wire per button to its GPIO terminal, ground in 2–3 branches. Pin map: [docs/pinout.md](docs/pinout.md), wiring: [docs/wiring.md](docs/wiring.md).
4. **Assembly guide:** [docs/montagem.md](docs/montagem.md).

## Flash it

- **Browser:** open the [web flasher](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/) in Chrome or Edge (also Firefox 151+, and Chrome on Android with an OTG cable), connect the devkit's `UART`/`COM` port and click *Connect*. It writes the parts separately and keeps your settings.
- **PlatformIO:** `cd firmware && pio run -e esp32s3 -t upload`.
- **Arduino IDE:** sketches in [firmware/arduino/](firmware/arduino/) (board package esp32 4.0.0, board "ESP32S3 Dev Module", USB Mode "USB-OTG (TinyUSB)", Flash Size "8MB (64Mb)", Partition Scheme "8M with spiffs (3MB APP/1.5MB SPIFFS)"; the IDE default is a 4 MB layout, which the app nearly fills and which moves the settings backup).
- Then plug the cable into the devkit's native `USB` port.

## Configure it

- **Cable (WebHID):** [configuration page](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/configurar/), HID mode only. Linux needs a udev rule (see [docs/uso.md](docs/uso.md#configurar-pelo-navegador-webhid)).
- **Wi-Fi:** hold `S2` while plugging in, join `Leverless-XXXX` and open http://192.168.4.1. With an OLED, the password is random and shown on screen; without one it is `leverless` and the page forces you to change it first.
- **Hotkeys:** hold `S1`+`S2` and press a direction (SOCD), `B1`–`B4` (profile), `R1` (D-pad mode) or `A1` (lock).
- User manual (Portuguese): [docs/uso.md](docs/uso.md).

## Links

- [Tournament rules and SOCD](docs/torneio.md) · [Latency](docs/latencia.md) · [Changelog](CHANGELOG.md) · [Contributing](CONTRIBUTING.md) · [Security](SECURITY.md) (including how to verify a release binary)
- **PS4/PS5:** not supported directly (no licensed auth chip, by design). Use an external converter such as Brook's; see [docs/compatibilidade.md](docs/compatibilidade.md). Untested.
- **Selling assembled units** needs product-level radio certification (Anatel in Brazil, FCC, CE) even though the module is certified. See the "Regulatório" section of the [Portuguese README](README.md#regulatório-quem-for-vender). Not legal advice.

## License

Code under **MIT**, hardware and case under **CERN-OHL-P-2.0**, documentation and images under **CC BY 4.0**. Third-party files keep their own licenses. Details in the [README](README.md#licença), [REUSE.toml](REUSE.toml) and [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt) (Arduino-ESP32 is LGPL-2.1-or-later; ESP-IDF is Apache-2.0).
