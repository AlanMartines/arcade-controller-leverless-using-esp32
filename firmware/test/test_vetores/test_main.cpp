// Confere o C++ contra os vetores fixos de firmware/test/vetores/protocolo4.json
// (os mesmos que a página confere com node --test; gerados por
// gerar_vetores4.py, implementação independente em Python). Rodar:
// pio test -e native
#include <unity.h>

#include <string>

#include "buttons.h"
#include "config.h"
#include "conformity.h"
#include "consoles.h"
#include "feature.h"
#include "keyboard.h"
#include "report.h"
#include "ruleset.h"
#include "json_mini.h"

void setUp() {}
void tearDown() {}

namespace {

Json gDoc;

bool loadVectors() {
  // O teste roda a partir da pasta do projeto (firmware/); __FILE__ cobre o resto.
  std::string here = __FILE__;
  here = here.substr(0, here.find_last_of('/') + 1);
  const std::string paths[] = {"test/vetores/protocolo4.json", here + "../vetores/protocolo4.json",
                               "firmware/test/vetores/protocolo4.json"};
  for (const auto& p : paths) {
    std::string text;
    if (readFile(p.c_str(), text)) return JsonParser(text).parse(gDoc);
  }
  return false;
}

void copyName(char* dst, size_t size, const std::string& s) {
  memset(dst, 0, size);
  memcpy(dst, s.data(), s.size() < size ? s.size() : size - 1);
}

Profile profileFrom(const Json& p, uint8_t index = 0) {
  Profile r = defaultProfile(index);
  r.socd = static_cast<SocdMode>(p["socd"].num());
  r.dpad = static_cast<DpadMode>(p["dpad"].num());
  r.fourWay = p["quatro_direcoes"].num();
  for (uint8_t b = 0; b < kButtons; ++b) r.remap[b] = static_cast<uint8_t>(p["remap"][b].num());
  r.enabled = p["ativado"].num();
  r.targetGame = static_cast<TargetGame>(p["jogo_alvo"].num());
  r.toggleMask = static_cast<uint32_t>(p["alternar"].num());
  copyName(r.name, sizeof(r.name), p["nome"].s);
  return r;
}

Config configFrom(const Json& j) {
  Config c;
  c.mode = static_cast<InputMode>(j["modo"].num());
  c.lockMenu = j["trava"].num();
  c.active = static_cast<uint8_t>(j["ativo"].num());
  c.orientation = static_cast<uint8_t>(j["orientacao"].num());
  c.debounceUs = static_cast<uint16_t>(j["debounce_us"].num());
  c.debounceConfirm = j["debounce_confirma"].num();
  c.hidLayout = static_cast<HidLayout>(j["layout_hid"].num());
  c.oledContrast = static_cast<uint8_t>(j["oled_contraste"].num());
  c.oledSleepMin = static_cast<uint8_t>(j["oled_apagar_min"].num());
  c.oledLayout = static_cast<OledLayout>(j["oled_layout"].num());
  c.xinputSubtype = static_cast<XInputSubtype>(j["xinput_subtipo"].num());
  copyName(c.usbName, sizeof(c.usbName), j["nome_usb"].s);
  c.wifiDisabled = j["sem_radio"].num();
  c.xinputFull = j["xinput_completo"].num();
  for (uint8_t i = 0; i < kProfiles; ++i) c.profiles[i] = profileFrom(j["perfis"][i], i);
  return c;
}

void expectBytes(const std::vector<uint8_t>& want, const uint8_t* got, size_t n, const Json* skip,
                 const std::string& name) {
  TEST_ASSERT_EQUAL_UINT32_MESSAGE(want.size(), n, name.c_str());
  for (size_t i = 0; i < n; ++i) {
    bool ignore = false;
    if (skip)
      for (const auto& s : skip->a) ignore |= static_cast<size_t>(s.n) == i;
    if (ignore) continue;
    char msg[160];
    snprintf(msg, sizeof(msg), "%s: byte %u", name.c_str(), static_cast<unsigned>(i));
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(want[i], got[i], msg);
  }
}

}  // namespace

void test_vectors_header() {
  TEST_ASSERT_TRUE_MESSAGE(gDoc.type == Json::Obj, "protocolo4.json não foi lido");
  TEST_ASSERT_EQUAL(feature::kProtocol, gDoc["protocolo"].num());
  TEST_ASSERT_EQUAL(kFormatVersion, gDoc["formato_config"].num());
  const Json& t = gDoc["tamanhos"];
  TEST_ASSERT_EQUAL(feature::kInfoSize, t["info"].num());
  TEST_ASSERT_EQUAL(kProfileSize, t["perfil"].num());
  TEST_ASSERT_EQUAL(kProfileSizeV3, t["perfil_v3"].num());
  TEST_ASSERT_EQUAL(kProfileSizeV2, t["perfil_v2"].num());
  TEST_ASSERT_EQUAL(feature::kCommandSize, t["comando"].num());
  TEST_ASSERT_EQUAL(feature::kStatsSize, t["estatisticas"].num());
  TEST_ASSERT_EQUAL(feature::kHistorySize, t["historico"].num());
  TEST_ASSERT_EQUAL(feature::kDiagSize, t["diagnostico"].num());
  TEST_ASSERT_EQUAL(feature::kCoreDumpSize, t["travamento"].num());
  TEST_ASSERT_EQUAL(feature::kPs3Size, t["ps3"].num());
  TEST_ASSERT_EQUAL(feature::kMaxReportSize, t["max_relatorio"].num());
  TEST_ASSERT_EQUAL(kConfigSize, t["config"].num());
  TEST_ASSERT_EQUAL(kConfigSizeV3, t["config_v3"].num());
  TEST_ASSERT_EQUAL(kConfigSizeV2, t["config_v2"].num());
  TEST_ASSERT_EQUAL(kConfigSizeV1, t["config_v1"].num());
  TEST_ASSERT_EQUAL(kProfileNameSize, t["nome_perfil"].num());
  TEST_ASSERT_EQUAL(kUsbNameSize, t["nome_usb"].num());
  TEST_ASSERT_EQUAL(feature::kHistoryEntries, t["historico_entradas"].num());
  TEST_ASSERT_EQUAL(feature::kBuildIdSize, t["build"].num());
  const Json& ids = gDoc["ids"];
  TEST_ASSERT_EQUAL(feature::kIdPs3, ids["ps3"].num());
  TEST_ASSERT_EQUAL(feature::kIdInfo, ids["info"].num());
  TEST_ASSERT_EQUAL(feature::kIdProfile0, ids["perfil0"].num());
  TEST_ASSERT_EQUAL(feature::kIdCommand, ids["comando"].num());
  TEST_ASSERT_EQUAL(feature::kIdStats, ids["estatisticas"].num());
  TEST_ASSERT_EQUAL(feature::kIdHistory, ids["historico"].num());
  TEST_ASSERT_EQUAL(feature::kIdDiag, ids["diagnostico"].num());
  TEST_ASSERT_EQUAL(feature::kIdCoreDump, ids["travamento"].num());
  TEST_ASSERT_EQUAL(kButtons, gDoc["botoes"].size());
  // Nenhum relatório passa do buffer da TinyUSB (64 com o ID).
  for (uint8_t id = 0; id < 16; ++id) TEST_ASSERT_LESS_OR_EQUAL(feature::kMaxReportSize, feature::reportSize(id));
  const auto ps3 = hexBytes(gDoc["ps3_hex"].s);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(ps3.data(), feature::kPs3Magic, feature::kPs3Size);
}

void test_vectors_rules() {
  const Json& r = gDoc["regras"];
  TEST_ASSERT_EQUAL(kTargetGames, r.size());
  for (uint8_t i = 0; i < kTargetGames; ++i) {
    const Json& e = r[i];
    TEST_ASSERT_EQUAL(i, e["id"].num());
    TEST_ASSERT_EQUAL_STRING(kRules[i].name, e["nome"].s.c_str());
    uint8_t mask = 0;
    for (const auto& s : e["socd_permitidos"].a) mask |= static_cast<uint8_t>(1u << s.n);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(kRules[i].socdAllowed, mask, kRules[i].name);
    TEST_ASSERT_EQUAL_MESSAGE(kRules[i].fourWayAllowed, e["quatro_direcoes"].num() != 0, kRules[i].name);
  }
}

void test_vectors_config() {
  const Json& list = gDoc["config"];
  TEST_ASSERT_GREATER_THAN(20, list.size());
  for (const auto& v : list.a) {
    const std::string name = v["nome"].s;
    const auto in = hexBytes(v["hex"].s);
    Config c;
    const bool ok = decodeConfig(in.data(), in.size(), c);
    TEST_ASSERT_EQUAL_MESSAGE(v["valido"].num() != 0, ok, name.c_str());
    TEST_ASSERT_EQUAL_MESSAGE(v["somente_leitura"].num() != 0, configIsReadOnly(in.data(), in.size()),
                              name.c_str());
    // A leitura tolerante sempre termina válida.
    Config tolerant;
    loadConfig(in.data(), in.size(), tolerant);
    TEST_ASSERT_TRUE_MESSAGE(isValid(tolerant), name.c_str());
    if (!ok) continue;
    TEST_ASSERT_TRUE_MESSAGE(c == configFrom(v["espera"]), name.c_str());
    uint8_t out[kConfigSize];
    encodeConfig(c, out);
    expectBytes(hexBytes(v["reencode_hex"].s), out, kConfigSize, nullptr, name);
  }
}

// A-P2.7: carga tolerante campo a campo (loadConfig).
void test_vectors_tolerant_load() {
  const Json& list = gDoc["carga_tolerante"];
  TEST_ASSERT_GREATER_THAN(8, list.size());
  for (const auto& v : list.a) {
    const std::string name = v["nome"].s;
    const auto in = hexBytes(v["hex"].s);
    Config c;
    const LoadResult r = loadConfig(in.data(), in.size(), c);
    TEST_ASSERT_EQUAL_MESSAGE(v["estado"].num(), static_cast<int>(r.status), name.c_str());
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(v["perfis_refeitos"].num(), r.badProfiles, name.c_str());
    TEST_ASSERT_EQUAL_MESSAGE(v["global_refeito"].num() != 0, r.badGlobal, name.c_str());
    TEST_ASSERT_TRUE_MESSAGE(isValid(c), name.c_str());
    TEST_ASSERT_TRUE_MESSAGE(c == configFrom(v["espera"]), name.c_str());
  }
  // Os nomes publicados batem com os enums.
  TEST_ASSERT_EQUAL(static_cast<int>(feature::kLastStatus) + 1, gDoc["situacoes"].o.size());
  TEST_ASSERT_EQUAL(static_cast<int>(feature::kLastStatus) + 1, gDoc["resposta_comando"].size());
  TEST_ASSERT_EQUAL(static_cast<int>(LoadStatus::Newer) + 1, gDoc["carga_estado"].o.size());
  TEST_ASSERT_EQUAL(static_cast<int>(feature::SaveResult::ReadOnly) + 1, gDoc["gravacao_resultado"].o.size());
  TEST_ASSERT_EQUAL(5, gDoc["diagnostico_estado"].o.size());
  TEST_ASSERT_EQUAL_STRING("sem_copia_ab", gDoc["diagnostico_estado"]["16"].s.c_str());
  TEST_ASSERT_EQUAL(16, feature::kDiagNoBackup);
}

void test_vectors_info() {
  for (const auto& v : gDoc["info"].a) {
    const std::string name = v["nome"].s;
    const Config c = configFrom(v["config"]);
    uint8_t out[feature::kInfoSize];
    feature::encodeInfo(c, static_cast<uint8_t>(v["estado"].num()),
                        static_cast<feature::Status>(v["situacao"].num()), out);
    const auto want = hexBytes(v["hex"].s);
    expectBytes(want, out, feature::kInfoSize, &v["ignorar_bytes"], name);
    Config back;
    TEST_ASSERT_EQUAL(feature::Status::Accepted,
                      feature::decodeInfo(want.data(), want.size(), Config{}, back));
    Config onlyGlobal = c;
    for (uint8_t i = 0; i < kProfiles; ++i) onlyGlobal.profiles[i] = defaultProfile(i);
    TEST_ASSERT_TRUE_MESSAGE(back == onlyGlobal, name.c_str());
  }
}

void test_vectors_profile_and_conformity() {
  for (const auto& v : gDoc["perfil"].a) {
    const Profile p = profileFrom(v["perfil"]);
    uint8_t out[kProfileSize];
    encodeProfile(p, out);
    const auto want = hexBytes(v["hex"].s);
    expectBytes(want, out, kProfileSize, nullptr, v["nome"].s);
    Profile back;
    TEST_ASSERT_TRUE(decodeProfile(want.data(), want.size(), back));
    TEST_ASSERT_TRUE(back == p);
    TEST_ASSERT_EQUAL_HEX8(v["avisos"].num(), conformityFlags(p));
  }
  TEST_ASSERT_GREATER_THAN(8, gDoc["conformidade"].size());
  for (const auto& v : gDoc["conformidade"].a) {
    const Profile p = profileFrom(v["perfil"]);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(v["avisos"].num(), conformityFlags(p), v["nome"].s.c_str());
  }
  for (const auto& kv : gDoc["avisos"].o) {
    const uint8_t bit = static_cast<uint8_t>(atoi(kv.first.c_str()));
    TEST_ASSERT_EQUAL_STRING(kv.second.s.c_str(), conformityCode(bit));
  }
}

void test_vectors_commands() {
  TEST_ASSERT_EQUAL(static_cast<int>(feature::kLastCommand), gDoc["comando"].size());
  for (const auto& v : gDoc["comando"].a) {
    uint8_t out[feature::kCommandSize];
    const auto cmdValue = static_cast<feature::Command>(v["comando"].num());
    feature::encodeCommand(cmdValue, out);
    const auto want = hexBytes(v["hex"].s);
    expectBytes(want, out, feature::kCommandSize, nullptr, v["nome"].s);
    feature::Command cmd;
    TEST_ASSERT_EQUAL(feature::Status::Accepted, feature::parseCommand(want.data(), want.size(), cmd));
    TEST_ASSERT_EQUAL(v["comando"].num(), static_cast<int>(cmd));
    TEST_ASSERT_EQUAL_MESSAGE(v["bloqueado_pela_trava"].num() != 0, feature::commandBlockedByLock(cmd),
                              v["nome"].s.c_str());
    TEST_ASSERT_EQUAL_MESSAGE(v["precisa_confirmar"].num() != 0, feature::commandNeedsConfirm(cmd),
                              v["nome"].s.c_str());
  }
  for (const auto& v : gDoc["resposta_comando"].a) {
    uint8_t out[feature::kCommandSize];
    feature::encodeCommandReply(static_cast<feature::Status>(v["situacao"].num()), out);
    expectBytes(hexBytes(v["hex"].s), out, feature::kCommandSize, nullptr, v["nome"].s);
  }
}

void test_vectors_stats() {
  for (const auto& v : gDoc["estatisticas"].a) {
    const Json& f = v["campos"];
    feature::Stats s;
    s.flags = static_cast<uint8_t>(f["estado"].num());
    s.loopsPerSecond = static_cast<uint32_t>(f["voltas_s"].num());
    HistSummary* h[3] = {&s.loop, &s.press, &s.release};
    const char* k[3] = {"laco", "aperto", "soltura"};
    for (int i = 0; i < 3; ++i) {
      h[i]->p50 = static_cast<uint32_t>(f[k[i]]["p50"].num());
      h[i]->p99 = static_cast<uint32_t>(f[k[i]]["p99"].num());
      h[i]->max = static_cast<uint32_t>(f[k[i]]["max"].num());
      h[i]->count = static_cast<uint32_t>(f[k[i]]["n"].num());
    }
    s.minFreeHeap = static_cast<uint32_t>(f["heap_min"].num());
    for (int i = 0; i < 4; ++i) s.stackFree[i] = static_cast<uint16_t>(f["pilha_min"][i].num());
    s.uptimeS = static_cast<uint32_t>(f["ligado_s"].num());
    s.rejected = static_cast<uint32_t>(f["rejeitados"].num());
    s.pollsPerSecond = static_cast<uint32_t>(f["pollings_s"].num());
    s.pollIntervalP99Us = static_cast<uint32_t>(f["polling_p99_us"].num());
    s.isrToTaskP50Us = static_cast<uint32_t>(f["isr_usbd_p50_us"].num());
    s.isrToTaskP99Us = static_cast<uint32_t>(f["isr_usbd_p99_us"].num());
    uint8_t out[feature::kStatsSize];
    feature::encodeStats(s, out);
    expectBytes(hexBytes(v["hex"].s), out, feature::kStatsSize, nullptr, v["nome"].s);
  }
}

void test_vectors_history_diag_crash() {
  for (const auto& v : gDoc["historico"].a) {
    const Json& f = v["campos"];
    feature::History h;
    h.revision = static_cast<uint16_t>(f["revisao"].num());
    h.count = static_cast<uint8_t>(f["entradas"].size());
    for (uint8_t i = 0; i < h.count; ++i) {
      h.mask[i] = static_cast<uint32_t>(f["entradas"][i]["mascara"].num());
      h.dtUs[i] = static_cast<uint32_t>(f["entradas"][i]["dt_us"].num());
    }
    uint8_t out[feature::kHistorySize];
    TEST_ASSERT_EQUAL(feature::kHistorySize, feature::encodeHistory(h, out));
    expectBytes(hexBytes(v["hex"].s), out, feature::kHistorySize, nullptr, v["nome"].s);
  }
  for (const auto& v : gDoc["diagnostico"].a) {
    const Json& f = v["campos"];
    feature::Diag d;
    d.flags = static_cast<uint8_t>(f["estado"].num());
    d.stuckMask = static_cast<uint32_t>(f["presa_mascara"].num());
    d.stuckReason = static_cast<StuckReason>(f["presa_motivo"].num());
    const Json& t = f["autoteste"];
    d.shortTest.state = static_cast<ShortTestState>(t["estado"].num());
    d.shortTest.shorted = static_cast<uint32_t>(t["curtos"].num());
    d.shortTest.untested = static_cast<uint32_t>(t["nao_testados"].num());
    d.shortTest.pairs = static_cast<uint8_t>(t["pares"].num());
    d.shortTest.firstA = static_cast<uint8_t>(t["par_a"].num());
    d.shortTest.firstB = static_cast<uint8_t>(t["par_b"].num());
    d.saveStallUs = static_cast<uint32_t>(f["gravacao_max_us"].num());
    d.gpioDivergences = static_cast<uint32_t>(f["gpio_divergencias"].num());
    const auto sha = hexBytes(f["elf_sha256"].s);
    memcpy(d.elfSha, sha.data(), feature::kElfShaSize);
    copyName(d.buildId, sizeof(d.buildId), f["build"].s);
    d.lastSave = static_cast<feature::SaveResult>(f["gravacao"].num());
    d.saveCount = static_cast<uint8_t>(f["gravacoes"].num());
    d.loadStatus = static_cast<uint8_t>(f["carga"]["estado"].num());
    d.loadBadProfiles = static_cast<uint8_t>(f["carga"]["perfis_refeitos"].num());
    d.loadBadGlobal = f["carga"]["global_refeito"].num() != 0;
    uint8_t out[feature::kDiagSize];
    TEST_ASSERT_EQUAL(feature::kDiagSize, feature::encodeDiag(d, out));
    expectBytes(hexBytes(v["hex"].s), out, feature::kDiagSize, nullptr, v["nome"].s);
  }
  for (const auto& v : gDoc["travamento"].a) {
    const Json& f = v["campos"];
    feature::CoreDump c;
    c.present = f["presente"].num();
    copyName(c.task, sizeof(c.task), f["tarefa"].s);
    c.pc = static_cast<uint32_t>(f["pc"].num());
    c.addrCount = static_cast<uint8_t>(f["enderecos"].size());
    for (uint8_t i = 0; i < c.addrCount; ++i) c.addrs[i] = static_cast<uint32_t>(f["enderecos"][i].num());
    const std::vector<uint8_t> elf = hexBytes(f["elf"].s);  // A-P3.15
    TEST_ASSERT_EQUAL(feature::kCoreDumpElfSize, elf.size());
    for (uint8_t i = 0; i < feature::kCoreDumpElfSize; ++i) c.elf[i] = elf[i];
    uint8_t out[feature::kCoreDumpSize];
    TEST_ASSERT_EQUAL(feature::kCoreDumpSize, feature::encodeCoreDump(c, out));
    expectBytes(hexBytes(v["hex"].s), out, feature::kCoreDumpSize, nullptr, v["nome"].s);
  }
}

void test_vectors_retro_and_xinput_led() {
  TEST_ASSERT_EQUAL(6, gDoc["retro"].size());
  for (const auto& r : gDoc["retro"].a) {
    const uint8_t mode = static_cast<uint8_t>(r["modo"].num());
    TEST_ASSERT_TRUE(isRetroMode(static_cast<InputMode>(mode)));
    TEST_ASSERT_EQUAL(r["tamanho"].num(), retroReportSize(mode));
    for (const auto& v : r["relatorios"].a) {
      uint8_t out[kRetroReportMax];
      const uint8_t n = buildRetroReport(mode, static_cast<uint32_t>(v["botoes"].num()), out);
      expectBytes(hexBytes(v["hex"].s), out, n, nullptr,
                  r["nome"].s + " " + std::to_string(v["botoes"].num()));
    }
  }
  for (const auto& v : gDoc["xinput_led"].a) {
    const auto b = hexBytes(v["hex"].s);
    TEST_ASSERT_EQUAL_MESSAGE(v["jogador"].num(), xinputPlayerFromLed(b.data(), b.size()), v["hex"].s.c_str());
  }
}

void test_vectors_keyboard_and_hid_layout() {
  for (const auto& v : gDoc["teclado"].a) {
    uint8_t out[kKeyboardReportSize];
    buildKeyboardReport(static_cast<uint32_t>(v["botoes"].num()), out);
    expectBytes(hexBytes(v["hex"].s), out, kKeyboardReportSize, nullptr, "teclado " + std::to_string(v["botoes"].num()));
  }
  const Json& l = gDoc["hid_layout"];
  for (uint8_t i = 0; i < kButtons; ++i) {
    TEST_ASSERT_EQUAL(l["dinput"][i].num(), hidButtonBit(1u << i, HidLayout::DInput));
    TEST_ASSERT_EQUAL(l["android"][i].num(), hidButtonBit(1u << i, HidLayout::Android));
  }
}

int main() {
  UNITY_BEGIN();
  loadVectors();
  RUN_TEST(test_vectors_header);
  RUN_TEST(test_vectors_rules);
  RUN_TEST(test_vectors_config);
  RUN_TEST(test_vectors_tolerant_load);
  RUN_TEST(test_vectors_info);
  RUN_TEST(test_vectors_profile_and_conformity);
  RUN_TEST(test_vectors_commands);
  RUN_TEST(test_vectors_stats);
  RUN_TEST(test_vectors_history_diag_crash);
  RUN_TEST(test_vectors_retro_and_xinput_led);
  RUN_TEST(test_vectors_keyboard_and_hid_layout);
  return UNITY_END();
}
