// Página do modo configuração por Wi-Fi, servida pelo próprio controle
// (firmware/src/web_mode.cpp). API na mesma origem:
//   GET  /api/info, /api/estado (JSON), /api/config (binário, formato 4),
//        /api/backup.json (anexo)
//   POST /api/config, /api/senha, /api/zerar, /api/sair, /api/fabrica,
//        /api/autoteste (202; 403 com a trava), /api/travamento/apagar (202; 403 com a trava)
// Os POST levam o cabeçalho X-Leverless: 1 (o firmware recusa sem ele).
// Com a senha padrão da rede, /api/config e o backup respondem 403 e todo
// POST menos /api/senha também: a página pede a troca da senha primeiro.
// Formato da configuração: protocolo.js; textos comuns: textos.js; desenho
// do controle: controle.js (os três comuns ao configurador WebHID).
// Idioma: pt-BR ou inglês (?lang= ou o do navegador). Sem innerHTML.

import * as P from "/protocolo.js";
import { COMUNS, escolherIdioma, criarT, traduzirPagina } from "/textos.js";
import { montarControle } from "/controle.js";

const INTERVALO_MS = 60; // telemetria ~16 vezes por segundo
const LANG = escolherIdioma();
const EN = LANG === "en";

// Textos do JS (pt, en).
const TX = {
  conectado: ["Conectado.", "Connected."],
  semResposta: ["Sem resposta do controle. Ele ainda está ligado e você está na rede dele?",
    "No answer from the controller. Is it still on, and are you on its network?"],
  naoFalou: ["Não consegui falar com o controle: {0}", "Could not reach the controller: {0}"],
  envia: ["{0} envia", "{0} sends"],
  alterna: ["{0} alterna", "{0} toggles"],
  salvo: ["Salvo e conferido. Modo USB novo vale ao sair deste modo.", "Saved and verified. A new USB mode applies when you leave this mode."],
  diferente: ["O controle guardou algo diferente do enviado.", "The controller stored something different from what was sent."],
  naoSalvou: ["Não salvou: {0}", "Not saved: {0}"],
  travado: ["recusado: a trava (modo torneio) está ligada. Ela só desliga no controle: segure S1 + S2 + A1 por 2 s.",
    "refused: the lock (tournament mode) is on. It only turns off on the controller: hold S1 + S2 + A1 for 2 s."],
  senhaPrimeiro: ["troque a senha padrão da rede primeiro (acima).", "change the default network password first (above)."],
  foraFaixa: ["Corrija os campos marcados (debounce 0 a 10000, tela 0 a 120, nomes sem acento: perfil 1 a 11 letras, USB até 19).",
    "Fix the marked fields (debounce 0 to 10000, screen 0 to 120, names without accents: profile 1 to 11 letters, USB up to 19)."],
  senhaRuim: ["Use de 8 a 63 caracteres, sem acento.", "Use 8 to 63 characters, no accents."],
  senhaOk: ["Senha trocada. Vale da próxima vez que entrar neste modo.", "Password changed. It applies the next time you enter this mode."],
  erro: ["Erro: {0}", "Error: {0}"],
  saindo: ["O controle está reiniciando no modo normal. Pode fechar esta página.", "The controller is restarting in normal mode. You can close this page."],
  fabricaPergunta: ["Voltar tudo ao padrão de fábrica? Perfis, remapeamentos e a senha da rede serão apagados.",
    "Reset everything to factory defaults? Profiles, remaps and the network password will be erased."],
  fabricaSegure: ["Agora segure Start (S2) por 2 s no controle, em até 10 s. Sem isso nada acontece.",
    "Now hold Start (S2) on the controller for 2 s, within 10 s. Otherwise nothing happens."],
  carregado: ["Backup carregado. Confira e clique em Salvar no controle.", "Backup loaded. Check it and click Save to controller."],
  backupRuim: ["Backup inválido: {0}", "Invalid backup: {0}"],
  descartado: ["Alterações descartadas.", "Changes discarded."],
  avisoPerfil: ["Perfil {0}: {1} — {2}", "Profile {0}: {1} — {2}"],
  perfilAtivo: ["perfil ativo: {0}{1}", "active profile: {0}{1}"],
  semRadioAviso: ["Com \"sem rádio\" salvo, este modo Wi-Fi não sobe mais: para desfazer, use o menu da tela ou o configurador pelo cabo.",
    "With \"no radio\" saved, this Wi-Fi mode won't start anymore: to undo it, use the screen menu or the configurator over the cable."],
  ativoDesativado: ["O perfil ativo não pode ficar desativado.", "The active profile can't be disabled."],
  presetAplicado: ["Preset aplicado. Confira e salve.", "Preset applied. Check it and save."],
  testePolling: ["Teste de polling ligado (eixo Rz).", "Polling test on (Rz axis)."],
  autotesteAceito: ["Autoteste pedido; o resultado aparece aqui em instantes.", "Self-test requested; the result shows up here in a moment."],
  copiadoApague: ["Copiado. Depois de colar numa issue, pode apagar.", "Copied. After pasting it into an issue, you can erase it."],
  apagarPergunta: ["Apagar o relatório de travamento? Copie antes: ele não volta.", "Erase the crash report? Copy it first: it won't come back."],
  apagado: ["Pedido aceito: o relatório é apagado assim que nenhum botão estiver apertado.", "Accepted: the report is erased as soon as no button is held."],
  ha: ["{0} h {1} min", "{0} h {1} min"], minS: ["{0} min {1} s", "{0} min {1} s"], s: ["{0} s", "{0} s"],
};
// Textos fixos do HTML (data-t), só em inglês: em pt fica o do HTML.
const HTML_EN = {
  portal: "This network login window can't download or open files. For backups, open **http://192.168.4.1** in the browser (Chrome, Safari…).",
  rede: "Network", conectando: "Connecting…", senhaT: "Network password", novaSenha: "New password",
  senhaPadrao: "The network still uses the default password `leverless`. Change it to unlock the settings.",
  senhaNota: "8 to 63 characters, no accents. It applies the next time you enter this mode. A factory reset erases it.",
  trocarSenha: "Change password", vivo: "Live buttons", botoes: "Buttons", apertado: "pressed",
  saida: "what goes to the game (after remap, lock and SOCD)",
  vivoNota: "Nothing reaches the game in this mode. This page only configures: firmware updates go over USB.",
  tele: "Telemetry", ligado: "Up for", temp: "Chip temperature", voltas: "Reads per second",
  laco: "Loop interval p50 / p99 / max (µs)", heap: "Lowest free heap", pilhas: "Lowest free stack (loop / screen / Wi-Fi)",
  rejeitados: "Short pulses rejected", reset: "Last restart", gravacao: "Longest flash write stall (µs)",
  gpio: "GPIOs reconfigured",
  teleNota: "USB latency and polling are only measured in USB HID mode, with the desktop configurator.",
  contadores: "Presses and bounces per button", repiqueNota: "Many bounces on one button mean a worn microswitch or a loose terminal.",
  botao: "Button", apertos: "Presses", repiques: "Bounces", zerar: "Reset counters",
  autotesteT: "Short-circuit self-test",
  autotesteNota: "Checks whether two button wires touch. Release all buttons first. Refused while locked.",
  rodarAutoteste: "Run the self-test", travamentoT: "Crash report", copiarTravamento: "Copy",
  apagarTravamento: "Erase the report", config: "Settings", naoSalvo: "not saved",
  modo: "USB mode", ativo: "Active profile", orientacao: "Direction orientation",
  o0: "Normal", o1: "Rotate 90° (clockwise)", o2: "Rotate 180°", o3: "Rotate 270°", o4: "Mirror ← →",
  o5: "Mirror ← → and rotate 90°", o6: "Mirror ← → and rotate 180°", o7: "Mirror ← → and rotate 270°",
  trava: "Lock (tournament mode)",
  notaTrava: "Lock on: USB mode can't change and the lock can't be turned off here. On the controller: hold S1 + S2 + A1 for 2 s.",
  notaChave: "Locked by the switch: the controller's LOCK switch is closed; open it to unlock.",
  avancado: "Debounce, buttons, screen and USB", debounce: "Debounce (µs, 0 to 10000)", confirma: "Confirm on a 2nd read (cuts noise)",
  layoutHid: "HID button order", subtipo: "XInput type", xinputCompleto: "Full XInput (4 interfaces)",
  contraste: "Screen contrast", apagar: "Screen off after (min, 0 = never)",
  layoutTela: "Game screen", historico: "Input history", nomeUsb: "USB name (up to 19 letters; empty = default)",
  semRadio: "No radio (this Wi-Fi mode stops starting)",
  debounceNota: "Debounce 0 only for Hall or optical buttons. USB name and full XInput apply after a restart.",
  perfil: "Profile", nomePerfil: "Name (1 to 11 letters)", ativado: "Enabled", jogoAlvo: "Target game",
  dpad: "Directions act as", d1: "Left stick", d2: "Right stick", quatro: "4-way (no diagonals)",
  preset: "Preset", presetTrava: "and turn the lock on", aplicarPreset: "Apply preset",
  torneio: "The target game only warns. Modes per event: docs/torneio.md in the repository. The organizer has the final word.",
  remapT: "Remap and toggle", fisico: "Physical button", envia: "Sends", alternar: "Toggle", identidade: "Back to the original mapping",
  salvar: "Save to controller", descartar: "Discard changes", backup: "Backup", baixar: "Download backup",
  copiar: "Copy backup", colar: "Paste backup", carregar: "Load the pasted backup", sairT: "Exit",
  sairNota: "The controller goes back to normal on restart, when unplugged, or after 10 minutes without this page open.",
  sair: "Exit and be a controller again", fabrica: "Factory reset",
};
const t = criarT(LANG, TX, COMUNS);

const NOMES = ["↑", "↓", "←", "→", "B1", "B2", "B3", "B4", "L1", "R1", "L2", "R2", "S1 (Select)", "S2 (Start)", "L3", "R3", "A1 (Home)"];
const NUMEROS = ["modo", "ativo", "orientacao", "debounce_us", "layout_hid", "xinput_subtipo", "oled_contraste",
  "oled_apagar_min", "oled_layout"];
const MARCAS = ["trava", "debounce_confirma", "sem_radio", "xinput_completo"];
const ORDEM_SOCD = [1, 0, 2, 3, 4];

const $ = (id) => document.getElementById(id);
const fmt = (v) => v.toLocaleString(EN ? "en" : "pt-BR");
let cfg = null;  // em edição
let base = null; // o que está no controle
let estado = null;
let falhas = 0;
let desenhar = null;
let linhas = [];
let info = null;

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

// -------------------------------------------------------------- estado --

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
  return h ? t("ha", h, m) : m ? t("minS", m, s % 60) : t("s", s);
}

function textoAutoteste(a) {
  if (!a) return "";
  const nt = a.nao_testados ? t("naoTestados", P.nomesBotoes(a.nao_testados).join(", ")) : "";
  if (a.estado === P.AUTOTESTE.curto) {
    const par = a.primeiro_par ? a.primeiro_par.map((i) => P.BOTOES[i]).join(" + ") : P.nomesBotoes(a.curtos).join(", ");
    return t("auto3", par) + nt;
  }
  return t(`auto${a.estado}`) + (a.estado === P.AUTOTESTE.ok ? nt : "");
}

function mostrarEstado(e) {
  estado = e;
  if (desenhar) desenhar(e.fisico, e.saida);
  $("ligado").textContent = tempo(e.ligado_s);
  $("temp").textContent = e.temp_c === null ? "–" : `${e.temp_c.toFixed(1)} °C`;
  $("voltas").textContent = e.voltas_s ? fmt(e.voltas_s) : "–";
  const l = e.laco_us;
  $("laco").textContent = l && l.n ? `${fmt(l.p50)} / ${fmt(l.p99)} / ${fmt(l.max)}` : "–";
  $("heap").textContent = e.heap_min ? `${fmt(e.heap_min)} B` : "–";
  $("pilhas").textContent = e.pilha_min ? [0, 2, 3].map((i) => (e.pilha_min[i] ? fmt(e.pilha_min[i]) : "–")).join(" / ") : "–";
  $("rejeitados").textContent = fmt(e.rejeitados || 0);
  $("reset").textContent = e.motivo_reset || "–";
  $("gravacao").textContent = fmt(e.gravacao_max_us || 0);
  $("gpio").textContent = fmt(e.gpio_divergencias || 0);
  $("build").textContent = e.build || "–";
  $("elf").textContent = e.elf_sha256 || "–";
  const nome = e.perfil_nome ? ` "${e.perfil_nome}"` : "";
  $("perfil-atual").textContent = t("perfilAtivo", e.ativo + 1, nome) +
    (e.jogo_alvo ? ` · ${t(`jogo${e.jogo_alvo}`)}` : "");
  linhas.forEach((tr, i) => {
    const ap = e.apertos[i];
    const rp = e.repiques[i];
    tr.cells[2].textContent = fmt(ap);
    tr.cells[3].textContent = fmt(rp);
    tr.classList.toggle("ruim", rp >= 5 && rp > ap * 0.2); // mais de 1 repique a cada 5 apertos
  });
  const auto = textoAutoteste(e.autoteste);
  if (e.autoteste && e.autoteste.estado && $("msg-autoteste").textContent !== auto) $("msg-autoteste").textContent = auto;
  const al = [];
  if (e.modo_seguro) al.push(t("seguro"));
  if (e.somente_leitura) al.push(t("somenteLeitura"));
  if (e.config_restaurada) al.push(t("restaurada"));
  if (e.trava_chave) al.push(t("travaChave"));
  if (e.bypass) al.push(t("bypass"));
  if (e.teste_polling) al.push(t("testePolling"));
  if (e.entrada_presa && e.entrada_presa.mascara) {
    al.push(t("presa", P.nomesBotoes(e.entrada_presa.mascara).join(", "), t(`presa${e.entrada_presa.motivo}`)));
  }
  if (e.travamento) al.push(t("travamento"));
  for (const a of e.avisos || []) al.push(t("avisoPerfil", e.ativo + 1, a, COMUNS[a] ? t(a) : ""));
  const chave = al.join("|");
  if ($("alertas").dataset.k !== chave) {
    $("alertas").dataset.k = chave;
    lista("alertas", al);
  }
  mostrarTravamento(e.travamento);
  $("nota-chave").hidden = !e.trava_chave;
  $("autoteste").disabled = Boolean(e.trava);
}

function mostrarTravamento(tr) {
  $("travamento").hidden = !tr;
  if (!tr) return;
  const texto = P.textoTravamento(tr, { versao: info && info.versao, build: estado.build, elf: estado.elf_sha256 });
  if ($("travamento-texto").value !== texto) $("travamento-texto").value = texto;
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
const editado = () => Number($("editar").value) || 0;
const perfilEditado = () => cfg.perfis[editado()];

function preencherSelects() {
  $("modo").replaceChildren(...P.MODOS.map((_, m) => new Option(t(`modo${m}`), String(m))));
  $("jogo_alvo").replaceChildren(...P.REGRAS.map((r) => new Option(t(`jogo${r.id}`), String(r.id))));
  $("socd").replaceChildren(...ORDEM_SOCD.map((s) => new Option(t(`socd${s}`), String(s))));
  $("preset").replaceChildren(...P.PRESETS.map((p, i) => new Option(`${t(`jogo${p.jogo_alvo}`)}: ${t(`socd${p.socd}`)}`, String(i))));
}

function marcarEstado() {
  $("nao-salvo").hidden = !naoSalvo();
  $("descartar").disabled = !naoSalvo();
  const travado = Boolean(base && base.trava) || Boolean(estado && estado.trava_chave);
  $("nota-trava").hidden = !travado;
  $("modo").disabled = travado;
  $("trava").disabled = travado;
  $("ativado").disabled = editado() === cfg.ativo;
  const nomeP = (i) => `${i + 1}: ${cfg.perfis[i].nome}${cfg.perfis[i].ativado ? "" : ` (${t("desativado")})`}`;
  for (const op of $("ativo").options) {
    op.textContent = nomeP(Number(op.value));
    op.disabled = !cfg.perfis[Number(op.value)].ativado;
  }
  for (const op of $("editar").options) op.textContent = nomeP(Number(op.value));
  $("aviso-config").hidden = !(cfg.sem_radio && base && !base.sem_radio);
  $("aviso-config").textContent = t("semRadioAviso");
  const itens = [];
  cfg.perfis.forEach((p, i) => {
    for (const a of P.nomesAvisos(P.conformidade(p))) itens.push(t("avisoPerfil", i + 1, a, t(a)));
  });
  lista("avisos", itens);
  const p = perfilEditado();
  const regra = P.REGRAS[p.jogo_alvo];
  for (const op of $("socd").options) {
    const s = Number(op.value);
    op.textContent = t(`socd${s}`) + (regra.socd_permitidos.includes(s) ? "" : ` — ${t("proibido")}`);
  }
  const cont = {};
  p.remap.forEach((x) => { cont[x] = (cont[x] || 0) + 1; });
  for (const tr of $("remap").rows) {
    const alvo = p.remap[tr.rowIndex - 1];
    tr.classList.toggle("ruim", (alvo < 12 || alvo === 14 || alvo === 15) && cont[alvo] > 1);
  }
}

function montarRemap() {
  NOMES.forEach((nome, i) => {
    const tr = document.createElement("tr");
    const th = Object.assign(document.createElement("th"), { textContent: nome });
    const td = document.createElement("td");
    const sel = document.createElement("select");
    sel.dataset.botao = String(i);
    sel.setAttribute("aria-label", t("envia", nome));
    NOMES.forEach((n, j) => sel.add(new Option(n, String(j))));
    sel.add(new Option(t("desligado"), String(P.SEM_BOTAO)));
    sel.addEventListener("change", () => {
      perfilEditado().remap[i] = Number(sel.value);
      marcarEstado();
    });
    const alt = Object.assign(document.createElement("input"), { type: "checkbox" });
    alt.dataset.botao = String(i);
    alt.setAttribute("aria-label", t("alterna", nome));
    alt.addEventListener("change", () => {
      const p = perfilEditado();
      p.alternar = (alt.checked ? p.alternar | (1 << i) : p.alternar & ~(1 << i)) >>> 0;
      marcarEstado();
    });
    const td2 = document.createElement("td");
    td.append(sel);
    td2.append(alt);
    tr.append(th, td, td2);
    $("remap").append(tr);
  });
}

function mostrarPerfil() {
  const p = perfilEditado();
  $("nome").value = p.nome;
  $("ativado").checked = p.ativado;
  $("jogo_alvo").value = String(p.jogo_alvo);
  $("socd").value = String(p.socd);
  $("dpad").value = String(p.dpad);
  $("quatro_direcoes").checked = p.quatro_direcoes;
  for (const sel of $("remap").querySelectorAll("select")) sel.value = String(p.remap[Number(sel.dataset.botao)]);
  for (const c of $("remap").querySelectorAll("input")) c.checked = Boolean(p.alternar & (1 << Number(c.dataset.botao)));
  marcarEstado();
}

function mostrarConfig() {
  for (const k of NUMEROS) $(k).value = String(cfg[k]);
  for (const k of MARCAS) $(k).checked = cfg[k];
  $("nome_usb").value = cfg.nome_usb;
  const opcoes = (s) => s.replaceChildren(...cfg.perfis.map((_, i) => new Option(String(i + 1), String(i))));
  const editando = $("editar").value;
  opcoes($("ativo"));
  opcoes($("editar"));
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

// Campos inválidos: aria-invalid no campo, foco no primeiro (perfis trocam o
// perfil em edição).
function marcarInvalidos(ruins) {
  for (const el of document.querySelectorAll("[aria-invalid]")) el.removeAttribute("aria-invalid");
  let primeiro = null;
  for (const campo of ruins) {
    const m = /^perfis\.(\d)\.(\w+)$/.exec(campo);
    if (m && !primeiro) {
      $("editar").value = m[1];
      mostrarPerfil();
    }
    const el = m ? (String(editado()) === m[1] ? $({ nome: "nome", ativado: "ativado" }[m[2]]) : null) : $(campo);
    if (!el) continue;
    el.setAttribute("aria-invalid", "true");
    el.setAttribute("aria-describedby", "erro-config");
    if (!primeiro) primeiro = el;
  }
  if (primeiro) {
    const det = primeiro.closest("details");
    if (det) det.open = true;
    primeiro.focus();
  }
}

async function salvar(ev) {
  ev.preventDefault();
  const ruins = P.camposInvalidos(cfg);
  marcarInvalidos(ruins);
  mensagem("erro-config", "");
  if (ruins.length || !P.configValida(cfg)) {
    mensagem("erro-config", t("foraFaixa"), true);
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
    mensagem("msg-config", "");
    mensagem("erro-config", t("naoSalvou", e.message), true);
  }
  marcarEstado();
}

// --------------------------------------------------------------- backup --

// Sem HTTPS não há navigator.clipboard; execCommand ainda funciona na
// maioria dos navegadores. Se falhar, o texto fica selecionado.
function copiarDe(caixa) {
  caixa.select();
  try {
    return document.execCommand("copy");
  } catch {
    return false;
  }
}

async function copiar() {
  try {
    const r = await fetch("/api/backup.json", { cache: "no-store" });
    if (!r.ok) throw new Error(explicar(r.status, await r.text()));
    $("colado").value = await r.text();
    mensagem("msg-backup", t(copiarDe($("colado")) ? "copiado" : "copieVoce"));
  } catch (e) {
    mensagem("msg-backup", t("erro", e.message), true);
  }
}

function carregarColado() {
  try {
    cfg = P.lerBackup($("colado").value.trim());
    if (base.trava) Object.assign(cfg, { trava: true, modo: base.modo }); // a trava não deixa trocar
    mostrarConfig();
    mensagem("msg-backup", t("carregado"));
  } catch (e) {
    mensagem("msg-backup", t("backupRuim", e.message), true);
  }
}

// ------------------------------------------------ senha, saída e testes --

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
    mensagem("msg-senha", t("erro", e.message), true);
  }
}

async function comando(caminho, msg, aviso) {
  try {
    await post(caminho, "");
    if (aviso) mensagem(msg, aviso);
    return true;
  } catch (e) {
    mensagem(msg, t("erro", e.message), true);
    return false;
  }
}

function copiarTravamento() {
  mensagem("msg-travamento", t(copiarDe($("travamento-texto")) ? "copiadoApague" : "copieVoce"));
  $("apagar-travamento").disabled = false; // só apaga depois de copiar
}

async function apagarTravamento() {
  if (!confirm(t("apagarPergunta"))) return;
  if (await comando("/api/travamento/apagar", "msg-travamento", t("apagado"))) $("apagar-travamento").disabled = true;
}

// --------------------------------------------------------------- início --

// Navegador do portal cativo (Android: WebView "wv"; iPhone: sem "Safari/").
function noPortal() {
  const ua = navigator.userAgent;
  return /; wv\)/.test(ua) || (/iPhone|iPad/.test(ua) && !/Safari\//.test(ua));
}

async function iniciar() {
  traduzirPagina(document, LANG, HTML_EN);
  $("portal").hidden = !noPortal();
  desenhar = montarControle($("controle"));
  preencherSelects();
  montarRemap();
  try {
    info = await (await fetch("/api/info", { cache: "no-store" })).json();
    $("rede").textContent = info.rede;
    $("versao").textContent = info.versao;
    montarContadores(info.gpio);
    await carregar();
    mensagem("conexao", t("conectado"));
  } catch (e) {
    mensagem("conexao", t("naoFalou", e.message), true);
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
  marcarInvalidos([]);
  mostrarConfig();
  mensagem("msg-config", t("descartado"));
});
$("editar").addEventListener("change", mostrarPerfil);
for (const k of NUMEROS) {
  $(k).addEventListener("input", () => {
    const v = $(k).value === "" ? -1 : Number($(k).value);
    cfg[k] = Number.isInteger(v) ? v : -1; // fora da faixa: o salvar recusa
    $(k).removeAttribute("aria-invalid");
    marcarEstado();
  });
}
for (const k of MARCAS) $(k).addEventListener("change", () => { cfg[k] = $(k).checked; marcarEstado(); });
$("nome_usb").addEventListener("input", () => { cfg.nome_usb = $("nome_usb").value; marcarEstado(); });
$("nome").addEventListener("input", () => { perfilEditado().nome = $("nome").value; marcarEstado(); });
$("ativado").addEventListener("change", () => {
  if (editado() === cfg.ativo) {
    $("ativado").checked = true;
    mensagem("erro-config", t("ativoDesativado"), true);
    return;
  }
  perfilEditado().ativado = $("ativado").checked;
  marcarEstado();
});
$("jogo_alvo").addEventListener("change", () => { perfilEditado().jogo_alvo = Number($("jogo_alvo").value); marcarEstado(); });
$("socd").addEventListener("change", () => { perfilEditado().socd = Number($("socd").value); marcarEstado(); });
$("dpad").addEventListener("change", () => { perfilEditado().dpad = Number($("dpad").value); marcarEstado(); });
$("quatro_direcoes").addEventListener("change", () => { perfilEditado().quatro_direcoes = $("quatro_direcoes").checked; marcarEstado(); });
$("aplicar-preset").addEventListener("click", () => {
  const i = editado();
  cfg = P.aplicarPreset(cfg, i, P.PRESETS[Number($("preset").value)], $("preset-trava").checked && !(base && base.trava));
  mostrarConfig();
  $("editar").value = String(i);
  mostrarPerfil();
  mensagem("msg-config", t("presetAplicado"));
});
$("identidade").addEventListener("click", () => {
  perfilEditado().remap = P.perfilPadrao().remap;
  mostrarPerfil();
});
$("copiar").addEventListener("click", copiar);
$("carregar").addEventListener("click", carregarColado);
$("form-senha").addEventListener("submit", trocarSenha);
$("zerar").addEventListener("click", () => comando("/api/zerar", "conexao"));
$("autoteste").addEventListener("click", () => comando("/api/autoteste", "msg-autoteste", t("autotesteAceito")));
$("copiar-travamento").addEventListener("click", copiarTravamento);
$("apagar-travamento").addEventListener("click", apagarTravamento);
$("sair").addEventListener("click", () => comando("/api/sair", "msg-sair", t("saindo")));
$("fabrica").addEventListener("click", () => {
  if (confirm(t("fabricaPergunta"))) comando("/api/fabrica", "msg-sair", t("fabricaSegure"));
});
iniciar();
