// Testes de interface das páginas (R2-P1.12) e roteiros de vídeo (R2-P2.44).
//
//   npm run test:e2e      # páginas: configurador, Wi-Fi, gravador, overlay, treino
//   npm run videos        # grava os vídeos/GIFs (ver test/e2e/videos.roteiro.ts)
//
// Nada de servidor: as páginas são servidas por page.route a partir de docs/
// e de firmware/web (test/e2e/apoio.ts). O navegador é o Chromium do
// Playwright (no CI: "npx playwright install --with-deps chromium") ou, fora
// do CI, o Chrome do sistema quando existir (/usr/bin/google-chrome) ou o
// apontado por CHROME=/caminho/do/chrome.
import { defineConfig } from "@playwright/test";
import { existsSync } from "node:fs";

const chrome = process.env.CHROME || (!process.env.CI && existsSync("/usr/bin/google-chrome") ? "/usr/bin/google-chrome" : "");

export default defineConfig({
  testDir: "test/e2e",
  testMatch: "**/*.spec.ts",
  fullyParallel: true,
  forbidOnly: Boolean(process.env.CI),
  retries: process.env.CI ? 1 : 0,
  timeout: 30_000,
  reporter: process.env.CI ? [["list"], ["html", { open: "never" }]] : [["list"]],
  use: {
    browserName: "chromium",
    launchOptions: chrome ? { executablePath: chrome } : {},
    // O service worker do configurador passaria por cima do page.route.
    serviceWorkers: "block",
    locale: "pt-BR",
    trace: "retain-on-failure",
  },
  projects: [
    { name: "paginas" },
    { name: "videos", testMatch: "**/*.roteiro.ts", timeout: 120_000, retries: 0 },
  ],
});
