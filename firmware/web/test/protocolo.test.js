// Contrato do protocolo 4 contra os vetores fixos que o C++ também confere
// (firmware/test/vetores/protocolo4.json). Rodar: cd firmware/web && node --test
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import * as P from "../protocolo.js";

const V = JSON.parse(readFileSync(new URL("../../test/vetores/protocolo4.json", import.meta.url), "utf8"));
const hex = (s) => P.deHex(s);

test("constantes batem com os vetores", () => {
  assert.equal(P.PROTOCOLO, V.protocolo);
  assert.equal(P.FORMATO, V.formato_config);
  assert.deepEqual(P.BOTOES, V.botoes);
  const ids = { ps3: "ps3", gamepad: "gamepad", info: "info", perfil: "perfil0", comando: "comando",
    estatisticas: "estatisticas", historico: "historico", diagnostico: "diagnostico", travamento: "travamento" };
  for (const [k, v] of Object.entries(ids)) assert.equal(P.ID[k], V.ids[v], k);
  const tam = { info: "info", perfil: "perfil", perfilV3: "perfil_v3", perfilV2: "perfil_v2", comando: "comando",
    estatisticas: "estatisticas", historico: "historico", diagnostico: "diagnostico", travamento: "travamento",
    config: "config", configV3: "config_v3", configV2: "config_v2", configV1: "config_v1", nomePerfil: "nome_perfil",
    nomeUsb: "nome_usb", historicoEntradas: "historico_entradas", build: "build" };
  for (const [k, v] of Object.entries(tam)) assert.equal(P.TAM[k], V.tamanhos[v], k);
  assert.deepEqual(P.LAYOUT_HID[0], V.hid_layout.dinput);
  assert.deepEqual(P.LAYOUT_HID[1], V.hid_layout.android);
  // Modos: 0..9 válidos, 10 reservado (fora da lista).
  P.MODOS.forEach((m, i) => assert.equal(V.modos[String(i)], m));
  assert.match(V.modos["10"], /reservado/);
  // Avisos: índice = bit.
  for (const [bit, nome] of Object.entries(V.avisos)) assert.equal(P.AVISOS[Math.log2(Number(bit))], nome);
  assert.equal(P.AVISOS.length, Object.keys(V.avisos).length);
});

test("padrão de fábrica = vetor", () => {
  const v = V.config.find((c) => c.nome === "padrao de fabrica");
  assert.deepEqual(P.configPadrao(), v.espera);
  assert.equal(P.paraHex(P.codificarConfig(P.configPadrao())), v.hex);
});

for (const v of V.config) {
  test(`config: ${v.nome}`, () => {
    if (v.valido) {
      const c = P.decodificarConfig(hex(v.hex));
      assert.deepEqual(c, v.espera);
      assert.ok(P.configValida(c));
      assert.deepEqual(P.camposInvalidos(c), []);
      // Formato 4 relido igual; os antigos sobem para o 4.
      const ida = P.codificarConfig(c);
      if (hex(v.hex)[0] === 4) assert.equal(P.paraHex(ida), v.hex);
      assert.deepEqual(P.decodificarConfig(ida), c);
    } else {
      assert.throws(() => P.decodificarConfig(hex(v.hex)), (e) => {
        assert.equal(Boolean(e.somenteLeitura), Boolean(v.somente_leitura));
        return true;
      });
    }
  });
}

test("config: validação por campo", () => {
  const c = P.configPadrao();
  c.debounce_us = 10001;
  c.nome_usb = "acentuação";
  c.perfis[2].nome = "";
  c.perfis[0].ativado = false;
  c.modo = 10; // XInput composto reservado
  assert.equal(P.configValida(c), false);
  assert.deepEqual(P.camposInvalidos(c).sort(),
    ["debounce_us", "modo", "nome_usb", "perfis.0.ativado", "perfis.2.nome"].sort());
  assert.equal(P.nomeValido("12345678901"), true);
  assert.equal(P.nomeValido("123456789012"), false);
  assert.equal(P.nomeUsbValido(""), true);
  assert.equal(P.nomeUsbValido("x".repeat(19)), true);
  assert.equal(P.nomeUsbValido("x".repeat(20)), false);
});

for (const v of V.info) {
  test(`info: ${v.nome}`, () => {
    const b = hex(v.hex);
    const i = P.decodificarInfo(b);
    const { perfis, ...global } = v.config;
    assert.deepEqual(i.global, global);
    assert.equal(i.estado, v.estado);
    assert.equal(i.situacao, v.situacao);
    assert.equal(i.nPerfis, P.N_PERFIS);
    assert.deepEqual(i.avisos, perfis.map(P.conformidade));
    const ida = P.codificarInfo(v.config, { estado: v.estado, situacao: v.situacao });
    assert.equal(ida.length, P.TAM.info);
    ida.forEach((x, k) => {
      if (!v.ignorar_bytes.includes(k)) assert.equal(x, b[k], `byte ${k}`);
    });
  });
}

test("info: protocolo errado é recusado", () => {
  const b = hex(V.info[0].hex);
  b[0] = 3;
  assert.throws(() => P.decodificarInfo(b), /antigo/);
  // um firmware 2.1.0 (protocolo 3, info de 24 bytes) também cai no "antigo"
  assert.throws(() => P.decodificarInfo(b.subarray(0, 24)), /antigo/);
  b[0] = 5;
  assert.throws(() => P.decodificarInfo(b), /mais novo/);
  b[0] = 4;
  assert.throws(() => P.decodificarInfo(b.subarray(0, 43)), /curta/);
});

for (const v of V.perfil) {
  test(`perfil: ${v.nome}`, () => {
    assert.equal(P.paraHex(P.codificarPerfil(v.perfil)), v.hex);
    assert.deepEqual(P.decodificarPerfil(hex(v.hex)), v.perfil);
    assert.equal(P.conformidade(v.perfil), v.avisos);
  });
}

test("perfil: inválidos e formatos antigos", () => {
  const b = hex(V.perfil[0].hex);
  assert.throws(() => P.decodificarPerfil(b.subarray(0, 18)));
  for (const [i, x] of [[0, 5], [1, 3], [2, 17], [19, 2], [20, 2], [21, 7], [24, 2], [26, 0], [37, 0x41]]) {
    const m = b.slice();
    m[i] = x;
    assert.throws(() => P.decodificarPerfil(m), `byte ${i} = ${x}`);
  }
  // formato 3 (20 bytes) e 1/2 (19): campos novos no padrão, nome pelo índice
  const v3 = P.decodificarPerfil(b.subarray(0, 20), 2);
  assert.equal(v3.quatro_direcoes, true);
  assert.equal(v3.nome, "Perfil 3");
  assert.equal(v3.ativado, true);
  assert.equal(v3.jogo_alvo, 0);
  assert.equal(v3.alternar, 0);
  assert.equal(P.decodificarPerfil(b.subarray(0, 19)).quatro_direcoes, false);
});

test("comandos", () => {
  const nomes = { aplicar: "aplicar", salvar_reiniciar: "salvarReiniciar", fabrica: "fabrica", gravador: "gravador",
    medir_liga: "medirLiga", medir_desliga: "medirDesliga", zerar_telemetria: "zerar",
    teste_polling_liga: "testePollingLiga", teste_polling_desliga: "testePollingDesliga", autoteste_curtos: "autoteste",
    apagar_travamento: "apagarTravamento" };
  assert.equal(Object.keys(P.CMD).length, V.comando.length);
  for (const v of V.comando) {
    assert.equal(P.CMD[nomes[v.nome]], v.comando, v.nome);
    assert.equal(P.paraHex(P.codificarComando(v.comando)), v.hex);
    assert.equal(P.CMD_TRAVADOS.includes(v.comando), v.bloqueado_pela_trava, v.nome);
    assert.equal(P.CMD_CONFIRMAR.includes(v.comando), v.precisa_confirmar, v.nome);
  }
});

test("respostas do comando", () => {
  const nomes = { ocioso: "ocioso", aceito: "aceito", travado: "travado", aguardando_confirmacao: "aguardando",
    confirmacao_expirou: "expirou", comando_desconhecido: "desconhecido", magico_ou_protocolo_errado: "magico",
    invalido: "invalido", executado: "executado", gravacao_falhou: "gravacaoFalhou", desatualizado: "desatualizado" };
  assert.equal(Object.keys(P.SIT).length, V.resposta_comando.length);
  for (const v of V.resposta_comando) {
    assert.equal(P.SIT[nomes[v.nome]], v.situacao, v.nome);
    assert.equal(P.decodificarResposta(hex(v.hex)), v.situacao);
  }
  assert.throws(() => P.decodificarResposta(hex("4c560303")));
  assert.throws(() => P.decodificarResposta(hex("00560403")));
  assert.throws(() => P.decodificarResposta(hex("4c5604")));
  // Modo só leitura (protocolo 3): o mágico leva o protocolo do firmware.
  assert.equal(P.paraHex(P.codificarComando(P.CMD.gravador, 3)), "4c560304");
  assert.equal(P.decodificarResposta(hex("4c560308"), 3), 8);
  assert.throws(() => P.decodificarResposta(hex("4c560408"), 3), /LV3/);
});

test("tabelas de estado do diagnóstico = vetores", () => {
  for (const [bit, nome] of Object.entries(V.diagnostico_estado)) {
    const chave = { travamento: "travamento", config_restaurada: "configRestaurada", chave_trava: "travaChave",
      sem_radio: "semRadio", sem_copia_ab: "semCopiaAB" }[nome];
    assert.equal(P.DIAG[chave], Number(bit), nome);
  }
  const grav = { nenhuma: "nenhuma", pendente: "pendente", ok: "ok", erro_nvs: "erroNvs", modo_seguro: "modoSeguro",
    somente_leitura: "somenteLeitura" };
  for (const [n, nome] of Object.entries(V.gravacao_resultado)) assert.equal(P.GRAVACAO[grav[nome]], Number(n), nome);
  const carga = { ok: "ok", recuperada: "recuperada", vazia: "vazia", invalida: "invalida", mais_nova: "maisNova" };
  for (const [n, nome] of Object.entries(V.carga_estado)) assert.equal(P.CARGA[carga[nome]], Number(n), nome);
});

test("protocolo 3: só leitura (info de 24 bytes)", () => {
  assert.deepEqual(P.PROTOCOLOS_SO_LEITURA, [3]);
  const b = new Uint8Array(24);
  b.set([3, 2, 1, 0, 1, 1, 2, 4, 5]);
  b[17] = 0xff;
  b[12] = 1;
  const i = P.decodificarInfoAntiga(b);
  assert.deepEqual(i, { protocolo: 3, versao: "2.1.0", nPerfis: 4, estado: 0x1f,
    global: { modo: 1, trava: true, ativo: 2, orientacao: 5, layout_hid: 1 } });
  assert.throws(() => P.decodificarInfo(b), (e) => e.soLeitura === true && e.protocolo === 3);
  b[0] = 2;
  assert.throws(() => P.decodificarInfo(b), (e) => e.soLeitura === false);
  assert.throws(() => P.decodificarInfoAntiga(b));
  assert.throws(() => P.decodificarInfoAntiga(new Uint8Array(23).fill(3)));
});

const sat16 = (x) => Math.min(x, 0xffff);

for (const v of V.estatisticas) {
  test(`estatísticas: ${v.nome}`, () => {
    const s = P.decodificarEstatisticas(hex(v.hex));
    const h = (x) => ({ p50: sat16(x.p50), p99: sat16(x.p99), max: sat16(x.max), n: x.n });
    const c = v.campos;
    assert.deepEqual(s, {
      estado: c.estado, voltas_s: c.voltas_s, laco: h(c.laco), aperto: h(c.aperto), soltura: h(c.soltura),
      heap_min: c.heap_min, pilha_min: c.pilha_min.map(sat16), ligado_s: c.ligado_s, rejeitados: sat16(c.rejeitados),
      pollings_s: sat16(c.pollings_s), polling_p99_us: sat16(c.polling_p99_us),
      isr_usbd_p50_us: sat16(c.isr_usbd_p50_us), isr_usbd_p99_us: sat16(c.isr_usbd_p99_us),
    });
    const b = hex(v.hex);
    b[0] = 3;
    assert.throws(() => P.decodificarEstatisticas(b));
    assert.throws(() => P.decodificarEstatisticas(hex(v.hex).subarray(0, 62)));
    // bits do estado
    assert.equal(s.estado & P.ESTAT.pollingValido, 128);
  });
}

for (const v of V.historico) {
  test(`histórico: ${v.nome}`, () => {
    const sat24 = (x) => Math.min(x, 0xffffff);
    const h = P.decodificarHistorico(hex(v.hex));
    assert.equal(h.revisao, v.campos.revisao);
    assert.deepEqual(h.entradas, v.campos.entradas.slice(0, P.TAM.historicoEntradas)
      .map((e) => ({ mascara: sat24(e.mascara), dt_us: sat24(e.dt_us) })));
  });
}

for (const v of V.diagnostico) {
  test(`diagnóstico: ${v.nome}`, () => {
    assert.deepEqual(P.decodificarDiagnostico(hex(v.hex)), v.campos);
    const b = hex(v.hex);
    b[0] = 3;
    assert.throws(() => P.decodificarDiagnostico(b));
  });
}

for (const v of V.travamento) {
  test(`travamento: ${v.nome}`, () => {
    const tr = P.decodificarTravamento(hex(v.hex));
    assert.deepEqual(tr, v.campos);
    const texto = P.textoTravamento(tr, { versao: "2.1.0", build: "v2.1.0", elf: "0123456789abcdef" });
    if (tr.presente) {
      assert.match(texto, /elf do firmware que travou: 9f3a00c7/);
      assert.equal(P.mesmoElf(tr.elf, "9f3a00c7aabbccdd"), true);
      assert.equal(P.mesmoElf(tr.elf, "0123456789abcdef"), false);
      assert.match(texto, /tarefa: loopTask/);
      assert.match(texto, /pc: 0x42001234/);
      assert.match(texto, /addr2line .* 0x42001234 0x42001234 0x42005678 0x40379abc$/m);
    }
  });
}

test("travamento: texto igual com o JSON do Wi-Fi (endereços em texto)", () => {
  const tr = P.decodificarTravamento(hex(V.travamento[1].hex));
  const wifi = { tarefa: tr.tarefa, pc: "0x42001234", enderecos: ["0x42001234", "0x42005678", "0x40379abc"], elf: "9f3a00c7" };
  assert.equal(P.textoTravamento(wifi), P.textoTravamento(tr));
});

for (const v of V.conformidade) {
  test(`conformidade: ${v.nome}`, () => {
    assert.equal(P.conformidade(v.perfil), v.avisos);
  });
}

test("mesmoElf: desconhecido quando falta um dos lados", () => {
  assert.equal(P.mesmoElf("00000000", "0123"), null);
  assert.equal(P.mesmoElf(null, "0123456789abcdef"), null);
  assert.equal(P.mesmoElf("01234567", "0000000000000000"), null);
  assert.equal(P.mesmoElf("01234567", "0123456789ABCDEF"), true);
});

test("conformidade: 4 direções só onde a regra proíbe (regras.json)", () => {
  for (const r of P.REGRAS) {
    const p = { ...P.perfilPadrao(), jogo_alvo: r.id, quatro_direcoes: true, socd: r.socd_recomendado };
    assert.equal(Boolean(P.conformidade(p) & 8), !r.quatro_direcoes, r.nome);
  }
});

test("backup: config inválida não é exportada (A-P2.15)", () => {
  const c = P.configPadrao();
  c.perfis[0].nome = "Ação!";
  assert.throws(() => P.gerarBackup(c, "2.1.0"), /inválida/);
  c.perfis[0].nome = "Acao";
  c.debounce_us = -1;
  assert.throws(() => P.gerarBackup(c, "2.1.0"));
  c.debounce_us = 3000;
  assert.deepEqual(P.lerBackup(P.gerarBackup(c, "2.1.0")), c);
});

test("conformidade: nomes dos avisos", () => {
  assert.deepEqual(P.nomesAvisos(59), ["DIRECAO_DUPLICADA", "ATAQUE_DUPLICADO", "MODO_4_DIRECOES", "SOCD_FORA_DA_REGRA",
    "TOGGLE_ATIVO"]);
});

test("teclado: tabela de teclas = vetores", () => {
  // Reconstrói o relatório do teclado (como gerar_vetores4.py) com TECLAS_USO.
  for (const v of V.teclado) {
    let mod = 0;
    const teclas = [];
    let estourou = false;
    for (let i = 0; i < P.N_BOTOES; i++) {
      if (!(v.botoes & (1 << i))) continue;
      const k = P.TECLAS_USO[i];
      if (k >= 0xe0) mod |= 1 << (k - 0xe0);
      else if (teclas.length < 6) teclas.push(k);
      else estourou = true;
    }
    const b = [mod, 0, ...(estourou ? [1, 1, 1, 1, 1, 1] : teclas), ...new Array(6 - (estourou ? 6 : teclas.length)).fill(0)];
    assert.equal(P.paraHex(b), v.hex, `botões ${v.botoes}`);
  }
  // E o KeyboardEvent.code de cada uso HID (tabela da especificação HID/UI Events).
  const usoParaCode = { 0x52: "ArrowUp", 0x51: "ArrowDown", 0x50: "ArrowLeft", 0x4f: "ArrowRight", 0xe1: "ShiftLeft",
    0x1d: "KeyZ", 0xe0: "ControlLeft", 0xe2: "AltLeft", 0x06: "KeyC", 0x2c: "Space", 0x19: "KeyV", 0x1b: "KeyX",
    0x22: "Digit5", 0x1e: "Digit1", 0x2e: "Equal", 0x2d: "Minus", 0x26: "Digit9" };
  assert.deepEqual(P.TECLAS_CODE, P.TECLAS_USO.map((u) => usoParaCode[u]));
});

test("gamepad HID: hat, analógicos e layouts", () => {
  const rel = (o) => {
    const b = new Uint8Array(11);
    b.set([o.x || 0, o.y || 0, o.z || 0, o.rz || 0, 0, 0, o.hat || 0]);
    const v = o.botoes || 0;
    b.set([v & 0xff, (v >> 8) & 0xff, (v >> 16) & 0xff, (v >>> 24) & 0xff], 7);
    return b;
  };
  const m = (...n) => n.reduce((a, x) => a | (1 << P.BOTOES.indexOf(x)), 0);
  assert.equal(P.decodificarGamepad(rel({ hat: 1 })), m("UP"));
  assert.equal(P.decodificarGamepad(rel({ hat: 4 })), m("DOWN", "RIGHT"));
  assert.equal(P.decodificarGamepad(rel({ hat: 8 })), m("UP", "LEFT"));
  assert.equal(P.decodificarGamepad(rel({ hat: 0 })), 0);
  // DInput: botão HID 1 (bit 0) = B3, bit 1 = B1; Android: bit 0 = B1.
  assert.equal(P.decodificarGamepad(rel({ botoes: 0b11 }), 0), m("B3", "B1"));
  assert.equal(P.decodificarGamepad(rel({ botoes: 0b1 }), 1), m("B1"));
  // Analógico esquerdo e direito; o bit 0 do rz (teste de polling) não conta.
  assert.equal(P.decodificarGamepad(rel({ x: 0x81, y: 0x7f }), 0, 1), m("LEFT", "DOWN"));
  assert.equal(P.decodificarGamepad(rel({ z: 0x7f, rz: 1 }), 0, 2), m("RIGHT"));
  assert.throws(() => P.decodificarGamepad(new Uint8Array(10)));
  const c = P.contarTransicoes(new Array(17).fill(0), 0, m("B1", "UP"));
  P.contarTransicoes(c, m("B1", "UP"), m("UP"));
  assert.equal(c[P.BOTOES.indexOf("B1")], 2);
  assert.equal(c[P.BOTOES.indexOf("UP")], 1);
});

test("versões SemVer", () => {
  assert.equal(P.compararVersao("2.1.0", "2.1.0"), 0);
  assert.equal(P.compararVersao("2.1.0", "2.2.0"), -1);
  assert.equal(P.compararVersao("10.0.0", "9.9.9"), 1);
  assert.equal(P.compararVersao("v2.2.0-rc.1", "2.2.0"), -1);
  assert.equal(P.compararVersao("2.2.0-rc.2", "2.2.0-rc.10"), -1);
  assert.equal(P.compararVersao("2.2.0-alpha", "2.2.0-alpha.1"), -1);
  assert.equal(P.compararVersao("2.2.0-1", "2.2.0-alpha"), -1);
  assert.equal(P.compararVersao("2.2.0+build.5", "2.2.0"), 0);
  assert.equal(P.compararVersao("sem-git", "2.2.0"), null);
});

test("% on time (inputlag.science)", () => {
  assert.equal(P.noTempo({ n: 0 }), null);
  // tudo em 1 ms: 94% (1 - 1000/16667)
  const r = P.noTempo({ p50: 1000, p99: 1000, max: 1000, n: 10 });
  assert.equal(r.min, 94);
  assert.ok(r.max >= r.min && r.max <= 100);
  // latência maior que um quadro: 0% no pior caso
  assert.equal(P.noTempo({ p50: 20000, p99: 30000, max: 40000, n: 5 }).min, 0);
});

test("backup: ida e volta e formatos antigos", () => {
  const g4 = V.config.find((c) => c.nome === "golden_v4");
  const texto = P.gerarBackup(g4.espera, "2.1.0");
  const j = JSON.parse(texto);
  assert.equal(j.formato, 4);
  assert.equal(j.blob, g4.hex);
  assert.deepEqual(j.config, g4.espera);
  assert.deepEqual(P.lerBackup(texto), g4.espera);
  // o mesmo JSON que o firmware manda (só o que a página usa: blob)
  assert.deepEqual(P.lerBackup(`{"formato":4,"versao":"2.1.0","blob":"${g4.hex.toUpperCase()}","config":{}}`), g4.espera);
  // backup do firmware 2.1 (formato 3) sobe para o 4
  const g3 = V.config.find((c) => c.nome.startsWith("golden_v3"));
  assert.deepEqual(P.lerBackup(`{"formato":3,"blob":"${g3.hex}"}`), g3.espera);
  const g2 = V.config.find((c) => c.nome.startsWith("golden_v2"));
  const antigo = { formato: "leverless-config", versao: 2, modo: 1, trava: true, ativo: 2, rotacao: 3,
    perfis: g2.espera.perfis.map(({ socd, dpad, remap }) => ({ socd, dpad, remap })) };
  assert.deepEqual(P.lerBackup(JSON.stringify(antigo)), g2.espera);
  assert.throws(() => P.lerBackup("{"), /JSON/);
  assert.throws(() => P.lerBackup("{}"));
  assert.throws(() => P.lerBackup('{"blob":"zz"}'));
  assert.throws(() => P.lerBackup(`{"blob":"${g4.hex.slice(0, -2)}"}`));
  assert.throws(() => P.lerBackup(JSON.stringify({ ...antigo, rotacao: 4 })));
});

test("relatório do WebHID com e sem o byte de ID", () => {
  const dados = Uint8Array.from([1, 2, 3, 4]);
  const comId = new DataView(Uint8Array.from([7, 1, 2, 3, 4]).buffer);
  assert.deepEqual(P.bytesDoRelatorio(comId, 7, 4), dados);
  assert.deepEqual(P.bytesDoRelatorio(new DataView(dados.buffer), 7, 4), dados);
});

test("info do protocolo 3 com o byte de ID (revisão, achado 2)", () => {
  const tams = [P.TAM.info, P.TAM_INFO_V3];
  const v3 = new Uint8Array(P.TAM_INFO_V3);
  v3.set([3, 2, 1, 0, 0, 0, 1, 4, 0]);
  const comId = Uint8Array.from([P.ID.info, ...v3]);
  // 25 bytes com o ID na frente: o ID sai e a info antiga é reconhecida.
  const b = P.bytesDoRelatorio(new DataView(comId.buffer), P.ID.info, tams);
  assert.deepEqual(b, v3);
  assert.throws(() => P.decodificarInfo(b), (e) => e.protocolo === 3 && e.soLeitura === true);
  assert.equal(P.decodificarInfoAntiga(b).versao, "2.1.0");
  // sem o ID: igual
  assert.deepEqual(P.bytesDoRelatorio(new DataView(v3.buffer), P.ID.info, tams), v3);
  // info do protocolo 4 com e sem o ID
  const v4 = P.codificarInfo(P.configPadrao(), { versao: [2, 1, 0] });
  const v4Id = Uint8Array.from([P.ID.info, ...v4]);
  assert.deepEqual(P.bytesDoRelatorio(new DataView(v4Id.buffer), P.ID.info, tams), v4);
  assert.deepEqual(P.bytesDoRelatorio(new DataView(v4.buffer), P.ID.info, tams), v4);
});
