// Configuração: leitura tolerante (bloco global campo a campo), tamanho
// exato, cópia A/B (seq, decisão do boot numa partição falsa) e o protocolo
// WebHID (edição desatualizada, gravação confirmada no diagnóstico).
// Testes por módulo (A-P3.66), da análise interna de dez/2026:
//   A-P2.6, A-P2.7, A-P2.8, A-P3.5, A-P3.9, A-P3.11, A-P3.14, A-P3.29.
// Rodar no PC:  pio test -e native
#include <unity.h>

#include <string.h>

#include <initializer_list>

#include "buttons.h"
#include "config.h"
#include "config_backup.h"
#include "feature.h"

using namespace btn;

void setUp() {}
void tearDown() {}

namespace {

// Config "de verdade": perfis com nome, remap e jogo-alvo (os "Tekken" que
// a simulação do relatório perdia).
Config tekken() {
  Config c;
  c.mode = InputMode::XInput;
  c.active = 1;
  c.orientation = 2;
  setName(c.usbName, kUsbNameSize, "Meu Stick", true);
  for (uint8_t i = 0; i < kProfiles; ++i) {
    Profile& p = c.profiles[i];
    p.socd = SocdMode::UpPriority;
    p.targetGame = TargetGame::Tekken8;
    p.remap[4] = 5;
    p.remap[5] = 4;
    char n[12];
    n[0] = 'T';
    n[1] = static_cast<char>('0' + i);
    n[2] = 0;
    setName(p.name, kProfileNameSize, n, false);
  }
  return c;
}

// Partição spiffs falsa: os dois setores da cópia A/B, com a mesma lógica
// de main.cpp (backupWrite: só se precisa, no setor que não é o mais novo).
struct FakeBackup {
  uint8_t sector[2][cfgbackup::kSlotSize];
  int writes = 0;
  FakeBackup() { memset(sector, 0xFF, sizeof(sector)); }
  void read(cfgbackup::SlotInfo& a, cfgbackup::SlotInfo& b) const {
    a = cfgbackup::decodeSlot(sector[0], cfgbackup::kSlotSize);
    b = cfgbackup::decodeSlot(sector[1], cfgbackup::kSlotSize);
  }
  void write(const uint8_t* blob, size_t len) {
    cfgbackup::SlotInfo a, b;
    read(a, b);
    if (!cfgbackup::needsWrite(a, b, blob, len)) return;
    const cfgbackup::WritePlan plan = cfgbackup::planWrite(a, b);
    memset(sector[plan.slot], 0xFF, cfgbackup::kSlotSize);
    TEST_ASSERT_NOT_EQUAL(0, cfgbackup::encodeSlot(blob, len, plan.seq, sector[plan.slot], cfgbackup::kSlotSize));
    ++writes;
  }
  // O que está na cópia mais nova tem de ser um bloco v4 canônico.
  void expectCanonical() const {
    cfgbackup::SlotInfo a, b;
    read(a, b);
    for (const cfgbackup::SlotInfo* s : {&a, &b}) {
      if (!s->valid) continue;
      Config c;
      TEST_ASSERT_TRUE(decodeConfig(s->payload, s->len, c));
      uint8_t again[kConfigSize];
      encodeConfig(c, again);
      TEST_ASSERT_EQUAL_UINT32(kConfigSize, s->len);
      TEST_ASSERT_EQUAL_HEX8_ARRAY(again, s->payload, kConfigSize);
    }
  }
};

// NVS falsa: o bloco `cfg`.
struct FakeNvs {
  uint8_t blob[256];
  size_t len = 0;
};

// O boot de main.cpp (setup, ramo normal), sem hardware: leitura tolerante,
// planBoot, restauração e gravação (NVS + cópia), na mesma ordem.
Config boot(FakeNvs& nvs, FakeBackup& bk, bool& restored) {
  Config cfg;
  const LoadResult r = loadConfig(nvs.blob, nvs.len, cfg);
  const cfgbackup::BootPlan plan = cfgbackup::planBoot(r.status, r.version, false, false);
  restored = false;
  if (plan.tryRestore) {
    cfgbackup::SlotInfo a, b;
    bk.read(a, b);
    restored = cfgbackup::restore(a, b, cfg) >= 0;
  }
  uint8_t enc[kConfigSize];
  encodeConfig(cfg, enc);
  if (restored || plan.migrate) {
    memcpy(nvs.blob, enc, kConfigSize);  // saveConfig: NVS e depois a cópia
    nvs.len = kConfigSize;
    bk.write(enc, kConfigSize);
  } else if (plan.syncBackup) {
    bk.write(enc, kConfigSize);
  }
  return cfg;
}

// Gravação feita pelo jogador (saveConfig).
void save(const Config& c, FakeNvs& nvs, FakeBackup& bk) {
  encodeConfig(c, nvs.blob);
  nvs.len = kConfigSize;
  bk.write(nvs.blob, kConfigSize);
}

}  // namespace

// ------------------------------------------------- leitura tolerante ----

// A-P2.7: um enum desconhecido no bloco global (firmware mais novo sem subir
// o formato) volta só aquele campo; os 4 perfis ficam.
void test_load_unknown_global_enum_keeps_profiles() {
  const Config good = tekken();
  uint8_t b[kConfigSize];
  encodeConfig(good, b);
  struct {
    size_t at;
    uint8_t v;
  } cases[] = {{1, 10} /* modo 10 sem o build composto */, {11, 3} /* layout de tela 3 */,
               {8, 2} /* layout HID 2 */, {12, 2}, {13, 0x80} /* opção nova */, {4, 9}, {3, 7},
               {7, 2}, {10, 200}, {2, 2}, {14, 0x01} /* nome USB com controle */};
  for (const auto& x : cases) {
    uint8_t m[kConfigSize];
    memcpy(m, b, sizeof(m));
    m[x.at] = x.v;
    Config c;
    TEST_ASSERT_FALSE(decodeConfig(m, sizeof(m), c));  // de fora: estrito
    const LoadResult r = loadConfig(m, sizeof(m), c);
    TEST_ASSERT_EQUAL(LoadStatus::Recovered, r.status);
    TEST_ASSERT_TRUE(r.badGlobal);
    TEST_ASSERT_EQUAL_HEX8(0, r.badProfiles);
    TEST_ASSERT_TRUE(isValid(c));
    for (uint8_t i = 0; i < kProfiles; ++i) TEST_ASSERT_TRUE(c.profiles[i] == good.profiles[i]);
  }
  // Só o campo ruim volta: modo 10 -> HID, o resto do global fica.
  uint8_t m[kConfigSize];
  memcpy(m, b, sizeof(m));
  m[1] = 10;
  Config c;
  loadConfig(m, sizeof(m), c);
  TEST_ASSERT_EQUAL(InputMode::Hid, c.mode);
  TEST_ASSERT_EQUAL_UINT8(2, c.orientation);
  TEST_ASSERT_EQUAL_UINT8(1, c.active);
  TEST_ASSERT_EQUAL_STRING("Meu Stick", c.usbName);
  // Versão desconhecida ou bloco curto continuam inválidos.
  m[0] = 0;
  TEST_ASSERT_EQUAL(LoadStatus::Invalid, loadConfig(m, sizeof(m), c).status);
  TEST_ASSERT_EQUAL(LoadStatus::Invalid, loadConfig(b, kConfigSize - 1, c).status);
}

// Revisão (achado 2): a trava falha fechada. Byte da trava desconhecido num
// bloco com a trava ligada termina com a trava LIGADA (antes: desligada, e o
// boot não tentava a cópia A/B).
void test_load_unknown_lock_byte_fails_closed() {
  Config locked = tekken();
  locked.lockMenu = true;
  uint8_t b[kConfigSize];
  encodeConfig(locked, b);
  for (uint8_t v : {uint8_t{2}, uint8_t{0x80}, uint8_t{0xFF}}) {
    b[2] = v;
    Config c;
    const LoadResult r = loadConfig(b, sizeof(b), c);
    TEST_ASSERT_EQUAL(LoadStatus::Recovered, r.status);
    TEST_ASSERT_TRUE(r.badGlobal);
    TEST_ASSERT_TRUE(c.lockMenu);
    TEST_ASSERT_FALSE(configChangeAllowed(c, Config{}));  // nada destrava
  }
  b[2] = 0;  // 0 continua desligada
  Config c;
  TEST_ASSERT_EQUAL(LoadStatus::Ok, loadConfig(b, sizeof(b), c).status);
  TEST_ASSERT_FALSE(c.lockMenu);
}

// Revisão (achado 2): um bit novo no byte de opções só marca o campo; os bits
// conhecidos (rádio desligado, XInput completo) continuam valendo.
void test_load_unknown_option_bit_keeps_known_bits() {
  Config c0 = tekken();
  c0.wifiDisabled = true;
  c0.xinputFull = true;
  uint8_t b[kConfigSize];
  encodeConfig(c0, b);
  b[13] |= 0x80;
  Config c;
  const LoadResult r = loadConfig(b, sizeof(b), c);
  TEST_ASSERT_EQUAL(LoadStatus::Recovered, r.status);
  TEST_ASSERT_TRUE(r.badGlobal);
  TEST_ASSERT_TRUE(c.wifiDisabled);
  TEST_ASSERT_TRUE(c.xinputFull);
  TEST_ASSERT_FALSE(decodeConfig(b, sizeof(b), c));  // de fora: estrito
  // Só o rádio desligado e um bit novo: o XInput completo fica desligado.
  b[13] = kOptWifiDisabled | 0x40;
  Config d;
  loadConfig(b, sizeof(b), d);
  TEST_ASSERT_TRUE(d.wifiDisabled);
  TEST_ASSERT_FALSE(d.xinputFull);
}

// A-P3.9: o estrito exige o tamanho exato da versão (como o JS); a leitura
// da NVS aceita bytes a mais e marca Recovered.
void test_decode_exact_size() {
  uint8_t b[kConfigSize + 4] = {};
  const Config good = tekken();
  encodeConfig(good, b);
  Config c;
  TEST_ASSERT_TRUE(decodeConfig(b, kConfigSize, c));
  TEST_ASSERT_FALSE(decodeConfig(b, kConfigSize + 1, c));
  LoadResult r = loadConfig(b, kConfigSize + 1, c);
  TEST_ASSERT_EQUAL(LoadStatus::Recovered, r.status);
  TEST_ASSERT_TRUE(c == good);
  // v1 com 1 byte a mais (81 = tamanho do v2) não passa como v1.
  uint8_t v1[kConfigSizeV2] = {};
  v1[0] = kFormatVersionV1;
  for (uint8_t i = 0; i < kProfiles; ++i)
    for (uint8_t k = 0; k < kButtons; ++k) v1[kGlobalSizeV1 + i * kProfileSizeV2 + 2 + k] = k;
  TEST_ASSERT_TRUE(decodeConfig(v1, kConfigSizeV1, c));
  TEST_ASSERT_FALSE(decodeConfig(v1, kConfigSizeV1 + 1, c));
}

// ------------------------------------------------------ cópia A/B ----

// A-P3.5: sem cópia válida (CRC estragado), o seq continua depois do maior
// legível; não volta a 1.
void test_backup_seq_survives_bad_crc() {
  uint8_t s0[cfgbackup::kSlotSize], s1[cfgbackup::kSlotSize];
  uint8_t blob[kConfigSize];
  encodeConfig(Config{}, blob);
  cfgbackup::encodeSlot(blob, sizeof(blob), 41, s0, sizeof(s0));
  cfgbackup::encodeSlot(blob, sizeof(blob), 42, s1, sizeof(s1));
  s0[cfgbackup::kHeaderSize] ^= 1;  // estraga a carga das duas
  s1[cfgbackup::kHeaderSize] ^= 1;
  cfgbackup::SlotInfo a = cfgbackup::decodeSlot(s0, sizeof(s0));
  cfgbackup::SlotInfo b = cfgbackup::decodeSlot(s1, sizeof(s1));
  TEST_ASSERT_FALSE(a.valid);
  TEST_ASSERT_TRUE(a.magic);
  cfgbackup::WritePlan p = cfgbackup::planWrite(a, b);
  TEST_ASSERT_EQUAL_UINT32(43, p.seq);
  TEST_ASSERT_EQUAL_UINT8(0, p.slot);  // não por cima da de seq maior
  // Só uma com o magic; e com volta do contador.
  cfgbackup::SlotInfo none;
  p = cfgbackup::planWrite(a, none);
  TEST_ASSERT_EQUAL_UINT32(42, p.seq);
  TEST_ASSERT_EQUAL_UINT8(1, p.slot);
  a.seq = 0xFFFFFFFFu;
  b.seq = 1;  // b é a mais nova (deu a volta)
  p = cfgbackup::planWrite(a, b);
  TEST_ASSERT_EQUAL_UINT32(2, p.seq);
  TEST_ASSERT_EQUAL_UINT8(0, p.slot);
  p = cfgbackup::planWrite(b, none);
  TEST_ASSERT_EQUAL_UINT32(2, p.seq);
  // Nada legível: começa em 1.
  p = cfgbackup::planWrite(none, none);
  TEST_ASSERT_EQUAL_UINT32(1, p.seq);
  TEST_ASSERT_EQUAL_UINT8(0, p.slot);
}

void test_boot_plan_table() {
  using cfgbackup::planBoot;
  cfgbackup::BootPlan p = planBoot(LoadStatus::Empty, 0, false, false);
  TEST_ASSERT_TRUE(p.tryRestore);
  TEST_ASSERT_FALSE(p.migrate || p.syncBackup);
  p = planBoot(LoadStatus::Invalid, 0, false, false);  // A-P2.6
  TEST_ASSERT_TRUE(p.tryRestore);
  TEST_ASSERT_FALSE(p.syncBackup);
  p = planBoot(LoadStatus::Ok, kFormatVersion, false, false);
  TEST_ASSERT_TRUE(p.syncBackup);
  TEST_ASSERT_FALSE(p.tryRestore || p.migrate);
  for (uint8_t v = kFormatVersionV1; v < kFormatVersion; ++v) {  // A-P3.14
    p = planBoot(LoadStatus::Ok, v, false, false);
    TEST_ASSERT_TRUE(p.migrate);
    TEST_ASSERT_FALSE(p.syncBackup);
  }
  for (LoadStatus st : {LoadStatus::Recovered, LoadStatus::Newer}) {
    p = planBoot(st, kFormatVersion, false, false);
    TEST_ASSERT_FALSE(p.tryRestore || p.migrate || p.syncBackup);
  }
  p = planBoot(LoadStatus::Empty, 0, true, false);  // só as chaves 1.x
  TEST_ASSERT_TRUE(p.migrate);
  TEST_ASSERT_FALSE(p.tryRestore);
  for (LoadStatus st : {LoadStatus::Empty, LoadStatus::Invalid, LoadStatus::Ok}) {
    p = planBoot(st, kFormatVersion, true, true);  // modo seguro: nada
    TEST_ASSERT_FALSE(p.tryRestore || p.migrate || p.syncBackup);
  }
}

// A-P2.6: o cenário do relatório numa partição falsa. Antes, uma NVS
// inválida contava como "achada": o boot gravava o blob cru como a cópia
// mais nova, a gravação seguinte punha o padrão na outra, e os perfis
// sumiam das duas.
void test_boot_invalid_nvs_restores_and_keeps_backups_canonical() {
  FakeNvs nvs;
  FakeBackup bk;
  const Config good = tekken();
  save(good, nvs, bk);
  Config older = good;
  older.profiles[0].socd = SocdMode::Neutral;
  save(older, nvs, bk);
  save(good, nvs, bk);  // as duas cópias com dados bons; a mais nova = good
  // A NVS fica inválida (bloco curto, versão 0...).
  nvs.len = 50;
  bool restored = false;
  Config c = boot(nvs, bk, restored);
  TEST_ASSERT_TRUE(restored);
  TEST_ASSERT_TRUE(c == good);
  TEST_ASSERT_EQUAL_UINT32(kConfigSize, nvs.len);  // regravada no formato atual
  bk.expectCanonical();
  // Próximo boot: NVS boa, nada restaurado, cópia continua boa.
  c = boot(nvs, bk, restored);
  TEST_ASSERT_FALSE(restored);
  TEST_ASSERT_TRUE(c == good);
  bk.expectCanonical();
}

// A-P2.6 + A-P2.7: voltar de um firmware com o modo 10 (ou um enum novo)
// não apaga as cópias: a NVS é lida "recuperada", o boot não grava nada, e
// os perfis ficam.
void test_boot_recovered_nvs_does_not_touch_backups() {
  FakeNvs nvs;
  FakeBackup bk;
  const Config good = tekken();
  save(good, nvs, bk);
  nvs.blob[1] = 10;  // modo XInput composto
  const int writes = bk.writes;
  bool restored = false;
  const Config c = boot(nvs, bk, restored);
  TEST_ASSERT_FALSE(restored);
  TEST_ASSERT_EQUAL(writes, bk.writes);
  TEST_ASSERT_EQUAL_UINT8(10, nvs.blob[1]);  // a NVS não foi regravada
  for (uint8_t i = 0; i < kProfiles; ++i) TEST_ASSERT_TRUE(c.profiles[i] == good.profiles[i]);
}

// A-P3.14: um bloco v3 válido é migrado no boot (NVS e cópia no formato
// atual), nunca copiado cru para a cópia A/B.
void test_boot_migrates_v3_and_backup_is_v4() {
  FakeNvs nvs;
  FakeBackup bk;
  // v3: global de 13 bytes + 4 perfis de 20 (o golden do test_v3).
  const uint8_t v3[kConfigSizeV3] = {
      3, 2, 0, 1, 6, 0xe8, 3, 1, 1, 0x40, 5, 1, 1,
      1, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 1,
      0, 1, 0, 1, 2, 3, 5, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 0,
      3, 2, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0xff, 0,
      4, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 0};
  memcpy(nvs.blob, v3, sizeof(v3));
  nvs.len = sizeof(v3);
  bool restored = false;
  const Config c = boot(nvs, bk, restored);
  TEST_ASSERT_FALSE(restored);
  TEST_ASSERT_EQUAL_UINT32(kConfigSize, nvs.len);
  TEST_ASSERT_EQUAL_HEX8(kFormatVersion, nvs.blob[0]);
  TEST_ASSERT_EQUAL(1, bk.writes);
  bk.expectCanonical();
  cfgbackup::SlotInfo a, b;
  bk.read(a, b);
  Config fromBackup;
  TEST_ASSERT_TRUE(cfgbackup::restore(a, b, fromBackup) >= 0);
  TEST_ASSERT_TRUE(fromBackup == c);
}

// --------------------------------------------------- protocolo WebHID ----

// A-P3.11: uma mudança feita no controle entre os SETs e o comando
// (atalho, menu, chave) não é desfeita pelo Apply: recusa "desatualizado".
void test_endpoint_stale_edit_refused() {
  feature::Endpoint ep;
  Config cur;
  ep.publish(cur);
  uint8_t b[feature::kMaxReportSize];
  Config want = cur;
  want.orientation = 3;
  feature::encodeInfo(want, 0, feature::Status::Idle, b);
  ep.set(feature::kIdInfo, b, feature::kInfoSize);
  TEST_ASSERT_EQUAL(feature::Status::Accepted, ep.status());
  // Troca de perfil pelo atalho no meio da edição.
  cur.active = 2;
  ep.publish(cur);
  feature::encodeCommand(feature::Command::Apply, b);
  ep.set(feature::kIdCommand, b, feature::kCommandSize);
  Config out;
  TEST_ASSERT_EQUAL(feature::Command::None, ep.take(out));
  TEST_ASSERT_EQUAL(feature::Status::Stale, ep.status());
  // A página lê de novo e refaz: aceito.
  want = cur;
  want.orientation = 3;
  feature::encodeInfo(want, 0, feature::Status::Idle, b);
  ep.set(feature::kIdInfo, b, feature::kInfoSize);
  feature::encodeCommand(feature::Command::SaveReboot, b);
  ep.set(feature::kIdCommand, b, feature::kCommandSize);
  TEST_ASSERT_EQUAL(feature::Command::SaveReboot, ep.take(out));
  TEST_ASSERT_EQUAL_UINT8(2, out.active);
  TEST_ASSERT_EQUAL_UINT8(3, out.orientation);
  // Publicar a MESMA config (laço publicando de novo) não estraga a edição.
  ep.publish(out);
  feature::encodeInfo(out, 0, feature::Status::Idle, b);
  ep.set(feature::kIdInfo, b, feature::kInfoSize);
  ep.publish(out);
  feature::encodeCommand(feature::Command::Apply, b);
  ep.set(feature::kIdCommand, b, feature::kCommandSize);
  TEST_ASSERT_EQUAL(feature::Command::Apply, ep.take(out));
  // Sem edição (só o comando): mudança no controle não incomoda.
  cur.active = 0;
  ep.publish(cur);
  ep.set(feature::kIdCommand, b, feature::kCommandSize);
  TEST_ASSERT_EQUAL(feature::Command::Apply, ep.take(out));
  TEST_ASSERT_TRUE(out == cur);
}

// A-P2.8: resultado da última gravação, contador e leitura do boot no
// diagnóstico (ID 10, bytes [19] e [60..62]); kDiagNoBackup (A-P3.29).
void test_diag_save_and_load_fields() {
  feature::Diag d;
  d.flags = feature::kDiagNoBackup;
  d.lastSave = feature::SaveResult::ReadOnly;
  d.saveCount = 200;
  d.loadStatus = static_cast<uint8_t>(LoadStatus::Recovered);
  d.loadBadProfiles = 0x1A;  // só os 4 bits baixos
  d.loadBadGlobal = true;
  uint8_t out[feature::kDiagSize];
  TEST_ASSERT_EQUAL(feature::kDiagSize, feature::encodeDiag(d, out));
  TEST_ASSERT_EQUAL_HEX8(0x10, out[1]);
  TEST_ASSERT_EQUAL_HEX8(5, out[19]);
  TEST_ASSERT_EQUAL_HEX8(200, out[60]);
  TEST_ASSERT_EQUAL_HEX8(1, out[61]);
  TEST_ASSERT_EQUAL_HEX8(0x1A, out[62]);
  TEST_ASSERT_TRUE(static_cast<uint8_t>(feature::kLastStatus) <= 10);
  TEST_ASSERT_EQUAL_UINT8(9, static_cast<uint8_t>(feature::Status::SaveFailed));
  TEST_ASSERT_EQUAL_UINT8(10, static_cast<uint8_t>(feature::Status::Stale));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_load_unknown_global_enum_keeps_profiles);
  RUN_TEST(test_load_unknown_lock_byte_fails_closed);
  RUN_TEST(test_load_unknown_option_bit_keeps_known_bits);
  RUN_TEST(test_decode_exact_size);
  RUN_TEST(test_backup_seq_survives_bad_crc);
  RUN_TEST(test_boot_plan_table);
  RUN_TEST(test_boot_invalid_nvs_restores_and_keeps_backups_canonical);
  RUN_TEST(test_boot_recovered_nvs_does_not_touch_backups);
  RUN_TEST(test_boot_migrates_v3_and_backup_is_v4);
  RUN_TEST(test_endpoint_stale_edit_refused);
  RUN_TEST(test_diag_save_and_load_fields);
  return UNITY_END();
}
