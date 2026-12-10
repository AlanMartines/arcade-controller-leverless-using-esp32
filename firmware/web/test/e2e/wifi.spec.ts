// Página do modo Wi-Fi (firmware/web) contra uma API falsa por page.route,
// com as mesmas respostas do firmware/src/web_mode.cpp: 403 "troque a senha
// padrao primeiro", 403 "travado", 403 sem o cabeçalho X-Leverless: 1; e no
// POST /api/config, 409 somente leitura, 500 gravação falhou, 503 sem
// confirmação (a resposta só sai depois da gravação).
//
// A-P2.20: as páginas são servidas DO web_page.h (o que vai na flash:
// descompactado, já enxugado pelo gerar_pagina.py), com o CSP lido do
// web_mode.cpp, e não dos arquivos crus.
import path from "node:path";
import { readFileSync } from "node:fs";
import { gunzipSync } from "node:zlib";
import type { Page, Route } from "@playwright/test";
import { test, expect, WIFI, RAIZ, V, semViolacoes, tabAte, focoVisivel } from "./apoio";
import { estadoWifi, TRAVAMENTO_WIFI } from "./estado-wifi.mjs";
import * as P from "../../protocolo.js";

// CSP de web_mode.cpp: a string (em pedaços) depois de "Content-Security-Policy".
function cspDoFirmware() {
  const cpp = readFileSync(path.join(RAIZ, "firmware/src/web_mode.cpp"), "utf8");
  const m = /"Content-Security-Policy",\s*((?:"[^"]*"\s*)+)\)/.exec(cpp);
  if (!m) throw new Error("CSP não achado em web_mode.cpp");
  return [...m[1].matchAll(/"([^"]*)"/g)].map((x) => x[1]).join("");
}

// Assets de web_page.h: caminho → { tipo, corpo descompactado }.
function assetsDoFirmware() {
  const h = readFileSync(path.join(RAIZ, "firmware/src/web_page.h"), "utf8");
  const dados: Record<string, Buffer> = {};
  for (const m of h.matchAll(/const uint8_t (kWebAsset\d+)\[\] = \{([^}]*)\};/g)) {
    dados[m[1]] = gunzipSync(Buffer.from(m[2].match(/0x[0-9a-f]{2}/g)!.map((x) => parseInt(x, 16))));
  }
  const assets: Record<string, { tipo: string; corpo: Buffer }> = {};
  for (const m of h.matchAll(/\{"([^"]+)", "([^"]+)", (kWebAsset\d+), sizeof/g)) assets[m[1]] = { tipo: m[2], corpo: dados[m[3]] };
  if (!assets["/"] || !assets["/app.js"]) throw new Error("web_page.h sem os assets esperados");
  return assets;
}

const CSP = cspDoFirmware();
const ASSETS = assetsDoFirmware();

type Pedido = { metodo: string; caminho: string; cabecalho: string | undefined; corpo: Buffer | null };

class ApiFalsa {
  senhaPadrao = false;
  trava = false;
  cfg = P.deHex(V.config.find((c) => c.nome === "golden_v4").hex);
  pedidos: Pedido[] = [];
  // Resposta do POST /api/config que não for 204 (409, 500, 503).
  respostaConfig: { status: number; texto: string } | null = null;
  // Quantos GET /api/info falham antes do primeiro que responde.
  falhasInfo = 0;
  estado: Record<string, unknown> = estadoWifi();

  async instalar(page: Page) {
    await page.context().route(`${WIFI}/**`, (r) => this.responder(r));
  }

  private erro(route: Route, status: number, texto: string) {
    return route.fulfill({ status, body: texto, headers: { "Content-Type": "text/plain" } });
  }

  async responder(route: Route) {
    const req = route.request();
    const url = new URL(req.url());
    const c = url.pathname;
    if (!c.startsWith("/api/")) {
      const a = ASSETS[c];
      if (!a) return this.erro(route, 404, "nao");
      return route.fulfill({ body: a.corpo, headers: { "Content-Type": a.tipo, "Content-Security-Policy": CSP } });
    }
    const pedido = { metodo: req.method(), caminho: c, cabecalho: req.headers()["x-leverless"], corpo: req.postDataBuffer() };
    this.pedidos.push(pedido);
    if (req.method() === "GET") {
      if (c === "/api/info" && this.falhasInfo > 0) {
        this.falhasInfo--;
        return route.abort("connectionreset");
      }
      if (c === "/api/info") return route.fulfill({ json: { versao: "2.1.0", rede: "Leverless-ABCD", perfis: 4, botoes: 17, gpio: Array.from({ length: 17 }, (_, i) => i + 1) } });
      if (c === "/api/estado") return route.fulfill({ json: this.estado });
      if (this.senhaPadrao && (c === "/api/config" || c === "/api/backup.json")) return this.erro(route, 403, "troque a senha padrao primeiro");
      if (c === "/api/config") return route.fulfill({ body: Buffer.from(this.cfg), headers: { "Content-Type": "application/octet-stream" } });
      if (c === "/api/backup.json") return route.fulfill({ body: P.gerarBackup(P.decodificarConfig(this.cfg), "2.1.0"), headers: { "Content-Type": "application/json" } });
      return this.erro(route, 404, "nao");
    }
    // POST: o firmware recusa sem o cabeçalho da página.
    if (pedido.cabecalho !== "1") return this.erro(route, 403, "pedido sem o cabecalho da pagina");
    if (c === "/api/senha") {
      this.senhaPadrao = false;
      return route.fulfill({ status: 204 });
    }
    if (this.senhaPadrao) return this.erro(route, 403, "troque a senha padrao primeiro");
    if (c === "/api/config") {
      const novo = P.decodificarConfig(pedido.corpo!);
      const atual = P.decodificarConfig(this.cfg);
      if ((this.trava || atual.trava) && (!novo.trava || novo.modo !== atual.modo)) return this.erro(route, 403, "travado");
      if (this.respostaConfig) return this.erro(route, this.respostaConfig.status, this.respostaConfig.texto);
      this.cfg = new Uint8Array(pedido.corpo!);
      return route.fulfill({ status: 204 });
    }
    if (c === "/api/autoteste") return route.fulfill({ status: 202 });
    return route.fulfill({ status: 204 });
  }
}

async function abrir(page: Page, api: ApiFalsa) {
  await api.instalar(page);
  await page.goto(`${WIFI}/`);
  await expect(page.locator("#conexao")).toContainText(/Conectado|Connected/);
}

test("abre, mostra a configuração e passa no axe-core", async ({ page }) => {
  const api = new ApiFalsa();
  await abrir(page, api);
  await expect(page.locator("#config")).toBeVisible();
  await expect(page.locator("#versao")).toHaveText("2.1.0");
  await semViolacoes(page);
});

// O 403 que a página espera (senha padrão, trava) aparece no console do
// navegador como "Failed to load resource"; só esse sai da conta.
const tirar403 = (erros: string[]) => erros.splice(0, erros.length, ...erros.filter((e) => !/status of 403/.test(e)));
const tirarHttp = (erros: string[]) => erros.splice(0, erros.length, ...erros.filter((e) => !/status of (40\d|50\d)|ERR_CONNECTION_RESET/.test(e)));

test("senha padrão: pede a troca antes de mostrar a configuração", async ({ page, erros }) => {
  const api = new ApiFalsa();
  api.senhaPadrao = true;
  await abrir(page, api);
  await expect(page.locator("#senha-padrao")).toBeVisible();
  await expect(page.locator("#config")).toBeHidden();
  await page.fill("#senha", "acentuação");
  await page.press("#senha", "Enter");
  await expect(page.locator("#msg-senha")).toContainText("8 a 63");
  await page.fill("#senha", "uma senha boa");
  await page.press("#senha", "Enter");
  await expect(page.locator("#msg-senha")).toContainText("Senha trocada");
  // A-P2.10: a rede troca de senha na hora; a página avisa que o aparelho cai.
  await expect(page.locator("#msg-senha")).toContainText("senha nova");
  await expect(page.locator("#config")).toBeVisible();
  const post = api.pedidos.find((p) => p.caminho === "/api/senha")!;
  expect(post.cabecalho).toBe("1");
  expect(post.corpo!.toString()).toBe("uma senha boa");
  tirar403(erros);
});

test("salvar manda X-Leverless, o blob do formato 4 e confere a leitura de volta", async ({ page }) => {
  const api = new ApiFalsa();
  await abrir(page, api);
  await page.fill("#nome", "Wi-Fi");
  await page.click("#salvar");
  await expect(page.locator("#msg-config")).toContainText("Salvo e conferido");
  const posts = api.pedidos.filter((p) => p.metodo === "POST");
  expect(posts.map((p) => p.caminho)).toEqual(["/api/config"]);
  expect(posts.every((p) => p.cabecalho === "1")).toBe(true);
  expect(posts[0].corpo!.length).toBe(P.TAM.config);
  const enviado = P.decodificarConfig(posts[0].corpo!);
  expect(enviado.perfis[enviado.ativo].nome).toBe("Wi-Fi");
});

test("trava: o firmware recusa e a página explica", async ({ page, erros }) => {
  const api = new ApiFalsa();
  api.trava = true;
  await abrir(page, api);
  await page.fill("#nome", "Outro");
  await page.click("#salvar");
  await expect(page.locator("#erro-config")).toContainText("trava");
  tirar403(erros);
});

test("restaurar backup colado e salvar", async ({ page }) => {
  const api = new ApiFalsa();
  await abrir(page, api);
  const c = P.decodificarConfig(api.cfg);
  c.perfis[c.ativo].nome = "Do backup";
  c.perfis[c.ativo].socd = 2;
  await page.fill("#colado", P.gerarBackup(c, "2.1.0"));
  await page.click("#carregar");
  await expect(page.locator("#msg-backup")).toContainText("Backup carregado");
  await expect(page.locator("#nome")).toHaveValue("Do backup");
  await page.click("#salvar");
  await expect(page.locator("#msg-config")).toContainText("Salvo e conferido");
  expect(P.paraHex(api.cfg)).toBe(P.paraHex(P.codificarConfig(c)));
});

test("backup inválido não troca nada", async ({ page }) => {
  const api = new ApiFalsa();
  await abrir(page, api);
  await page.fill("#colado", "{\"blob\": \"ff\"}");
  await page.click("#carregar");
  await expect(page.locator("#msg-backup")).toHaveClass(/aviso/);
});

test("só teclado: Tab chega na senha, nos campos e no Salvar, com foco visível", async ({ page }) => {
  const api = new ApiFalsa();
  await abrir(page, api);
  await tabAte(page, "#senha");
  expect(await focoVisivel(page)).toBe(true);
  await tabAte(page, "#nome");
  await page.keyboard.type("X");
  await tabAte(page, "#salvar");
  expect(await focoVisivel(page)).toBe(true);
  await page.keyboard.press("Enter");
  await expect(page.locator("#msg-config")).toContainText("Salvo e conferido");
});

test("em inglês também passa no axe-core", async ({ page }) => {
  const api = new ApiFalsa();
  await api.instalar(page);
  await page.goto(`${WIFI}/?lang=en`);
  await expect(page.locator("#conexao")).toContainText("Connected");
  await semViolacoes(page);
});

test("serve o que está no web_page.h (enxugado) com o CSP do web_mode.cpp", async ({ page }) => {
  const api = new ApiFalsa();
  const resp = page.waitForResponse(`${WIFI}/formulario.js`);
  await abrir(page, api);
  const r = await resp;
  expect(r.headers()["content-security-policy"]).toBe(CSP);
  expect(CSP).toContain("default-src 'self'");
  // Enxugado: sem linhas só de comentário.
  expect((await r.text()).split("\n").some((l) => l.trim().startsWith("//"))).toBe(false);
});

// A-P2.8: o 204 só vem depois da gravação; as outras respostas viram texto claro.
for (const [status, texto, espera] of [
  [409, "somente leitura: a config gravada e de um firmware mais novo", "firmware mais novo"],
  [500, "gravacao falhou", "não conseguiu gravar"],
  [503, "o controle nao confirmou a gravacao", "não confirmou a gravação"],
] as const) {
  test(`salvar com ${status}: explica e não diz "salvo"`, async ({ page, erros }) => {
    const api = new ApiFalsa();
    api.respostaConfig = { status, texto };
    await abrir(page, api);
    await page.fill("#nome", "Novo");
    await page.click("#salvar");
    await expect(page.locator("#erro-config")).toContainText(espera);
    await expect(page.locator("#msg-config")).not.toContainText("Salvo");
    await expect(page.locator("#salvar")).toBeEnabled();
    await expect(page.locator("#nao-salvo")).toBeVisible();
    tirarHttp(erros);
  });
}

// A-P2.18: a chave LOCK fecha com a página aberta.
test("chave LOCK fecha com a página aberta: modo e trava bloqueiam na hora", async ({ page }) => {
  const api = new ApiFalsa();
  await abrir(page, api);
  await expect(page.locator("#modo")).toBeEnabled();
  api.estado = { ...api.estado, trava_chave: true };
  await expect(page.locator("#nota-chave")).toBeVisible();
  await expect(page.locator("#modo")).toBeDisabled();
  await expect(page.locator("#trava")).toBeDisabled();
  api.estado = { ...api.estado, trava_chave: false };
  await expect(page.locator("#modo")).toBeEnabled();
});

// A-P3.41: a leitura inicial tenta de novo.
test("primeira leitura falha: tenta de novo e conecta", async ({ page, erros }) => {
  const api = new ApiFalsa();
  api.falhasInfo = 2;
  await abrir(page, api);
  await expect(page.locator("#config")).toBeVisible();
  expect(api.pedidos.filter((p) => p.caminho === "/api/info").length).toBe(3);
  tirarHttp(erros);
});

// A-P3.41: aba escondida não faz polling (o prazo de 10 min do firmware corre).
test("aba escondida pausa a telemetria e volta ao reaparecer", async ({ page }) => {
  const api = new ApiFalsa();
  await abrir(page, api);
  await page.evaluate(() => {
    Object.defineProperty(document, "hidden", { configurable: true, get: () => true });
    document.dispatchEvent(new Event("visibilitychange"));
  });
  await page.waitForTimeout(300);
  const antes = api.pedidos.filter((p) => p.caminho === "/api/estado").length;
  await page.waitForTimeout(700);
  expect(api.pedidos.filter((p) => p.caminho === "/api/estado").length - antes).toBeLessThanOrEqual(1);
  await page.evaluate(() => {
    Object.defineProperty(document, "hidden", { configurable: true, get: () => false });
    document.dispatchEvent(new Event("visibilitychange"));
  });
  await expect.poll(() => api.pedidos.filter((p) => p.caminho === "/api/estado").length).toBeGreaterThan(antes + 3);
});

// A-P2.19: o formulário comum anuncia o conflito do remapeamento também aqui.
test("conflito no remapeamento tem texto para leitor de tela", async ({ page }) => {
  const api = new ApiFalsa();
  await abrir(page, api);
  await page.locator("summary", { hasText: "Remapeamento" }).click();
  // B4 (bit 7) passa a mandar B3 (6), que o B3 já manda.
  await page.locator("#remap select[data-botao='7']").selectOption("6");
  await expect(page.locator("#remap tr[data-botao='7'] .conflito")).toContainText("conflito com B3");
  await expect(page.locator("#remap tr[data-botao='7']")).toHaveClass(/ruim/);
});

// A-P2.8 e A-P3.15 no estado: última gravação, carga no boot e elf do travamento.
test("estado: última gravação, carga no boot e relatório de outro firmware", async ({ page }) => {
  const api = new ApiFalsa();
  api.estado = { ...api.estado, gravacao: { resultado: 3, contador: 2 }, carga_boot: { estado: 1, perfis_refeitos: 2, global_refeito: true },
    sem_copia_ab: true, travamento: TRAVAMENTO_WIFI };
  await abrir(page, api);
  await expect(page.locator("#ultima-gravacao")).toContainText("NVS");
  await expect(page.locator("#carga")).toContainText("Perfil 2");
  await expect(page.locator("#alertas")).toContainText("cópia de segurança");
  await expect(page.locator("#travamento-elf")).toContainText("9f3a00c7");
});
