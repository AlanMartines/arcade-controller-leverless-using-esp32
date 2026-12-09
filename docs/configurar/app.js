// Configuração do controle por WebHID. Protocolo (firmware/src/usb_saida.cpp):
//   relatório de característica 2: info  [protocolo][versão x3][modo][trava][ativo][nº perfis][giro]
//     protocolo 2 (firmware 2.1+) tem o giro; o 1 (firmware 2.0) não tem: o campo some
//   3..6: perfis 1..4                     [socd][dpad][remap x17]
//   7: comando                            1 salvar, 2 salvar e reiniciar, 3 fábrica e reiniciar

const VID_ESPRESSIF = 0x303a;
const PAGINA_CONFIG = 0xff00;
const ID_INFO = 2;
const ID_PERFIL = 3;
const ID_COMANDO = 7;
const TAM_INFO = 9;
const N_BOTOES = 17;
const TAM_PERFIL = 2 + N_BOTOES;
const PROTOCOLOS = [1, 2];
const SEM_BOTAO = 0xff;

const NOMES = [
  "↑ Cima", "↓ Baixo", "← Esquerda", "→ Direita", "B1", "B2", "B3", "B4",
  "L1", "R1", "L2", "R2", "S1 (Select)", "S2 (Start)", "L3", "R3", "A1 (Home)",
];

const $ = (id) => document.getElementById(id);
let disp = null;
let cfg = null; // { protocolo, modo, trava, ativo, rotacao, nPerfis, versao, perfis: [{socd, dpad, remap[]}] }
let modoOriginal = null;

function mensagem(texto, erro = false) {
  $("mensagem").textContent = texto;
  $("mensagem").classList.toggle("aviso", erro);
}

// O Chrome devolve o ID do relatório como primeiro byte quando o
// dispositivo usa IDs; aceita os dois formatos.
function bytesDe(view, id, tamanho) {
  const b = new Uint8Array(view.buffer, view.byteOffset, view.byteLength);
  return b.length > tamanho && b[0] === id ? b.slice(1, 1 + tamanho) : b.slice(0, tamanho);
}

async function lerTudo() {
  const info = bytesDe(await disp.receiveFeatureReport(ID_INFO), ID_INFO, TAM_INFO);
  if (!PROTOCOLOS.includes(info[0])) throw new Error(`protocolo ${info[0]} desconhecido; atualize a página ou o firmware`);
  const perfis = [];
  for (let i = 0; i < info[7]; i++) {
    const p = bytesDe(await disp.receiveFeatureReport(ID_PERFIL + i), ID_PERFIL + i, TAM_PERFIL);
    perfis.push({ socd: p[0], dpad: p[1], remap: Array.from(p.slice(2, 2 + N_BOTOES)) });
  }
  cfg = {
    protocolo: info[0], versao: `${info[1]}.${info[2]}.${info[3]}`,
    modo: info[4], trava: info[5] === 1, ativo: info[6], nPerfis: info[7],
    rotacao: info[0] >= 2 ? info[8] : 0, perfis,
  };
  modoOriginal = cfg.modo;
}

async function gravarTudo(comando) {
  for (let i = 0; i < cfg.nPerfis; i++) {
    const p = cfg.perfis[i];
    await disp.sendFeatureReport(ID_PERFIL + i, new Uint8Array([p.socd, p.dpad, ...p.remap]));
  }
  const info = new Uint8Array(cfg.protocolo >= 2 ? TAM_INFO : 8);
  info.set([cfg.protocolo, 0, 0, 0, cfg.modo, cfg.trava ? 1 : 0, cfg.ativo, cfg.nPerfis]);
  if (cfg.protocolo >= 2) info[8] = cfg.rotacao;
  await disp.sendFeatureReport(ID_INFO, info);
  await disp.sendFeatureReport(ID_COMANDO, new Uint8Array([comando]));
}

// ------------------------------------------------------------------ tela --

function opcoesPerfis(select) {
  select.replaceChildren(...cfg.perfis.map((_, i) => new Option(`Perfil ${i + 1}`, String(i))));
}

function montarRemap() {
  const corpo = $("remap");
  corpo.replaceChildren();
  NOMES.forEach((nome, i) => {
    const tr = document.createElement("tr");
    const th = document.createElement("th");
    th.textContent = nome;
    const td = document.createElement("td");
    const sel = document.createElement("select");
    sel.dataset.botao = String(i);
    sel.setAttribute("aria-label", `${nome} envia`);
    NOMES.forEach((n, j) => sel.add(new Option(n, String(j))));
    sel.add(new Option("Desligado", String(SEM_BOTAO)));
    sel.addEventListener("change", () => {
      perfilEditado().remap[i] = Number(sel.value);
    });
    td.append(sel);
    tr.append(th, td);
    corpo.append(tr);
  });
}

function perfilEditado() {
  return cfg.perfis[Number($("editar").value)];
}

function mostrarPerfil() {
  const p = perfilEditado();
  $("socd").value = String(p.socd);
  $("dpad").value = String(p.dpad);
  for (const sel of $("remap").querySelectorAll("select")) {
    sel.value = String(p.remap[Number(sel.dataset.botao)]);
  }
}

function mostrar() {
  $("modo").value = String(cfg.modo);
  $("trava").checked = cfg.trava;
  $("campo-rotacao").hidden = cfg.protocolo < 2; // firmware 2.0 não tem o giro
  $("rotacao").value = String(cfg.rotacao);
  opcoesPerfis($("ativo"));
  opcoesPerfis($("editar"));
  $("ativo").value = String(cfg.ativo);
  $("editar").value = String(cfg.ativo);
  mostrarPerfil();
  $("config").hidden = false;
}

// ---------------------------------------------------------------- ações --

async function conectar() {
  try {
    const [d] = await navigator.hid.requestDevice({
      filters: [{ vendorId: VID_ESPRESSIF, usagePage: PAGINA_CONFIG }],
    });
    if (!d) return;
    disp = d;
    if (!disp.opened) await disp.open();
    await lerTudo();
    $("estado").textContent = `Conectado: ${disp.productName} · firmware ${cfg.versao}`;
    mostrar();
    mensagem("");
  } catch (e) {
    $("estado").textContent = `Não conectou: ${e.message}`;
    if (/Linux/.test(navigator.userAgent) && !/Android/.test(navigator.userAgent)) {
      $("linux").open = true;  // causa mais comum no Linux: falta a regra udev
    }
  }
}

async function salvar(ev) {
  ev.preventDefault();
  if (!disp) return;
  const reiniciar = cfg.modo !== modoOriginal;
  try {
    await gravarTudo(reiniciar ? 2 : 1);
    if (reiniciar) {
      mensagem("Salvo. O controle está reiniciando no modo novo; esta página perde a conexão.");
      $("estado").textContent = "Desconectado";
      disp = null;
    } else {
      mensagem("Salvo no controle.");
    }
  } catch (e) {
    mensagem(`Erro ao salvar: ${e.message}`, true);
  }
}

async function fabrica() {
  if (!disp || !confirm("Voltar tudo ao padrão de fábrica? Perfis e remapeamentos serão apagados.")) return;
  try {
    await disp.sendFeatureReport(ID_COMANDO, new Uint8Array([3]));
    mensagem("Padrão de fábrica aplicado. O controle está reiniciando.");
    disp = null;
  } catch (e) {
    mensagem(`Erro: ${e.message}`, true);
  }
}

function exportar() {
  const { modo, trava, ativo, rotacao, perfis } = cfg;
  const blob = new Blob([JSON.stringify({ formato: "leverless-config", versao: 2, modo, trava, ativo, rotacao, perfis }, null, 2)],
    { type: "application/json" });
  const a = document.createElement("a");
  a.href = URL.createObjectURL(blob);
  a.download = "leverless-config.json";
  a.click();
  URL.revokeObjectURL(a.href);
}

function valido(j) {
  const byte = (v, max) => Number.isInteger(v) && v >= 0 && v <= max;
  return j && j.formato === "leverless-config" && byte(j.modo, 2) && typeof j.trava === "boolean" &&
    (j.rotacao === undefined || byte(j.rotacao, 3)) &&
    Array.isArray(j.perfis) && j.perfis.length === cfg.nPerfis && byte(j.ativo, cfg.nPerfis - 1) &&
    j.perfis.every((p) => byte(p.socd, 4) && byte(p.dpad, 2) && Array.isArray(p.remap) &&
      p.remap.length === N_BOTOES && p.remap.every((r) => r === SEM_BOTAO || byte(r, N_BOTOES - 1)));
}

async function importar(ev) {
  const arq = ev.target.files[0];
  ev.target.value = "";
  if (!arq || !cfg) return;
  try {
    const j = JSON.parse(await arq.text());
    if (!valido(j)) throw new Error("arquivo não é um backup válido deste controle");
    Object.assign(cfg, { modo: j.modo, trava: j.trava, ativo: j.ativo, rotacao: j.rotacao ?? 0, perfis: j.perfis });
    mostrar();
    mensagem("Backup carregado. Confira e clique em Salvar no controle.");
  } catch (e) {
    mensagem(`Erro ao importar: ${e.message}`, true);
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
    const partes = [document.createTextNode(`${p.id}: `)];
    p.buttons.forEach((b, i) => {
      if (b.pressed) {
        const s = document.createElement("span");
        s.className = "on";
        s.textContent = `botão ${i}`;
        partes.push(s, document.createTextNode(" "));
      }
    });
    p.axes.forEach((v, i) => {
      if (Math.abs(v) > 0.5 && Math.abs(v) <= 1) partes.push(document.createTextNode(`eixo ${i}=${v.toFixed(1)} `));
    });
    alvo.replaceChildren(...partes);
  }
  requestAnimationFrame(testar);
}

// ---------------------------------------------------------------- início --

if (!("hid" in navigator)) {
  $("sem-webhid").hidden = false;
  $("conectar").disabled = true;
} else {
  navigator.hid.addEventListener("disconnect", (e) => {
    if (e.device === disp) {
      disp = null;
      $("estado").textContent = "Desconectado";
    }
  });
}

montarRemap();
$("conectar").addEventListener("click", conectar);
$("config").addEventListener("submit", salvar);
$("fabrica").addEventListener("click", fabrica);
$("exportar").addEventListener("click", exportar);
$("importar").addEventListener("change", importar);
$("editar").addEventListener("change", mostrarPerfil);
$("modo").addEventListener("change", () => { cfg.modo = Number($("modo").value); });
$("ativo").addEventListener("change", () => { cfg.ativo = Number($("ativo").value); });
$("trava").addEventListener("change", () => { cfg.trava = $("trava").checked; });
$("rotacao").addEventListener("change", () => { cfg.rotacao = Number($("rotacao").value); });
$("socd").addEventListener("change", () => { perfilEditado().socd = Number($("socd").value); });
$("dpad").addEventListener("change", () => { perfilEditado().dpad = Number($("dpad").value); });
$("identidade").addEventListener("click", () => {
  perfilEditado().remap = Array.from({ length: N_BOTOES }, (_, i) => i);
  mostrarPerfil();
});
requestAnimationFrame(testar);
