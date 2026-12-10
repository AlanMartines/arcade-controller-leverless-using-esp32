#!/usr/bin/env python3
"""Confere se os arquivos versionados da carrier (e da placa do botão hot-swap) são os que os scripts geram
(R2-P2.25, item 2; ampliado no A-P2.40).

Uso: python3 hardware/scripts/conferir_regeneracao.py [--manter] [--sem-hotswap]

Copia hardware/ (sem fab/ e renders/), docs/pinout.md e firmware/include/pins.h para uma pasta temporária,
roda build.sh, `export_fab.sh --so-csv` e `export_fab.sh --so-gerber` lá e compara com o repositório:
  - byte a byte: esquemático, projeto, regras (.kicad_dru), tabelas de biblioteca e footprints gerados;
  - netlist (peças, valores, footprints, DNP e a lista de pinos de cada rede);
  - placa, lida pela API pcbnew: posição de todas as peças (footprint, x, y, rotação, face, DNP), trilhas
    (rede, face, pontas, largura), vias (rede, posição, diâmetro, furo), zonas (nome, rede, faces, contorno)
    e o contorno da placa (Edge.Cuts);
  - fab/*.csv (BOM e CPL);
  - Gerbers e furação de fab/gerbers-leverless_carrier.zip, pela geometria (cada D-code resolvido para a
    abertura; conjunto de flashes, traços e regiões com rede e atributos), sem depender da ordem em que o
    KiCad emite aberturas e blocos e sem data/versão do programa (a release publica o fab/ versionado):
      * contra o export da placa VERSIONADA, com tudo: o zip é o da placa do git;
      * contra o export da placa REGENERADA, sem o preenchimento das zonas de cobre (o preenchedor do KiCad
        muda vértices entre duas regenerações; as zonas em si, contorno, rede e faces, são comparadas pela
        API pcbnew acima).
Depois faz o mesmo com hardware/botao_hotswap (build.sh dele: esquemático, footprints, placa, Gerbers e
bom.csv). O .kicad_pcb não é comparado byte a byte (o pcbnew gera KIIDs novos a cada SaveBoard).
Precisa do kicad-cli 9.0.8 e do módulo pcbnew (a imagem kicad/kicad:9.0.8 do CI tem os dois).
Sai com código 1 se algo divergir.
"""
import collections
import filecmp
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(HERE)
REPO = os.path.dirname(HW)
P = "leverless_carrier"
HS = "botao_hotswap"
BYTE_FILES = [f"{P}.kicad_sch", f"{P}.kicad_pro", f"{P}.kicad_dru", "fp-lib-table", "sym-lib-table"]
HS_BYTE_FILES = [f"{HS}.kicad_sch", f"{HS}.kicad_pro", f"{HS}.kicad_dru", "fp-lib-table", "sym-lib-table",
                 "fab/bom.csv"]
# linhas que mudam a cada exportação (data) ou entre builds do mesmo KiCad (versão do programa)
VOLATIL = re.compile(r"CreationDate|^G04 Created by KiCad|^; DRILL file .* date |GenerationSoftware")


def run(cmd, cwd):
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)
    if r.returncode:
        sys.stdout.write(r.stdout[-4000:] + r.stderr[-4000:])
        raise SystemExit(f"falhou: {' '.join(cmd)}")
    return r.stdout


def netlist(hwdir, proj, out):
    run(["kicad-cli", "sch", "export", "netlist", "--format", "kicadsexpr", "-o", out, f"{proj}.kicad_sch"], hwdir)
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


def board_data(pcb):
    """Posições, trilhas, vias, zonas e contorno da placa, em formas comparáveis (mm, arredondado)."""
    import pcbnew
    b = pcbnew.LoadBoard(pcb)
    mm = lambda v: round(pcbnew.ToMM(v), 3)  # noqa: E731
    pt = lambda p: (mm(p.x), mm(p.y))  # noqa: E731
    pos = {fp.GetReference(): (fp.GetFPID().GetLibItemName().wx_str(), mm(fp.GetPosition().x),
                               mm(fp.GetPosition().y), round(fp.GetOrientationDegrees() % 360, 2),
                               fp.IsFlipped(), fp.IsDNP()) for fp in b.GetFootprints()}
    tracks, vias = [], []
    for t in b.GetTracks():
        if t.GetClass() == "PCB_VIA":
            vias.append((t.GetNetname(), pt(t.GetPosition()), mm(t.GetWidth(pcbnew.F_Cu)), mm(t.GetDrillValue())))
        else:
            ends = tuple(sorted([pt(t.GetStart()), pt(t.GetEnd())]))
            tracks.append((t.GetNetname(), t.GetLayerName(), ends, mm(t.GetWidth())))
    zones = []
    for z in b.Zones():
        o = z.Outline()
        pts = tuple(pt(o.CVertex(i)) for i in range(o.TotalVertices()))
        zones.append((z.GetZoneName(), z.GetNetname(), tuple(sorted(z.GetLayerSet().CuStack())), pts,
                      z.GetIsRuleArea()))
    edge = []
    for d in b.GetDrawings():
        if d.GetLayer() == pcbnew.Edge_Cuts and d.GetClass() == "PCB_SHAPE":
            edge.append((d.GetShape(), pt(d.GetStart()), pt(d.GetEnd()),
                         pt(d.GetArcMid()) if d.GetShape() == pcbnew.SHAPE_T_ARC else None))
    return dict(pos=pos, tracks=sorted(tracks), vias=sorted(vias), zones=sorted(zones), edge=sorted(edge))


def comparar_placa(rotulo, a, b, errs):
    for r in sorted(set(a["pos"]) | set(b["pos"])):
        if a["pos"].get(r) != b["pos"].get(r):
            errs.append(f"{rotulo}: posição de {r}: versionado {a['pos'].get(r)} x gerado {b['pos'].get(r)}")
    for k, nome in (("tracks", "trilhas"), ("vias", "vias"), ("zones", "zonas"), ("edge", "contorno")):
        if a[k] != b[k]:
            sa, sb = set(a[k]), set(b[k])
            ex = sorted(sa - sb)[:3] + sorted(sb - sa)[:3]
            errs.append(f"{rotulo}: {nome} diferem ({len(sa - sb)} só no versionado, {len(sb - sa)} só no gerado;"
                        f" exemplos: {ex})")


def _tokens_gerber(txt):
    """Separa um Gerber em comandos: blocos estendidos (%...%) e comandos simples (...*)."""
    i, n = 0, len(txt)
    while i < n:
        c = txt[i]
        if c.isspace():
            i += 1
        elif c == "%":
            j = txt.index("%", i + 1)
            yield "%", txt[i + 1:j]
            i = j + 1
        else:
            j = txt.index("*", i)
            yield "", txt[i:j].strip()
            i = j + 1


COORD = re.compile(r"^(?:G0?([123])\*?)?(?:X(-?\d+))?(?:Y(-?\d+))?(?:I(-?\d+))?(?:J(-?\d+))?D0?([123])$")


def _contorno(arestas):
    """Contorno fechado de uma região, sem depender do vértice inicial."""
    if not arestas:
        return ()
    k = min(range(len(arestas)), key=lambda t: arestas[t])
    return tuple(arestas[k:] + arestas[:k])


def geometria_gerber(txt, preenchimento=True):
    """Gerber X2 -> multiconjunto de objetos gráficos, independente da ordem em que o KiCad os emite.

    Cada D-code é trocado pela definição da abertura (forma, parâmetros, atributos TA e o corpo da macro,
    não o nome), e cada flash, traço e região vira uma tupla (abertura, polaridade, atributos TO, geometria).
    Duas exportações da mesma placa com aberturas numeradas em outra ordem ou blocos movidos dão o mesmo
    resultado; qualquer mudança de forma, posição, rede ou atributo aparece.
    preenchimento=False deixa de fora o preenchimento das zonas de cobre (regiões com rede e sem pad):
    o preenchedor do KiCad não é determinístico (vértices e pontes mudam entre duas regenerações).
    """
    macros, aberturas, ta, to = {}, {}, {}, {}
    cabecalho = set()
    objs = collections.Counter()
    atual, ponto, modo, pol = None, (0, 0), "1", "D"
    regiao, contornos, arestas = False, [], []
    for tipo, cmd in _tokens_gerber(txt):
        if tipo == "%":
            for parte in [p for p in cmd.split("*") if p.strip()] if not cmd.startswith("AM") else [cmd]:
                parte = parte.strip()
                if parte.startswith("AM"):
                    nome, _, corpo = parte[2:].partition("*")
                    # comentários (primitiva 0) não mudam a forma
                    linhas = [ln.strip() for ln in corpo.split("*") if ln.strip() and not ln.strip().startswith("0 ")]
                    macros[nome] = tuple(linhas)
                elif parte.startswith("ADD"):
                    m = re.match(r"ADD(\d+)([^,]*)(?:,(.*))?$", parte)
                    forma = m.group(2)
                    aberturas[m.group(1)] = (macros.get(forma, forma), m.group(3) or "",
                                             tuple(sorted(ta.items())))
                elif parte.startswith("TA"):
                    nome, _, val = parte[2:].partition(",")
                    ta[nome] = val
                elif parte.startswith("TO"):
                    nome, _, val = parte[2:].partition(",")
                    to[nome] = val
                elif parte.startswith("TD"):
                    nome = parte[2:]
                    if nome:
                        ta.pop(nome, None)
                        to.pop(nome, None)
                    else:
                        ta.clear()
                        to.clear()
                elif parte.startswith("LP"):
                    pol = parte[2:]
                elif parte.startswith("TF"):
                    if not VOLATIL.search(parte):
                        cabecalho.add(parte)
                else:
                    cabecalho.add(parte)   # FS, MO, SR... (formato e unidade)
            continue
        if not cmd or cmd.startswith("G04") or cmd == "M02":
            continue
        if cmd in ("G01", "G02", "G03"):
            modo = cmd[2]
            continue
        if cmd in ("G74", "G75"):
            continue
        if cmd == "G36":
            regiao, contornos, arestas = True, [], []
            continue
        if cmd == "G37":
            if arestas:
                contornos.append(_contorno(arestas))
            if preenchimento or not (".N" in to and ".P" not in to):
                objs[("regiao", pol, tuple(sorted(to.items())), tuple(sorted(contornos)))] += 1
            regiao = False
            continue
        m = re.match(r"^(?:G54)?D(\d+)$", cmd)
        if m and int(m.group(1)) >= 10:
            atual = aberturas.get(m.group(1), ("?", m.group(1)))
            continue
        m = COORD.match(cmd)
        if not m:
            cabecalho.add("?" + cmd)   # comando desconhecido: entra como está
            continue
        if m.group(1):
            modo = m.group(1)
        x = int(m.group(2)) if m.group(2) is not None else ponto[0]
        y = int(m.group(3)) if m.group(3) is not None else ponto[1]
        op = m.group(6)
        novo = (x, y)
        if op == "2":
            if regiao and arestas:
                contornos.append(_contorno(arestas))
                arestas = []
        elif op == "3":
            objs[("flash", atual, pol, tuple(sorted(to.items())), novo)] += 1
        else:
            if modo == "1":
                seg = ("L",) + tuple(sorted([ponto, novo])) if not regiao else ("L", ponto, novo)
            else:
                seg = ("A", modo, ponto, novo, int(m.group(4) or 0), int(m.group(5) or 0))
            if regiao:
                arestas.append(seg)
            else:
                objs[("traco", atual, pol, tuple(sorted(to.items())), seg)] += 1
        ponto = novo
    return cabecalho, objs


def geometria_furacao(txt):
    """Excellon -> multiconjunto (ferramenta resolvida para diâmetro e atributo, linha), sem depender do T<n>."""
    ferramentas, cabecalho, objs = {}, set(), collections.Counter()
    attr, atual, corpo = "", None, False
    for ln in txt.splitlines():
        ln = ln.strip()
        if not ln or VOLATIL.search(ln):
            continue
        if not corpo:
            if ln == "%":
                corpo = True
            elif ln.startswith("; #@! TA."):
                attr = ln
            elif re.match(r"^T\d+C", ln):
                n, _, d = ln[1:].partition("C")
                ferramentas[n] = (d, attr)
                attr = ""
            else:
                cabecalho.add(ln)
            continue
        m = re.match(r"^T(\d+)$", ln)
        if m:
            atual = ferramentas.get(m.group(1), ("?", m.group(1)))
        else:
            objs[(atual, ln)] += 1
    return cabecalho, objs


def normalizar(nome, dados, preenchimento=True):
    txt = dados.decode("utf-8", "replace")
    if nome.endswith(".gbrjob"):
        j = json.loads(txt)
        j.get("Header", {}).pop("GenerationSoftware", None)
        j.get("Header", {}).pop("CreationDate", None)
        if isinstance(j.get("FilesAttributes"), list):
            j["FilesAttributes"].sort(key=lambda f: json.dumps(f, sort_keys=True))
        return json.dumps(j, sort_keys=True, indent=1)
    if nome.endswith(".drl"):
        return geometria_furacao(txt)
    return geometria_gerber(txt, preenchimento)


def diferenca(a, b):
    """Resumo curto do que difere entre duas normalizações (para a mensagem de erro)."""
    if isinstance(a, str):
        return "conteúdo do .gbrjob"
    partes = []
    if a[0] != b[0]:
        partes.append(f"cabeçalho {sorted(a[0] ^ b[0])[:2]}")
    so_a, so_b = a[1] - b[1], b[1] - a[1]
    if so_a or so_b:
        ex = lambda c: str(list(c)[:1])[:160]  # noqa: E731
        partes.append(f"{sum(so_a.values())} objetos só no versionado, {sum(so_b.values())} só no gerado"
                      f" (ex.: {ex(so_a)} x {ex(so_b)})")
    return "; ".join(partes)


def comparar_gerbers(rotulo, zip_versionado, pasta_gerada, errs, preenchimento=True):
    """Compara a geometria (não a ordem das linhas): o pcbnew regenera a placa com pads e aberturas em outra
    ordem, e o KiCad emite os D-codes e os blocos na ordem interna (achado 1 da revisão do A-P2.40).
    Duas comparações usam esta função:
      - zip versionado x export da placa VERSIONADA, com tudo (inclusive o preenchimento das zonas): o zip
        de fab/ é o da placa do git;
      - zip versionado x export da placa REGENERADA, sem o preenchimento das zonas (não determinístico):
        pads, trilhas, vias, serigrafia, máscara, pasta, contorno e furação são os que os scripts geram.
    """
    if not os.path.exists(zip_versionado):
        errs.append(f"{rotulo}: falta {os.path.relpath(zip_versionado, REPO)}")
        return 0
    with zipfile.ZipFile(zip_versionado) as z:
        a = {os.path.basename(n): z.read(n) for n in z.namelist() if not n.endswith("/")}
    b = {}
    for root, _, files in os.walk(pasta_gerada):
        for f in files:
            b[f] = open(os.path.join(root, f), "rb").read()
    for f in sorted(set(a) | set(b)):
        if f not in a or f not in b:
            errs.append(f"{rotulo}: {f} só {'no gerado' if f in b else 'no zip versionado'}")
            continue
        na, nb = normalizar(f, a[f], preenchimento), normalizar(f, b[f], preenchimento)
        if na != nb:
            errs.append(f"{rotulo}: {f} difere ({diferenca(na, nb)}; rode o export: o zip de fab/ está velho)")
    return len(a)


def comparar_bytes(rotulo, dir_a, dir_b, nomes, errs):
    for f in nomes:
        a, b = os.path.join(dir_a, f), os.path.join(dir_b, f)
        if not (os.path.exists(a) and os.path.exists(b) and filecmp.cmp(a, b, shallow=False)):
            errs.append(f"{rotulo}{f} difere do gerado")


# Mesmos parâmetros de scripts/export_fab.sh e botao_hotswap/scripts/build.sh (Gerber + furação).
GERBER_ARGS = ["--layers", "F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts",
               "--subtract-soldermask", "--use-drill-file-origin"]
DRILL_ARGS = ["--format", "excellon", "--excellon-separate-th", "--generate-map", "--map-format", "gerberx2",
              "--drill-origin", "plot"]


def exportar_versionada(pcb, tmp, nome):
    """Gerber e furação da placa VERSIONADA (copiada para o temporário: o export não toca no repositório)."""
    pasta = os.path.join(tmp, nome)
    os.makedirs(pasta)
    copia = os.path.join(pasta, "placa")
    os.makedirs(copia)
    destino = os.path.join(copia, os.path.basename(pcb))
    shutil.copy(pcb, destino)
    saida = os.path.join(pasta, "gerber") + os.sep
    run(["kicad-cli", "pcb", "export", "gerbers", *GERBER_ARGS, "-o", saida, destino], copia)
    run(["kicad-cli", "pcb", "export", "drill", *DRILL_ARGS, "-o", saida, destino], copia)
    return saida


def conferir_carrier(tmp, hw2, errs):
    print("regenerando a carrier em", hw2, "(build.sh)...")
    run(["bash", "scripts/build.sh"], hw2)
    fab2 = os.path.join(tmp, "fab")
    run(["bash", "scripts/export_fab.sh", "--so-csv", fab2], hw2)
    ger2 = os.path.join(tmp, "gerber")
    run(["bash", "scripts/export_fab.sh", "--so-gerber", ger2], hw2)

    comparar_bytes("", HW, hw2, BYTE_FILES, errs)
    pretty = f"{P}.pretty"
    nomes = sorted(set(os.listdir(os.path.join(HW, pretty))) | set(os.listdir(os.path.join(hw2, pretty))))
    comparar_bytes(f"{pretty}/", os.path.join(HW, pretty), os.path.join(hw2, pretty), nomes, errs)

    c1, n1 = netlist(HW, P, os.path.join(tmp, "a.net"))
    c2, n2 = netlist(hw2, P, os.path.join(tmp, "b.net"))
    for r in sorted(set(c1) | set(c2)):
        if c1.get(r) != c2.get(r):
            errs.append(f"netlist: peça {r}: versionado {c1.get(r)} x gerado {c2.get(r)}")
    for n in sorted(set(n1) | set(n2)):
        if n1.get(n) != n2.get(n):
            errs.append(f"netlist: rede {n} difere")

    a = board_data(os.path.join(HW, f"{P}.kicad_pcb"))
    b = board_data(os.path.join(hw2, f"{P}.kicad_pcb"))
    comparar_placa("placa", a, b, errs)

    for f in sorted(x for x in os.listdir(fab2) if x.endswith(".csv")):
        fa = os.path.join(HW, "fab", f)
        if not os.path.exists(fa) or not filecmp.cmp(fa, os.path.join(fab2, f), shallow=False):
            errs.append(f"fab/{f} difere do gerado (rode scripts/export_fab.sh)")
    zipv = os.path.join(HW, "fab", f"gerbers-{P}.zip")
    comparar_gerbers("fab/gerbers x placa versionada", zipv,
                     exportar_versionada(os.path.join(HW, f"{P}.kicad_pcb"), tmp, "gerber_versionada"), errs)
    ng = comparar_gerbers("fab/gerbers x placa regenerada", zipv, ger2, errs, preenchimento=False)
    return (f"{len(c1)} peças, {len(n1)} redes, {len(a['pos'])} posições, {len(a['tracks'])} trilhas, "
            f"{len(a['vias'])} vias, {len(a['zones'])} zonas, fab/*.csv e {ng} arquivos de Gerber/furação iguais")


def conferir_hotswap(tmp, hw2, errs):
    hs1, hs2 = os.path.join(HW, HS), os.path.join(hw2, HS)
    print("regenerando a placa do botão hot-swap em", hs2, "...")
    run(["bash", "scripts/build.sh"], hs2)
    comparar_bytes(f"{HS}/", hs1, hs2, HS_BYTE_FILES, errs)
    pretty = f"{HS}.pretty"
    nomes = sorted(set(os.listdir(os.path.join(hs1, pretty))) | set(os.listdir(os.path.join(hs2, pretty))))
    comparar_bytes(f"{HS}/{pretty}/", os.path.join(hs1, pretty), os.path.join(hs2, pretty), nomes, errs)
    a = board_data(os.path.join(hs1, f"{HS}.kicad_pcb"))
    b = board_data(os.path.join(hs2, f"{HS}.kicad_pcb"))
    comparar_placa(f"{HS}/placa", a, b, errs)
    ger2 = os.path.join(tmp, "gerber_hs")
    with zipfile.ZipFile(os.path.join(hs2, "fab", f"gerbers-{HS}.zip")) as z:
        z.extractall(ger2)
    zipv = os.path.join(hs1, "fab", f"gerbers-{HS}.zip")
    comparar_gerbers(f"{HS}/fab/gerbers x placa versionada", zipv,
                     exportar_versionada(os.path.join(hs1, f"{HS}.kicad_pcb"), tmp, "gerber_hs_versionada"), errs)
    ng = comparar_gerbers(f"{HS}/fab/gerbers x placa regenerada", zipv, ger2, errs, preenchimento=False)
    return f"{len(a['pos'])} peças, {len(a['tracks'])} trilhas e {ng} arquivos de Gerber/furação iguais"


def main():
    keep = "--manter" in sys.argv
    tmp = tempfile.mkdtemp(prefix="leverless_regen.")
    errs = []
    try:
        hw2 = os.path.join(tmp, "hardware")
        shutil.copytree(HW, hw2, ignore=shutil.ignore_patterns("fab", "renders", "__pycache__"))
        os.makedirs(os.path.join(tmp, "docs"))
        shutil.copy(os.path.join(REPO, "docs", "pinout.md"), os.path.join(tmp, "docs", "pinout.md"))
        pins_h = os.path.join(REPO, "firmware", "include", "pins.h")
        if os.path.exists(pins_h):   # o gerador confere a trava e o I2C com ele (A-P2.41)
            os.makedirs(os.path.join(tmp, "firmware", "include"))
            shutil.copy(pins_h, os.path.join(tmp, "firmware", "include", "pins.h"))
        env_tmp = os.path.join(tmp, "t")
        os.makedirs(env_tmp)
        os.environ["TMPDIR"] = env_tmp
        resumo = conferir_carrier(tmp, hw2, errs)
        resumo_hs = "não conferida (--sem-hotswap)"
        if "--sem-hotswap" not in sys.argv:
            resumo_hs = conferir_hotswap(tmp, hw2, errs)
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
    print(f"conferir_regeneracao: OK (carrier: {resumo}; {HS}: {resumo_hs})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
