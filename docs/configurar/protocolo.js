// ARQUIVO GERADO por firmware/tools/gerar_pagina.py a partir de
// firmware/web/protocolo.js: edite lá e gere de novo.
// Protocolo 4 do configurador (WebHID) e formato 4 da configuração, comum
// às duas páginas: a do modo Wi-Fi (firmware/web, embutida no firmware) e a
// do GitHub Pages (docs/configurar). FONTE ÚNICA: firmware/web/protocolo.js.
// firmware/tools/gerar_pagina.py embute este arquivo e copia para
// docs/configurar/protocolo.js; nunca edite a cópia.
//
// Especificação: firmware/lib/core/src/feature.h, config.h, conformity.h e
// ruleset.h. Vetores fixos, conferidos também pelo C++:
// firmware/test/vetores/protocolo4.json (cd firmware/web && node --test).
//
// A configuração em JS usa as mesmas chaves do backup JSON do firmware:
// { modo, trava, ativo, orientacao, debounce_us, debounce_confirma,
//   layout_hid, oled_contraste, oled_apagar_min, oled_layout, xinput_subtipo,
//   nome_usb, sem_radio, xinput_completo,
//   perfis: [{ socd, dpad, quatro_direcoes, remap[17], ativado, jogo_alvo,
//              alternar, nome }] x4 }

export const PROTOCOLO = 4;
// Protocolos antigos que a página ainda abre, só para leitura (estado, teste
// dos botões e "Atualizar firmware"): o gravador do site pode servir um build
// de protocolo 3 até a próxima release. firmware/tools/conferir_protocolo.py
// lê esta lista (nome exato) para conferir o .bin servido x a página.
export const PROTOCOLOS_SO_LEITURA = [3];
export const FORMATO = 4;
export const N_BOTOES = 17;
export const N_PERFIS = 4;
export const SEM_BOTAO = 0xff;
export const ID = {
  ps3: 0, gamepad: 1, info: 2, perfil: 3, comando: 7, estatisticas: 8, historico: 9, diagnostico: 10,
  travamento: 11,
};
export const TAM = {
  info: 44, perfil: 38, perfilV3: 20, perfilV2: 19, comando: 4, estatisticas: 63, historico: 63,
  diagnostico: 63, travamento: 58, gamepad: 11, config: 186, configV3: 93, configV2: 81, configV1: 80,
  nomePerfil: 12, nomeUsb: 20, historicoEntradas: 10, build: 24,
};
const GLOBAL = 34;
const GLOBAL_V3 = 13;
export const CMD = {
  aplicar: 1, salvarReiniciar: 2, fabrica: 3, gravador: 4, medirLiga: 5, medirDesliga: 6, zerar: 7,
  testePollingLiga: 8, testePollingDesliga: 9, autoteste: 10, apagarTravamento: 11,
};
// Comandos que a trava recusa e os que pedem Start segurado no controle.
export const CMD_TRAVADOS = [2, 3, 4, 8, 10, 11];
export const CMD_CONFIRMAR = [3, 4];
export const SIT = {
  ocioso: 0, aceito: 1, travado: 2, aguardando: 3, expirou: 4,
  desconhecido: 5, magico: 6, invalido: 7, executado: 8, gravacaoFalhou: 9, desatualizado: 10,
};
// "Aplicar" fica em `aceito` até a gravação adiada terminar (~1,5 s sem
// entrada); o 11 espera os botões soltos por até 10 s. Prazo das páginas:
export const PRAZO_GRAVAR_MS = 12000;
// Bits do byte de estado da info (17).
export const ESTADO = {
  somenteLeitura: 1, modoSeguro: 2, tela: 4, bypass: 8, medindo: 16, travaChave: 32, testePolling: 64,
  configRestaurada: 128,
};
// Bits do byte de estado das estatísticas (1).
export const ESTAT = {
  medindo: 1, modoSeguro: 2, latenciaValida: 4, testePolling: 8, configRestaurada: 16, travamento: 32,
  entradaPresa: 64, pollingValido: 128,
};
// Bits do byte de estado do diagnóstico (relatório 10, byte 1).
export const DIAG = { travamento: 1, configRestaurada: 2, travaChave: 4, semRadio: 8, semCopiaAB: 16 };
// Resultado da última gravação (diagnóstico [19]; JSON gravacao.resultado).
export const GRAVACAO = { nenhuma: 0, pendente: 1, ok: 2, erroNvs: 3, modoSeguro: 4, somenteLeitura: 5 };
// Como a configuração foi carregada no boot (diagnóstico [61]; JSON carga_boot.estado).
export const CARGA = { ok: 0, recuperada: 1, vazia: 2, invalida: 3, maisNova: 4 };
// Byte de opções globais (config byte 13, info byte 19).
export const OPCOES = { semRadio: 1, xinputCompleto: 2 };
// Avisos de conformidade: índice = bit.
export const AVISOS = ["DIRECAO_DUPLICADA", "ATAQUE_DUPLICADO", "DIRECAO_E_ALAVANCA", "MODO_4_DIRECOES",
  "SOCD_FORA_DA_REGRA", "TOGGLE_ATIVO"];
// Modos USB (InputMode). O 10 (XInput composto, build experimental) não
// entra na lista: a página mostra "modo experimental" e não salva por cima.
export const MODOS = ["hid", "xinput", "switch", "teclado", "astro_city_mini", "egret_ii_mini", "neogeo_mini",
  "mega_drive_mini", "pc_engine_mini", "ps_classic"];
export const MODO_MAX = MODOS.length - 1;
export const MODO_COMPOSTO = 10;
export const SOCD = { cima: 0, neutro: 1, ultima: 2, primeira: 3, bypass: 4 };
// Estado do autoteste de curtos (ShortTestState) e motivo da entrada presa.
export const AUTOTESTE = { nunca: 0, rodando: 1, ok: 2, curto: 3, naoTestavel: 4, recusado: 5 };
export const PRESA = { nenhum: 0, desdeBoot: 1, semMudanca: 2 };
// Nomes na ordem dos bits de lib/core/src/buttons.h.
export const BOTOES = ["UP", "DOWN", "LEFT", "RIGHT", "B1", "B2", "B3", "B4", "L1", "R1", "L2", "R2", "S1", "S2", "L3", "R3", "A1"];
// Botão HID (0 = botão 1) de cada botão, por layout HID (-1 = direção).
export const LAYOUT_HID = [
  [-1, -1, -1, -1, 1, 2, 0, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12],   // 0 PS3/DInput
  [-1, -1, -1, -1, 0, 1, 3, 4, 6, 7, 8, 9, 10, 11, 13, 14, 12], // 1 Android/Linux
];
// Modo Teclado: uso HID de cada botão (lib/core/src/keyboard.cpp) e o
// KeyboardEvent.code que o navegador dá para ele.
export const TECLAS_USO = [0x52, 0x51, 0x50, 0x4f, 0xe1, 0x1d, 0xe0, 0xe2, 0x06, 0x2c, 0x19, 0x1b, 0x22, 0x1e, 0x2e, 0x2d, 0x26];
export const TECLAS_CODE = ["ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight", "ShiftLeft", "KeyZ", "ControlLeft",
  "AltLeft", "KeyC", "Space", "KeyV", "KeyX", "Digit5", "Digit1", "Equal", "Minus", "Digit9"];
const DIRECOES = 0xf;
const ATAQUES = 0xff0 | (1 << 14) | (1 << 15); // B1..R2, L3, R3

// Regras de torneio por jogo-alvo: mesma tabela de lib/core/src/ruleset.h e
// docs/regras.json (o teste confere as três). SOCD: valores de SOCD acima.
export const REGRAS = [
  { id: 0, nome: "Livre", socd_permitidos: [0, 1, 2, 3, 4], quatro_direcoes: true, socd_recomendado: 1 },
  { id: 1, nome: "SF6 (CPT 2026)", socd_permitidos: [1], quatro_direcoes: false, socd_recomendado: 1 },
  { id: 2, nome: "Tekken 8 (TWT/EWC 2026)", socd_permitidos: [0], quatro_direcoes: true, socd_recomendado: 0 },
  { id: 3, nome: "2XKO", socd_permitidos: [0, 1], quatro_direcoes: true, socd_recomendado: 1 },
  { id: 4, nome: "Fatal Fury CotW (SWC 2026)", socd_permitidos: [1, 4], quatro_direcoes: false, socd_recomendado: 1 },
  { id: 5, nome: "Outros jogos na EVO", socd_permitidos: [0, 1, 2, 3], quatro_direcoes: true, socd_recomendado: 1 },
  { id: 6, nome: "Outros SNK (SWC 2026)", socd_permitidos: [0, 1, 4], quatro_direcoes: false, socd_recomendado: 1 },
];
export const JOGO_MAX = REGRAS.length - 1;

// Presets por jogo: aplicam jogo-alvo, SOCD recomendado, nome e (opcional)
// a trava num perfil. Nunca usam modo proibido pela regra (teste node).
export const PRESETS = [
  { jogo_alvo: 1, nome: "SF6", socd: 1, quatro_direcoes: false, trava: true },
  { jogo_alvo: 2, nome: "Tekken 8", socd: 0, quatro_direcoes: false, trava: true },
  { jogo_alvo: 3, nome: "2XKO", socd: 1, quatro_direcoes: false, trava: true },
  { jogo_alvo: 4, nome: "Fatal Fury", socd: 1, quatro_direcoes: false, trava: true },
  { jogo_alvo: 5, nome: "EVO", socd: 1, quatro_direcoes: false, trava: true },
  { jogo_alvo: 6, nome: "SNK", socd: 1, quatro_direcoes: false, trava: true },
];

// Limites (config.h); a ordem dos campos globais é a do bloco v3, bytes 1..12.
const MAX = { modo: MODO_MAX, ativo: 3, orientacao: 7, debounce_us: 10000, layout_hid: 1, oled_contraste: 255,
  oled_apagar_min: 120, oled_layout: 2, xinput_subtipo: 1 };
const ALTERNAR_MAX = (1 << N_BOTOES) - 1;

export function perfilPadrao(i = 0) {
  return { socd: 1, dpad: 0, quatro_direcoes: false, remap: Array.from({ length: N_BOTOES }, (_, k) => k),
    ativado: true, jogo_alvo: 0, alternar: 0, nome: `Perfil ${i + 1}` };
}

export function configPadrao() {
  return {
    modo: 0, trava: false, ativo: 0, orientacao: 0, debounce_us: 3000, debounce_confirma: false,
    layout_hid: 0, oled_contraste: 0x8f, oled_apagar_min: 10, oled_layout: 0, xinput_subtipo: 0,
    nome_usb: "", sem_radio: false, xinput_completo: false,
    perfis: Array.from({ length: N_PERFIS }, (_, i) => perfilPadrao(i)),
  };
}

const inteiro = (v, max) => Number.isInteger(v) && v >= 0 && v <= max;
const imprimivel = (s) => /^[\x20-\x7e]*$/.test(s);

// Nome de perfil: 1 a 11 letras ASCII imprimíveis. Nome USB: 0 a 19 (vazio
// = nome padrão do firmware).
export const nomeValido = (s) => typeof s === "string" && s.length >= 1 && s.length < TAM.nomePerfil && imprimivel(s);
export const nomeUsbValido = (s) => typeof s === "string" && s.length < TAM.nomeUsb && imprimivel(s);

export function perfilValido(p) {
  return !!p && inteiro(p.socd, 4) && inteiro(p.dpad, 2) && typeof p.quatro_direcoes === "boolean" &&
    Array.isArray(p.remap) && p.remap.length === N_BOTOES &&
    p.remap.every((r) => r === SEM_BOTAO || inteiro(r, N_BOTOES - 1)) &&
    typeof p.ativado === "boolean" && inteiro(p.jogo_alvo, JOGO_MAX) && inteiro(p.alternar, ALTERNAR_MAX) &&
    nomeValido(p.nome);
}

export function configValida(c) {
  return !!c && Object.entries(MAX).every(([k, m]) => inteiro(c[k], m)) &&
    typeof c.trava === "boolean" && typeof c.debounce_confirma === "boolean" &&
    typeof c.sem_radio === "boolean" && typeof c.xinput_completo === "boolean" && nomeUsbValido(c.nome_usb) &&
    Array.isArray(c.perfis) && c.perfis.length === N_PERFIS && c.perfis.every(perfilValido) &&
    c.perfis[c.ativo].ativado;
}

// Lista de campos inválidos (para marcar com aria-invalid na página):
// "modo", "debounce_us", "nome_usb", "perfis.2.nome", "perfis.1.ativado"...
export function camposInvalidos(c) {
  const ruins = Object.entries(MAX).filter(([k, m]) => !inteiro(c[k], m)).map(([k]) => k);
  if (!nomeUsbValido(c.nome_usb)) ruins.push("nome_usb");
  c.perfis.forEach((p, i) => {
    if (!nomeValido(p.nome)) ruins.push(`perfis.${i}.nome`);
    if (!inteiro(p.alternar, ALTERNAR_MAX)) ruins.push(`perfis.${i}.alternar`);
  });
  if (inteiro(c.ativo, 3) && !c.perfis[c.ativo].ativado) ruins.push(`perfis.${c.ativo}.ativado`);
  return ruins;
}

function erro(msg, extra) {
  return Object.assign(new Error(msg), extra);
}

// Texto ASCII terminado em zero, com zeros depois (nome do perfil e USB).
function codificarTexto(s, tam) {
  const b = new Uint8Array(tam);
  for (let i = 0; i < s.length && i < tam - 1; i++) b[i] = s.charCodeAt(i);
  return b;
}

// Devolve o texto ou null se não seguir a regra (zero no fim, só zeros
// depois dele, só ASCII imprimível).
function decodificarTexto(b) {
  const fim = b.indexOf(0);
  if (fim < 0) return null;
  if (b.subarray(fim).some((x) => x !== 0)) return null;
  const s = String.fromCharCode(...b.subarray(0, fim));
  return imprimivel(s) ? s : null;
}

const u32 = (b, o) => (b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (b[o + 3] << 24)) >>> 0;
const u24 = (b, o) => b[o] | (b[o + 1] << 8) | (b[o + 2] << 16);

// ---------------------------------------------------------------- perfil --

export function codificarPerfil(p) {
  const b = new Uint8Array(TAM.perfil);
  b.set([p.socd, p.dpad, ...p.remap, p.quatro_direcoes ? 1 : 0, p.ativado ? 1 : 0, p.jogo_alvo,
    p.alternar & 0xff, (p.alternar >> 8) & 0xff, (p.alternar >> 16) & 0xff, (p.alternar >>> 24) & 0xff]);
  b.set(codificarTexto(p.nome, TAM.nomePerfil), 26);
  return b;
}

// 38 bytes (formato 4), 20 (formato 3) ou 19 (formatos 1/2). `i` dá o nome
// padrão ("Perfil i+1") dos formatos antigos.
export function decodificarPerfil(b, i = 0) {
  if (b.length !== TAM.perfil && b.length !== TAM.perfilV3 && b.length !== TAM.perfilV2) {
    throw erro("perfil com tamanho errado");
  }
  const p = perfilPadrao(i);
  Object.assign(p, { socd: b[0], dpad: b[1], remap: Array.from(b.subarray(2, 2 + N_BOTOES)) });
  if (b.length >= TAM.perfilV3) {
    if (b[19] > 1) throw erro("perfil inválido");
    p.quatro_direcoes = b[19] === 1;
  }
  if (b.length === TAM.perfil) {
    if (b[20] > 1) throw erro("perfil inválido");
    const nome = decodificarTexto(b.subarray(26, 26 + TAM.nomePerfil));
    if (nome === null) throw erro("nome do perfil inválido");
    Object.assign(p, { ativado: b[20] === 1, jogo_alvo: b[21], alternar: u32(b, 22), nome });
  }
  if (!perfilValido(p)) throw erro("perfil inválido");
  return p;
}

// ---------------------------------------------------------------- config --

const opcoesDe = (c) => (c.sem_radio ? OPCOES.semRadio : 0) | (c.xinput_completo ? OPCOES.xinputCompleto : 0);

export function codificarConfig(c) {
  const b = new Uint8Array(TAM.config);
  b.set([FORMATO, c.modo, c.trava ? 1 : 0, c.ativo, c.orientacao, c.debounce_us & 0xff, c.debounce_us >> 8,
    c.debounce_confirma ? 1 : 0, c.layout_hid, c.oled_contraste, c.oled_apagar_min, c.oled_layout, c.xinput_subtipo,
    opcoesDe(c)]);
  b.set(codificarTexto(c.nome_usb, TAM.nomeUsb), 14);
  c.perfis.forEach((p, i) => b.set(codificarPerfil(p), GLOBAL + i * TAM.perfil));
  return b;
}

// Lê os formatos 1 a 4. Formato mais novo: erro com somenteLeitura = true.
export function decodificarConfig(bytes) {
  const b = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes);
  const v = b[0];
  const formatos = {
    4: [TAM.config, GLOBAL, TAM.perfil], 3: [TAM.configV3, GLOBAL_V3, TAM.perfilV3],
    2: [TAM.configV2, 5, TAM.perfilV2], 1: [TAM.configV1, 4, TAM.perfilV2],
  };
  if (!formatos[v]) {
    throw v > FORMATO && v !== 0xff
      ? erro("configuração de um firmware mais novo; atualize a página", { somenteLeitura: true })
      : erro("formato de configuração desconhecido");
  }
  const [tam, global, tamPerfil] = formatos[v];
  if (b.length !== tam) throw erro("configuração com tamanho errado");
  if (b[2] > 1 || (v >= 3 && b[7] > 1)) throw erro("configuração inválida");
  const c = configPadrao();
  Object.assign(c, { modo: b[1], trava: b[2] === 1, ativo: b[3], orientacao: v >= 2 ? b[4] : 0 });
  if (v === 2 && c.orientacao > 3) throw erro("configuração inválida");
  if (v >= 3) {
    Object.assign(c, { debounce_us: b[5] | (b[6] << 8), debounce_confirma: b[7] === 1, layout_hid: b[8],
      oled_contraste: b[9], oled_apagar_min: b[10], oled_layout: b[11], xinput_subtipo: b[12] });
  }
  if (v === 4) {
    if (b[13] & ~(OPCOES.semRadio | OPCOES.xinputCompleto)) throw erro("configuração inválida");
    const nome = decodificarTexto(b.subarray(14, 14 + TAM.nomeUsb));
    if (nome === null) throw erro("nome USB inválido");
    Object.assign(c, { sem_radio: Boolean(b[13] & OPCOES.semRadio),
      xinput_completo: Boolean(b[13] & OPCOES.xinputCompleto), nome_usb: nome });
  }
  for (let i = 0; i < N_PERFIS; i++) {
    const o = global + i * tamPerfil;
    c.perfis[i] = decodificarPerfil(b.subarray(o, o + tamPerfil), i);
  }
  if (!configValida(c)) throw erro("configuração inválida");
  return c;
}

// ------------------------------------------------------ relatório 2: info --

// Para o SET: os bytes 1..3, 7, 17, 18 e 20..23 são ignorados pelo firmware;
// `extra` (versao [3], estado, situacao) existe para montar o mesmo que o GET.
export function codificarInfo(c, extra = {}) {
  const b = new Uint8Array(TAM.info);
  b.set([PROTOCOLO, ...(extra.versao || [0, 0, 0]), c.modo, c.trava ? 1 : 0, c.ativo, N_PERFIS, c.orientacao,
    c.debounce_us & 0xff, c.debounce_us >> 8, c.debounce_confirma ? 1 : 0, c.layout_hid, c.oled_contraste,
    c.oled_apagar_min, c.oled_layout, c.xinput_subtipo, extra.estado || 0, extra.situacao || 0, opcoesDe(c),
    ...c.perfis.map(conformidade)]);
  b.set(codificarTexto(c.nome_usb, TAM.nomeUsb), 24);
  return b;
}

// Firmware de protocolo antigo: o erro leva `protocolo` e, se ele estiver em
// PROTOCOLOS_SO_LEITURA, `soLeitura: true` (a página usa decodificarInfoAntiga).
export function decodificarInfo(b) {
  if (b.length < 1) throw erro("info curta");
  if (b[0] !== PROTOCOLO) {
    throw erro(b[0] > PROTOCOLO ? "firmware mais novo que esta página; recarregue (Ctrl+F5)"
      : `firmware antigo (protocolo ${b[0]}); atualize o firmware`,
    { protocolo: b[0], soLeitura: PROTOCOLOS_SO_LEITURA.includes(b[0]) });
  }
  if (b.length < TAM.info) throw erro("info curta");
  const nomeUsb = decodificarTexto(b.subarray(24, 24 + TAM.nomeUsb));
  return {
    versao: `${b[1]}.${b[2]}.${b[3]}`, nPerfis: b[7], estado: b[17], situacao: b[18],
    avisos: Array.from(b.subarray(20, 24)),
    global: { modo: b[4], trava: b[5] === 1, ativo: b[6], orientacao: b[8], debounce_us: b[9] | (b[10] << 8),
      debounce_confirma: b[11] === 1, layout_hid: b[12], oled_contraste: b[13], oled_apagar_min: b[14],
      oled_layout: b[15], xinput_subtipo: b[16], nome_usb: nomeUsb === null ? "" : nomeUsb,
      sem_radio: Boolean(b[19] & OPCOES.semRadio), xinput_completo: Boolean(b[19] & OPCOES.xinputCompleto) },
  };
}

// Info do protocolo 3 (24 bytes, firmware 2.1.0 publicado): só o que a
// página mostra no modo só leitura. [0] 3, [1..3] versão, [4] modo, [5] trava,
// [6] perfil ativo, [7] nº de perfis, [8] orientação, [17] estado (bits 0..4
// iguais aos do protocolo 4).
export const TAM_INFO_V3 = 24;
export function decodificarInfoAntiga(b) {
  if (b.length < TAM_INFO_V3 || !PROTOCOLOS_SO_LEITURA.includes(b[0])) throw erro("info antiga inválida");
  return {
    protocolo: b[0], versao: `${b[1]}.${b[2]}.${b[3]}`, nPerfis: b[7], estado: b[17] & 0x1f,
    global: { modo: b[4], trava: b[5] === 1, ativo: b[6], orientacao: b[8], layout_hid: b[12] },
  };
}

// --------------------------------------------------- relatório 7: comando --

// `protocolo`: o do firmware conectado (o mágico é 'L','V', protocolo). Só o
// modo só leitura manda outro (o 3 conhece 1..7: gravador = 4, fábrica = 3).
export function codificarComando(n, protocolo = PROTOCOLO) {
  return Uint8Array.from([0x4c, 0x56, protocolo, n]);
}

// Situação do último comando; erro se o mágico ou o protocolo não baterem.
export function decodificarResposta(b, protocolo = PROTOCOLO) {
  if (b.length < TAM.comando || b[0] !== 0x4c || b[1] !== 0x56 || b[2] !== protocolo) {
    throw erro(`resposta sem o mágico LV${protocolo}`);
  }
  return b[3];
}

// ---------------------------------------------- relatório 8: estatísticas --

export function decodificarEstatisticas(b) {
  if (b.length < TAM.estatisticas || b[0] !== PROTOCOLO) throw erro("estatísticas inválidas");
  const d = new DataView(b.buffer, b.byteOffset, b.byteLength);
  const u16 = (o) => d.getUint16(o, true);
  const l32 = (o) => d.getUint32(o, true);
  const hist = (o) => ({ p50: u16(o), p99: u16(o + 2), max: u16(o + 4), n: l32(o + 6) });
  return {
    estado: b[1], voltas_s: l32(2), laco: hist(6), aperto: hist(16), soltura: hist(26), heap_min: l32(36),
    pilha_min: [40, 42, 44, 46].map(u16), ligado_s: l32(48), rejeitados: u16(52),
    pollings_s: u16(54), polling_p99_us: u16(56), isr_usbd_p50_us: u16(58), isr_usbd_p99_us: u16(60),
  };
}

// ------------------------------------------------ relatório 9: histórico --

// A entrada mais recente primeiro; dt em µs desde a anterior (satura em
// 0xFFFFFF). A revisão sobe a cada entrada: quem lê detecta perda.
export function decodificarHistorico(b) {
  if (b.length < TAM.historico) throw erro("histórico curto");
  const n = Math.min(b[2], TAM.historicoEntradas);
  const entradas = [];
  for (let i = 0; i < n; i++) entradas.push({ mascara: u24(b, 3 + 6 * i), dt_us: u24(b, 6 + 6 * i) });
  return { revisao: b[0] | (b[1] << 8), entradas };
}

// --------------------------------------------- relatório 10: diagnóstico --

export function decodificarDiagnostico(b) {
  if (b.length < TAM.diagnostico || b[0] !== PROTOCOLO) throw erro("diagnóstico inválido");
  const build = b.subarray(36, 36 + TAM.build);
  const fim = build.indexOf(0);
  return {
    estado: b[1], presa_mascara: u32(b, 2), presa_motivo: b[6],
    autoteste: { estado: b[7], curtos: u32(b, 8), nao_testados: u32(b, 12), pares: b[16], par_a: b[17], par_b: b[18] },
    gravacao_max_us: u32(b, 20), gpio_divergencias: u32(b, 24),
    elf_sha256: paraHex(b.subarray(28, 36)),
    build: String.fromCharCode(...build.subarray(0, fim < 0 ? build.length : fim)),
    // [19] última gravação (GRAVACAO), [60] gravações desde o boot (satura em
    // 255), [61] carga no boot (CARGA), [62] perfis refeitos (bits 0..3) e
    // global refeito (bit 4).
    gravacao: b[19], gravacoes: b[60],
    carga: { estado: b[61], perfis_refeitos: b[62] & 0x0f, global_refeito: Boolean(b[62] & 0x10) },
  };
}

// ---------------------------------------------- relatório 11: travamento --

// [54..57]: os 4 primeiros bytes do elf_sha256 do firmware que travou (zeros
// = desconhecido); comparar com os 4 primeiros do diagnóstico (mesmoElf).
export function decodificarTravamento(b) {
  if (b.length < TAM.travamento) throw erro("relatório de travamento curto");
  const elf = paraHex(b.subarray(54, 58));
  if (!b[0]) return { presente: false, tarefa: "", pc: 0, enderecos: [], elf };
  const tarefa = b.subarray(2, 18);
  const fim = tarefa.indexOf(0);
  const n = Math.min(b[1], 8);
  return {
    presente: true, tarefa: String.fromCharCode(...tarefa.subarray(0, fim < 0 ? 16 : fim)), pc: u32(b, 18),
    enderecos: Array.from({ length: n }, (_, i) => u32(b, 22 + 4 * i)), elf,
  };
}

// O relatório é do firmware que está rodando? `elfTravou`: 8 letras hex (ou
// null / zeros = desconhecido); `elfAtual`: o elf_sha256 do diagnóstico ou
// do JSON. Devolve true, false ou null (não dá para saber).
export function mesmoElf(elfTravou, elfAtual) {
  if (!elfTravou || /^0+$/.test(elfTravou) || !elfAtual || /^0+$/.test(elfAtual)) return null;
  return String(elfAtual).toLowerCase().startsWith(String(elfTravou).toLowerCase());
}

const hex32 = (v) => `0x${v.toString(16).padStart(8, "0")}`;

// Texto para colar numa issue ou no addr2line (o mesmo para as duas páginas:
// o JSON do Wi-Fi traz pc e endereços já em "0x...").
export function textoTravamento(t, extra = {}) {
  const pc = typeof t.pc === "number" ? hex32(t.pc) : t.pc;
  const ends = t.enderecos.map((e) => (typeof e === "number" ? hex32(e) : e));
  return [
    "Leverless ESP32-S3: relatório de travamento (core dump)",
    `firmware: ${extra.versao || "?"} build: ${extra.build || "?"} elf_sha256: ${extra.elf || "?"}`,
    ...(t.elf && !/^0+$/.test(t.elf) ? [`elf do firmware que travou: ${t.elf}`] : []),
    `tarefa: ${t.tarefa || "?"}`,
    `pc: ${pc}`,
    `pilha: ${ends.join(" ")}`,
    `addr2line: xtensa-esp32s3-elf-addr2line -pfiaC -e firmware.elf ${[pc, ...ends].join(" ")}`,
  ].join("\n");
}

// ------------------------------------------- relatório 1: gamepad (HID) --

// Relatório de entrada do modo HID (ID 1, 11 bytes): x y z rz rx ry hat
// botões(u32). Devolve a máscara de botões (bits de BOTOES) do que vai para
// o jogo, com as direções lidas do hat ou do analógico conforme `dpad`.
// O teste de polling mexe no bit 0 do rz: eixos com |v| < 64 contam como 0.
export function decodificarGamepad(b, layoutHid = 0, dpad = 0) {
  if (b.length < TAM.gamepad) throw erro("relatório do gamepad curto");
  const s8 = (x) => (x > 127 ? x - 256 : x);
  const botoes = u32(b, 7);
  let m = 0;
  LAYOUT_HID[layoutHid].forEach((bit, i) => {
    if (bit >= 0 && botoes & (1 << bit)) m |= 1 << i;
  });
  let h = 0;
  let v = 0;
  if (dpad === 0) {
    const hat = b[6];
    if (hat >= 1 && hat <= 8) {
      h = [0, 1, 1, 1, 0, -1, -1, -1][hat - 1];
      v = [-1, -1, 0, 1, 1, 1, 0, -1][hat - 1];
    }
  } else {
    const [x, y] = dpad === 1 ? [s8(b[0]), s8(b[1])] : [s8(b[2]), s8(b[3])];
    h = x >= 64 ? 1 : x <= -64 ? -1 : 0;
    v = y >= 64 ? 1 : y <= -64 ? -1 : 0;
  }
  if (v < 0) m |= 1;
  if (v > 0) m |= 2;
  if (h < 0) m |= 4;
  if (h > 0) m |= 8;
  return m;
}

// Conta as transições (0→1 e 1→0) de cada botão entre duas máscaras.
export function contarTransicoes(contagem, antes, depois) {
  const mudou = antes ^ depois;
  for (let i = 0; i < N_BOTOES; i++) if (mudou & (1 << i)) contagem[i]++;
  return contagem;
}

export const nomesBotoes = (mascara) => BOTOES.filter((_, i) => mascara & (1 << i));

// ------------------------------------------------------------ conformidade --

// Mesma regra de lib/core/src/conformity.cpp: bit 0 = duas entradas físicas
// no mesmo direcional, bit 1 = no mesmo ataque (B1..R2, L3, R3), bit 3 = 4
// direções num jogo-alvo cuja regra as proíbe (quatro_direcoes: false),
// bit 4 = SOCD fora da regra do jogo-alvo, bit 5 = alternar. O bit 2
// (DIRECAO_E_ALAVANCA) é reservado e nunca é gerado.
export function conformidade(p) {
  let visto = 0;
  let dois = 0;
  for (const t of p.remap) {
    if (t >= N_BOTOES) continue;
    if (visto & (1 << t)) dois |= 1 << t;
    visto |= 1 << t;
  }
  const regra = REGRAS[p.jogo_alvo] || REGRAS[0];
  return (dois & DIRECOES ? 1 : 0) | (dois & ATAQUES ? 2 : 0) | (p.quatro_direcoes && !regra.quatro_direcoes ? 8 : 0) |
    (regra.socd_permitidos.includes(p.socd) ? 0 : 16) | (p.alternar ? 32 : 0);
}

export const nomesAvisos = (flags) => AVISOS.filter((_, i) => flags & (1 << i));

// Aplica um preset num perfil (cópia): jogo-alvo, SOCD, 4 direções e nome;
// a trava (global) só se `comTrava`.
export function aplicarPreset(c, indice, preset, comTrava = false) {
  const n = copiarConfig(c);
  Object.assign(n.perfis[indice], { jogo_alvo: preset.jogo_alvo, socd: preset.socd,
    quatro_direcoes: preset.quatro_direcoes, nome: preset.nome, ativado: true });
  if (comTrava && preset.trava) n.trava = true;
  return n;
}

// -------------------------------------------------------------- versões --

// Compara versões SemVer ("2.1.0", "v2.2.0-rc.1"): -1, 0 ou 1. Pré-release
// vem antes da versão final. Texto que não é SemVer: null.
export function compararVersao(a, b) {
  const ler = (s) => {
    const m = /^v?(\d+)\.(\d+)\.(\d+)(?:-([0-9A-Za-z.-]+))?(?:\+[0-9A-Za-z.-]+)?$/.exec(String(s).trim());
    return m && { n: [Number(m[1]), Number(m[2]), Number(m[3])], pre: m[4] ? m[4].split(".") : [] };
  };
  const x = ler(a);
  const y = ler(b);
  if (!x || !y) return null;
  for (let i = 0; i < 3; i++) if (x.n[i] !== y.n[i]) return x.n[i] < y.n[i] ? -1 : 1;
  if (!x.pre.length || !y.pre.length) return x.pre.length === y.pre.length ? 0 : x.pre.length ? -1 : 1;
  for (let i = 0; i < Math.max(x.pre.length, y.pre.length); i++) {
    const p = x.pre[i];
    const q = y.pre[i];
    if (p === undefined) return -1;
    if (q === undefined) return 1;
    if (p === q) continue;
    const np = /^\d+$/.test(p);
    const nq = /^\d+$/.test(q);
    if (np && nq) return Number(p) < Number(q) ? -1 : 1;
    if (np !== nq) return np ? -1 : 1;
    return p < q ? -1 : 1;
  }
  return 0;
}

// ------------------------------------------------------------- latência --

// "% on time" no estilo do inputlag.science: chance de um aperto feito num
// instante aleatório do quadro (60 Hz = 16 667 µs) chegar ainda nesse quadro,
// = média de max(0, 1 - latência/quadro). Só temos p50, p99 e máximo (limites
// superiores de baldes log2), então sai uma faixa: o mínimo supõe cada
// amostra no limite do seu balde; o máximo supõe as abaixo do p50 em 0 µs e
// as outras no balde anterior. Devolve { min, max } em %, ou null sem amostras.
export function noTempo(h, quadroUs = 16667) {
  if (!h || !h.n) return null;
  const f = (us) => Math.max(0, 1 - us / quadroUs);
  const min = 0.5 * f(h.p50) + 0.49 * f(h.p99) + 0.01 * f(h.max);
  const max = 0.5 + 0.49 * f(h.p50) + 0.01 * f(h.p99);
  return { min: Math.round(min * 1000) / 10, max: Math.round(max * 1000) / 10 };
}

// ----------------------------------------------------------------- backup --

export function paraHex(b) {
  return Array.from(b, (x) => x.toString(16).padStart(2, "0")).join("");
}

export function deHex(s) {
  if (typeof s !== "string" || !/^([0-9a-f]{2})*$/i.test(s)) throw erro("hexadecimal inválido");
  return Uint8Array.from(s.match(/../g) || [], (h) => parseInt(h, 16));
}

// Mesmo JSON de GET /api/backup.json (formatBackupJson no firmware). Recusa
// config inválida: o arquivo tem de poder ser importado de volta (A-P2.15).
export function gerarBackup(c, versao) {
  if (!configValida(c)) throw erro("configuração inválida: não dá para exportar");
  const { perfis, ...g } = c;
  return JSON.stringify({ formato: FORMATO, versao, blob: paraHex(codificarConfig(c)),
    config: { ...g, perfis } }, null, 1);
}

// Aceita o backup novo ({"blob": "04..."}, do firmware ou das páginas; lê
// também blobs 01..03) e o antigo das páginas 2.x ({"formato": "leverless-config"}).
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
    c.perfis = Array.isArray(j.perfis)
      ? j.perfis.map((p, i) => ({ ...perfilPadrao(i), ...p, quatro_direcoes: false })) : null;
    if (!configValida(c) || c.modo > 2 || c.orientacao > 3) throw erro("backup inválido");
    return c;
  }
  throw erro("não é um backup deste controle");
}

// ----------------------------------------------------------------- WebHID --

// O Chrome pode devolver o ID do relatório no primeiro byte; aceita os dois.
// `tam` é um tamanho ou a lista dos tamanhos aceitos (a info de 44 bytes do
// protocolo 4 e a de 24 do protocolo 3): o ID sai se o relatório for maior que
// o maior deles ou tiver exatamente um byte a mais que algum (a info de 24 + ID
// tem 25 bytes, menos que 44, e antes chegava com o ID na frente).
export function bytesDoRelatorio(view, id, tam) {
  const b = new Uint8Array(view.buffer, view.byteOffset, view.byteLength);
  const tams = Array.isArray(tam) ? tam : [tam];
  const maior = Math.max(...tams);
  const comId = b[0] === id && (b.length > maior || tams.some((t) => b.length === t + 1));
  return comId ? b.slice(1, 1 + maior) : b.slice(0, maior);
}

export const copiarConfig = (c) => JSON.parse(JSON.stringify(c));
