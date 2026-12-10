// Treino de execução com os tempos do firmware (R2-P2.48).
//
// Lê o relatório 9 (histórico com dt em µs, protocolo 4) a ~16 Hz pelo
// WebHID e mede movimentos (236, 214, 623, 41236 + ataque), dash e backdash,
// plink e reação. Só leitura: a página nunca manda relatório de saída nem
// comando ao controle. Lógica pura em treino.js; protocolo em
// ../configurar/protocolo.js.
//
// Sem innerHTML (CSP com Trusted Types): tudo é montado com nós do DOM.

import * as P from "../configurar/protocolo.js";
import * as T from "./treino.js";
import { Historico } from "../overlay/overlay.js";

const VIDS = [0x303a, 0x1209];
const PAGINA_CONFIG = 0xff00;
const FILTROS = VIDS.map((vendorId) => ({ vendorId, usagePage: PAGINA_CONFIG }));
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
let reacaoEspera = 0;    // temporizador até o sinal
let mascaraHid = 0;
let contagemAnterior = 0;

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
  const linhas = lista.slice(-MAX_LINHAS).map((r, i, arr) => {
    const tr = novo("tr");
    const n = lista.length - arr.length + i + 1;
    const total = (r.aproximado ? "≈ " : "") + T.textoTempo(r.total);
    const etapas = r.passos.map((us) => (us / 1000).toLocaleString("pt-BR", { maximumFractionDigits: 1 })).join(" · ");
    tr.append(novo("td", { textContent: String(n) }), novo("td", { textContent: total }),
      novo("td", { textContent: etapas ? `${etapas} ms` : "–" }), novo("td", { textContent: T.nomes(r.botoes).join("+") || "–" }));
    return tr;
  }).reverse();
  corpo.replaceChildren(...linhas);
  const s = T.resumo(lista.map((r) => r.total));
  const itens = s.n ? [["Tentativas", String(s.n)], ["Média", T.textoTempo(s.media)], ["Desvio-padrão", T.textoTempo(s.desvio)],
    ["Melhor", T.textoTempo(s.min)], ["Pior", T.textoTempo(s.max)]] : [["Tentativas", "0"]];
  $("resumo").replaceChildren(...itens.map(([k, v]) => {
    const d = novo("div");
    d.append(novo("dt", { textContent: k }), novo("dd", { textContent: v }));
    return d;
  }));
  if (lista.length > contagemAnterior) {
    const r = lista[lista.length - 1];
    $("ultimo").textContent = `${exercicio().id === "reacao" ? "Reação" : "Última"}: ${r.aproximado ? "≈ " : ""}${T.textoTempo(r.total)}`;
  }
  contagemAnterior = lista.length;
  $("perdas").textContent = linha.perdidas ? `${linha.perdidas} entradas perdidas entre leituras (apertos rápidos demais para 16 leituras/s); os tempos logo depois de uma perda ficam de fora.` : "";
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
      // Reação sem relatório de entrada (fora do modo HID): pela leitura, ≈ 60 ms de resolução.
      if (reacaoT0 && !temRelatorioDeEntrada && novos.some((e) => !e.perda && e.mascara & T.ATAQUES)) {
        registrarReacao(chegada, true);
      }
      mostrarResultados();
    }
  } catch (e) {
    estado(`Erro ao ler o histórico: ${e.message}`);
  }
  temporizador = setTimeout(acompanhar, INTERVALO_MS);
}

// ------------------------------------------------------------- reação --

let temRelatorioDeEntrada = false;

function registrarReacao(quando, aproximado) {
  if (!reacaoT0) return;
  reacoes.push({ total: Math.max(0, (quando - reacaoT0) * 1000), aproximado });
  reacaoT0 = 0;
  $("sinal").textContent = "Pronto. Nova tentativa?";
  $("sinal").classList.remove("ja");
  mostrarResultados();
}

function novaReacao() {
  clearTimeout(reacaoEspera);
  reacaoT0 = 0;
  $("sinal").classList.remove("ja");
  $("sinal").textContent = "Espere…";
  reacaoEspera = setTimeout(() => {
    reacaoT0 = performance.now();
    $("sinal").textContent = "JÁ!";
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
    else if (reacaoEspera) {
      clearTimeout(reacaoEspera);
      reacaoEspera = 0;
      $("sinal").textContent = "Cedo demais! Nova tentativa?";
    }
  } catch { /* relatório de outro tamanho */ }
}

// ------------------------------------------------------------- conexão --

async function abrir(d) {
  if (disp) return;
  try {
    if (!d.opened) await d.open();
    disp = d;
    const info = P.decodificarInfo(await ler(P.ID.info, P.TAM.info));
    const perfil = P.decodificarPerfil(await ler(P.ID.perfil + info.global.ativo, P.TAM.perfil), info.global.ativo);
    hid = { layout: info.global.layout_hid, dpad: perfil.dpad };
    disp.addEventListener("inputreport", aoRelatorio);
    estado(`Conectado a ${d.productName} (firmware ${info.versao}). Faça o exercício no controle.`);
    acompanhar();
  } catch (e) {
    disp = null;
    estado(`Não conectou: ${e.message}`);
  }
}

async function conectar() {
  try {
    const [d] = await navigator.hid.requestDevice({ filters: FILTROS });
    if (d) await abrir(d);
  } catch (e) {
    estado(`Não conectou: ${e.message}`);
  }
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
  $("dica").textContent = ex.id === "reacao"
    ? "Clique em Nova tentativa e aperte um ataque assim que a caixa ficar verde. No modo HID o tempo vem do relatório de entrada (≈ 1 ms); nos outros, da leitura do histórico (≈ 60 ms, marcado com ≈). Inclui o atraso da tela e do navegador."
    : ex.id === "plink"
      ? "Aperte dois ataques diferentes em seguida (ex.: B1 e B2). O tempo é o intervalo entre os dois apertos; 1 quadro = 16,67 ms."
      : `Faça ${ex.padrao.replace("+P", " + um ataque")} (notação numérica, lado P1: 6 = frente). O total vai da primeira direção ${ex.padrao.includes("+P") ? "até o aperto do ataque" : "até a última direção"}; as etapas são os tempos entre uma direção e a seguinte.`;
  contagemAnterior = resultados().length;
  $("ultimo").textContent = "";
  mostrarResultados();
}

$("exercicio").replaceChildren(...T.EXERCICIOS.map((e) => new Option(e.nome, e.id)));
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
  navigator.hid.addEventListener("disconnect", (e) => {
    if (e.device !== disp) return;
    disp.removeEventListener("inputreport", aoRelatorio);
    disp = null;
    clearTimeout(temporizador);
    estado("Controle desconectado; ele volta sozinho ao ser ligado.");
  });
  navigator.hid.addEventListener("connect", (e) => {
    if (!disp && VIDS.includes(e.device.vendorId)) abrir(e.device);
  });
  navigator.hid.getDevices().then((l) => {
    const d = l.find((x) => VIDS.includes(x.vendorId));
    if (d) abrir(d);
  });
}
