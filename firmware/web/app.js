// Página do modo configuração por Wi-Fi, servida pelo próprio controle
// (firmware/src/web_mode.cpp). API na mesma origem:
//   GET  /api/info, /api/estado (JSON), /api/config (binário, formato 4),
//        /api/backup.json (anexo)
//   POST /api/config (204 gravada; 403 travado; 409 somente leitura; 500
//        a gravação falhou; 503 o laço não confirmou: a resposta só sai
//        depois da gravação), /api/senha (204; a rede troca de senha ~0,5 s
//        depois e o aparelho cai), /api/zerar, /api/sair, /api/fabrica,
//        /api/autoteste (202; 403 com a trava), /api/travamento/apagar (202; 403 com a trava)
// Os POST levam o cabeçalho X-Leverless: 1 (o firmware recusa sem ele).
// Com a senha padrão da rede, /api/config e o backup respondem 403 e todo
// POST menos /api/senha também: a página pede a troca da senha primeiro.
// Todo pedido tem prazo (AbortSignal); a leitura inicial tenta de novo com
// espera crescente, e a telemetria pausa com a aba escondida (A-P3.41).
// Formato da configuração: protocolo.js; textos comuns: textos.js; desenho
// do controle: controle.js; formulário: formulario.js (os quatro comuns ao
// configurador WebHID).
// Idioma: pt-BR ou inglês (?lang= ou o do navegador). Sem innerHTML.

import * as P from "/protocolo.js";
import { COMUNS, escolherIdioma, criarT, traduzirPagina } from "/textos.js";
import { montarControle } from "/controle.js";
import { criarFormulario, textoAutoteste, textoGravacao, textoCarga } from "/formulario.js";

const INTERVALO_MS = 60; // telemetria ~16 vezes por segundo
const PRAZO_MS = 2500; // GET e POST comuns
const PRAZO_GRAVAR_MS = 8000; // POST /api/config: o firmware espera a gravação (até ~3 s)
const TENTATIVAS = 5; // leitura inicial: 0,5 s, 1 s, 2 s, 4 s
const LANG = escolherIdioma();
const EN = LANG === "en";

// Textos do JS (pt, en).
const TX = {
  conectado: ["Conectado.", "Connected."],
  semResposta: ["Sem resposta do controle. Ele ainda está ligado e você está na rede dele?",
    "No answer from the controller. Is it still on, and are you on its network?"],
  naoFalou: ["Não consegui falar com o controle: {0}", "Could not reach the controller: {0}"],
  salvo: ["Salvo e conferido. Modo USB novo vale ao sair deste modo.", "Saved and verified. A new USB mode applies when you leave this mode."],
  salvando: ["Salvando… (o controle grava quando nenhum botão está apertado)", "Saving… (the controller saves when no button is held)"],
  diferente: ["O controle guardou algo diferente do enviado.", "The controller stored something different from what was sent."],
  naoSalvou: ["Não salvou: {0}", "Not saved: {0}"],
  somenteLeituraPost: ["recusado: a configuração gravada é de um firmware mais novo (somente leitura); nada mudou.",
    "refused: the stored settings come from a newer firmware (read-only); nothing changed."],
  gravacaoFalhou: ["o controle não conseguiu gravar a flash; ele segue com a configuração anterior.",
    "the controller could not write the flash; it keeps the previous settings."],
  semConfirmacao: ["o controle não confirmou a gravação a tempo; recarregue a página e confira antes de salvar de novo.",
    "the controller did not confirm the save in time; reload the page and check before saving again."],
  prazo: ["o controle não respondeu a tempo", "the controller did not answer in time"],
  senhaPrimeiro: ["troque a senha padrão da rede primeiro (acima).", "change the default network password first (above)."],
  senhaRuim: ["Use de 8 a 63 caracteres, sem acento.", "Use 8 to 63 characters, no accents."],
  senhaOk: ["Senha trocada. A rede passa a usar a senha nova agora: o aparelho vai cair; entre de novo na rede com a senha nova e recarregue a página.",
    "Password changed. The network switches to the new password now: your device will drop; join the network again with the new password and reload the page."],
  erro: ["Erro: {0}", "Error: {0}"],
  saindo: ["O controle está reiniciando no modo normal. Pode fechar esta página.", "The controller is restarting in normal mode. You can close this page."],
  fabricaPergunta: ["Voltar tudo ao padrão de fábrica? Perfis, remapeamentos e a senha da rede serão apagados.",
    "Reset everything to factory defaults? Profiles, remaps and the network password will be erased."],
  fabricaSegure: ["Agora segure Start (S2) por 2 s no controle, em até 10 s. Sem isso nada acontece.",
    "Now hold Start (S2) on the controller for 2 s, within 10 s. Otherwise nothing happens."],
  carregado: ["Backup carregado. Confira e clique em Salvar no controle.", "Backup loaded. Check it and click Save to controller."],
  backupRuim: ["Backup inválido: {0}", "Invalid backup: {0}"],
  descartado: ["Alterações descartadas.", "Changes discarded."],
  avisoAtivo: ["Perfil {0}: {1}", "Profile {0}: {1}"],
  perfilAtivo: ["perfil ativo: {0}{1}", "active profile: {0}{1}"],
  semRadioAviso: ["Com \"sem rádio\" salvo, este modo Wi-Fi não sobe mais: para desfazer, use o menu da tela ou o configurador pelo cabo.",
    "With \"no radio\" saved, this Wi-Fi mode won't start anymore: to undo it, use the screen menu or the configurator over the cable."],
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
  senhaNota: "8 to 63 characters, no accents. The network switches to it right away (your device drops and must rejoin with the new password). A factory reset erases it.",
  trocarSenha: "Change password", vivo: "Live buttons", botoes: "Buttons", apertado: "pressed",
  saida: "what goes to the game (after remap, lock and SOCD)",
  vivoNota: "Nothing reaches the game in this mode. This page only configures: firmware updates go over USB.",
  tele: "Telemetry", ligado: "Up for", temp: "Chip temperature", voltas: "Reads per second",
  laco: "Loop interval p50 / p99 / max (µs)", heap: "Lowest free heap", pilhas: "Lowest free stack (loop / screen / Wi-Fi)",
  rejeitados: "Short pulses rejected", reset: "Last restart", gravacao: "Longest flash write stall (µs)",
  gpio: "GPIOs reconfigured", ultimaGravacao: "Last settings save", carga: "Settings at boot",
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

const $ = (id) => document.getElementById(id);
const fmt = (v) => v.toLocaleString(EN ? "en" : "pt-BR");
const espera = (ms) => new Promise((r) => setTimeout(r, ms));
let cfg = null;  // em edição
let base = null; // o que está no controle
let estado = null;
let falhas = 0;
let desenhar = null;
let linhas = [];
let info = null;
let travadoAntes = null; // para refazer o formulário quando a trava muda (A-P2.18)

function mensagem(id, texto, erro = false) {
  $(id).textContent = texto;
  $(id).classList.toggle("aviso", erro);
}

function lista(id, itens) {
  $(id).replaceChildren(...itens.map((x) => Object.assign(document.createElement("li"), { textContent: x })));
}

// fetch com prazo: sem resposta, vira erro claro em vez de ficar pendurado.
async function pedir(caminho, opcoes = {}, prazoMs = PRAZO_MS) {
  try {
    return await fetch(caminho, { cache: "no-store", ...opcoes, signal: AbortSignal.timeout(prazoMs) });
  } catch (e) {
    throw new Error(e && (e.name === "TimeoutError" || e.name === "AbortError") ? t("prazo") : (e && e.message) || String(e));
  }
}

async function post(caminho, corpo, tipo = "application/octet-stream", prazoMs = PRAZO_MS) {
  const r = await pedir(caminho, { method: "POST", headers: { "X-Leverless": "1", "Content-Type": tipo }, body: corpo }, prazoMs);
  if (!r.ok) throw new Error(explicar(r.status, await r.text()));
  return r;
}

// Mensagens do firmware (sempre em pt, sem acento) viram texto claro.
function explicar(status, texto) {
  if (/travado/.test(texto)) return t("recusaTrava");
  if (/senha padrao/.test(texto)) return t("senhaPrimeiro");
  if (status === 409) return t("somenteLeituraPost");
  if (status === 500 && /gravacao/.test(texto)) return t("gravacaoFalhou");
  if (status === 503) return t("semConfirmacao");
  return texto.trim() || `HTTP ${status}`;
}

async function lerConfig() {
  const r = await pedir("/api/config");
  if (r.status === 403) {
    const texto = await r.text();
    if (/senha padrao/.test(texto)) return null;
    throw new Error(explicar(403, texto));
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

const travado = () => Boolean(base && base.trava) || Boolean(estado && (estado.trava || estado.trava_chave));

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
  $("ultima-gravacao").textContent = e.gravacao ? textoGravacao(t, e.gravacao.resultado, e.gravacao.contador) : "–";
  $("carga").textContent = e.carga_boot
    ? textoCarga(t, e.carga_boot.estado, e.carga_boot.perfis_refeitos, e.carga_boot.global_refeito) : "–";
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
  const auto = textoAutoteste(e.autoteste, t);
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
  const g = e.gravacao && e.gravacao.resultado;
  if ([P.GRAVACAO.erroNvs, P.GRAVACAO.modoSeguro, P.GRAVACAO.somenteLeitura].includes(g)) {
    al.push(t("gravacaoFalhouAlerta", t(`gravacao${g}`)));
  }
  if (e.sem_copia_ab) al.push(t("semCopiaAB"));
  if (e.travamento) al.push(t("travamento"));
  for (const a of e.avisos || []) al.push(t("avisoAtivo", e.ativo + 1, COMUNS[a] ? t(a) : a));
  const chave = al.join("|");
  if ($("alertas").dataset.k !== chave) {
    $("alertas").dataset.k = chave;
    lista("alertas", al);
  }
  mostrarTravamento(e.travamento);
  $("autoteste").disabled = travado();
  // A trava (menu, atalho ou chave LOCK) mudou com a página aberta: o
  // formulário libera ou bloqueia o modo e a trava na hora (A-P2.18).
  if (cfg && travado() !== travadoAntes) marcarEstado();
}

function mostrarTravamento(tr) {
  $("travamento").hidden = !tr;
  if (!tr) return;
  const texto = P.textoTravamento(tr, { versao: info && info.versao, build: estado.build, elf: estado.elf_sha256 });
  if ($("travamento-texto").value !== texto) $("travamento-texto").value = texto;
  const outro = P.mesmoElf(tr.elf, estado.elf_sha256) === false;
  $("travamento-elf").hidden = !outro;
  $("travamento-elf").textContent = outro ? t("elfOutro", tr.elf) : "";
}

// Telemetria: pausa com a aba escondida (o rádio fica livre e o prazo de
// inatividade do firmware corre) e volta ao reaparecer.
let temporizador = 0;
async function acompanhar() {
  temporizador = 0;
  if (document.hidden) return;
  try {
    const r = await pedir("/api/estado");
    if (!r.ok) throw new Error(`HTTP ${r.status}`);
    mostrarEstado(await r.json());
    if (falhas) mensagem("conexao", t("conectado"));
    falhas = 0;
  } catch {
    falhas++;
    if (falhas === 3) mensagem("conexao", t("semResposta"), true);
  }
  if (!document.hidden) temporizador = setTimeout(acompanhar, falhas ? 1000 : INTERVALO_MS);
}

document.addEventListener("visibilitychange", () => {
  if (!document.hidden && !temporizador) acompanhar();
});

// ------------------------------------------------------- configuração --

const hexDe = (c) => P.paraHex(P.codificarConfig(c));
const naoSalvo = () => Boolean(cfg && base && hexDe(cfg) !== hexDe(base));

const form = criarFormulario({
  t, nomes: NOMES, idErro: "erro-config", cfg: () => cfg, definir: (c) => { cfg = c; }, travado,
  aoMudar: () => marcarEstado(), erro: (texto) => mensagem("erro-config", texto, true),
});

function marcarEstado() {
  $("nao-salvo").hidden = !naoSalvo();
  $("descartar").disabled = !naoSalvo();
  const trav = travado();
  travadoAntes = trav;
  $("nota-trava").hidden = !trav;
  $("nota-chave").hidden = !(estado && estado.trava_chave);
  $("modo").disabled = trav;
  $("trava").disabled = trav;
  if (!cfg) return;
  $("aviso-config").hidden = !(cfg.sem_radio && base && !base.sem_radio);
  $("aviso-config").textContent = t("semRadioAviso");
  form.atualizar();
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
  form.mostrar();
}

async function salvar(ev) {
  ev.preventDefault();
  if ($("salvar").disabled) return;
  const ruins = P.camposInvalidos(cfg);
  const texto = form.marcarInvalidos(ruins);
  mensagem("erro-config", "");
  if (ruins.length || !P.configValida(cfg)) {
    mensagem("erro-config", texto || t("foraFaixa", ""), true);
    return;
  }
  const enviado = P.codificarConfig(cfg);
  // Sem envio duplo: o botão volta só com a resposta (que chega depois da gravação).
  $("salvar").disabled = true;
  mensagem("msg-config", t("salvando"));
  try {
    await post("/api/config", enviado, "application/octet-stream", PRAZO_GRAVAR_MS);
    // Leitura de volta, byte a byte.
    const lido = await lerConfig();
    if (!lido || hexDe(lido) !== P.paraHex(enviado)) throw new Error(t("diferente"));
    base = lido;
    mensagem("msg-config", t("salvo"));
  } catch (e) {
    mensagem("msg-config", "");
    mensagem("erro-config", t("naoSalvou", e.message), true);
  }
  $("salvar").disabled = false;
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
    const r = await pedir("/api/backup.json");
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
    form.mostrar();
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
    // A-P2.10: a rede troca de senha logo depois do 204 e o aparelho cai;
    // as próximas leituras falham até ele voltar com a senha nova.
    mensagem("msg-senha", t("senhaOk"));
    if (!cfg) await carregar().catch(() => {});
  } catch (e) {
    mensagem("msg-senha", t("erro", e.message), true);
  }
}

// POST simples; o botão fica desabilitado até a resposta (sem envio duplo).
async function comando(caminho, msg, aviso, botao = null) {
  if (botao) botao.disabled = true;
  try {
    await post(caminho, "");
    if (aviso) mensagem(msg, aviso);
    return true;
  } catch (e) {
    mensagem(msg, t("erro", e.message), true);
    return false;
  } finally {
    // o Autoteste continua desabilitado com a trava ligada (como em mostrarEstado)
    if (botao) botao.disabled = botao.id === "autoteste" && travado();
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

// Leitura inicial com novas tentativas (o rádio pode perder o 1º pedido).
async function lerInicio() {
  let erro = null;
  for (let n = 0; n < TENTATIVAS; n++) {
    if (n) await espera(500 * 2 ** (n - 1));
    try {
      const r = await pedir("/api/info");
      if (!r.ok) throw new Error(`HTTP ${r.status}`);
      info = await r.json();
      if (!linhas.length) montarContadores(info.gpio);
      $("rede").textContent = info.rede;
      $("versao").textContent = info.versao;
      await carregar();
      return;
    } catch (e) {
      erro = e;
    }
  }
  throw erro;
}

async function iniciar() {
  traduzirPagina(document, LANG, HTML_EN);
  $("portal").hidden = !noPortal();
  desenhar = montarControle($("controle"));
  form.preencherSelects();
  form.montarRemap();
  form.ligar(() => mensagem("msg-config", t("presetAplicado")));
  try {
    await lerInicio();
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
  form.marcarInvalidos([]);
  form.mostrar();
  mensagem("msg-config", t("descartado"));
});
$("copiar").addEventListener("click", copiar);
$("carregar").addEventListener("click", carregarColado);
$("form-senha").addEventListener("submit", trocarSenha);
$("zerar").addEventListener("click", () => comando("/api/zerar", "conexao", "", $("zerar")));
$("autoteste").addEventListener("click", () => comando("/api/autoteste", "msg-autoteste", t("autotesteAceito"), $("autoteste")));
$("copiar-travamento").addEventListener("click", copiarTravamento);
$("apagar-travamento").addEventListener("click", apagarTravamento);
$("sair").addEventListener("click", () => comando("/api/sair", "msg-sair", t("saindo"), $("sair")));
$("fabrica").addEventListener("click", () => {
  if (confirm(t("fabricaPergunta"))) comando("/api/fabrica", "msg-sair", t("fabricaSegure"), $("fabrica"));
});
iniciar();
