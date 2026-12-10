// Configurador WebHID (docs/configurar) contra o WebHID falso (apoio.ts).
import { readFileSync } from "node:fs";
import path from "node:path";
import { test, expect, DOCS, RAIZ, instalarHid, relatorioGamepad, semViolacoes, tabAte, focoVisivel } from "./apoio";
import * as P from "../../protocolo.js";

const URL_CONF = `${DOCS}/configurar/`;
type Log = [string, number, number[]][];
const logHid = (page) => page.evaluate(() => (window as unknown as { __hid: { log: Log } }).__hid.log);

test("conecta pelo botão, mostra o controle e passa no axe-core", async ({ page }) => {
  await instalarHid(page);
  await page.goto(URL_CONF);
  await semViolacoes(page);
  await page.click("#conectar");
  await expect(page.locator("#estado")).toContainText("Conectado: Leverless falso · firmware 2.1.0");
  await expect(page.locator("#config")).toBeVisible();
  await expect(page.locator("#modo")).toHaveValue("0");
  await semViolacoes(page);
});

test("salva com conferência byte a byte (perfis, info, aplicar, leitura de volta)", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await page.fill("#nome", "Treino");
  await page.click("#salvar");
  await expect(page.locator("#mensagem")).toContainText("Salvo e conferido");
  await expect(page.locator("#erro")).toBeEmpty();
  const log = await logHid(page);
  const sets = log.filter(([t]) => t === "set");
  // Perfis ativados primeiro, depois a info, depois o comando 1 (aplicar).
  const ids = sets.map(([, id]) => id);
  expect(ids.slice(-2)).toEqual([2, 7]);
  expect(new Set(ids.slice(0, -2))).toEqual(new Set([3, 4, 5, 6]));
  expect(sets.at(-1)![2]).toEqual(Array.from(P.codificarComando(P.CMD.aplicar)));
  // O falso guardou o nome novo no perfil ativo (vetor: perfil 3).
  const perfil = await page.evaluate(() => Array.from((window as unknown as { __hid: { rel: Record<number, Uint8Array> } }).__hid.rel[5]));
  expect(P.decodificarPerfil(Uint8Array.from(perfil), 2).nome).toBe("Treino");
  // Depois de salvar, só leituras (sem gravar de novo sozinho).
  const depois = (await logHid(page)).slice(log.length).filter(([t]) => t === "set");
  expect(depois).toEqual([]);
});

test("trava: modo e trava bloqueados na tela; firmware recusa trocar o modo", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true, trava: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await expect(page.locator("#modo")).toBeDisabled();
  await expect(page.locator("#trava")).toBeDisabled();
  await expect(page.locator("#trava")).toBeChecked();
  // Mesmo forçando o modo pela página, o "firmware" devolve "travado".
  await page.evaluate(() => {
    const s = document.getElementById("modo") as HTMLSelectElement;
    s.disabled = false;
    s.value = "1";
    s.dispatchEvent(new Event("input"));
    s.dispatchEvent(new Event("change"));
  });
  await page.click("#salvar");
  await expect(page.locator("#erro")).toContainText(/trava|travad/i);
});

test("trava pela chave física: nota visível", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true, trava: true, chave: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#nota-chave")).toBeVisible();
});

test("resposta sem o mágico LV4 (protocolo errado) vira erro claro", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true, protocoloResposta: 3 });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await page.fill("#nome", "Outro");
  await page.click("#salvar");
  await expect(page.locator("#erro")).toContainText("LV4");
});

test("firmware antigo (protocolo 3) não conecta e explica", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true, protocoloInfo: 3 });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText(/firmware antigo \(protocolo 3\)/);
});

test("importa o backup antigo das páginas 2.x", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  const antigo = { formato: "leverless-config", modo: 1, trava: false, ativo: 0, rotacao: 2,
    perfis: Array.from({ length: 4 }, (_, i) => ({ ...P.perfilPadrao(i), socd: i === 0 ? 0 : 1 })) };
  await page.setInputFiles("#importar", { name: "backup.json", mimeType: "application/json", buffer: Buffer.from(JSON.stringify(antigo)) });
  await expect(page.locator("#mensagem")).toContainText("Backup carregado");
  await expect(page.locator("#modo")).toHaveValue("1");
  await expect(page.locator("#ativo")).toHaveValue("0");
});

test("backup do firmware (blob v4 dos vetores) também entra", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  const v = JSON.parse(readFileSync(path.join(RAIZ, "firmware/test/vetores/protocolo4.json"), "utf8"));
  const golden = v.config.find((c) => c.nome === "golden_v4");
  await page.setInputFiles("#importar", { name: "b.json", mimeType: "application/json", buffer: Buffer.from(JSON.stringify({ blob: golden.hex })) });
  await expect(page.locator("#mensagem")).toContainText("Backup carregado");
});

test("desconecta e reconecta sozinho", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await page.evaluate(() => (window as unknown as { __hid: { desconectar(): void } }).__hid.desconectar());
  await expect(page.locator("#estado")).toContainText("Desconectado");
  await page.evaluate(() => (window as unknown as { __hid: { conectar(): void } }).__hid.conectar());
  await expect(page.locator("#estado")).toContainText("Conectado: Leverless falso");
});

test("relatório de entrada (modo HID) acende o teste de botões", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  const B1 = 1 << 4, DOWN = 2;
  await page.evaluate((b) => (window as unknown as { __hid: { entrada(b: number[]): void } }).__hid.entrada(b), relatorioGamepad(B1 | DOWN));
  await expect(page.locator("#teste")).toContainText("B1");
  await expect(page.locator("#teste")).toContainText("DOWN");
  await page.evaluate((b) => (window as unknown as { __hid: { entrada(b: number[]): void } }).__hid.entrada(b), relatorioGamepad(0));
  await expect(page.locator("#teste")).toHaveText("–");
});

test("só teclado: Tab até Conectar, Enter conecta; Importar abre o seletor de arquivo", async ({ page }) => {
  await instalarHid(page);
  await page.goto(URL_CONF);
  await tabAte(page, "#conectar");
  expect(await focoVisivel(page)).toBe(true);
  await page.keyboard.press("Enter");
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await tabAte(page, "#importar-botao");
  expect(await focoVisivel(page)).toBe(true);
  const escolha = page.waitForEvent("filechooser");
  await page.keyboard.press("Enter");
  await escolha;
  // O <input type=file> não entra na ordem do Tab (só o botão).
  expect(await page.locator("#importar").getAttribute("tabindex")).toBe("-1");
});

test("em inglês (?lang=en) também passa no axe-core", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(`${URL_CONF}?lang=en`);
  await expect(page.locator("#estado")).toContainText("Connected");
  await expect(page.locator("html")).toHaveAttribute("lang", "en");
  await semViolacoes(page);
});
