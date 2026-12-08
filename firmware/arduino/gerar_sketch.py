#!/usr/bin/env python3
"""Monta os sketches da Arduino IDE a partir das fontes do
PlatformIO, para as versões nunca divergirem:
  - arduino/leverless/leverless.ino: um arquivo por módulo (abas na IDE);
  - arduino/leverless_unico/leverless_unico.ino: tudo num arquivo só.

    python3 firmware/arduino/gerar_sketch.py

Fonte da verdade: firmware/src/*, firmware/include/pins.h e
firmware/lib/core/src/*. Não edite os arquivos gerados à mão.
"""
import pathlib
import shutil

FW = pathlib.Path(__file__).resolve().parent.parent
SKETCH = FW / "arduino" / "leverless"

CABECALHO = """\
// Leverless arcade controller — ESP32-S3-DevKitC-1, USB HID com fio.
// Versão para a Arduino IDE (2.x). ARQUIVO GERADO por arduino/gerar_sketch.py
// a partir de firmware/src/main.cpp: edite lá e gere de novo.
//
// Configuração na Arduino IDE:
//   - Gerenciador de placas: "esp32" da Espressif Systems, versão 3.x ou mais nova
//   - Placa: "ESP32S3 Dev Module"
//   - USB Mode: "USB-OTG (TinyUSB)"        <- obrigatório para virar controle
//   - USB CDC On Boot: "Disabled"
//   - Upload Mode: "UART0 / Hardware CDC"
//   - Porta: a da entrada USB-C marcada "UART" (ou "COM") da DevKit
// Depois de gravar, ligue o PC na entrada USB-C marcada "USB": é por ela que
// o controle aparece. O log sai pela "UART" a 115200.
//
// Pinos, combos de boot, atalhos e modos SOCD: ver docs/pinout.md e README.md.

#include <Arduino.h>

#include "device/usbd_pvt.h"
#include "esp32-hal-tinyusb.h"

// Protótipos explícitos: sem eles o pré-processador do .ino insere os de
// setup()/loop() e dos callbacks da TinyUSB dentro de um namespace anônimo.
void setup();
void loop();
uint8_t const* tud_hid_descriptor_report_cb(uint8_t instance);
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type,
                               uint8_t* buffer, uint16_t reqlen);
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type,
                           uint8_t const* buffer, uint16_t bufsize);
extern "C" usbd_class_driver_t const* usbd_app_driver_get_cb(uint8_t* driver_count);

"""


SKETCH_UNICO = FW / "arduino" / "leverless_unico"
ORDEM = ["lib/core/src/version.h", "lib/core/src/buttons.h", "lib/core/src/socd.h",
         "lib/core/src/debounce.h", "lib/core/src/report.h", "lib/core/src/config.h",
         "lib/core/src/hotkeys.h", "lib/core/src/consoles.h", "include/pins.h",
         "src/usb_saida.h", "src/leds.h", "src/oled.h",
         "lib/core/src/socd.cpp", "lib/core/src/debounce.cpp",
         "lib/core/src/report.cpp", "lib/core/src/config.cpp",
         "lib/core/src/hotkeys.cpp", "lib/core/src/consoles.cpp",
         "src/usb_saida.cpp", "src/leds.cpp", "src/oled.cpp"]
LOCAIS = {pathlib.Path(r).name for r in ORDEM}


def sem_includes_locais(texto: str) -> str:
    linhas = []
    for linha in texto.splitlines():
        t = linha.strip()
        if t == "#pragma once":
            continue
        if t.startswith("#include \"") and t.split('"')[1] in LOCAIS:
            continue
        linhas.append(linha)
    return "\n".join(linhas).strip("\n") + "\n"


def gerar_unico():
    """Um .ino só, com todas as fontes coladas na ordem de dependência."""
    if SKETCH_UNICO.exists():
        shutil.rmtree(SKETCH_UNICO)
    SKETCH_UNICO.mkdir(parents=True)
    partes = [CABECALHO.replace("Versão para a Arduino IDE (2.x).",
                                "Versão para a Arduino IDE (2.x), tudo num arquivo só.")]
    for rel in ORDEM:
        partes.append(f"// {'=' * 74}\n// {rel}\n// {'=' * 74}\n")
        partes.append(sem_includes_locais((FW / rel).read_text()) + "\n")
    partes.append(f"// {'=' * 74}\n// src/main.cpp\n// {'=' * 74}\n")
    partes.append(sem_includes_locais((FW / "src" / "main.cpp").read_text()))
    destino = SKETCH_UNICO / "leverless_unico.ino"
    destino.write_text("".join(partes))
    print("sketch de arquivo único em", destino.relative_to(FW.parent))


def main():
    if SKETCH.exists():
        shutil.rmtree(SKETCH)
    SKETCH.mkdir(parents=True)
    for f in sorted((FW / "lib" / "core" / "src").glob("*.[ch]*")):
        shutil.copy(f, SKETCH / f.name)
    shutil.copy(FW / "include" / "pins.h", SKETCH / "pins.h")
    for f in sorted((FW / "src").glob("*.[ch]*")):
        if f.name != "main.cpp":
            shutil.copy(f, SKETCH / f.name)
    corpo = (FW / "src" / "main.cpp").read_text()
    (SKETCH / "leverless.ino").write_text(CABECALHO + corpo)
    print("sketch gerado em", SKETCH.relative_to(FW.parent))
    for f in sorted(SKETCH.iterdir()):
        print("  ", f.name)


if __name__ == "__main__":
    main()
    gerar_unico()
