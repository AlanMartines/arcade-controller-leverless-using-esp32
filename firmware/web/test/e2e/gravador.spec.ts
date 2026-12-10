// Gravador web (docs/gravar): manifest, conferência das partes, axe-core e teclado.
import path from "node:path";
import { readFileSync } from "node:fs";
import { test, expect, DOCS, RAIZ, semViolacoes, tabAte, focoVisivel } from "./apoio";

const URL_GRAV = `${DOCS}/gravar/`;
const manifest = JSON.parse(readFileSync(path.join(RAIZ, "docs/gravar/manifest.json"), "utf8"));

test("manifest: só grava em 0x0, 0x8000, 0xe000 e 0x10000 (nunca na NVS nem na spiffs)", () => {
  expect(manifest.builds).toHaveLength(1);
  expect(manifest.builds[0].chipFamily).toBe("ESP32-S3");
  const partes = manifest.builds[0].parts;
  expect(partes.map((p) => p.offset)).toEqual([0x0, 0x8000, 0xe000, 0x10000]);
  expect(partes.map((p) => path.basename(p.path))).toEqual([
    "leverless-esp32s3-bootloader.bin", "leverless-esp32s3-partitions.bin",
    "leverless-esp32s3-boot_app0.bin", "leverless-esp32s3-app.bin",
  ]);
  for (const p of partes) expect(p.path).toMatch(/^firmware\/[\w.-]+\.bin$/);
});

test("com todas as partes: mostra a versão e o botão, sem erro e sem violação do axe", async ({ page }) => {
  await page.goto(URL_GRAV);
  await expect(page.locator("#versao")).toHaveText(manifest.version);
  await expect(page.locator("#instalador")).toBeVisible();
  await expect(page.locator("#status")).toBeHidden();
  await semViolacoes(page);
});

test("parte faltando: esconde o botão e diz qual falta", async ({ page, erros }) => {
  await page.route("**/gravar/firmware/leverless-esp32s3-app.bin", (r) => r.fulfill({ status: 404, body: "" }));
  await page.goto(URL_GRAV);
  await expect(page.locator("#status")).toContainText("firmware/leverless-esp32s3-app.bin");
  await expect(page.locator("#instalador")).toBeHidden();
  erros.splice(0, erros.length, ...erros.filter((e) => !/status of 404/.test(e)));
});

test("só teclado: Tab chega no Conectar e gravar com foco visível", async ({ page }) => {
  await page.goto(URL_GRAV);
  await expect(page.locator("#versao")).toHaveText(manifest.version);
  await tabAte(page, "esp-web-install-button button");
  expect(await focoVisivel(page)).toBe(true);
});

test.describe("em inglês (navegador en-US)", () => {
  test.use({ locale: "en-US" });
  test("traduz e passa no axe-core", async ({ page }) => {
    await page.goto(URL_GRAV);
    await expect(page.locator("h1")).toContainText("Flash the firmware");
    await semViolacoes(page);
  });
});

test("?lang=en manda sobre o navegador e as outras páginas abrem em inglês (A-P3.40)", async ({ page }) => {
  await page.goto(`${URL_GRAV}?lang=en`);
  await expect(page.locator("html")).toHaveAttribute("lang", "en");
  await expect(page.locator("h1")).toContainText("Flash the firmware");
  await expect(page.locator('nav.links a[data-i18n="link-configurar"]')).toHaveAttribute("href", "../configurar/?lang=en");
});

test("licenças: links que existem nos dois deploys, sem a pasta licencas/ do pages.yml (A-P1.5)", async ({ page }) => {
  for (const busca of ["", "?lang=en"]) {
    await page.goto(`${URL_GRAV}${busca}`);
    const hrefs = await page.locator(".rodape a").evaluateAll((l) => l.map((a) => a.getAttribute("href") || ""));
    expect(hrefs.some((h) => h.includes("licencas/"))).toBe(false);
    expect(hrefs).toContain("https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/blob/main/THIRD_PARTY_NOTICES.txt");
    expect(hrefs).toContain("https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/tree/main/LICENSES");
  }
});
