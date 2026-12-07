#!/usr/bin/env python3
"""Monta o sketch da Arduino IDE (arduino/leverless/) a partir das fontes do
PlatformIO, para as duas versões nunca divergirem.

    python3 firmware/arduino/gerar_sketch.py

Fonte da verdade: firmware/src/main.cpp, firmware/include/pins.h e
firmware/lib/core/src/*. Não edite os arquivos de arduino/leverless/ à mão.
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
// Pinos, combos de boot e modos SOCD: ver docs/pinout.md e README.md.

"""


def main():
    if SKETCH.exists():
        shutil.rmtree(SKETCH)
    SKETCH.mkdir(parents=True)
    for f in sorted((FW / "lib" / "core" / "src").glob("*.[ch]*")):
        shutil.copy(f, SKETCH / f.name)
    shutil.copy(FW / "include" / "pins.h", SKETCH / "pins.h")
    corpo = (FW / "src" / "main.cpp").read_text()
    (SKETCH / "leverless.ino").write_text(CABECALHO + corpo)
    print("sketch gerado em", SKETCH.relative_to(FW.parent))
    for f in sorted(SKETCH.iterdir()):
        print("  ", f.name)


if __name__ == "__main__":
    main()
