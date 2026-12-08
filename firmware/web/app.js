// Página do modo configuração por Wi-Fi, servida pelo próprio controle
// (firmware/src/web_mode.cpp). API na mesma origem:
//   GET  /api/info, /api/estado (JSON), /api/config (binário, formato v1)
//   POST /api/config, /api/senha, /api/zerar, /api/sair, /api/fabrica, /api/firmware
// Os POST levam o cabeçalho X-Leverless: 1 (o firmware recusa sem ele).
//
// Formato v1 (firmware/lib/core/src/config.h):
//   [versão=1][modo][trava][perfil ativo] + 4 × ([socd][dpad][remap × 17])

const N_BOTOES = 17;
const N_PERFIS = 4;
const TAM_PERFIL = 2 + N_BOTOES;
const TAM_CONFIG = 4 + N_PERFIS * TAM_PERFIL;
const FORMATO = 1;
const SEM_BOTAO = 0xff;
const INTERVALO_MS = 60; // telemetria ~16 vezes por segundo

// Índice = bit de firmware/lib/core/src/buttons.h.
const NOMES = [
  "↑ Cima", "↓ Baixo", "← Esquerda", "→ Direita", "B1", "B2", "B3", "B4",
  "L1", "R1", "L2", "R2", "S1 (Select)", "S2 (Start)", "L3", "R3", "A1 (Home)",
];
const CURTOS = ["↑", "↓", "←", "→", "B1", "B2", "B3", "B4", "L1", "R1", "L2", "R2", "S1", "S2", "L3", "R3", "A1"];
// Layout padrão do case (case/gerar_case.py, mm, y para cima): [x, y, diâmetro].
const LAYOUT = [
  [73, -64.5, 30], [29, 0, 24], [0, 0, 24], [55.5, -11.5, 24],
  [85, -31, 24], [111.5, -19.5, 24], [90.5, 0, 24], [117, 11.5, 24],
  [175, 11.5, 24], [146, 11.5, 24], [169.5, -19.5, 24], [140.5, -19.5, 24],
  [40, 48, 24], [72, 48, 24], [136, 48, 24], [168, 48, 24], [104, 48, 24],
];

const $ = (id) => document.getElementById(id);
let cfg = null; // { modo, trava, ativo, perfis: [{ socd, dpad, remap[] }] }
let falhas = 0;
let circulos = [];
let linhas = [];

function mensagem(id, texto, erro = false) {
  $(id).textContent = texto;
  $(id).classList.toggle("aviso", erro);
}

async function post(caminho, corpo, tipo = "application/octet-stream") {
  const r = await fetch(caminho, { method: "POST", headers: { "X-Leverless": "1", "Content-Type": tipo }, body: corpo });
  if (!r.ok) throw new Error((await r.text()) || `erro ${r.status}`);
}

// ------------------------------------------------------------- formato --

function decodificar(buf) {
  const b = new Uint8Array(buf);
  if (b.length !== TAM_CONFIG || b[0] !== FORMATO) throw new Error("formato de configuração desconhecido; atualize o firmware");
  const perfis = [];
  for (let i = 0; i < N_PERFIS; i++) {
    const o = 4 + i * TAM_PERFIL;
    perfis.push({ socd: b[o], dpad: b[o + 1], remap: Array.from(b.slice(o + 2, o + TAM_PERFIL)) });
  }
  return { modo: b[1], trava: b[2] === 1, ativo: b[3], perfis };
}

function codificar(c) {
  const b = new Uint8Array(TAM_CONFIG);
  b.set([FORMATO, c.modo, c.trava ? 1 : 0, c.ativo]);
  c.perfis.forEach((p, i) => b.set([p.socd, p.dpad, ...p.remap], 4 + i * TAM_PERFIL));
  return b;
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
    const t = document.createElementNS(ns, "text");
    t.setAttribute("x", x);
    t.setAttribute("y", -y);
    t.textContent = CURTOS[i];
    g.append(c, t);
    svg.append(g);
    return c;
  });
}

function montarContadores(gpio) {
  linhas = NOMES.map((nome, i) => {
    const tr = document.createElement("tr");
    const celulas = [nome, gpio[i] >= 0 ? `IO${gpio[i]}` : "–", "0", "0"].map((v) => {
      const td = document.createElement("td");
      td.textContent = v;
      return td;
    });
    tr.append(...celulas);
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
  $("temp").textContent = e.temp_c === null ? "–" : `${e.temp_c.toLocaleString("pt-BR", { minimumFractionDigits: 1, maximumFractionDigits: 1 })} °C`;
  $("voltas").textContent = e.voltas_s ? e.voltas_s.toLocaleString("pt-BR") : "–";
  $("intervalo").textContent = e.maior_intervalo_us ? `${e.maior_intervalo_us.toLocaleString("pt-BR")} µs` : "–";
  $("clientes").textContent = String(e.clientes);
  linhas.forEach((tr, i) => {
    const ap = e.apertos[i];
    const rp = e.repiques[i];
    tr.cells[2].textContent = ap.toLocaleString("pt-BR");
    tr.cells[3].textContent = rp.toLocaleString("pt-BR");
    tr.classList.toggle("ruim", rp >= 5 && rp > ap * 0.2); // mais de 1 repique a cada 5 apertos
  });
}

async function acompanhar() {
  try {
    const r = await fetch("/api/estado", { cache: "no-store" });
    if (!r.ok) throw new Error(`erro ${r.status}`);
    mostrarEstado(await r.json());
    if (falhas) mensagem("conexao", "Conectado.");
    falhas = 0;
  } catch {
    falhas++;
    if (falhas === 3) mensagem("conexao", "Sem resposta do controle. Ele ainda está ligado e você está na rede dele?", true);
  }
  setTimeout(acompanhar, falhas ? 1000 : INTERVALO_MS);
}

// ------------------------------------------------------- configuração --

function opcoesPerfis(select) {
  select.replaceChildren(...cfg.perfis.map((_, i) => new Option(`Perfil ${i + 1}`, String(i))));
}

function perfilEditado() {
  return cfg.perfis[Number($("editar").value)];
}

function montarRemap() {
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
    sel.addEventListener("change", () => { perfilEditado().remap[i] = Number(sel.value); });
    td.append(sel);
    tr.append(th, td);
    $("remap").append(tr);
  });
}

function mostrarPerfil() {
  const p = perfilEditado();
  $("socd").value = String(p.socd);
  $("dpad").value = String(p.dpad);
  for (const sel of $("remap").querySelectorAll("select")) sel.value = String(p.remap[Number(sel.dataset.botao)]);
}

function mostrarConfig() {
  $("modo").value = String(cfg.modo);
  $("trava").checked = cfg.trava;
  opcoesPerfis($("ativo"));
  opcoesPerfis($("editar"));
  $("ativo").value = String(cfg.ativo);
  $("editar").value = String(cfg.ativo);
  mostrarPerfil();
  $("config").hidden = false;
}

async function salvar(ev) {
  ev.preventDefault();
  try {
    await post("/api/config", codificar(cfg));
    mensagem("msg-config", "Salvo no controle. O modo USB novo vale ao sair deste modo.");
  } catch (e) {
    mensagem("msg-config", `Erro ao salvar: ${e.message}`, true);
  }
}

function exportar() {
  const { modo, trava, ativo, perfis } = cfg;
  const blob = new Blob([JSON.stringify({ formato: "leverless-config", versao: 1, modo, trava, ativo, perfis }, null, 2)],
    { type: "application/json" });
  const a = document.createElement("a");
  a.href = URL.createObjectURL(blob);
  a.download = "leverless-config.json";
  a.click();
  URL.revokeObjectURL(a.href);
}

// Mesmo arquivo de backup da página de configuração por WebHID.
function backupValido(j) {
  const byte = (v, max) => Number.isInteger(v) && v >= 0 && v <= max;
  return j && j.formato === "leverless-config" && byte(j.modo, 2) && typeof j.trava === "boolean" &&
    Array.isArray(j.perfis) && j.perfis.length === N_PERFIS && byte(j.ativo, N_PERFIS - 1) &&
    j.perfis.every((p) => byte(p.socd, 4) && byte(p.dpad, 2) && Array.isArray(p.remap) &&
      p.remap.length === N_BOTOES && p.remap.every((r) => r === SEM_BOTAO || byte(r, N_BOTOES - 1)));
}

async function importar(ev) {
  const arq = ev.target.files[0];
  ev.target.value = "";
  if (!arq || !cfg) return;
  try {
    const j = JSON.parse(await arq.text());
    if (!backupValido(j)) throw new Error("arquivo não é um backup válido deste controle");
    Object.assign(cfg, { modo: j.modo, trava: j.trava, ativo: j.ativo, perfis: j.perfis });
    mostrarConfig();
    mensagem("msg-config", "Backup carregado. Confira e clique em Salvar no controle.");
  } catch (e) {
    mensagem("msg-config", `Erro ao importar: ${e.message}`, true);
  }
}

// ------------------------------------------------------- senha e saída --

async function trocarSenha(ev) {
  ev.preventDefault();
  const s = $("senha").value;
  if (!/^[\x20-\x7e]{8,63}$/.test(s)) {
    mensagem("msg-senha", "Use de 8 a 63 caracteres, sem acento.", true);
    return;
  }
  try {
    await post("/api/senha", s, "text/plain");
    $("senha").value = "";
    mensagem("msg-senha", "Senha trocada. Vale da próxima vez que entrar neste modo.");
  } catch (e) {
    mensagem("msg-senha", `Erro: ${e.message}`, true);
  }
}

async function comando(caminho, aviso) {
  try {
    await post(caminho, "");
    if (aviso) mensagem("conexao", aviso);
  } catch (e) {
    mensagem("conexao", `Erro: ${e.message}`, true);
  }
}

// ----------------------------------------------------------- firmware --

function enviarFirmware(ev) {
  ev.preventDefault();
  const arq = $("arquivo-fw").files[0];
  if (!arq) return;
  if (/merged/i.test(arq.name)) {
    mensagem("msg-fw", "Esse é o binário unificado (merged). Use o arquivo que termina em -app.bin.", true);
    return;
  }
  const x = new XMLHttpRequest();
  x.open("POST", "/api/firmware");
  x.setRequestHeader("X-Leverless", "1");
  x.setRequestHeader("Content-Type", "application/octet-stream");
  $("progresso").hidden = false;
  x.upload.onprogress = (e) => {
    if (e.lengthComputable) $("progresso").value = Math.round((100 * e.loaded) / e.total);
  };
  x.onload = () => {
    if (x.status >= 200 && x.status < 300) {
      mensagem("msg-fw", "Firmware novo gravado. O controle está reiniciando no modo normal.");
    } else {
      mensagem("msg-fw", `Não gravou: ${x.responseText || x.status}`, true);
    }
  };
  x.onerror = () => mensagem("msg-fw", "A conexão caiu durante o envio. O firmware atual continua.", true);
  mensagem("msg-fw", "Enviando… não desligue o controle.");
  x.send(arq);
}

// --------------------------------------------------------------- início --

async function iniciar() {
  montarControle();
  montarRemap();
  try {
    const info = await (await fetch("/api/info", { cache: "no-store" })).json();
    $("rede").textContent = info.rede;
    $("versao").textContent = info.versao;
    $("particao").textContent = info.particao;
    montarContadores(info.gpio);
    cfg = decodificar(await (await fetch("/api/config", { cache: "no-store" })).arrayBuffer());
    mostrarConfig();
    mensagem("conexao", "Conectado.");
  } catch (e) {
    mensagem("conexao", `Não consegui falar com o controle: ${e.message}`, true);
  }
  acompanhar();
}

$("config").addEventListener("submit", salvar);
$("exportar").addEventListener("click", exportar);
$("importar").addEventListener("change", importar);
$("editar").addEventListener("change", mostrarPerfil);
$("modo").addEventListener("change", () => { cfg.modo = Number($("modo").value); });
$("ativo").addEventListener("change", () => { cfg.ativo = Number($("ativo").value); });
$("trava").addEventListener("change", () => { cfg.trava = $("trava").checked; });
$("socd").addEventListener("change", () => { perfilEditado().socd = Number($("socd").value); });
$("dpad").addEventListener("change", () => { perfilEditado().dpad = Number($("dpad").value); });
$("identidade").addEventListener("click", () => {
  perfilEditado().remap = Array.from({ length: N_BOTOES }, (_, i) => i);
  mostrarPerfil();
});
$("form-senha").addEventListener("submit", trocarSenha);
$("form-fw").addEventListener("submit", enviarFirmware);
$("zerar").addEventListener("click", () => comando("/api/zerar"));
$("sair").addEventListener("click", () =>
  comando("/api/sair", "O controle está reiniciando no modo normal. Pode fechar esta página."));
$("fabrica").addEventListener("click", () => {
  if (confirm("Voltar tudo ao padrão de fábrica? Perfis, remapeamentos e a senha da rede serão apagados.")) {
    comando("/api/fabrica", "Padrão de fábrica aplicado. O controle está reiniciando.");
  }
});
iniciar();
