// Lógica pura do treino de execução (sem DOM): testada em node por
// firmware/web/test/e2e/overlay-treino.test.mjs.
//
// Entrada: o relatório 9 (histórico, protocolo 4; layout em
// firmware/lib/core/src/feature.h e decodificarHistorico em
// ../configurar/protocolo.js): revisão uint16 e até 10 entradas
// {máscara, dt_us}, a mais recente primeiro. Uma entrada a cada mudança da
// máscara que vai para o jogo (aperto e soltura); dt_us = tempo desde a
// mudança anterior, medido pelo firmware (satura em 0xFFFFFF ≈ 16,8 s).
// Nada daqui volta ao controle: a página só lê.

import { direcaoNumerica } from "../overlay/overlay.js";
import { BOTOES as BOTOES_PROTOCOLO } from "../configurar/protocolo.js";

export { direcaoNumerica };
export const QUADRO_US = 1e6 / 60; // 1 quadro a 60 Hz (o controle não sabe o quadro do jogo)
export const DT_SATURADO = 0xffffff;
// B1..R2, L3, R3 (os que contam como ataque, como em conformity.cpp).
export const ATAQUES = 0xff0 | (1 << 14) | (1 << 15);
// Ordem dos bits de buttons.h, da fonte única (protocolo.js; A-P3.68), mais o
// Capture (bit 17, só na UART e no Switch).
export const BOTOES = [...BOTOES_PROTOCOLO, "Capture"];

export const quadros = (us) => us / QUADRO_US;
export const nomes = (m) => BOTOES.filter((_, i) => m & (1 << i));

// --------------------------------------------------------- linha do tempo --

// Junta as leituras do relatório 9 numa linha do tempo com tempo absoluto
// (µs desde a primeira entrada vista). A revisão diz quantas entradas são
// novas; se passou de 10 entre duas leituras, as que faltam viram uma
// marca de perda ({perda: n}) e o tempo depois dela fica sem referência.
export class LinhaDoTempo {
  constructor(maximo = 5000) {
    this.maximo = maximo;
    this.limpar();
  }

  limpar() {
    this.eventos = [];
    this.reancorar();
    this.perdidas = 0;
    this.t = 0;
    this.mascara = 0;
  }

  // Esquece a revisão (nova conexão): a próxima leitura só ancora, sem
  // contar perda. Os eventos já guardados ficam.
  reancorar() {
    this.revisao = null;
  }

  // Devolve os eventos novos (cronológicos).
  acrescentar(h) {
    const novos = [];
    if (this.revisao === null) {
      // Primeira leitura: o que já estava no histórico é passado; só guarda
      // o estado atual.
      this.revisao = h.revisao;
      this.mascara = h.entradas.length ? h.entradas[0].mascara : 0;
      return novos;
    }
    const delta = (h.revisao - this.revisao) & 0xffff;
    this.revisao = h.revisao;
    if (!delta) return novos;
    // Revisão "voltou" (mais de meia volta do contador): o controle
    // reiniciou e o histórico recomeçou do zero. Não é perda: reancora
    // como numa primeira leitura (A-P2.16).
    if (delta > 0x8000) {
      this.mascara = h.entradas.length ? h.entradas[0].mascara : 0;
      return novos;
    }
    const n = Math.min(delta, h.entradas.length);
    if (delta > h.entradas.length) {
      const perda = delta - h.entradas.length;
      this.perdidas += perda;
      novos.push({ perda, t: this.t });
    }
    for (let i = n - 1; i >= 0; i--) {
      const { mascara, dt_us: dt } = h.entradas[i];
      const pausa = dt >= DT_SATURADO;
      this.t += dt;
      novos.push({ t: this.t, dt, mascara, ...(pausa ? { pausa: true } : {}) });
      this.mascara = mascara;
    }
    this.eventos.push(...novos);
    if (this.eventos.length > this.maximo) this.eventos.splice(0, this.eventos.length - this.maximo);
    return novos;
  }
}

// ----------------------------------------------------------- exercícios --

// "236+P" → {dirs: [2, 3, 6], botao: true}; "656" → {dirs: [6, 5, 6], botao: false}.
export function lerPadrao(texto) {
  const m = /^([1-9]+)(\+P)?$/.exec(texto);
  if (!m) throw new Error(`padrão inválido: ${texto}`);
  return { texto, dirs: [...m[1]].map(Number), botao: Boolean(m[2]) };
}

// Apertou um ataque (0 → 1) em algum dos eventos novos? `antes` é a máscara
// antes deles. Devolve { apertou, mascara } (a máscara depois do último).
export function apertouAtaque(novos, antes) {
  let m = antes;
  let apertou = false;
  for (const e of novos) {
    if (e.perda) continue;
    if (e.mascara & ~m & ATAQUES) apertou = true;
    m = e.mascara;
  }
  return { apertou, mascara: m };
}

export const EXERCICIOS = [
  { id: "236", nome: "Meia-lua para a frente (236 + ataque)", en: "Quarter circle forward (236 + attack)", padrao: "236+P" },
  { id: "214", nome: "Meia-lua para trás (214 + ataque)", en: "Quarter circle back (214 + attack)", padrao: "214+P" },
  { id: "623", nome: "Shoryuken / Z (623 + ataque)", en: "Dragon punch / Z (623 + attack)", padrao: "623+P" },
  { id: "41236", nome: "Meia-volta (41236 + ataque)", en: "Half circle forward (41236 + attack)", padrao: "41236+P" },
  { id: "66", nome: "Dash (66)", en: "Dash (66)", padrao: "656" },
  { id: "44", nome: "Backdash (44)", en: "Backdash (44)", padrao: "454" },
  { id: "plink", nome: "Plink / piano (dois ataques em seguida)", en: "Plink / piano (two attacks in a row)" },
  { id: "reacao", nome: "Reação (aperte quando a tela mudar)", en: "Reaction (press when the screen changes)" },
];

// Acha o movimento `padrao` nos eventos. Com botão: termina no aperto de um
// ataque com a direção final do padrão (ou logo depois de soltá-la, até
// `janelaUs`). Sem botão: termina na entrada da última direção. Movimentos
// que levam mais de `limiteUs` não contam. Cada resultado: {inicio, fim,
// total, passos[] (µs entre as etapas), botoes}.
export function acharMovimentos(eventos, padrao, { janelaUs = 10 * QUADRO_US, limiteUs = 1e6 } = {}) {
  const p = typeof padrao === "string" ? lerPadrao(padrao) : padrao;
  const k = p.dirs.length;
  const res = [];
  let dirs = [];
  let ant = 0;
  for (const e of eventos) {
    if (e.perda || e.pausa) {
      dirs = [];
      ant = e.mascara || 0;
      if (e.pausa) dirs.push({ dir: direcaoNumerica(e.mascara), t: e.t });
      continue;
    }
    const d = direcaoNumerica(e.mascara);
    const mudou = !dirs.length || dirs[dirs.length - 1].dir !== d;
    if (mudou) dirs.push({ dir: d, t: e.t });
    const apertou = e.mascara & ~ant & ATAQUES;
    ant = e.mascara;
    let fim;
    if (p.botao) {
      if (!apertou) continue;
      fim = dirs.length;
      // Soltou a direção pouco antes do aperto: ainda vale.
      if (fim > 1 && dirs[fim - 1].dir === 5 && p.dirs[k - 1] !== 5 && e.t - dirs[fim - 1].t <= janelaUs) fim--;
    } else {
      if (!mudou) continue;
      fim = dirs.length;
    }
    if (fim < k) continue;
    const cauda = dirs.slice(fim - k, fim);
    if (!cauda.every((x, i) => x.dir === p.dirs[i])) continue;
    const inicio = cauda[0].t;
    const final = p.botao ? e.t : cauda[k - 1].t;
    if (final - inicio > limiteUs) continue;
    const passos = cauda.slice(1).map((x, i) => x.t - cauda[i].t);
    if (p.botao) passos.push(e.t - cauda[k - 1].t);
    res.push({ inicio, fim: final, total: final - inicio, passos, botoes: p.botao ? apertou : 0 });
    // Com botão, a direção final pode começar outro; sem botão (66), não.
    dirs = p.botao ? dirs.slice(fim - 1) : [];
  }
  return res;
}

// Dois ataques diferentes apertados em seguida (plink, piano): intervalo
// entre os apertos, até `maxUs`. Apertos no mesmo evento dão 0.
export function acharPlinks(eventos, maxUs = 6 * QUADRO_US) {
  const res = [];
  let ant = 0;
  let ultimo = null;
  for (const e of eventos) {
    if (e.perda || e.pausa) {
      ultimo = null;
      ant = e.mascara || 0;
      continue;
    }
    const novos = e.mascara & ~ant & ATAQUES;
    ant = e.mascara;
    for (let b = 0; b < 18; b++) {
      if (!(novos & (1 << b))) continue;
      if (ultimo && ultimo.bit !== b && e.t - ultimo.t <= maxUs) {
        res.push({ inicio: ultimo.t, fim: e.t, total: e.t - ultimo.t, a: ultimo.bit, b });
        ultimo = null; // um par de cada vez
        continue;
      }
      ultimo = { bit: b, t: e.t };
    }
  }
  return res;
}

// Média, desvio-padrão (amostral), mínimo e máximo.
export function resumo(valores) {
  const n = valores.length;
  if (!n) return { n: 0, media: 0, desvio: 0, min: 0, max: 0 };
  const media = valores.reduce((a, b) => a + b, 0) / n;
  const desvio = n > 1 ? Math.sqrt(valores.reduce((a, v) => a + (v - media) ** 2, 0) / (n - 1)) : 0;
  return { n, media, desvio, min: Math.min(...valores), max: Math.max(...valores) };
}

// CSV da linha do tempo (vírgula, ponto decimal; uma linha por evento).
export function csv(eventos) {
  const linhas = ["indice,t_us,dt_us,mascara_hex,direcao,botoes,obs"];
  eventos.forEach((e, i) => {
    if (e.perda) {
      linhas.push(`${i},${e.t},,,,,"${e.perda} entradas perdidas"`);
      return;
    }
    const obs = e.pausa ? "pausa longa (dt saturado)" : "";
    const bot = nomes(e.mascara & ~0xf).join("+");
    linhas.push(`${i},${e.t},${e.dt},0x${e.mascara.toString(16).padStart(6, "0")},${direcaoNumerica(e.mascara)},${bot},${obs}`);
  });
  return `${linhas.join("\n")}\n`;
}

// "12,3 ms (0,74 quadro)".
export function textoTempo(us, lang = "pt-BR") {
  const ms = (us / 1000).toLocaleString(lang, { maximumFractionDigits: 1 });
  const q = quadros(us).toLocaleString(lang, { maximumFractionDigits: 2 });
  const um = Math.abs(quadros(us) - 1) < 1e-9;
  const palavra = String(lang).startsWith("en") ? (um ? "frame" : "frames") : (um ? "quadro" : "quadros");
  return `${ms} ms (${q} ${palavra})`;
}
