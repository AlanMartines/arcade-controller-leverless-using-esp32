// Confere o C++ contra os vetores fixos de firmware/test/vetores/protocolo3.json
// (os mesmos que a página confere com node --test). Rodar: pio test -e native
#include <unity.h>

#include <string>

#include "buttons.h"
#include "config.h"
#include "feature.h"
#include "keyboard.h"
#include "report.h"
#include "json_mini.h"

void setUp() {}
void tearDown() {}

namespace {

Json gDoc;

bool loadVectors() {
  // O teste roda a partir da pasta do projeto (firmware/); __FILE__ cobre o resto.
  std::string here = __FILE__;
  here = here.substr(0, here.find_last_of('/') + 1);
  const std::string paths[] = {"test/vetores/protocolo3.json", here + "../vetores/protocolo3.json",
                               "firmware/test/vetores/protocolo3.json"};
  for (const auto& p : paths) {
    std::string text;
    if (readFile(p.c_str(), text)) return JsonParser(text).parse(gDoc);
  }
  return false;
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
  for (uint8_t i = 0; i < kProfiles; ++i) {
    const Json& p = j["perfis"][i];
    c.profiles[i].socd = static_cast<SocdMode>(p["socd"].num());
    c.profiles[i].dpad = static_cast<DpadMode>(p["dpad"].num());
    c.profiles[i].fourWay = p["quatro_direcoes"].num();
    for (uint8_t b = 0; b < kButtons; ++b)
      c.profiles[i].remap[b] = static_cast<uint8_t>(p["remap"][b].num());
  }
  return c;
}

Profile profileFrom(const Json& p) {
  Profile r;
  r.socd = static_cast<SocdMode>(p["socd"].num());
  r.dpad = static_cast<DpadMode>(p["dpad"].num());
  r.fourWay = p["quatro_direcoes"].num();
  for (uint8_t b = 0; b < kButtons; ++b) r.remap[b] = static_cast<uint8_t>(p["remap"][b].num());
  return r;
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
  TEST_ASSERT_TRUE_MESSAGE(gDoc.type == Json::Obj, "protocolo3.json não foi lido");
  TEST_ASSERT_EQUAL(feature::kProtocol, gDoc["protocolo"].num());
  TEST_ASSERT_EQUAL(kFormatVersion, gDoc["formato_config"].num());
  const Json& t = gDoc["tamanhos"];
  TEST_ASSERT_EQUAL(feature::kInfoSize, t["info"].num());
  TEST_ASSERT_EQUAL(kProfileSize, t["perfil"].num());
  TEST_ASSERT_EQUAL(kProfileSizeV2, t["perfil_v2"].num());
  TEST_ASSERT_EQUAL(feature::kCommandSize, t["comando"].num());
  TEST_ASSERT_EQUAL(feature::kStatsSize, t["estatisticas"].num());
  TEST_ASSERT_EQUAL(kConfigSize, t["config"].num());
  TEST_ASSERT_EQUAL(kConfigSizeV2, t["config_v2"].num());
  TEST_ASSERT_EQUAL(kConfigSizeV1, t["config_v1"].num());
  const Json& ids = gDoc["ids"];
  TEST_ASSERT_EQUAL(feature::kIdInfo, ids["info"].num());
  TEST_ASSERT_EQUAL(feature::kIdProfile0, ids["perfil0"].num());
  TEST_ASSERT_EQUAL(feature::kIdCommand, ids["comando"].num());
  TEST_ASSERT_EQUAL(feature::kIdStats, ids["estatisticas"].num());
  TEST_ASSERT_EQUAL(kButtons, gDoc["botoes"].size());
}

void test_vectors_config() {
  const Json& list = gDoc["config"];
  TEST_ASSERT_GREATER_THAN(5, list.size());
  for (const auto& v : list.a) {
    const std::string name = v["nome"].s;
    const auto in = hexBytes(v["hex"].s);
    Config c;
    const bool ok = decodeConfig(in.data(), in.size(), c);
    TEST_ASSERT_EQUAL_MESSAGE(v["valido"].num() != 0, ok, name.c_str());
    TEST_ASSERT_EQUAL_MESSAGE(v["somente_leitura"].num() != 0, configIsReadOnly(in.data(), in.size()),
                              name.c_str());
    if (!ok) continue;
    TEST_ASSERT_TRUE_MESSAGE(c == configFrom(v["espera"]), name.c_str());
    uint8_t out[kConfigSize];
    encodeConfig(c, out);
    expectBytes(hexBytes(v["reencode_hex"].s), out, kConfigSize, nullptr, name);
  }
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
    for (auto& p : onlyGlobal.profiles) p = Profile{};
    TEST_ASSERT_TRUE_MESSAGE(back == onlyGlobal, name.c_str());
  }
}

void test_vectors_profile() {
  for (const auto& v : gDoc["perfil"].a) {
    const Profile p = profileFrom(v["perfil"]);
    uint8_t out[kProfileSize];
    encodeProfile(p, out);
    const auto want = hexBytes(v["hex"].s);
    expectBytes(want, out, kProfileSize, nullptr, v["nome"].s);
    Profile back;
    TEST_ASSERT_TRUE(decodeProfile(want.data(), want.size(), back));
    TEST_ASSERT_TRUE(back == p);
  }
}

void test_vectors_commands() {
  TEST_ASSERT_EQUAL(static_cast<int>(feature::kLastCommand), gDoc["comando"].size());
  for (const auto& v : gDoc["comando"].a) {
    uint8_t out[feature::kCommandSize];
    feature::encodeCommand(static_cast<feature::Command>(v["comando"].num()), out);
    const auto want = hexBytes(v["hex"].s);
    expectBytes(want, out, feature::kCommandSize, nullptr, v["nome"].s);
    feature::Command cmd;
    TEST_ASSERT_EQUAL(feature::Status::Accepted, feature::parseCommand(want.data(), want.size(), cmd));
    TEST_ASSERT_EQUAL(v["comando"].num(), static_cast<int>(cmd));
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
    uint8_t out[feature::kStatsSize];
    feature::encodeStats(s, out);
    expectBytes(hexBytes(v["hex"].s), out, feature::kStatsSize, nullptr, v["nome"].s);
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
  RUN_TEST(test_vectors_config);
  RUN_TEST(test_vectors_info);
  RUN_TEST(test_vectors_profile);
  RUN_TEST(test_vectors_commands);
  RUN_TEST(test_vectors_stats);
  RUN_TEST(test_vectors_keyboard_and_hid_layout);
  return UNITY_END();
}
