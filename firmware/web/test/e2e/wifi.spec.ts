// Página do modo Wi-Fi (firmware/web) contra uma API falsa por page.route,
// com as mesmas respostas do firmware/src/web_mode.cpp: 403 "troque a senha
// padrao primeiro", 403 "travado", 403 sem o cabeçalho X-Leverless: 1.
import path from "node:path";
import { readFileSync } from "node:fs";
import type { Page, Route } from "@playwright/test";
import { test, expect, WIFI, RAIZ, V, semViolacoes, tabAte, focoVisivel } from "./apoio";
import * as P from "../../protocolo.js";

const CSP = "default-src 'self'; img-src 'self' data:; object-src 'none'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'";
const PASTA = path.join(RAIZ, "firmware/web");
const TIPOS = { ".js": "text/javascript", ".css": "text/css", ".html": "text/html" };

type Pedido = { metodo: string; caminho: string; cabecalho: string | undefined; corpo: Buffer | null };

class ApiFalsa {
  senhaPadrao = false;
  trava = false;
  cfg = P.deHex(V.config.find((c) => c.nome === "golden_v4").hex);
  pedidos: Pedido[] = [];
  estado = {
    modo: 0, ativo: 0, trava: false, socd: 1, fisico: 0, logico: 0, saida: 0, ligado_s: 75, temp_c: 41.5,
    voltas_s: 250000, maior_intervalo_us: 30, clientes: 1, apertos: Array(17).fill(0), repiques: Array(17).fill(0),
    bypass: false, modo_seguro: false, somente_leitura: false, medindo: false, avisos: [], motivo_reset: "POWERON",
    laco_us: { p50: 4, p99: 8, max: 30, n: 100 }, latencia_aperto_us: { p50: 0, p99: 0, max: 0, n: 0 },
    latencia_soltura_us: { p50: 0, p99: 0, max: 0, n: 0 }, heap_min: 150000, pilha_min: [1000, 2000, 3000, 4000],
    rejeitados: 0, perfil_nome: "Perfil 1", jogo_alvo: 0, trava_chave: false, teste_polling: false, config_restaurada: false,
    pollings_s: 0, polling_p99_us: 0, isr_usbd_us: { p50: 0, p99: 0, max: 0, n: 0 }, gravacao_max_us: 0,
    gpio_divergencias: 0, entrada_presa: { mascara: 0, motivo: 0 }, autoteste: { estado: 0, curtos: 0, nao_testados: 0, pares: 0 },
    travamento: null, elf_sha256: "0123456789abcdef", build: "v2.1.0-teste",
  };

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
      const arq = path.join(PASTA, c === "/" ? "index.html" : c);
      if (!arq.startsWith(PASTA)) return this.erro(route, 403, "não");
      try {
        return route.fulfill({ body: readFileSync(arq), headers: { "Content-Type": TIPOS[path.extname(arq)] || "application/octet-stream", "Content-Security-Policy": CSP } });
      } catch {
        return this.erro(route, 404, "nao");
      }
    }
    const pedido = { metodo: req.method(), caminho: c, cabecalho: req.headers()["x-leverless"], corpo: req.postDataBuffer() };
    this.pedidos.push(pedido);
    if (req.method() === "GET") {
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
