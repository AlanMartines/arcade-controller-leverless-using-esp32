// Configuração do controle por WebHID, protocolo 4. O formato dos relatórios
// está em protocolo.js (cópia gerada de firmware/web/protocolo.js, comum à
// página do modo Wi-Fi; especificação em firmware/lib/core/src/feature.h).
// Formulário comum às duas páginas: formulario.js (cópia gerada). Conexão
// WebHID comum ao overlay e ao treino: hid.js. Textos: textos.js (comuns,
// cópia gerada) e textos-configurador.js; idioma pelo ?lang=pt|en ou pelo
// navegador.
//
// Fluxo de gravação: SET dos perfis (3..6) e da info (2), cada um conferido
// lendo a situação no relatório 7 (primeiro os perfis ativados, depois a
// info, por último os desativados: o firmware recusa deixar o perfil ativo
// desativado em qualquer passo); SET do comando 1 (aplicar) ou 2 (salvar e
// reiniciar, quando o modo USB muda); espera a situação 8 (executado), que
// só chega depois da gravação de verdade (9 = a gravação falhou; 10 = a
// config mudou no controle depois do SET e a edição foi descartada); lê
// tudo de volta e compara byte a byte com o que foi mandado.
//
// Firmware de protocolo antigo (PROTOCOLOS_SO_LEITURA, hoje o 3 do 2.1.0
// publicado): só leitura. Mostra o estado, testa os botões e deixa
// "Atualizar firmware" (o comando 4 com o mágico do protocolo dele).
//
// Sem innerHTML (CSP com Trusted Types): tudo é montado com nós do DOM.

import * as P from "./protocolo.js";
import { COMUNS, escolherIdioma, criarT, traduzirPagina } from "./textos.js";
import { HTML_EN, TX } from "./textos-configurador.js";
import { montarControle } from "./controle.js";
import { criarFormulario, textoAutoteste, textoGravacao, textoCarga } from "./formulario.js";
import * as H from "./hid.js";
import { textoDiagnostico, urlRelato } from "./relato.js";

const LANG = escolherIdioma();
const t = criarT(LANG, TX, COMUNS);
const EN = LANG === "en";

const INTERVALO_ESTAT_MS = 62; // ~16 por segundo
const INTERVALO_DIAG_MS = 1000;
const PRAZO_CONFIRMAR_S = 10;
const FANTASMA_MS = 3000;
const REPO = "https://github.com/AlanMartines/arcade-controller-leverless-using-esp32";

const NOMES = EN
  ? ["↑ Up", "↓ Down", "← Left", "→ Right", "B1", "B2", "B3", "B4", "L1", "R1", "L2", "R2", "S1 (Select)", "S2 (Start)", "L3", "R3", "A1 (Home)"]
  : ["↑ Cima", "↓ Baixo", "← Esquerda", "→ Direita", "B1", "B2", "B3", "B4", "L1", "R1", "L2", "R2", "S1 (Select)", "S2 (Start)", "L3", "R3", "A1 (Home)"];
const TEXTO_SITUACAO = {
  [P.SIT.travado]: "recusaTrava", [P.SIT.expirou]: "sitExpirou", [P.SIT.desconhecido]: "sitDesconhecido",
  [P.SIT.magico]: "sitMagico", [P.SIT.invalido]: "sitInvalido", [P.SIT.desatualizado]: "sitDesatualizado",
};
const textoSituacao = (s) => (TEXTO_SITUACAO[s] ? t(TEXTO_SITUACAO[s]) : t("situacao", s));
// Bits do estado da info que, se mudarem, pedem uma releitura (trava pela
// chave, somente leitura, modo seguro, config restaurada).
const ESTADO_RELE = P.ESTADO.travaChave | P.ESTADO.somenteLeitura | P.ESTADO.modoSeguro | P.ESTADO.configRestaurada;

const $ = (id) => document.getElementById(id);
const espera = (ms) => new Promise((r) => setTimeout(r, ms));
const novo = (tag, props = {}) => Object.assign(document.createElement(tag), props);

let disp = null;
let cfg = null;    // em edição
let base = null;   // o que está no controle (última leitura)
let info = null;   // última info lida (versão, estado, avisos)
let antigo = null; // info de um firmware de protocolo antigo (modo só leitura)
let chaveInfo = ""; // bytes da info e dos perfis que mudam quando a config muda no controle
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

const protocoloDoDisp = () => (antigo ? antigo.protocolo : P.PROTOCOLO);

async function ler(id, tam) {
  return P.bytesDoRelatorio(await disp.receiveFeatureReport(id), id, tam);
}

async function situacao() {
  return P.decodificarResposta(await ler(P.ID.comando, P.TAM.comando), protocoloDoDisp());
}

// Manda um relatório de configuração e confere se o controle aceitou.
async function enviar(id, dados) {
  await disp.sendFeatureReport(id, dados);
  const s = await situacao();
  if (s !== P.SIT.aceito) throw new Error(textoSituacao(s));
}

// Chave da info: tudo menos a situação (18) e os bits de estado que mudam
// sozinhos (medição, teste de polling, tela).
const chaveDe = (b) => P.paraHex(b.subarray(0, 17)) + (b[17] & ESTADO_RELE) + P.paraHex(b.subarray(19));

// Lê a info e os 4 perfis, sem decodificar os perfis ainda. A chave junta a
// info e os perfis: o menu do OLED muda SOCD, direções, jogo, alternar e 4
// direções do perfil sem mexer na info (revisão do A-P1.4, achado 3), então
// só a info não basta para perceber a mudança. São 5 GETs por leitura (1 por
// segundo na sincronização).
async function lerBruto() {
  // aceita a info do protocolo 4 e a de 24 bytes do 3, com ou sem o byte de ID
  const b = await ler(P.ID.info, [P.TAM.info, P.TAM_INFO_V3]);
  const i = P.decodificarInfo(b);   // firmware antigo: para aqui (e.soLeitura)
  const perfis = [];
  for (let k = 0; k < P.N_PERFIS; k++) perfis.push(await ler(P.ID.perfil + k, P.TAM.perfil));
  return { i, perfis, chave: chaveDe(b) + perfis.map((p) => P.paraHex(p)).join("") };
}

// Adota a leitura como a info atual e monta a config.
function montar({ i, perfis, chave }) {
  info = i;
  chaveInfo = chave;
  return { ...P.configPadrao(), ...i.global, perfis: perfis.map((p, k) => P.decodificarPerfil(p, k)) };
}

async function lerTudo() {
  return montar(await lerBruto());
}

// Espera o comando terminar. `aoEsperar(restante_s)` é chamado enquanto o
// controle pede a confirmação física. `sumirEhFeito`: o controle reinicia ao
// terminar (salvar e reiniciar), então perdê-lo no meio conta como feito.
async function esperarComando(prazoMs, aoEsperar, sumirEhFeito = false) {
  const fim = Date.now() + prazoMs;
  let inicioConfirmacao = 0;
  for (;;) {
    let s;
    try {
      s = await situacao();
    } catch (e) {
      // O controle sumiu enquanto pedia confirmação: ela foi dada e ele reiniciou.
      if (inicioConfirmacao || (sumirEhFeito && !disp?.opened)) return P.SIT.executado;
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

async function comando(n, prazoMs = 3000, aoEsperar = null, sumirEhFeito = false) {
  await disp.sendFeatureReport(P.ID.comando, P.codificarComando(n, protocoloDoDisp()));
  return esperarComando(prazoMs, aoEsperar, sumirEhFeito);
}

// ------------------------------------------------------------------ tela --

const hexDe = (c) => P.paraHex(P.codificarConfig(c));
const naoSalvo = () => Boolean(cfg && base && hexDe(cfg) !== hexDe(base));
const travaChave = () => Boolean((info || antigo) && (info || antigo).estado & P.ESTADO.travaChave);
const travado = () => Boolean(base && base.trava) || Boolean(antigo && antigo.global.trava) || travaChave();
const composto = () => Boolean(base && base.modo === P.MODO_COMPOSTO);
const nomeModo = (m) => (m === P.MODO_COMPOSTO ? t("modoComposto") : t(`modoCurto${m}`));

const form = criarFormulario({
  t, nomes: NOMES, idErro: "erro", cfg: () => cfg, definir: (c) => { cfg = c; }, travado,
  aoMudar: () => marcarEstado(), erro: (texto) => mensagem(texto, true),
});

function marcarEstado() {
  const sujo = naoSalvo();
  $("nao-salvo").hidden = !sujo;
  $("descartar").disabled = !sujo;
  $("salvar").disabled = !disp || ocupado || Boolean(antigo) || composto();
  $("exportar").disabled = !base || Boolean(antigo);
  const trav = travado();
  $("nota-trava").hidden = !trav || Boolean(antigo);
  $("nota-chave").hidden = !travaChave();
  $("modo").disabled = trav || composto();
  $("trava").disabled = trav;
  $("gravador").disabled = trav || ocupado || !disp;
  $("fabrica").disabled = trav || ocupado || !disp;
  $("autoteste").disabled = trav || ocupado || !disp;
  $("teste-polling").disabled = (trav && !$("teste-polling").checked) || !disp;
  if (!cfg) return;
  const m = cfg.modo;
  const avisoModo = [];
  if (composto()) avisoModo.push(t("avisoComposto"));
  else if (base && m !== base.modo && m !== 0) avisoModo.push(t("avisoModo", nomeModo(m)) + (m >= 4 ? t("avisoMini") : ""));
  if (base && cfg.sem_radio && !base.sem_radio) avisoModo.push(t("avisoSemRadio"));
  if (base && (cfg.nome_usb !== base.nome_usb || cfg.xinput_completo !== base.xinput_completo)) avisoModo.push(t("avisoReiniciar"));
  $("aviso-modo").hidden = avisoModo.length === 0;
  $("aviso-modo").textContent = avisoModo.join(" ");
  form.atualizar();
}

function mostrarInfo() {
  const al = [];
  const e = (info || antigo).estado;
  if (e & P.ESTADO.modoSeguro) al.push(t("seguro"));
  if (e & P.ESTADO.somenteLeitura) al.push(t("somenteLeitura"));
  if (e & P.ESTADO.configRestaurada) al.push(t("restaurada"));
  if (e & P.ESTADO.bypass) al.push(t("bypass"));
  if (e & P.ESTADO.travaChave) al.push(t("travaChave"));
  if (info && info.global.sem_radio) al.push(t("semRadio"));
  if (composto()) al.push(t("avisoComposto"));
  if (diag && diag.presa_mascara) al.push(textoPresa(diag));
  if (diag && [P.GRAVACAO.erroNvs, P.GRAVACAO.modoSeguro, P.GRAVACAO.somenteLeitura].includes(diag.gravacao)) {
    al.push(t("gravacaoFalhouAlerta", t(`gravacao${diag.gravacao}`)));
  }
  if (diag && diag.estado & P.DIAG.semCopiaAB) al.push(t("semCopiaAB"));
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

// ------------------------------------------------------------- conexão --

// Chegou uma config nova do controle (reconexão ou mudança feita no menu, no
// atalho ou pelo Wi-Fi). Sem edição pendente, a página passa a mostrar a do
// controle; com edição, mantém a edição e avisa se o controle mudou
// (A-P1.4). Devolve "novo", "mantido" ou "conflito".
function receber(lido) {
  const sujo = naoSalvo();
  const mudou = Boolean(base) && hexDe(base) !== hexDe(lido);
  base = lido;
  if (!cfg || !sujo) {
    cfg = P.copiarConfig(lido);
    return "novo";
  }
  return mudou ? "conflito" : "mantido";
}

function mostrarPaineis(conectado) {
  for (const id of ["painel-estat", "painel-diag"]) $(id).hidden = !conectado || Boolean(antigo);
  $("painel-manut").hidden = !conectado;
  $("esquecer").hidden = !conectado;
  $("antigo").hidden = !antigo;
}

async function abrir(d) {
  if (disp) return;
  disp = d;
  try {
    if (!disp.opened) await disp.open();
    let lido = null;
    try {
      lido = await naFila(lerTudo);
      antigo = null;
    } catch (e) {
      if (!e.soLeitura) throw e;
      antigo = P.decodificarInfoAntiga(await naFila(() => ler(P.ID.info, P.TAM_INFO_V3)));
      // nada de config de um controle aberto antes (protocolo 4): Exportar,
      // beforeunload e composto() leem base/cfg (revisão, achado 7)
      info = null;
      base = null;
      cfg = null;
    }
    disp.addEventListener("inputreport", aoRelatorio);
    travamentoLido = false;
    ultimoDiag = 0;
    if (antigo) {
      abrirAntigo();
    } else {
      const r = receber(lido);
      $("estado").textContent = t("conectadoA", disp.productName, info.versao);
      $("config").hidden = false;
      mostrarPaineis(true);
      mostrarInfo();
      form.mostrar();
      if (r === "mantido") mensagem(t("reconectado"));
      if (r === "conflito") mensagem(t("mudouNoControle"), true);
      conferirVersao();
    }
  } catch (e) {
    disp = null;
    antigo = null;
    $("estado").textContent = t("naoConectou", e.message);
    if (/Linux/.test(navigator.userAgent) && !/Android/.test(navigator.userAgent)) $("linux").open = true;
  }
  marcarEstado();
}

// Modo só leitura (A-P1.2): firmware antigo, sem o formulário.
function abrirAntigo() {
  const g = antigo.global;
  $("estado").textContent = t("conectadoA", disp.productName, antigo.versao);
  $("config").hidden = true;
  mostrarPaineis(true);
  $("antigo-texto").textContent = t("firmwareAntigo", antigo.protocolo, antigo.versao);
  $("antigo-estado").textContent = t("antigoEstado", nomeModo(g.modo), g.ativo + 1, t(g.trava ? "ligada" : "desligada"));
  mostrarInfo();
}

async function conectar() {
  try {
    const d = await H.pedir();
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
  if (cfg || antigo) marcarEstado();
}

async function esquecer() {
  if (!disp) return;
  const d = disp;
  perdeu(t("esquecido"));
  $("painel-manut").hidden = true;
  $("antigo").hidden = true;
  antigo = null;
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

// A config mudou no controle (menu, atalho, chave LOCK, Wi-Fi)? Relê a info
// e os 4 perfis a cada INTERVALO_DIAG_MS; se a chave mudou, usa essa mesma
// leitura e trata como uma reconexão (A-P2.18, A-P3.11, A-P1.4).
async function sincronizar() {
  if (antigo) return;
  const lido = await naFila(lerBruto);
  if (lido.chave === chaveInfo || ocupado) return;
  const r = receber(montar(lido));
  if (r === "novo") form.mostrar();
  if (r === "conflito") mensagem(t("mudouNoControle"), true);
  mostrarInfo();
  marcarEstado();
}

// ---------------------------------------------------------------- ações --

// Ordem de envio dos perfis (ver o topo): ativados, info, desativados.
async function enviarConfig(enviado) {
  const ordem = [...enviado.perfis.keys()];
  for (const i of ordem.filter((k) => enviado.perfis[k].ativado)) await enviar(P.ID.perfil + i, P.codificarPerfil(enviado.perfis[i]));
  await enviar(P.ID.info, P.codificarInfo(enviado));
  for (const i of ordem.filter((k) => !enviado.perfis[k].ativado)) await enviar(P.ID.perfil + i, P.codificarPerfil(enviado.perfis[i]));
}

// Motivo da falha da gravação, pelo diagnóstico (relatório 10, byte 19).
async function motivoGravacao() {
  try {
    const d = P.decodificarDiagnostico(await ler(P.ID.diagnostico, P.TAM.diagnostico));
    return t(`gravacao${d.gravacao}`);
  } catch {
    return "?";
  }
}

async function salvar(ev) {
  ev.preventDefault();
  if (!disp || ocupado || antigo || composto()) return;
  const ruins = P.camposInvalidos(cfg);
  const texto = form.marcarInvalidos(ruins);
  if (texto) mensagem(texto, true);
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
      const s = await comando(reiniciar ? P.CMD.salvarReiniciar : P.CMD.aplicar, P.PRAZO_GRAVAR_MS, null, reiniciar);
      if (s === P.SIT.desatualizado) {
        // A edição foi descartada no controle: relê o que ele tem (a tela
        // mantém a edição e mostra a diferença como "não salvo").
        base = await lerTudo();
        throw new Error(t("sitDesatualizado"));
      }
      if (s === P.SIT.gravacaoFalhou) throw new Error(t("sitGravacaoFalhou", await motivoGravacao()));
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
  form.marcarInvalidos([]);
  form.mostrar();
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
    base = null;
    return [document.createTextNode(t("fabricaFeita"))];
  });
}

// Exporta o que está NO CONTROLE (A-P2.15): o arquivo sempre pode ser
// importado de volta. Edição pendente fica de fora, com aviso.
function exportar() {
  if (!base) return;
  let texto;
  try {
    texto = P.gerarBackup(base, info ? info.versao : "");
  } catch (e) {
    mensagem(t("erro", e.message), true);
    return;
  }
  const blob = new Blob([texto], { type: "application/json" });
  const a = novo("a", { href: URL.createObjectURL(blob), download: "leverless-backup.json" });
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
  mensagem(naoSalvo() ? t("exportadoSemEdicao") : t("exportado"));
}

function importarTexto(texto) {
  try {
    const lido = P.lerBackup(texto);
    // Trava ligada: o controle recusa trocar o modo USB ou desligá-la (e a
    // tela não deixa mexer nesses campos): fica o que está no controle.
    if (base && travado()) Object.assign(lido, { trava: base.trava, modo: base.modo });
    cfg = lido;
    form.marcarInvalidos([]);
    form.mostrar();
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

function mostrarDiag(d) {
  diag = d;
  $("d-presa").textContent = d.presa_mascara ? textoPresa(d) : t("nenhuma");
  $("d-gravacao").textContent = num(d.gravacao_max_us);
  $("d-gpio").textContent = num(d.gpio_divergencias);
  $("d-build").textContent = d.build || "–";
  $("d-elf").textContent = /^0+$/.test(d.elf_sha256) ? "–" : d.elf_sha256;
  $("d-ultima-gravacao").textContent = textoGravacao(t, d.gravacao, d.gravacoes);
  $("d-carga").textContent = textoCarga(t, d.carga.estado, d.carga.perfis_refeitos, d.carga.global_refeito);
  const auto = textoAutoteste(d.autoteste, t);
  if ($("d-autoteste").textContent !== auto) $("d-autoteste").textContent = auto;
  if (info) mostrarInfo();
}

async function lerTravamento() {
  const tr = await naFila(async () => P.decodificarTravamento(await ler(P.ID.travamento, P.TAM.travamento)));
  // Sem relatório ainda (o bit das estatísticas chegou antes): tenta de novo
  // no próximo ciclo do diagnóstico.
  travamentoLido = tr.presente;
  $("travamento").hidden = !tr.presente;
  if (!tr.presente) return;
  $("travamento-texto").textContent = P.textoTravamento(tr, { versao: info && info.versao,
    build: diag && diag.build, elf: diag && diag.elf_sha256 });
  // A-P3.15: relatório de outro firmware (gravou por cima depois de travar).
  const outro = P.mesmoElf(tr.elf, diag && diag.elf_sha256) === false;
  $("travamento-elf").hidden = !outro;
  $("travamento-elf").textContent = outro ? t("elfOutro", tr.elf) : "";
}

async function acompanhar() {
  if (disp && !ocupado && !document.hidden && !$("painel-estat").hidden) {
    try {
      const s = await naFila(async () => P.decodificarEstatisticas(await ler(P.ID.estatisticas, P.TAM.estatisticas)));
      mostrarEstat(s);
      if (Date.now() - ultimoDiag > INTERVALO_DIAG_MS) {
        ultimoDiag = Date.now();
        await sincronizar();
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
  if (await comandoSimples(P.CMD.apagarTravamento, P.PRAZO_GRAVAR_MS)) { // só apaga com os botões soltos (até 10 s)
    $("msg-travamento").textContent = t("apagado");
    $("apagar-travamento").disabled = true;
    travamentoLido = false;
    $("travamento").hidden = true;
  }
}

// ------------------------------------------------ relato de hardware --

// A-P2.48: o diagnóstico que o compatibilidade.md pede, sem copiar à mão.
function diagnosticoAtual() {
  return textoDiagnostico({
    produto: disp && disp.productName, versao: info ? info.versao : antigo && antigo.versao,
    protocolo: antigo ? antigo.protocolo : P.PROTOCOLO,
    modo: base ? nomeModo(base.modo) : antigo && nomeModo(antigo.global.modo), estat, diag,
    navegador: navigator.userAgent,
  });
}

async function copiarDiagnostico() {
  const texto = diagnosticoAtual();
  $("diagnostico-texto").textContent = texto;
  $("diagnostico-texto").hidden = false;
  const ok = await copiarTexto(texto, $("diagnostico-texto"));
  $("msg-relato").textContent = ok ? t("diagnosticoCopiado") : t("copieVoce");
}

function relatar() {
  const versao = info ? info.versao : antigo ? antigo.versao : "";
  window.open(urlRelato(diagnosticoAtual(), versao), "_blank", "noopener");
  $("msg-relato").textContent = t("relatoAberto");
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
  if (e.reportId !== P.ID.gamepad || (!base && !antigo)) return;
  try {
    const b = new Uint8Array(e.data.buffer, e.data.byteOffset, e.data.byteLength);
    // Só leitura: o firmware antigo não diz o dpad aqui; o hat é o padrão.
    const layout = base ? base.layout_hid : Math.min(antigo.global.layout_hid, 1);
    const dpad = base ? base.perfis[base.ativo].dpad : 0;
    fonte("fonteHid");
    novaMascara(P.decodificarGamepad(b, layout, dpad));
  } catch { /* relatório estranho: ignora */ }
}

function escolherPad(pads) {
  const sel = $("pad");
  const chaves = pads.map((p) => String(p.index));
  if ([...sel.options].map((o) => o.value).join() !== chaves.join()) {
    sel.replaceChildren(...pads.map((p) => new Option(`${p.index}: ${p.id}`, String(p.index))));
    const nosso = pads.find((p) => H.padNosso(p.id));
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
      const nossoHid = H.padNosso(p.id) && p.mapping !== "standard";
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
form.preencherSelects();
form.montarRemap();
form.ligar((i) => mensagem(t("presetAplicado", i + 1)));
montarContagem();
registrarPwa();
if (!("hid" in navigator)) {
  // Celular: direto para o Wi-Fi. Firefox/Safari com Web Serial: grava, mas
  // não configura. Os outros: sem WebHID.
  const celular = /Android|iPhone|iPad|Mobile/i.test(navigator.userAgent);
  $(celular ? "celular" : "serial" in navigator ? "so-serial" : "sem-webhid").hidden = false;
  $("conectar").disabled = true;
} else {
  // Reabre sozinha depois do padrão de fábrica, de reiniciar ou de trocar o cabo.
  H.conectarAuto({ atual: () => disp, abrir, perdeu: () => perdeu(t("desconectadoVolta")) });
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
$("pad").addEventListener("change", () => { $("pad").dataset.escolhido = "1"; });
$("esquema-det").addEventListener("toggle", () => { if ($("esquema-det").open) carregarEsquema(); });
$("zerar-contagem").addEventListener("click", () => {
  contagem.fill(0);
  [...$("contagem").rows].forEach((tr) => { tr.cells[1].textContent = "0"; });
});
$("medir").addEventListener("change", () => comandoSimples($("medir").checked ? P.CMD.medirLiga : P.CMD.medirDesliga));
$("teste-polling").addEventListener("change", () =>
  comandoSimples($("teste-polling").checked ? P.CMD.testePollingLiga : P.CMD.testePollingDesliga));
$("zerar").addEventListener("click", () => comandoSimples(P.CMD.zerar));
$("autoteste").addEventListener("click", autoteste);
$("copiar-travamento").addEventListener("click", copiarTravamento);
$("apagar-travamento").addEventListener("click", apagarTravamento);
$("copiar-diagnostico").addEventListener("click", copiarDiagnostico);
$("relatar").addEventListener("click", relatar);
requestAnimationFrame(testar);
acompanhar();
