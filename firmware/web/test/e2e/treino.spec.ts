// Treino de execução (docs/treino) lendo o relatório 9 do WebHID falso.
import { readFileSync } from "node:fs";
import type { Page } from "@playwright/test";
import { test, expect, DOCS, instalarHid, relatorioGamepad, relatorioHistorico, semViolacoes, tabAte, focoVisivel } from "./apoio";

const URL_TR = `${DOCS}/treino/`;
const B = { DOWN: 2, RIGHT: 8, B1: 16, B2: 32 };
type Log = [string, number, number[]][];
type Janela = { __hid: { definir(id: number, h: string): void; entrada(b: number[]): void; log: Log } };

// Firmware falso: guarda as mudanças e publica o relatório 9 como o InputLog.
class Firmware {
  log: [number, number][] = [];
  rev = 0;
  constructor(private page: Page) {}
  async mudar(lista: [number, number][]) { // [máscara, dt_us]
    for (const [m, dt] of lista) {
      this.log.unshift([m, dt]);
      this.rev++;
    }
    const h = relatorioHistorico(this.rev, this.log);
    await this.page.evaluate((h) => (window as unknown as Janela).__hid.definir(9, h), h);
  }
}

async function conectar(page: Page) {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(URL_TR);
  await expect(page.locator("#estado")).toContainText("Conectado a Leverless falso");
  // Deixa a página fazer a primeira leitura (o que já estava é passado).
  await page.waitForTimeout(200);
  return new Firmware(page);
}

test("abre sem erro e passa no axe-core (desconectado e conectado)", async ({ page }) => {
  await instalarHid(page);
  await page.goto(URL_TR);
  await semViolacoes(page);
  await page.click("#conectar");
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await semViolacoes(page);
});

test("236 + ataque: total e etapas com os tempos do firmware", async ({ page }) => {
  const fw = await conectar(page);
  await fw.mudar([[B.DOWN, 500000], [B.DOWN | B.RIGHT, 16000], [B.RIGHT, 17000]]);
  await page.waitForTimeout(150); // duas leituras diferentes
  await fw.mudar([[B.RIGHT | B.B1, 8000], [0, 90000]]);
  await expect(page.locator("#tentativas tr")).toHaveCount(1);
  const linha = page.locator("#tentativas tr").first();
  await expect(linha.locator("td").nth(1)).toHaveText("41 ms (2,46 quadros)");
  await expect(linha.locator("td").nth(2)).toHaveText("16 · 17 · 8 ms");
  await expect(linha.locator("td").nth(3)).toHaveText("B1");
  await expect(page.locator("#ultimo")).toContainText("41 ms");
  await expect(page.locator("#entradas")).toContainText("2366+B1");
});

test("plink: intervalo entre dois ataques; resumo com média e desvio", async ({ page }) => {
  const fw = await conectar(page);
  await page.selectOption("#exercicio", "plink");
  await fw.mudar([[B.B1, 100000], [B.B1 | B.B2, 16000], [0, 50000], [B.B1, 300000], [B.B1 | B.B2, 18000], [0, 50000]]);
  await expect(page.locator("#tentativas tr")).toHaveCount(2);
  await expect(page.locator("#resumo")).toContainText("Média17 ms");
});

test("perda: mais de 10 mudanças entre leituras é avisada", async ({ page }) => {
  const fw = await conectar(page);
  await fw.mudar(Array.from({ length: 14 }, (_, i) => [i % 2 ? 0 : B.B1, 1000] as [number, number]));
  await expect(page.locator("#perdas")).toContainText("4 entradas perdidas");
});

test("reação pelo relatório de entrada (modo HID)", async ({ page }) => {
  await page.clock.install();
  await page.addInitScript(() => { Math.random = () => 0; });
  const fw = await conectar(page);
  void fw;
  await page.selectOption("#exercicio", "reacao");
  await page.clock.pauseAt(new Date(Date.now() + 60_000)); // relógio parado: só anda com runFor
  await page.click("#reacao-iniciar");
  await expect(page.locator("#sinal")).toHaveText("Espere…");
  await page.clock.runFor(1500); // Math.random = 0: o sinal sai em 1,5 s
  await expect(page.locator("#sinal")).toHaveText("JÁ!");
  await page.clock.runFor(180);
  await page.evaluate((b) => (window as unknown as Janela).__hid.entrada(b), relatorioGamepad(B.B1));
  await expect(page.locator("#tentativas tr")).toHaveCount(1);
  await expect(page.locator("#tentativas tr td").nth(1)).toHaveText("180 ms (10,8 quadros)");
});

test("CSV das entradas", async ({ page }) => {
  const fw = await conectar(page);
  await fw.mudar([[B.DOWN, 1000], [0, 20000]]);
  await expect(page.locator("#entradas")).toContainText("2");
  const baixou = page.waitForEvent("download");
  await page.click("#csv");
  const d = await baixou;
  expect(d.suggestedFilename()).toMatch(/^treino-.*\.csv$/);
  const texto = readFileSync(await d.path(), "utf8").trim().split("\n");
  expect(texto[0]).toBe("indice,t_us,dt_us,mascara_hex,direcao,botoes,obs");
  expect(texto.slice(1)).toEqual(["0,1000,1000,0x000002,2,,", "1,21000,20000,0x000000,5,,"]);
});

test("só leitura: a página nunca escreve no controle", async ({ page }) => {
  const fw = await conectar(page);
  await fw.mudar([[B.DOWN, 1000], [B.DOWN | B.B1, 1000]]);
  await page.waitForTimeout(300);
  const log = await page.evaluate(() => (window as unknown as Janela).__hid.log);
  expect(log.filter(([t]) => t === "set")).toEqual([]);
  expect(log.some(([t, id]) => t === "get" && id === 9)).toBe(true);
});

test("só teclado: conecta, troca o exercício e baixa o CSV", async ({ page }) => {
  await instalarHid(page);
  await page.goto(URL_TR);
  await tabAte(page, "#conectar");
  expect(await focoVisivel(page)).toBe(true);
  await page.keyboard.press("Enter");
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await tabAte(page, "#exercicio");
  await page.keyboard.press("ArrowDown");
  await expect(page.locator("#dica")).toContainText("214");
  await tabAte(page, "#csv");
  expect(await focoVisivel(page)).toBe(true);
  const baixou = page.waitForEvent("download");
  await page.keyboard.press("Enter");
  await baixou;
});

// A-P2.16: o controle reinicia (revisão volta a 0) e a página reconecta.
test("reconexão depois de reiniciar o controle não acusa entradas perdidas", async ({ page }) => {
  const fw = await conectar(page);
  const cabo = (acao: "desconectar" | "conectar") =>
    page.evaluate((a) => (window as unknown as { __hid: Record<string, () => void> }).__hid[a](), acao);
  // Muito treino: revisão alta (~510), ancorada numa conexão.
  await cabo("desconectar");
  fw.rev = 509;
  await fw.mudar([[B.B1, 20000]]);
  await cabo("conectar");
  await expect(page.locator("#estado")).toContainText("Conectado");
  await page.waitForTimeout(200);
  await fw.mudar([[0, 20000]]);
  await page.waitForTimeout(200);
  // O cabo sai, o controle reinicia: histórico e revisão do zero.
  await cabo("desconectar");
  await expect(page.locator("#estado")).toContainText("desconectado");
  fw.log = [];
  fw.rev = 0;
  await fw.mudar([[B.DOWN, 1000]]);
  await cabo("conectar");
  await expect(page.locator("#estado")).toContainText("Conectado");
  await page.waitForTimeout(200);
  await fw.mudar([[0, 20000], [B.B1, 20000]]);
  await expect(page.locator("#entradas")).toContainText("B1");
  await page.waitForTimeout(200);
  await expect(page.locator("#perdas")).toHaveText("");
});

// A-P3.42: depois de uma reação válida, outro aperto não vira "Cedo demais!".
test("reação: aperto depois de uma tentativa válida não acusa 'Cedo demais'", async ({ page }) => {
  await page.clock.install();
  await page.addInitScript(() => { Math.random = () => 0; });
  await conectar(page);
  await page.selectOption("#exercicio", "reacao");
  await page.clock.pauseAt(new Date(Date.now() + 60_000));
  await page.click("#reacao-iniciar");
  await page.clock.runFor(1500);
  await expect(page.locator("#sinal")).toHaveText("JÁ!");
  await page.clock.runFor(200);
  const entrada = (m: number) => page.evaluate((b) => (window as unknown as Janela).__hid.entrada(b), relatorioGamepad(m));
  await entrada(B.B1);
  await expect(page.locator("#sinal")).toHaveText("Pronto. Nova tentativa?");
  await entrada(0);
  await entrada(B.B2);
  await expect(page.locator("#sinal")).toHaveText("Pronto. Nova tentativa?");
  await expect(page.locator("#tentativas tr")).toHaveCount(1);
});

// A-P3.42: fora do modo HID (sem relatório de entrada), a antecipação também conta.
test("reação fora do HID: aperto antes do sinal é 'Cedo demais'", async ({ page }) => {
  await page.clock.install();
  await page.addInitScript(() => { Math.random = () => 0; });
  const fw = await conectar(page);
  await page.selectOption("#exercicio", "reacao");
  await page.clock.pauseAt(new Date(Date.now() + 60_000));
  await page.click("#reacao-iniciar");
  await page.clock.runFor(300);
  await fw.mudar([[B.B1, 5000]]);
  await page.clock.runFor(300); // algumas leituras do histórico, ainda antes do sinal
  await expect(page.locator("#sinal")).toHaveText("Cedo demais! Nova tentativa?");
  await page.clock.runFor(3000);
  await expect(page.locator("#sinal")).toHaveText("Cedo demais! Nova tentativa?"); // o sinal não sai mais
});

// A-P3.40: inglês pelo ?lang=en.
test("em inglês (?lang=en): textos e axe-core", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(`${URL_TR}?lang=en`);
  await expect(page.locator("html")).toHaveAttribute("lang", "en");
  await expect(page.locator("h1")).toHaveText("Execution training");
  await expect(page.locator("#estado")).toContainText("Connected to Leverless falso");
  await expect(page.locator("#exercicio option").first()).toContainText("Quarter circle forward");
  await semViolacoes(page);
});
