// Configuração do controle por WebHID, protocolo 3. O formato dos relatórios
// está em protocolo.js (cópia gerada de firmware/web/protocolo.js, comum à
// página do modo Wi-Fi; especificação em firmware/lib/core/src/feature.h).
//
// Fluxo de gravação: SET dos perfis (3..6) e da info (2), cada um conferido
// lendo a situação no relatório 7; SET do comando 1 (aplicar e salvar) ou 2
// (salvar e reiniciar, quando o modo USB muda); espera a situação 8
// (executado); lê tudo de volta e compara byte a byte com o que foi mandado.

import * as P from "./protocolo.js";

const VID_ESPRESSIF = 0x303a;
const PAGINA_CONFIG = 0xff00;
const FILTRO = { vendorId: VID_ESPRESSIF, usagePage: PAGINA_CONFIG };
const INTERVALO_ESTAT_MS = 62; // ~16 por segundo
const PRAZO_CONFIRMAR_S = 10;

const NOMES = [
  "↑ Cima", "↓ Baixo", "← Esquerda", "→ Direita", "B1", "B2", "B3", "B4",
  "L1", "R1", "L2", "R2", "S1 (Select)", "S2 (Start)", "L3", "R3", "A1 (Home)",
];
const MODOS = ["HID", "XInput", "Switch", "Teclado"];
const TEXTO_AVISO = {
  DIRECAO_DUPLICADA: "duas entradas físicas mandam a mesma direção (proibido no 2XKO e no SNK)",
  ATAQUE_DUPLICADO: "dois botões físicos mandam o mesmo ataque (proibido no 2XKO e no SNK)",
  DIRECAO_E_ALAVANCA: "direção nos botões e na alavanca ao mesmo tempo",
};
const TEXTO_SITUACAO = {
  [P.SIT.travado]: "Recusado: a trava (modo torneio) está ligada. Ela só desliga no controle: segure S1 + S2 + A1 por 2 s.",
  [P.SIT.expirou]: "Ninguém segurou Start no controle a tempo: nada foi feito.",
  [P.SIT.desconhecido]: "O firmware não conhece este comando: atualize o firmware.",
  [P.SIT.magico]: "O controle fala outra versão do protocolo: recarregue a página ou atualize o firmware.",
  [P.SIT.invalido]: "O controle recusou os dados (valor fora da faixa).",
};
// Campos globais ligados direto a um <input>/<select> de mesmo id.
const NUMEROS = ["modo", "ativo", "orientacao", "debounce_us", "layout_hid", "xinput_subtipo", "oled_contraste",
  "oled_apagar_min", "oled_layout"];
const MARCAS = ["trava", "debounce_confirma"];

const $ = (id) => document.getElementById(id);
const espera = (ms) => new Promise((r) => setTimeout(r, ms));

let disp = null;
let cfg = null;    // em edição
let base = null;   // o que está no controle (última leitura)
let info = null;   // última info lida (versão, estado, avisos)
let ocupado = false;
let fila = Promise.resolve();

// Uma transação de cada vez com o controle (as estatísticas a 16 Hz não
// podem cair no meio de uma gravação).
function naFila(fn) {
  const p = fila.then(fn);
  fila = p.catch(() => {});
  return p;
}

function mensagem(texto, erro = false) {
  $("mensagem").textContent = texto;
  $("mensagem").classList.toggle("aviso", erro);
}

function alertas(lista) {
  $("alertas").replaceChildren(...lista.map((t) => Object.assign(document.createElement("li"), { textContent: t })));
}

// ---------------------------------------------------------- relatórios --

async function ler(id, tam) {
  return P.bytesDoRelatorio(await disp.receiveFeatureReport(id), id, tam);
}

async function situacao() {
  return P.decodificarResposta(await ler(P.ID.comando, P.TAM.comando));
}

// Manda um relatório de configuração e confere se o controle aceitou.
async function enviar(id, dados) {
  await disp.sendFeatureReport(id, dados);
  const s = await situacao();
  if (s !== P.SIT.aceito) throw new Error(TEXTO_SITUACAO[s] || `situação ${s}`);
}

async function lerTudo() {
  info = P.decodificarInfo(await ler(P.ID.info, P.TAM.info));
  const c = { ...P.configPadrao(), ...info.global, perfis: [] };
  for (let i = 0; i < P.N_PERFIS; i++) c.perfis.push(P.decodificarPerfil(await ler(P.ID.perfil + i, P.TAM.perfil)));
  return c;
}

// Espera o comando terminar. `aoEsperar(restante_s)` é chamado enquanto o
// controle pede a confirmação física.
async function esperarComando(prazoMs, aoEsperar) {
  const fim = Date.now() + prazoMs;
  let inicioConfirmacao = 0;
  for (;;) {
    let s;
    try {
      s = await situacao();
    } catch (e) {
      // O controle sumiu enquanto pedia confirmação: ela foi dada e ele reiniciou.
      if (inicioConfirmacao) return P.SIT.executado;
      throw e;
    }
    if (s === P.SIT.aguardando) {
      if (!inicioConfirmacao) inicioConfirmacao = Date.now();
      if (aoEsperar) aoEsperar(Math.max(0, PRAZO_CONFIRMAR_S - Math.floor((Date.now() - inicioConfirmacao) / 1000)));
    } else if (s !== P.SIT.aceito && s !== P.SIT.ocioso) {
      return s;
    }
    if (Date.now() > fim) throw new Error("o controle não respondeu a tempo");
    await espera(s === P.SIT.aguardando ? 200 : 50);
  }
}

async function comando(n, prazoMs = 3000, aoEsperar = null) {
  await disp.sendFeatureReport(P.ID.comando, P.codificarComando(n));
  return esperarComando(prazoMs, aoEsperar);
}

// ------------------------------------------------------------------ tela --

const hexDe = (c) => P.paraHex(P.codificarConfig(c));
const naoSalvo = () => cfg && base && hexDe(cfg) !== hexDe(base);

function marcarEstado() {
  const sujo = naoSalvo();
  $("nao-salvo").hidden = !sujo;
  $("descartar").disabled = !sujo;
  $("salvar").disabled = !disp || ocupado;
  const travado = Boolean(base && base.trava);
  $("nota-trava").hidden = !travado;
  $("modo").disabled = travado;
  $("trava").disabled = travado;
  $("gravador").disabled = travado || ocupado || !disp;
  $("fabrica").disabled = travado || ocupado || !disp;
  const m = cfg ? cfg.modo : 0;
  $("aviso-modo").hidden = m === 0;
  $("aviso-modo").textContent = m === 0 ? "" :
    `Depois de salvar, o controle reinicia no modo ${MODOS[m]} e esta página deixa de vê-lo (ela só funciona no modo HID). ` +
    "Para voltar: desconecte, segure B3 e conecte de novo (ou use o menu da tela, ou o modo Wi-Fi).";
  mostrarAvisos();
}

function mostrarAvisos() {
  if (!cfg) return;
  const itens = [];
  const linhasRuins = new Set();
  cfg.perfis.forEach((p, i) => {
    for (const nome of P.nomesAvisos(P.conformidade(p))) itens.push(`Perfil ${i + 1}: ${nome} — ${TEXTO_AVISO[nome]}`);
  });
  // Destaca, no perfil em edição, as linhas que mandam o mesmo alvo.
  const p = perfilEditado();
  const cont = new Map();
  p.remap.forEach((t) => cont.set(t, (cont.get(t) || 0) + 1));
  // direções e ataques (alvos 0..11)
  p.remap.forEach((t, i) => { if (t < 12 && cont.get(t) > 1) linhasRuins.add(i); });
  $("avisos").replaceChildren(...itens.map((t) => Object.assign(document.createElement("li"), { textContent: t })));
  for (const tr of $("remap").rows) tr.classList.toggle("ruim", linhasRuins.has(Number(tr.dataset.botao)));
}

function opcoesPerfis(select) {
  select.replaceChildren(...cfg.perfis.map((_, i) => new Option(`Perfil ${i + 1}`, String(i))));
}

function montarRemap() {
  const corpo = $("remap");
  NOMES.forEach((nome, i) => {
    const tr = document.createElement("tr");
    tr.dataset.botao = String(i);
    const th = document.createElement("th");
    th.textContent = nome;
    const td = document.createElement("td");
    const sel = document.createElement("select");
    sel.dataset.botao = String(i);
    sel.setAttribute("aria-label", `${nome} envia`);
    NOMES.forEach((n, j) => sel.add(new Option(n, String(j))));
    sel.add(new Option("Desligado", String(P.SEM_BOTAO)));
    sel.addEventListener("change", () => {
      perfilEditado().remap[i] = Number(sel.value);
      marcarEstado();
    });
    td.append(sel);
    tr.append(th, td);
    corpo.append(tr);
  });
}

function perfilEditado() {
  return cfg.perfis[Number($("editar").value) || 0];
}

function mostrarPerfil() {
  const p = perfilEditado();
  $("socd").value = String(p.socd);
  $("dpad").value = String(p.dpad);
  $("quatro_direcoes").checked = p.quatro_direcoes;
  for (const sel of $("remap").querySelectorAll("select")) sel.value = String(p.remap[Number(sel.dataset.botao)]);
  marcarEstado();
}

function mostrar() {
  for (const k of NUMEROS) $(k).value = String(cfg[k]);
  for (const k of MARCAS) $(k).checked = cfg[k];
  const editando = $("editar").value;
  opcoesPerfis($("ativo"));
  opcoesPerfis($("editar"));
  $("ativo").value = String(cfg.ativo);
  $("editar").value = editando || String(cfg.ativo);
  mostrarPerfil();
  $("config").hidden = false;
}

function mostrarInfo() {
  const lista = [];
  const e = info.estado;
  if (e & P.ESTADO.modoSeguro) lista.push("Modo seguro: o controle travou 3 vezes seguidas e subiu com a configuração padrão só na memória. O que salvar aqui vale até desligar. Para sair, desconecte e conecte o cabo.");
  if (e & P.ESTADO.somenteLeitura) lista.push("A configuração gravada é de um firmware mais novo: o controle não grava nada por cima. Atualize o firmware.");
  if (e & P.ESTADO.bypass) lista.push("SOCD Bypass ativo: direções opostas passam sem limpeza (proibido na EVO e na maioria dos torneios).");
  if (!(e & P.ESTADO.tela)) lista.push("Nenhuma tela detectada: as opções de tela ficam guardadas, mas não têm efeito.");
  alertas(lista);
  $("medir").checked = Boolean(e & P.ESTADO.medindo);
}

// ------------------------------------------------------------- conexão --

const ehConfigurador = (d) => d.vendorId === VID_ESPRESSIF &&
  d.collections.some((c) => c.usagePage === PAGINA_CONFIG);

async function abrir(d) {
  if (disp) return;
  disp = d;
  try {
    if (!disp.opened) await disp.open();
    const lido = await naFila(lerTudo);
    base = lido;
    // Reconectou com alterações não salvas (ex.: depois do padrão de fábrica
    // ou de trocar o cabo): mantém o que está sendo editado.
    if (!naoSalvo() || !cfg) cfg = P.copiarConfig(lido);
    $("estado").textContent = `Conectado: ${disp.productName} · firmware ${info.versao}`;
    $("esquecer").hidden = false;
    $("painel-estat").hidden = false;
    $("painel-manut").hidden = false;
    mostrarInfo();
    mostrar();
    if (naoSalvo()) mensagem("Controle reconectado. Suas alterações não salvas foram mantidas.");
  } catch (e) {
    disp = null;
    $("estado").textContent = `Não conectou: ${e.message}`;
    if (/Linux/.test(navigator.userAgent) && !/Android/.test(navigator.userAgent)) $("linux").open = true;
  }
  marcarEstado();
}

async function conectar() {
  try {
    const [d] = await navigator.hid.requestDevice({ filters: [FILTRO] });
    if (d) await abrir(d);
  } catch (e) {
    $("estado").textContent = `Não conectou: ${e.message}`;
  }
}

function perdeu(texto) {
  disp = null;
  $("estado").textContent = texto;
  $("esquecer").hidden = true;
  $("painel-estat").hidden = true;
  if (cfg) marcarEstado();
}

async function esquecer() {
  if (!disp) return;
  const d = disp;
  perdeu("Desconectado. Este controle foi esquecido: para usar de novo, clique em Conectar.");
  $("painel-manut").hidden = true;
  try {
    if ("forget" in d) await d.forget();
    else await d.close();
  } catch { /* já fechado */ }
}

// ---------------------------------------------------------------- ações --

async function salvar(ev) {
  ev.preventDefault();
  if (!disp || ocupado) return;
  if (!P.configValida(cfg)) {
    mensagem("Algum valor está fora da faixa: confira o debounce (0 a 10000) e o tempo da tela (0 a 120).", true);
    return;
  }
  const reiniciar = cfg.modo !== base.modo;
  const enviado = P.copiarConfig(cfg);
  ocupado = true;
  marcarEstado();
  mensagem("Salvando…");
  try {
    await naFila(async () => {
      for (let i = 0; i < P.N_PERFIS; i++) await enviar(P.ID.perfil + i, P.codificarPerfil(enviado.perfis[i]));
      await enviar(P.ID.info, P.codificarInfo(enviado));
      const s = await comando(reiniciar ? P.CMD.salvarReiniciar : P.CMD.aplicar);
      if (s !== P.SIT.executado) throw new Error(TEXTO_SITUACAO[s] || `situação ${s}`);
      if (reiniciar) return;
      // Leitura de volta, byte a byte.
      const lido = await lerTudo();
      const a = P.codificarConfig(enviado);
      const b = P.codificarConfig(lido);
      const dif = [];
      a.forEach((x, i) => { if (x !== b[i]) dif.push(i); });
      base = lido;
      if (dif.length) throw new Error(`o controle guardou algo diferente do enviado (bytes ${dif.join(", ")})`);
    });
    if (reiniciar) {
      base = enviado;
      mensagem(`Salvo. O controle está reiniciando no modo ${MODOS[enviado.modo]}; esta página perde a conexão.`);
    } else {
      mensagem("Salvo e conferido: o controle guardou exatamente o que foi enviado.");
      info = await naFila(async () => P.decodificarInfo(await ler(P.ID.info, P.TAM.info)));
      mostrarInfo();
    }
  } catch (e) {
    mensagem(`Não salvou: ${e.message}`, true);
  }
  ocupado = false;
  marcarEstado();
}

function descartar() {
  cfg = P.copiarConfig(base);
  mostrar();
  mensagem("Alterações descartadas.");
}

// Comandos com confirmação física (fábrica e gravador).
async function confirmarNoControle(n, pergunta, feito) {
  if (!disp || ocupado || !confirm(pergunta)) return;
  ocupado = true;
  marcarEstado();
  const caixa = $("confirmacao");
  caixa.hidden = false;
  caixa.textContent = "Enviando o pedido ao controle…";
  try {
    const s = await naFila(() => comando(n, (PRAZO_CONFIRMAR_S + 5) * 1000, (resta) => {
      caixa.textContent = `Segure Start (S2) por 2 s no controle. Prazo: ${resta} s.`;
    }));
    if (s !== P.SIT.executado) throw new Error(TEXTO_SITUACAO[s] || `situação ${s}`);
    caixa.replaceChildren(...feito());
  } catch (e) {
    caixa.textContent = `Nada feito: ${e.message}`;
  }
  ocupado = false;
  marcarEstado();
}

function gravador() {
  confirmarNoControle(P.CMD.gravador,
    "Pôr o controle no gravador USB para atualizar o firmware? Depois de clicar em OK, segure Start (S2) por 2 s no controle.",
    () => {
      const a = Object.assign(document.createElement("a"), { href: "../gravar/", textContent: "abra o gravador" });
      return [document.createTextNode("O controle está no gravador USB (a tela e o LED apagam). Agora "), a,
        document.createTextNode(" e escolha a porta que aparecer.")];
    });
}

function fabrica() {
  confirmarNoControle(P.CMD.fabrica,
    "Voltar tudo ao padrão de fábrica? Perfis, remapeamentos e a senha do Wi-Fi serão apagados. Depois de clicar em OK, segure Start (S2) por 2 s no controle.",
    () => {
      cfg = null; // a próxima leitura (na reconexão) manda
      return [document.createTextNode("Padrão de fábrica aplicado. O controle reinicia e esta página reconecta sozinha.")];
    });
}

function exportar() {
  const blob = new Blob([P.gerarBackup(cfg, info ? info.versao : "")], { type: "application/json" });
  const a = document.createElement("a");
  a.href = URL.createObjectURL(blob);
  a.download = "leverless-backup.json";
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
}

async function importar(ev) {
  const arq = ev.target.files[0];
  ev.target.value = "";
  if (!arq || !cfg) return;
  try {
    cfg = P.lerBackup(await arq.text());
    // Trava ligada: o controle recusa trocar o modo USB ou desligá-la (e a
    // tela não deixa mexer nesses campos): fica o que está no controle.
    if (base && base.trava) Object.assign(cfg, { trava: true, modo: base.modo });
    mostrar();
    mensagem("Backup carregado. Confira e clique em Salvar no controle.");
  } catch (e) {
    mensagem(`Erro ao importar: ${e.message}`, true);
  }
}

// --------------------------------------------------------- estatísticas --

const num = (v) => v.toLocaleString("pt-BR");

function tempo(s) {
  const h = Math.floor(s / 3600);
  const m = Math.floor((s % 3600) / 60);
  return h ? `${h} h ${m} min` : m ? `${m} min ${s % 60} s` : `${s} s`;
}

function linhaHist(id, h, valida = true) {
  const tds = $(id).cells;
  const v = valida && h.n > 0;
  [h.p50, h.p99, h.max].forEach((x, i) => { tds[i + 1].textContent = v ? num(x) : "–"; });
  tds[4].textContent = valida ? num(h.n) : "–";
}

function mostrarEstat(s) {
  linhaHist("e-laco", s.laco);
  const lat = Boolean(s.estado & P.ESTAT.latenciaValida);
  linhaHist("e-aperto", s.aperto, lat);
  linhaHist("e-soltura", s.soltura, lat);
  $("e-voltas").textContent = num(s.voltas_s);
  $("e-heap").textContent = `${num(s.heap_min)} B`;
  $("e-pilhas").textContent = s.pilha_min.map((x) => (x ? num(x) : "–")).join(" / ");
  $("e-rejeitados").textContent = num(s.rejeitados);
  $("e-ligado").textContent = tempo(s.ligado_s);
  if (document.activeElement !== $("medir")) $("medir").checked = Boolean(s.estado & P.ESTAT.medindo);
}

async function acompanhar() {
  if (disp && !ocupado && !document.hidden && !$("painel-estat").hidden) {
    try {
      mostrarEstat(await naFila(async () => P.decodificarEstatisticas(await ler(P.ID.estatisticas, P.TAM.estatisticas))));
    } catch { /* desconectou: o evento disconnect cuida */ }
  }
  setTimeout(acompanhar, INTERVALO_ESTAT_MS);
}

async function comandoSimples(n) {
  if (!disp) return;
  try {
    const s = await naFila(() => comando(n));
    if (s !== P.SIT.executado) throw new Error(TEXTO_SITUACAO[s] || `situação ${s}`);
  } catch (e) {
    mensagem(`Erro: ${e.message}`, true);
  }
}

// ---------------------------------------------------- teste (Gamepad API) --

function testar() {
  const pads = [...navigator.getGamepads()].filter(Boolean);
  const alvo = $("teste");
  if (pads.length === 0) {
    alvo.textContent = "Nenhum controle detectado.";
  } else {
    const p = pads[0];
    // No modo HID deste controle, o índice do botão diz qual botão físico foi.
    const nossoHid = /303a/i.test(p.id) && p.mapping !== "standard";
    const ordem = P.LAYOUT_HID[cfg ? cfg.layout_hid : 0];
    const partes = [document.createTextNode(`${p.id}: `)];
    p.buttons.forEach((b, i) => {
      if (!b.pressed) return;
      const s = document.createElement("span");
      s.className = "on";
      const k = ordem.indexOf(i);
      s.textContent = nossoHid && k >= 0 ? `botão ${i + 1} (${NOMES[k]})` : `botão ${i}`;
      partes.push(s, document.createTextNode(" "));
    });
    p.axes.forEach((v, i) => {
      if (Math.abs(v) > 0.5 && Math.abs(v) <= 1) partes.push(document.createTextNode(`eixo ${i}=${v.toFixed(1)} `));
    });
    alvo.replaceChildren(...partes);
  }
  requestAnimationFrame(testar);
}

// ---------------------------------------------------------------- início --

montarRemap();
if (!("hid" in navigator)) {
  $("sem-webhid").hidden = false;
  $("conectar").disabled = true;
} else {
  navigator.hid.addEventListener("disconnect", (e) => {
    if (e.device === disp) perdeu("Desconectado. Ao conectar de novo (no modo HID), esta página reabre sozinha.");
  });
  // Reabre sozinha depois do padrão de fábrica, de reiniciar ou de trocar o cabo.
  navigator.hid.addEventListener("connect", (e) => {
    if (!disp && ehConfigurador(e.device)) abrir(e.device);
  });
  navigator.hid.getDevices().then((lista) => {
    const d = lista.find(ehConfigurador);
    if (d) abrir(d);
  });
}

window.addEventListener("beforeunload", (e) => {
  if (naoSalvo()) {
    e.preventDefault();
    e.returnValue = "";
  }
});

$("conectar").addEventListener("click", conectar);
$("esquecer").addEventListener("click", esquecer);
$("config").addEventListener("submit", salvar);
$("descartar").addEventListener("click", descartar);
$("fabrica").addEventListener("click", fabrica);
$("gravador").addEventListener("click", gravador);
$("exportar").addEventListener("click", exportar);
$("importar").addEventListener("change", importar);
$("editar").addEventListener("change", mostrarPerfil);
for (const k of NUMEROS) {
  $(k).addEventListener("input", () => {
    const v = $(k).value === "" ? -1 : Number($(k).value);
    cfg[k] = Number.isInteger(v) ? v : -1; // fora da faixa: o salvar recusa
    marcarEstado();
  });
}
for (const k of MARCAS) $(k).addEventListener("change", () => { cfg[k] = $(k).checked; marcarEstado(); });
$("socd").addEventListener("change", () => { perfilEditado().socd = Number($("socd").value); marcarEstado(); });
$("dpad").addEventListener("change", () => { perfilEditado().dpad = Number($("dpad").value); marcarEstado(); });
$("quatro_direcoes").addEventListener("change", () => { perfilEditado().quatro_direcoes = $("quatro_direcoes").checked; marcarEstado(); });
$("identidade").addEventListener("click", () => {
  perfilEditado().remap = P.perfilPadrao().remap;
  mostrarPerfil();
});
$("medir").addEventListener("change", () => comandoSimples($("medir").checked ? P.CMD.medirLiga : P.CMD.medirDesliga));
$("zerar").addEventListener("click", () => comandoSimples(P.CMD.zerar));
requestAnimationFrame(testar);
acompanhar();
