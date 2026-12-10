"""Converte peças do CadQuery num GLB colorido para a web, com trimesh.

Genérico: recebe uma lista de (nome, peça CadQuery ou malha trimesh em mm,
cor sRGB 0–1, metálico, rugosidade) e grava um GLB com uma malha por peça, cada uma com o seu
material PBR, POSITION, NORMAL e índices. Converte de Z para cima em mm
(CAD) para Y para cima em metros (glTF): (x, y, z) -> (x, z, -y) / 1000.
"""
from __future__ import annotations

import gzip
import pathlib

import numpy as np
import trimesh
from trimesh.visual.material import PBRMaterial
from trimesh.visual.texture import TextureVisuals

# CAD (Z para cima, mm) -> glTF (Y para cima, m)
CAD_PARA_GLTF = np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0]], dtype=float) / 1000.0


def malha_da_peca(peca, tolerancia=0.15, angular=0.25) -> trimesh.Trimesh:
    """Tessela a peça face a face: cada face do CAD tem os seus vértices, então
    as normais ficam suaves dentro da face e marcadas nas arestas."""
    vs, ts, base = [], [], 0
    # Cópia sem a malha que o OpenCascade guarda na forma (por exemplo, da
    # exportação STL mais fina): assim o resultado não depende da ordem.
    forma = peca.val().copy(mesh=False)
    for face in forma.Faces():
        verts, tris = face.tessellate(tolerancia, angular)
        if not tris:
            continue
        vs.append(np.array([(v.x, v.y, v.z) for v in verts], dtype=float))
        ts.append(np.array(tris, dtype=np.int64) + base)
        base += len(verts)
    v = np.vstack(vs) @ CAD_PARA_GLTF.T
    f = np.vstack(ts)
    return trimesh.Trimesh(vertices=v, faces=f, process=False)


def srgb_para_linear(c: float) -> float:
    """glTF guarda baseColorFactor em espaço linear; as cores aqui são sRGB."""
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def exportar_glb(partes, destino: pathlib.Path, gz: pathlib.Path | None = None, extras: dict | None = None) -> dict:
    """partes = [(nome, peça, (r, g, b), metálico, rugosidade)]. extras vai em
    scenes[0].extras do glTF (no three.js: gltf.scene.userData)."""
    cena = trimesh.Scene()
    if extras:
        cena.metadata.update(extras)
    resumo = {}
    for nome, peca, cor, metal, rug in partes:
        if isinstance(peca, trimesh.Trimesh):  # malha pronta (detalhes_web.py), em mm
            m = trimesh.Trimesh(np.asarray(peca.vertices) @ CAD_PARA_GLTF.T,
                                np.asarray(peca.faces), process=False)
        else:
            m = malha_da_peca(peca)
        mat = PBRMaterial(name=nome, baseColorFactor=[*(srgb_para_linear(c) for c in cor), 1.0],
                          metallicFactor=metal, roughnessFactor=rug, doubleSided=False)
        m.visual = TextureVisuals(material=mat)
        cena.add_geometry(m, node_name=nome, geom_name=nome)
        resumo[nome] = len(m.faces)
    dados = cena.export(file_type="glb", include_normals=True)
    destino.parent.mkdir(parents=True, exist_ok=True)
    destino.write_bytes(dados)
    if gz is not None:
        gz.parent.mkdir(parents=True, exist_ok=True)
        gz.write_bytes(gzip.compress(dados, compresslevel=9, mtime=0))
    return resumo
