// Service worker do configurador (A-P3.44): todo arquivo que a página
// carrega (script, folha de estilo, ícone, manifest e os módulos importados,
// em cadeia) está na lista ARQUIVOS do docs/configurar/sw.js, e a VERSAO é a
// que o gerar_pagina.py calcula (ele confere o hash com --conferir).
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const PASTA = fileURLToPath(new URL("../../../docs/configurar/", import.meta.url));
const sw = fs.readFileSync(path.join(PASTA, "sw.js"), "utf8");
const ARQUIVOS = new Set(JSON.parse(`[${/const ARQUIVOS = \[([\s\S]*?)\];/.exec(sw)[1].trim().replace(/,\s*$/, "")}]`)
  .map((a) => path.posix.normalize(a.replace(/^\.\//, ""))));

function importados(rel, vistos = new Set()) {
  if (vistos.has(rel)) return vistos;
  vistos.add(rel);
  const src = fs.readFileSync(path.join(PASTA, rel), "utf8");
  for (const m of src.matchAll(/^\s*(?:import|export)\s[^;]*?from\s+["']([^"']+)["']/gm)) {
    if (/^https?:/.test(m[1])) continue;
    importados(path.posix.normalize(path.posix.join(path.posix.dirname(rel), m[1])), vistos);
  }
  return vistos;
}

test("sw.js: todo recurso local do index.html está no cache", () => {
  const html = fs.readFileSync(path.join(PASTA, "index.html"), "utf8");
  const refs = [...html.matchAll(/<(?:script|link)\b[^>]*\b(?:src|href)="([^"#?]+)"/g)].map((m) => m[1])
    .filter((r) => !/^(https?:|mailto:|data:)/.test(r));
  assert.ok(refs.length >= 3, "achou poucos recursos no index.html");
  for (const r of refs) assert.ok(ARQUIVOS.has(path.posix.normalize(r.replace(/^\.\//, ""))), `falta no sw.js: ${r}`);
});

test("sw.js: todo módulo importado (em cadeia a partir do app.js) está no cache", () => {
  const mods = importados("app.js");
  assert.ok(mods.size >= 6, [...mods].join(", "));
  for (const m of mods) assert.ok(ARQUIVOS.has(m), `falta no sw.js: ${m}`);
});

test("sw.js: VERSAO gerada pelo conteúdo (não à mão)", () => {
  assert.match(sw, /const VERSAO = "configurar-[0-9a-f]{12}";/);
});
