// Configuração do controle por WebHID, protocolo 4. O formato dos relatórios
// está em protocolo.js (cópia gerada de firmware/web/protocolo.js, comum à
// página do modo Wi-Fi; especificação em firmware/lib/core/src/feature.h).
// Textos: textos.js (comuns, cópia gerada) e textos-configurador.js; idioma
// pelo ?lang=pt|en ou pelo navegador.
//
// Fluxo de gravação: SET dos perfis (3..6) e da info (2), cada um conferido
// lendo a situação no relatório 7 (primeiro os perfis ativados, depois a
// info, por último os desativados: o firmware recusa deixar o perfil ativo
// desativado em qualquer passo); SET do comando 1 (aplicar) ou 2 (salvar e
// reiniciar, quando o modo USB muda); espera a situação 8 (executado); lê
// tudo de volta e compara byte a byte com o que foi mandado.
//
// Sem innerHTML (CSP com Trusted Types): tudo é montado com nós do DOM.

import * as P from "./protocolo.js";
import { COMUNS, escolherIdioma, criarT, traduzirPagina, preencher } from "./textos.js";
import { HTML_EN, TX } from "./textos-configurador.js";
import { montarControle } from "./controle.js";

const LANG = escolherIdioma();
const t = criarT(LANG, TX, COMUNS);
const EN = LANG === "en";

const PAGINA_CONFIG = 0xff00;
// Espressif (303a) e pid.codes (1209, XInput composto de teste).
const VIDS = [0x303a, 0x1209];
const FILTROS = VIDS.map((vendorId) => ({ vendorId, usagePage: PAGINA_CONFIG }));
const INTERVALO_ESTAT_MS = 62; // ~16 por segundo
const INTERVALO_DIAG_MS = 1000;
const PRAZO_CONFIRMAR_S = 10;
const FANTASMA_MS = 3000;
const REPO = "https://github.com/AlanMartines/arcade-controller-leverless-using-esp32";

const NOMES = EN
  ? ["↑ Up", "↓ Down", "← Left", "→ Right", "B1", "B2", "B3", "B4", "L1", "R1", "L2", "R2", "S1 (Select)", "S2 (Start)", "L3", "R3", "A1 (Home)"]
  : ["↑ Cima", "↓ Baixo", "← Esquerda", "→ Direita", "B1", "B2", "B3", "B4", "L1", "R1", "L2", "R2", "S1 (Select)", "S2 (Start)", "L3", "R3", "A1 (Home)"];
const TEXTO_SITUACAO = {
  [P.SIT.travado]: "sitTravado", [P.SIT.expirou]: "sitExpirou", [P.SIT.desconhecido]: "sitDesconhecido",
  [P.SIT.magico]: "sitMagico", [P.SIT.invalido]: "sitInvalido",
};
const textoSituacao = (s) => (TEXTO_SITUACAO[s] ? t(TEXTO_SITUACAO[s]) : t("situacao", s));
// Campos globais ligados direto a um <input>/<select> de mesmo id.
const NUMEROS = ["modo", "ativo", "orientacao", "debounce_us", "layout_hid", "xinput_subtipo", "oled_contraste",
  "oled_apagar_min", "oled_layout"];
const MARCAS = ["trava", "debounce_confirma", "sem_radio", "xinput_completo"];
// Ordem das opções de SOCD (o padrão primeiro).
const ORDEM_SOCD = [1, 0, 2, 3, 4];
const ALVOS_CONFLITO = 0xfff | (1 << 14) | (1 << 15); // direções, B1..R2, L3, R3

const $ = (id) => document.getElementById(id);
const espera = (ms) => new Promise((r) => setTimeout(r, ms));
const novo = (tag, props = {}) => Object.assign(document.createElement(tag), props);

let disp = null;
let cfg = null;    // em edição
let base = null;   // o que está no controle (última leitura)
let info = null;   // última info lida (versão, estado, avisos)
let diag = null;   // último diagnóstico (relatório 10)
let estat = null;  // últimas estatísticas
let ocupado = false;
let fila = Promise.resolve();
let ultimoDiag = 0;
let travamentoLido = false;
let versaoConferida = false;

// Uma transação de cada vez com o controle (as estatísticas a 16 Hz não
// podem cair no meio de uma gravação).
function naFila(fn) {
  const p = fila.then(fn);
  fila = p.catch(() => {});
  return p;
}

function mensagem(texto, erro = false) {
  $("mensagem").textContent = erro ? "" : texto;
  $("erro").textContent = erro ? texto : "";
}

function lista(id, itens) {
  $(id).replaceChildren(...itens.map((x) => novo("li", { textContent: x })));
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
  if (s !== P.SIT.aceito) throw new Error(textoSituacao(s));
}

async function lerTudo() {
  info = P.decodificarInfo(await ler(P.ID.info, P.TAM.info));
  const c = { ...P.configPadrao(), ...info.global, perfis: [] };
  for (let i = 0; i < P.N_PERFIS; i++) c.perfis.push(P.decodificarPerfil(await ler(P.ID.perfil + i, P.TAM.perfil), i));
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
    if (Date.now() > fim) throw new Error(t("semTempo"));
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
const travaChave = () => Boolean(info && info.estado & P.ESTADO.travaChave);
const travado = () => Boolean(base && base.trava) || travaChave();
const nomeModo = (m) => t(`modoCurto${m}`);
// "Perfil 2" ou "Perfil 2: SF6" (sem repetir o nome padrão).
const nomePerfil = (i, p) => (p.nome === `Perfil ${i + 1}` ? t("perfil", i + 1) : t("perfilNome", i + 1, p.nome));

function preencherSelects() {
  $("modo").replaceChildren(...P.MODOS.map((_, m) => new Option(t(`modo${m}`), String(m))));
  $("jogo_alvo").replaceChildren(...P.REGRAS.map((r) => new Option(t(`jogo${r.id}`), String(r.id))));
  $("socd").replaceChildren(...ORDEM_SOCD.map((s) => new Option(t(`socd${s}`), String(s))));
  $("preset").replaceChildren(...P.PRESETS.map((p, i) =>
    new Option(t("presetEscolha", t(`jogo${p.jogo_alvo}`), t(`socd${p.socd}`), p.nome), String(i))));
}

function marcarEstado() {
  const sujo = naoSalvo();
  $("nao-salvo").hidden = !sujo;
  $("descartar").disabled = !sujo;
  $("salvar").disabled = !disp || ocupado;
  const trav = travado();
  $("nota-trava").hidden = !trav;
  $("nota-chave").hidden = !travaChave();
  $("modo").disabled = trav;
  $("trava").disabled = trav;
  $("gravador").disabled = trav || ocupado || !disp;
  $("fabrica").disabled = trav || ocupado || !disp;
  $("autoteste").disabled = trav || ocupado || !disp;
  $("teste-polling").disabled = (trav && !$("teste-polling").checked) || !disp;
  if (!cfg) return;
  const m = cfg.modo;
  const avisoModo = [];
  if (base && m !== base.modo && m !== 0) avisoModo.push(t("avisoModo", nomeModo(m)) + (m >= 4 ? t("avisoMini") : ""));
  if (base && cfg.sem_radio && !base.sem_radio) avisoModo.push(t("avisoSemRadio"));
  if (base && (cfg.nome_usb !== base.nome_usb || cfg.xinput_completo !== base.xinput_completo)) avisoModo.push(t("avisoReiniciar"));
  $("aviso-modo").hidden = avisoModo.length === 0;
  $("aviso-modo").textContent = avisoModo.join(" ");
  // O perfil ativo não pode ser desativado; perfis desativados não podem ser o ativo.
  const editando = editado();
  $("ativado").disabled = editando === cfg.ativo;
  for (const op of $("ativo").options) {
    const p = cfg.perfis[Number(op.value)];
    op.disabled = !p.ativado;
    op.textContent = nomePerfil(Number(op.value), p);
  }
  for (const op of $("editar").options) {
    const i = Number(op.value);
    op.textContent = nomePerfil(i, cfg.perfis[i]) + (cfg.perfis[i].ativado ? "" : ` (${t("desativado")})`);
  }
  mostrarAvisos();
}

function mostrarAvisos() {
  const itens = [];
  cfg.perfis.forEach((p, i) => {
    for (const nome of P.nomesAvisos(P.conformidade(p))) itens.push(t("avisoPerfil", nomePerfil(i, p), t(nome)));
  });
  lista("avisos", itens);
  // SOCD: marca as opções que a regra do jogo-alvo não aceita.
  const p = perfilEditado();
  const regra = P.REGRAS[p.jogo_alvo] || P.REGRAS[0];
  for (const op of $("socd").options) {
    const s = Number(op.value);
    op.textContent = t(`socd${s}`) + (regra.socd_permitidos.includes(s) ? "" : ` — ${t("proibido")}`);
  }
  // Destaca, no perfil em edição, as linhas que mandam o mesmo alvo, com
  // texto escondido para leitor de tela ("conflito com X").
  const quem = new Map();
  p.remap.forEach((alvo, i) => {
    if (alvo < P.N_BOTOES && ALVOS_CONFLITO & (1 << alvo)) quem.set(alvo, [...(quem.get(alvo) || []), i]);
  });
  for (const tr of $("remap").rows) {
    const i = Number(tr.dataset.botao);
    const outros = (quem.get(p.remap[i]) || []).filter((k) => k !== i);
    tr.classList.toggle("ruim", outros.length > 0);
    tr.querySelector(".conflito").textContent = outros.length ? t("conflito", outros.map((k) => NOMES[k]).join(", ")) : "";
  }
}

function montarRemap() {
  const corpo = $("remap");
  NOMES.forEach((nome, i) => {
    const tr = novo("tr");
    tr.dataset.botao = String(i);
    const th = novo("th", { textContent: nome });
    th.append(novo("span", { className: "visualmente-oculto conflito" }));
    const sel = novo("select");
    sel.dataset.botao = String(i);
    sel.setAttribute("aria-label", t("envia", nome));
    NOMES.forEach((n, j) => sel.add(new Option(n, String(j))));
    sel.add(new Option(t("desligado"), String(P.SEM_BOTAO)));
    sel.addEventListener("change", () => {
      perfilEditado().remap[i] = Number(sel.value);
      marcarEstado();
    });
    const alt = novo("input", { type: "checkbox" });
    alt.dataset.botao = String(i);
    alt.setAttribute("aria-label", t("alterna", nome));
    alt.addEventListener("change", () => {
      const p = perfilEditado();
      p.alternar = alt.checked ? (p.alternar | (1 << i)) >>> 0 : (p.alternar & ~(1 << i)) >>> 0;
      marcarEstado();
    });
    const td1 = novo("td");
    td1.append(sel);
    const td2 = novo("td");
    td2.append(alt);
    tr.append(th, td1, td2);
    corpo.append(tr);
  });
}

const editado = () => Number($("editar").value) || 0;
const perfilEditado = () => cfg.perfis[editado()];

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

function mostrar() {
  for (const k of NUMEROS) $(k).value = String(cfg[k]);
  for (const k of MARCAS) $(k).checked = cfg[k];
  $("nome_usb").value = cfg.nome_usb;
  const editando = $("editar").value;
  const opcoes = () => cfg.perfis.map((_, i) => new Option("", String(i)));
  $("ativo").replaceChildren(...opcoes());
  $("editar").replaceChildren(...opcoes());
  $("ativo").value = String(cfg.ativo);
  $("editar").value = editando || String(cfg.ativo);
  mostrarPerfil();
  $("config").hidden = false;
}

function mostrarInfo() {
  const al = [];
  const e = info.estado;
  if (e & P.ESTADO.modoSeguro) al.push(t("seguro"));
  if (e & P.ESTADO.somenteLeitura) al.push(t("somenteLeitura"));
  if (e & P.ESTADO.configRestaurada) al.push(t("restaurada"));
  if (e & P.ESTADO.bypass) al.push(t("bypass"));
  if (e & P.ESTADO.travaChave) al.push(t("travaChave"));
  if (info.global.sem_radio) al.push(t("semRadio"));
  if (diag && diag.presa_mascara) al.push(textoPresa(diag));
  if (estat && estat.estado & P.ESTAT.travamento) al.push(t("travamento"));
  if (!(e & P.ESTADO.tela)) al.push(t("semTela"));
  const chave = al.join("|");
  if ($("alertas").dataset.k !== chave) {
    $("alertas").dataset.k = chave;
    lista("alertas", al);
  }
  $("medir").checked = Boolean(e & P.ESTADO.medindo);
  $("teste-polling").checked = Boolean(e & P.ESTADO.testePolling);
}

// ------------------------------------------------------- erros por campo --

// Marca os campos inválidos (aria-invalid + aria-describedby para o alerta)
// e põe o foco no primeiro. Campos de perfil trocam o perfil em edição.
function marcarInvalidos(lista) {
  for (const el of document.querySelectorAll("[aria-invalid]")) el.removeAttribute("aria-invalid");
  if (!lista.length) return;
  const nomes = [];
  let primeiro = null;
  for (const campo of lista) {
    const m = /^perfis\.(\d)\.(\w+)$/.exec(campo);
    let el;
    if (m) {
      nomes.push(t(`campo_${m[2]}`, Number(m[1]) + 1));
      if (!primeiro) {
        $("editar").value = m[1];
        mostrarPerfil();
      }
      el = String(editado()) === m[1] ? $({ ativado: "ativado", nome: "nome" }[m[2]] || "remap") : null;
    } else {
      nomes.push(t(`campo_${campo}`));
      el = $(campo);
    }
    if (el) {
      el.setAttribute("aria-invalid", "true");
      el.setAttribute("aria-describedby", "erro");
      if (!primeiro) primeiro = el;
    }
  }
  mensagem(t("foraFaixa", nomes.join("; ")), true);
  if (primeiro) {
    const det = primeiro.closest("details");
    if (det) det.open = true;
    primeiro.focus();
  }
}

// ------------------------------------------------------------- conexão --

const ehConfigurador = (d) => VIDS.includes(d.vendorId) && d.collections.some((c) => c.usagePage === PAGINA_CONFIG);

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
    $("estado").textContent = t("conectadoA", disp.productName, info.versao);
    $("esquecer").hidden = false;
    for (const id of ["painel-estat", "painel-manut", "painel-diag"]) $(id).hidden = false;
    disp.addEventListener("inputreport", aoRelatorio);
    travamentoLido = false;
    ultimoDiag = 0;
    mostrarInfo();
    mostrar();
    if (naoSalvo()) mensagem(t("reconectado"));
    conferirVersao();
  } catch (e) {
    disp = null;
    $("estado").textContent = t("naoConectou", e.message);
    if (/Linux/.test(navigator.userAgent) && !/Android/.test(navigator.userAgent)) $("linux").open = true;
  }
  marcarEstado();
}

async function conectar() {
  try {
    const [d] = await navigator.hid.requestDevice({ filters: FILTROS });
    if (d) await abrir(d);
  } catch (e) {
    $("estado").textContent = t("naoConectou", e.message);
  }
}

function perdeu(texto) {
  if (disp) disp.removeEventListener("inputreport", aoRelatorio);
  disp = null;
  $("estado").textContent = texto;
  $("esquecer").hidden = true;
  $("painel-estat").hidden = true;
  $("painel-diag").hidden = true;
  if (cfg) marcarEstado();
}

async function esquecer() {
  if (!disp) return;
  const d = disp;
  perdeu(t("esquecido"));
  $("painel-manut").hidden = true;
  try {
    if ("forget" in d) await d.forget();
    else await d.close();
  } catch { /* já fechado */ }
}

// Aviso de firmware desatualizado: compara com o manifest do gravador (mesma
// origem). Sem rede ou sem manifest, fica quieto.
async function conferirVersao() {
  if (versaoConferida || !info) return;
  versaoConferida = true;
  try {
    const r = await fetch("../gravar/manifest.json", { cache: "no-cache" });
    if (!r.ok) return;
    const pagina = (await r.json()).version;
    const cmp = P.compararVersao(info.versao, pagina);
    const faixa = $("versao-nova");
    if (cmp === -1) {
      const a = novo("a", { href: `${REPO}/blob/main/CHANGELOG.md`, textContent: t("versaoNovaLink") });
      faixa.replaceChildren(document.createTextNode(t("versaoNova", pagina, info.versao)), a,
        document.createTextNode(t("versaoNovaAtualizar")));
      faixa.hidden = false;
    } else if (cmp === 1) {
      faixa.textContent = t("versaoVelha", info.versao, pagina);
      faixa.hidden = false;
    }
  } catch { /* sem rede: em silêncio */ }
}

// ---------------------------------------------------------------- ações --

// Ordem de envio dos perfis (ver o topo): ativados, info, desativados.
async function enviarConfig(enviado) {
  const ordem = [...enviado.perfis.keys()];
  for (const i of ordem.filter((k) => enviado.perfis[k].ativado)) await enviar(P.ID.perfil + i, P.codificarPerfil(enviado.perfis[i]));
  await enviar(P.ID.info, P.codificarInfo(enviado));
  for (const i of ordem.filter((k) => !enviado.perfis[k].ativado)) await enviar(P.ID.perfil + i, P.codificarPerfil(enviado.perfis[i]));
}

async function salvar(ev) {
  ev.preventDefault();
  if (!disp || ocupado) return;
  const ruins = P.camposInvalidos(cfg);
  marcarInvalidos(ruins);
  if (ruins.length || !P.configValida(cfg)) return;
  const reiniciar = cfg.modo !== base.modo || (!travado() &&
    (cfg.nome_usb !== base.nome_usb || cfg.xinput_completo !== base.xinput_completo));
  const enviado = P.copiarConfig(cfg);
  ocupado = true;
  marcarEstado();
  mensagem(t("salvando"));
  try {
    await naFila(async () => {
      await enviarConfig(enviado);
      const s = await comando(reiniciar ? P.CMD.salvarReiniciar : P.CMD.aplicar);
      if (s !== P.SIT.executado) throw new Error(textoSituacao(s));
      if (reiniciar) return;
      // Leitura de volta, byte a byte.
      const lido = await lerTudo();
      const a = P.codificarConfig(enviado);
      const b = P.codificarConfig(lido);
      const dif = [];
      a.forEach((x, i) => { if (x !== b[i]) dif.push(i); });
      base = lido;
      if (dif.length) throw new Error(t("diferente", dif.join(", ")));
    });
    if (reiniciar) {
      base = enviado;
      mensagem(t("salvoReiniciando", nomeModo(enviado.modo)));
    } else {
      mensagem(t("salvoConferido"));
      mostrarInfo();
    }
  } catch (e) {
    mensagem(t("naoSalvou", e.message), true);
  }
  ocupado = false;
  marcarEstado();
}

function descartar() {
  cfg = P.copiarConfig(base);
  marcarInvalidos([]);
  mostrar();
  mensagem(t("descartado"));
}

// Contagem regressiva: o texto visível muda a cada 200 ms, mas o leitor de
// tela só ouve 10, 5, 3, 2 e 1.
function anunciar(resta) {
  if ([10, 5, 3, 2, 1].includes(resta) && $("anuncio").dataset.s !== String(resta)) {
    $("anuncio").dataset.s = String(resta);
    $("anuncio").textContent = t("segureAnuncio", resta);
  }
}

// Comandos com confirmação física (fábrica e gravador).
async function confirmarNoControle(n, pergunta, feito) {
  if (!disp || ocupado || !confirm(pergunta)) return;
  ocupado = true;
  marcarEstado();
  const caixa = $("confirmacao");
  caixa.hidden = false;
  caixa.textContent = t("enviandoPedido");
  try {
    const s = await naFila(() => comando(n, (PRAZO_CONFIRMAR_S + 5) * 1000, (resta) => {
      caixa.textContent = t("segure", resta);
      anunciar(resta);
    }));
    if (s !== P.SIT.executado) throw new Error(textoSituacao(s));
    caixa.replaceChildren(...feito());
  } catch (e) {
    caixa.textContent = t("nadaFeito", e.message);
  }
  $("anuncio").textContent = caixa.textContent;
  ocupado = false;
  marcarEstado();
}

function gravador() {
  confirmarNoControle(P.CMD.gravador, t("perguntaGravador"), () => {
    const a = novo("a", { href: "../gravar/", textContent: t("noGravadorLink") });
    return [document.createTextNode(t("noGravador1")), a, document.createTextNode(t("noGravador2"))];
  });
}

function fabrica() {
  confirmarNoControle(P.CMD.fabrica, t("perguntaFabrica"), () => {
    cfg = null; // a próxima leitura (na reconexão) manda
    return [document.createTextNode(t("fabricaFeita"))];
  });
}

function exportar() {
  const blob = new Blob([P.gerarBackup(cfg, info ? info.versao : "")], { type: "application/json" });
  const a = novo("a", { href: URL.createObjectURL(blob), download: "leverless-backup.json" });
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
}

function importarTexto(texto) {
  try {
    const lido = P.lerBackup(texto);
    // Trava ligada: o controle recusa trocar o modo USB ou desligá-la (e a
    // tela não deixa mexer nesses campos): fica o que está no controle.
    if (base && travado()) Object.assign(lido, { trava: base.trava, modo: base.modo });
    cfg = lido;
    marcarInvalidos([]);
    mostrar();
    mensagem(t("backupCarregado"));
  } catch (e) {
    mensagem(t("erroImportar", e.message), true);
  }
}

async function importar(ev) {
  const arq = ev.target.files[0];
  ev.target.value = "";
  if (!arq || !cfg) return;
  importarTexto(await arq.text());
}

function aplicarPreset() {
  const preset = P.PRESETS[Number($("preset").value)];
  const i = editado();
  cfg = P.aplicarPreset(cfg, i, preset, $("preset-trava").checked && !travado());
  mostrar();
  $("editar").value = String(i);
  mostrarPerfil();
  mensagem(t("presetAplicado", i + 1));
}

// --------------------------------------------------------- estatísticas --

const num = (v) => v.toLocaleString(EN ? "en" : "pt-BR");

function tempo(s) {
  const h = Math.floor(s / 3600);
  const m = Math.floor((s % 3600) / 60);
  return h ? t("ha", h, m) : m ? t("minS", m, s % 60) : t("s", s);
}

function linhaHist(id, h, valida = true) {
  const tds = $(id).cells;
  const v = valida && h.n > 0;
  [h.p50, h.p99, h.max].forEach((x, i) => { tds[i + 1].textContent = v ? num(x) : "–"; });
  tds[4].textContent = valida ? num(h.n) : "–";
}

function mostrarEstat(s) {
  estat = s;
  linhaHist("e-laco", s.laco);
  const lat = Boolean(s.estado & P.ESTAT.latenciaValida);
  linhaHist("e-aperto", s.aperto, lat);
  linhaHist("e-soltura", s.soltura, lat);
  const pol = Boolean(s.estado & P.ESTAT.pollingValido);
  $("e-voltas").textContent = num(s.voltas_s);
  $("e-polling").textContent = pol ? num(s.pollings_s) : "–";
  $("e-polling-p99").textContent = pol ? num(s.polling_p99_us) : "–";
  $("e-isr").textContent = pol ? `${num(s.isr_usbd_p50_us)} / ${num(s.isr_usbd_p99_us)}` : "–";
  const nt = lat ? P.noTempo(s.aperto) : null;
  $("e-notempo").textContent = nt ? t("faixa", num(nt.min), num(nt.max)) : "–";
  $("e-heap").textContent = `${num(s.heap_min)} B`;
  $("e-pilhas").textContent = s.pilha_min.map((x) => (x ? num(x) : "–")).join(" / ");
  $("e-rejeitados").textContent = num(s.rejeitados);
  $("e-ligado").textContent = tempo(s.ligado_s);
  if (document.activeElement !== $("medir")) $("medir").checked = Boolean(s.estado & P.ESTAT.medindo);
  if (document.activeElement !== $("teste-polling")) $("teste-polling").checked = Boolean(s.estado & P.ESTAT.testePolling);
}

function textoPresa(d) {
  const nomes = P.nomesBotoes(d.presa_mascara).join(", ");
  return t("presa", nomes, t(`presa${d.presa_motivo}`) || "");
}

function textoAutoteste(a) {
  if (a.estado === P.AUTOTESTE.curto) {
    const par = a.par_a < P.N_BOTOES && a.par_b < P.N_BOTOES ? `${P.BOTOES[a.par_a]} + ${P.BOTOES[a.par_b]}` : "";
    const todos = P.nomesBotoes(a.curtos).join(", ");
    const mais = P.nomesBotoes(a.curtos).length > 2;
    return t("auto3", par || todos) + (par && mais ? ` (${todos})` : "") +
      (a.nao_testados ? t("naoTestados", P.nomesBotoes(a.nao_testados).join(", ")) : "");
  }
  const base_ = t(`auto${a.estado}`);
  return a.estado === P.AUTOTESTE.ok && a.nao_testados
    ? base_ + t("naoTestados", P.nomesBotoes(a.nao_testados).join(", ")) : base_;
}

function mostrarDiag(d) {
  diag = d;
  $("d-presa").textContent = d.presa_mascara ? textoPresa(d) : t("nenhuma");
  $("d-gravacao").textContent = num(d.gravacao_max_us);
  $("d-gpio").textContent = num(d.gpio_divergencias);
  $("d-build").textContent = d.build || "–";
  $("d-elf").textContent = /^0+$/.test(d.elf_sha256) ? "–" : d.elf_sha256;
  const auto = textoAutoteste(d.autoteste);
  if ($("d-autoteste").textContent !== auto) $("d-autoteste").textContent = auto;
  if (info) mostrarInfo();
}

async function lerTravamento() {
  const tr = await naFila(async () => P.decodificarTravamento(await ler(P.ID.travamento, P.TAM.travamento)));
  travamentoLido = true;
  $("travamento").hidden = !tr.presente;
  if (!tr.presente) return;
  $("travamento-texto").textContent = P.textoTravamento(tr, { versao: info && info.versao,
    build: diag && diag.build, elf: diag && diag.elf_sha256 });
}

async function acompanhar() {
  if (disp && !ocupado && !document.hidden && !$("painel-estat").hidden) {
    try {
      const s = await naFila(async () => P.decodificarEstatisticas(await ler(P.ID.estatisticas, P.TAM.estatisticas)));
      mostrarEstat(s);
      if (Date.now() - ultimoDiag > INTERVALO_DIAG_MS) {
        ultimoDiag = Date.now();
        mostrarDiag(await naFila(async () => P.decodificarDiagnostico(await ler(P.ID.diagnostico, P.TAM.diagnostico))));
        if (s.estado & P.ESTAT.travamento && !travamentoLido) await lerTravamento();
        if (!(s.estado & P.ESTAT.travamento)) $("travamento").hidden = true;
      }
    } catch { /* desconectou: o evento disconnect cuida */ }
  }
  setTimeout(acompanhar, INTERVALO_ESTAT_MS);
}

async function comandoSimples(n, prazoMs = 3000) {
  if (!disp) return false;
  try {
    const s = await naFila(() => comando(n, prazoMs));
    if (s !== P.SIT.executado) throw new Error(textoSituacao(s));
    return true;
  } catch (e) {
    mensagem(t("erro", e.message), true);
    return false;
  }
}

async function autoteste() {
  $("d-autoteste").textContent = t("autotesteRodando");
  if (await comandoSimples(P.CMD.autoteste)) ultimoDiag = 0; // relê o diagnóstico já
}

async function copiarTexto(texto, caixa) {
  try {
    await navigator.clipboard.writeText(texto);
    return true;
  } catch {
    const sel = window.getSelection();
    const r = document.createRange();
    r.selectNodeContents(caixa);
    sel.removeAllRanges();
    sel.addRange(r);
    return false;
  }
}

async function copiarTravamento() {
  const ok = await copiarTexto($("travamento-texto").textContent, $("travamento-texto"));
  $("msg-travamento").textContent = ok ? t("copiadoApague") : t("copieVoce");
  // Decisão 16: só apaga depois que a página copiou (ou mostrou selecionado).
  $("apagar-travamento").disabled = false;
}

async function apagarTravamento() {
  if (!confirm(t("perguntaApagar"))) return;
  if (await comandoSimples(P.CMD.apagarTravamento, 10000)) { // só apaga com os botões soltos
    $("msg-travamento").textContent = t("apagado");
    $("apagar-travamento").disabled = true;
    travamentoLido = false;
    $("travamento").hidden = true;
  }
}

// ---------------------------------------------- teste dos botões e fiação --

const desenhar = montarControle($("controle"));
const contagem = new Array(P.N_BOTOES).fill(0);
let mascaraTeste = 0;
let fonteTeste = "";
let teclas = 0;
let ultimoPad = null; // índice do último gamepad que mudou
const estadoPads = new Map();
let sozinhoDesde = 0;
let esquemaSvg = null;

function montarContagem() {
  $("contagem").replaceChildren(...NOMES.map((nome) => {
    const tr = novo("tr");
    tr.append(novo("th", { textContent: nome }), novo("td", { textContent: "0" }));
    return tr;
  }));
}

function fonte(f) {
  if (fonteTeste === f) return;
  fonteTeste = f;
  $("teste-fonte").textContent = f ? t(f) : "";
}

// Nova máscara do teste: desenha, conta transições, acende o esquema e
// procura fantasma (um botão aceso sozinho por mais de 3 s).
function novaMascara(m) {
  if (m !== mascaraTeste) {
    P.contarTransicoes(contagem, mascaraTeste, m);
    [...$("contagem").rows].forEach((tr, i) => { tr.cells[1].textContent = num(contagem[i]); });
    mascaraTeste = m;
    desenhar(0, m);
    if (esquemaSvg) {
      P.BOTOES.forEach((nome, i) => {
        const aceso = Boolean(m & (1 << i));
        for (const el of esquemaSvg.querySelectorAll(`#botao-${nome}, [id^="fio-${nome}"]`)) el.classList.toggle("aceso", aceso);
      });
    }
    const nomes = P.nomesBotoes(m);
    $("teste").textContent = nomes.length ? nomes.join(" ") : "–";
    sozinhoDesde = nomes.length === 1 ? performance.now() : 0;
    $("fantasma").textContent = "";
  } else if (sozinhoDesde && performance.now() - sozinhoDesde > FANTASMA_MS && !$("fantasma").textContent) {
    const i = P.BOTOES.findIndex((_, k) => m & (1 << k));
    $("fantasma").textContent = t("fantasma", NOMES[i], ondeFio(P.BOTOES[i]));
  }
}

function ondeFio(nome) {
  const g = esquemaSvg && esquemaSvg.querySelector(`#botao-${nome}`);
  if (!g) return `docs/pinout.md (${nome})`;
  return t("ondeFio", g.dataset.gpio, g.dataset.pino, g.dataset.borne);
}

// Relatórios do próprio controle (WebHID, ID 1): pega toques curtos que a
// API Gamepad perde.
function aoRelatorio(e) {
  if (e.reportId !== P.ID.gamepad || !base) return;
  try {
    const b = new Uint8Array(e.data.buffer, e.data.byteOffset, e.data.byteLength);
    const p = base.perfis[base.ativo];
    fonte("fonteHid");
    novaMascara(P.decodificarGamepad(b, base.layout_hid, p.dpad));
  } catch { /* relatório estranho: ignora */ }
}

function escolherPad(pads) {
  const sel = $("pad");
  const chaves = pads.map((p) => String(p.index));
  if ([...sel.options].map((o) => o.value).join() !== chaves.join()) {
    sel.replaceChildren(...pads.map((p) => new Option(`${p.index}: ${p.id}`, String(p.index))));
    const nosso = pads.find((p) => /303a|1209/i.test(p.id));
    sel.value = String((nosso || pads[pads.length - 1]).index);
  }
  $("seletor-pad").hidden = pads.length < 2;
  // Sem escolha explícita, segue o último que mudou.
  if (!sel.dataset.escolhido && ultimoPad !== null && chaves.includes(String(ultimoPad))) sel.value = String(ultimoPad);
  return pads.find((p) => String(p.index) === sel.value) || pads[0];
}

// API Gamepad: reserva quando não há WebHID aberto (XInput, Switch...).
function testar() {
  if (fonteTeste !== "fonteHid" || !disp) {
    const pads = [...navigator.getGamepads()].filter(Boolean);
    for (const p of pads) {
      const k = p.buttons.map((b) => (b.pressed ? 1 : 0)).join("") + p.axes.map((a) => Math.round(a)).join();
      if (estadoPads.has(p.index) && estadoPads.get(p.index) !== k) ultimoPad = p.index;
      estadoPads.set(p.index, k);
    }
    if (pads.length && fonteTeste !== "fonteTeclado") {
      const p = escolherPad(pads);
      fonte("fonteGamepad");
      const nossoHid = /303a/i.test(p.id) && p.mapping !== "standard";
      const ordem = P.LAYOUT_HID[base ? base.layout_hid : 0];
      let m = 0;
      const extras = [];
      p.buttons.forEach((b, i) => {
        if (!b.pressed) return;
        const k = ordem.indexOf(i);
        if (nossoHid && k >= 0) m |= 1 << k;
        else extras.push(t("botaoN", i));
      });
      p.axes.forEach((v, i) => {
        if (Math.abs(v) > 0.5 && Math.abs(v) <= 1) extras.push(t("eixo", i, v.toFixed(1)));
      });
      novaMascara(m);
      if (extras.length) $("teste").textContent = `${p.id}: ${extras.join(" ")}`;
    } else if (!pads.length && !fonteTeste) {
      $("teste").textContent = t("nenhumControle");
    }
  } else {
    novaMascara(mascaraTeste); // só para o alerta de fantasma
  }
  requestAnimationFrame(testar);
}

// Modo Teclado: as teclas do GP2040-CE viram botões.
function teclado(e) {
  const i = P.TECLAS_CODE.indexOf(e.code);
  if (i < 0 || e.repeat) return;
  const alvo = e.target;
  if (alvo && /^(INPUT|SELECT|TEXTAREA|BUTTON)$/.test(alvo.tagName)) return;
  e.preventDefault();
  teclas = e.type === "keydown" ? (teclas | (1 << i)) : (teclas & ~(1 << i));
  fonte("fonteTeclado");
  novaMascara(teclas);
}

// Esquema de ligação (docs/esquema_ligacao.svg, gerado pelo case com ids
// botao-NOME, fio-NOME e data-gpio/pino/borne). Carregado como documento XML
// (sem innerHTML) e importado na página.
function carregarEsquema() {
  if (esquemaSvg || $("esquema").dataset.carregando) return;
  $("esquema").dataset.carregando = "1";
  const xhr = new XMLHttpRequest();
  xhr.open("GET", "../esquema_ligacao.svg");
  xhr.responseType = "document";
  xhr.overrideMimeType("image/svg+xml");
  xhr.onload = () => {
    const raiz = xhr.responseXML && xhr.responseXML.documentElement;
    if (!raiz || raiz.localName !== "svg") {
      $("esquema-detalhe").textContent = t("esquemaFalhou", xhr.status);
      return;
    }
    // Defesa: nada de script nem atributo on* no que vem de fora.
    for (const s of raiz.querySelectorAll("script, foreignObject")) s.remove();
    for (const el of [raiz, ...raiz.querySelectorAll("*")]) {
      for (const a of [...el.attributes]) if (/^on/i.test(a.name)) el.removeAttribute(a.name);
    }
    esquemaSvg = document.importNode(raiz, true);
    esquemaSvg.removeAttribute("width");
    esquemaSvg.removeAttribute("height");
    for (const g of esquemaSvg.querySelectorAll("g.botao")) {
      g.setAttribute("tabindex", "0");
      g.setAttribute("role", "button");
      const mostra = () => {
        const titulo = g.querySelector("title");
        $("esquema-detalhe").textContent = titulo ? titulo.textContent : ondeFio(g.dataset.botao);
        for (const o of esquemaSvg.querySelectorAll(".escolhido")) o.classList.remove("escolhido");
        for (const el of esquemaSvg.querySelectorAll(`#botao-${g.dataset.botao}, [id^="fio-${g.dataset.botao}"], #borne-${g.dataset.borne}`)) {
          el.classList.add("escolhido");
        }
      };
      g.addEventListener("click", mostra);
      g.addEventListener("keydown", (e) => {
        if (e.key === "Enter" || e.key === " ") {
          e.preventDefault();
          mostra();
        }
      });
    }
    $("esquema").replaceChildren(esquemaSvg);
    novaMascara(mascaraTeste);
  };
  xhr.onerror = () => { $("esquema-detalhe").textContent = t("esquemaFalhou", "rede"); };
  xhr.send();
}

// ------------------------------------------------------------------ PWA --

// O service worker é um "script URL": com Trusted Types, passa por uma
// política que só aceita o sw.js daqui.
function registrarPwa() {
  if ("serviceWorker" in navigator && window.isSecureContext) {
    const politica = window.trustedTypes && window.trustedTypes.createPolicy("configurador", {
      createScriptURL: (u) => {
        if (u !== "sw.js") throw new TypeError("script não permitido");
        return u;
      },
    });
    navigator.serviceWorker.register(politica ? politica.createScriptURL("sw.js") : "sw.js").catch(() => {});
  }
  // Abrir um .json pelo sistema (file_handlers do manifest) importa o backup.
  if ("launchQueue" in window) {
    window.launchQueue.setConsumer(async (params) => {
      for (const h of params.files || []) {
        const arq = await h.getFile();
        const texto = await arq.text();
        if (cfg) importarTexto(texto);
        else mensagem(t("erroImportar", t("desconectadoVolta")), true);
      }
    });
  }
}

// ---------------------------------------------------------------- início --

traduzirPagina(document, LANG, HTML_EN);
{
  const outro = EN ? "pt" : "en";
  const a = $("trocar-idioma");
  a.textContent = t("outroIdioma");
  a.href = `?lang=${outro}`;
  a.hreflang = outro;
  a.lang = outro === "pt" ? "pt-BR" : "en";
}
preencherSelects();
montarRemap();
montarContagem();
registrarPwa();
if (!("hid" in navigator)) {
  // Celular: direto para o Wi-Fi. Firefox/Safari com Web Serial: grava, mas
  // não configura. Os outros: sem WebHID.
  const celular = /Android|iPhone|iPad|Mobile/i.test(navigator.userAgent);
  $(celular ? "celular" : "serial" in navigator ? "so-serial" : "sem-webhid").hidden = false;
  $("conectar").disabled = true;
} else {
  navigator.hid.addEventListener("disconnect", (e) => {
    if (e.device === disp) perdeu(t("desconectadoVolta"));
  });
  // Reabre sozinha depois do padrão de fábrica, de reiniciar ou de trocar o cabo.
  navigator.hid.addEventListener("connect", (e) => {
    if (!disp && ehConfigurador(e.device)) abrir(e.device);
  });
  navigator.hid.getDevices().then((lista_) => {
    const d = lista_.find(ehConfigurador);
    if (d) abrir(d);
  });
}

window.addEventListener("beforeunload", (e) => {
  if (naoSalvo()) {
    e.preventDefault();
    e.returnValue = "";
  }
});
window.addEventListener("keydown", teclado);
window.addEventListener("keyup", teclado);

$("conectar").addEventListener("click", conectar);
$("esquecer").addEventListener("click", esquecer);
$("config").addEventListener("submit", salvar);
$("descartar").addEventListener("click", descartar);
$("fabrica").addEventListener("click", fabrica);
$("gravador").addEventListener("click", gravador);
$("exportar").addEventListener("click", exportar);
$("importar-botao").addEventListener("click", () => $("importar").click());
$("importar").addEventListener("change", importar);
$("editar").addEventListener("change", mostrarPerfil);
$("aplicar-preset").addEventListener("click", aplicarPreset);
$("pad").addEventListener("change", () => { $("pad").dataset.escolhido = "1"; });
$("esquema-det").addEventListener("toggle", () => { if ($("esquema-det").open) carregarEsquema(); });
$("zerar-contagem").addEventListener("click", () => {
  contagem.fill(0);
  [...$("contagem").rows].forEach((tr) => { tr.cells[1].textContent = "0"; });
});
const limpar = (el) => el.removeAttribute("aria-invalid");
for (const k of NUMEROS) {
  $(k).addEventListener("input", () => {
    const v = $(k).value === "" ? -1 : Number($(k).value);
    cfg[k] = Number.isInteger(v) ? v : -1; // fora da faixa: o salvar recusa
    limpar($(k));
    marcarEstado();
  });
}
for (const k of MARCAS) $(k).addEventListener("change", () => { cfg[k] = $(k).checked; marcarEstado(); });
$("nome_usb").addEventListener("input", () => { cfg.nome_usb = $("nome_usb").value; limpar($("nome_usb")); marcarEstado(); });
$("nome").addEventListener("input", () => { perfilEditado().nome = $("nome").value; limpar($("nome")); marcarEstado(); });
$("ativado").addEventListener("change", () => {
  if (editado() === cfg.ativo && !$("ativado").checked) {
    $("ativado").checked = true;
    mensagem(t("ativoDesativado"), true);
    return;
  }
  perfilEditado().ativado = $("ativado").checked;
  limpar($("ativado"));
  marcarEstado();
});
$("jogo_alvo").addEventListener("change", () => { perfilEditado().jogo_alvo = Number($("jogo_alvo").value); marcarEstado(); });
$("socd").addEventListener("change", () => { perfilEditado().socd = Number($("socd").value); marcarEstado(); });
$("dpad").addEventListener("change", () => { perfilEditado().dpad = Number($("dpad").value); marcarEstado(); });
$("quatro_direcoes").addEventListener("change", () => { perfilEditado().quatro_direcoes = $("quatro_direcoes").checked; marcarEstado(); });
$("identidade").addEventListener("click", () => {
  perfilEditado().remap = P.perfilPadrao().remap;
  mostrarPerfil();
});
$("medir").addEventListener("change", () => comandoSimples($("medir").checked ? P.CMD.medirLiga : P.CMD.medirDesliga));
$("teste-polling").addEventListener("change", () =>
  comandoSimples($("teste-polling").checked ? P.CMD.testePollingLiga : P.CMD.testePollingDesliga));
$("zerar").addEventListener("click", () => comandoSimples(P.CMD.zerar));
$("autoteste").addEventListener("click", autoteste);
$("copiar-travamento").addEventListener("click", copiarTravamento);
$("apagar-travamento").addEventListener("click", apagarTravamento);
requestAnimationFrame(testar);
acompanhar();
