// Gravador web: idioma (pt-BR ou inglês, pelo navigator.language) e conferência
// do manifest e das partes antes de mostrar o botão de gravar.
// O ESP Web Tools só baixa o firmware depois de abrir a porta serial; sem esta
// checagem, uma parte ausente só apareceria como erro no meio da gravação.

// --- Idioma -----------------------------------------------------------------
// O português está no próprio HTML. Aqui ficam as mensagens do script nos dois
// idiomas e os textos em inglês dos elementos marcados com data-i18n (texto
// fixo desta página, nada que venha de fora).

const TEXTOS = {
  pt: {
    "doc-titulo": "Leverless ESP32-S3 — gravar o firmware",
    indisponivel: "indisponível",
    "manifest-erro": (erro) => `Não foi possível ler o manifest.json (${erro}).`,
    "sem-firmware": (faltando) =>
      "O firmware ainda não foi publicado nesta página" +
      (faltando ? ` (falta ${faltando})` : "") +
      ". Baixe os arquivos na página de versões do repositório ou gere com firmware/tools/gerar_bin_web.sh.",
  },
  en: {
    "doc-titulo": "Leverless ESP32-S3 — flash the firmware",
    indisponivel: "unavailable",
    "manifest-erro": (erro) => `Could not read manifest.json (${erro}).`,
    "sem-firmware": (faltando) =>
      "The firmware has not been published on this page yet" +
      (faltando ? ` (missing ${faltando})` : "") +
      ". Download the files from the repository releases page or build them with firmware/tools/gerar_bin_web.sh.",

    titulo: "Flash the firmware from the browser",
    sub: "Leverless ESP32-S3 · version",
    instalar: "Install",
    botao: "Connect and flash",
    "sem-serial":
      "This browser cannot access the serial port. Use <strong>Chrome</strong> or <strong>Edge</strong> " +
      "(on a computer, or on Android with an OTG cable) or <strong>Firefox 151</strong> or newer. " +
      "No browser on iPhone or iPad has Web Serial.",
    "sem-https": "Flashing only works on HTTPS pages (or on <code>localhost</code>).",
    passos: "Step by step",
    "passo-navegador":
      "Use <strong>Chrome</strong> or <strong>Edge</strong> on a computer (Windows, macOS or Linux), " +
      "<strong>Firefox 151</strong> or newer, or <strong>Chrome on Android</strong> with an OTG cable. " +
      "Safari and every browser on iPhone or iPad lack Web Serial.",
    "passo-porta":
      "Plug the cable into the USB-C port labelled <strong>COM</strong> (<strong>UART</strong> on some boards). " +
      "The other port, labelled <strong>USB</strong>, is the ESP32-S3 native USB, where the controller runs; " +
      "to flash through it, see <em>Update through the USB port</em> below.",
    "passo-conectar": "Click <em>Connect and flash</em>, pick the board's serial port in the list and confirm.",
    "passo-boot":
      "If the board does not enter flashing mode (connection error or timeout): hold the <strong>BOOT</strong> " +
      "button, press and release <strong>RST</strong> (or replug the cable), release BOOT and try again.",
    "passo-fim": "When it finishes, plug the cable into the <strong>USB</strong> port to use the controller.",
    "nota-driver":
      "The COM port uses a USB-serial converter (CH343 or CH340). If it does not show up in the list, " +
      "install the vendor driver (on Windows and macOS; Linux already has it in the kernel).",
    "nota-nvs":
      "Flashing writes the bootloader, the partition table and the application, each at its own address, " +
      "and does not touch the configuration area (NVS): profiles, mapping and the Wi-Fi password stay. " +
      "Tick <em>erase device</em> only on the first install; on an update, erasing resets the configuration.",
    "usb-titulo": "Update through the USB port (without opening the case)",
    "usb-1":
      'With the controller on the <strong>USB</strong> port, open the <a href="../configurar/">configurator</a> ' +
      "and click <em>Update firmware</em>.",
    "usb-2":
      "The controller asks for confirmation: <strong>hold Start for 2 s</strong> within 10 s. Otherwise nothing " +
      "changes. With the lock (tournament mode) on, the command is refused.",
    "usb-3":
      "The controller restarts in flashing mode and the USB port shows up as a serial port. Come back to this " +
      "page, click <em>Connect and flash</em> and pick that port.",
    "usb-4": "When it finishes, unplug and replug the cable.",
    "usb-nota":
      "Only works with firmware that already has this command (versions after 2.1.0). With older ones, or if " +
      "anything goes wrong, use the <strong>COM</strong>/<strong>UART</strong> port as in the steps above.",
    "link-configurar": "Configurator",
    "link-3d": "3D model of the controller",
    "link-repo": "GitHub repository",
    "link-releases": "Releases",
    rodape:
      'Flashing done with <a href="https://github.com/esphome/esp-web-tools">ESP Web Tools</a> ' +
      '(Apache-2.0, <a href="vendor/esp-web-tools/LICENSE-esp-web-tools.txt">license</a>), served by this page itself. ' +
      'The firmware includes the Arduino core (LGPL-2.1) and ESP-IDF (Apache-2.0): ' +
      '<a href="https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/blob/main/THIRD_PARTY_NOTICES.txt">third-party notices</a> and <a href="https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/tree/main/LICENSES">license texts</a>; ' +
      'the source code is the version tag in the repository.',
  },
};

// ?lang=pt|en manda (A-P3.40, igual às outras páginas); sem ele, o navegador.
const IDIOMA = (() => {
  const pedido = (new URLSearchParams(location.search).get("lang") || "").slice(0, 2).toLowerCase();
  if (pedido === "pt" || pedido === "en") return pedido;
  return (navigator.languages?.[0] || navigator.language || "pt").toLowerCase().startsWith("pt") ? "pt" : "en";
})();

function t(chave, ...args) {
  const texto = TEXTOS[IDIOMA][chave] ?? TEXTOS.pt[chave] ?? chave;
  return typeof texto === "function" ? texto(...args) : texto;
}

function traduzirPagina() {
  if (IDIOMA === "pt") return;
  document.documentElement.lang = "en";
  // As outras páginas do site abrem no mesmo idioma.
  for (const a of document.querySelectorAll('a[href^="../"]')) {
    a.href = `${a.getAttribute("href")}?lang=en`;
  }
  document.title = t("doc-titulo");
  for (const el of document.querySelectorAll("[data-i18n]")) {
    const texto = TEXTOS.en[el.dataset.i18n];
    // Só texto fixo deste arquivo (com <strong>, <em>, <a> e <code>).
    if (typeof texto === "string") el.innerHTML = texto;
  }
}

// --- Conferência do manifest ------------------------------------------------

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
    versao.textContent = t("indisponivel");
    avisar(t("manifest-erro", erro.message));
    return;
  }

  versao.textContent = manifest.version || "?";

  const partes = (manifest.builds || []).flatMap((b) => b.parts || []);
  const base = new URL("manifest.json", location.href);
  const resultados = await Promise.all(partes.map((parte) => existe(new URL(parte.path, base))));
  const faltando = partes.filter((_, i) => !resultados[i]).map((parte) => parte.path);

  if (partes.length === 0 || faltando.length > 0) {
    instalador.hidden = true;
    avisar(t("sem-firmware", faltando.join(", ")));
  }
}

traduzirPagina();
conferir();
