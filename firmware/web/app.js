// Página do modo configuração por Wi-Fi, servida pelo próprio controle
// (firmware/src/web_mode.cpp). API na mesma origem:
//   GET  /api/info, /api/estado (JSON), /api/config (binário, formato 3),
//        /api/backup.json (anexo)
//   POST /api/config, /api/senha, /api/zerar, /api/sair, /api/fabrica
// Os POST levam o cabeçalho X-Leverless: 1 (o firmware recusa sem ele).
// Com a senha padrão da rede, /api/config e o backup respondem 403 e todo
// POST menos /api/senha também: a página pede a troca da senha primeiro.
// Formato da configuração: protocolo.js (comum ao configurador WebHID).
// Idioma: pt-BR ou inglês, pelo navigator.language; t() traduz.

import * as P from "/protocolo.js";

const INTERVALO_MS = 60; // telemetria ~16 vezes por segundo
const EN = !/^pt/i.test(navigator.language || "pt");

// Textos do JS (pt, en) e, só em inglês, os do HTML (data-t).
const TX = {
  conectado: ["Conectado.", "Connected."],
  semResposta: ["Sem resposta do controle. Ele ainda está ligado e você está na rede dele?",
    "No answer from the controller. Is it still on, and are you on its network?"],
  naoFalou: ["Não consegui falar com o controle: ", "Could not reach the controller: "],
  perfil: ["Perfil ", "Profile "],
  desligado: ["Desligado", "Off"],
  envia: [" envia", " sends"],
  salvo: ["Salvo e conferido. Modo USB novo vale ao sair deste modo.", "Saved and verified. A new USB mode applies when you leave this mode."],
  diferente: ["O controle guardou algo diferente do enviado.", "The controller stored something different from what was sent."],
  naoSalvou: ["Não salvou: ", "Not saved: "],
  travado: ["recusado: a trava (modo torneio) está ligada. Ela só desliga no controle: segure S1 + S2 + A1 por 2 s.",
    "refused: the lock (tournament mode) is on. It only turns off on the controller: hold S1 + S2 + A1 for 2 s."],
  senhaPrimeiro: ["troque a senha padrão da rede primeiro (acima).", "change the default network password first (above)."],
  foraFaixa: ["Algum valor está fora da faixa (debounce 0 a 10000, tela 0 a 120).", "A value is out of range (debounce 0 to 10000, screen 0 to 120)."],
  senhaRuim: ["Use de 8 a 63 caracteres, sem acento.", "Use 8 to 63 characters, no accents."],
  senhaOk: ["Senha trocada. Vale da próxima vez que entrar neste modo.", "Password changed. It applies the next time you enter this mode."],
  erro: ["Erro: ", "Error: "],
  saindo: ["O controle está reiniciando no modo normal. Pode fechar esta página.", "The controller is restarting in normal mode. You can close this page."],
  fabricaPergunta: ["Voltar tudo ao padrão de fábrica? Perfis, remapeamentos e a senha da rede serão apagados.",
    "Reset everything to factory defaults? Profiles, remaps and the network password will be erased."],
  fabricaSegure: ["Agora segure Start (S2) por 2 s no controle, em até 10 s. Sem isso nada acontece.",
    "Now hold Start (S2) on the controller for 2 s, within 10 s. Otherwise nothing happens."],
  copiado: ["Backup copiado.", "Backup copied."],
  copieVoce: ["Backup no campo abaixo, já selecionado: copie com o menu do celular.", "Backup is in the box below, selected: copy it with your phone's menu."],
  carregado: ["Backup carregado. Confira e clique em Salvar no controle.", "Backup loaded. Check it and click Save to controller."],
  backupRuim: ["Backup inválido: ", "Invalid backup: "],
  descartado: ["Alterações descartadas.", "Changes discarded."],
  seguro: ["Modo seguro: o controle travou 3 vezes seguidas.", "Safe mode: the controller crashed 3 times in a row."],
  somenteLeitura: ["A configuração gravada é de um firmware mais novo: nada é gravado por cima.", "The stored settings come from a newer firmware: nothing is written over them."],
  bypass: ["SOCD Bypass ativo: direções opostas passam sem limpeza (proibido na EVO).", "SOCD Bypass on: opposite directions pass uncleaned (banned at EVO)."],
  DIRECAO_DUPLICADA: ["duas entradas mandam a mesma direção (proibido no 2XKO e no SNK)", "two inputs send the same direction (banned at 2XKO and SNK)"],
  ATAQUE_DUPLICADO: ["dois botões mandam o mesmo ataque (proibido no 2XKO e no SNK)", "two buttons send the same attack (banned at 2XKO and SNK)"],
  DIRECAO_E_ALAVANCA: ["direção nos botões e na alavanca", "direction on both buttons and lever"],
  perfilAtivo: ["perfil ativo", "active profile"],
};
const HTML_EN = {
  portal: "This network login window can't download or open files. For backups, open <strong>http://192.168.4.1</strong> in the browser (Chrome, Safari…).",
  rede: "Network", conectando: "Connecting…", senhaT: "Network password",
  senhaPadrao: "The network still uses the default password <code>leverless</code>. Change it to unlock the settings.",
  senhaNota: "8 to 63 characters, no accents. It applies the next time you enter this mode. A factory reset erases it.",
  trocarSenha: "Change password", vivo: "Live buttons", apertado: "pressed",
  saida: "what goes to the game (after remap, lock and SOCD)",
  vivoNota: "Nothing reaches the game in this mode. This page only configures: firmware updates go over USB.",
  tele: "Telemetry", ligado: "Up for", temp: "Chip temperature", voltas: "Reads per second",
  laco: "Loop interval p50 / p99 / max (µs)", heap: "Lowest free heap", pilhas: "Lowest free stack (loop / screen / Wi-Fi)",
  rejeitados: "Short pulses rejected", reset: "Last restart",
  teleNota: "Latency to USB is only measured in USB HID mode, with the desktop configurator.",
  contadores: "Presses and bounces per button", repiqueNota: "Many bounces on one button mean a worn microswitch or a loose terminal.",
  botao: "Button", apertos: "Presses", repiques: "Bounces", zerar: "Reset counters", config: "Settings", naoSalvo: "not saved",
  modo: "USB mode", teclado: "Keyboard", ativo: "Active profile", orientacao: "Direction orientation",
  o0: "Normal", o1: "Rotate 90° (clockwise)", o2: "Rotate 180°", o3: "Rotate 270°", o4: "Mirror ← →",
  o5: "Mirror ← → and rotate 90°", o6: "Mirror ← → and rotate 180°", o7: "Mirror ← → and rotate 270°",
  trava: "Lock (tournament mode)",
  notaTrava: "Lock on: USB mode can't change and the lock can't be turned off here. On the controller: hold S1 + S2 + A1 for 2 s.",
  avancado: "Debounce, buttons and screen", debounce: "Debounce (µs, 0 to 10000)", confirma: "Confirm on a 2nd read (cuts noise)",
  layoutHid: "HID button order", subtipo: "XInput type", contraste: "Screen contrast", apagar: "Screen off after (min, 0 = never)",
  layoutTela: "Game screen", historico: "Input history", debounceNota: "Debounce 0 only for Hall or optical buttons.",
  perfil: "Profile", s1: "Neutral (default; see docs/torneio.md)", s0: "Up priority (required at Tekken EWC)",
  s2: "Last wins (banned at 2XKO and SNK)", s3: "First wins (banned at 2XKO and SNK)", s4: "Bypass, no cleaning (banned at EVO)",
  dpad: "Directions act as", d1: "Left stick", d2: "Right stick", quatro: "4-way (no diagonals)",
  torneio: "Modes per event: docs/torneio.md in the repository. The organizer has the final word.",
  remapT: "Button remap", fisico: "Physical button", envia: "Sends", identidade: "Back to the original mapping",
  salvar: "Save to controller", descartar: "Discard changes", backup: "Backup", baixar: "Download backup",
  copiar: "Copy backup", colar: "Paste backup", carregar: "Load the pasted backup", sairT: "Exit",
  sairNota: "The controller goes back to normal on restart, when unplugged, or after 10 minutes without this page open.",
  sair: "Exit and be a controller again", fabrica: "Factory reset",
};
const t = (k) => TX[k][EN ? 1 : 0];

const NOMES = ["↑", "↓", "←", "→", "B1", "B2", "B3", "B4", "L1", "R1", "L2", "R2", "S1 (Select)", "S2 (Start)", "L3", "R3", "A1 (Home)"];
// Layout padrão do case (case/gerar_case.py, mm, y para cima): [x, y, diâmetro].
const LAYOUT = [
  [73, -64.5, 30], [29, 0, 24], [0, 0, 24], [55.5, -11.5, 24],
  [85, -31, 24], [111.5, -19.5, 24], [90.5, 0, 24], [117, 11.5, 24],
  [175, 11.5, 24], [146, 11.5, 24], [169.5, -19.5, 24], [140.5, -19.5, 24],
  [40, 48, 24], [72, 48, 24], [136, 48, 24], [168, 48, 24], [104, 48, 24],
];
const NUMEROS = ["modo", "ativo", "orientacao", "debounce_us", "layout_hid", "xinput_subtipo", "oled_contraste",
  "oled_apagar_min", "oled_layout"];
const MARCAS = ["trava", "debounce_confirma"];

const $ = (id) => document.getElementById(id);
const fmt = (v) => v.toLocaleString(EN ? "en" : "pt-BR");
let cfg = null;  // em edição
let base = null; // o que está no controle
let falhas = 0;
let circulos = [];
let linhas = [];

function mensagem(id, texto, erro = false) {
  $(id).textContent = texto;
  $(id).classList.toggle("aviso", erro);
}

function lista(id, itens) {
  $(id).replaceChildren(...itens.map((x) => Object.assign(document.createElement("li"), { textContent: x })));
}

async function post(caminho, corpo, tipo = "application/octet-stream") {
  const r = await fetch(caminho, { method: "POST", headers: { "X-Leverless": "1", "Content-Type": tipo }, body: corpo });
  if (!r.ok) throw new Error(explicar(r.status, await r.text()));
  return r;
}

// Mensagens do firmware (sempre em pt, sem acento) viram texto claro.
function explicar(status, texto) {
  if (/travado/.test(texto)) return t("travado");
  if (/senha padrao/.test(texto)) return t("senhaPrimeiro");
  return texto.trim() || `HTTP ${status}`;
}

async function lerConfig() {
  const r = await fetch("/api/config", { cache: "no-store" });
  if (r.status === 403) {
    const texto = await r.text();
    if (/senha padrao/.test(texto)) return null;
    throw new Error(texto);
  }
  if (!r.ok) throw new Error(`HTTP ${r.status}`);
  return P.decodificarConfig(await r.arrayBuffer());
}

// ---------------------------------------------------------- desenho SVG --

function montarControle() {
  const svg = $("controle");
  const ns = "http://www.w3.org/2000/svg";
  circulos = LAYOUT.map(([x, y, d], i) => {
    const g = document.createElementNS(ns, "g");
    const c = document.createElementNS(ns, "circle");
    c.setAttribute("cx", x);
    c.setAttribute("cy", -y);
    c.setAttribute("r", d / 2 - 0.8);
    const tx = document.createElementNS(ns, "text");
    tx.setAttribute("x", x);
    tx.setAttribute("y", -y);
    tx.textContent = NOMES[i].split(" ")[0];
    g.append(c, tx);
    svg.append(g);
    return c;
  });
}

function montarContadores(gpio) {
  linhas = NOMES.map((nome, i) => {
    const tr = document.createElement("tr");
    tr.append(...[nome, gpio[i] >= 0 ? `IO${gpio[i]}` : "–", "0", "0"].map((v) =>
      Object.assign(document.createElement("td"), { textContent: v })));
    $("contadores").append(tr);
    return tr;
  });
}

function tempo(s) {
  const h = Math.floor(s / 3600);
  const m = Math.floor((s % 3600) / 60);
  return h ? `${h} h ${m} min` : m ? `${m} min ${s % 60} s` : `${s} s`;
}

function mostrarEstado(e) {
  circulos.forEach((c, i) => {
    c.classList.toggle("on", Boolean(e.fisico & (1 << i)));
    c.classList.toggle("saida", Boolean(e.saida & (1 << i)));
  });
  $("ligado").textContent = tempo(e.ligado_s);
  $("temp").textContent = e.temp_c === null ? "–" : `${e.temp_c.toFixed(1)} °C`;
  $("voltas").textContent = e.voltas_s ? fmt(e.voltas_s) : "–";
  const l = e.laco_us;
  $("laco").textContent = l && l.n ? `${fmt(l.p50)} / ${fmt(l.p99)} / ${fmt(l.max)}` : "–";
  $("heap").textContent = e.heap_min ? `${fmt(e.heap_min)} B` : "–";
  $("pilhas").textContent = e.pilha_min ? [0, 2, 3].map((i) => (e.pilha_min[i] ? fmt(e.pilha_min[i]) : "–")).join(" / ") : "–";
  $("rejeitados").textContent = fmt(e.rejeitados || 0);
  $("reset").textContent = e.motivo_reset || "–";
  linhas.forEach((tr, i) => {
    const ap = e.apertos[i];
    const rp = e.repiques[i];
    tr.cells[2].textContent = fmt(ap);
    tr.cells[3].textContent = fmt(rp);
    tr.classList.toggle("ruim", rp >= 5 && rp > ap * 0.2); // mais de 1 repique a cada 5 apertos
  });
  const al = [];
  if (e.modo_seguro) al.push(t("seguro"));
  if (e.somente_leitura) al.push(t("somenteLeitura"));
  if (e.bypass) al.push(t("bypass"));
  for (const a of e.avisos || []) al.push(`${t("perfilAtivo")}: ${a}${TX[a] ? " — " + t(a) : ""}`);
  const chave = al.join("|");
  if ($("alertas").dataset.k !== chave) {
    $("alertas").dataset.k = chave;
    lista("alertas", al);
  }
}

async function acompanhar() {
  try {
    const r = await fetch("/api/estado", { cache: "no-store" });
    if (!r.ok) throw new Error(`HTTP ${r.status}`);
    mostrarEstado(await r.json());
    if (falhas) mensagem("conexao", t("conectado"));
    falhas = 0;
  } catch {
    falhas++;
    if (falhas === 3) mensagem("conexao", t("semResposta"), true);
  }
  setTimeout(acompanhar, falhas ? 1000 : INTERVALO_MS);
}

// ------------------------------------------------------- configuração --

const hexDe = (c) => P.paraHex(P.codificarConfig(c));
const naoSalvo = () => cfg && base && hexDe(cfg) !== hexDe(base);

function perfilEditado() {
  return cfg.perfis[Number($("editar").value) || 0];
}

function marcarEstado() {
  $("nao-salvo").hidden = !naoSalvo();
  $("descartar").disabled = !naoSalvo();
  const travado = Boolean(base && base.trava);
  $("nota-trava").hidden = !travado;
  $("modo").disabled = travado;
  $("trava").disabled = travado;
  const itens = [];
  cfg.perfis.forEach((p, i) => {
    for (const a of P.nomesAvisos(P.conformidade(p))) itens.push(`${t("perfil")}${i + 1}: ${a} — ${t(a)}`);
  });
  lista("avisos", itens);
  const p = perfilEditado();
  const cont = {};
  p.remap.forEach((x) => { cont[x] = (cont[x] || 0) + 1; });
  for (const tr of $("remap").rows) {
    const alvo = p.remap[tr.rowIndex - 1];
    tr.classList.toggle("ruim", alvo < 12 && cont[alvo] > 1);
  }
}

function montarRemap() {
  NOMES.forEach((nome, i) => {
    const tr = document.createElement("tr");
    const th = Object.assign(document.createElement("th"), { textContent: nome });
    const td = document.createElement("td");
    const sel = document.createElement("select");
    sel.dataset.botao = String(i);
    sel.setAttribute("aria-label", nome + t("envia"));
    NOMES.forEach((n, j) => sel.add(new Option(n, String(j))));
    sel.add(new Option(t("desligado"), String(P.SEM_BOTAO)));
    sel.addEventListener("change", () => {
      perfilEditado().remap[i] = Number(sel.value);
      marcarEstado();
    });
    td.append(sel);
    tr.append(th, td);
    $("remap").append(tr);
  });
}

function mostrarPerfil() {
  const p = perfilEditado();
  $("socd").value = String(p.socd);
  $("dpad").value = String(p.dpad);
  $("quatro_direcoes").checked = p.quatro_direcoes;
  for (const sel of $("remap").querySelectorAll("select")) sel.value = String(p.remap[Number(sel.dataset.botao)]);
  marcarEstado();
}

function mostrarConfig() {
  for (const k of NUMEROS) $(k).value = String(cfg[k]);
  for (const k of MARCAS) $(k).checked = cfg[k];
  const nomes = (s) => s.replaceChildren(...cfg.perfis.map((_, i) => new Option(t("perfil") + (i + 1), String(i))));
  const editando = $("editar").value;
  nomes($("ativo"));
  nomes($("editar"));
  $("ativo").value = String(cfg.ativo);
  $("editar").value = editando || String(cfg.ativo);
  mostrarPerfil();
  $("config").hidden = false;
}

async function carregar() {
  const c = await lerConfig();
  $("senha-padrao").hidden = c !== null;
  if (c === null) {
    $("config").hidden = true;
    $("senha").focus();
    return;
  }
  base = c;
  cfg = P.copiarConfig(c);
  mostrarConfig();
}

async function salvar(ev) {
  ev.preventDefault();
  if (!P.configValida(cfg)) {
    mensagem("msg-config", t("foraFaixa"), true);
    return;
  }
  const enviado = P.codificarConfig(cfg);
  try {
    await post("/api/config", enviado);
    // Leitura de volta, byte a byte.
    const lido = await lerConfig();
    if (!lido || hexDe(lido) !== P.paraHex(enviado)) throw new Error(t("diferente"));
    base = lido;
    mensagem("msg-config", t("salvo"));
  } catch (e) {
    mensagem("msg-config", t("naoSalvou") + e.message, true);
  }
  marcarEstado();
}

// --------------------------------------------------------------- backup --

async function copiar() {
  try {
    const r = await fetch("/api/backup.json", { cache: "no-store" });
    if (!r.ok) throw new Error(explicar(r.status, await r.text()));
    const texto = await r.text();
    const caixa = $("colado");
    caixa.value = texto;
    caixa.select();
    // Sem HTTPS não há navigator.clipboard; execCommand ainda funciona na
    // maioria dos navegadores. Se falhar, o texto fica selecionado.
    let ok = false;
    try {
      ok = document.execCommand("copy");
    } catch { /* sem suporte */ }
    mensagem("msg-backup", t(ok ? "copiado" : "copieVoce"));
  } catch (e) {
    mensagem("msg-backup", t("erro") + e.message, true);
  }
}

function carregarColado() {
  try {
    cfg = P.lerBackup($("colado").value.trim());
    if (base.trava) Object.assign(cfg, { trava: true, modo: base.modo }); // a trava não deixa trocar
    mostrarConfig();
    mensagem("msg-backup", t("carregado"));
  } catch (e) {
    mensagem("msg-backup", t("backupRuim") + e.message, true);
  }
}

// ------------------------------------------------------- senha e saída --

async function trocarSenha(ev) {
  ev.preventDefault();
  const s = $("senha").value;
  if (!/^[\x20-\x7e]{8,63}$/.test(s)) {
    mensagem("msg-senha", t("senhaRuim"), true);
    return;
  }
  try {
    await post("/api/senha", s, "text/plain");
    $("senha").value = "";
    mensagem("msg-senha", t("senhaOk"));
    if (!cfg) await carregar();
  } catch (e) {
    mensagem("msg-senha", t("erro") + e.message, true);
  }
}

async function comando(caminho, msg, aviso) {
  try {
    await post(caminho, "");
    if (aviso) mensagem(msg, aviso);
  } catch (e) {
    mensagem(msg, t("erro") + e.message, true);
  }
}

// --------------------------------------------------------------- início --

function traduzir() {
  document.documentElement.lang = "en";
  for (const el of document.querySelectorAll("[data-t]")) {
    const en = HTML_EN[el.dataset.t];
    if (en) el.innerHTML = en; // textos fixos desta página
  }
}

// Navegador do portal cativo (Android: WebView "wv"; iPhone: sem "Safari/").
function noPortal() {
  const ua = navigator.userAgent;
  return /; wv\)/.test(ua) || (/iPhone|iPad/.test(ua) && !/Safari\//.test(ua));
}

async function iniciar() {
  if (EN) traduzir();
  $("portal").hidden = !noPortal();
  montarControle();
  montarRemap();
  try {
    const info = await (await fetch("/api/info", { cache: "no-store" })).json();
    $("rede").textContent = info.rede;
    $("versao").textContent = info.versao;
    montarContadores(info.gpio);
    await carregar();
    mensagem("conexao", t("conectado"));
  } catch (e) {
    mensagem("conexao", t("naoFalou") + e.message, true);
  }
  acompanhar();
}

window.addEventListener("beforeunload", (e) => {
  if (naoSalvo()) {
    e.preventDefault();
    e.returnValue = "";
  }
});
$("config").addEventListener("submit", salvar);
$("descartar").addEventListener("click", () => {
  cfg = P.copiarConfig(base);
  mostrarConfig();
  mensagem("msg-config", t("descartado"));
});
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
$("copiar").addEventListener("click", copiar);
$("carregar").addEventListener("click", carregarColado);
$("form-senha").addEventListener("submit", trocarSenha);
$("zerar").addEventListener("click", () => comando("/api/zerar", "conexao"));
$("sair").addEventListener("click", () => comando("/api/sair", "msg-sair", t("saindo")));
$("fabrica").addEventListener("click", () => {
  if (confirm(t("fabricaPergunta"))) comando("/api/fabrica", "msg-sair", t("fabricaSegure"));
});
iniciar();
