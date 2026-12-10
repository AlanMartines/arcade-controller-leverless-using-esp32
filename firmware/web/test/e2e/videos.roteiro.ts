// Vídeos curtos e GIFs gerados por script (R2-P2.44), com o recordVideo do
// Playwright. Não é teste: é o projeto "videos" do playwright.config.ts.
//
//   npm run videos                                  # de firmware/web
//   SAIDA_VIDEOS=../../docs/visualizador/capturas npm run videos
//
// Cada roteiro grava um .webm cru (Playwright, VP8). Com o ffmpeg no PATH (ou
// em FFMPEG=/caminho), cada um vira <nome>.webm (VP9, sem áudio) e <nome>.gif
// (paleta própria, 12 qps, 720 px; cai para 10 qps e 560 px se passar de
// 3 MB). Sem ffmpeg, fica só o .webm cru e um aviso.
// Saída padrão: firmware/web/test-results/videos/ (fora do git).
import { test as base, expect, type Browser, type Page } from "@playwright/test";
import { spawnSync } from "node:child_process";
import { mkdirSync, renameSync, statSync, existsSync, rmSync } from "node:fs";
import path from "node:path";
import { DOCS, RAIZ, servir, instalarHid, relatorioGamepad } from "./apoio";

const SAIDA = path.resolve(process.env.SAIDA_VIDEOS || path.join(RAIZ, "firmware/web/test-results/videos"));
const FFMPEG = process.env.FFMPEG || "ffmpeg";
const TAMANHO = { width: 1280, height: 720 };
const LIMITE_GIF = 3 * 1024 * 1024;

const temFfmpeg = () => spawnSync(FFMPEG, ["-version"], { stdio: "ignore" }).status === 0;

function ffmpeg(args: string[]) {
  const r = spawnSync(FFMPEG, ["-hide_banner", "-loglevel", "error", "-y", ...args], { encoding: "utf8" });
  if (r.status !== 0) throw new Error(`ffmpeg falhou: ${r.stderr}`);
}

function converter(cru: string, nome: string, inicioS: number) {
  const webm = path.join(SAIDA, `${nome}.webm`);
  const gif = path.join(SAIDA, `${nome}.gif`);
  if (!temFfmpeg()) {
    renameSync(cru, webm);
    console.warn(`sem ffmpeg: ${webm} ficou como o Playwright gravou (VP8), sem GIF`);
    return;
  }
  const corte = inicioS > 0 ? ["-ss", inicioS.toFixed(2)] : [];
  ffmpeg([...corte, "-i", cru, "-c:v", "libvpx-vp9", "-b:v", "0", "-crf", "42", "-row-mt", "1", "-an", webm]);
  for (const [fps, largura] of [[12, 720], [10, 560], [8, 480]]) {
    ffmpeg([...corte, "-i", cru, "-vf", `fps=${fps},scale=${largura}:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=96:stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=4:diff_mode=rectangle`, "-loop", "0", gif]);
    if (statSync(gif).size <= LIMITE_GIF) break;
  }
  rmSync(cru);
  console.log(`${nome}: ${(statSync(webm).size / 1024).toFixed(0)} KB webm, ${(statSync(gif).size / 1024).toFixed(0)} KB gif`);
}

// Abre um contexto que grava, roda o roteiro e converte. O roteiro chama
// marcar() quando a parte boa começa (o que vem antes, como o carregamento
// do modelo 3D, sai do vídeo).
type Roteiro = (page: Page, marcar: () => void) => Promise<void>;
async function gravar(browser: Browser, nome: string, roteiro: Roteiro, preparar?: (page: Page) => Promise<void>) {
  mkdirSync(SAIDA, { recursive: true });
  const tmp = path.join(SAIDA, `.cru-${nome}`);
  const context = await browser.newContext({ viewport: TAMANHO, recordVideo: { dir: tmp, size: TAMANHO }, serviceWorkers: "block", locale: "pt-BR" });
  await servir(context, DOCS, path.join(RAIZ, "docs"));
  const page = await context.newPage();
  const t0 = Date.now();
  let inicioS = 0;
  if (preparar) await preparar(page);
  await roteiro(page, () => { inicioS = Math.max(0, (Date.now() - t0) / 1000 - 0.3); });
  const video = page.video()!;
  await context.close();
  const cru = await video.path();
  expect(existsSync(cru)).toBe(true);
  converter(cru, nome, inicioS);
  rmSync(tmp, { recursive: true, force: true });
}

const test = base;
test.describe.configure({ mode: "parallel" });

async function girar(page: Page, dx: number) {
  const { width, height } = TAMANHO;
  await page.mouse.move(width / 2, height / 2);
  await page.mouse.down();
  for (let i = 1; i <= 30; i++) {
    await page.mouse.move(width / 2 + (dx * i) / 30, height / 2 + (i % 10) - 5);
    await page.waitForTimeout(30);
  }
  await page.mouse.up();
}

async function visualizador(page: Page, busca: string, marcar: () => void) {
  await page.goto(`${DOCS}/visualizador/${busca}`);
  await page.waitForFunction(() => document.querySelector("canvas") !== null);
  await page.waitForTimeout(2500); // carrega o modelo
  marcar();
  await girar(page, 220);
  await page.click("#abrir");
  await page.waitForTimeout(1800);
  await girar(page, -260);
  await page.waitForTimeout(800);
  await page.click("#abrir");
  await page.waitForTimeout(1200);
}

test("visualizador: leverless abrindo o tampo", async ({ browser }) => {
  await gravar(browser, "video_visualizador_abrir", (p, m) => visualizador(p, "", m));
});

test("visualizador: versão alavanca", async ({ browser }) => {
  await gravar(browser, "video_visualizador_alavanca", (p, m) => visualizador(p, "?versao=alavanca", m));
});

test("configurador com o controle simulado", async ({ browser }) => {
  await gravar(browser, "video_configurador", async (page, marcar) => {
    await page.goto(`${DOCS}/configurar/`);
    await expect(page.locator("#estado")).toContainText("Leverless falso");
    marcar();
    await page.waitForTimeout(800);
    await page.locator("#controle").scrollIntoViewIfNeeded();
    // 236 + B3 e um dash, pelo relatório de entrada do modo HID.
    for (const m of [2, 10, 8, 8 | 64, 0, 8, 0, 8, 0]) {
      await page.evaluate((b) => (window as unknown as { __hid: { entrada(b: number[]): void } }).__hid.entrada(b), relatorioGamepad(m));
      await page.waitForTimeout(220);
    }
    await page.locator("#config").scrollIntoViewIfNeeded();
    await page.selectOption("#preset", { index: 1 });
    await page.waitForTimeout(500);
    await page.click("#aplicar-preset");
    await page.waitForTimeout(700);
    await page.click("#salvar");
    await expect(page.locator("#mensagem")).toContainText("Salvo e conferido");
    await page.waitForTimeout(1200);
  }, (page) => instalarHid(page, { jaPermitido: true }));
});

test("gravador", async ({ browser }) => {
  await gravar(browser, "video_gravador", async (page) => {
    await page.goto(`${DOCS}/gravar/`);
    await page.waitForTimeout(1200);
    await page.hover("esp-web-install-button button");
    await page.waitForTimeout(800);
    await page.mouse.wheel(0, 500);
    await page.waitForTimeout(1500);
    await page.mouse.wheel(0, -500);
    await page.waitForTimeout(800);
  });
});

test("overlay em demonstração", async ({ browser }) => {
  await gravar(browser, "video_overlay", async (page) => {
    await page.goto(`${DOCS}/overlay/?fundo=escuro`);
    await page.click("#demo");
    await page.evaluate(() => document.body.classList.add("limpo"));
    await page.waitForTimeout(5000);
  });
});
