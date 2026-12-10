// Lógica do overlay (docs/overlay) e do treino (docs/treino), em node (roda
// no "node --test" de firmware/web, sem navegador). As páginas em si são
// testadas no Chromium pelos *.spec.ts desta pasta.
//
// Também confere que docs/overlay/layouts.js é a cópia fiel de
// case/layouts/*.json. Para regravar depois de mudar um layout:
//   ATUALIZAR_LAYOUTS=1 node --test test/e2e/overlay-treino.test.mjs   (de firmware/web)

import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync, readdirSync, writeFileSync } from "node:fs";

import * as O from "../../../../docs/overlay/overlay.js";
import * as T from "../../../../docs/treino/treino.js";
import * as P from "../../protocolo.js";

const RAIZ = new URL("../../../../", import.meta.url);
const V = JSON.parse(readFileSync(new URL("firmware/test/vetores/protocolo4.json", RAIZ), "utf8"));
const B = Object.fromEntries(O.BOTOES.map((n, i) => [n, 1 << i]));

// ------------------------------------------------------------- layouts --

function gerarLayouts() {
  const pasta = new URL("case/layouts/", RAIZ);
  const nomes = readdirSync(pasta).filter((f) => f.endsWith(".json")).sort();
  const todos = {};
  for (const f of nomes) {
    const j = JSON.parse(readFileSync(new URL(f, pasta), "utf8"));
    todos[j.nome] = j;
  }
  return "// GERADO de case/layouts/*.json por firmware/web/test/e2e/overlay-treino.test.mjs\n" +
    "// (ATUALIZAR_LAYOUTS=1 node --test test/e2e/overlay-treino.test.mjs, de firmware/web).\n" +
    "// Não edite à mão. mm no plano do tampo, origem no centro do LEFT, x para a\n" +
    "// direita, y para trás; formato em case/README.md#layouts.\n" +
    `export const LAYOUTS = ${JSON.stringify(todos, null, 1)};\n`;
}

test("docs/overlay/layouts.js = case/layouts/*.json", () => {
  const destino = new URL("docs/overlay/layouts.js", RAIZ);
  const novo = gerarLayouts();
  if (process.env.ATUALIZAR_LAYOUTS) writeFileSync(destino, novo);
  assert.equal(readFileSync(destino, "utf8"), novo, "rode com ATUALIZAR_LAYOUTS=1 para regravar");
});

test("todo layout tem os 17 botões do firmware e coordenadas utilizáveis", async () => {
  const { LAYOUTS } = await import("../../../../docs/overlay/layouts.js");
  assert.ok(Object.keys(LAYOUTS).length >= 5);
  for (const [nome, l] of Object.entries(LAYOUTS)) {
    assert.deepEqual(Object.keys(l.botoes).sort(), [...O.BOTOES].sort(), nome);
    const { pecas } = O.pecasDoLayout(l);
    for (const p of pecas) assert.ok(Number.isFinite(p.x) && Number.isFinite(p.y) && p.d > 0 && p.bit >= 0, `${nome} ${p.nome}`);
    // Nenhum par de botões sobreposto.
    for (let i = 0; i < pecas.length; i++) {
      for (let j = i + 1; j < pecas.length; j++) {
        const a = pecas[i];
        const b = pecas[j];
        assert.ok(Math.hypot(a.x - b.x, a.y - b.y) >= (a.d + b.d) / 2, `${nome}: ${a.nome} sobre ${b.nome}`);
      }
    }
    const [, , w, h] = O.caixaDoLayout(O.pecasDoLayout(l));
    assert.ok(w > 100 && h > 60, nome);
  }
  const al = O.pecasDoLayout(LAYOUTS.hitbox, true);
  assert.ok(al.haste);
  assert.equal(al.pecas.length, 13); // 8 Vewlix + 5 auxiliares; direções na alavanca
});

// ------------------------------------------------------------- notação --

test("notação numérica igual ao input_history.cpp", () => {
  assert.equal(O.direcaoNumerica(0), 5);
  assert.equal(O.direcaoNumerica(B.DOWN), 2);
  assert.equal(O.direcaoNumerica(B.DOWN | B.RIGHT), 3);
  assert.equal(O.direcaoNumerica(B.UP | B.LEFT), 7);
  assert.equal(O.direcaoNumerica(B.LEFT | B.RIGHT), 5);
  assert.equal(O.direcaoNumerica(B.LEFT | B.RIGHT | B.UP), 8);
  assert.equal(O.textoEntrada({ dir: 6, botoes: B.B1 | B.B2 }), "6+B1+B2");

  // Mesmo caso de firmware/test/test_v3/test_main.cpp (InputHistory), com o
  // relógio em ms (o firmware divide µs por 1000).
  const h = new O.Historico();
  let t = 1000000;
  const at = (m, dt) => h.atualizar(m, (t += dt) / 1000);
  h.atualizar(0, t / 1000);
  at(B.DOWN, 16000);
  at(B.DOWN | B.RIGHT, 16000);
  at(B.RIGHT, 17000);
  at(B.RIGHT | B.B3, 5000);
  assert.equal(at(B.RIGHT | B.B3, 5000), false); // segurando: nada novo
  assert.equal(h.entradas.length, 4);
  assert.equal(h.linha(21), "2366+B3");
  assert.deepEqual(h.entradas[0], { dir: 6, botoes: B.B3, dtMs: 5 });
  assert.equal(h.entradas[3].dtMs, 16);
  // Neutro entre dois 6 some: "66" (dash). Pausa longa vira espaço.
  at(0, 50000);
  at(B.RIGHT, 30000);
  at(0, 30000);
  at(B.RIGHT, 30000);
  at(0, 900000);
  at(B.B1, 10000);
  assert.equal(h.linha(21), "2366+B366 5+B1");
  assert.equal(O.textoEntrada(h.entradas[0]), "5+B1");
  // Linha curta: corta as mais antigas.
  assert.equal(h.linha(8), "66 5+B1");
});

// --------------------------------------------------------------- UART --

test("quadro da UART do overlay: ida, volta e ressincronia", () => {
  const ler = O.criarLeitorSerial();
  const m1 = B.DOWN | B.B3;
  const m2 = (1 << 17) | B.A1; // Capture
  assert.deepEqual([...O.quadroSerial(m1)], [0xa5, 0x42, 0, 0, 0, 0x42]);
  // Quadro cortado pela FIFO cheia, lixo e dois quadros inteiros em pedaços.
  const fluxo = [0xa5, 0x42, 0x00, 0x13, 0x37, ...O.quadroSerial(m1), 0x00, ...O.quadroSerial(m2)];
  const saida = [...ler(fluxo.slice(0, 7)), ...ler(fluxo.slice(7))];
  assert.deepEqual(saida, [m1, m2]);
  assert.ok(ler.descartados() >= 6);
  // Máscara com 0xA5 dentro também passa.
  const m3 = 0xa5 | (0xa5 << 8);
  assert.deepEqual(ler(O.quadroSerial(m3)), [m3]);
});

// ------------------------------------------------------------ Gamepad --

test("Gamepad API standard → bits do firmware (consoles.cpp, XInput)", () => {
  const botoes = (lista) => Array.from({ length: 17 }, (_, i) => ({ pressed: lista.includes(i), value: lista.includes(i) ? 1 : 0 }));
  assert.equal(O.mascaraDoGamepad({ buttons: botoes([0]), axes: [0, 0, 0, 0] }), B.B1);
  assert.equal(O.mascaraDoGamepad({ buttons: botoes([2, 7]), axes: [0, 0, 0, 0] }), B.B3 | B.R2);
  assert.equal(O.mascaraDoGamepad({ buttons: botoes([8, 9, 16]), axes: [0, 0, 0, 0] }), B.S1 | B.S2 | B.A1);
  assert.equal(O.mascaraDoGamepad({ buttons: botoes([12, 15]), axes: [0, 0, 0, 0] }), B.UP | B.RIGHT);
  assert.equal(O.mascaraDoGamepad({ buttons: botoes([]), axes: [-1, 1, 0, 0] }), B.LEFT | B.DOWN);
  assert.equal(O.mascaraDoGamepad({ buttons: botoes([]), axes: [0, 0, 1, -1] }), B.RIGHT | B.UP);
});

test("opções pela URL", () => {
  const L = { hitbox: { alavanca: {} }, compacto: {} };
  assert.deepEqual(O.lerOpcoes("", L), { fonte: "gamepad", layout: "hitbox", alavanca: false, fundo: "transparente", historico: true, limpo: false, layout_hid: 0, lang: "" });
  const o = O.lerOpcoes("?fonte=serial&layout=compacto&alavanca=1&fundo=verde&historico=0&limpo=1&layout_hid=1&lang=en", L);
  assert.deepEqual(o, { fonte: "serial", layout: "compacto", alavanca: false, fundo: "verde", historico: false, limpo: true, layout_hid: 1, lang: "en" });
  const url = O.urlDasOpcoes("https://x/overlay/", { ...o, layout: "hitbox", alavanca: true });
  assert.deepEqual(O.lerOpcoes(new URL(url).search, L), { ...o, layout: "hitbox", alavanca: true, limpo: true });
});

test("botões: overlay e treino usam a lista do protocolo (A-P3.68)", () => {
  assert.deepEqual(O.BOTOES, P.BOTOES);
  assert.deepEqual(T.BOTOES.slice(0, P.BOTOES.length), P.BOTOES);
  assert.equal(T.BOTOES[17], "Capture");
});

test("Gamepad API sem mapeamento (modo HID): hat e layout HID (A-P2.17)", () => {
  // Hat do Chrome: eixo depois dos 6 analógicos, 8 posições em passos de 2/7.
  const ax = (hat) => [0, 0, 0, 0, 0, 0, hat];
  assert.equal(O.direcoesDoHat(ax(-1)), B.UP);
  assert.equal(O.direcoesDoHat(ax(-1 + 2 / 7)), B.UP | B.RIGHT);
  assert.equal(O.direcoesDoHat(ax(-1 + 4 / 7)), B.RIGHT);
  assert.equal(O.direcoesDoHat(ax(1 / 7)), B.DOWN);
  assert.equal(O.direcoesDoHat(ax(5 / 7)), B.LEFT);
  assert.equal(O.direcoesDoHat(ax(1)), B.UP | B.LEFT);
  assert.equal(O.direcoesDoHat(ax(9 / 7)), 0); // solto
  // Linux: HAT0X/HAT0Y como dois eixos.
  assert.equal(O.direcoesDoHat([0, 0, 0, 0, 0, 0, 1, 1]), B.DOWN | B.RIGHT);
  assert.equal(O.direcoesDoHat([0, 0, 0, 0, 0, 0, 0, 0]), 0);
  assert.equal(O.direcoesDoHat([0, 0, 0, 0, 0, 0]), null);
  assert.equal(O.direcoesDoHat([0, 0, 0, 0, 0, 0, 0.4]), null); // analógico, não hat
  // Botões pela ordem do layout HID: B1 é o botão 1 no PS3/DInput e o 0 no Android.
  const pad = (aperta, hat) => ({ buttons: Array.from({ length: 16 }, (_, i) => ({ pressed: aperta.includes(i) })), axes: ax(hat) });
  assert.equal(O.mascaraDoPadHid(pad([1], -1 + 4 / 7), 0), B.B1 | B.RIGHT);
  assert.equal(O.mascaraDoPadHid(pad([0], 9 / 7), 1), B.B1);
  // Sem hat: os dois primeiros eixos.
  assert.equal(O.mascaraDoPadHid({ buttons: [], axes: [0, 1] }, 0), B.DOWN);
});

// ------------------------------------------------------------- treino --

// Relatório 9 montado como o firmware (InputLog::fill + encodeHistory).
function rel9(revisao, entradas) {
  const b = new Uint8Array(P.TAM.historico);
  b[0] = revisao & 0xff;
  b[1] = revisao >> 8;
  b[2] = entradas.length;
  entradas.forEach(([m, dt], i) => {
    const o = 3 + 6 * i;
    const d = Math.min(dt, 0xffffff);
    b.set([m & 0xff, (m >> 8) & 0xff, (m >> 16) & 0xff, d & 0xff, (d >> 8) & 0xff, (d >> 16) & 0xff], o);
  });
  return b;
}

// Simula o InputLog do firmware: mudanças com tempo absoluto em µs.
function simular(mudancas, leituras) {
  const log = [];
  let rev = 0;
  let ultimo = 0;
  const linha = new T.LinhaDoTempo();
  linha.acrescentar(P.decodificarHistorico(rel9(0, []))); // primeira leitura
  let k = 0;
  for (const corte of leituras) {
    for (; k < mudancas.length && mudancas[k][1] <= corte; k++) {
      const [m, t] = mudancas[k];
      log.unshift([m, t - ultimo]);
      ultimo = t;
      rev++;
    }
    linha.acrescentar(P.decodificarHistorico(rel9(rev, log.slice(0, 10))));
  }
  return linha;
}

test("relatório 9: decodificador bate com os vetores do firmware", () => {
  for (const v of V.historico) {
    const h = P.decodificarHistorico(P.deHex(v.hex));
    assert.equal(h.revisao, v.campos.revisao, v.nome);
    assert.deepEqual(h.entradas.map((e) => [e.mascara, e.dt_us]),
      v.campos.entradas.map((e) => [e.mascara, Math.min(e.dt_us, 0xffffff)]), v.nome);
  }
});

test("linha do tempo: tempos absolutos, várias leituras e perda", () => {
  const D = B.DOWN, R = B.RIGHT;
  const mud = [[D, 1000], [D | R, 17000], [R, 33000], [R | B.B1, 41000], [0, 120000]];
  const l = simular(mud, [20000, 50000, 200000]);
  assert.deepEqual(l.eventos.map((e) => [e.mascara, e.t]), mud.map(([m, t]) => [m, t]));
  assert.equal(l.perdidas, 0);
  const mov = T.acharMovimentos(l.eventos, "236+P");
  assert.equal(mov.length, 1);
  assert.equal(mov[0].total, 40000);
  assert.deepEqual(mov[0].passos, [16000, 16000, 8000]);
  assert.equal(mov[0].botoes, B.B1);

  // 14 mudanças entre duas leituras: 4 perdidas.
  const muitas = Array.from({ length: 14 }, (_, i) => [i % 2 ? 0 : B.B2, 1000 * (i + 1)]);
  const l2 = simular(muitas, [500, 20000]);
  assert.equal(l2.perdidas, 4);
  assert.equal(l2.eventos[0].perda, 4);
  assert.equal(l2.eventos.length, 11);
});

test("linha do tempo: reconexão e reinício do controle não inventam perdas (A-P2.16)", () => {
  const l = new T.LinhaDoTempo();
  l.acrescentar(P.decodificarHistorico(rel9(500, [[B.B1, 10]])));
  l.acrescentar(P.decodificarHistorico(rel9(501, [[0, 2000], [B.B1, 10]])));
  assert.equal(l.perdidas, 0);
  // Reconectou (A-P2.16): a primeira leitura só ancora.
  l.reancorar();
  assert.deepEqual(l.acrescentar(P.decodificarHistorico(rel9(9000, [[B.B2, 10]]))), []);
  assert.equal(l.perdidas, 0);
  // Controle reiniciou sem a página perceber: a revisão volta para trás.
  assert.deepEqual(l.acrescentar(P.decodificarHistorico(rel9(1, [[B.B3, 10]]))), []);
  assert.equal(l.perdidas, 0);
  const novos = l.acrescentar(P.decodificarHistorico(rel9(2, [[0, 5000], [B.B3, 10]])));
  assert.deepEqual(novos.map((e) => e.mascara), [0]);
});

test("apertouAtaque: só borda de subida de ataque, ignorando perdas (A-P3.42)", () => {
  const ap = (novos, antes) => T.apertouAtaque(novos, antes).apertou;
  assert.equal(ap([{ mascara: B.DOWN }], 0), false);
  assert.equal(ap([{ mascara: B.B1 }], 0), true);
  assert.equal(ap([{ mascara: B.B1 }], B.B1), false); // já estava apertado
  assert.equal(ap([{ mascara: 0 }, { mascara: B.B2 }], B.B1), true);
  assert.equal(ap([{ mascara: B.B1, perda: 3 }], 0), false);
  assert.deepEqual(T.apertouAtaque([{ mascara: B.DOWN }, { mascara: B.DOWN | B.B3 }], 0), { apertou: true, mascara: B.DOWN | B.B3 });
});

test("movimentos, dash, plink, resumo e CSV", () => {
  const D = B.DOWN, R = B.RIGHT, L = B.LEFT;
  const ev = (lista) => {
    let t = 0;
    return lista.map(([m, dt]) => ({ t: (t += dt), dt, mascara: m }));
  };
  // 623 + B2 com a direção solta 2 ms antes do aperto (ainda vale).
  const dp = ev([[R, 0], [D, 15000], [D | R, 16000], [0, 10000], [B.B2, 2000]]);
  const r = T.acharMovimentos(dp, "623+P");
  assert.equal(r.length, 1);
  assert.equal(r[0].total, 43000);
  // 41236 completo.
  assert.equal(T.acharMovimentos(ev([[L, 0], [L | D, 10000], [D, 10000], [D | R, 10000], [R, 10000], [R | B.B4, 5000]]), "41236+P").length, 1);
  // Lento demais (> 1 s) não conta.
  assert.equal(T.acharMovimentos(ev([[D, 0], [D | R, 900000], [R, 200000], [R | B.B1, 1000]]), "236+P").length, 0);
  // 236 errado (sem a diagonal) não conta como 236.
  assert.equal(T.acharMovimentos(ev([[D, 0], [R, 16000], [R | B.B1, 1000]]), "236+P").length, 0);
  // Dash: 6, solta, 6.
  const dash = T.acharMovimentos(ev([[R, 0], [0, 50000], [R, 40000], [0, 300000]]), "656");
  assert.deepEqual(dash.map((x) => [x.total, x.passos]), [[90000, [50000, 40000]]]);
  // Plink: B1 e B2 com 17 ms; B1+B2 juntos = 0.
  const pl = T.acharPlinks(ev([[B.B1, 0], [B.B1 | B.B2, 17000], [0, 50000], [B.B3 | B.B4, 200000]]));
  assert.deepEqual(pl.map((x) => x.total), [17000, 0]);
  // Resumo.
  const s = T.resumo([10, 20, 30]);
  assert.deepEqual([s.n, s.media, s.desvio, s.min, s.max], [3, 20, 10, 10, 30]);
  assert.equal(T.textoTempo(T.QUADRO_US), "16,7 ms (1 quadro)");
  // CSV.
  const c = T.csv([...dp.slice(0, 2), { perda: 3, t: 31000 }]).trim().split("\n");
  assert.equal(c[0], "indice,t_us,dt_us,mascara_hex,direcao,botoes,obs");
  assert.equal(c[1], "0,0,0,0x000008,6,,");
  assert.equal(c[3], '2,31000,,,,,"3 entradas perdidas"');
});

test("treino e overlay só leem: nenhuma escrita ao controle", () => {
  for (const f of ["docs/treino/app.js", "docs/overlay/app.js"]) {
    const src = readFileSync(new URL(f, RAIZ), "utf8");
    assert.doesNotMatch(src, /sendFeatureReport|sendReport\(|\.write\(/, f);
    assert.doesNotMatch(src, /\.(innerHTML|outerHTML)\b|insertAdjacentHTML\(|document\.write\(/, f);
  }
});
