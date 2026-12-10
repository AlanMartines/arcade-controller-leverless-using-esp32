// ARQUIVO GERADO por firmware/tools/gerar_pagina.py a partir de
// firmware/web/controle.js: edite lá e gere de novo.
// Desenho do controle (botões ao vivo), comum às duas páginas. FONTE ÚNICA:
// firmware/web/controle.js; firmware/tools/gerar_pagina.py embute e copia
// para docs/configurar/controle.js (nunca edite a cópia).

// Layout padrão do case (case/layouts/hitbox.json, mm, y para trás), na
// ordem dos bits de buttons.h: [x, y, diâmetro].
export const LAYOUT = [
  [73, -64.5, 30], [29, 0, 24], [0, 0, 24], [55.5, -11.5, 24],
  [85, -31, 24], [111.5, -19.5, 24], [90.5, 0, 24], [117, 11.5, 24],
  [175, 11.5, 24], [146, 11.5, 24], [169.5, -19.5, 24], [140.5, -19.5, 24],
  [40, 48, 24], [72, 48, 24], [136, 48, 24], [168, 48, 24], [104, 48, 24],
];
export const ROTULOS = ["↑", "↓", "←", "→", "B1", "B2", "B3", "B4", "L1", "R1", "L2", "R2", "S1", "S2", "L3", "R3", "A1"];

// Monta os círculos dentro do <svg> (viewBox "-22 -68 220 156") e devolve
// mostrar(fisico, saida): `fisico` pinta o botão, `saida` faz o anel.
export function montarControle(svg) {
  const ns = "http://www.w3.org/2000/svg";
  const circulos = LAYOUT.map(([x, y, d], i) => {
    const g = document.createElementNS(ns, "g");
    const c = document.createElementNS(ns, "circle");
    c.setAttribute("cx", x);
    c.setAttribute("cy", -y);
    c.setAttribute("r", d / 2 - 0.8);
    const tx = document.createElementNS(ns, "text");
    tx.setAttribute("x", x);
    tx.setAttribute("y", -y);
    tx.textContent = ROTULOS[i];
    g.append(c, tx);
    svg.append(g);
    return c;
  });
  return (fisico, saida) => {
    circulos.forEach((c, i) => {
      c.classList.toggle("on", Boolean(fisico & (1 << i)));
      c.classList.toggle("saida", Boolean(saida & (1 << i)));
    });
  };
}
