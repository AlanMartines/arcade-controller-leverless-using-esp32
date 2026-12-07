// Câmera orbital simples (sem OrbitControls, que exige importmap).
// Mouse: arrastar gira, botão direito ou Shift+arrastar move, roda dá zoom.
// Toque: um dedo gira, dois dedos fazem pinça (zoom) e movem.
// Teclado: setas giram, + e - dão zoom.

import { Spherical, Vector3 } from './vendor/three.module.js';

export class Orbita {
  constructor(camera, elemento, aoMudar) {
    this.camera = camera;
    this.el = elemento;
    this.aoMudar = aoMudar;
    this.alvo = new Vector3();
    this.esf = new Spherical(1, Math.PI / 3, 0);
    this.distMin = 0.05;
    this.distMax = 5;
    this.ponteiros = new Map();
    this.ultimaPinca = null;
    this.interagiu = false;

    elemento.addEventListener('pointerdown', (e) => this.#baixo(e));
    elemento.addEventListener('pointermove', (e) => this.#mover(e));
    elemento.addEventListener('pointerup', (e) => this.#cima(e));
    elemento.addEventListener('pointercancel', (e) => this.#cima(e));
    elemento.addEventListener('wheel', (e) => this.#roda(e), { passive: false });
    elemento.addEventListener('contextmenu', (e) => e.preventDefault());
    elemento.addEventListener('keydown', (e) => this.#tecla(e));
  }

  // Posiciona a câmera olhando para `alvo` a partir de uma direção e distância.
  definir(alvo, direcao, distancia) {
    this.alvo.copy(alvo);
    this.esf.setFromVector3(direcao.clone().normalize().multiplyScalar(distancia));
    this.atualizar();
  }

  atualizar() {
    const e = this.esf;
    e.phi = Math.min(Math.max(e.phi, 0.05), Math.PI - 0.05);
    e.radius = Math.min(Math.max(e.radius, this.distMin), this.distMax);
    this.camera.position.setFromSpherical(e).add(this.alvo);
    this.camera.lookAt(this.alvo);
    this.aoMudar();
  }

  #girar(dx, dy) {
    const k = (2 * Math.PI) / this.el.clientHeight;
    this.esf.theta -= dx * k;
    this.esf.phi -= dy * k;
    this.atualizar();
  }

  #mover2d(dx, dy) {
    // Move o alvo no plano da tela, na escala da distância atual.
    const escala = (2 * this.esf.radius * Math.tan((this.camera.fov * Math.PI) / 360)) / this.el.clientHeight;
    const direita = new Vector3().setFromMatrixColumn(this.camera.matrix, 0);
    const cima = new Vector3().setFromMatrixColumn(this.camera.matrix, 1);
    this.alvo.addScaledVector(direita, -dx * escala).addScaledVector(cima, dy * escala);
    this.atualizar();
  }

  #zoom(fator) {
    this.esf.radius *= fator;
    this.atualizar();
  }

  #baixo(e) {
    this.interagiu = true;
    this.el.setPointerCapture(e.pointerId);
    this.ponteiros.set(e.pointerId, { x: e.clientX, y: e.clientY, botao: e.button, shift: e.shiftKey });
    this.ultimaPinca = null;
  }

  #mover(e) {
    const p = this.ponteiros.get(e.pointerId);
    if (!p) return;
    const dx = e.clientX - p.x;
    const dy = e.clientY - p.y;
    p.x = e.clientX;
    p.y = e.clientY;
    if (this.ponteiros.size === 1) {
      if (p.botao === 2 || p.shift || e.shiftKey) this.#mover2d(dx, dy);
      else this.#girar(dx, dy);
    } else if (this.ponteiros.size === 2) {
      const [a, b] = [...this.ponteiros.values()];
      const dist = Math.hypot(a.x - b.x, a.y - b.y);
      if (this.ultimaPinca) {
        if (dist > 0) this.#zoom(this.ultimaPinca / dist);
        this.#mover2d(dx / 2, dy / 2);
      }
      this.ultimaPinca = dist;
    }
  }

  #cima(e) {
    this.ponteiros.delete(e.pointerId);
    this.ultimaPinca = null;
  }

  #roda(e) {
    e.preventDefault();
    this.interagiu = true;
    this.#zoom(Math.exp(e.deltaY * 0.0015));
  }

  #tecla(e) {
    const passo = 12;
    const acoes = {
      ArrowLeft: () => this.#girar(-passo, 0), ArrowRight: () => this.#girar(passo, 0),
      ArrowUp: () => this.#girar(0, -passo), ArrowDown: () => this.#girar(0, passo),
      '+': () => this.#zoom(0.9), '=': () => this.#zoom(0.9), '-': () => this.#zoom(1.1),
    };
    if (acoes[e.key]) { e.preventDefault(); this.interagiu = true; acoes[e.key](); }
  }
}
