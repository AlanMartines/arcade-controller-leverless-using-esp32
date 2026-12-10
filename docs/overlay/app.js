// Overlay de entradas para OBS e streams (R2-P2.46 e R2-P2.47).
//
// Fontes:
//   - Gamepad API: qualquer modo que o sistema veja como controle (XInput,
//     Switch, HID). Funciona na fonte de navegador do OBS.
//   - WebHID: modo HID; lê o relatório de entrada (ID 1) do próprio controle,
//     com o layout HID e o modo do D-pad lidos da configuração (relatórios 2
//     e 3..6, protocolo 4, em ../configurar/protocolo.js).
//   - Serial: a UART do overlay (kOverlayUartTx), jogando em console.
// Layouts: cópia de case/layouts/*.json em layouts.js (gerada; ver o topo
// dele). Lógica pura (notação, quadro da UART, Gamepad) em overlay.js.
//
// Sem innerHTML (CSP com Trusted Types): tudo é montado com nós do DOM.

import * as O from "./overlay.js";
import { LAYOUTS } from "./layouts.js";
import * as P from "../configurar/protocolo.js";

const NS = "http://www.w3.org/2000/svg";
const VIDS = [0x303a, 0x1209];
const PAGINA_CONFIG = 0xff00;
const FILTROS = VIDS.map((vendorId) => ({ vendorId, usagePage: PAGINA_CONFIG }));
const MASCARA_UART = (1 << 18) - 1; // 17 botões + Capture

const $ = (id) => document.getElementById(id);
const opcoes = O.lerOpcoes(location.search, LAYOUTS);
const historico = new O.Historico(16);

let desenhar = () => {};
let mascara = 0;
let disp = null;       // HIDDevice aberto
let hid = { layout: 0, dpad: 0 };
let porta = null;      // SerialPort aberta
let leitura = null;    // reader da serial
let demo = 0;          // temporizador da demonstração
let padEscolhido = null;

function svg(tag, attrs = {}, texto = null) {
  const e = document.createElementNS(NS, tag);
  for (const [k, v] of Object.entries(attrs)) e.setAttribute(k, String(v));
  if (texto !== null) e.textContent = texto;
  return e;
}

function estado(texto) {
  $("estado").textContent = texto;
}

// ------------------------------------------------------------ desenho --

function montar() {
  const layout = LAYOUTS[opcoes.layout];
  const pecas = O.pecasDoLayout(layout, opcoes.alavanca);
  const raiz = $("overlay");
  raiz.setAttribute("viewBox", O.caixaDoLayout(pecas).join(" "));
  raiz.replaceChildren();
  const circulos = [];
  for (const p of pecas.pecas) {
    const c = svg("circle", { cx: p.x, cy: -p.y, r: p.d / 2 - 0.8, class: "botao-ovl", "data-botao": p.nome });
    raiz.append(c, svg("text", { x: p.x, y: -p.y }, O.rotulo(p.nome)));
    circulos.push([c, p.bit]);
  }
  let bola = null;
  let haste = null;
  if (pecas.haste) {
    const h = pecas.haste;
    raiz.append(svg("circle", { cx: h.x, cy: -h.y, r: h.r, class: "portao" }));
    haste = svg("line", { x1: h.x, y1: -h.y, x2: h.x, y2: -h.y, class: "haste" });
    bola = svg("circle", { cx: h.x, cy: -h.y, r: 9, class: "bola", "data-botao": "alavanca" });
    raiz.append(haste, bola);
  }
  desenhar = (m) => {
    for (const [c, bit] of circulos) c.classList.toggle("on", Boolean(m & (1 << bit)));
    if (bola) {
      const { dx, dy } = O.posicaoHaste(m);
      const x = pecas.haste.x + dx;
      const y = -pecas.haste.y + dy;
      bola.setAttribute("cx", x);
      bola.setAttribute("cy", y);
      haste.setAttribute("x2", x);
      haste.setAttribute("y2", y);
    }
  };
  desenhar(mascara);
  $("descricao-layout").textContent = layout.descricao || "";
}

function novaMascara(m, agoraMs = performance.now()) {
  if (m === mascara) return;
  mascara = m;
  desenhar(m);
  if (historico.atualizar(m, agoraMs)) $("historico").textContent = opcoes.historico ? historico.linha(40) : "";
}

// ------------------------------------------------------------- opções --

function aplicarOpcoes() {
  document.body.className = `fundo-${opcoes.fundo}${opcoes.limpo ? " limpo" : ""}`;
  $("historico").hidden = !opcoes.historico;
  $("alavanca").disabled = !LAYOUTS[opcoes.layout].alavanca;
  if ($("alavanca").disabled) opcoes.alavanca = false;
  $("alavanca").checked = opcoes.alavanca;
  const url = O.urlDasOpcoes(location.origin + location.pathname, opcoes);
  $("url").value = url;
  $("abrir-limpo").href = url;
  const precisaConectar = opcoes.fonte !== "gamepad" && !disp && !porta;
  $("conectar-limpo").hidden = !(opcoes.limpo && precisaConectar);
  $("conectar").textContent = opcoes.fonte === "gamepad" ? "Procurar controle" : "Conectar";
  montar();
}

function preencher() {
  $("layout").replaceChildren(...Object.keys(LAYOUTS).map((n) => new Option(n, n)));
  $("layout").value = opcoes.layout;
  $("fundo").value = opcoes.fundo;
  $("mostrar-historico").checked = opcoes.historico;
  for (const r of document.querySelectorAll('input[name="fonte"]')) r.checked = r.value === opcoes.fonte;
}

// ------------------------------------------------------------ Gamepad --

function escolherPad() {
  const pads = [...(navigator.getGamepads ? navigator.getGamepads() : [])].filter(Boolean);
  if (!pads.length) return null;
  const nosso = pads.find((p) => /303a|1209/i.test(p.id));
  if (padEscolhido !== null) {
    const p = pads.find((x) => x.index === padEscolhido);
    if (p) return p;
  }
  return nosso || pads.reduce((a, b) => (b.timestamp > a.timestamp ? b : a));
}

function mascaraDoPad(p) {
  if (p.mapping === "standard") return O.mascaraDoGamepad(p);
  // Modo HID sem mapeamento "standard": a ordem dos botões é a do layout HID.
  let m = 0;
  P.LAYOUT_HID[0].forEach((bit, i) => {
    if (bit >= 0 && p.buttons[bit] && p.buttons[bit].pressed) m |= 1 << i;
  });
  return (m | (O.mascaraDoGamepad({ buttons: [], axes: p.axes.slice(0, 2) }) & 0xf)) >>> 0;
}

function lacoGamepad() {
  if (opcoes.fonte === "gamepad" && !demo) {
    const p = escolherPad();
    if (p) {
      if ($("estado").dataset.pad !== p.id) {
        $("estado").dataset.pad = p.id;
        estado(`Controle: ${p.id}`);
      }
      novaMascara(mascaraDoPad(p), p.timestamp || performance.now());
    }
  }
  requestAnimationFrame(lacoGamepad);
}

// ------------------------------------------------------------- WebHID --

async function abrirHid(d) {
  if (disp) return;
  try {
    if (!d.opened) await d.open();
    disp = d;
    try {
      const ler = async (id, tam) => P.bytesDoRelatorio(await d.receiveFeatureReport(id), id, tam);
      const info = P.decodificarInfo(await ler(P.ID.info, P.TAM.info));
      const perfil = P.decodificarPerfil(await ler(P.ID.perfil + info.global.ativo, P.TAM.perfil), info.global.ativo);
      hid = { layout: info.global.layout_hid, dpad: perfil.dpad };
      estado(`Conectado a ${d.productName} (firmware ${info.versao}), modo HID.`);
    } catch (e) {
      hid = { layout: 0, dpad: 0 };
      estado(`Conectado a ${d.productName}, sem ler a configuração (${e.message}): usando o layout HID padrão.`);
    }
    d.addEventListener("inputreport", aoRelatorio);
  } catch (e) {
    disp = null;
    estado(`Não conectou: ${e.message}`);
  }
  aplicarOpcoes();
}

function aoRelatorio(e) {
  if (e.reportId !== P.ID.gamepad || opcoes.fonte !== "webhid") return;
  try {
    const b = new Uint8Array(e.data.buffer, e.data.byteOffset, e.data.byteLength);
    novaMascara(P.decodificarGamepad(b, hid.layout, hid.dpad), e.timeStamp);
  } catch { /* relatório de outro tamanho: ignora */ }
}

async function conectarHid() {
  try {
    const [d] = await navigator.hid.requestDevice({ filters: FILTROS });
    if (d) await abrirHid(d);
  } catch (e) {
    estado(`Não conectou: ${e.message}`);
  }
}

// ------------------------------------------------------------- Serial --

async function abrirSerial(p) {
  if (porta) return;
  const ler = O.criarLeitorSerial();
  try {
    await p.open({ baudRate: O.SERIAL_BAUD });
    porta = p;
    estado(`Porta serial aberta a ${O.SERIAL_BAUD} baud. Aperte um botão.`);
    aplicarOpcoes();
    while (porta && p.readable) {
      leitura = p.readable.getReader();
      try {
        for (;;) {
          const { value, done } = await leitura.read();
          if (done) break;
          const agora = performance.now();
          for (const m of ler(value)) if (opcoes.fonte === "serial") novaMascara(m & MASCARA_UART, agora);
        }
      } finally {
        leitura.releaseLock();
        leitura = null;
      }
    }
  } catch (e) {
    estado(`Porta serial: ${e.message}`);
  }
  porta = null;
  aplicarOpcoes();
}

async function conectarSerial() {
  try {
    abrirSerial(await navigator.serial.requestPort());
  } catch (e) {
    estado(`Nenhuma porta escolhida (${e.message}).`);
  }
}

// ------------------------------------------------------- demonstração --

// 236+B3, 66 e um plink: para ajustar a cena do OBS sem o controle.
const ROTEIRO = [[2, 80], [2 | 8, 50], [8, 40], [8 | 64, 120], [0, 400], [8, 60], [0, 60], [8, 300], [0, 400],
  [16, 30], [16 | 32, 100], [0, 600]];

function demonstrar() {
  if (demo) {
    clearTimeout(demo);
    demo = 0;
    novaMascara(0);
    $("demo").textContent = "Demonstração";
    return;
  }
  $("demo").textContent = "Parar demonstração";
  let i = 0;
  const passo = () => {
    const [m, ms] = ROTEIRO[i++ % ROTEIRO.length];
    novaMascara(m);
    demo = setTimeout(passo, ms);
  };
  passo();
}

// ------------------------------------------------------------- início --

function conectar() {
  if (opcoes.fonte === "webhid") conectarHid();
  else if (opcoes.fonte === "serial") conectarSerial();
  else {
    const p = escolherPad();
    estado(p ? `Controle: ${p.id}` : "Nenhum controle ainda: aperte um botão dele com esta página aberta.");
  }
}

function avisoApi() {
  const falta = (opcoes.fonte === "webhid" && !("hid" in navigator)) ? "Este navegador não tem WebHID: use o Chrome ou o Edge do computador, ou a fonte Gamepad API."
    : (opcoes.fonte === "serial" && !("serial" in navigator)) ? "Este navegador não tem Web Serial: use o Chrome, o Edge ou o Firefox 151+."
      : "";
  $("sem-api").textContent = falta;
  $("sem-api").hidden = !falta;
  $("conectar").disabled = Boolean(falta);
}

preencher();
aplicarOpcoes();
avisoApi();
for (const r of document.querySelectorAll('input[name="fonte"]')) {
  r.addEventListener("change", () => {
    opcoes.fonte = r.value;
    avisoApi();
    aplicarOpcoes();
  });
}
$("layout").addEventListener("change", () => { opcoes.layout = $("layout").value; aplicarOpcoes(); });
$("fundo").addEventListener("change", () => { opcoes.fundo = $("fundo").value; aplicarOpcoes(); });
$("alavanca").addEventListener("change", () => { opcoes.alavanca = $("alavanca").checked; aplicarOpcoes(); });
$("mostrar-historico").addEventListener("change", () => {
  opcoes.historico = $("mostrar-historico").checked;
  $("historico").textContent = opcoes.historico ? historico.linha(40) : "";
  aplicarOpcoes();
});
$("conectar").addEventListener("click", conectar);
$("conectar-limpo").addEventListener("click", conectar);
$("demo").addEventListener("click", demonstrar);
$("copiar").addEventListener("click", async () => {
  try {
    await navigator.clipboard.writeText($("url").value);
    $("msg-copiar").textContent = "Endereço copiado.";
  } catch {
    $("url").select();
    $("msg-copiar").textContent = "Selecionado: copie com Ctrl+C.";
  }
});
window.addEventListener("gamepadconnected", (e) => { if (/303a|1209/i.test(e.gamepad.id)) padEscolhido = e.gamepad.index; });

// Reabre sozinho o que o usuário já permitiu (WebHID e Serial).
if ("hid" in navigator) {
  navigator.hid.addEventListener("disconnect", (e) => {
    if (e.device !== disp) return;
    disp.removeEventListener("inputreport", aoRelatorio);
    disp = null;
    novaMascara(0);
    estado("Controle desconectado; ele volta sozinho ao ser ligado.");
    aplicarOpcoes();
  });
  navigator.hid.addEventListener("connect", (e) => {
    if (opcoes.fonte === "webhid" && !disp && VIDS.includes(e.device.vendorId)) abrirHid(e.device);
  });
  if (opcoes.fonte === "webhid") {
    navigator.hid.getDevices().then((l) => {
      const d = l.find((x) => VIDS.includes(x.vendorId));
      if (d) abrirHid(d);
    });
  }
}
if ("serial" in navigator && opcoes.fonte === "serial") {
  navigator.serial.getPorts().then((l) => { if (l.length === 1) abrirSerial(l[0]); });
}
requestAnimationFrame(lacoGamepad);
