// Relatórios de característica (feature) do modo HID, lidos e gravados pela
// página docs/configurar/ via WebHID. Protocolo 3. Só bytes e regras: o
// transporte (tud_hid_get/set_report_cb) e a trava de concorrência
// (portENTER_CRITICAL) ficam em src/usb_saida.cpp.
//
// Todos numa coleção de fabricante 0xFF00. Números em little endian.
//
//   ID 2  info (24 bytes, GET e SET)
//     [0] protocolo=3   [1..3] versão do firmware (maior, menor, correção)
//     [4] modo USB   [5] trava   [6] perfil ativo   [7] nº de perfis (4)
//     [8] orientação 0..7   [9..10] debounce µs   [11] confirmação 0/1
//     [12] layout HID   [13] contraste   [14] apagar tela (min, 0 = nunca)
//     [15] layout da tela   [16] subtipo XInput
//     [17] estado (kFlag*)   [18] situação do último comando (Status)
//     [19] reservado (0)   [20..23] avisos de conformidade de cada perfil
//     No SET valem [4..6] e [8..16]; [0] tem de ser 3. O resto é ignorado.
//   ID 3..6  perfil 1..4 (20 bytes, GET e SET)
//     [0] socd  [1] dpad  [2..18] remap (0..16, 255 = desligado)  [19] 4 direções
//   ID 7  comando (4 bytes)
//     SET: ['L','V', 3, comando]   GET: ['L','V', 3, situação]
//     comandos: 1 aplicar e salvar, 2 salvar e reiniciar, 3 padrão de fábrica,
//     4 entrar no gravador (bootloader USB), 5 medição contínua liga,
//     6 medição contínua desliga, 7 zerar telemetria.
//     3 e 4 só executam depois de o jogador segurar S2 por 2 s (hold_confirm.h).
//     Trava ligada: 2, 3 e 4 são recusados (situação 2 = travado); no SET da
//     info, trocar o modo USB ou desligar a trava também.
//   ID 8  estatísticas (56 bytes, só GET; a página lê a ~16 Hz)
//     [0] protocolo=3   [1] estado (kStat*)   [2..5] voltas do laço por segundo
//     [6..7] laço p50 µs  [8..9] p99  [10..11] máx   [12..15] amostras
//     [16..21] latência do aperto p50/p99/máx µs   [22..25] amostras
//     [26..31] latência da soltura p50/p99/máx µs  [32..35] amostras
//     [36..39] menor heap livre (bytes)
//     [40..47] menor pilha livre (bytes, u16) das tarefas: laço, USB, OLED, Wi-Fi
//     [48..51] ligado há (s)   [52..53] pulsos curtos rejeitados (u16)
//     [54..55] reservado. Valores u16 saturam em 65535.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"
#include "latency_stats.h"

namespace feature {

constexpr uint8_t kProtocol = 3;

constexpr uint8_t kIdGamepad = 1;
constexpr uint8_t kIdInfo = 2;
constexpr uint8_t kIdProfile0 = 3;
constexpr uint8_t kIdCommand = kIdProfile0 + kProfiles;  // 7
constexpr uint8_t kIdStats = kIdCommand + 1;             // 8

constexpr uint8_t kInfoSize = 24;
constexpr uint8_t kCommandSize = 4;
constexpr uint8_t kStatsSize = 56;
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
};
constexpr Command kLastCommand = Command::ResetStats;

enum class Status : uint8_t {
  Idle = 0,
  Accepted = 1,        // comando aceito (ou dados guardados)
  Locked = 2,          // recusado: trava (modo torneio) ligada
  WaitingConfirm = 3,  // segure S2 por 2 s no controle
  ConfirmExpired = 4,  // ninguém confirmou em 10 s
  BadCommand = 5,      // comando desconhecido
  BadMagic = 6,        // sem 'L','V' ou protocolo diferente de 3
  Invalid = 7,         // dados fora da faixa
  Done = 8,            // executado
};

// [17] da info
constexpr uint8_t kFlagReadOnly = 1u << 0;   // config gravada é de firmware mais novo
constexpr uint8_t kFlagSafeMode = 1u << 1;   // subiu no modo seguro
constexpr uint8_t kFlagOled = 1u << 2;       // tela presente
constexpr uint8_t kFlagBypass = 1u << 3;     // Bypass ativo de verdade
constexpr uint8_t kFlagMeasuring = 1u << 4;  // medição contínua ligada

// [1] das estatísticas
constexpr uint8_t kStatMeasuring = 1u << 0;
constexpr uint8_t kStatSafeMode = 1u << 1;
constexpr uint8_t kStatLatencyValid = 1u << 2;  // modo HID: latência medida

struct Stats {
  uint8_t flags = 0;
  uint32_t loopsPerSecond = 0;
  HistSummary loop, press, release;
  uint32_t minFreeHeap = 0;
  uint16_t stackFree[4] = {};  // laço, USB, OLED, Wi-Fi
  uint32_t uptimeS = 0;
  uint32_t rejected = 0;
};

size_t encodeInfo(const Config& c, uint8_t flags, Status st, uint8_t* out);  // kInfoSize
// Aplica os campos graváveis da info sobre `base` em `next`. Accepted,
// BadMagic (protocolo errado) ou Invalid. Não olha a trava.
Status decodeInfo(const uint8_t* in, size_t len, const Config& base, Config& next);

size_t encodeCommand(Command cmd, uint8_t* out);        // SET (a página manda)
size_t encodeCommandReply(Status st, uint8_t* out);     // GET
// Accepted e `cmd`, ou BadMagic / BadCommand.
Status parseCommand(const uint8_t* in, size_t len, Command& cmd);
bool commandBlockedByLock(Command cmd);  // 2, 3 e 4
bool commandNeedsConfirm(Command cmd);   // 3 e 4

size_t encodeStats(const Stats& s, uint8_t* out);  // kStatsSize

// Estado dos relatórios entre a página e o laço. Não é thread-safe: o
// firmware chama tudo dentro da mesma seção crítica.
class Endpoint {
 public:
  void publish(const Config& c) { shared_ = c; }  // configuração em uso
  void setFlags(uint8_t f) { flags_ = f; }
  void setStats(const Stats& s) { stats_ = s; }
  void setStatus(Status s) { status_ = s; }
  Status status() const { return status_; }

  // tud_hid_get_report_cb (só FEATURE). Bytes escritos, 0 = ID desconhecido.
  // Info e perfis vêm da configuração publicada (em uso), não da em edição.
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
  Command pending_ = Command::None;
  Status status_ = Status::Idle;
  uint8_t flags_ = 0;
  Stats stats_;
};

}  // namespace feature
