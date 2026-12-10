// Configurador WebHID (docs/configurar) contra o WebHID falso (apoio.ts).
import { readFileSync } from "node:fs";
import path from "node:path";
import { test, expect, DOCS, RAIZ, V, instalarHid, relatorioGamepad, semViolacoes, tabAte, focoVisivel } from "./apoio";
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

test("firmware de protocolo 2 não conecta e explica", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true, protocoloInfo: 2 });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText(/firmware antigo \(protocolo 2\)/);
  await expect(page.locator("#antigo")).toBeHidden();
});

// A-P1.2: o gravador do site serve um build de protocolo 3; a página abre
// só para leitura, testa os botões e deixa atualizar o firmware.
test("firmware de protocolo 3: só leitura, teste de botões e Atualizar firmware", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true, protocoloInfo: 3 });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await expect(page.locator("#antigo")).toBeVisible();
  await expect(page.locator("#antigo-texto")).toContainText("protocolo 3");
  await expect(page.locator("#antigo-estado")).toContainText("perfil ativo 3");
  await expect(page.locator("#config")).toBeHidden();
  await expect(page.locator("#painel-estat")).toBeHidden();
  await expect(page.locator("#painel-manut")).toBeVisible();
  await semViolacoes(page);
  // Teste dos botões pelo relatório de entrada.
  await page.evaluate((b) => (window as unknown as { __hid: { entrada(b: number[]): void } }).__hid.entrada(b), relatorioGamepad(1 << 4));
  await expect(page.locator("#teste")).toContainText("B1");
  // Atualizar firmware: comando 4 com o mágico do protocolo 3.
  page.on("dialog", (d) => d.accept());
  await page.click("#gravador");
  await expect(page.locator("#confirmacao")).toContainText("gravador");
  const sets = (await logHid(page)).filter(([t, id]) => t === "set" && id === 7);
  expect(sets.at(-1)![2]).toEqual([0x4c, 0x56, 3, P.CMD.gravador]);
  // Nada de SET de configuração.
  expect((await logHid(page)).filter(([t, id]) => t === "set" && id !== 7)).toEqual([]);
});

// Revisão, achado 2: o Chrome pode pôr o ID do relatório no 1º byte. A info
// de 24 bytes do protocolo 3 chega com 25 e tem de abrir o modo só leitura.
test("protocolo 3 com o byte de ID no relatório: abre só leitura", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true, protocoloInfo: 3, comId: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await expect(page.locator("#antigo")).toBeVisible();
  await expect(page.locator("#antigo-texto")).toContainText("protocolo 3");
  await expect(page.locator("#antigo-estado")).toContainText("perfil ativo 3");
  await expect(page.locator("#config")).toBeHidden();
  await expect(page.locator("#exportar")).toBeDisabled();
});

test("protocolo 4 com o byte de ID no relatório: conecta e salva", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true, comId: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await expect(page.locator("#antigo")).toBeHidden();
  await page.fill("#nome", "ComId");
  await page.click("#salvar");
  await expect(page.locator("#mensagem")).toContainText("Salvo e conferido");
  await expect(page.locator("#erro")).toBeEmpty();
});

const hid = (page) => ({
  byte: (id: number, i: number, v: number) => page.evaluate(([a, b, c]) =>
    (window as unknown as { __hid: { byte(a: number, b: number, c: number): void } }).__hid.byte(a, b, c), [id, i, v]),
  definir: (id: number, h: string) => page.evaluate(([a, b]) =>
    (window as unknown as { __hid: { definir(a: number, b: string): void } }).__hid.definir(a as number, b as string), [id, h]),
  desconectar: () => page.evaluate(() => (window as unknown as { __hid: { desconectar(): void } }).__hid.desconectar()),
  conectar: () => page.evaluate(() => (window as unknown as { __hid: { conectar(): void } }).__hid.conectar()),
});

// A-P1.4: sem edição, a config nova do controle aparece e não vira "não salvo".
test("reconecta com relatório 2 diferente: mostra a config nova, sem 'não salvo'", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  const antes = await page.locator("#debounce_us").inputValue();
  await hid(page).desconectar();
  await expect(page.locator("#estado")).toContainText("Desconectado");
  // Mudou no controle (menu, Wi-Fi ou outro aparelho): debounce 1000 µs.
  await hid(page).byte(2, 9, 0xe8);
  await hid(page).byte(2, 10, 0x03);
  await hid(page).conectar();
  await expect(page.locator("#estado")).toContainText("Conectado");
  await expect(page.locator("#debounce_us")).toHaveValue("1000");
  expect(antes).not.toBe("1000");
  await expect(page.locator("#nao-salvo")).toBeHidden();
  await expect(page.locator("#descartar")).toBeDisabled();
});

test("reconecta com edição pendente e controle mudado: mantém a edição e avisa", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await page.fill("#nome", "Minha");
  await hid(page).desconectar();
  await hid(page).byte(2, 9, 0xe8);
  await hid(page).byte(2, 10, 0x03);
  await hid(page).conectar();
  await expect(page.locator("#estado")).toContainText("Conectado");
  await expect(page.locator("#nome")).toHaveValue("Minha");
  await expect(page.locator("#erro")).toContainText("mudou no controle");
  await expect(page.locator("#nao-salvo")).toBeVisible();
  // Descartar mostra a do controle.
  await page.click("#descartar");
  await expect(page.locator("#debounce_us")).toHaveValue("1000");
  await expect(page.locator("#nao-salvo")).toBeHidden();
});

// A-P2.18: a chave LOCK fecha com a página aberta: o formulário trava sem recarregar.
test("trava pela chave muda com a página aberta: modo e trava bloqueiam sozinhos", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await expect(page.locator("#modo")).toBeEnabled();
  await hid(page).byte(2, 17, P.ESTADO.tela | P.ESTADO.travaChave);
  await expect(page.locator("#nota-chave")).toBeVisible({ timeout: 5000 });
  await expect(page.locator("#modo")).toBeDisabled();
  await expect(page.locator("#gravador")).toBeDisabled();
  await hid(page).byte(2, 17, P.ESTADO.tela);
  await expect(page.locator("#modo")).toBeEnabled({ timeout: 5000 });
});

// Revisão do A-P1.4, achado 3: o menu do OLED muda o perfil sem mexer na
// info. A sincronização (1 vez por segundo) lê também os 4 perfis.
test("perfil mudado no menu do OLED com a página aberta: a tela acompanha", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  const ativo = await page.evaluate(() => (window as unknown as { __hid: { rel: Record<number, Uint8Array> } }).__hid.rel[2][6]);
  await expect(page.locator("#editar")).toHaveValue(String(ativo));
  const antes = await page.locator("#socd").inputValue();
  const outro = (await page.locator("#socd option").evaluateAll((os) => os.map((o) => (o as HTMLOptionElement).value)))
    .find((v) => v !== antes)!;
  await hid(page).byte(3 + ativo, 0, Number(outro));
  await expect(page.locator("#socd")).toHaveValue(outro, { timeout: 5000 });
  await expect(page.locator("#nao-salvo")).toBeHidden();
});

// Revisão, achado 7: abrir um controle de protocolo 3 depois de um de
// protocolo 4 não herda a config do anterior (Exportar desabilitado).
test("troca de um controle de protocolo 4 para um de protocolo 3: nada da config anterior", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await expect(page.locator("#exportar")).toBeEnabled();
  await hid(page).desconectar();
  await expect(page.locator("#estado")).toContainText("Desconectado");
  const v3 = await page.evaluate(() => {
    const r = (window as unknown as { __hid: { rel: Record<number, Uint8Array> } }).__hid.rel[2];
    return Array.from(r.slice(0, 24), (x, i) => (i === 0 ? 3 : x).toString(16).padStart(2, "0")).join("");
  });
  await hid(page).definir(2, v3);
  await hid(page).conectar();
  await expect(page.locator("#antigo")).toBeVisible();
  await expect(page.locator("#exportar")).toBeDisabled();
  await expect(page.locator("#salvar")).toBeDisabled();
});

// A-P2.8: "aplicar" só termina depois da gravação; 9 e 10 viram erro claro.
test("salvar espera a gravação adiada (aceito → executado)", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true, leiturasGravacao: 15 });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await page.fill("#nome", "Adiado");
  await page.click("#salvar");
  await expect(page.locator("#mensagem")).toContainText("Salvo e conferido");
});

test("gravação que falha no controle: erro com o motivo, nada de 'salvo'", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true, resultadoAplicar: P.SIT.gravacaoFalhou });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  const diag = V.diagnostico.find((d) => d.nome === "tudo preenchido").hex; // gravacao = 3 (erro NVS)
  await hid(page).definir(10, diag);
  await page.fill("#nome", "Falha");
  await page.click("#salvar");
  await expect(page.locator("#erro")).toContainText("não conseguiu gravar");
  await expect(page.locator("#erro")).toContainText("NVS");
  await expect(page.locator("#mensagem")).not.toContainText("Salvo");
  await expect(page.locator("#nao-salvo")).toBeVisible();
});

test("config mudou no controle entre o SET e o aplicar (desatualizado): relê e pede para salvar de novo", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true, resultadoAplicar: P.SIT.desatualizado });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await page.fill("#nome", "Velho");
  await page.click("#salvar");
  await expect(page.locator("#erro")).toContainText("mudou no controle");
  await expect(page.locator("#nome")).toHaveValue("Velho");
  await expect(page.locator("#nao-salvo")).toBeVisible();
});

// A-P2.15: o backup exportado é o que está no controle (sempre importável).
test("exportar backup com edição inválida exporta o que está no controle", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await page.fill("#nome", "Ação!");
  const baixou = page.waitForEvent("download");
  await page.click("#exportar");
  const arq = await baixou;
  const texto = readFileSync(await arq.path(), "utf8");
  const c = P.lerBackup(texto);
  expect(P.configValida(c)).toBe(true);
  expect(c.perfis[c.ativo].nome).toBe(V.info[0].config.perfis[c.ativo].nome);
  await expect(page.locator("#mensagem")).toContainText("ficaram de fora");
});

// A-P3.6: build composto (modo 10): mostra, não salva.
test("modo 10 (XInput composto): aviso de experimental e Salvar desabilitado", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true, modo: 10 });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await expect(page.locator("#modo")).toHaveValue("10");
  await expect(page.locator("#alertas")).toContainText("experimental");
  await expect(page.locator("#salvar")).toBeDisabled();
});

// A-P3.15: relatório de travamento de outro firmware.
test("travamento de outro firmware: aviso do elf", async ({ page }) => {
  await instalarHid(page, { jaPermitido: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  const est = P.deHex(V.estatisticas[0].hex);
  est[1] |= P.ESTAT.travamento;
  await hid(page).definir(8, P.paraHex(est));
  await hid(page).definir(10, V.diagnostico.find((d) => d.nome === "tudo preenchido").hex);
  await hid(page).definir(11, V.travamento.find((d) => d.nome === "loopTask, 3 enderecos").hex);
  await expect(page.locator("#travamento")).toBeVisible({ timeout: 5000 });
  await expect(page.locator("#travamento-texto")).toContainText("elf do firmware que travou: 9f3a00c7");
  await expect(page.locator("#travamento-elf")).toContainText("outro firmware");
  await expect(page.locator("#d-ultima-gravacao")).toContainText("NVS");
  await expect(page.locator("#d-carga")).toContainText("recuperada");
});

// A-P2.48: relato no GitHub já preenchido.
test("relatar no GitHub abre o formulário de relato com o diagnóstico", async ({ page }) => {
  await page.addInitScript(() => {
    (window as unknown as { __aberto: string[] }).__aberto = [];
    window.open = (u) => { (window as unknown as { __aberto: string[] }).__aberto.push(String(u)); return null; };
  });
  await instalarHid(page, { jaPermitido: true });
  await page.goto(URL_CONF);
  await expect(page.locator("#estado")).toContainText("Leverless falso");
  await page.click("#relatar");
  const [url] = await page.evaluate(() => (window as unknown as { __aberto: string[] }).__aberto);
  const u = new URL(url);
  expect(u.pathname).toMatch(/\/issues\/new$/);
  expect(u.searchParams.get("template")).toBe("2-relato-hardware.yml");
  expect(u.searchParams.get("versao")).toBe("2.1.0");
  expect(u.searchParams.get("anexos")).toContain("firmware: 2.1.0");
  await page.click("#copiar-diagnostico");
  await expect(page.locator("#diagnostico-texto")).toContainText("Leverless falso");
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
