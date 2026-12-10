// Visualizador 3D (docs/visualizador): carrega o GLB, troca de versão e de
// idioma (A-P3.40) sem erro no console. O WebGL do Chrome sem tela é o
// SwiftShader; se ele faltar, a página mostra o erro e o teste acusa.
import { test, expect, DOCS } from "./apoio";

const URL_VIS = `${DOCS}/visualizador/`;

test("carrega o modelo, abre o tampo e não deixa erro no console", async ({ page }) => {
  const erros: string[] = [];
  page.on("pageerror", (e) => erros.push(e.message));
  await page.goto(URL_VIS);
  await expect(page.locator("#status")).toHaveClass(/oculto/, { timeout: 20_000 });
  await page.click("#abrir");
  await expect(page.locator("#abrir")).toHaveText("Fechar");
  expect(erros).toEqual([]);
});

test("em inglês (?lang=en): textos, versão alavanca e o link de volta levam os parâmetros", async ({ page }) => {
  await page.goto(`${URL_VIS}?versao=alavanca&lang=en`);
  await expect(page.locator("html")).toHaveAttribute("lang", "en");
  await expect(page.locator("#sub")).toContainText("Sanwa JLF lever");
  await expect(page.locator("legend")).toHaveText("Show");
  await expect(page.locator("#abrir")).toHaveText("Open");
  await expect(page.locator("#trocar-idioma")).toHaveText("Português");
  await expect(page.locator("#trocar-idioma")).toHaveAttribute("href", /versao=alavanca.*lang=pt/);
  await expect(page.locator("#status")).toHaveClass(/oculto/, { timeout: 20_000 });
});
