// Service worker do configurador (PWA): guarda só os arquivos desta página
// para abrir sem rede. Nunca guarda binários do gravador nem o manifest de
// versões (o aviso de firmware novo precisa da rede). Rede primeiro: com
// rede, sempre a versão nova; sem rede, a do cache. VERSAO é o hash do
// conteúdo dos ARQUIVOS, escrito por firmware/tools/gerar_pagina.py (não
// edite à mão); o teste node confere que todo módulo importado está na lista.
const VERSAO = "configurar-b5bed545d62c";
const ARQUIVOS = [
  "./", "./index.html", "./app.js", "./protocolo.js", "./textos.js", "./textos-configurador.js", "./controle.js",
  "./formulario.js", "./hid.js", "./relato.js",
  "./estilo.css", "./manifest.webmanifest", "./icone.svg", "../gravar/estilo.css", "../esquema_ligacao.svg",
];
const URLS = new Set(ARQUIVOS.map((a) => new URL(a, self.location).href));

self.addEventListener("install", (e) => {
  e.waitUntil(caches.open(VERSAO).then((c) => c.addAll(ARQUIVOS)).then(() => self.skipWaiting()));
});

self.addEventListener("activate", (e) => {
  e.waitUntil(caches.keys()
    .then((chaves) => Promise.all(chaves.filter((k) => k !== VERSAO).map((k) => caches.delete(k))))
    .then(() => self.clients.claim()));
});

self.addEventListener("fetch", (e) => {
  const url = new URL(e.request.url);
  url.search = "";
  if (e.request.method !== "GET" || !URLS.has(url.href)) return; // o resto vai direto para a rede
  e.respondWith(fetch(e.request).then((r) => {
    if (r.ok) {
      const copia = r.clone();
      caches.open(VERSAO).then((c) => c.put(url.href, copia));
    }
    return r;
  }).catch(() => caches.match(url.href)));
});
