// Relato de hardware sem copiar à mão (A-P2.48): o configurador já lê
// versão, build, elf, modo, polling e diagnóstico; aqui eles viram um texto
// e uma URL de issue nova com o formulário .github/ISSUE_TEMPLATE/
// 2-relato-hardware.yml pré-preenchido (campos `versao` e `anexos`). Só
// monta texto: nada é enviado sem o usuário clicar e revisar no GitHub.
// Lógica pura, testada em node (firmware/web/test/relato.test.js).

export const REPO = "https://github.com/AlanMartines/arcade-controller-leverless-using-esp32";
export const MODELO = "2-relato-hardware.yml";
// URLs muito longas são cortadas por navegadores e pelo GitHub.
export const MAX_URL = 7000;

const linha = (k, v) => `${k}: ${v === undefined || v === null || v === "" ? "–" : v}`;

// d: { produto, versao, build, elf, modo, protocolo, estat, diag, navegador }
export function textoDiagnostico(d) {
  const e = d.estat || {};
  const g = d.diag || {};
  const a = g.autoteste || {};
  const linhas = [
    "Diagnóstico copiado pelo configurador (docs/configurar):",
    linha("controle", d.produto),
    linha("firmware", d.versao),
    linha("protocolo", d.protocolo),
    linha("build", d.build || g.build),
    linha("elf_sha256", d.elf || g.elf_sha256),
    linha("modo USB", d.modo),
    linha("polling (pedidos/s)", e.pollings_s),
    linha("intervalo entre entregas p99 (µs)", e.polling_p99_us),
    linha("laço p50/p99/máx (µs)", e.laco ? `${e.laco.p50}/${e.laco.p99}/${e.laco.max}` : ""),
    linha("aperto → USB p50/p99/máx (µs)", e.aperto && e.aperto.n ? `${e.aperto.p50}/${e.aperto.p99}/${e.aperto.max}` : ""),
    linha("menor heap livre (B)", e.heap_min),
    linha("ligado há (s)", e.ligado_s),
    linha("estado do diagnóstico", g.estado),
    linha("entrada presa (máscara, motivo)", g.presa_mascara ? `${g.presa_mascara}, ${g.presa_motivo}` : "nenhuma"),
    linha("autoteste (estado, curtos, não testados)", a.estado !== undefined ? `${a.estado}, ${a.curtos}, ${a.nao_testados}` : ""),
    linha("última gravação, gravações desde o boot", g.gravacao !== undefined ? `${g.gravacao}, ${g.gravacoes}` : ""),
    linha("carga no boot (estado, perfis refeitos, global)", g.carga ? `${g.carga.estado}, ${g.carga.perfis_refeitos}, ${g.carga.global_refeito}` : ""),
    linha("maior pausa ao gravar (µs)", g.gravacao_max_us),
    linha("GPIOs reconfigurados", g.gpio_divergencias),
    linha("navegador", d.navegador),
  ];
  return linhas.join("\n");
}

// URL de issue nova com o formulário do relato preenchido.
export function urlRelato(texto, versao, titulo = "[relato] ") {
  const q = new URLSearchParams({ template: MODELO, title: titulo, versao: versao || "", anexos: `\`\`\`\n${texto}\n\`\`\`` });
  let url = `${REPO}/issues/new?${q}`;
  if (url.length > MAX_URL) {
    q.set("anexos", "(diagnóstico longo demais para a URL: cole aqui o texto copiado pelo configurador)");
    url = `${REPO}/issues/new?${q}`;
  }
  return url;
}
