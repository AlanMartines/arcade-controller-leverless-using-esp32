// ARQUIVO GERADO por firmware/tools/gerar_pagina.py a partir de
// firmware/web/protocolo.js: edite lá e gere de novo.
// Protocolo 3 do configurador (WebHID) e formato 3 da configuração, comum
// às duas páginas: a do modo Wi-Fi (firmware/web, embutida no firmware) e a
// do GitHub Pages (docs/configurar). FONTE ÚNICA: firmware/web/protocolo.js.
// firmware/tools/gerar_pagina.py embute este arquivo e copia para
// docs/configurar/protocolo.js; nunca edite a cópia.
//
// Especificação: firmware/lib/core/src/feature.h e config.h. Vetores fixos,
// conferidos também pelo C++: firmware/test/vetores/protocolo3.json
// (cd firmware/web && node --test).
//
// A configuração em JS usa as mesmas chaves do backup JSON do firmware:
// { modo, trava, ativo, orientacao, debounce_us, debounce_confirma,
//   layout_hid, oled_contraste, oled_apagar_min, oled_layout, xinput_subtipo,
//   perfis: [{ socd, dpad, quatro_direcoes, remap[17] }] x4 }

export const PROTOCOLO = 3;
export const FORMATO = 3;
export const N_BOTOES = 17;
export const N_PERFIS = 4;
export const SEM_BOTAO = 0xff;
export const ID = { info: 2, perfil: 3, comando: 7, estatisticas: 8 };
export const TAM = { info: 24, perfil: 20, comando: 4, estatisticas: 56, config: 93, configV2: 81, configV1: 80 };
const GLOBAL = 13;
const PERFIL_V2 = 19;
export const CMD = { aplicar: 1, salvarReiniciar: 2, fabrica: 3, gravador: 4, medirLiga: 5, medirDesliga: 6, zerar: 7 };
export const SIT = {
  ocioso: 0, aceito: 1, travado: 2, aguardando: 3, expirou: 4,
  desconhecido: 5, magico: 6, invalido: 7, executado: 8,
};
// Bits do byte de estado da info (17) e das estatísticas (1).
export const ESTADO = { somenteLeitura: 1, modoSeguro: 2, tela: 4, bypass: 8, medindo: 16 };
export const ESTAT = { medindo: 1, modoSeguro: 2, latenciaValida: 4 };
// Avisos de conformidade (bit 0, 1, 2).
export const AVISOS = ["DIRECAO_DUPLICADA", "ATAQUE_DUPLICADO", "DIRECAO_E_ALAVANCA"];
// Nomes na ordem dos bits de lib/core/src/buttons.h.
export const BOTOES = ["UP", "DOWN", "LEFT", "RIGHT", "B1", "B2", "B3", "B4", "L1", "R1", "L2", "R2", "S1", "S2", "L3", "R3", "A1"];
// Botão HID (0 = botão 1) de cada botão, por layout HID (-1 = direção).
export const LAYOUT_HID = [
  [-1, -1, -1, -1, 1, 2, 0, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12],   // 0 PS3/DInput
  [-1, -1, -1, -1, 0, 1, 3, 4, 6, 7, 8, 9, 10, 11, 13, 14, 12], // 1 Android/Linux
];
const ATAQUES = 0xff0; // B1..R2

// Limites (config.h); a ordem dos campos globais é a do bloco v3, bytes 1..12.
const MAX = { modo: 3, ativo: 3, orientacao: 7, debounce_us: 10000, layout_hid: 1, oled_contraste: 255,
  oled_apagar_min: 120, oled_layout: 2, xinput_subtipo: 1 };

export function perfilPadrao() {
  return { socd: 1, dpad: 0, quatro_direcoes: false, remap: Array.from({ length: N_BOTOES }, (_, i) => i) };
}

export function configPadrao() {
  return {
    modo: 0, trava: false, ativo: 0, orientacao: 0, debounce_us: 3000, debounce_confirma: false,
    layout_hid: 0, oled_contraste: 0x8f, oled_apagar_min: 10, oled_layout: 0, xinput_subtipo: 0,
    perfis: Array.from({ length: N_PERFIS }, perfilPadrao),
  };
}

const inteiro = (v, max) => Number.isInteger(v) && v >= 0 && v <= max;

export function perfilValido(p) {
  return !!p && inteiro(p.socd, 4) && inteiro(p.dpad, 2) && typeof p.quatro_direcoes === "boolean" &&
    Array.isArray(p.remap) && p.remap.length === N_BOTOES &&
    p.remap.every((r) => r === SEM_BOTAO || inteiro(r, N_BOTOES - 1));
}

export function configValida(c) {
  return !!c && Object.entries(MAX).every(([k, m]) => inteiro(c[k], m)) &&
    typeof c.trava === "boolean" && typeof c.debounce_confirma === "boolean" &&
    Array.isArray(c.perfis) && c.perfis.length === N_PERFIS && c.perfis.every(perfilValido);
}

function erro(msg, extra) {
  return Object.assign(new Error(msg), extra);
}

// ---------------------------------------------------------------- perfil --

export function codificarPerfil(p) {
  return Uint8Array.from([p.socd, p.dpad, ...p.remap, p.quatro_direcoes ? 1 : 0]);
}

// 20 bytes (protocolo 3/formato 3) ou 19 (formato 1/2, sem as 4 direções).
export function decodificarPerfil(b) {
  if (b.length !== TAM.perfil && b.length !== PERFIL_V2) throw erro("perfil com tamanho errado");
  if (b.length === TAM.perfil && b[19] > 1) throw erro("perfil inválido");
  const p = { socd: b[0], dpad: b[1], quatro_direcoes: b.length === TAM.perfil && b[19] === 1,
    remap: Array.from(b.subarray(2, 2 + N_BOTOES)) };
  if (!perfilValido(p)) throw erro("perfil inválido");
  return p;
}

// ---------------------------------------------------------------- config --

export function codificarConfig(c) {
  const b = new Uint8Array(TAM.config);
  b.set([FORMATO, c.modo, c.trava ? 1 : 0, c.ativo, c.orientacao, c.debounce_us & 0xff, c.debounce_us >> 8,
    c.debounce_confirma ? 1 : 0, c.layout_hid, c.oled_contraste, c.oled_apagar_min, c.oled_layout, c.xinput_subtipo]);
  c.perfis.forEach((p, i) => b.set(codificarPerfil(p), GLOBAL + i * TAM.perfil));
  return b;
}

// Lê os formatos 1, 2 e 3. Formato mais novo: erro com somenteLeitura = true.
export function decodificarConfig(bytes) {
  const b = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes);
  const v = b[0];
  const formatos = { 3: [TAM.config, GLOBAL, TAM.perfil], 2: [TAM.configV2, 5, PERFIL_V2], 1: [TAM.configV1, 4, PERFIL_V2] };
  if (!formatos[v]) {
    throw v > FORMATO && v !== 0xff
      ? erro("configuração de um firmware mais novo; atualize a página", { somenteLeitura: true })
      : erro("formato de configuração desconhecido");
  }
  const [tam, global, tamPerfil] = formatos[v];
  if (b.length !== tam) throw erro("configuração com tamanho errado");
  if (b[2] > 1 || (v === 3 && b[7] > 1)) throw erro("configuração inválida");
  const c = configPadrao();
  Object.assign(c, { modo: b[1], trava: b[2] === 1, ativo: b[3], orientacao: v >= 2 ? b[4] : 0 });
  if (v === 2 && c.orientacao > 3) throw erro("configuração inválida");
  if (v === 3) {
    Object.assign(c, { debounce_us: b[5] | (b[6] << 8), debounce_confirma: b[7] === 1, layout_hid: b[8],
      oled_contraste: b[9], oled_apagar_min: b[10], oled_layout: b[11], xinput_subtipo: b[12] });
  }
  for (let i = 0; i < N_PERFIS; i++) {
    const o = global + i * tamPerfil;
    c.perfis[i] = decodificarPerfil(b.subarray(o, o + tamPerfil));
  }
  if (!configValida(c)) throw erro("configuração inválida");
  return c;
}

// ------------------------------------------------------ relatório 2: info --

// Para o SET: os bytes 1..3, 7, 17..23 são ignorados pelo firmware; `extra`
// (versao [3], estado, situacao) existe para montar o mesmo que o GET.
export function codificarInfo(c, extra = {}) {
  const b = new Uint8Array(TAM.info);
  b.set([PROTOCOLO, ...(extra.versao || [0, 0, 0]), c.modo, c.trava ? 1 : 0, c.ativo, N_PERFIS, c.orientacao,
    c.debounce_us & 0xff, c.debounce_us >> 8, c.debounce_confirma ? 1 : 0, c.layout_hid, c.oled_contraste,
    c.oled_apagar_min, c.oled_layout, c.xinput_subtipo, extra.estado || 0, extra.situacao || 0, 0,
    ...c.perfis.map(conformidade)]);
  return b;
}

export function decodificarInfo(b) {
  if (b.length < TAM.info) throw erro("info curta");
  if (b[0] !== PROTOCOLO) {
    throw erro(b[0] > PROTOCOLO ? "firmware mais novo que esta página; recarregue (Ctrl+F5)"
      : `firmware antigo (protocolo ${b[0]}); atualize o firmware`, { protocolo: b[0] });
  }
  return {
    versao: `${b[1]}.${b[2]}.${b[3]}`, nPerfis: b[7], estado: b[17], situacao: b[18],
    avisos: Array.from(b.subarray(20, 24)),
    global: { modo: b[4], trava: b[5] === 1, ativo: b[6], orientacao: b[8], debounce_us: b[9] | (b[10] << 8),
      debounce_confirma: b[11] === 1, layout_hid: b[12], oled_contraste: b[13], oled_apagar_min: b[14],
      oled_layout: b[15], xinput_subtipo: b[16] },
  };
}

// --------------------------------------------------- relatório 7: comando --

export function codificarComando(n) {
  return Uint8Array.from([0x4c, 0x56, PROTOCOLO, n]);
}

// Situação do último comando; erro se o mágico ou o protocolo não baterem.
export function decodificarResposta(b) {
  if (b.length < TAM.comando || b[0] !== 0x4c || b[1] !== 0x56 || b[2] !== PROTOCOLO) throw erro("resposta sem o mágico LV3");
  return b[3];
}

// ---------------------------------------------- relatório 8: estatísticas --

export function decodificarEstatisticas(b) {
  if (b.length < TAM.estatisticas || b[0] !== PROTOCOLO) throw erro("estatísticas inválidas");
  const d = new DataView(b.buffer, b.byteOffset, b.byteLength);
  const u16 = (o) => d.getUint16(o, true);
  const u32 = (o) => d.getUint32(o, true);
  const hist = (o) => ({ p50: u16(o), p99: u16(o + 2), max: u16(o + 4), n: u32(o + 6) });
  return {
    estado: b[1], voltas_s: u32(2), laco: hist(6), aperto: hist(16), soltura: hist(26), heap_min: u32(36),
    pilha_min: [40, 42, 44, 46].map(u16), ligado_s: u32(48), rejeitados: u16(52),
  };
}

// ------------------------------------------------------------ conformidade --

// Mesma regra de lib/core/src/conformity.cpp: bit 0 = duas entradas físicas
// no mesmo direcional, bit 1 = no mesmo ataque (B1..R2).
export function conformidade(p) {
  let visto = 0;
  let dois = 0;
  for (const t of p.remap) {
    if (t >= N_BOTOES) continue;
    if (visto & (1 << t)) dois |= 1 << t;
    visto |= 1 << t;
  }
  return (dois & 0xf ? 1 : 0) | (dois & ATAQUES ? 2 : 0);
}

export const nomesAvisos = (flags) => AVISOS.filter((_, i) => flags & (1 << i));

// ----------------------------------------------------------------- backup --

export const paraHex = (b) => Array.from(b, (x) => x.toString(16).padStart(2, "0")).join("");

export function deHex(s) {
  if (typeof s !== "string" || !/^([0-9a-f]{2})*$/i.test(s)) throw erro("hexadecimal inválido");
  return Uint8Array.from(s.match(/../g) || [], (h) => parseInt(h, 16));
}

// Mesmo JSON de GET /api/backup.json (formatBackupJson no firmware).
export function gerarBackup(c, versao) {
  const { perfis, ...g } = c;
  return JSON.stringify({ formato: FORMATO, versao, blob: paraHex(codificarConfig(c)),
    config: { ...g, perfis } }, null, 1);
}

// Aceita o backup novo ({"blob": "03..."}, do firmware ou das páginas) e o
// antigo das páginas 2.x ({"formato": "leverless-config", ...}).
export function lerBackup(texto) {
  let j;
  try {
    j = JSON.parse(texto);
  } catch {
    throw erro("o texto não é JSON");
  }
  if (j && typeof j.blob === "string") return decodificarConfig(deHex(j.blob));
  if (j && j.formato === "leverless-config") {
    const c = configPadrao();
    Object.assign(c, { modo: j.modo, trava: j.trava, ativo: j.ativo, orientacao: j.rotacao ?? 0 });
    c.perfis = Array.isArray(j.perfis) ? j.perfis.map((p) => ({ ...p, quatro_direcoes: false })) : null;
    if (!configValida(c) || c.modo > 2 || c.orientacao > 3) throw erro("backup inválido");
    return c;
  }
  throw erro("não é um backup deste controle");
}

// ----------------------------------------------------------------- WebHID --

// O Chrome pode devolver o ID do relatório no primeiro byte; aceita os dois.
export function bytesDoRelatorio(view, id, tam) {
  const b = new Uint8Array(view.buffer, view.byteOffset, view.byteLength);
  return b.length > tam && b[0] === id ? b.slice(1, 1 + tam) : b.slice(0, tam);
}

export const copiarConfig = (c) => JSON.parse(JSON.stringify(c));
