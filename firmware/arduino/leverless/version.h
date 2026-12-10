// Versão do firmware. Mantenha igual a firmware/VERSION.
#pragma once

#define FW_VERSION_MAJOR 2
#define FW_VERSION_MINOR 1
#define FW_VERSION_PATCH 0
#define FW_VERSION_STRING "2.1.0"

// Identificação do commit (R2-P2.41): `git describe --tags --dirty --always`,
// até 24 letras, posto por firmware/tools/build_id.py (extra_script do
// PlatformIO) como -DFW_BUILD="...". Sem o script (testes nativos, Arduino
// IDE) fica "sem-git". Aparece no log, no relatório 10, no JSON do Wi-Fi e na
// tela Sobre: diferencia a release do build local que também se diz 2.1.0.
#ifndef FW_BUILD
#define FW_BUILD "sem-git"
#endif
