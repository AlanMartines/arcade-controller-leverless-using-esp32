// Leitor de GLB (glTF 2.0 binário) próprio, sem GLTFLoader nem importmap.
// Suporta o que o gerador do projeto produz: malhas com POSITION, NORMAL e
// índices, materiais PBR com baseColorFactor, metallicFactor e
// roughnessFactor, e nós com matrix ou translation/rotation/scale.

import {
  BufferAttribute, BufferGeometry, Group, Matrix4, Mesh, MeshStandardMaterial,
  Quaternion, Vector3, DoubleSide, FrontSide,
} from './vendor/three.module.js';

const MAGIC_GLTF = 0x46546c67;   // "glTF"
const CHUNK_JSON = 0x4e4f534a;   // "JSON"
const CHUNK_BIN = 0x004e4942;    // "BIN\0"

const TIPO_COMPONENTE = {
  5120: Int8Array, 5121: Uint8Array, 5122: Int16Array,
  5123: Uint16Array, 5125: Uint32Array, 5126: Float32Array,
};
const TAMANHO_TIPO = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4, MAT2: 4, MAT3: 9, MAT4: 16 };

// Os primeiros bytes de um arquivo gzip.
export function ehGzip(bytes) {
  return bytes.length > 2 && bytes[0] === 0x1f && bytes[1] === 0x8b;
}

// Baixa o modelo; se vier comprimido (.glb.gz), descomprime no navegador.
export async function baixarModelo(url, aoProgresso) {
  const resp = await fetch(url);
  if (!resp.ok) throw new Error(`HTTP ${resp.status} ao baixar ${url}`);
  const total = Number(resp.headers.get('content-length')) || 0;
  const leitor = resp.body.getReader();
  const partes = [];
  let recebido = 0;
  for (;;) {
    const { done, value } = await leitor.read();
    if (done) break;
    partes.push(value);
    recebido += value.length;
    if (aoProgresso) aoProgresso(recebido, total);
  }
  let bytes = new Uint8Array(recebido);
  let pos = 0;
  for (const p of partes) { bytes.set(p, pos); pos += p.length; }
  // O servidor pode já ter descomprimido (Content-Encoding: gzip).
  if (ehGzip(bytes)) {
    if (typeof DecompressionStream === 'undefined') {
      throw new Error('Este navegador não descomprime gzip (DecompressionStream).');
    }
    const fluxo = new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'));
    bytes = new Uint8Array(await new Response(fluxo).arrayBuffer());
  }
  return bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength);
}

function lerCabecalho(buffer) {
  const dv = new DataView(buffer);
  if (dv.getUint32(0, true) !== MAGIC_GLTF) throw new Error('Arquivo não é GLB.');
  if (dv.getUint32(4, true) !== 2) throw new Error('Só glTF 2.0 é suportado.');
  let json = null;
  let bin = null;
  let pos = 12;
  while (pos < dv.byteLength) {
    const tam = dv.getUint32(pos, true);
    const tipo = dv.getUint32(pos + 4, true);
    const ini = pos + 8;
    if (tipo === CHUNK_JSON) {
      json = JSON.parse(new TextDecoder().decode(new Uint8Array(buffer, ini, tam)));
    } else if (tipo === CHUNK_BIN) {
      bin = buffer.slice(ini, ini + tam);
    }
    pos = ini + tam;
  }
  if (!json) throw new Error('GLB sem bloco JSON.');
  return { json, bin };
}

// Copia o accessor para um array tipado novo (alinhado, sem intercalação).
function lerAccessor(gltf, bin, indice) {
  const acc = gltf.accessors[indice];
  const Tipo = TIPO_COMPONENTE[acc.componentType];
  const nComp = TAMANHO_TIPO[acc.type];
  if (!Tipo || !nComp) throw new Error(`Accessor ${indice} com tipo não suportado.`);
  const saida = new Tipo(acc.count * nComp);
  if (acc.bufferView === undefined) return { dados: saida, nComp };   // só zeros
  const vista = gltf.bufferViews[acc.bufferView];
  if ((vista.buffer ?? 0) !== 0 || !bin) throw new Error('Só o buffer interno do GLB é suportado.');
  const base = (vista.byteOffset || 0) + (acc.byteOffset || 0);
  const tamElem = Tipo.BYTES_PER_ELEMENT * nComp;
  const passo = vista.byteStride || tamElem;
  if (passo === tamElem) {
    saida.set(new Tipo(bin.slice(base, base + acc.count * tamElem)));
  } else {
    const dv = new DataView(bin);
    const leitores = {
      5120: (o) => dv.getInt8(o), 5121: (o) => dv.getUint8(o),
      5122: (o) => dv.getInt16(o, true), 5123: (o) => dv.getUint16(o, true),
      5125: (o) => dv.getUint32(o, true), 5126: (o) => dv.getFloat32(o, true),
    };
    const ler = leitores[acc.componentType];
    for (let i = 0; i < acc.count; i++) {
      for (let c = 0; c < nComp; c++) {
        saida[i * nComp + c] = ler(base + i * passo + c * Tipo.BYTES_PER_ELEMENT);
      }
    }
  }
  return { dados: saida, nComp };
}

function criarMaterial(def) {
  const pbr = (def && def.pbrMetallicRoughness) || {};
  const cor = pbr.baseColorFactor || [0.8, 0.8, 0.8, 1];
  const mat = new MeshStandardMaterial({
    metalness: pbr.metallicFactor ?? 1,
    roughness: pbr.roughnessFactor ?? 1,
    side: def && def.doubleSided ? DoubleSide : FrontSide,
    transparent: cor[3] < 1,
    opacity: cor[3],
  });
  // baseColorFactor é linear, que é o espaço de trabalho do Three.js.
  mat.color.setRGB(cor[0], cor[1], cor[2]);
  mat.name = (def && def.name) || '';
  return mat;
}

function matrizDoNo(no) {
  const m = new Matrix4();
  if (no.matrix) return m.fromArray(no.matrix);
  const t = new Vector3(...(no.translation || [0, 0, 0]));
  const r = new Quaternion(...(no.rotation || [0, 0, 0, 1]));
  const s = new Vector3(...(no.scale || [1, 1, 1]));
  return m.compose(t, r, s);
}

// Converte o GLB num Group do Three.js. Cada nó vira um Group com o nome do
// nó, contendo uma Mesh por primitiva.
export function lerGLB(buffer) {
  const { json: gltf, bin } = lerCabecalho(buffer);
  const materiais = (gltf.materials || []).map(criarMaterial);
  const padrao = criarMaterial(null);

  const malhas = (gltf.meshes || []).map((malha) => malha.primitives.map((prim) => {
    if ((prim.mode ?? 4) !== 4) throw new Error('Só triângulos (mode 4) são suportados.');
    const geo = new BufferGeometry();
    const pos = lerAccessor(gltf, bin, prim.attributes.POSITION);
    geo.setAttribute('position', new BufferAttribute(pos.dados, pos.nComp));
    if (prim.attributes.NORMAL !== undefined) {
      const nor = lerAccessor(gltf, bin, prim.attributes.NORMAL);
      geo.setAttribute('normal', new BufferAttribute(nor.dados, nor.nComp));
    }
    if (prim.indices !== undefined) {
      geo.setIndex(new BufferAttribute(lerAccessor(gltf, bin, prim.indices).dados, 1));
    }
    if (!geo.getAttribute('normal')) geo.computeVertexNormals();
    geo.computeBoundingBox();
    return { geo, mat: prim.material !== undefined ? materiais[prim.material] : padrao };
  }));

  function montarNo(indice) {
    const no = gltf.nodes[indice];
    const grupo = new Group();
    grupo.name = no.name || `no_${indice}`;
    grupo.applyMatrix4(matrizDoNo(no));
    if (no.mesh !== undefined) {
      for (const { geo, mat } of malhas[no.mesh]) {
        const m = new Mesh(geo, mat);
        m.name = grupo.name;
        grupo.add(m);
      }
    }
    for (const filho of no.children || []) grupo.add(montarNo(filho));
    return grupo;
  }

  const raiz = new Group();
  const cena = (gltf.scenes || [])[gltf.scene ?? 0];
  // extras da cena (ex.: visualizador.fio_fixo_m, de case/glb_web.py) em
  // userData, como o GLTFLoader do Three.js faz.
  if (cena && cena.extras && typeof cena.extras === 'object') raiz.userData = { ...cena.extras };
  const nos = cena ? cena.nodes : (gltf.nodes || []).map((_, i) => i);
  for (const i of nos) raiz.add(montarNo(i));
  return raiz;
}

// Limites dos fios (metros) que o case/glb_web.py grava em
// scenes[0].extras.visualizador; null se faltam ou não fazem sentido (o
// app.js usa então as constantes dele).
export function limitesDosFios(userData) {
  const v = userData && userData.visualizador;
  const ok = (x) => typeof x === 'number' && Number.isFinite(x) && x > 0 && x < 1;
  if (!v || !ok(v.fio_fixo_m) || !ok(v.fio_sobe_m) || v.fio_sobe_m <= v.fio_fixo_m) return null;
  return { fixo: v.fio_fixo_m, sobe: v.fio_sobe_m };
}
