// A-P2.43: o mock do /api/estado do wifi.spec.ts (test/e2e/estado-wifi.mjs)
// tem exatamente as chaves que formatStatusJson (web_api.cpp) escreve, e as
// chaves que o app.js do Wi-Fi lê existem no firmware.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { estadoWifi, TRAVAMENTO_WIFI } from "./e2e/estado-wifi.mjs";

const raiz = new URL("../../../", import.meta.url);
const ler = (c) => readFileSync(new URL(c, raiz), "utf8");

// Chaves de um trecho C++ com j.add("...\"chave\":..."), j.array/j.hist("chave").
function chavesCpp(trecho) {
  const k = new Set();
  for (const m of trecho.matchAll(/\\"([a-z0-9_]+)\\":/g)) k.add(m[1]);
  for (const m of trecho.matchAll(/j\.(?:array|hist)\("([a-z0-9_]+)"/g)) k.add(m[1]);
  return k;
}

function chavesJs(o, k = new Set()) {
  for (const [nome, v] of Object.entries(o)) {
    k.add(nome);
    if (v && typeof v === "object" && !Array.isArray(v)) chavesJs(v, k);
  }
  return k;
}

const cpp = ler("firmware/lib/core/src/web_api.cpp");
const inicio = cpp.indexOf("size_t formatStatusJson(");
const fim = cpp.indexOf("size_t formatInfoJson(");
const doFirmware = chavesCpp(cpp.slice(inicio, fim));
// O "hist" escreve p50/p99/max/n por dentro (JsonOut::hist).
for (const k of ["p50", "p99", "max", "n"]) doFirmware.add(k);

test("mock do /api/estado = chaves de formatStatusJson", () => {
  assert.ok(inicio > 0 && fim > inicio, "formatStatusJson não achado");
  const doMock = chavesJs({ ...estadoWifi(), travamento: TRAVAMENTO_WIFI });
  assert.deepEqual([...doMock].filter((k) => !doFirmware.has(k)).sort(), [], "chaves do mock que o firmware não manda");
  assert.deepEqual([...doFirmware].filter((k) => !doMock.has(k)).sort(), [], "chaves do firmware que faltam no mock");
});

test("o app.js do Wi-Fi só lê chaves que o firmware manda", () => {
  const app = ler("firmware/web/app.js");
  const js = app.slice(app.indexOf("function mostrarEstado(e)"), app.indexOf("function mostrarTravamento("));
  assert.ok(js.length > 100, "mostrarEstado não achado");
  const lidas = new Set([...js.matchAll(/\be\.([a-z][a-z0-9_]*)\b/g)].map((m) => m[1]));
  for (const k of lidas) {
    if (["fisico", "saida"].includes(k) || doFirmware.has(k)) continue;
    assert.fail(`app.js lê e.${k}, que formatStatusJson não escreve`);
  }
});
