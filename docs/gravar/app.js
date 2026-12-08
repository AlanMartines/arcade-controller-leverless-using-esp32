// Confere se o manifest e o binário existem antes de mostrar o botão de gravar.
// O ESP Web Tools só baixa o firmware depois de abrir a porta serial; sem esta
// checagem, um .bin ausente só apareceria como erro no meio da gravação.

const instalador = document.getElementById("instalador");
const status = document.getElementById("status");
const versao = document.getElementById("versao");

function avisar(texto) {
  status.textContent = texto;
  status.hidden = false;
}

async function existe(url) {
  try {
    const resp = await fetch(url, { method: "HEAD", cache: "no-store" });
    return resp.ok;
  } catch {
    return false;
  }
}

async function conferir() {
  let manifest;
  try {
    const resp = await fetch("manifest.json", { cache: "no-store" });
    if (!resp.ok) throw new Error(`HTTP ${resp.status}`);
    manifest = await resp.json();
  } catch (erro) {
    instalador.hidden = true;
    versao.textContent = "indisponível";
    avisar(`Não foi possível ler o manifest.json (${erro.message}).`);
    return;
  }

  versao.textContent = manifest.version || "?";

  const partes = (manifest.builds || []).flatMap((b) => b.parts || []);
  const faltando = [];
  for (const parte of partes) {
    if (!(await existe(new URL(parte.path, new URL("manifest.json", location.href))))) {
      faltando.push(parte.path);
    }
  }

  if (partes.length === 0 || faltando.length > 0) {
    instalador.hidden = true;
    avisar(
      "O firmware ainda não foi publicado nesta página" +
        (faltando.length ? ` (falta ${faltando.join(", ")})` : "") +
        ". Baixe o .bin na página de versões do repositório ou gere com firmware/tools/gerar_bin_web.sh.",
    );
  }
}

conferir();
