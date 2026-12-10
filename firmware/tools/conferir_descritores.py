#!/usr/bin/env python3
"""Confere os descritores HID de firmware/include/descritores.h (CI).

    python3 firmware/tools/conferir_descritores.py              # confere
    python3 firmware/tools/conferir_descritores.py --atualizar  # regrava o snapshot

1. Lê cada array `inline constexpr uint8_t kNome[] = { 0x.., ... };` do header
   (formato combinado com o F2: só literais 0xNN, comentários //).
2. Decodifica os itens HID (decodificador mínimo próprio, sem dependências:
   itens curtos, pilha de globais, Input/Output/Feature) e compara o texto com
   o snapshot versionado firmware/tools/descritores.snapshot.txt.
3. Soma o tamanho de cada relatório (por tipo e ID) e confere contra o que o
   firmware espera: as constantes do próprio header (kHidInfoSize...), a tabela
   ESPERADO abaixo e os tamanhos dos vetores do protocolo
   (firmware/test/vetores/protocolo4.json), que as páginas também usam:
   "vetor:x" = tamanhos.x; "retro:N" = tamanho do relatório do modo N
   (minis retrô, seção "retro", bytes do GP2040-CE).
4. Todo descritor do header precisa estar em ESPERADO (um descritor novo sem
   conferência de tamanho é erro).

Sai com código != 0 se algo divergir. Mudou um descritor de propósito? Confira
o diff do snapshot, rode com --atualizar e versione o snapshot junto.
"""
import json
import pathlib
import re
import sys

FW = pathlib.Path(__file__).resolve().parent.parent
HEADER = FW / "include" / "descritores.h"
SNAPSHOT = FW / "tools" / "descritores.snapshot.txt"
VETORES = FW / "test" / "vetores" / "protocolo4.json"

# Tamanho (bytes de dados, sem o byte de ID) de cada relatório que o firmware
# monta. Chave: (tipo, ID); ID 0 = descritor sem IDs. Os nomes à direita são
# constantes de descritores.h que têm de bater; "vetor:x" = tamanhos.x do JSON;
# "retro:N" = tamanho do relatório do modo N na seção "retro" do JSON.
# O ID 0 de feature (resposta do PS3, 8 bytes) não vai no descritor.
ESPERADO = {
    "kHidReportDesc": {
        ("Input", 1): (11, ["kHidGamepadReportSize"]),
        ("Feature", 2): (44, ["kHidInfoSize", "vetor:info"]),
        ("Feature", 3): (38, ["kHidProfileSize", "vetor:perfil"]),
        ("Feature", 4): (38, ["kHidProfileSize", "vetor:perfil"]),
        ("Feature", 5): (38, ["kHidProfileSize", "vetor:perfil"]),
        ("Feature", 6): (38, ["kHidProfileSize", "vetor:perfil"]),
        ("Feature", 7): (4, ["kHidCommandSize", "vetor:comando"]),
        ("Feature", 8): (63, ["kHidStatsSize", "vetor:estatisticas", "vetor:max_relatorio"]),
        ("Feature", 9): (63, ["kHidHistorySize", "vetor:historico"]),
        ("Feature", 10): (63, ["kHidDiagSize", "vetor:diagnostico"]),
        ("Feature", 11): (56, ["kHidCoreDumpSize", "vetor:travamento"]),
    },
    # Minis retrô (descritores copiados do GP2040-CE 8d1d58a). As saídas
    # (LEDs etc.) existem só porque o console espera; o firmware ignora.
    "kAstroReportDesc": {
        ("Input", 0): (8, ["kAstroInputSize", "retro:4"]),
        ("Output", 0): (4, []),
    },
    "kEgretReportDesc": {
        ("Input", 0): (4, ["kEgretInputSize", "retro:5"]),
    },
    "kNeoGeoReportDesc": {
        ("Input", 0): (21, ["kNeoGeoInputSize", "retro:6"]),
        ("Output", 0): (4, []),
    },
    "kMdMiniReportDesc": {
        ("Input", 0): (8, ["kMdMiniInputSize", "retro:7"]),
        ("Output", 0): (4, []),
    },
    "kPcEngineReportDesc": {
        ("Input", 0): (8, ["kPcEngineInputSize", "retro:8"]),
        ("Output", 0): (8, []),
        ("Feature", 0): (8, []),
    },
    "kPsClassicReportDesc": {
        ("Input", 0): (2, ["kPsClassicInputSize", "retro:9"]),
    },
    "kSwitchReportDesc": {
        ("Input", 0): (8, ["kSwitchInputSize"]),
        ("Output", 0): (8, ["kSwitchOutputSize"]),
    },
    "kKeyboardReportDesc": {
        ("Input", 0): (8, ["kKeyboardInputSize"]),
        ("Output", 0): (1, ["kKeyboardOutputSize"]),
    },
}
# Os relatórios de feature cabem no buffer da TinyUSB (64 com o byte de ID).
MAX_FEATURE = 63

MAIN = {0x8: "Input", 0x9: "Output", 0xB: "Feature", 0xA: "Collection", 0xC: "End Collection"}
GLOBAL = {0x0: "Usage Page", 0x1: "Logical Minimum", 0x2: "Logical Maximum", 0x3: "Physical Minimum",
          0x4: "Physical Maximum", 0x5: "Unit Exponent", 0x6: "Unit", 0x7: "Report Size", 0x8: "Report ID",
          0x9: "Report Count", 0xA: "Push", 0xB: "Pop"}
LOCAL = {0x0: "Usage", 0x1: "Usage Minimum", 0x2: "Usage Maximum", 0x3: "Designator Index",
         0x4: "Designator Minimum", 0x5: "Designator Maximum", 0x7: "String Index", 0x8: "String Minimum",
         0x9: "String Maximum", 0xA: "Delimiter"}
COLECOES = {0: "Physical", 1: "Application", 2: "Logical", 3: "Report", 4: "Named Array", 5: "Usage Switch",
            6: "Usage Modifier"}


class Erro(Exception):
    pass


def ler_header(texto: str):
    sem_coment = re.sub(r"//[^\n]*", "", texto)
    arrays = {}
    for m in re.finditer(r"inline\s+constexpr\s+uint8_t\s+(k\w+)\[\]\s*=\s*\{([^}]*)\};", sem_coment):
        itens = [x.strip() for x in m.group(2).split(",") if x.strip()]
        for x in itens:
            if not re.fullmatch(r"0[xX][0-9a-fA-F]{1,2}", x):
                raise Erro(f"{m.group(1)}: item '{x}' não é um literal 0xNN")
        arrays[m.group(1)] = bytes(int(x, 16) for x in itens)
    consts = {m.group(1): int(m.group(2), 0) for m in re.finditer(
        r"inline\s+constexpr\s+(?:uint8_t|size_t|uint16_t)\s+(k\w+)\s*=\s*(0[xX][0-9a-fA-F]+|\d+)\s*;", sem_coment)}
    return arrays, consts


def assinado(valor: int, n: int) -> int:
    bits = 8 * n
    return valor - (1 << bits) if n and valor & (1 << (bits - 1)) else valor


def decodificar(dados: bytes):
    """Devolve (linhas de texto, {(tipo, id): bits})."""
    linhas, tamanhos = [], {}
    g = {"size": 0, "count": 0, "id": 0}
    pilha = []
    nivel = 0
    i = 0
    while i < len(dados):
        prefixo = dados[i]
        if prefixo == 0xFE:
            raise Erro(f"item longo no byte {i}: não suportado")
        n = (0, 1, 2, 4)[prefixo & 3]
        tipo = (prefixo >> 2) & 3
        tag = prefixo >> 4
        if i + 1 + n > len(dados):
            raise Erro(f"item cortado no byte {i}")
        crus = dados[i + 1:i + 1 + n]
        valor = int.from_bytes(crus, "little")
        bruto = " ".join(f"{b:02x}" for b in dados[i:i + 1 + n])
        if tipo == 0:
            nome = MAIN.get(tag)
            if nome is None:
                raise Erro(f"item main desconhecido 0x{prefixo:02x} no byte {i}")
            if nome == "End Collection":
                nivel -= 1
                if nivel < 0:
                    raise Erro(f"End Collection sobrando no byte {i}")
                texto = nome
            elif nome == "Collection":
                texto = f"Collection ({COLECOES.get(valor, hex(valor))})"
            else:
                flags = ["Const" if valor & 1 else "Data", "Var" if valor & 2 else "Array",
                         "Rel" if valor & 4 else "Abs"]
                if valor & 0x40:
                    flags.append("Null")
                texto = f"{nome} ({', '.join(flags)})"
                chave = (nome, g["id"])
                tamanhos[chave] = tamanhos.get(chave, 0) + g["size"] * g["count"]
            linhas.append(f"{bruto:<16} {'  ' * nivel}{texto}")
            if nome == "Collection":
                nivel += 1
        elif tipo in (1, 2):
            tabela = GLOBAL if tipo == 1 else LOCAL
            nome = tabela.get(tag)
            if nome is None:
                raise Erro(f"item {'global' if tipo == 1 else 'local'} desconhecido 0x{prefixo:02x} no byte {i}")
            if nome in ("Logical Minimum", "Logical Maximum", "Physical Minimum", "Physical Maximum", "Unit Exponent"):
                v = assinado(valor, n)
            else:
                v = valor
            if nome == "Report Size":
                g["size"] = valor
            elif nome == "Report Count":
                g["count"] = valor
            elif nome == "Report ID":
                if valor == 0:
                    raise Erro(f"Report ID 0 no byte {i}")
                g["id"] = valor
            elif nome == "Push":
                pilha.append(dict(g))
            elif nome == "Pop":
                if not pilha:
                    raise Erro(f"Pop sem Push no byte {i}")
                g = pilha.pop()
            mostra = f"0x{v:04X}" if nome == "Usage Page" else str(v)
            texto = nome if nome in ("Push", "Pop") else f"{nome} ({mostra})"
            linhas.append(f"{bruto:<16} {'  ' * nivel}{texto}")
        else:
            raise Erro(f"item de tipo reservado 0x{prefixo:02x} no byte {i}")
        i += 1 + n
    if nivel != 0:
        raise Erro("coleção sem End Collection")
    return linhas, tamanhos


def montar_snapshot(arrays):
    partes = ["# Snapshot dos descritores HID de firmware/include/descritores.h.",
              "# Gerado por firmware/tools/conferir_descritores.py --atualizar; não edite à mão.", ""]
    for nome in sorted(arrays):
        dados = arrays[nome]
        linhas, tamanhos = decodificar(dados)
        partes.append(f"== {nome} ({len(dados)} bytes)")
        partes += linhas
        for (tipo, rid), bits in sorted(tamanhos.items()):
            partes.append(f"-- {tipo} ID {rid}: {bits} bits = {bits / 8:g} bytes")
        partes.append("")
    return "\n".join(partes)


def conferir_tamanhos(arrays, consts, vetores):
    erros = []
    for nome in sorted(set(arrays) - set(ESPERADO)):
        erros.append(f"{nome}: descritor sem entrada em ESPERADO (conferir_descritores.py)")
    retro = {r["modo"]: r["tamanho"] for r in vetores.get("retro", [])}
    for nome, esperado in ESPERADO.items():
        if nome not in arrays:
            erros.append(f"{nome} sumiu de descritores.h")
            continue
        _, tamanhos = decodificar(arrays[nome])
        for chave, bits in sorted(tamanhos.items()):
            tipo, rid = chave
            if bits % 8:
                erros.append(f"{nome}: {tipo} ID {rid} tem {bits} bits (não fecha em bytes)")
            if chave not in esperado:
                erros.append(f"{nome}: relatório inesperado {tipo} ID {rid} ({bits // 8} bytes)")
            if tipo == "Feature" and bits // 8 > MAX_FEATURE:
                erros.append(f"{nome}: Feature ID {rid} com {bits // 8} bytes (máx. {MAX_FEATURE})")
        for (tipo, rid), (tam, fontes) in esperado.items():
            achado = tamanhos.get((tipo, rid))
            if achado is None:
                erros.append(f"{nome}: falta o relatório {tipo} ID {rid}")
                continue
            if achado // 8 != tam:
                erros.append(f"{nome}: {tipo} ID {rid} declara {achado // 8} bytes, esperado {tam}")
            for f in fontes:
                if f.startswith("vetor:"):
                    v = vetores["tamanhos"].get(f[6:])
                    origem = f"protocolo4.json tamanhos.{f[6:]}"
                elif f.startswith("retro:"):
                    v = retro.get(int(f[6:]))
                    origem = f"protocolo4.json retro modo {f[6:]}"
                else:
                    v = consts.get(f)
                    origem = f"descritores.h {f}"
                if v is None:
                    erros.append(f"{origem} não encontrado")
                elif v != achado // 8:
                    erros.append(f"{nome}: {tipo} ID {rid} tem {achado // 8} bytes, mas {origem} = {v}")
    # O gamepad da TinyUSB ocupa os primeiros kHidGamepadDescLen bytes e fecha a coleção.
    n = consts.get("kHidGamepadDescLen")
    hid = arrays.get("kHidReportDesc", b"")
    if n is None or n > len(hid) or hid[n - 1] != 0xC0:
        erros.append("kHidGamepadDescLen não aponta para o fim da coleção do gamepad")
    return erros


def main():
    try:
        arrays, consts = ler_header(HEADER.read_text(encoding="utf-8"))
        if not arrays:
            raise Erro("nenhum descritor achado em descritores.h")
        texto = montar_snapshot(arrays)
        erros = conferir_tamanhos(arrays, consts, json.loads(VETORES.read_text(encoding="utf-8")))
    except Erro as e:
        sys.exit(f"ERRO: {e}")
    if "--atualizar" in sys.argv:
        SNAPSHOT.write_text(texto, encoding="utf-8")
        print("snapshot regravado:", SNAPSHOT.relative_to(FW.parent))
    elif not SNAPSHOT.exists():
        erros.append(f"{SNAPSHOT.relative_to(FW.parent)} não existe: rode com --atualizar")
    elif SNAPSHOT.read_text(encoding="utf-8") != texto:
        import difflib
        diff = difflib.unified_diff(SNAPSHOT.read_text(encoding="utf-8").splitlines(), texto.splitlines(),
                                    "snapshot", "descritores.h", lineterm="", n=1)
        print("\n".join(diff))
        erros.append("os descritores mudaram em relação ao snapshot (diff acima); se foi de propósito, rode com --atualizar")
    if erros:
        print("\n".join(f"ERRO: {e}" for e in erros))
        sys.exit(1)
    print(f"ok: {len(arrays)} descritores, tamanhos dos relatórios conferidos")


if __name__ == "__main__":
    main()
