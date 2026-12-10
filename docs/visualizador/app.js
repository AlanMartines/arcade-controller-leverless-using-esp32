// Visualizador do controle leverless: Three.js local + leitor de GLB próprio.

import {
  Box3, Color, DirectionalLight, HemisphereLight, Mesh, MeshStandardMaterial,
  PCFShadowMap, PerspectiveCamera, CircleGeometry, Scene, Sphere, Vector3, WebGLRenderer,
} from './vendor/three.module.js';
import { baixarModelo, lerGLB, limitesDosFios } from './leitor_glb.js';
import { Orbita } from './orbita.js';
import { escolherIdioma, criarT, traduzirPagina } from '../configurar/textos.js';
import { HTML_EN, TX } from './textos.js';

const LANG = escolherIdioma();
const t = criarT(LANG, TX);
traduzirPagina(document, LANG, HTML_EN);

const params = new URLSearchParams(location.search);
// Duas versões do mesmo projeto: ?versao=alavanca abre o arcade stick.
const VERSOES = {
  leverless: {
    modelo: 'leverless.glb.gz',
    titulo: 'Leverless ESP32-S3',
    sub: t('subLeverless'),
  },
  alavanca: {
    modelo: 'arcade_stick.glb.gz',
    titulo: 'Arcade stick ESP32-S3',
    sub: t('subAlavanca'),
  },
};
const VERSAO = params.get('versao') === 'alavanca' ? 'alavanca' : 'leverless';
const MODELO = VERSOES[VERSAO].modelo;
// Quanto cada peça sobe no modo "Abrir" (metros). A alavanca e o display
// ficam presos por baixo do tampo e sobem com ele.
const ABERTURA = { tampo: 0.06, botoes: 0.085 };
function subidaDe(nome) {
  if (nome === 'tampo' || nome.startsWith('alavanca') || nome.startsWith('oled')) return ABERTURA.tampo;
  if (nome.startsWith('botoes')) return ABERTURA.botoes;
  return 0;
}
// Fios (case/detalhes_web.py): abaixo de FIO_FIXO ficam presos nos bornes;
// acima de FIO_SOBE sobem com os botões; entre os dois, esticam (metros).
// O GLB traz os valores certos em scenes[0].extras.visualizador
// (case/glb_web.py, A-P3.68); estes são o reserva para um GLB antigo.
let FIO_FIXO = 0.0133;
let FIO_SOBE = 0.0139;

const tela = document.getElementById('tela');
const status = document.getElementById('status');

function camadaDe(nome) {
  if (nome === 'base') return 'base';
  if (nome === 'tampo') return 'tampo';
  if (nome.startsWith('botoes')) return 'botoes';
  if (nome.startsWith('alavanca')) return 'alavanca';
  if (nome.startsWith('oled')) return 'eletronica';  // display (sobe com o tampo)
  if (nome.startsWith('fios')) return 'fios';
  return 'eletronica';
}

function mostrarErro(msg) {
  status.textContent = msg;
  status.classList.add('erro');
  status.classList.remove('oculto');
}

let renderer;
try {
  renderer = new WebGLRenderer({ canvas: tela, antialias: true, alpha: true });
} catch (e) {
  mostrarErro(t('semWebgl'));
  throw e;
}
renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = PCFShadowMap;

const cena = new Scene();
const camera = new PerspectiveCamera(35, 1, 0.005, 20);

cena.add(new HemisphereLight(0xffffff, 0x8a8f98, 1.6));
const sol = new DirectionalLight(0xffffff, 2.4);
sol.castShadow = true;
sol.shadow.mapSize.set(2048, 2048);
sol.shadow.bias = -0.0004;
cena.add(sol, sol.target);
const preenchimento = new DirectionalLight(0xdde6ff, 0.8);
cena.add(preenchimento);

let pedido = false;
function desenhar() {
  if (pedido) return;
  pedido = true;
  requestAnimationFrame(quadro);
}

const orbita = new Orbita(camera, tela, desenhar);
const camadas = { tampo: [], botoes: [], alavanca: [], fios: [], eletronica: [], base: [] };
// Por fio: posição original dos vértices e quanto a ponta de cima sobe
// (os do chicote da alavanca sobem com o tampo; os outros, com os botões).
const fiosOriginais = new Map();
const alturaBase = new Map();     // posição y original de cada grupo
const sobem = [];                 // [grupo, quanto sobe] no "Abrir"
let abertura = 0;                 // 0 = fechado, 1 = aberto (animado)
let aberturaAlvo = 0;
let vistaInicial = null;
let modeloCarregado = null;

function ajustarTamanho() {
  const w = tela.clientWidth;
  const h = tela.clientHeight;
  renderer.setSize(w, h, false);
  camera.aspect = w / h;
  camera.updateProjectionMatrix();
  // Enquanto a pessoa não mexeu na câmera, reenquadra ao mudar o tamanho
  // (girar o celular, redimensionar a janela).
  if (modeloCarregado && !orbita.interagiu) enquadrar(modeloCarregado);
  desenhar();
}
window.addEventListener('resize', ajustarTamanho);

function quadro() {
  pedido = false;
  // Anima o "Abrir" suavemente.
  const delta = aberturaAlvo - abertura;
  if (Math.abs(delta) > 0.001) {
    abertura += delta * 0.18;
    desenhar();
  } else {
    abertura = aberturaAlvo;
  }
  for (const [g, sobe] of sobem) g.position.y = alturaBase.get(g) + sobe * abertura;
  esticarFios(abertura);
  renderer.render(cena, camera);
}

// Cada vértice do fio sobe conforme a sua altura original: a ponta presa no
// botão (ou na alavanca) acompanha a peça, a ponta presa no borne fica parada.
let fiosAbertura = -1;
function esticarFios(fracao) {
  if (Math.abs(fracao - fiosAbertura) < 1e-7) return;
  fiosAbertura = fracao;
  for (const [atrib, { orig, sobe }] of fiosOriginais) {
    const subida = sobe * fracao;
    const a = atrib.array;
    for (let i = 1; i < a.length; i += 3) {
      const t = Math.min(1, Math.max(0, (orig[i] - FIO_FIXO) / (FIO_SOBE - FIO_FIXO)));
      a[i] = orig[i] + subida * t;
    }
    atrib.needsUpdate = true;
  }
}

function enquadrar(modelo) {
  const caixa = new Box3().setFromObject(modelo);
  const esfera = caixa.getBoundingSphere(new Sphere());
  const fovV = (camera.fov * Math.PI) / 180;
  const fovH = 2 * Math.atan(Math.tan(fovV / 2) * camera.aspect);
  const dist = (esfera.radius / Math.sin(Math.min(fovV, fovH) / 2)) * 1.08;
  orbita.distMin = esfera.radius * 0.4;
  orbita.distMax = dist * 4;
  // Frente do controle (UP, perto do polegar) voltada para +z.
  vistaInicial = { alvo: esfera.center.clone(), direcao: new Vector3(0.45, 0.95, 1.0), dist };
  orbita.definir(vistaInicial.alvo, vistaInicial.direcao, vistaInicial.dist);
  orbita.interagiu = false;
  return { caixa, esfera };
}

async function iniciar() {
  ajustarTamanho();
  const buffer = await baixarModelo(MODELO, (rec, total) => {
    status.textContent = total
      ? t('carregandoPct', Math.round((100 * rec) / total))
      : t('carregandoMb', (rec / 1e6).toLocaleString(LANG === 'en' ? 'en' : 'pt-BR', { maximumFractionDigits: 1, minimumFractionDigits: 1 }));
  });
  const modelo = lerGLB(buffer);
  const limites = limitesDosFios(modelo.userData);
  if (limites) ({ fixo: FIO_FIXO, sobe: FIO_SOBE } = limites);
  for (const g of modelo.children) {
    const c = camadaDe(g.name);
    camadas[c].push(g);
    alturaBase.set(g, g.position.y);
    if (subidaDe(g.name)) sobem.push([g, subidaDe(g.name)]);
    g.traverse((o) => {
      if (!o.isMesh) return;
      o.castShadow = true;
      o.receiveShadow = true;
      if (c === 'fios') {
        const atrib = o.geometry.getAttribute('position');
        const presoNoTampo = g.name.startsWith('fios_alavanca') || g.name.startsWith('fios_oled');
        const sobe = presoNoTampo ? ABERTURA.tampo : ABERTURA.botoes;
        fiosOriginais.set(atrib, { orig: atrib.array.slice(), sobe });
        o.frustumCulled = false;  // a caixa envolvente muda ao esticar
      }
    });
  }
  cena.add(modelo);
  modeloCarregado = modelo;

  const { caixa, esfera } = enquadrar(modelo);
  // Chão discreto que recebe a sombra.
  const chao = new Mesh(
    new CircleGeometry(esfera.radius * 12, 96),
    new MeshStandardMaterial({ color: new Color(0xc9d0da), roughness: 1, metalness: 0 }),
  );
  chao.rotation.x = -Math.PI / 2;
  chao.position.set(esfera.center.x, caixa.min.y - 0.0005, esfera.center.z);
  chao.receiveShadow = true;
  cena.add(chao);

  // Luz principal acima, à direita e à frente; sombra cobrindo o modelo.
  const r = esfera.radius;
  sol.position.copy(esfera.center).add(new Vector3(r * 0.8, r * 2.2, r * 1.2));
  sol.target.position.copy(esfera.center);
  Object.assign(sol.shadow.camera, { left: -r * 1.5, right: r * 1.5, top: r * 1.5, bottom: -r * 1.5, near: 0.01, far: r * 6 });
  sol.shadow.camera.updateProjectionMatrix();
  preenchimento.position.copy(esfera.center).add(new Vector3(-r * 1.5, r, -r));

  status.classList.add('oculto');
  // ?aberto=1 abre o modelo já com o tampo levantado.
  if (params.get('aberto') === '1') alternarAbertura(true);
  // ?sem=tampo,base esconde camadas (útil para ver a montagem por dentro).
  for (const nome of (params.get('sem') || '').split(',')) {
    const caixa = document.querySelector(`[data-camada="${CSS.escape(nome)}"]`);
    if (caixa && camadas[nome]) {
      caixa.checked = false;
      for (const g of camadas[nome]) g.visible = false;
    }
  }
  desenhar();
}

// Versão: título, seletor, camada da alavanca e lista de arquivos
document.querySelector('.topo h1').textContent = VERSOES[VERSAO].titulo;
document.getElementById('sub').textContent = VERSOES[VERSAO].sub;
document.title = `${VERSOES[VERSAO].titulo} — ${t('modelo3d')}`;
{
  // Link para o outro idioma, levando os outros parâmetros (?versao, ?aberto).
  const outro = LANG === 'en' ? 'pt' : 'en';
  const a = document.getElementById('trocar-idioma');
  const p = new URLSearchParams(location.search);
  p.set('lang', outro);
  a.textContent = t('outroIdioma');
  a.href = `?${p}`;
  a.hreflang = outro;
  a.lang = outro === 'pt' ? 'pt-BR' : 'en';
}
document.querySelectorAll('[data-versao]').forEach((el) => {
  const desta = el.dataset.versao === VERSAO;
  if (el.tagName === 'A') {
    if (desta) el.setAttribute('aria-current', 'page');
    // Leva junto os outros parâmetros (?aberto, ?sem).
    const p = new URLSearchParams(location.search);
    if (el.dataset.versao === 'alavanca') p.set('versao', 'alavanca'); else p.delete('versao');
    el.href = p.toString() ? `?${p}` : location.pathname;
  } else {
    el.hidden = !desta;
  }
});

// Controles da página
document.querySelectorAll('[data-camada]').forEach((caixa) => {
  caixa.addEventListener('change', () => {
    for (const g of camadas[caixa.dataset.camada]) g.visible = caixa.checked;
    desenhar();
  });
});
const botaoAbrir = document.getElementById('abrir');
function alternarAbertura(instantaneo = false) {
  aberturaAlvo = aberturaAlvo ? 0 : 1;
  if (instantaneo) abertura = aberturaAlvo;
  botaoAbrir.setAttribute('aria-pressed', String(Boolean(aberturaAlvo)));
  botaoAbrir.textContent = t(aberturaAlvo ? 'fechar' : 'abrir');
  desenhar();
}
botaoAbrir.addEventListener('click', () => alternarAbertura());
document.getElementById('inicial').addEventListener('click', () => {
  if (modeloCarregado) enquadrar(modeloCarregado);
});

iniciar().catch((e) => {
  console.error(e);
  mostrarErro(t('erroModelo', e.message));
});
