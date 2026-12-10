#!/usr/bin/env python3
"""Monta os sketches da Arduino IDE a partir das fontes do
PlatformIO, para as versões nunca divergirem:
  - arduino/leverless/leverless.ino: um arquivo por módulo (abas na IDE);
  - arduino/leverless_unico/leverless_unico.ino: tudo num arquivo só.

    python3 firmware/arduino/gerar_sketch.py            # gera
    python3 firmware/arduino/gerar_sketch.py --conferir # só confere (CI)

Fonte da verdade: firmware/src/*, firmware/include/*.h e
firmware/lib/core/src/*. Não edite os arquivos gerados à mão.
Com --conferir nada é escrito: sai com código 1 (e lista o que difere) se
os sketches versionados não forem exatamente o que seria gerado.
"""
import pathlib
import re
import shutil
import sys

FW = pathlib.Path(__file__).resolve().parent.parent
SKETCH = FW / "arduino" / "leverless"

CABECALHO = """\
// Leverless arcade controller — ESP32-S3-DevKitC-1, USB HID com fio.
// Versão para a Arduino IDE (2.x). ARQUIVO GERADO por arduino/gerar_sketch.py
// a partir de firmware/src/main.cpp: edite lá e gere de novo.
//
// Configuração na Arduino IDE:
//   - Gerenciador de placas: "esp32" da Espressif Systems, versão 4.0.0
//     (arduino-cli: esp32:esp32@4.0.0, o mesmo framework do espressif32 9.0.0
//     do PlatformIO; é a versão testada no CI)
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
// Escritos IGUAIS às definições (nomes de parâmetro inclusive, numa linha
// só): a Arduino IDE só deixa de gerar o protótipo dela quando o texto bate,
// e o dela sai errado para "T const*" e antes dos tipos do núcleo.
void setup();
void loop();
uint8_t const* tud_hid_descriptor_report_cb(uint8_t);
uint16_t tud_hid_get_report_cb(uint8_t, uint8_t id, hid_report_type_t type, uint8_t* buf, uint16_t len);
void tud_hid_set_report_cb(uint8_t, uint8_t id, hid_report_type_t type, uint8_t const* buf, uint16_t len);
void tud_hid_report_complete_cb(uint8_t, uint8_t const*, uint16_t);
void tud_event_hook_cb(uint8_t rhport, uint32_t eventid, bool in_isr);
extern "C" usbd_class_driver_t const* usbd_app_driver_get_cb(uint8_t* count);

"""


SKETCH_UNICO = FW / "arduino" / "leverless_unico"
# Headers na ordem de dependência (a do núcleo vem de notas-F1); os .cpp
# depois, em qualquer ordem (todos os nomes são únicos no TU).
_CORE_H = ["version.h", "buttons.h", "socd.h", "ruleset.h", "debounce.h", "report.h", "config.h",
           "latency_stats.h", "usb_timing.h", "short_test.h", "stuck_input.h", "toggle.h",
           "save_scheduler.h", "boot_gate.h", "status_blink.h", "config_backup.h",
           "conformity.h", "fourway.h", "hold_confirm.h",
           "input_history.h", "keyboard.h", "safe_mode.h", "screen_saver.h", "hotkeys.h",
           "menu.h", "consoles.h", "telemetry.h", "feature.h", "input_log.h", "web_api.h"]
_CORE_CPP = ["socd.cpp", "debounce.cpp", "report.cpp", "config.cpp", "latency_stats.cpp",
             "conformity.cpp", "fourway.cpp", "hold_confirm.cpp", "input_history.cpp",
             "keyboard.cpp", "safe_mode.cpp", "screen_saver.cpp", "hotkeys.cpp", "menu.cpp",
             "consoles.cpp", "telemetry.cpp", "feature.cpp", "web_api.cpp", "boot_gate.cpp",
             "config_backup.cpp", "input_log.cpp", "short_test.cpp", "status_blink.cpp",
             "stuck_input.cpp", "usb_timing.cpp"]
ORDEM = ([f"lib/core/src/{h}" for h in _CORE_H]
         + ["include/pins.h", "include/descritores.h",
            "src/usb_saida.h", "src/leds.h", "src/oled.h", "src/web_page.h", "src/web_mode.h"]
         + [f"lib/core/src/{c}" for c in _CORE_CPP]
         + ["src/usb_saida.cpp", "src/leds.cpp", "src/oled.cpp", "src/web_mode.cpp"])
LOCAIS = {pathlib.Path(r).name for r in ORDEM}


# Mesma regra do conversor .ino do PlatformIO (platformio/builder/tools/
# pioino.py, InoToCPPConverter.PROTOTYPE_RE): ele declara TODA função
# definida na coluna 0 antes da primeira delas, sem saber de namespaces nem
# de tipos declarados depois (ex.: OledGame, SafeModeCounter, tipos locais
# de um .cpp). No arquivo único o código já está na ordem certa e não
# precisa de protótipos: um espaço antes da definição basta para o
# conversor ignorá-la. A Arduino IDE (arduino-cli, ctags) não olha a
# indentação e já pula funções em namespaces e as que têm declaração.
_DEFINICAO = re.compile(
    r"""^(
    (?:template\<.*\>\s*)?
    ([a-z_\d\&]+\*?\s+){1,2}
    ([a-z_\d]+\s*)
    \([a-z_,\.\*\&\[\]\s\d]*\)
    )\s*\{""",
    re.X | re.M | re.I,
)


def sem_prototipo_automatico(texto: str) -> str:
    return _DEFINICAO.sub(lambda m: " " + m.group(0), texto)


def sem_includes(texto: str) -> str:
    """Tira todos os #include e #pragma once (usado no arquivo único, que já
    leva os externos no topo)."""
    linhas = [l for l in texto.splitlines()
              if not l.strip().startswith("#include") and l.strip() != "#pragma once"]
    return "\n".join(linhas).strip("\n") + "\n"


def includes_externos(textos) -> list[str]:
    """#include de sistema e do núcleo, sem repetir, na ordem em que aparecem."""
    vistos = []
    for texto in textos:
        for linha in texto.splitlines():
            t = linha.split("//")[0].strip()
            if t.startswith("#include") and t not in vistos and not (
                    t.startswith('#include "') and t.split('"')[1] in LOCAIS):
                vistos.append(t)
    return vistos


def conferir_ordem():
    """Todo arquivo de lib/core/src, src/ e include/ entra no sketch único."""
    todos = {str(f.relative_to(FW)) for pasta in ("lib/core/src", "src", "include")
             for f in (FW / pasta).glob("*.[ch]*")}
    faltam = sorted(todos - set(ORDEM) - {"src/main.cpp"})
    if faltam:
        sys.exit("gerar_sketch.py: arquivos fora da lista ORDEM: " + ", ".join(faltam))


def montar_unico() -> dict:
    """Um .ino só, com todas as fontes coladas na ordem de dependência.
    Os #include externos sobem para o topo: a Arduino IDE gera os protótipos
    das funções antes da primeira função do arquivo, e os tipos usados neles
    (ex.: httpd_req_t) precisam já estar declarados ali."""
    fontes = [(rel, (FW / rel).read_text()) for rel in ORDEM + ["src/main.cpp"]]
    externos = [i for i in includes_externos(t for _, t in fontes) if i not in CABECALHO]
    partes = [CABECALHO.replace("Versão para a Arduino IDE (2.x).",
                                "Versão para a Arduino IDE (2.x), tudo num arquivo só."),
              "// Includes de todos os módulos (ver gerar_sketch.py).\n" + "\n".join(externos) + "\n\n"]
    for rel, texto in fontes:
        partes.append(f"// {'=' * 74}\n// {rel}\n// {'=' * 74}\n")
        partes.append(sem_prototipo_automatico(sem_includes(texto)) + "\n")
        if rel in REDECLARAR:
            partes.append(REDECLARAR[rel])
    return {"leverless_unico.ino": "".join(partes)}


# Funções declaradas com argumento padrão: a Arduino IDE não reconhece a
# declaração (o texto difere da definição) e gera um protótipo antes do
# primeiro tipo do núcleo. Uma redeclaração igual à definição, logo depois
# do header, evita isso (redeclarar sem o padrão é C++ válido).
REDECLARAR = {
    # Funções definidas no header (inline/constexpr) e declarações com outro
    # nome de parâmetro: o mesmo texto que a Arduino IDE geraria, depois do
    # header (onde os tipos já existem).
    "lib/core/src/ruleset.h":
        "// Iguais às definições, para a Arduino IDE não gerar outros protótipos.\n"
        "constexpr bool isValidTargetGame(uint8_t g);\n"
        "constexpr const GameRule& ruleFor(TargetGame g);\n"
        "constexpr bool socdAllowedBy(TargetGame g, SocdMode m);\n"
        "constexpr bool fourWayAllowedBy(TargetGame g);\n\n",
    "lib/core/src/report.h":
        "// Iguais às definições, para a Arduino IDE não gerar outros protótipos.\n"
        "void applyPollingTest(GamepadReport& r, bool phase);\n"
        "GamepadReport buildReport(uint32_t cleaned, DpadMode mode, HidLayout layout);\n\n",
    "lib/core/src/config.h":
        "// Iguais às definições, para a Arduino IDE não gerar outros protótipos.\n"
        "constexpr bool isRetroMode(InputMode m);\n"
        "SocdMode effectiveSocd(const Config& c);\n"
        "bool bypassActive(const Config& c);\n"
        "uint32_t effectiveToggleMask(const Config& cfg);\n\n",
    "lib/core/src/conformity.h":
        "// Igual à definição, para a Arduino IDE não gerar outro protótipo.\n"
        "uint8_t conformityFlags(const Profile& p);\n\n",
    "lib/core/src/status_blink.h":
        "// Igual à definição, para a Arduino IDE não gerar outro protótipo.\n"
        "BlinkColor colorAt(const BlinkPlan& p, uint32_t t);\n\n",
    "lib/core/src/input_history.h":
        "// Igual à definição, para a Arduino IDE não gerar outro protótipo.\n"
        "size_t formatHistoryLine(const InputHistory& h, char* out, size_t cap, uint32_t gapMs);\n\n",
}


def montar_abas() -> dict:
    """Um arquivo por módulo (abas na IDE): cópias + o .ino com o main.cpp."""
    arquivos = {}
    for pasta in ("lib/core/src", "include", "src"):
        for f in sorted((FW / pasta).glob("*.[ch]*")):
            if f.name != "main.cpp":
                arquivos[f.name] = f.read_text()
    arquivos["leverless.ino"] = CABECALHO + (FW / "src" / "main.cpp").read_text()
    return arquivos


def escrever(pasta: pathlib.Path, arquivos: dict):
    if pasta.exists():
        shutil.rmtree(pasta)
    pasta.mkdir(parents=True)
    for nome, texto in arquivos.items():
        (pasta / nome).write_text(texto)
    print("sketch gerado em", pasta.relative_to(FW.parent))
    for nome in sorted(arquivos):
        print("  ", nome)


def conferir(pasta: pathlib.Path, arquivos: dict) -> list:
    """Diferenças entre o que está versionado e o que seria gerado."""
    problemas = []
    existentes = {f.name for f in pasta.iterdir()} if pasta.exists() else set()
    for nome in sorted(existentes - set(arquivos)):
        problemas.append(f"{pasta.name}/{nome}: sobrando")
    for nome, texto in sorted(arquivos.items()):
        f = pasta / nome
        if not f.exists():
            problemas.append(f"{pasta.name}/{nome}: faltando")
        elif f.read_text() != texto:
            problemas.append(f"{pasta.name}/{nome}: desatualizado")
    return problemas


def main():
    conferir_ordem()
    alvos = [(SKETCH, montar_abas()), (SKETCH_UNICO, montar_unico())]
    if "--conferir" in sys.argv[1:]:
        problemas = [p for pasta, arqs in alvos for p in conferir(pasta, arqs)]
        if problemas:
            print("sketches da Arduino IDE fora de sincronia (rode gerar_sketch.py):")
            for p in problemas:
                print("  ", p)
            sys.exit(1)
        print("sketches da Arduino IDE em dia")
        return
    for pasta, arqs in alvos:
        escrever(pasta, arqs)


if __name__ == "__main__":
    main()
