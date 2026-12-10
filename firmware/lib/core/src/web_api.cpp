#include "web_api.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "buttons.h"
#include "conformity.h"

bool isWebConfigCombo(uint32_t held, const Config& cfg) {
  return held == btn::S2 && !cfg.lockMenu && !cfg.wifiDisabled;
}

bool isDefaultWifiPassword(const char* s) {
  return s != nullptr && strcmp(s, kDefaultWifiPassword) == 0;
}

void makeWifiPassword(char* out, uint32_t (*rnd)()) {
  // Sem 0/O/o, 1/l/I/i: dá para ler na tela pequena e digitar no celular.
  static constexpr char kAlphabet[] = "abcdefghjkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  constexpr uint32_t n = sizeof(kAlphabet) - 1;
  constexpr uint32_t limit = 0xFFFFFFFFu - (0xFFFFFFFFu % n);  // sem viés de módulo
  for (size_t i = 0; i < kRandomPasswordLen; ++i) {
    uint32_t r;
    int tries = 0;
    do {
      r = rnd();
    } while (r >= limit && ++tries < 16);
    out[i] = kAlphabet[r % n];
  }
  out[kRandomPasswordLen] = 0;
}

namespace {

char lower(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; }

// `s` (até `len` letras) igual a `name`, sem diferenciar maiúsculas.
bool sameName(const char* s, size_t len, const char* name) {
  if (name == nullptr || strlen(name) != len) return false;
  for (size_t i = 0; i < len; ++i)
    if (lower(s[i]) != lower(name[i])) return false;
  return true;
}

// host[:80] com host = IP ou o nome do portal.
bool hostMatches(const char* s, size_t len, const char* portalHost) {
  if (s == nullptr || len == 0) return false;
  size_t hostLen = len;
  for (size_t i = 0; i < len; ++i) {
    if (s[i] == ':') {
      if (len - i != 3 || s[i + 1] != '8' || s[i + 2] != '0') return false;
      hostLen = i;
      break;
    }
  }
  if (hostLen == strlen(kWebIpText) && memcmp(s, kWebIpText, hostLen) == 0) return true;
  return portalHost != nullptr && portalHost[0] != 0 && sameName(s, hostLen, portalHost);
}

bool pathIs(const char* path, const char* p) { return path != nullptr && strcmp(path, p) == 0; }

}  // namespace

bool isAllowedHost(const char* host, const char* portalHost) {
  return host != nullptr && hostMatches(host, strlen(host), portalHost);
}

bool isAllowedOrigin(const char* origin, const char* portalHost) {
  if (origin == nullptr || origin[0] == 0) return true;
  static constexpr char kScheme[] = "http://";
  constexpr size_t k = sizeof(kScheme) - 1;
  if (strncmp(origin, kScheme, k) != 0) return false;
  const char* h = origin + k;
  size_t len = strlen(h);
  if (len > 0 && h[len - 1] == '/') --len;  // alguns mandam a barra final
  return hostMatches(h, len, portalHost);
}

WebVerdict webCheckRequest(bool isPost, const char* path, const char* host, const char* origin,
                           const char* portalHost, bool defaultPassword) {
  if (!isAllowedHost(host, portalHost)) return WebVerdict::BadHost;
  if (isPost && !isAllowedOrigin(origin, portalHost)) return WebVerdict::BadOrigin;
  if (defaultPassword) {
    if (isPost) {
      if (!pathIs(path, "/api/senha")) return WebVerdict::NeedNewPassword;
    } else if (pathIs(path, "/api/config") || pathIs(path, "/api/backup.json")) {
      return WebVerdict::NeedNewPassword;
    }
  }
  return WebVerdict::Allow;
}

bool isValidWifiPassword(const char* s, size_t len) {
  if (s == nullptr || len < kWifiPasswordMin || len > kWifiPasswordMax) return false;
  for (size_t i = 0; i < len; ++i)
    if (s[i] < 0x20 || s[i] > 0x7E) return false;
  return true;
}

size_t dnsAnswer(uint8_t* buf, size_t len, size_t cap, const uint8_t ip[4]) {
  constexpr size_t kHeader = 12;
  if (buf == nullptr || len < kHeader || cap < len) return 0;
  const bool isQuery = (buf[2] & 0x80) == 0;
  const uint8_t opcode = (buf[2] >> 3) & 0x0F;
  const unsigned questions = (buf[4] << 8) | buf[5];
  if (!isQuery || opcode != 0 || questions != 1) return 0;

  // Nome da pergunta: rótulos até o byte zero (sem compressão na pergunta).
  size_t p = kHeader;
  for (;;) {
    if (p >= len) return 0;
    const uint8_t l = buf[p];
    if (l == 0) {
      ++p;
      break;
    }
    if (l & 0xC0) return 0;
    p += 1u + l;
  }
  if (p + 4 > len) return 0;
  const bool typeA = buf[p] == 0 && buf[p + 1] == 1 && buf[p + 2] == 0 && buf[p + 3] == 1;
  const size_t end = p + 4;  // descarta registros extras (ex.: EDNS)
  const size_t total = end + (typeA ? 16u : 0u);
  if (total > cap) return 0;

  buf[2] = 0x84 | (buf[2] & 0x01);  // resposta, autoritativa, mantém RD
  buf[3] = 0x80;                    // RA, sem erro
  buf[6] = 0;
  buf[7] = typeA ? 1 : 0;           // respostas
  buf[8] = buf[9] = buf[10] = buf[11] = 0;
  if (typeA) {
    const uint8_t answer[16] = {0xC0, 0x0C,  // ponteiro para o nome da pergunta
                                0x00, 0x01, 0x00, 0x01,  // tipo A, classe IN
                                0x00, 0x00, 0x00, 0x3C,  // TTL 60 s
                                0x00, 0x04, ip[0], ip[1], ip[2], ip[3]};
    for (size_t i = 0; i < sizeof(answer); ++i) buf[end + i] = answer[i];
  }
  return total;
}

namespace {

// snprintf acumulado; marca estouro em `ok`.
struct JsonOut {
  char* out;
  size_t cap, n = 0;
  bool ok = true;

  JsonOut(char* o, size_t c) : out(o), cap(c) {}

  __attribute__((format(printf, 2, 3))) void add(const char* fmt, ...) {
    if (!ok) return;
    va_list ap;
    va_start(ap, fmt);
    const int w = vsnprintf(out + n, cap - n, fmt, ap);
    va_end(ap);
    if (w < 0 || static_cast<size_t>(w) >= cap - n) {
      ok = false;
      return;
    }
    n += static_cast<size_t>(w);
  }

  // Texto JSON com aspas; só escapa o que pode aparecer (aspas, barra e
  // controles), o resto passa como está (UTF-8).
  void str(const char* s) {
    add("\"");
    for (; ok && s && *s; ++s) {
      const unsigned char c = static_cast<unsigned char>(*s);
      if (c == '"' || c == '\\') add("\\%c", c);
      else if (c < 0x20) add("\\u%04x", c);
      else add("%c", c);
    }
    add("\"");
  }

  // Lista de kButtons números. Método (e não função solta): o pré-processador
  // da Arduino IDE não cria protótipos para ele antes de JsonOut existir.
  void array(const char* name, const uint32_t* v) {
    add(",\"%s\":[", name);
    for (uint8_t i = 0; i < kButtons; ++i) add(i ? ",%lu" : "%lu", static_cast<unsigned long>(v[i]));
    add("]");
  }

  void hist(const char* name, const HistSummary& h) {
    add(",\"%s\":{\"p50\":%lu,\"p99\":%lu,\"max\":%lu,\"n\":%lu}", name,
        static_cast<unsigned long>(h.p50), static_cast<unsigned long>(h.p99),
        static_cast<unsigned long>(h.max), static_cast<unsigned long>(h.count));
  }

  size_t done() { return ok ? n : 0; }
};

}  // namespace

size_t formatStatusJson(char* out, size_t cap, const WebStatus& s) {
  if (out == nullptr || cap == 0) return 0;
  JsonOut j(out, cap);
  j.add("{\"modo\":%u,\"ativo\":%u,\"trava\":%s,\"socd\":%u", s.mode, s.active,
        s.lock ? "true" : "false", s.socd);
  j.add(",\"fisico\":%lu,\"logico\":%lu,\"saida\":%lu", static_cast<unsigned long>(s.physical),
        static_cast<unsigned long>(s.logical), static_cast<unsigned long>(s.output));
  j.add(",\"ligado_s\":%lu", static_cast<unsigned long>(s.uptimeS));
  if (s.tempDeciC == INT16_MIN) j.add(",\"temp_c\":null");
  else j.add(",\"temp_c\":%s%d.%d", s.tempDeciC < 0 ? "-" : "", (s.tempDeciC < 0 ? -s.tempDeciC : s.tempDeciC) / 10,
             (s.tempDeciC < 0 ? -s.tempDeciC : s.tempDeciC) % 10);
  j.add(",\"voltas_s\":%lu,\"maior_intervalo_us\":%lu,\"clientes\":%u",
        static_cast<unsigned long>(s.loopsPerSecond), static_cast<unsigned long>(s.maxGapUs), s.stations);
  j.array("apertos", s.presses);
  j.array("repiques", s.bounces);
  j.add(",\"bypass\":%s,\"modo_seguro\":%s,\"somente_leitura\":%s,\"medindo\":%s",
        s.bypass ? "true" : "false", s.safeMode ? "true" : "false", s.readOnly ? "true" : "false",
        s.measuring ? "true" : "false");
  j.add(",\"avisos\":[");
  bool first = true;
  for (uint8_t bit = 1; bit != 0 && bit <= conformity::kLast; bit <<= 1) {
    if (!(s.conformity & bit)) continue;
    if (!first) j.add(",");
    j.str(conformityCode(bit));
    first = false;
  }
  j.add("]");
  j.add(",\"motivo_reset\":");
  if (s.resetReason) j.str(s.resetReason);
  else j.add("null");
  j.hist("laco_us", s.loop);
  j.hist("latencia_aperto_us", s.latPress);
  j.hist("latencia_soltura_us", s.latRelease);
  j.add(",\"heap_min\":%lu,\"pilha_min\":[%u,%u,%u,%u],\"rejeitados\":%lu",
        static_cast<unsigned long>(s.minFreeHeap), s.stackFree[0], s.stackFree[1], s.stackFree[2],
        s.stackFree[3], static_cast<unsigned long>(s.rejected));
  j.add(",\"perfil_nome\":");
  if (s.profileName) j.str(s.profileName);
  else j.add("null");
  j.add(",\"jogo_alvo\":%u,\"trava_chave\":%s,\"teste_polling\":%s,\"config_restaurada\":%s",
        s.targetGame, s.lockSwitch ? "true" : "false", s.pollingTest ? "true" : "false",
        s.configRestored ? "true" : "false");
  j.add(",\"pollings_s\":%lu,\"polling_p99_us\":%lu", static_cast<unsigned long>(s.pollsPerSecond),
        static_cast<unsigned long>(s.pollIntervalP99Us));
  j.hist("isr_usbd_us", s.isrToTask);
  j.add(",\"gravacao_max_us\":%lu,\"gpio_divergencias\":%lu",
        static_cast<unsigned long>(s.saveStallUs), static_cast<unsigned long>(s.gpioDivergences));
  j.add(",\"entrada_presa\":{\"mascara\":%lu,\"motivo\":%u}",
        static_cast<unsigned long>(s.stuckMask), static_cast<unsigned>(s.stuckReason));
  j.add(",\"autoteste\":{\"estado\":%u,\"curtos\":%lu,\"nao_testados\":%lu,\"pares\":%u",
        static_cast<unsigned>(s.shortTest.state), static_cast<unsigned long>(s.shortTest.shorted),
        static_cast<unsigned long>(s.shortTest.untested), s.shortTest.pairs);
  if (s.shortTest.firstA != 0xFF) j.add(",\"primeiro_par\":[%u,%u]}", s.shortTest.firstA, s.shortTest.firstB);
  else j.add(",\"primeiro_par\":null}");
  j.add(",\"travamento\":");
  if (!s.coreDump) {
    j.add("null");
  } else {
    j.add("{\"tarefa\":");
    j.str(s.coreDumpTask ? s.coreDumpTask : "");
    j.add(",\"pc\":\"0x%08lx\",\"enderecos\":[", static_cast<unsigned long>(s.coreDumpPc));
    const uint8_t n = s.coreDumpAddrs ? (s.coreDumpAddrCount > 8 ? 8 : s.coreDumpAddrCount) : 0;
    for (uint8_t i = 0; i < n; ++i)
      j.add(i ? ",\"0x%08lx\"" : "\"0x%08lx\"", static_cast<unsigned long>(s.coreDumpAddrs[i]));
    j.add("]}");
  }
  j.add(",\"elf_sha256\":");
  if (s.elfSha) j.str(s.elfSha);
  else j.add("null");
  j.add(",\"build\":");
  if (s.buildId) j.str(s.buildId);
  else j.add("null");
  j.add("}");
  return j.done();
}

size_t formatInfoJson(char* out, size_t cap, const char* version, const char* ssid,
                      const int8_t gpioByBit[kButtons]) {
  if (out == nullptr || cap == 0) return 0;
  JsonOut j(out, cap);
  j.add("{\"versao\":");
  j.str(version);
  j.add(",\"rede\":");
  j.str(ssid);
  j.add(",\"perfis\":%u,\"botoes\":%u,\"gpio\":[", kProfiles, kButtons);
  for (uint8_t i = 0; i < kButtons; ++i) j.add(i ? ",%d" : "%d", gpioByBit[i]);
  j.add("]}");
  return j.done();
}

size_t formatBackupJson(char* out, size_t cap, const Config& c, const char* version) {
  if (out == nullptr || cap == 0) return 0;
  uint8_t blob[kConfigSize];
  encodeConfig(c, blob);
  JsonOut j(out, cap);
  j.add("{\"formato\":%u,\"versao\":", kFormatVersion);
  j.str(version);
  j.add(",\"blob\":\"");
  for (size_t i = 0; i < kConfigSize; ++i) j.add("%02x", blob[i]);
  j.add("\",\"config\":{\"modo\":%u,\"trava\":%s,\"ativo\":%u,\"orientacao\":%u",
        static_cast<unsigned>(c.mode), c.lockMenu ? "true" : "false", c.active, c.orientation);
  j.add(",\"debounce_us\":%u,\"debounce_confirma\":%s,\"layout_hid\":%u", c.debounceUs,
        c.debounceConfirm ? "true" : "false", static_cast<unsigned>(c.hidLayout));
  j.add(",\"oled_contraste\":%u,\"oled_apagar_min\":%u,\"oled_layout\":%u,\"xinput_subtipo\":%u",
        c.oledContrast, c.oledSleepMin, static_cast<unsigned>(c.oledLayout),
        static_cast<unsigned>(c.xinputSubtype));
  j.add(",\"nome_usb\":");
  j.str(c.usbName);
  j.add(",\"sem_radio\":%s,\"xinput_completo\":%s", c.wifiDisabled ? "true" : "false",
        c.xinputFull ? "true" : "false");
  j.add(",\"perfis\":[");
  for (uint8_t i = 0; i < kProfiles; ++i) {
    const Profile& p = c.profiles[i];
    j.add("%s{\"nome\":", i ? "," : "");
    j.str(p.name);
    j.add(",\"ativado\":%s,\"jogo_alvo\":%u,\"alternar\":%lu", p.enabled ? "true" : "false",
          static_cast<unsigned>(p.targetGame), static_cast<unsigned long>(p.toggleMask));
    j.add(",\"socd\":%u,\"dpad\":%u,\"quatro_direcoes\":%s,\"remap\":[",
          static_cast<unsigned>(p.socd), static_cast<unsigned>(p.dpad), p.fourWay ? "true" : "false");
    for (uint8_t b = 0; b < kButtons; ++b) j.add(b ? ",%u" : "%u", p.remap[b]);
    j.add("]}");
  }
  j.add("]}}");
  return j.done();
}

namespace {
int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
}  // namespace

size_t parseBackupBlob(const char* json, size_t len, uint8_t* blob, size_t cap) {
  if (json == nullptr || blob == nullptr) return 0;
  static constexpr char kKey[] = "\"blob\"";
  constexpr size_t k = sizeof(kKey) - 1;
  size_t i = 0;
  for (;; ++i) {
    if (i + k > len) return 0;
    if (memcmp(json + i, kKey, k) == 0) break;
  }
  i += k;
  while (i < len && (json[i] == ' ' || json[i] == '\t' || json[i] == '\n' || json[i] == '\r')) ++i;
  if (i >= len || json[i] != ':') return 0;
  ++i;
  while (i < len && (json[i] == ' ' || json[i] == '\t' || json[i] == '\n' || json[i] == '\r')) ++i;
  if (i >= len || json[i] != '"') return 0;
  ++i;
  size_t n = 0;
  while (i < len && json[i] != '"') {
    if (i + 1 >= len || n >= cap) return 0;
    const int hi = hexDigit(json[i]), lo = hexDigit(json[i + 1]);
    if (hi < 0 || lo < 0) return 0;
    blob[n++] = static_cast<uint8_t>(hi << 4 | lo);
    i += 2;
  }
  if (i >= len) return 0;  // sem as aspas de fechamento
  return n;
}
