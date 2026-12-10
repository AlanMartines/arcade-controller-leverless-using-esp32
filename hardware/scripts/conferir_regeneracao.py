#!/usr/bin/env python3
"""Confere se os arquivos versionados da carrier são os que os scripts geram (R2-P2.25, item 2).

Uso: python3 hardware/scripts/conferir_regeneracao.py [--manter]

Copia hardware/ (sem fab/ e renders/) e docs/pinout.md para uma pasta temporária, roda build.sh e
`export_fab.sh --so-csv` lá e compara com o que está no repositório:
  - byte a byte: esquemático, projeto, regras (.kicad_dru), tabelas de biblioteca e footprints gerados;
  - netlist (peças, valores, footprints, DNP e a lista de pinos de cada rede);
  - posições de todas as peças (footprint, x, y, rotação, face, DNP), lidas pela API pcbnew;
  - fab/*.csv (BOM e CPL).
O .kicad_pcb não é comparado byte a byte (o pcbnew gera KIIDs novos a cada SaveBoard). Precisa do
kicad-cli 9.0.8 e do módulo pcbnew (a imagem kicad/kicad:9.0.8 do CI tem os dois).
Sai com código 1 se algo divergir.
"""
import filecmp
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(HERE)
REPO = os.path.dirname(HW)
P = "leverless_carrier"
BYTE_FILES = [f"{P}.kicad_sch", f"{P}.kicad_pro", f"{P}.kicad_dru", "fp-lib-table", "sym-lib-table"]


def run(cmd, cwd):
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)
    if r.returncode:
        sys.stdout.write(r.stdout[-4000:] + r.stderr[-4000:])
        raise SystemExit(f"falhou: {' '.join(cmd)}")
    return r.stdout


def netlist(hwdir, out):
    run(["kicad-cli", "sch", "export", "netlist", "--format", "kicadsexpr", "-o", out, f"{P}.kicad_sch"], hwdir)
    txt = open(out, encoding="utf-8").read()
    comps = {}
    for m in re.finditer(r'\(comp \(ref "([^"]+)"\)(.*?)\(tstamps', txt, re.S):
        body = m.group(2)
        comps[m.group(1)] = (re.search(r'\(value "([^"]*)"\)', body).group(1),
                             re.search(r'\(footprint "([^"]*)"\)', body).group(1),
                             '(property (name "dnp")' in body)
    nets = {}
    for m in re.finditer(r'\(net \(code "\d+"\) \(name "([^"]+)"\)(.*?)\)\)\s*(?=\(net|\)\s*\)\s*$)', txt, re.S):
        nets[m.group(1)] = sorted(re.findall(r'\(node \(ref "([^"]+)"\) \(pin "([^"]+)"\)', m.group(2)))
    return comps, nets


def positions(hwdir, _out=None):
    """Posição de TODAS as peças (inclusive THT, DNP e furos), lida pela API pcbnew."""
    import pcbnew
    b = pcbnew.LoadBoard(os.path.join(hwdir, f"{P}.kicad_pcb"))
    return {fp.GetReference(): (fp.GetFPID().GetLibItemName().wx_str(), round(pcbnew.ToMM(fp.GetPosition().x), 3),
                                round(pcbnew.ToMM(fp.GetPosition().y), 3), round(fp.GetOrientationDegrees() % 360, 2),
                                fp.IsFlipped(), fp.IsDNP()) for fp in b.GetFootprints()}


def main():
    keep = "--manter" in sys.argv
    tmp = tempfile.mkdtemp(prefix="leverless_regen.")
    errs = []
    try:
        hw2 = os.path.join(tmp, "hardware")
        shutil.copytree(HW, hw2, ignore=shutil.ignore_patterns("fab", "renders", "__pycache__", "botao_hotswap"))
        os.makedirs(os.path.join(tmp, "docs"))
        shutil.copy(os.path.join(REPO, "docs", "pinout.md"), os.path.join(tmp, "docs", "pinout.md"))
        env_tmp = os.path.join(tmp, "t")
        os.makedirs(env_tmp)
        os.environ["TMPDIR"] = env_tmp
        print("regenerando em", hw2, "(build.sh)...")
        run(["bash", "scripts/build.sh"], hw2)
        fab2 = os.path.join(tmp, "fab")
        run(["bash", "scripts/export_fab.sh", "--so-csv", fab2], hw2)

        for f in BYTE_FILES:
            if not filecmp.cmp(os.path.join(HW, f), os.path.join(hw2, f), shallow=False):
                errs.append(f"{f} difere do gerado")
        pretty = f"{P}.pretty"
        for f in sorted(set(os.listdir(os.path.join(HW, pretty))) | set(os.listdir(os.path.join(hw2, pretty)))):
            a, b = os.path.join(HW, pretty, f), os.path.join(hw2, pretty, f)
            if not (os.path.exists(a) and os.path.exists(b) and filecmp.cmp(a, b, shallow=False)):
                errs.append(f"{pretty}/{f} difere do gerado")

        c1, n1 = netlist(HW, os.path.join(tmp, "a.net"))
        c2, n2 = netlist(hw2, os.path.join(tmp, "b.net"))
        for r in sorted(set(c1) | set(c2)):
            if c1.get(r) != c2.get(r):
                errs.append(f"netlist: peça {r}: versionado {c1.get(r)} x gerado {c2.get(r)}")
        for n in sorted(set(n1) | set(n2)):
            if n1.get(n) != n2.get(n):
                errs.append(f"netlist: rede {n} difere")

        p1 = positions(HW, os.path.join(tmp, "a.csv"))
        p2 = positions(hw2, os.path.join(tmp, "b.csv"))
        for r in sorted(set(p1) | set(p2)):
            if p1.get(r) != p2.get(r):
                errs.append(f"posição: {r}: versionado {p1.get(r)} x gerado {p2.get(r)}")

        for f in sorted(x for x in os.listdir(fab2) if x.endswith(".csv")):
            a = os.path.join(HW, "fab", f)
            if not os.path.exists(a) or not filecmp.cmp(a, os.path.join(fab2, f), shallow=False):
                errs.append(f"fab/{f} difere do gerado (rode scripts/export_fab.sh)")
    finally:
        if keep:
            print("pasta mantida:", tmp)
        else:
            shutil.rmtree(tmp, ignore_errors=True)
    if errs:
        print("conferir_regeneracao: FALHOU")
        for e in errs:
            print("  -", e)
        return 1
    print(f"conferir_regeneracao: OK ({len(c1)} peças, {len(n1)} redes, {len(p1)} posições, fab/*.csv iguais)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
