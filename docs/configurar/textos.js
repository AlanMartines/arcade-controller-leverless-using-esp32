// ARQUIVO GERADO por firmware/tools/gerar_pagina.py a partir de
// firmware/web/textos.js: edite lá e gere de novo.
// Textos comuns às duas páginas (Wi-Fi e configurador WebHID), em pt-BR e
// inglês, e as funções de idioma. FONTE ÚNICA: firmware/web/textos.js;
// firmware/tools/gerar_pagina.py embute este arquivo e copia para
// docs/configurar/textos.js (nunca edite a cópia).
//
// Sem innerHTML (Trusted Types): o texto aceita só **negrito** e `código`,
// que preencher() transforma em nós do DOM.

export const IDIOMAS = ["pt", "en"];

// Chave: [pt, en]. {0}, {1}... são trocados pelos argumentos de t().
export const COMUNS = {
  modo0: ["HID / DirectInput (PC, configurável)", "HID / DirectInput (PC, configurable)"],
  modo1: ["XInput (Xbox 360 no PC)", "XInput (Xbox 360 on PC)"],
  modo2: ["Nintendo Switch", "Nintendo Switch"],
  modo3: ["Teclado (setas e teclas do GP2040-CE)", "Keyboard (arrows and GP2040-CE keys)"],
  modo4: ["Astro City Mini", "Astro City Mini"],
  modo5: ["Egret II Mini", "Egret II Mini"],
  modo6: ["NEOGEO mini", "NEOGEO mini"],
  modo7: ["Mega Drive Mini (Genesis Mini)", "Mega Drive Mini (Genesis Mini)"],
  modo8: ["PC Engine mini (TurboGrafx-16 mini)", "PC Engine mini (TurboGrafx-16 mini)"],
  modo9: ["PlayStation Classic", "PlayStation Classic"],
  modoCurto0: ["HID", "HID"], modoCurto1: ["XInput", "XInput"], modoCurto2: ["Switch", "Switch"],
  modoCurto3: ["Teclado", "Keyboard"], modoCurto4: ["Astro City Mini", "Astro City Mini"],
  modoCurto5: ["Egret II Mini", "Egret II Mini"], modoCurto6: ["NEOGEO mini", "NEOGEO mini"],
  modoCurto7: ["Mega Drive Mini", "Mega Drive Mini"], modoCurto8: ["PC Engine mini", "PC Engine mini"],
  modoCurto9: ["PlayStation Classic", "PlayStation Classic"],
  socd0: ["Cima prioritário", "Up priority"],
  socd1: ["Neutro", "Neutral"],
  socd2: ["Última vence", "Last wins"],
  socd3: ["Primeira vence", "First wins"],
  socd4: ["Bypass (sem limpeza)", "Bypass (no cleaning)"],
  jogo0: ["Livre (sem regra)", "Free (no rule)"],
  jogo1: ["SF6 (CPT 2026)", "SF6 (CPT 2026)"],
  jogo2: ["Tekken 8 (TWT/EWC 2026)", "Tekken 8 (TWT/EWC 2026)"],
  jogo3: ["2XKO", "2XKO"],
  jogo4: ["Fatal Fury CotW (SWC 2026)", "Fatal Fury CotW (SWC 2026)"],
  jogo5: ["Outros jogos na EVO", "Other games at EVO"],
  jogo6: ["Outros SNK (SWC 2026)", "Other SNK (SWC 2026)"],
  proibido: ["proibido pela regra do jogo-alvo", "banned by the target game's rule"],
  DIRECAO_DUPLICADA: ["duas entradas físicas mandam a mesma direção (proibido no 2XKO e no SNK)",
    "two physical inputs send the same direction (banned at 2XKO and SNK)"],
  ATAQUE_DUPLICADO: ["dois botões físicos mandam o mesmo ataque (proibido no 2XKO e no SNK)",
    "two physical buttons send the same attack (banned at 2XKO and SNK)"],
  DIRECAO_E_ALAVANCA: ["direção nos botões e na alavanca ao mesmo tempo", "direction on both buttons and lever"],
  MODO_4_DIRECOES: ["modo 4 direções ligado num jogo-alvo que o proíbe (SF6/CPT, Fatal Fury e outros jogos SNK: desativa entradas)",
    "4-way mode on with a target game that bans it (SF6/CPT, Fatal Fury and other SNK games: it disables inputs)"],
  SOCD_FORA_DA_REGRA: ["o SOCD não é o que a regra do jogo-alvo aceita", "SOCD is not what the target game's rule accepts"],
  TOGGLE_ATIVO: ["há botão em modo alternar (toggle); confira a regra do evento",
    "a button is in toggle mode; check the event's rules"],
  perfil: ["Perfil {0}", "Profile {0}"],
  perfilNome: ["Perfil {0}: {1}", "Profile {0}: {1}"],
  desativado: ["desativado", "disabled"],
  desligado: ["Desligado", "Off"],
  seguro: ["Modo seguro: o controle travou 3 vezes seguidas e subiu com a configuração padrão só na memória.",
    "Safe mode: the controller crashed 3 times in a row and started with the default settings in memory only."],
  somenteLeitura: ["A configuração gravada é de um firmware mais novo: o controle não grava nada por cima. Atualize o firmware.",
    "The stored settings come from a newer firmware: the controller won't write over them. Update the firmware."],
  bypass: ["SOCD Bypass ativo: direções opostas passam sem limpeza (proibido na EVO e na maioria dos torneios).",
    "SOCD Bypass on: opposite directions pass uncleaned (banned at EVO and most tournaments)."],
  restaurada: ["A configuração foi restaurada da cópia de segurança (a principal sumiu da flash). Confira e salve.",
    "Settings were restored from the backup copy (the main one was missing from flash). Check and save."],
  travaChave: ["Trava pela chave: a chave LOCK do controle está fechada. Abra a chave para destravar.",
    "Locked by the switch: the controller's LOCK switch is closed. Open it to unlock."],
  presa: ["Entrada presa: {0} ({1}). Confira o fio e o microswitch.", "Stuck input: {0} ({1}). Check the wire and the microswitch."],
  presa1: ["apertado desde que ligou", "held since power-on"],
  presa2: ["sem mudar há mais de 10 min", "unchanged for over 10 min"],
  travamento: ["O controle travou desde a última atualização e guardou um relatório. Copie e mande numa issue; depois apague.",
    "The controller crashed since the last update and kept a report. Copy it into an issue, then erase it."],
  auto0: ["nunca rodou", "never run"],
  auto1: ["rodando…", "running…"],
  auto2: ["nenhum curto entre os botões", "no short between buttons"],
  auto3: ["curto entre {0}", "short between {0}"],
  auto4: ["não deu para testar (botão apertado ou preso): solte tudo e rode de novo",
    "could not test (a button is held or stuck): release everything and run again"],
  auto5: ["recusado: a trava está ligada", "refused: the lock is on"],
  naoTestados: [" Não testados: {0}.", " Not tested: {0}."],
  semRadio: ["SEM RADIO: o modo Wi-Fi não sobe (só o cabo USB configura).",
    "NO RADIO: Wi-Fi mode won't start (only the USB cable configures)."],
  copiado: ["Copiado.", "Copied."],
  // Formulário comum (formulario.js).
  modoComposto: ["XInput composto (experimental)", "Composite XInput (experimental)"],
  avisoComposto: ["Firmware do build experimental (XInput composto): esta página mostra a configuração, mas não salva. Use o menu da tela ou o firmware normal.",
    "Experimental build firmware (composite XInput): this page shows the settings but doesn't save them. Use the screen menu or the regular firmware."],
  presetEscolha: ["{0}: {1}, nome \"{2}\"", "{0}: {1}, name \"{2}\""],
  avisoPerfil: ["{0} — {1}", "{0} — {1}"],
  conflito: [" (conflito com {0})", " (conflicts with {0})"],
  envia: ["{0} envia", "{0} sends"],
  alterna: ["{0} alterna", "{0} toggles"],
  ativoDesativado: ["O perfil ativo não pode ficar desativado.", "The active profile can't be disabled."],
  foraFaixa: ["Corrija os campos marcados: {0}.", "Fix the marked fields: {0}."],
  campo_modo: ["modo USB", "USB mode"], campo_ativo: ["perfil ativo", "active profile"],
  campo_orientacao: ["orientação", "orientation"], campo_debounce_us: ["debounce (0 a 10000)", "debounce (0 to 10000)"],
  campo_layout_hid: ["ordem HID", "HID order"], campo_oled_contraste: ["contraste (0 a 255)", "contrast (0 to 255)"],
  campo_oled_apagar_min: ["apagar a tela (0 a 120)", "screen off (0 to 120)"], campo_oled_layout: ["tela de jogo", "game screen"],
  campo_xinput_subtipo: ["tipo no XInput", "XInput type"],
  campo_nome_usb: ["nome USB (até 19 letras sem acento)", "USB name (up to 19 letters, no accents)"],
  campo_nome: ["nome do perfil {0} (1 a 11 letras sem acento)", "profile {0} name (1 to 11 letters, no accents)"],
  campo_ativado: ["perfil {0} desativado sendo o ativo", "profile {0} is disabled but active"],
  campo_alternar: ["alternar do perfil {0}", "profile {0} toggle"],
  // Recusa pela trava: o mesmo texto nas duas páginas (A-P2.18).
  recusaTrava: ["recusado: a trava (modo torneio) está ligada. Ela só desliga no controle: segure S1 + S2 + A1 por 2 s; se a chave LOCK estiver fechada, abra a chave.",
    "refused: the lock (tournament mode) is on. It only turns off on the controller: hold S1 + S2 + A1 for 2 s; if the LOCK switch is closed, open it."],
  // Gravação e carga no boot (diagnóstico 10 e /api/estado; A-P2.8).
  gravacao0: ["nenhuma desde que ligou", "none since power-on"],
  gravacao1: ["pendente (espera ~1,5 s sem apertar nada)", "pending (waits ~1.5 s with nothing pressed)"],
  gravacao2: ["gravada", "saved"],
  gravacao3: ["falhou: erro ao gravar a flash (NVS)", "failed: flash (NVS) write error"],
  gravacao4: ["recusada: modo seguro (nada é gravado)", "refused: safe mode (nothing is saved)"],
  gravacao5: ["recusada: somente leitura (a config gravada é de um firmware mais novo)",
    "refused: read-only (the stored settings come from a newer firmware)"],
  gravacoesBoot: ["{0} ({1} desde que ligou)", "{0} ({1} since power-on)"],
  carga0: ["normal", "normal"],
  carga1: ["recuperada: parte da config estava inválida e voltou ao padrão", "recovered: part of the settings was invalid and went back to default"],
  carga2: ["vazia: começou com o padrão de fábrica", "empty: started with factory defaults"],
  carga3: ["inválida: começou com o padrão de fábrica", "invalid: started with factory defaults"],
  carga4: ["de um firmware mais novo (somente leitura)", "from a newer firmware (read-only)"],
  cargaRefeitos: [" Refeitos: {0}.", " Rebuilt: {0}."],
  cargaGlobal: ["ajustes globais", "global settings"],
  semCopiaAB: ["Sem partição da cópia de segurança (spiffs): se a configuração principal se perder, não há de onde restaurar. Grave pelo gravador do site ou use o esquema de partição com spiffs.",
    "No backup-copy partition (spiffs): if the main settings get lost, there is nothing to restore from. Flash with the site's flasher or use a partition scheme with spiffs."],
  gravacaoFalhouAlerta: ["Última gravação da configuração: {0}. O controle segue com a configuração anterior.",
    "Last settings save: {0}. The controller keeps the previous settings."],
  elfOutro: ["O relatório é de outro firmware (elf {0}): para o addr2line, use o .elf dessa versão.",
    "The report comes from another firmware (elf {0}): for addr2line, use that version's .elf."],
  copieVoce: ["Texto no campo abaixo, já selecionado: copie com o menu.", "Text is in the box below, selected: copy it with the menu."],
};

// Idioma: ?lang=pt|en manda; senão o do navegador (pt* → pt, resto → en).
export function escolherIdioma(busca = globalThis.location ? location.search : "",
  preferidos = globalThis.navigator ? (navigator.languages || [navigator.language]) : []) {
  const pedido = new URLSearchParams(busca).get("lang");
  if (pedido && IDIOMAS.includes(pedido.slice(0, 2).toLowerCase())) return pedido.slice(0, 2).toLowerCase();
  const p = String((preferidos && preferidos[0]) || "pt").toLowerCase();
  return p.startsWith("pt") ? "pt" : "en";
}

// t(chave, ...args) procurando nos dicionários na ordem dada. Chave que não
// existe devolve a própria chave (o teste node acusa antes de chegar aqui).
export function criarT(lang, ...dicionarios) {
  const k = lang === "en" ? 1 : 0;
  return (chave, ...args) => {
    for (const d of dicionarios) {
      if (d[chave]) return d[chave][k].replace(/\{(\d)\}/g, (_, n) => String(args[Number(n)] ?? ""));
    }
    return chave;
  };
}

// Põe o texto no elemento como nós do DOM: **x** vira <strong>, `x` vira
// <code>. Nada de innerHTML.
export function preencher(el, texto) {
  const doc = el.ownerDocument;
  const partes = [];
  const re = /\*\*([^*]+)\*\*|`([^`]+)`/g;
  let ultimo = 0;
  for (let m = re.exec(texto); m; m = re.exec(texto)) {
    if (m.index > ultimo) partes.push(doc.createTextNode(texto.slice(ultimo, m.index)));
    const n = doc.createElement(m[1] !== undefined ? "strong" : "code");
    n.textContent = m[1] !== undefined ? m[1] : m[2];
    partes.push(n);
    ultimo = re.lastIndex;
  }
  if (ultimo < texto.length) partes.push(doc.createTextNode(texto.slice(ultimo)));
  el.replaceChildren(...partes);
}

// Troca os textos fixos do HTML (data-t, data-t-rotulo = aria-label,
// data-t-dica = title) pelos do idioma. Em pt o HTML já está certo.
export function traduzirPagina(raiz, lang, htmlEn) {
  raiz.documentElement.lang = lang === "en" ? "en" : "pt-BR";
  if (lang !== "en") return;
  for (const el of raiz.querySelectorAll("[data-t]")) {
    const en = htmlEn[el.dataset.t];
    if (en) preencher(el, en);
  }
  for (const el of raiz.querySelectorAll("[data-t-rotulo]")) {
    const en = htmlEn[el.dataset.tRotulo];
    if (en) el.setAttribute("aria-label", en);
  }
  for (const el of raiz.querySelectorAll("[data-t-dica]")) {
    const en = htmlEn[el.dataset.tDica];
    if (en) el.title = en;
  }
}
