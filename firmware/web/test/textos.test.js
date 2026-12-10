// i18n (pt/en): toda chave usada existe nos dois idiomas, todo data-t do
// HTML tem inglês, sem chave sobrando; e nenhuma página usa innerHTML
// (Trusted Types na CSP).
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { COMUNS, escolherIdioma, criarT } from "../textos.js";

const raiz = new URL("../../../", import.meta.url);
const ler = (c) => readFileSync(new URL(c, raiz), "utf8");
const { HTML_EN: CONF_HTML, TX: CONF_TX } = await import(new URL("docs/configurar/textos-configurador.js", raiz));

// Chaves data-t, data-t-rotulo e data-t-dica de um HTML.
function chavesHtml(html) {
  return new Set([...html.matchAll(/data-t(?:-rotulo|-dica)?="([^"]+)"/g)].map((m) => m[1]));
}

// Chaves de t("...") e t(`prefixo${...}`) num JS. Os prefixos dinâmicos
// voltam como "prefixo*".
function chavesJs(js) {
  const fixas = new Set([...js.matchAll(/\bt\("([A-Za-z0-9_]+)"/g)].map((m) => m[1]));
  const prefixos = new Set([...js.matchAll(/\bt\(`([A-Za-z_]+)\$\{/g)].map((m) => m[1]));
  return { fixas, prefixos };
}

function conferirDicionario(nome, d) {
  for (const [k, v] of Object.entries(d)) {
    assert.ok(Array.isArray(v) && v.length === 2, `${nome}.${k}: precisa de [pt, en]`);
    assert.ok(v[0] && v[1], `${nome}.${k}: texto vazio`);
    const args = (s) => [...s.matchAll(/\{(\d)\}/g)].map((m) => m[1]).sort().join();
    assert.equal(args(v[0]), args(v[1]), `${nome}.${k}: argumentos diferentes entre pt e en`);
  }
}

test("dicionários completos", () => {
  conferirDicionario("COMUNS", COMUNS);
  conferirDicionario("configurador", CONF_TX);
  for (const [k, v] of Object.entries(CONF_HTML)) assert.ok(typeof v === "string" && v, `HTML_EN.${k}`);
});

const PAGINAS = [
  { nome: "configurador", html: "docs/configurar/index.html", js: "docs/configurar/app.js", htmlEn: CONF_HTML, tx: CONF_TX },
  { nome: "Wi-Fi", html: "firmware/web/index.html", js: "firmware/web/app.js" },
];

for (const p of PAGINAS) {
  test(`${p.nome}: data-t do HTML x inglês`, async () => {
    let htmlEn = p.htmlEn;
    let tx = p.tx;
    if (!htmlEn) {
      // A página do Wi-Fi guarda os dicionários dentro do app.js.
      const js = ler(p.js);
      const pega = (nome) => {
        const m = new RegExp(`const ${nome} = (\\{[\\s\\S]*?\\n\\});`).exec(js);
        assert.ok(m, `${nome} não achado em ${p.js}`);
        return Function(`return (${m[1]});`)();
      };
      htmlEn = pega("HTML_EN");
      tx = pega("TX");
      conferirDicionario("Wi-Fi TX", tx);
    }
    const html = chavesHtml(ler(p.html));
    for (const k of html) assert.ok(htmlEn[k], `${p.html}: data-t="${k}" sem inglês`);
    for (const k of Object.keys(htmlEn)) assert.ok(html.has(k), `${p.nome}: HTML_EN.${k} não é usado no HTML`);
    const { fixas, prefixos } = chavesJs(ler(p.js));
    for (const k of fixas) assert.ok(tx[k] || COMUNS[k], `${p.js}: t("${k}") não existe`);
    for (const pre of prefixos) {
      assert.ok(Object.keys({ ...tx, ...COMUNS }).some((k) => k.startsWith(pre)),
        `${p.js}: t(\`${pre}\${…}\`) sem chaves`);
    }
    // Prefixos usados com números: todos os valores existem.
    for (const [pre, n] of [["modo", 10], ["modoCurto", 10], ["jogo", 7], ["socd", 5], ["auto", 6]]) {
      if (prefixos.has(pre)) for (let i = 0; i < n; i++) assert.ok(COMUNS[`${pre}${i}`], `${pre}${i}`);
    }
  });

  test(`${p.nome}: sem innerHTML/outerHTML/insertAdjacentHTML/document.write`, () => {
    const js = ler(p.js);
    assert.doesNotMatch(js, /\.(innerHTML|outerHTML)\s*=|insertAdjacentHTML|document\.write/);
  });
}

test("módulos comuns sem innerHTML", () => {
  for (const f of ["firmware/web/protocolo.js", "firmware/web/textos.js", "firmware/web/controle.js",
    "firmware/web/formulario.js", "docs/configurar/hid.js", "docs/configurar/relato.js"]) {
    assert.doesNotMatch(ler(f), /\.(innerHTML|outerHTML)\s*=|insertAdjacentHTML|document\.write/, f);
  }
});

test("CSP com Trusted Types nas duas páginas", () => {
  assert.match(ler("docs/configurar/index.html"), /require-trusted-types-for 'script'; trusted-types configurador/);
  assert.match(ler("firmware/web/index.html"), /require-trusted-types-for 'script'; trusted-types 'none'/);
});

test("idioma: ?lang manda, depois o navegador", () => {
  assert.equal(escolherIdioma("?lang=en", ["pt-BR"]), "en");
  assert.equal(escolherIdioma("?lang=pt", ["en-US"]), "pt");
  assert.equal(escolherIdioma("?lang=xx", ["en-US"]), "en");
  assert.equal(escolherIdioma("", ["pt-PT"]), "pt");
  assert.equal(escolherIdioma("", ["es-419"]), "en");
  assert.equal(escolherIdioma("", []), "pt");
  const t = criarT("en", { a: ["A {0} {1}", "B {1} {0}"] });
  assert.equal(t("a", 1, 2), "B 2 1");
  assert.equal(t("nao_existe"), "nao_existe");
});

test("configurador: todo campo inválido tem nome legível", async () => {
  const P = await import("../protocolo.js");
  const c = P.configPadrao();
  for (const k of ["modo", "ativo", "orientacao", "debounce_us", "layout_hid", "oled_contraste", "oled_apagar_min",
    "oled_layout", "xinput_subtipo"]) c[k] = -1;
  c.nome_usb = "é";
  c.perfis.forEach((p) => { p.nome = ""; p.alternar = -1; });
  const campos = P.camposInvalidos(c).map((k) => k.replace(/^perfis\.\d\./, ""));
  assert.ok(campos.length >= 11);
  for (const k of campos) assert.ok(COMUNS[`campo_${k}`], `campo_${k}`);
});

// formulario.js só conhece os textos comuns (as duas páginas o usam).
test("formulario.js: toda chave de t() está em COMUNS", () => {
  const { fixas, prefixos } = chavesJs(ler("firmware/web/formulario.js"));
  for (const k of fixas) assert.ok(COMUNS[k], `formulario.js: t("${k}") fora de COMUNS`);
  for (const pre of prefixos) assert.ok(Object.keys(COMUNS).some((k) => k.startsWith(pre)), pre);
  for (const [pre, n] of [["gravacao", 6], ["carga", 5], ["auto", 6], ["modo", 10], ["jogo", 7], ["socd", 5]]) {
    for (let i = 0; i < n; i++) assert.ok(COMUNS[`${pre}${i}`], `${pre}${i}`);
  }
});
