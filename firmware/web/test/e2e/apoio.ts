// Apoio dos testes de interface: páginas servidas por page.route (sem
// servidor), console sem erros, axe-core, e os dispositivos falsos
// (WebHID, Gamepad API e Web Serial) injetados por addInitScript.
//
// O WebHID falso responde com os BYTES dos vetores do firmware
// (firmware/test/vetores/protocolo4.json, gerados do lib/core) e imita as
// regras do feature.cpp que a página precisa ver (com `comId`, o GET vem com
// o ID do relatório no 1º byte, como o Chrome pode entregar): situação no relatório 7,
// trava (configChangeAllowed + comandos 2, 3, 4, 8, 10 e 11), perfil ativo que
// não pode ser desativado, confirmação física dos comandos 3 e 4 e
// "aplicar" que troca a configuração publicada pela que foi escrita depois
// de a gravação adiada terminar (situação 1 por algumas leituras, depois 8,
// ou 9 = a gravação falhou, ou 10 = a config mudou no controle).
import { test as base, expect, type BrowserContext, type Page } from "@playwright/test";
import AxeBuilder from "@axe-core/playwright";
import { readFileSync, existsSync, statSync } from "node:fs";
import { fileURLToPath } from "node:url";
import path from "node:path";
import * as P from "../../protocolo.js";

const AQUI = path.dirname(fileURLToPath(import.meta.url));
export const RAIZ = path.resolve(AQUI, "../../../..");
export const DOCS = "http://localhost:4173";      // docs/ (GitHub Pages)
export const WIFI = "http://127.0.0.1:4174";      // firmware/web (página do modo Wi-Fi)
export const V = JSON.parse(readFileSync(path.join(RAIZ, "firmware/test/vetores/protocolo4.json"), "utf8"));

const TIPOS: Record<string, string> = {
  ".html": "text/html; charset=utf-8", ".js": "text/javascript; charset=utf-8", ".mjs": "text/javascript; charset=utf-8",
  ".css": "text/css; charset=utf-8", ".json": "application/json", ".svg": "image/svg+xml", ".png": "image/png",
  ".webmanifest": "application/manifest+json", ".txt": "text/plain; charset=utf-8",
};

// Serve uma pasta inteira num endereço (index.html nas pastas).
export async function servir(context: BrowserContext, origem: string, pasta: string) {
  await context.route(`${origem}/**`, async (route) => {
    const url = new URL(route.request().url());
    let arq = path.join(pasta, decodeURIComponent(url.pathname));
    if (!arq.startsWith(pasta)) return route.fulfill({ status: 403 });
    if (existsSync(arq) && statSync(arq).isDirectory()) arq = path.join(arq, "index.html");
    if (!existsSync(arq)) return route.fulfill({ status: 404, body: "não existe" });
    return route.fulfill({ status: 200, body: readFileSync(arq),
      headers: { "Content-Type": TIPOS[path.extname(arq)] || "application/octet-stream" } });
  });
}

// `page` com docs/ servido e um coletor de erros de console: o teste falha se
// a página escrever um erro (inclui violação de CSP/Trusted Types) ou lançar
// exceção. Quem espera um erro tira ele de `erros`.
export const test = base.extend<{ erros: string[] }>({
  page: async ({ page, context }, use) => {
    await servir(context, DOCS, path.join(RAIZ, "docs"));
    await use(page);
  },
  erros: [async ({ page }, use) => {
    const erros: string[] = [];
    page.on("console", (m) => { if (m.type() === "error") erros.push(m.text()); });
    page.on("pageerror", (e) => erros.push(`exceção: ${e.message}`));
    await use(erros);
    expect(erros, "erros no console da página").toEqual([]);
  }, { auto: true }],
});
export { expect };

// axe-core (WCAG 2.0/2.1/2.2 A e AA).
export async function semViolacoes(page: Page, excluir: string[] = []) {
  let axe = new AxeBuilder({ page }).withTags(["wcag2a", "wcag2aa", "wcag21a", "wcag21aa", "wcag22aa"]);
  for (const sel of excluir) axe = axe.exclude(sel);
  const r = await axe.analyze();
  const resumo = r.violations.map((v) => `${v.id} (${v.impact}): ${v.nodes.map((n) => n.target.join(" ")).slice(0, 4).join(", ")}`);
  expect(resumo, "violações do axe-core").toEqual([]);
}

// Aperta Tab até o foco chegar em `seletor` (só teclado). Devolve quantos Tabs.
export async function tabAte(page: Page, seletor: string, max = 80) {
  for (let i = 1; i <= max; i++) {
    await page.keyboard.press("Tab");
    if (await page.evaluate((s) => document.activeElement?.matches(s) ?? false, seletor)) return i;
  }
  throw new Error(`o Tab não chegou em ${seletor}`);
}

// O elemento focado tem contorno visível (WCAG 2.4.7)?
export async function focoVisivel(page: Page) {
  return page.evaluate(() => {
    const el = document.activeElement as HTMLElement;
    const s = getComputedStyle(el);
    return s.outlineStyle !== "none" && parseFloat(s.outlineWidth) >= 2;
  });
}

// ------------------------------------------------------------- WebHID --

export type OpcoesHid = {
  modo?: number; trava?: boolean; chave?: boolean; estado?: number;
  protocoloInfo?: number; protocoloResposta?: number; jaPermitido?: boolean; leiturasConfirmacao?: number;
  // Aplicar: leituras do relatório 7 em "aceito" antes do resultado, e o
  // resultado (8 executado, 9 a gravação falhou, 10 desatualizado).
  leiturasGravacao?: number; resultadoAplicar?: number;
  // O Chrome pode devolver o ID do relatório no 1º byte do GET: o falso
  // imita isso em todos os relatórios (revisão, achado 2).
  comId?: boolean;
};

const hexDe = (b: Uint8Array) => Array.from(b, (x) => x.toString(16).padStart(2, "0")).join("");

// Bytes de cada relatório GET, a partir dos vetores (info do vetor 0 com
// estado e avisos limpos; perfis do mesmo vetor).
export function dadosHid(o: OpcoesHid = {}) {
  const v = V.info[0];
  const info = P.deHex(v.hex);
  info[0] = o.protocoloInfo ?? P.PROTOCOLO;
  info[4] = o.modo ?? 0;
  info[5] = o.trava ? 1 : 0;
  info[17] = (o.estado ?? P.ESTADO.tela) | (o.chave ? P.ESTADO.travaChave : 0);
  info[18] = 0;
  info.fill(0, 20, 24);
  // O firmware de protocolo 3 (2.1.0) responde a info com 24 bytes.
  const rel: Record<number, string> = { 2: hexDe(info[0] === 3 ? info.slice(0, P.TAM_INFO_V3) : info) };
  v.config.perfis.forEach((p: unknown, i: number) => { rel[3 + i] = hexDe(P.codificarPerfil(p)); });
  rel[8] = V.estatisticas[0].hex;
  rel[9] = V.historico[0].hex;
  rel[10] = V.diagnostico.find((d: { nome: string }) => d.nome === "nada").hex;
  rel[11] = V.travamento.find((d: { nome: string }) => d.nome === "ausente").hex;
  return { rel, ativo: info[6], protocoloResposta: o.protocoloResposta ?? o.protocoloInfo ?? P.PROTOCOLO, jaPermitido: o.jaPermitido ?? false,
    comId: Boolean(o.comId), chave: Boolean(o.chave), leiturasConfirmacao: o.leiturasConfirmacao ?? 3,
    leiturasGravacao: o.leiturasGravacao ?? 2, resultadoAplicar: o.resultadoAplicar ?? 8 };
}

// Roda dentro da página (addInitScript): não pode usar nada de fora.
function hidFalso(d: ReturnType<typeof dadosHid>) {
  const hex = (s: string) => Uint8Array.from((s.match(/../g) || []).map((h) => parseInt(h, 16)));
  const rel: Record<number, Uint8Array> = {};
  for (const [k, v] of Object.entries(d.rel)) rel[Number(k)] = hex(v);
  let encenado: Record<number, Uint8Array> | null = null;
  let sit = 0;
  let confirmando = 0;
  let gravando = 0;
  const log: [string, number, number[]][] = [];
  const ouvintes: Record<string, ((e: unknown) => void)[]> = {};
  const travado = () => rel[2][5] === 1 || d.chave || Boolean(rel[2][17] & 32);
  const copia = () => Object.fromEntries(Object.entries(rel).map(([k, v]) => [k, Uint8Array.from(v)]));
  let permitido = d.jaPermitido;
  const disp = {
    vendorId: 0x303a, productId: 0x4005, productName: "Leverless falso", opened: false,
    collections: [{ usagePage: 1, usage: 5 }, { usagePage: 0xff00, usage: 1 }],
    async open() { this.opened = true; },
    async close() { this.opened = false; },
    async forget() { this.opened = false; permitido = false; },
    async receiveFeatureReport(id: number) {
      log.push(["get", id, []]);
      let b: Uint8Array;
      if (id === 7) {
        if (sit === 3 && --confirmando <= 0) sit = 8;
        if (gravando && --gravando <= 0) {
          // A gravação adiada terminou: publica (8) ou descarta (9, 10).
          sit = d.resultadoAplicar;
          if (sit === 8 && encenado) Object.assign(rel, encenado);
          encenado = null;
        }
        b = Uint8Array.from([0x4c, 0x56, d.protocoloResposta, sit]);
      } else {
        if (!rel[id]) throw new DOMException("relatório desconhecido", "NotAllowedError");
        b = Uint8Array.from(rel[id]);
      }
      if (d.comId) b = Uint8Array.from([id, ...b]);
      return new DataView(b.buffer);
    },
    async sendFeatureReport(id: number, dados: BufferSource) {
      const b = new Uint8Array(ArrayBuffer.isView(dados) ? dados.buffer.slice(dados.byteOffset, dados.byteOffset + dados.byteLength) : dados);
      log.push(["set", id, Array.from(b)]);
      if (id === 7) {
        if (b[0] !== 0x4c || b[1] !== 0x56 || b[2] !== d.protocoloResposta) { sit = 6; return; }
        const cmd = b[3];
        if (travado() && [2, 3, 4, 8, 10, 11].includes(cmd)) { sit = 2; return; }
        if (cmd === 1 || cmd === 2) {
          sit = 1;
          gravando = Math.max(1, d.leiturasGravacao);
        } else if (cmd === 3 || cmd === 4) {
          sit = 3;
          confirmando = d.leiturasConfirmacao;
        } else sit = 8;
        return;
      }
      const prox = encenado || copia();
      if (id === 2) {
        if (b[0] !== 4) { sit = 6; return; }
        const n = Uint8Array.from(prox[2]);
        for (let i = 4; i <= 16; i++) if (i !== 7) n[i] = b[i];
        n[19] = b[19];
        n.set(b.subarray(24, 44), 24);
        if (travado() && (n[5] !== 1 || n[4] !== rel[2][4])) { sit = 2; return; }
        prox[2] = n;
      } else if (id >= 3 && id <= 6) {
        if (b.length < 38 || (prox[2][6] === id - 3 && b[20] === 0)) { sit = 7; return; }
        prox[id] = Uint8Array.from(b.subarray(0, 38));
      } else return;
      encenado = prox;
      sit = 1;
    },
    addEventListener(n: string, f: (e: unknown) => void) { (ouvintes[n] ||= []).push(f); },
    removeEventListener(n: string, f: (e: unknown) => void) { ouvintes[n] = (ouvintes[n] || []).filter((g) => g !== f); },
  };
  const hid = new EventTarget() as EventTarget & Record<string, unknown>;
  hid.getDevices = async () => (permitido ? [disp] : []);
  hid.requestDevice = async () => { permitido = true; return [disp]; };
  const evento = (tipo: string) => Object.assign(new Event(tipo), { device: disp });
  (window as unknown as Record<string, unknown>).__hid = {
    log, disp, rel,
    definir(id: number, h: string) { rel[id] = hex(h); },
    // Muda um byte de um relatório (como se o menu, um atalho ou a chave
    // LOCK mudassem algo no controle).
    byte(id: number, i: number, v: number) { rel[id][i] = v; },
    entrada(bytes: number[]) {
      const ev = { reportId: 1, data: new DataView(Uint8Array.from(bytes).buffer), timeStamp: performance.now(), device: disp };
      for (const f of ouvintes.inputreport || []) f(ev);
    },
    desconectar() { disp.opened = false; hid.dispatchEvent(evento("disconnect")); },
    conectar() { hid.dispatchEvent(evento("connect")); },
  };
  Object.defineProperty(Navigator.prototype, "hid", { get: () => hid, configurable: true });
}

export async function instalarHid(page: Page, o: OpcoesHid = {}) {
  await page.addInitScript(hidFalso, dadosHid(o));
}

// Relatório 1 (gamepad, 11 bytes) do modo HID para uma máscara, no layout
// DInput (0): eixos no centro, hat (byte 6: 0 = solto, 1..8 a partir de cima
// no sentido horário) e botões uint32 LE em 7..10.
export function relatorioGamepad(mascara: number) {
  const b = new Array(11).fill(0);
  let bot = 0;
  P.LAYOUT_HID[0].forEach((bit: number, i: number) => { if (bit >= 0 && mascara & (1 << i)) bot |= 1 << bit; });
  const v = (mascara & 1 ? -1 : 0) + (mascara & 2 ? 1 : 0);
  const h = (mascara & 4 ? -1 : 0) + (mascara & 8 ? 1 : 0);
  const HAT: Record<string, number> = { "-1,0": 1, "-1,1": 2, "0,1": 3, "1,1": 4, "1,0": 5, "1,-1": 6, "0,-1": 7, "-1,-1": 8 };
  b[6] = HAT[`${v},${h}`] || 0;
  b.splice(7, 4, bot & 0xff, (bot >> 8) & 0xff, (bot >> 16) & 0xff, (bot >>> 24) & 0xff);
  return b;
}

// Relatório 9 (histórico) como o firmware monta: [{mascara, dt_us}], o mais
// recente primeiro.
export function relatorioHistorico(revisao: number, entradas: [number, number][]) {
  const b = new Uint8Array(P.TAM.historico);
  b[0] = revisao & 0xff;
  b[1] = (revisao >> 8) & 0xff;
  b[2] = Math.min(entradas.length, 10);
  entradas.slice(0, 10).forEach(([m, dt], i) => {
    const d = Math.min(dt, 0xffffff);
    b.set([m & 0xff, (m >> 8) & 0xff, (m >> 16) & 0xff, d & 0xff, (d >> 8) & 0xff, (d >> 16) & 0xff], 3 + 6 * i);
  });
  return hexDe(b);
}

// ---------------------------------------------------- Gamepad e Serial --

function gamepadFalso() {
  const pads: (Gamepad | null)[] = [];
  (window as unknown as Record<string, unknown>).__pads = {
    definir(id: string, botoes: number[], eixos: number[] = [0, 0, 0, 0], mapping = "standard") {
      pads[0] = {
        id, index: 0, connected: true, mapping, timestamp: performance.now(), axes: eixos,
        buttons: Array.from({ length: 17 }, (_, i) => ({ pressed: botoes.includes(i), touched: botoes.includes(i), value: botoes.includes(i) ? 1 : 0 })),
      } as unknown as Gamepad;
    },
  };
  Navigator.prototype.getGamepads = function () { return pads; };
}

export async function instalarGamepad(page: Page) {
  await page.addInitScript(gamepadFalso);
}

function serialFalso() {
  let ctrl: ReadableStreamDefaultController<Uint8Array> | null = null;
  const porta = {
    readable: null as ReadableStream<Uint8Array> | null,
    async open(o: { baudRate: number }) {
      (window as unknown as Record<string, unknown>).__baud = o.baudRate;
      this.readable = new ReadableStream({ start(c) { ctrl = c; } });
    },
    async close() {},
  };
  (window as unknown as Record<string, unknown>).__serial = {
    enviar(bytes: number[]) { ctrl?.enqueue(Uint8Array.from(bytes)); },
  };
  Object.defineProperty(Navigator.prototype, "serial", {
    get: () => ({ requestPort: async () => porta, getPorts: async () => [], addEventListener() {} }), configurable: true,
  });
}

export async function instalarSerial(page: Page) {
  await page.addInitScript(serialFalso);
}
