// Overlay de entradas (docs/overlay): Gamepad API, WebHID e Serial falsos.
import type { Page } from "@playwright/test";
import path from "node:path";
import { readdirSync, readFileSync } from "node:fs";
import { test, expect, DOCS, RAIZ, instalarHid, instalarGamepad, instalarSerial, relatorioGamepad, semViolacoes, tabAte, focoVisivel } from "./apoio";

// docs/ não é pacote ESM para o carregador do Playwright: os layouts vêm da
// fonte (case/layouts; o overlay-treino.test.mjs confere a cópia) e o quadro
// da UART é montado aqui (firmware/src/main.cpp, overlaySend).
const PASTA_LAYOUTS = path.join(RAIZ, "case/layouts");
const LAYOUTS = Object.fromEntries(readdirSync(PASTA_LAYOUTS).filter((f) => f.endsWith(".json")).map((f) => {
  const j = JSON.parse(readFileSync(path.join(PASTA_LAYOUTS, f), "utf8"));
  return [j.nome, j];
}));
const quadroSerial = (m: number) => {
  const b = [m & 0xff, (m >>> 8) & 0xff, (m >>> 16) & 0xff, (m >>> 24) & 0xff];
  return [0xa5, ...b, b[0] ^ b[1] ^ b[2] ^ b[3]];
};

const URL_OVL = `${DOCS}/overlay/`;
const B = { UP: 1, DOWN: 2, LEFT: 4, RIGHT: 8, B1: 16, B2: 32, B3: 64, A1: 1 << 16 };
const aceso = (page: Page, nome: string) => page.locator(`#overlay circle[data-botao="${nome}"]`);
type Janela = { __pads: { definir(id: string, b: number[], e?: number[], mapping?: string): void }; __hid: { entrada(b: number[]): void }; __serial: { enviar(b: number[]): void }; __baud: number };

test("abre sem erro, passa no axe-core e desenha os 17 botões", async ({ page }) => {
  await instalarGamepad(page);
  await page.goto(URL_OVL);
  await expect(page.locator("#overlay circle.botao-ovl")).toHaveCount(17);
  await semViolacoes(page);
});

test("todos os layouts do case desenham; o arcade stick troca as direções pela alavanca", async ({ page }) => {
  await instalarGamepad(page);
  await page.goto(URL_OVL);
  const nomes = Object.keys(LAYOUTS);
  await expect(page.locator("#layout option")).toHaveCount(nomes.length);
  for (const n of nomes) {
    await page.selectOption("#layout", n);
    await expect(page.locator("#overlay circle.botao-ovl")).toHaveCount(17);
    await expect(page.locator("#alavanca")).toBeEnabled({ enabled: Boolean(LAYOUTS[n].alavanca) });
  }
  await page.selectOption("#layout", "hitbox");
  await page.check("#alavanca");
  await expect(page.locator("#overlay circle.botao-ovl")).toHaveCount(13);
  await expect(page.locator('#overlay circle[data-botao="alavanca"]')).toHaveCount(1);
  await expect(page.locator("#url")).toHaveValue(/alavanca=1/);
});

test("Gamepad API (XInput, mapeamento standard): acende e escreve a notação", async ({ page }) => {
  await instalarGamepad(page);
  await page.goto(URL_OVL);
  const pad = (b: number[], e: number[] = [0, 0, 0, 0]) =>
    page.evaluate(([b, e]) => (window as unknown as Janela).__pads.definir("Xbox 360 Controller (STANDARD GAMEPAD)", b, e), [b, e]);
  await pad([13]); // D-pad baixo
  await expect(aceso(page, "DOWN")).toHaveClass(/on/);
  // A Gamepad API é lida a cada quadro (rAF): espera cada estado aparecer.
  await pad([13, 15]);
  await expect(aceso(page, "RIGHT")).toHaveClass(/on/);
  await pad([15]);
  await expect(aceso(page, "DOWN")).not.toHaveClass(/on/);
  await pad([15, 2]); // X = B3
  await expect(aceso(page, "B3")).toHaveClass(/on/);
  // Com a máquina carregada pode passar de 500 ms entre dois estados: vira espaço.
  await expect(page.locator("#historico")).toHaveText(/^2 ?3 ?6 ?6\+B3$/);
  await pad([]);
  await expect(aceso(page, "B3")).not.toHaveClass(/on/);
});

test("Gamepad API no modo HID (sem mapeamento): direções pelo hat e botões pelo layout HID (A-P2.17)", async ({ page }) => {
  await instalarGamepad(page);
  await page.goto(URL_OVL);
  const id = "Leverless (Vendor: 303a Product: 4005)";
  const pad = (b: number[], hat: number) =>
    page.evaluate(([id, b, hat]) => (window as unknown as Janela).__pads.definir(id as string, b as number[], [0, 0, 0, 0, 0, 0, hat as number], ""), [id, b, hat] as const);
  await pad([], 1 / 7); // hat para baixo
  await expect(aceso(page, "DOWN")).toHaveClass(/on/);
  await pad([], -1 + 4 / 7); // direita
  await expect(aceso(page, "RIGHT")).toHaveClass(/on/);
  await expect(aceso(page, "DOWN")).not.toHaveClass(/on/);
  await pad([1], 9 / 7); // solto + botão 1 = B1 no PS3/DInput
  await expect(aceso(page, "B1")).toHaveClass(/on/);
  await expect(aceso(page, "RIGHT")).not.toHaveClass(/on/);
  // Layout Android/Linux: o botão 1 passa a ser B2.
  await page.check("#layout-hid");
  await expect(page.locator("#url")).toHaveValue(/layout_hid=1/);
  await pad([1], 9 / 7 + 0.0001);
  await expect(aceso(page, "B2")).toHaveClass(/on/);
  await expect(aceso(page, "B1")).not.toHaveClass(/on/);
});

test("em inglês (?lang=en): textos traduzidos e o idioma vai no endereço do OBS (A-P3.40)", async ({ page }) => {
  await instalarGamepad(page);
  await page.goto(`${URL_OVL}?lang=en`);
  await expect(page.locator("html")).toHaveAttribute("lang", "en");
  await expect(page.locator("h1")).toHaveText("Input overlay");
  await expect(page.locator("#conectar")).toHaveText("Find controller");
  await expect(page.locator("#url")).toHaveValue(/lang=en/);
  await expect(page.locator("#trocar-idioma")).toHaveText("Português");
  await semViolacoes(page);
});

test("WebHID (modo HID): reabre o controle já permitido e acende pelo relatório de entrada", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(`${URL_OVL}?fonte=webhid&limpo=1&fundo=verde`);
  await expect(page.locator("body")).toHaveClass(/limpo/);
  await expect(page.locator("body")).toHaveClass(/fundo-verde/);
  await expect(page.locator("#painel")).toBeHidden();
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await page.evaluate((b) => (window as unknown as Janela).__hid.entrada(b), relatorioGamepad(B.LEFT | B.B1));
  await expect(aceso(page, "LEFT")).toHaveClass(/on/);
  await expect(aceso(page, "B1")).toHaveClass(/on/);
  await expect(page.locator("#historico")).toHaveText("4+B1");
});

test("WebHID sem permissão ainda: no modo limpo aparece só o botão Conectar", async ({ page }) => {
  await instalarHid(page);
  await page.goto(`${URL_OVL}?fonte=webhid&limpo=1`);
  await expect(page.locator("#conectar-limpo")).toBeVisible();
  await page.click("#conectar-limpo");
  await expect(page.locator("#conectar-limpo")).toBeHidden();
  await semViolacoes(page);
});

test("Serial (UART do overlay): 921600 baud, quadros cortados e ressincronia", async ({ page }) => {
  await instalarSerial(page);
  await page.goto(`${URL_OVL}?fonte=serial`);
  await page.click("#conectar");
  await expect(page.locator("#estado")).toContainText("921600");
  expect(await page.evaluate(() => (window as unknown as Janela).__baud)).toBe(921600);
  const enviar = (b: number[]) => page.evaluate((b) => (window as unknown as Janela).__serial.enviar(b), b);
  await enviar([0xa5, 0x01, 0x00]); // pedaço de quadro cortado
  await enviar([...quadroSerial(B.RIGHT)].slice(0, 3));
  await enviar([...quadroSerial(B.RIGHT)].slice(3));
  await enviar([...quadroSerial(B.RIGHT | B.A1)]);
  await expect(aceso(page, "RIGHT")).toHaveClass(/on/);
  await expect(aceso(page, "A1")).toHaveClass(/on/);
  await expect(page.locator("#historico")).toHaveText(/^6 ?6\+A1$/);
});

test("só teclado: troca a fonte pelas setas, chega no layout e no Copiar", async ({ page }) => {
  await instalarGamepad(page);
  await page.goto(URL_OVL);
  await tabAte(page, 'input[name="fonte"]');
  expect(await focoVisivel(page)).toBe(true);
  await page.keyboard.press("ArrowDown");
  await expect(page.locator('input[value="webhid"]')).toBeChecked();
  await expect(page.locator("#url")).toHaveValue(/fonte=webhid/);
  await tabAte(page, "#layout");
  await page.keyboard.press("ArrowDown");
  await tabAte(page, "#copiar");
  expect(await focoVisivel(page)).toBe(true);
});

test("demonstração anima sem controle (para montar a cena)", async ({ page }) => {
  await instalarGamepad(page);
  await page.goto(URL_OVL);
  await page.click("#demo");
  await expect(page.locator("#historico")).toContainText("2366+B3", { timeout: 5000 });
  await page.click("#demo");
});
