// Resposta de GET /api/estado usada pelo mock do wifi.spec.ts. As chaves
// são as de formatStatusJson (firmware/lib/core/src/web_api.cpp): o teste
// node test/wifi-json.test.js confere que as duas listas batem (A-P2.43),
// então uma chave renomeada no firmware quebra o teste e não só o aparelho.
export function estadoWifi() {
  return {
    modo: 0, ativo: 0, trava: false, socd: 1, fisico: 0, logico: 0, saida: 0, ligado_s: 75, temp_c: 41.5,
    voltas_s: 250000, maior_intervalo_us: 30, clientes: 1, apertos: Array(17).fill(0), repiques: Array(17).fill(0),
    bypass: false, modo_seguro: false, somente_leitura: false, medindo: false, avisos: [], motivo_reset: "POWERON",
    laco_us: { p50: 4, p99: 8, max: 30, n: 100 }, latencia_aperto_us: { p50: 0, p99: 0, max: 0, n: 0 },
    latencia_soltura_us: { p50: 0, p99: 0, max: 0, n: 0 }, heap_min: 150000, pilha_min: [1000, 2000, 3000, 4000],
    rejeitados: 0, perfil_nome: "Perfil 1", jogo_alvo: 0, trava_chave: false, teste_polling: false, config_restaurada: false,
    pollings_s: 0, polling_p99_us: 0, isr_usbd_us: { p50: 0, p99: 0, max: 0, n: 0 }, gravacao_max_us: 0,
    gpio_divergencias: 0, entrada_presa: { mascara: 0, motivo: 0 },
    autoteste: { estado: 0, curtos: 0, nao_testados: 0, pares: 0, primeiro_par: null },
    travamento: null, elf_sha256: "0123456789abcdef", build: "v2.1.0-teste",
    gravacao: { resultado: 0, contador: 0 }, carga_boot: { estado: 0, perfis_refeitos: 0, global_refeito: false },
    sem_copia_ab: false,
  };
}

// Um relatório de travamento como o firmware manda (travamento != null).
export const TRAVAMENTO_WIFI = { tarefa: "loopTask", pc: "0x42001234", enderecos: ["0x42001234", "0x42005678"], elf: "9f3a00c7" };
