// Relatórios de característica (feature) do modo HID, lidos e gravados pela
// página docs/configurar/ via WebHID. Protocolo 4. Só bytes e regras: o
// transporte (tud_hid_get/set_report_cb) e a trava de concorrência
// (portENTER_CRITICAL) ficam em src/usb_saida.cpp.
//
// Todos numa coleção de fabricante 0xFF00. Números em little endian. Nenhum
// passa de 63 bytes: CONFIG_TINYUSB_HID_BUFSIZE do núcleo é 64, com o ID.
//
//   ID 0  (sem ID; só GET de feature, wValue 0x0300) 8 bytes fixos
//     {0x21,0x26,0x01,0x07,0,0,0,0}: o PS3 pede isso para liberar o botão PS
//     (A1) em pads HID genéricos, como o GP2040-CE v0.7.0. Não está no
//     descritor e a página não usa.
//   ID 2  info (44 bytes, GET e SET)
//     [0] protocolo=4   [1..3] versão do firmware (maior, menor, correção)
//     [4] modo USB   [5] trava   [6] perfil ativo   [7] nº de perfis (4)
//     [8] orientação 0..7   [9..10] debounce µs   [11] confirmação 0/1
//     [12] layout HID   [13] contraste   [14] apagar tela (min, 0 = nunca)
//     [15] layout da tela   [16] subtipo XInput
//     [17] estado (kFlag*)   [18] situação do último comando (Status)
//     [19] opções (config.h kOpt*: bit0 sem rádio, bit1 XInput completo)
//     [20..23] avisos de conformidade de cada perfil (conformity.h)
//     [24..43] nome USB (20 bytes ASCII, zeros = padrão; vale depois de reiniciar)
//     No SET valem [4..6], [8..16], [19] e [24..43]; [0] tem de ser 4.
//   ID 3..6  perfil 1..4 (38 bytes, GET e SET): o perfil do formato v4
//     (config.h): [0] socd [1] dpad [2..18] remap [19] 4 direções
//     [20] ativado [21] jogo-alvo [22..25] toggleMask [26..37] nome
//   ID 7  comando (4 bytes)
//     SET: ['L','V', 4, comando]   GET: ['L','V', 4, situação]
//     comandos: 1 aplicar e salvar, 2 salvar e reiniciar, 3 padrão de fábrica,
//     4 entrar no gravador (bootloader USB), 5 medição contínua liga,
//     6 medição contínua desliga, 7 zerar telemetria, 8 teste de polling
//     liga, 9 teste de polling desliga, 10 autoteste de curtos,
//     11 apagar o relatório de travamento (core dump; o firmware apaga num
//        momento quieto, sem botão apertado: fica "aceito" até lá).
//     3 e 4 só executam depois de o jogador segurar S2 por 2 s (hold_confirm.h).
//     1 (aplicar) fica "aceito" até a gravação adiada rodar (sem botão por
//     1,5 s, save_scheduler.h) e então vira "executado" ou "gravação falhou"
//     (situação 9); 2 só reinicia se gravou (senão: situação 9, sem
//     reiniciar). Se o controle mudou entre os SETs e o comando (atalho,
//     menu, chave), 1 e 2 são recusados com a situação 10 (desatualizado):
//     leia de novo e refaça (A-P3.11).
//     11 fica "aceito" até um momento quieto; sem ele em 10 s: situação 4
//     (prazo expirou, A-P3.20).
//     Trava ligada: 2, 3, 4, 8, 10 e 11 são recusados (situação 2 = travado); no
//     SET da info, trocar o modo USB ou desligar a trava também.
//     Teste de polling (8/9): só no modo HID e só na RAM; alterna o bit menos
//     significativo do eixo rz a cada relatório (report.h), para Gamepadla,
//     evhz e a Gamepad API verem relatórios diferentes. Mede a taxa de
//     relatórios, não a latência.
//   ID 8  estatísticas (63 bytes, só GET; a página lê a ~16 Hz)
//     [0] protocolo=4   [1] estado (kStat*)   [2..5] voltas do laço por segundo
//     [6..7] laço p50 µs  [8..9] p99  [10..11] máx   [12..15] amostras
//     [16..21] latência do aperto p50/p99/máx µs   [22..25] amostras
//     [26..31] latência da soltura p50/p99/máx µs  [32..35] amostras
//     [36..39] menor heap livre (bytes)
//     [40..47] menor pilha livre (bytes, u16) das tarefas: laço, USB, OLED, Wi-Fi
//     [48..51] ligado há (s)   [52..53] pulsos curtos rejeitados (u16)
//     [54..55] pollings por segundo (conclusões IN, u16; 0 = sem medida)
//     [56..57] p99 do intervalo entre conclusões (µs)
//     [58..59] ISR -> tarefa usbd p50 (µs)   [60..61] p99 (µs)   [62] reservado
//     Valores u16 saturam em 65535. A latência e o polling só valem com a
//     medição contínua ligada (kStatLatencyValid / kStatPollingValid).
//   ID 9  histórico para treino (63 bytes, só GET; a página lê a ~16 Hz)
//     [0..1] revisão (nº de eventos registrados, dá a volta em 65536)
//     [2] entradas válidas (0..10)
//     [3..62] 10 entradas de 6 bytes, a mais recente primeiro:
//       [0..2] máscara que foi para o jogo (u24: bits de buttons.h, com o
//              Capture no bit 17)  [3..5] µs desde a entrada anterior (u24,
//              satura em 16777215)
//     Uma entrada nova a cada mudança da máscara (aperto OU soltura). Se a
//     revisão andou mais que 10 entre duas leituras, a página perdeu eventos.
//   ID 10 diagnóstico (63 bytes, só GET)
//     [0] protocolo=4   [1] estado (kDiag*)
//     [2..5] entrada presa: botões físicos (u32)   [6] motivo (StuckReason)
//     [7] autoteste de curtos: ShortTestState
//     [8..11] botões em curto (u32)   [12..15] botões não testados (u32,
//     estavam apertados)   [16] nº de pares em curto   [17..18] primeiro par
//     (bits 0..16; 0xFF = nenhum)
//     [19] resultado da última gravação da configuração (SaveResult: 0 nenhuma
//          desde o boot, 1 pendente, 2 ok, 3 erro na NVS, 4 recusada: modo
//          seguro, 5 recusada: config de firmware mais novo) (A-P2.8)
//     [20..23] maior pausa de gravação na flash, saveStallUs (u32)
//     [24..27] divergências ao reaplicar os GPIOs dos botões (u32)
//     [28..35] 8 primeiros bytes do app_elf_sha256 (16 hex)
//     [36..59] build id (git describe, até 24 letras ASCII, zeros no fim)
//     [60] gravações concluídas desde o boot (u8, dá a volta; muda a cada
//          gravação tentada: a página sabe que a SUA gravação terminou)
//     [61] LoadStatus da leitura da NVS no boot (config.h: 0 ok, 1 recuperada,
//          2 vazia, 3 inválida, 4 mais nova)
//     [62] bits 0..3 perfis refeitos no boot, bit 4 campo do bloco global
//          refeito no boot (A-P2.7), bits 5..7 = 0
//   ID 11 relatório de travamento (core dump, 58 bytes, só GET)
//     [0] presente 0/1   [1] nº de endereços do backtrace (0..8)
//     [2..17] tarefa (16 bytes ASCII, zeros no fim)   [18..21] PC (u32)
//     [22..53] endereços (u32 x8)
//     [54..57] 4 primeiros bytes do elf_sha256 do firmware QUE TRAVOU
//          (A-P3.15; zeros = desconhecido). Diferente de [32..35] do ID 10
//          (o firmware em uso): o dump é de outra versão
//     Só é apagado pelo comando 11 (ou POST no Wi-Fi), depois de a página
//     copiar o relatório.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"
#include "latency_stats.h"
#include "short_test.h"
#include "stuck_input.h"

namespace feature {

constexpr uint8_t kProtocol = 4;

constexpr uint8_t kIdGamepad = 1;
constexpr uint8_t kIdInfo = 2;
constexpr uint8_t kIdProfile0 = 3;
constexpr uint8_t kIdCommand = kIdProfile0 + kProfiles;  // 7
constexpr uint8_t kIdStats = kIdCommand + 1;             // 8
constexpr uint8_t kIdHistory = kIdStats + 1;             // 9
constexpr uint8_t kIdDiag = kIdHistory + 1;              // 10
constexpr uint8_t kIdCoreDump = kIdDiag + 1;             // 11
constexpr uint8_t kIdPs3 = 0;  // GET de feature sem ID (PS3)

constexpr uint8_t kInfoSize = 44;
constexpr uint8_t kCommandSize = 4;
constexpr uint8_t kStatsSize = 63;
constexpr uint8_t kHistorySize = 63;
constexpr uint8_t kDiagSize = 63;
constexpr uint8_t kCoreDumpSize = 58;
constexpr uint8_t kPs3Size = 8;
constexpr uint8_t kPs3Magic[kPs3Size] = {0x21, 0x26, 0x01, 0x07, 0, 0, 0, 0};
constexpr uint8_t kMaxReportSize = 63;  // 64 do buffer da TinyUSB menos o ID

constexpr uint8_t kHistoryEntries = 10;
constexpr uint8_t kBuildIdSize = 24;
constexpr uint8_t kElfShaSize = 8;
constexpr uint8_t kCoreDumpTaskSize = 16;
constexpr uint8_t kCoreDumpAddrs = 8;
// 4 primeiros bytes do elf_sha256 do firmware que travou (A-P3.15): o
// resumo do núcleo só guarda 9 letras hex (CONFIG_APP_RETRIEVE_LEN_ELF_SHA).
constexpr uint8_t kCoreDumpElfSize = 4;
constexpr uint8_t kMagic0 = 'L', kMagic1 = 'V';

// Tamanho do relatório (sem o byte de ID) para o descritor; 0 = ID desconhecido.
uint8_t reportSize(uint8_t id);

enum class Command : uint8_t {
  None = 0,
  Apply = 1,       // aplicar e salvar
  SaveReboot = 2,  // salvar e reiniciar
  Factory = 3,     // padrão de fábrica e reiniciar (confirmação física)
  Bootloader = 4,  // entrar no gravador USB (confirmação física)
  MeasureOn = 5,   // medição contínua de latência liga
  MeasureOff = 6,
  ResetStats = 7,  // zera apertos, repiques e histogramas
  PollingTestOn = 8,   // teste de polling (só HID, só RAM)
  PollingTestOff = 9,
  ShortTest = 10,      // autoteste da matriz de curtos (resultado no ID 10)
  ClearCrash = 11,     // apaga o core dump depois de copiado (recusado com a trava)
};
constexpr Command kLastCommand = Command::ClearCrash;

enum class Status : uint8_t {
  Idle = 0,
  Accepted = 1,        // comando aceito (ou dados guardados)
  Locked = 2,          // recusado: trava (modo torneio) ligada
  WaitingConfirm = 3,  // segure S2 por 2 s no controle
  ConfirmExpired = 4,  // ninguém confirmou em 10 s
  BadCommand = 5,      // comando desconhecido
  BadMagic = 6,        // sem 'L','V' ou protocolo diferente de 4
  Invalid = 7,         // dados fora da faixa
  Done = 8,            // executado
  SaveFailed = 9,      // a gravação falhou ou foi recusada (diagnóstico [19])
  Stale = 10,          // o controle mudou durante a edição: leia de novo
};
constexpr Status kLastStatus = Status::Stale;

// [17] da info
constexpr uint8_t kFlagReadOnly = 1u << 0;   // config gravada é de firmware mais novo
constexpr uint8_t kFlagSafeMode = 1u << 1;   // subiu no modo seguro
constexpr uint8_t kFlagOled = 1u << 2;       // tela presente
constexpr uint8_t kFlagBypass = 1u << 3;     // Bypass ativo de verdade
constexpr uint8_t kFlagMeasuring = 1u << 4;  // medição contínua ligada
constexpr uint8_t kFlagLockSwitch = 1u << 5;  // trava forçada pela chave física
constexpr uint8_t kFlagPollingTest = 1u << 6;  // teste de polling ligado
constexpr uint8_t kFlagConfigRestored = 1u << 7;  // config veio da cópia A/B

// [1] das estatísticas
constexpr uint8_t kStatMeasuring = 1u << 0;
constexpr uint8_t kStatSafeMode = 1u << 1;
constexpr uint8_t kStatLatencyValid = 1u << 2;  // modo HID: latência medida
constexpr uint8_t kStatPollingTest = 1u << 3;   // teste de polling ligado
constexpr uint8_t kStatConfigRestored = 1u << 4;
constexpr uint8_t kStatCoreDump = 1u << 5;      // há relatório de travamento
constexpr uint8_t kStatStuckInput = 1u << 6;    // entrada presa (ID 10)
constexpr uint8_t kStatPollingValid = 1u << 7;  // [54..61] medidos

// [1] do diagnóstico
constexpr uint8_t kDiagCoreDump = 1u << 0;
constexpr uint8_t kDiagConfigRestored = 1u << 1;
constexpr uint8_t kDiagLockSwitch = 1u << 2;
constexpr uint8_t kDiagWifiDisabled = 1u << 3;
constexpr uint8_t kDiagNoBackup = 1u << 4;  // sem partição spiffs: sem cópia A/B (A-P3.29)

// [19] do diagnóstico (A-P2.8).
enum class SaveResult : uint8_t {
  None = 0,      // nenhuma gravação desde o boot
  Pending = 1,   // pedida, esperando um momento quieto
  Ok = 2,        // gravada (ou já estava igual na flash)
  NvsError = 3,  // a NVS recusou (cheia, erro de escrita)
  SafeMode = 4,  // recusada: modo seguro (só na RAM)
  ReadOnly = 5,  // recusada: a config gravada é de firmware mais novo
};

struct Stats {
  uint8_t flags = 0;
  uint32_t loopsPerSecond = 0;
  HistSummary loop, press, release;
  uint32_t minFreeHeap = 0;
  uint16_t stackFree[4] = {};  // laço, USB, OLED, Wi-Fi
  uint32_t uptimeS = 0;
  uint32_t rejected = 0;
  uint32_t pollsPerSecond = 0;  // usb_timing.h
  uint32_t pollIntervalP99Us = 0;
  uint32_t isrToTaskP50Us = 0, isrToTaskP99Us = 0;
};

struct History {
  uint16_t revision = 0;
  uint8_t count = 0;                    // 0..kHistoryEntries
  uint32_t mask[kHistoryEntries] = {};  // [0] = mais recente
  uint32_t dtUs[kHistoryEntries] = {};
};

struct Diag {
  uint8_t flags = 0;  // kDiag*
  uint32_t stuckMask = 0;
  StuckReason stuckReason = StuckReason::None;
  ShortTestResult shortTest;
  uint32_t saveStallUs = 0;
  uint32_t gpioDivergences = 0;
  uint8_t elfSha[kElfShaSize] = {};
  char buildId[kBuildIdSize + 1] = {};  // texto; só os 24 primeiros vão
  SaveResult lastSave = SaveResult::None;
  uint8_t saveCount = 0;
  uint8_t loadStatus = 0;    // LoadStatus do boot
  uint8_t loadBadProfiles = 0;  // bits 0..3
  bool loadBadGlobal = false;
};

struct CoreDump {
  bool present = false;
  uint8_t addrCount = 0;  // 0..kCoreDumpAddrs
  char task[kCoreDumpTaskSize + 1] = {};
  uint32_t pc = 0;
  uint32_t addrs[kCoreDumpAddrs] = {};
  // Firmware que travou (A-P3.15): compare com o elfSha do diagnóstico; se
  // diferir, o dump é de outra versão (decodifique com o .elf DELA). Zeros
  // = desconhecido.
  uint8_t elf[kCoreDumpElfSize] = {};
};

size_t encodeInfo(const Config& c, uint8_t flags, Status st, uint8_t* out);  // kInfoSize
// Aplica os campos graváveis da info sobre `base` em `next`. Accepted,
// BadMagic (protocolo errado) ou Invalid. Não olha a trava.
Status decodeInfo(const uint8_t* in, size_t len, const Config& base, Config& next);

size_t encodeCommand(Command cmd, uint8_t* out);        // SET (a página manda)
size_t encodeCommandReply(Status st, uint8_t* out);     // GET
// Accepted e `cmd`, ou BadMagic / BadCommand.
Status parseCommand(const uint8_t* in, size_t len, Command& cmd);
bool commandBlockedByLock(Command cmd);  // 2, 3, 4, 8, 10 e 11
bool commandNeedsConfirm(Command cmd);   // 3 e 4

size_t encodeStats(const Stats& s, uint8_t* out);        // kStatsSize
size_t encodeHistory(const History& h, uint8_t* out);    // kHistorySize
size_t encodeDiag(const Diag& d, uint8_t* out);          // kDiagSize
size_t encodeCoreDump(const CoreDump& c, uint8_t* out);  // kCoreDumpSize

// Estado dos relatórios entre a página e o laço. Não é thread-safe: o
// firmware chama tudo dentro da mesma seção crítica.
class Endpoint {
 public:
  // Configuração em uso. Se ela MUDOU com uma edição da página em curso (SETs
  // sem o comando), a edição fica velha: o próximo 1 ou 2 é recusado com
  // Status::Stale e a edição é descartada (A-P3.11).
  void publish(const Config& c);
  void setFlags(uint8_t f) { flags_ = f; }
  void setStats(const Stats& s) { stats_ = s; }
  void setHistory(const History& h) { history_ = h; }
  void setDiag(const Diag& d) { diag_ = d; }
  void setCoreDump(const CoreDump& c) { coreDump_ = c; }
  void setStatus(Status s) { status_ = s; }
  Status status() const { return status_; }

  // tud_hid_get_report_cb (só FEATURE). Bytes escritos, 0 = ID desconhecido.
  // Info e perfis vêm da configuração publicada (em uso), não da em edição.
  // ID 0 devolve os 8 bytes do PS3 (kPs3Magic).
  uint16_t get(uint8_t id, uint8_t* buf, uint16_t len) const;
  // tud_hid_set_report_cb (só FEATURE).
  void set(uint8_t id, const uint8_t* buf, uint16_t len);

  // Comando pendente, uma vez. Apply/SaveReboot: `out` = configuração a
  // aplicar (a da página ou, se nada mudou, a publicada). Factory: Config{}.
  // Os outros não mexem em `out`. Se a trava ligou depois de a página
  // escrever, a mudança proibida é descartada (situação Locked, devolve None).
  Command take(Config& out);

 private:
  Config shared_, staged_;
  bool staging_ = false;
  bool stale_ = false;
  Command pending_ = Command::None;
  Status status_ = Status::Idle;
  uint8_t flags_ = 0;
  Stats stats_;
  History history_;
  Diag diag_;
  CoreDump coreDump_;
};

}  // namespace feature
