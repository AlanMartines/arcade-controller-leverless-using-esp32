// Idioma das páginas do site sem servidor próprio (treino, overlay e
// visualizador; A-P3.40): toda marca data-t/data-t-rotulo do HTML tem o
// texto em inglês, e toda chave usada em t("...") existe nos dois idiomas.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const DOCS = new URL("../../../../docs/", import.meta.url);

for (const pagina of ["treino", "overlay", "visualizador"]) {
  test(`${pagina}: textos em inglês completos`, async () => {
    const html = readFileSync(new URL(`${pagina}/index.html`, DOCS), "utf8");
    const app = readFileSync(new URL(`${pagina}/app.js`, DOCS), "utf8");
    const { HTML_EN, TX } = await import(new URL(`${pagina}/textos.js`, DOCS));
    const marcas = new Set([...html.matchAll(/data-t(?:-rotulo)?="([^"]+)"/g)].map((m) => m[1]));
    for (const k of marcas) assert.ok(HTML_EN[k], `${pagina}: falta HTML_EN.${k}`);
    for (const k of Object.keys(HTML_EN)) assert.ok(marcas.has(k), `${pagina}: HTML_EN.${k} sem uso no HTML`);
    const chaves = new Set([...app.matchAll(/\bt\(\s*["']([A-Za-z0-9_]+)["']/g)].map((m) => m[1]));
    for (const k of chaves) {
      assert.ok(Array.isArray(TX[k]) && TX[k].length === 2 && TX[k].every(Boolean), `${pagina}: TX.${k}`);
    }
    // Ternários t(x ? "a" : "b"): as duas chaves.
    for (const m of app.matchAll(/\bt\([^)]*\?\s*["']([A-Za-z0-9_]+)["']\s*:\s*["']([A-Za-z0-9_]+)["']/g)) {
      for (const k of [m[1], m[2]]) assert.ok(TX[k], `${pagina}: TX.${k}`);
    }
    assert.match(html, /id="trocar-idioma"/, `${pagina}: link para o outro idioma`);
  });
}
