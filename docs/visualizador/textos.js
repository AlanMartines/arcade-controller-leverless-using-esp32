// Textos do visualizador (pt-BR no HTML; aqui o inglês do HTML e os textos
// do app.js nos dois idiomas). Idioma pelo ?lang=pt|en ou pelo navegador,
// com as funções de ../configurar/textos.js (A-P3.40).

export const HTML_EN = {
  tela: "3D model of the leverless controller. Drag to rotate.",
  painel: "Model controls", versao: "Version",
  mostrar: "Show", tampo: "Top", botoes: "Buttons", alavanca: "Lever", fios: "Wires",
  eletronica: "Electronics", base: "Base", inicial: "Initial view",
  arquivos: "Model files", montagem: "Assembly", tampoStl: "Top", baseStl: "Base",
  gabarito: "Lever template", tampoOled: "Top with display", teste: "Test piece",
  todos: "All", repositorio: "Repository",
  carregando: "Loading the model…", abrirBotao: "Open",
  ajuda: "Drag to rotate · Shift or right button to pan · wheel or pinch to zoom",
};

export const TX = {
  outroIdioma: ["English", "Português"],
  subLeverless: ["Case impresso em 3D · 17 botões japoneses · display OLED (opcional) · placa de expansão de bornes",
    "3D-printed case · 17 Japanese buttons · OLED display (optional) · terminal-block expansion board"],
  subAlavanca: ["Alavanca Sanwa JLF · 8 botões no layout Vewlix · display OLED (opcional) · mesma eletrônica",
    "Sanwa JLF lever · 8 buttons in the Vewlix layout · OLED display (optional) · same electronics"],
  modelo3d: ["modelo 3D", "3D model"],
  carregandoPct: ["Carregando o modelo… {0} %", "Loading the model… {0} %"],
  carregandoMb: ["Carregando o modelo… {0} MB", "Loading the model… {0} MB"],
  semWebgl: ["Não foi possível iniciar o WebGL neste navegador.", "Could not start WebGL in this browser."],
  erroModelo: ["Não foi possível carregar o modelo: {0}", "Could not load the model: {0}"],
  abrir: ["Abrir", "Open"], fechar: ["Fechar", "Close"],
};
