// Visualizador 3D (docs/visualizador): o leitor de GLB próprio expõe os
// extras da cena e os limites dos fios vêm do GLB (A-P3.68), com as
// constantes do app.js como reserva.
import { test } from "node:test";
import assert from "node:assert/strict";
import { gunzipSync } from "node:zlib";
import { readFileSync } from "node:fs";

const PASTA = new URL("../../../../docs/visualizador/", import.meta.url);
const L = await import(new URL("leitor_glb.js", PASTA));

const abrir = (nome) => {
  const b = gunzipSync(readFileSync(new URL(nome, PASTA)));
  return L.lerGLB(b.buffer.slice(b.byteOffset, b.byteOffset + b.byteLength));
};

test("os dois modelos publicados trazem os limites dos fios nos extras da cena", () => {
  for (const nome of ["leverless.glb.gz", "arcade_stick.glb.gz"]) {
    const g = abrir(nome);
    const lim = L.limitesDosFios(g.userData);
    assert.ok(lim, `${nome}: sem scenes[0].extras.visualizador`);
    assert.ok(lim.fixo > 0.005 && lim.sobe < 0.05 && lim.sobe > lim.fixo, nome);
  }
});

test("limitesDosFios recusa extras ausentes ou incoerentes (cai nas constantes)", () => {
  assert.equal(L.limitesDosFios({}), null);
  assert.equal(L.limitesDosFios(undefined), null);
  assert.equal(L.limitesDosFios({ visualizador: { fio_fixo_m: 0.02, fio_sobe_m: 0.01 } }), null);
  assert.equal(L.limitesDosFios({ visualizador: { fio_fixo_m: "0.01", fio_sobe_m: 0.02 } }), null);
  assert.deepEqual(L.limitesDosFios({ visualizador: { fio_fixo_m: 0.01, fio_sobe_m: 0.02 } }), { fixo: 0.01, sobe: 0.02 });
});

test("o app.js do visualizador usa os limites do GLB e mantém o reserva", () => {
  const src = readFileSync(new URL("app.js", PASTA), "utf8");
  assert.match(src, /limitesDosFios\(modelo\.userData\)/);
  assert.match(src, /let FIO_FIXO = 0\.0133;/);
});
