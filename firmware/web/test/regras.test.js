// Regras de torneio e presets: a tabela do JS (protocolo.js) tem de bater
// com docs/regras.json (DOCA) e com a seção "regras" dos vetores (gerada da
// tabela de lib/core/src/ruleset.h). Nenhum preset pode usar modo proibido.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import * as P from "../protocolo.js";

const raiz = new URL("../../../", import.meta.url);
const DOCS = JSON.parse(readFileSync(new URL("docs/regras.json", raiz), "utf8"));
const V = JSON.parse(readFileSync(new URL("firmware/test/vetores/protocolo4.json", raiz), "utf8"));

test("regras do JS = docs/regras.json", () => {
  assert.equal(P.REGRAS.length, DOCS.jogos.length);
  DOCS.jogos.forEach((j, i) => {
    const r = P.REGRAS[i];
    assert.equal(j.id, i, "jogos fora da ordem do enum");
    assert.equal(r.id, j.id);
    assert.equal(r.nome, j.nome);
    assert.deepEqual([...r.socd_permitidos].sort(), [...j.socd_permitidos].sort(), j.nome);
    assert.equal(r.quatro_direcoes, j.quatro_direcoes, j.nome);
    assert.equal(r.socd_recomendado, j.socd_recomendado, j.nome);
    assert.ok(j.socd_permitidos.includes(j.socd_recomendado), `${j.nome}: recomendado fora dos permitidos`);
  });
  for (const [k, nome] of Object.entries(DOCS.modos_socd)) assert.ok(Number(k) <= 4, nome);
});

test("regras do JS = vetores (ruleset.h)", () => {
  assert.equal(P.REGRAS.length, V.regras.length);
  V.regras.forEach((v, i) => {
    assert.equal(P.REGRAS[i].nome, v.nome);
    assert.deepEqual(P.REGRAS[i].socd_permitidos, v.socd_permitidos);
    assert.equal(P.REGRAS[i].quatro_direcoes, v.quatro_direcoes);
  });
});

test("nenhum preset usa modo proibido", () => {
  assert.ok(P.PRESETS.length >= 1);
  const jogos = new Set();
  for (const p of P.PRESETS) {
    const r = P.REGRAS[p.jogo_alvo];
    assert.ok(r && p.jogo_alvo > 0, `preset ${p.nome}: jogo-alvo ${p.jogo_alvo}`);
    assert.ok(r.socd_permitidos.includes(p.socd), `preset ${p.nome}: SOCD ${p.socd} proibido em ${r.nome}`);
    assert.equal(p.socd, r.socd_recomendado, `preset ${p.nome}: não usa o SOCD recomendado`);
    assert.ok(!p.quatro_direcoes || r.quatro_direcoes, `preset ${p.nome}: 4 direções proibido`);
    assert.ok(P.nomeValido(p.nome), `preset ${p.nome}: nome inválido`);
    assert.ok(!jogos.has(p.jogo_alvo), `preset repetido para o jogo ${p.jogo_alvo}`);
    jogos.add(p.jogo_alvo);
    // Aplicado a qualquer perfil, o perfil fica sem aviso de SOCD x regra.
    for (let i = 0; i < P.N_PERFIS; i++) {
      const c = P.aplicarPreset(P.configPadrao(), i, p, true);
      assert.equal(P.conformidade(c.perfis[i]) & 16, 0);
      assert.equal(c.trava, p.trava);
      assert.equal(c.perfis[i].jogo_alvo, p.jogo_alvo);
      assert.ok(P.configValida(c));
    }
  }
  // Todo jogo com regra tem preset.
  assert.deepEqual([...jogos].sort(), P.REGRAS.filter((r) => r.id > 0).map((r) => r.id));
});

test("aplicar preset não mexe no remapeamento nem nos outros perfis", () => {
  const c = P.configPadrao();
  c.perfis[1].remap[4] = 5;
  c.perfis[1].alternar = 16;
  const n = P.aplicarPreset(c, 1, P.PRESETS[0], false);
  assert.deepEqual(n.perfis[1].remap, c.perfis[1].remap);
  assert.equal(n.perfis[1].alternar, 16);
  assert.deepEqual(n.perfis[0], c.perfis[0]);
  assert.equal(n.trava, false);
  assert.equal(c.perfis[1].jogo_alvo, 0, "não pode mudar o original");
});
