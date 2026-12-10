// ARQUIVO GERADO por firmware/tools/gerar_pagina.py a partir de
// firmware/web/formulario.js: edite lá e gere de novo.
// Formulário de edição da configuração, comum às duas páginas: a do modo
// Wi-Fi (firmware/web) e o configurador WebHID (docs/configurar). FONTE
// ÚNICA: firmware/web/formulario.js; firmware/tools/gerar_pagina.py embute e
// copia para docs/configurar/formulario.js (nunca edite a cópia).
//
// O HTML das duas páginas usa os mesmos ids (modo, ativo, orientacao, ...,
// editar, nome, ativado, jogo_alvo, socd, dpad, quatro_direcoes, remap,
// identidade, preset, preset-trava, aplicar-preset). Aqui ficam o
// preenchimento, os avisos de regra, os conflitos do remapeamento (também
// para leitor de tela), os campos inválidos e o texto do autoteste; cada
// página cuida do transporte (WebHID ou HTTP), do "não salvo" e da trava.
//
// Sem innerHTML (Trusted Types): tudo é montado com nós do DOM.

import * as P from "./protocolo.js";

// Campos globais ligados direto a um <input>/<select> de mesmo id.
export const NUMEROS = ["modo", "ativo", "orientacao", "debounce_us", "layout_hid", "xinput_subtipo", "oled_contraste",
  "oled_apagar_min", "oled_layout"];
export const MARCAS = ["trava", "debounce_confirma", "sem_radio", "xinput_completo"];
// Ordem das opções de SOCD (o padrão primeiro).
export const ORDEM_SOCD = [1, 0, 2, 3, 4];
// Alvos em que dois botões físicos iguais geram aviso: direções, B1..R2, L3, R3.
const ALVOS_CONFLITO = 0xfff | (1 << 14) | (1 << 15);

const $ = (id) => document.getElementById(id);
const novo = (tag, props = {}) => Object.assign(document.createElement(tag), props);

// Texto do autoteste de curtos. Aceita o diagnóstico do WebHID (par_a/par_b)
// e o JSON do Wi-Fi (primeiro_par: [a, b] ou null).
export function textoAutoteste(a, t) {
  if (!a) return "";
  const nt = a.nao_testados ? t("naoTestados", P.nomesBotoes(a.nao_testados).join(", ")) : "";
  if (a.estado === P.AUTOTESTE.curto) {
    const [pa, pb] = Array.isArray(a.primeiro_par) ? a.primeiro_par : [a.par_a, a.par_b];
    const par = pa < P.N_BOTOES && pb < P.N_BOTOES ? `${P.BOTOES[pa]} + ${P.BOTOES[pb]}` : "";
    const todos = P.nomesBotoes(a.curtos).join(", ");
    const mais = P.nomesBotoes(a.curtos).length > 2;
    return t("auto3", par || todos) + (par && mais ? ` (${todos})` : "") + nt;
  }
  return t(`auto${a.estado}`) + (a.estado === P.AUTOTESTE.ok ? nt : "");
}

// "Perfil 2" ou "Perfil 2: SF6" (sem repetir o nome padrão).
export const nomePerfil = (t, i, p) => (p.nome === `Perfil ${i + 1}` ? t("perfil", i + 1) : t("perfilNome", i + 1, p.nome));

// Texto da última gravação e da carga no boot (diagnóstico ou JSON).
export function textoGravacao(t, resultado, contador) {
  return t("gravacoesBoot", t(`gravacao${resultado}`) || String(resultado), contador);
}

export function textoCarga(t, estado, perfisRefeitos, globalRefeito) {
  const refeitos = [];
  for (let i = 0; i < P.N_PERFIS; i++) if (perfisRefeitos & (1 << i)) refeitos.push(t("perfil", i + 1));
  if (globalRefeito) refeitos.push(t("cargaGlobal"));
  return t(`carga${estado}`) + (refeitos.length ? t("cargaRefeitos", refeitos.join(", ")) : "");
}

// o: { t, nomes (rótulos dos 17 botões), cfg() (a config em edição),
//      aoMudar() (depois de qualquer mudança), erro(texto) (mensagem de
//      erro da página), idErro (id do alerta para aria-describedby),
//      travado() (a trava não deixa ligar a trava pelo preset) }
export function criarFormulario(o) {
  const { t, nomes } = o;
  const editado = () => Number($("editar").value) || 0;
  const perfil = () => o.cfg().perfis[editado()];

  function preencherSelects() {
    $("modo").replaceChildren(...P.MODOS.map((_, m) => new Option(t(`modo${m}`), String(m))));
    $("jogo_alvo").replaceChildren(...P.REGRAS.map((r) => new Option(t(`jogo${r.id}`), String(r.id))));
    $("socd").replaceChildren(...ORDEM_SOCD.map((s) => new Option(t(`socd${s}`), String(s))));
    $("preset").replaceChildren(...P.PRESETS.map((p, i) =>
      new Option(t("presetEscolha", t(`jogo${p.jogo_alvo}`), t(`socd${p.socd}`), p.nome), String(i))));
  }

  function montarRemap() {
    const corpo = $("remap");
    nomes.forEach((nome, i) => {
      const tr = novo("tr");
      tr.dataset.botao = String(i);
      const th = novo("th", { textContent: nome });
      th.append(novo("span", { className: "visualmente-oculto conflito" }));
      const sel = novo("select");
      sel.dataset.botao = String(i);
      sel.setAttribute("aria-label", t("envia", nome));
      nomes.forEach((n, j) => sel.add(new Option(n, String(j))));
      sel.add(new Option(t("desligado"), String(P.SEM_BOTAO)));
      sel.addEventListener("change", () => {
        perfil().remap[i] = Number(sel.value);
        o.aoMudar();
      });
      const alt = novo("input", { type: "checkbox" });
      alt.dataset.botao = String(i);
      alt.setAttribute("aria-label", t("alterna", nome));
      alt.addEventListener("change", () => {
        const p = perfil();
        p.alternar = (alt.checked ? p.alternar | (1 << i) : p.alternar & ~(1 << i)) >>> 0;
        o.aoMudar();
      });
      const td1 = novo("td");
      td1.append(sel);
      const td2 = novo("td");
      td2.append(alt);
      tr.append(th, td1, td2);
      corpo.append(tr);
    });
  }

  function mostrarPerfil() {
    const p = perfil();
    $("nome").value = p.nome;
    $("ativado").checked = p.ativado;
    $("jogo_alvo").value = String(p.jogo_alvo);
    $("socd").value = String(p.socd);
    $("dpad").value = String(p.dpad);
    $("quatro_direcoes").checked = p.quatro_direcoes;
    for (const sel of $("remap").querySelectorAll("select")) sel.value = String(p.remap[Number(sel.dataset.botao)]);
    for (const c of $("remap").querySelectorAll("input")) c.checked = Boolean(p.alternar & (1 << Number(c.dataset.botao)));
    o.aoMudar();
  }

  function mostrar() {
    const cfg = o.cfg();
    // Build composto (modo 10): opção só para mostrar o que está no controle.
    const composto = $("modo").querySelector(`option[value="${P.MODO_COMPOSTO}"]`);
    if (cfg.modo === P.MODO_COMPOSTO && !composto) $("modo").add(new Option(t("modoComposto"), String(P.MODO_COMPOSTO)));
    if (cfg.modo !== P.MODO_COMPOSTO && composto) composto.remove();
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

  // Partes do "marcarEstado" que não dependem do transporte: nomes dos
  // perfis, perfil ativo x desativado, avisos de regra, SOCD proibido e
  // conflitos do remapeamento.
  function atualizar() {
    const cfg = o.cfg();
    if (!cfg) return;
    $("ativado").disabled = editado() === cfg.ativo;
    for (const op of $("ativo").options) {
      const i = Number(op.value);
      op.disabled = !cfg.perfis[i].ativado;
      op.textContent = nomePerfil(t, i, cfg.perfis[i]);
    }
    for (const op of $("editar").options) {
      const i = Number(op.value);
      op.textContent = nomePerfil(t, i, cfg.perfis[i]) + (cfg.perfis[i].ativado ? "" : ` (${t("desativado")})`);
    }
    const itens = [];
    cfg.perfis.forEach((p, i) => {
      for (const nome of P.nomesAvisos(P.conformidade(p))) itens.push(t("avisoPerfil", nomePerfil(t, i, p), t(nome)));
    });
    $("avisos").replaceChildren(...itens.map((x) => novo("li", { textContent: x })));
    const p = perfil();
    const regra = P.REGRAS[p.jogo_alvo] || P.REGRAS[0];
    for (const op of $("socd").options) {
      const s = Number(op.value);
      op.textContent = t(`socd${s}`) + (regra.socd_permitidos.includes(s) ? "" : ` — ${t("proibido")}`);
    }
    // Linhas que mandam o mesmo alvo, com texto escondido para leitor de
    // tela ("conflito com X").
    const quem = new Map();
    p.remap.forEach((alvo, i) => {
      if (alvo < P.N_BOTOES && ALVOS_CONFLITO & (1 << alvo)) quem.set(alvo, [...(quem.get(alvo) || []), i]);
    });
    for (const tr of $("remap").rows) {
      const i = Number(tr.dataset.botao);
      const outros = (quem.get(p.remap[i]) || []).filter((k) => k !== i);
      tr.classList.toggle("ruim", outros.length > 0);
      tr.querySelector(".conflito").textContent = outros.length ? t("conflito", outros.map((k) => nomes[k]).join(", ")) : "";
    }
  }

  // Marca os campos inválidos (aria-invalid + aria-describedby para o
  // alerta) e põe o foco no primeiro. Campos de perfil trocam o perfil em
  // edição. Devolve o texto do erro ("" sem erro).
  function marcarInvalidos(lista) {
    for (const el of document.querySelectorAll("[aria-invalid]")) el.removeAttribute("aria-invalid");
    if (!lista.length) return "";
    const rotulos = [];
    let primeiro = null;
    for (const campo of lista) {
      const m = /^perfis\.(\d)\.(\w+)$/.exec(campo);
      let el;
      if (m) {
        rotulos.push(t(`campo_${m[2]}`, Number(m[1]) + 1));
        if (!primeiro) {
          $("editar").value = m[1];
          mostrarPerfil();
        }
        el = String(editado()) === m[1] ? $({ ativado: "ativado", nome: "nome" }[m[2]] || "remap") : null;
      } else {
        rotulos.push(t(`campo_${campo}`));
        el = $(campo);
      }
      if (el) {
        el.setAttribute("aria-invalid", "true");
        el.setAttribute("aria-describedby", o.idErro);
        if (!primeiro) primeiro = el;
      }
    }
    if (primeiro) {
      const det = primeiro.closest("details");
      if (det) det.open = true;
      primeiro.focus();
    }
    return t("foraFaixa", rotulos.join("; "));
  }

  // Ouvintes dos campos. `aoPreset(i)` recebe o perfil em que o preset caiu.
  function ligar(aoPreset) {
    const limpar = (el) => el.removeAttribute("aria-invalid");
    for (const k of NUMEROS) {
      $(k).addEventListener("input", () => {
        const v = $(k).value === "" ? -1 : Number($(k).value);
        o.cfg()[k] = Number.isInteger(v) ? v : -1; // fora da faixa: o salvar recusa
        limpar($(k));
        o.aoMudar();
      });
    }
    for (const k of MARCAS) $(k).addEventListener("change", () => { o.cfg()[k] = $(k).checked; o.aoMudar(); });
    $("nome_usb").addEventListener("input", () => { o.cfg().nome_usb = $("nome_usb").value; limpar($("nome_usb")); o.aoMudar(); });
    $("nome").addEventListener("input", () => { perfil().nome = $("nome").value; limpar($("nome")); o.aoMudar(); });
    $("ativado").addEventListener("change", () => {
      if (editado() === o.cfg().ativo && !$("ativado").checked) {
        $("ativado").checked = true;
        o.erro(t("ativoDesativado"));
        return;
      }
      perfil().ativado = $("ativado").checked;
      limpar($("ativado"));
      o.aoMudar();
    });
    $("jogo_alvo").addEventListener("change", () => { perfil().jogo_alvo = Number($("jogo_alvo").value); o.aoMudar(); });
    $("socd").addEventListener("change", () => { perfil().socd = Number($("socd").value); o.aoMudar(); });
    $("dpad").addEventListener("change", () => { perfil().dpad = Number($("dpad").value); o.aoMudar(); });
    $("quatro_direcoes").addEventListener("change", () => { perfil().quatro_direcoes = $("quatro_direcoes").checked; o.aoMudar(); });
    $("identidade").addEventListener("click", () => {
      perfil().remap = P.perfilPadrao().remap;
      mostrarPerfil();
    });
    $("editar").addEventListener("change", mostrarPerfil);
    $("aplicar-preset").addEventListener("click", () => {
      const i = editado();
      const novoCfg = P.aplicarPreset(o.cfg(), i, P.PRESETS[Number($("preset").value)], $("preset-trava").checked && !o.travado());
      o.definir(novoCfg);
      mostrar();
      $("editar").value = String(i);
      mostrarPerfil();
      if (aoPreset) aoPreset(i);
    });
  }

  return { preencherSelects, montarRemap, mostrarPerfil, mostrar, atualizar, marcarInvalidos, ligar, editado, perfil };
}
