// Treino de execução com os tempos do firmware (R2-P2.48).
//
// Lê o relatório 9 (histórico com dt em µs, protocolo 4) a ~16 Hz pelo
// WebHID e mede movimentos (236, 214, 623, 41236 + ataque), dash e backdash,
// plink e reação. Só leitura: a página nunca manda relatório de saída nem
// comando ao controle. Lógica pura em treino.js; protocolo em
// ../configurar/protocolo.js; conexão WebHID comum em ../configurar/hid.js;
// textos (pt/en, ?lang=) em textos.js.
//
// Sem innerHTML (CSP com Trusted Types): tudo é montado com nós do DOM.

import * as P from "../configurar/protocolo.js";
import * as H from "../configurar/hid.js";
import { escolherIdioma, criarT, traduzirPagina } from "../configurar/textos.js";
import * as T from "./treino.js";
import { HTML_EN, TX } from "./textos.js";
import { Historico } from "../overlay/overlay.js";

const LANG = escolherIdioma();
const EN = LANG === "en";
const t = criarT(LANG, TX);
const LOCAL = EN ? "en" : "pt-BR";
const INTERVALO_MS = 62; // ~16 leituras por segundo: 10 entradas bastam até ~160 mudanças/s
const MAX_LINHAS = 200;

const $ = (id) => document.getElementById(id);
const novo = (tag, props = {}) => Object.assign(document.createElement(tag), props);

const linha = new T.LinhaDoTempo();
const notacao = new Historico(16);
let disp = null;
let hid = { layout: 0, dpad: 0 };
let temporizador = 0;
let reacoes = [];        // {total (µs), aproximado}
let reacaoT0 = 0;        // performance.now() do sinal; 0 = sem sinal
let reacaoEspera = 0;    // temporizador até o sinal; 0 = não está esperando
let mascaraHid = 0;
let mascaraHist = 0;     // máscara do histórico na última leitura (apertos fora do HID)
let contagemAnterior = 0;
let temRelatorioDeEntrada = false;

const exercicio = () => T.EXERCICIOS.find((e) => e.id === $("exercicio").value);

function estado(texto) {
  $("estado").textContent = texto;
}

// --------------------------------------------------------- resultados --

function resultados() {
  const ex = exercicio();
  if (ex.id === "reacao") return reacoes.map((r) => ({ ...r, passos: [], botoes: 0 }));
  if (ex.id === "plink") return T.acharPlinks(linha.eventos).map((r) => ({ ...r, passos: [], botoes: (1 << r.a) | (1 << r.b) }));
  return T.acharMovimentos(linha.eventos, ex.padrao);
}

function mostrarResultados() {
  const lista = resultados();
  const corpo = $("tentativas");
  const tempo = (us) => T.textoTempo(us, LOCAL);
  const linhas = lista.slice(-MAX_LINHAS).map((r, i, arr) => {
    const tr = novo("tr");
    const n = lista.length - arr.length + i + 1;
    const total = (r.aproximado ? "≈ " : "") + tempo(r.total);
    const etapas = r.passos.map((us) => (us / 1000).toLocaleString(LOCAL, { maximumFractionDigits: 1 })).join(" · ");
    tr.append(novo("td", { textContent: String(n) }), novo("td", { textContent: total }),
      novo("td", { textContent: etapas ? `${etapas} ms` : "–" }), novo("td", { textContent: T.nomes(r.botoes).join("+") || "–" }));
    return tr;
  }).reverse();
  corpo.replaceChildren(...linhas);
  const s = T.resumo(lista.map((r) => r.total));
  const itens = s.n ? [[t("tentativas"), String(s.n)], [t("media"), tempo(s.media)], [t("desvio"), tempo(s.desvio)],
    [t("melhor"), tempo(s.min)], [t("pior"), tempo(s.max)]] : [[t("tentativas"), "0"]];
  $("resumo").replaceChildren(...itens.map(([k, v]) => {
    const d = novo("div");
    d.append(novo("dt", { textContent: k }), novo("dd", { textContent: v }));
    return d;
  }));
  if (lista.length > contagemAnterior) {
    const r = lista[lista.length - 1];
    const valor = `${r.aproximado ? "≈ " : ""}${tempo(r.total)}`;
    $("ultimo").textContent = exercicio().id === "reacao" ? t("reacaoUlt", valor) : t("ultima", valor);
  }
  contagemAnterior = lista.length;
  $("perdas").textContent = linha.perdidas ? t("perdas", linha.perdidas) : "";
}

// ------------------------------------------------------------- leitura --

async function ler(id, tam) {
  return P.bytesDoRelatorio(await disp.receiveFeatureReport(id), id, tam);
}

async function acompanhar() {
  temporizador = 0;
  if (!disp) return;
  try {
    const novos = linha.acrescentar(P.decodificarHistorico(await ler(P.ID.historico, P.TAM.historico)));
    const chegada = performance.now();
    if (novos.length) {
      for (const e of novos) if (!e.perda) notacao.atualizar(e.mascara, e.t / 1000);
      $("entradas").textContent = notacao.linha(32) || "–";
      // Fora do modo HID (sem relatório de entrada), a reação vem da leitura
      // do histórico (≈ 60 ms de resolução); um aperto antes do sinal é
      // antecipação (A-P3.42).
      const { apertou, mascara } = T.apertouAtaque(novos, mascaraHist);
      mascaraHist = mascara;
      if (apertou && !temRelatorioDeEntrada && exercicio().id === "reacao") {
        if (reacaoT0) registrarReacao(chegada, true);
        else if (reacaoEspera) cedoDemais();
      }
      mostrarResultados();
    }
  } catch (e) {
    estado(t("erroHistorico", e.message));
  }
  temporizador = setTimeout(acompanhar, INTERVALO_MS);
}

// ------------------------------------------------------------- reação --

function registrarReacao(quando, aproximado) {
  if (!reacaoT0) return;
  reacoes.push({ total: Math.max(0, (quando - reacaoT0) * 1000), aproximado });
  reacaoT0 = 0;
  $("sinal").textContent = t("pronto");
  $("sinal").classList.remove("ja");
  mostrarResultados();
}

// Aperto antes do sinal: cancela a tentativa.
function cedoDemais() {
  clearTimeout(reacaoEspera);
  reacaoEspera = 0;
  $("sinal").textContent = t("cedo");
}

function novaReacao() {
  clearTimeout(reacaoEspera);
  reacaoT0 = 0;
  $("sinal").classList.remove("ja");
  $("sinal").textContent = t("espere");
  reacaoEspera = setTimeout(() => {
    // O sinal saiu: daqui em diante um aperto é reação, não antecipação.
    reacaoEspera = 0;
    reacaoT0 = performance.now();
    $("sinal").textContent = t("ja");
    $("sinal").classList.add("ja");
  }, 1500 + Math.random() * 2500);
}

function aoRelatorio(e) {
  if (e.reportId !== P.ID.gamepad) return;
  temRelatorioDeEntrada = true;
  try {
    const b = new Uint8Array(e.data.buffer, e.data.byteOffset, e.data.byteLength);
    const m = P.decodificarGamepad(b, hid.layout, hid.dpad);
    const apertou = m & ~mascaraHid & T.ATAQUES;
    mascaraHid = m;
    if (!apertou || exercicio().id !== "reacao") return;
    if (reacaoT0) registrarReacao(e.timeStamp, false);
    else if (reacaoEspera) cedoDemais();
  } catch { /* relatório de outro tamanho */ }
}

// ------------------------------------------------------------- conexão --

async function abrir(d) {
  if (disp) return;
  try {
    if (!d.opened) await d.open();
    disp = d;
    // Nova conexão (inclusive depois de o controle reiniciar): a revisão do
    // histórico recomeça; a primeira leitura só ancora (A-P2.16).
    linha.reancorar();
    temRelatorioDeEntrada = false;
    const info = P.decodificarInfo(await ler(P.ID.info, P.TAM.info));
    const perfil = P.decodificarPerfil(await ler(P.ID.perfil + info.global.ativo, P.TAM.perfil), info.global.ativo);
    hid = { layout: info.global.layout_hid, dpad: perfil.dpad };
    disp.addEventListener("inputreport", aoRelatorio);
    estado(t("conectadoA", d.productName, info.versao));
    acompanhar();
  } catch (e) {
    disp = null;
    estado(t("naoConectou", e.message));
  }
}

async function conectar() {
  try {
    const d = await H.pedir();
    if (d) await abrir(d);
  } catch (e) {
    estado(t("naoConectou", e.message));
  }
}

function perdeu() {
  disp.removeEventListener("inputreport", aoRelatorio);
  disp = null;
  clearTimeout(temporizador);
  temporizador = 0;
  estado(t("desconectado"));
}

function baixarCsv() {
  const url = URL.createObjectURL(new Blob([T.csv(linha.eventos)], { type: "text/csv" }));
  const a = novo("a", { href: url, download: `treino-${new Date().toISOString().slice(0, 19).replace(/:/g, "-")}.csv` });
  document.body.append(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

function trocarExercicio() {
  const ex = exercicio();
  $("reacao").hidden = ex.id !== "reacao";
  $("dica").textContent = ex.id === "reacao" ? t("dicaReacao")
    : ex.id === "plink" ? t("dicaPlink")
      : t("dicaMovimento", ex.padrao.replace("+P", t("umAtaque")), t(ex.padrao.includes("+P") ? "ateAtaque" : "ateDirecao"));
  contagemAnterior = resultados().length;
  $("ultimo").textContent = "";
  mostrarResultados();
}

// Idioma: textos fixos, link para o outro idioma e ?lang= nos links internos.
traduzirPagina(document, LANG, HTML_EN);
{
  const outro = EN ? "pt" : "en";
  const a = $("trocar-idioma");
  a.textContent = t("outroIdioma");
  a.href = `?lang=${outro}`;
  a.hreflang = outro;
  a.lang = outro === "pt" ? "pt-BR" : "en";
  if (EN) for (const l of document.querySelectorAll("a.com-idioma")) l.href = `${l.getAttribute("href")}?lang=en`;
}
$("exercicio").replaceChildren(...T.EXERCICIOS.map((e) => new Option(EN ? e.en : e.nome, e.id)));
trocarExercicio();
$("exercicio").addEventListener("change", trocarExercicio);
$("conectar").addEventListener("click", conectar);
$("reacao-iniciar").addEventListener("click", novaReacao);
$("limpar").addEventListener("click", () => {
  linha.eventos = [];
  linha.perdidas = 0;
  reacoes = [];
  contagemAnterior = 0;
  $("ultimo").textContent = "";
  mostrarResultados();
});
$("csv").addEventListener("click", baixarCsv);
if (!("hid" in navigator)) {
  $("sem-webhid").hidden = false;
  $("conectar").disabled = true;
} else {
  H.conectarAuto({ atual: () => disp, abrir, perdeu });
}
