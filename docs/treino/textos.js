// Textos do treino (pt-BR no HTML; aqui o inglês do HTML e os textos do
// app.js nos dois idiomas). Idioma pelo ?lang=pt|en ou pelo navegador, com
// as funções de ../configurar/textos.js (A-P3.40).

export const HTML_EN = {
  titulo: "Execution training",
  sub: "Leverless ESP32-S3 · timings marked by the controller itself ·",
  linkConfigurar: "configure", linkRepo: "repository",
  conectarT: "1. Connect",
  conectarTexto: "Use desktop **Chrome** or **Edge**, with the controller in **HID mode** and firmware 2.1 or newer (protocol 4). The controller notes every button change with its time in microseconds, and this page reads those notes about 16 times per second.",
  conectarNota: "Read-only: the page sends nothing that reaches the game and does no macros. The time is the controller's, between one change and the next. It doesn't know the game's frame: 1 frame here is 16.67 ms (60 Hz).",
  conectar: "Connect to controller", desconectado: "Disconnected.",
  semWebhid: "This browser has no WebHID (only desktop Chrome and Edge do).",
  exercicioT: "2. Exercise", oQue: "What to train", espere: "Wait…", novaTentativa: "New attempt",
  ultimas: "Latest inputs:", resultadosT: "3. Results", tentativasRotulo: "Attempts",
  tentativasLegenda: "Attempts of the chosen exercise, most recent first",
  total: "Total", etapas: "Steps", botoes: "Buttons", limpar: "Clear", csv: "Download inputs as CSV",
};

export const TX = {
  outroIdioma: ["English", "Português"],
  tentativas: ["Tentativas", "Attempts"], media: ["Média", "Mean"], desvio: ["Desvio-padrão", "Standard deviation"],
  melhor: ["Melhor", "Best"], pior: ["Pior", "Worst"],
  reacaoUlt: ["Reação: {0}", "Reaction: {0}"], ultima: ["Última: {0}", "Last: {0}"],
  perdas: ["{0} entradas perdidas entre leituras (apertos rápidos demais para 16 leituras/s); os tempos logo depois de uma perda ficam de fora.",
    "{0} inputs lost between reads (presses too fast for 16 reads/s); the times right after a loss are left out."],
  erroHistorico: ["Erro ao ler o histórico: {0}", "Error reading the history: {0}"],
  pronto: ["Pronto. Nova tentativa?", "Done. New attempt?"],
  espere: ["Espere…", "Wait…"], ja: ["JÁ!", "NOW!"],
  cedo: ["Cedo demais! Nova tentativa?", "Too early! New attempt?"],
  conectadoA: ["Conectado a {0} (firmware {1}). Faça o exercício no controle.", "Connected to {0} (firmware {1}). Do the exercise on the controller."],
  naoConectou: ["Não conectou: {0}", "Could not connect: {0}"],
  desconectado: ["Controle desconectado; ele volta sozinho ao ser ligado.", "Controller disconnected; it comes back by itself when plugged in."],
  dicaReacao: ["Clique em Nova tentativa e aperte um ataque assim que a caixa ficar verde. No modo HID o tempo vem do relatório de entrada (≈ 1 ms); nos outros, da leitura do histórico (≈ 60 ms, marcado com ≈). Inclui o atraso da tela e do navegador.",
    "Click New attempt and press an attack as soon as the box turns green. In HID mode the time comes from the input report (≈ 1 ms); in the others, from the history read (≈ 60 ms, marked with ≈). It includes the screen and browser delay."],
  dicaPlink: ["Aperte dois ataques diferentes em seguida (ex.: B1 e B2). O tempo é o intervalo entre os dois apertos; 1 quadro = 16,67 ms.",
    "Press two different attacks in a row (e.g. B1 and B2). The time is the gap between the two presses; 1 frame = 16.67 ms."],
  dicaMovimento: ["Faça {0} (notação numérica, lado P1: 6 = frente). O total vai da primeira direção {1}; as etapas são os tempos entre uma direção e a seguinte.",
    "Do {0} (numpad notation, P1 side: 6 = forward). The total runs from the first direction {1}; the steps are the times between one direction and the next."],
  umAtaque: [" + um ataque", " + an attack"],
  ateAtaque: ["até o aperto do ataque", "to the attack press"],
  ateDirecao: ["até a última direção", "to the last direction"],
};
