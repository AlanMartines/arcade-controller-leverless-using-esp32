// Contrato do protocolo 3 contra os vetores fixos que o C++ também confere
// (firmware/test/vetores/protocolo3.json). Rodar: cd firmware/web && node --test
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import * as P from "../protocolo.js";

const V = JSON.parse(readFileSync(new URL("../../test/vetores/protocolo3.json", import.meta.url), "utf8"));
const hex = (s) => P.deHex(s);

test("constantes batem com os vetores", () => {
  assert.equal(P.PROTOCOLO, V.protocolo);
  assert.equal(P.FORMATO, V.formato_config);
  assert.deepEqual(P.BOTOES, V.botoes);
  assert.equal(P.ID.info, V.ids.info);
  assert.equal(P.ID.perfil, V.ids.perfil0);
  assert.equal(P.ID.comando, V.ids.comando);
  assert.equal(P.ID.estatisticas, V.ids.estatisticas);
  for (const k of ["info", "perfil", "comando", "estatisticas", "config"]) assert.equal(P.TAM[k], V.tamanhos[k], k);
  assert.equal(P.TAM.configV2, V.tamanhos.config_v2);
  assert.equal(P.TAM.configV1, V.tamanhos.config_v1);
  assert.deepEqual(P.LAYOUT_HID[0], V.hid_layout.dinput);
  assert.deepEqual(P.LAYOUT_HID[1], V.hid_layout.android);
});

test("padrão de fábrica = vetor", () => {
  const v = V.config.find((c) => c.nome === "padrao de fabrica");
  assert.deepEqual(P.configPadrao(), v.espera);
  assert.equal(P.paraHex(P.codificarConfig(P.configPadrao())), v.hex);
});

for (const v of V.config) {
  test(`config: ${v.nome}`, () => {
    if (v.valido) {
      const c = P.decodificarConfig(hex(v.hex));
      assert.deepEqual(c, v.espera);
      assert.ok(P.configValida(c));
      assert.equal(P.paraHex(P.codificarConfig(c)), v.reencode_hex);
      // ida e volta pelo formato 3
      assert.deepEqual(P.decodificarConfig(P.codificarConfig(c)), c);
    } else {
      assert.throws(() => P.decodificarConfig(hex(v.hex)), (e) => {
        assert.equal(Boolean(e.somenteLeitura), Boolean(v.somente_leitura));
        return true;
      });
    }
  });
}

for (const v of V.info) {
  test(`info: ${v.nome}`, () => {
    const b = hex(v.hex);
    const i = P.decodificarInfo(b);
    const { perfis, ...global } = v.config;
    assert.deepEqual(i.global, global);
    assert.equal(i.estado, v.estado);
    assert.equal(i.situacao, v.situacao);
    assert.equal(i.nPerfis, P.N_PERFIS);
    assert.deepEqual(i.avisos, perfis.map(P.conformidade));
    const ida = P.codificarInfo(v.config, { estado: v.estado, situacao: v.situacao });
    assert.equal(ida.length, P.TAM.info);
    ida.forEach((x, k) => {
      if (!v.ignorar_bytes.includes(k)) assert.equal(x, b[k], `byte ${k}`);
    });
  });
}

test("info: protocolo errado é recusado", () => {
  const b = hex(V.info[0].hex);
  b[0] = 2;
  assert.throws(() => P.decodificarInfo(b), /antigo/);
  b[0] = 4;
  assert.throws(() => P.decodificarInfo(b), /mais novo/);
  assert.throws(() => P.decodificarInfo(b.subarray(0, 23)));
});

for (const v of V.perfil) {
  test(`perfil: ${v.nome}`, () => {
    assert.equal(P.paraHex(P.codificarPerfil(v.perfil)), v.hex);
    assert.deepEqual(P.decodificarPerfil(hex(v.hex)), v.perfil);
  });
}

test("perfil: inválidos", () => {
  const b = hex(V.perfil[0].hex);
  assert.throws(() => P.decodificarPerfil(b.subarray(0, 18)));
  for (const [i, x] of [[0, 5], [1, 3], [2, 17], [19, 2]]) {
    const m = b.slice();
    m[i] = x;
    assert.throws(() => P.decodificarPerfil(m), `byte ${i} = ${x}`);
  }
  // formato 1/2 (19 bytes): sem 4 direções
  assert.equal(P.decodificarPerfil(b.subarray(0, 19)).quatro_direcoes, false);
});

test("comandos", () => {
  const nomes = { aplicar: "aplicar", salvar_reiniciar: "salvarReiniciar", fabrica: "fabrica", gravador: "gravador",
    medir_liga: "medirLiga", medir_desliga: "medirDesliga", zerar_telemetria: "zerar" };
  for (const v of V.comando) {
    assert.equal(P.CMD[nomes[v.nome]], v.comando, v.nome);
    assert.equal(P.paraHex(P.codificarComando(v.comando)), v.hex);
  }
});

test("respostas do comando", () => {
  const nomes = { ocioso: "ocioso", aceito: "aceito", travado: "travado", aguardando_confirmacao: "aguardando",
    confirmacao_expirou: "expirou", comando_desconhecido: "desconhecido", magico_ou_protocolo_errado: "magico",
    invalido: "invalido", executado: "executado" };
  for (const v of V.resposta_comando) {
    assert.equal(P.SIT[nomes[v.nome]], v.situacao, v.nome);
    assert.equal(P.decodificarResposta(hex(v.hex)), v.situacao);
  }
  assert.throws(() => P.decodificarResposta(hex("4c560203")));
  assert.throws(() => P.decodificarResposta(hex("00560303")));
  assert.throws(() => P.decodificarResposta(hex("4c5603")));
});

for (const v of V.estatisticas) {
  test(`estatísticas: ${v.nome}`, () => {
    const s = P.decodificarEstatisticas(hex(v.hex));
    const sat = (x) => Math.min(x, 0xffff);
    const h = (x) => ({ p50: sat(x.p50), p99: sat(x.p99), max: sat(x.max), n: x.n });
    const c = v.campos;
    assert.deepEqual(s, {
      estado: c.estado, voltas_s: c.voltas_s, laco: h(c.laco), aperto: h(c.aperto), soltura: h(c.soltura),
      heap_min: c.heap_min, pilha_min: c.pilha_min.map(sat), ligado_s: c.ligado_s, rejeitados: sat(c.rejeitados),
    });
    const b = hex(v.hex);
    b[0] = 2;
    assert.throws(() => P.decodificarEstatisticas(b));
    assert.throws(() => P.decodificarEstatisticas(hex(v.hex).subarray(0, 55)));
  });
}

test("conformidade", () => {
  const p = P.perfilPadrao();
  assert.equal(P.conformidade(p), 0);
  p.remap[4] = 0; // B1 -> Cima: Cima duplicado
  assert.equal(P.conformidade(p), 1);
  p.remap[5] = 4; // B2 -> B1 (B1 físico saiu): sem ataque duplicado
  assert.equal(P.conformidade(p), 1);
  p.remap[6] = 4; // B3 -> B1: B1 duplicado
  assert.equal(P.conformidade(p), 3);
  assert.deepEqual(P.nomesAvisos(3), ["DIRECAO_DUPLICADA", "ATAQUE_DUPLICADO"]);
  const q = P.perfilPadrao();
  q.remap[16] = 12; // A1 -> S1: não é ataque nem direção
  q.remap[15] = P.SEM_BOTAO;
  assert.equal(P.conformidade(q), 0);
});

test("backup: ida e volta e formato antigo", () => {
  const g3 = V.config.find((c) => c.nome === "golden_v3");
  const texto = P.gerarBackup(g3.espera, "2.1.0");
  const j = JSON.parse(texto);
  assert.equal(j.formato, 3);
  assert.equal(j.blob, g3.hex);
  assert.deepEqual(j.config, g3.espera);
  assert.deepEqual(P.lerBackup(texto), g3.espera);
  // o mesmo JSON que o firmware manda (só o que a página usa: blob)
  assert.deepEqual(P.lerBackup(`{"formato":3,"versao":"2.1.0","blob":"${g3.hex.toUpperCase()}","config":{}}`), g3.espera);
  const antigo = { formato: "leverless-config", versao: 2, modo: 1, trava: true, ativo: 2, rotacao: 3,
    perfis: V.config[1].espera.perfis.map(({ quatro_direcoes, ...p }) => p) };
  assert.deepEqual(P.lerBackup(JSON.stringify(antigo)), V.config[1].espera);
  assert.throws(() => P.lerBackup("{"), /JSON/);
  assert.throws(() => P.lerBackup("{}"));
  assert.throws(() => P.lerBackup('{"blob":"zz"}'));
  assert.throws(() => P.lerBackup(`{"blob":"${g3.hex.slice(0, -2)}"}`));
  assert.throws(() => P.lerBackup(JSON.stringify({ ...antigo, rotacao: 4 })));
});

test("relatório do WebHID com e sem o byte de ID", () => {
  const dados = Uint8Array.from([1, 2, 3, 4]);
  const comId = new DataView(Uint8Array.from([7, 1, 2, 3, 4]).buffer);
  assert.deepEqual(P.bytesDoRelatorio(comId, 7, 4), dados);
  assert.deepEqual(P.bytesDoRelatorio(new DataView(dados.buffer), 7, 4), dados);
});
