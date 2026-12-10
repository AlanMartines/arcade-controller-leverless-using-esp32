// Lógica pura do overlay de entradas (sem DOM): testada em node por
// firmware/web/test/e2e/overlay-treino.test.mjs.
//
// - Histórico em notação numérica: porte de firmware/lib/core/src/input_history.{h,cpp}
//   (mesma regra de quando nasce uma entrada e mesmo texto do OLED).
// - Leitor da UART do overlay (R2-P2.47, firmware/src/main.cpp, overlaySend):
//   quadro de 6 bytes = 0xA5, máscara uint32 LE (bits de buttons.h), XOR dos
//   4 bytes da máscara. 921600 8N1. Sai um quadro a cada mudança da saída.
// - Gamepad API no mapeamento "standard" (XInput): mesmos pares de
//   lib/core/src/consoles.cpp (kXInputMap), com o D-pad nos botões 12..15 ou
//   nos sticks.
// - Gamepad API sem mapeamento "standard" (modo HID): botões na ordem do
//   layout HID e direções no hat, que o navegador entrega como eixo.
// - Geometria dos layouts de case/layouts/*.json (cópia em layouts.js).

import { BOTOES as BOTOES_PROTOCOLO, LAYOUT_HID } from "../configurar/protocolo.js";

// Bits de buttons.h, na ordem: a fonte única é protocolo.js (A-P3.68).
export const BOTOES = BOTOES_PROTOCOLO;
export const CAPTURE = 1 << 17;
const UP = 1, DOWN = 2, LEFT = 4, RIGHT = 8;
const DIRECOES = 0xf;
const TODOS = (1 << 17) - 1;
// Nomes curtos do histórico (kNames do input_history.cpp).
const CURTOS = ["U", "D", "L", "R", "B1", "B2", "B3", "B4", "L1", "R1", "L2", "R2", "S1", "S2", "L3", "R3", "A1"];

// ----------------------------------------------------------- notação --

// Direção da máscara no teclado numérico (1..9, 5 = neutro); opostos juntos
// contam como neutro naquele eixo (numpadDirection).
export function direcaoNumerica(m) {
  let h = 0;
  let v = 0;
  if (m & LEFT && !(m & RIGHT)) h = -1;
  if (m & RIGHT && !(m & LEFT)) h = 1;
  if (m & UP && !(m & DOWN)) v = 1;
  if (m & DOWN && !(m & UP)) v = -1;
  return 5 + h + 3 * v;
}

// "6+B1+B2" (formatHistoryEntry).
export function textoEntrada(e) {
  let s = String(e.dir >= 1 && e.dir <= 9 ? e.dir : 5);
  for (let i = 4; i < 17; i++) if (e.botoes & (1 << i)) s += `+${CURTOS[i]}`;
  return s;
}

// Histórico como o do OLED (InputHistory): nasce uma entrada quando a direção
// muda ou quando algum botão (não direção) é apertado. `agoraMs` é o relógio
// de quem chama (performance.now / timeStamp do evento).
export class Historico {
  constructor(tamanho = 16) {
    this.tamanho = tamanho;
    this.limpar();
  }

  limpar() {
    this.entradas = []; // mais recente primeiro
    this.anterior = 0;
    this.ultimoMs = null;
    this.revisao = (this.revisao || 0) + 1;
  }

  atualizar(mascara, agoraMs) {
    const m = mascara & TODOS;
    if (this.ultimoMs === null) {
      this.ultimoMs = agoraMs;
      this.anterior = 0; // o que já está segurado no começo conta como aperto
    }
    const dir = direcaoNumerica(m);
    const apertados = m & ~this.anterior & ~DIRECOES;
    const mudouDir = dir !== direcaoNumerica(this.anterior);
    this.anterior = m;
    if (!mudouDir && !apertados) return false;
    this.entradas.unshift({ dir, botoes: apertados, dtMs: Math.max(0, Math.floor(agoraMs - this.ultimoMs)) });
    this.ultimoMs = agoraMs;
    if (this.entradas.length > this.tamanho) this.entradas.pop();
    this.revisao++;
    return true;
  }

  // Linha compacta (formatHistoryLine): mais recentes à direita, neutro sem
  // botão omitido, espaço entre grupos separados por mais de `pausaMs`.
  linha(maxLetras = 40, pausaMs = 500) {
    let s = "";
    let pausa = false;
    for (const e of this.entradas) {
      if (!(e.dir === 5 && e.botoes === 0)) {
        const tok = textoEntrada(e);
        const extra = pausa ? 1 : 0;
        if (s.length + tok.length + extra > maxLetras) break;
        s = tok + (extra ? " " : "") + s;
        pausa = false;
      }
      if (e.dtMs > pausaMs && s.length) pausa = true;
    }
    return s;
  }
}

// ------------------------------------------------------- UART (Serial) --

export const SERIAL_BAUD = 921600;
export const SERIAL_SYNC = 0xa5;

// Monta um leitor com estado: ler(bytes) devolve as máscaras completas que
// chegaram. Ressincroniza pelo 0xA5 e pelo XOR (a FIFO do firmware pode
// cortar um quadro quando enche).
export function criarLeitorSerial() {
  let buf = [];
  let descartados = 0;
  const ler = (bytes) => {
    const saida = [];
    for (const b of bytes) buf.push(b & 0xff);
    while (buf.length >= 6) {
      if (buf[0] !== SERIAL_SYNC || (buf[1] ^ buf[2] ^ buf[3] ^ buf[4]) !== buf[5]) {
        buf.shift();
        descartados++;
        continue;
      }
      saida.push((buf[1] | (buf[2] << 8) | (buf[3] << 16) | (buf[4] << 24)) >>> 0);
      buf = buf.slice(6);
    }
    return saida;
  };
  ler.descartados = () => descartados;
  return ler;
}

// Quadro do firmware (para testes e para o modo demonstração).
export function quadroSerial(m) {
  const b = [m & 0xff, (m >>> 8) & 0xff, (m >>> 16) & 0xff, (m >>> 24) & 0xff];
  return Uint8Array.from([SERIAL_SYNC, ...b, b[0] ^ b[1] ^ b[2] ^ b[3]]);
}

// ---------------------------------------------------------- Gamepad API --

// Botão do mapeamento "standard" → bit de buttons.h (consoles.cpp, XInput:
// A=B1, B=B2, X=B3, Y=B4, LB=L1, RB=R1, LT=L2, RT=R2, Back=S1, Start=S2,
// LS=L3, RS=R3, Guide=A1; 12..15 = D-pad).
export const PADRAO_PARA_BIT = [4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0, 1, 2, 3, 16];

// Máscara a partir de um Gamepad (ou de um objeto com buttons/axes). Os dois
// sticks também valem como direção (modo D-pad = stick esquerdo/direito).
export function mascaraDoGamepad(p, limiar = 0.5) {
  let m = 0;
  (p.buttons || []).forEach((b, i) => {
    const apertado = typeof b === "object" ? b.pressed || b.value > limiar : b > limiar;
    if (apertado && i < PADRAO_PARA_BIT.length) m |= 1 << PADRAO_PARA_BIT[i];
  });
  const ax = p.axes || [];
  for (const k of [0, 2]) {
    const x = ax[k] || 0;
    const y = ax[k + 1] || 0;
    if (x <= -limiar) m |= LEFT;
    if (x >= limiar) m |= RIGHT;
    if (y <= -limiar) m |= UP; // na Gamepad API, y negativo = cima
    if (y >= limiar) m |= DOWN;
  }
  return m >>> 0;
}

// Hat do modo HID na Gamepad API (A-P2.17). O Chrome entrega o hat de um
// controle sem mapeamento "standard" como um eixo depois dos analógicos:
// 8 posições em passos de 2/7 (-1 = cima, -5/7 = cima-direita, ... 1 =
// cima-esquerda) e um valor acima de 1 (≈ 1,29) solto. No Linux ele pode
// vir como dois eixos HAT0X/HAT0Y (-1, 0, 1). Devolve a máscara das
// direções (UP 1, DOWN 2, LEFT 4, RIGHT 8) ou null se nenhum eixo parece um
// hat. Os 6 primeiros eixos são os analógicos do relatório (x y z rz rx ry).
// Não conferido num aparelho de verdade: o mapeamento muda com o sistema.
const HAT8 = [UP, UP | RIGHT, RIGHT, DOWN | RIGHT, DOWN, DOWN | LEFT, LEFT, UP | LEFT];
export function direcoesDoHat(axes, primeiro = 6) {
  const ax = axes || [];
  const discreto = (v) => v === -1 || v === 0 || v === 1;
  if (ax.length === primeiro + 2 && discreto(ax[primeiro]) && discreto(ax[primeiro + 1])) {
    const x = ax[primeiro];
    const y = ax[primeiro + 1];
    return (y < 0 ? UP : 0) | (y > 0 ? DOWN : 0) | (x < 0 ? LEFT : 0) | (x > 0 ? RIGHT : 0);
  }
  for (let i = primeiro; i < ax.length; i++) {
    const v = ax[i];
    if (v > 1.05 && v < 1.5) return 0; // solto
    const k = Math.round((v + 1) * 3.5);
    if (k >= 0 && k <= 7 && Math.abs(v - (k * 2 / 7 - 1)) < 0.01) return HAT8[k];
  }
  return null;
}

// Máscara de um controle no modo HID pela Gamepad API (mapeamento ""):
// botões na ordem do layout HID (`layoutHid`, 0 = PS3/DInput, 1 =
// Android/Linux) e direções no hat; sem hat, os dois primeiros eixos.
export function mascaraDoPadHid(p, layoutHid = 0) {
  let m = 0;
  (LAYOUT_HID[layoutHid] || LAYOUT_HID[0]).forEach((bit, i) => {
    if (bit >= 0 && p.buttons[bit] && p.buttons[bit].pressed) m |= 1 << i;
  });
  const hat = direcoesDoHat(p.axes);
  const dir = hat === null ? mascaraDoGamepad({ buttons: [], axes: (p.axes || []).slice(0, 2) }) & DIRECOES : hat;
  return (m | dir) >>> 0;
}

// ------------------------------------------------------------- layouts --

// Peças a desenhar: [{nome, bit, x, y, d}] em mm (y para trás, como no
// case; quem desenha inverte o y). `alavanca` devolve também a haste.
export function pecasDoLayout(layout, alavanca = false) {
  if (alavanca && layout.alavanca) {
    const a = layout.alavanca;
    const [cx, cy] = a.centro;
    const pecas = [];
    for (const [nome, [x, y]] of Object.entries(a.vewlix)) pecas.push({ nome, bit: BOTOES.indexOf(nome), x: cx + x, y: cy + y, d: 30 });
    for (const [nome, [x, y]] of Object.entries(a.auxiliares)) pecas.push({ nome, bit: BOTOES.indexOf(nome), x: cx + x, y: cy + y, d: 24 });
    return { pecas, haste: { x: cx, y: cy, r: 22 } };
  }
  const pecas = Object.entries(layout.botoes).map(([nome, [x, y, d]]) => ({ nome, bit: BOTOES.indexOf(nome), x, y, d }));
  return { pecas, haste: null };
}

// Caixa (x, y, largura, altura) do viewBox do SVG, com y já invertido.
export function caixaDoLayout({ pecas, haste }, margem = 6) {
  const itens = pecas.map((p) => [p.x, p.y, p.d / 2]);
  if (haste) itens.push([haste.x, haste.y, haste.r + 8]);
  const x0 = Math.min(...itens.map(([x, , r]) => x - r)) - margem;
  const x1 = Math.max(...itens.map(([x, , r]) => x + r)) + margem;
  const y0 = Math.min(...itens.map(([, y, r]) => -y - r)) - margem;
  const y1 = Math.max(...itens.map(([, y, r]) => -y + r)) + margem;
  return [x0, y0, x1 - x0, y1 - y0].map((v) => Math.round(v * 10) / 10);
}

// Deslocamento da bola da alavanca (mm) para a máscara (opostos = centro).
export function posicaoHaste(m, raio = 12) {
  const d = direcaoNumerica(m);
  const h = ((d - 1) % 3) - 1;
  const v = Math.floor((d - 1) / 3) - 1;
  const k = h && v ? Math.SQRT1_2 : 1;
  return { dx: h * raio * k, dy: -v * raio * k };
}

// Rótulos dos botões no desenho.
export const ROTULOS = { UP: "↑", DOWN: "↓", LEFT: "←", RIGHT: "→" };
export const rotulo = (nome) => ROTULOS[nome] || nome;

// ------------------------------------------------------------- opções --

export const FUNDOS = ["transparente", "verde", "magenta", "escuro", "claro"];
export const FONTES = ["webhid", "gamepad", "serial"];

// Opções da URL (para colar na fonte do OBS).
export function lerOpcoes(busca, layouts) {
  const q = new URLSearchParams(busca);
  const nomes = Object.keys(layouts);
  const layout = nomes.includes(q.get("layout")) ? q.get("layout") : "hitbox";
  return {
    fonte: FONTES.includes(q.get("fonte")) ? q.get("fonte") : "gamepad",
    layout,
    alavanca: q.get("alavanca") === "1" && Boolean(layouts[layout].alavanca),
    fundo: FUNDOS.includes(q.get("fundo")) ? q.get("fundo") : "transparente",
    historico: q.get("historico") !== "0",
    limpo: q.get("limpo") === "1",
    layout_hid: q.get("layout_hid") === "1" ? 1 : 0,
    lang: q.get("lang") === "en" ? "en" : "",
  };
}

export function urlDasOpcoes(base, o) {
  const q = new URLSearchParams({ fonte: o.fonte, layout: o.layout, fundo: o.fundo, historico: o.historico ? "1" : "0", limpo: "1" });
  if (o.alavanca) q.set("alavanca", "1");
  if (o.layout_hid) q.set("layout_hid", "1");
  if (o.lang) q.set("lang", o.lang);
  return `${base}?${q}`;
}
