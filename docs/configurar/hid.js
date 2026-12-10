// Conexão WebHID comum às páginas do site (configurador, overlay e treino;
// A-P3.43): o mesmo critério para reconhecer o controle e a mesma
// reconexão automática. O controle é reconhecido pelo VID (Espressif 303a
// ou pid.codes 1209, o build composto de teste) E pela coleção de
// configuração (usage page 0xFF00): com várias interfaces do mesmo VID
// permitidas, só a nossa abre.

export const PAGINA_CONFIG = 0xff00;
export const VIDS = [0x303a, 0x1209];
export const FILTROS = VIDS.map((vendorId) => ({ vendorId, usagePage: PAGINA_CONFIG }));

export const ehNosso = (d) => Boolean(d) && VIDS.includes(d.vendorId) &&
  (d.collections || []).some((c) => c.usagePage === PAGINA_CONFIG);

// Gamepad API: o id traz o VID em hexadecimal ("... Vendor: 303a ...",
// "303a-4005-...").
export const padNosso = (id) => /(^|[^0-9a-f])(303a|1209)([^0-9a-f]|$)/i.test(String(id));

// Pede o controle ao usuário (gesto obrigatório) e devolve o HIDDevice ou null.
export async function pedir(hid = navigator.hid) {
  const lista = await hid.requestDevice({ filters: FILTROS });
  return lista.find(ehNosso) || lista[0] || null;
}

// Reabre sozinho o que o usuário já permitiu e segue conexões e quedas.
// o: { atual() (o HIDDevice aberto ou null), abrir(d), perdeu(d), quando()
//      (opcional: false = não abrir agora, ex.: outra fonte escolhida) }
export function conectarAuto(o, hid = navigator.hid) {
  const pode = () => !o.quando || o.quando();
  hid.addEventListener("disconnect", (e) => {
    if (e.device === o.atual()) o.perdeu(e.device);
  });
  hid.addEventListener("connect", (e) => {
    if (!o.atual() && pode() && ehNosso(e.device)) o.abrir(e.device);
  });
  return reabrir(o, hid);
}

// Abre o primeiro controle já permitido (getDevices), se houver.
export async function reabrir(o, hid = navigator.hid) {
  if (!pode(o)) return null;
  const d = (await hid.getDevices()).find(ehNosso);
  if (d && !o.atual()) await o.abrir(d);
  return d || null;
}

function pode(o) {
  return !o.quando || o.quando();
}
