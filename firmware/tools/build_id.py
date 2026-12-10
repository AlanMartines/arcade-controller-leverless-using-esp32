# Script extra do PlatformIO (pre:, env:esp32s3): identifica o commit no
# binário (R2-P2.41). Define FW_BUILD="<git describe --tags --dirty --always>"
# (até 24 letras; lib/core/src/version.h). Sem git, ou fora de um clone,
# fica "sem-git" (o padrão de version.h). Mostrado no log, no relatório 10
# do WebHID, no JSON do Wi-Fi e na tela Sobre.
#
# As opções de aviso do projeto (R2-P2.18) ficam no platformio.ini
# (build_src_flags, para src/) e em lib/core/library.json (para lib/core).
import re
import subprocess

Import("env")  # noqa: F821  (injetado pelo SCons)


def descrever():
    raiz = env.subst("$PROJECT_DIR")  # noqa: F821
    try:
        saida = subprocess.run(
            ["git", "describe", "--tags", "--dirty", "--always"],
            cwd=raiz, capture_output=True, text=True, timeout=10, check=True,
        ).stdout.strip()
    except (OSError, subprocess.SubprocessError):
        return None
    # Só o que é seguro dentro de uma string C e de um nome de arquivo.
    saida = re.sub(r"[^0-9A-Za-z._+-]", "_", saida)[:24]
    return saida or None


build = descrever()
if build:
    env.Append(CPPDEFINES=[("FW_BUILD", env.StringifyMacro(build))])  # noqa: F821
    print(f"build_id.py: FW_BUILD={build}")
else:
    print("build_id.py: sem git; FW_BUILD fica \"sem-git\"")
