#include "web_api.h"

#include <stdarg.h>
#include <stdio.h>

#include "buttons.h"

bool isWebConfigCombo(uint32_t held) { return held == btn::S2; }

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
  j.add("}");
  return j.done();
}

size_t formatInfoJson(char* out, size_t cap, const char* version, const char* ssid,
                      const char* partition, const int8_t gpioByBit[kButtons]) {
  if (out == nullptr || cap == 0) return 0;
  JsonOut j(out, cap);
  j.add("{\"versao\":");
  j.str(version);
  j.add(",\"rede\":");
  j.str(ssid);
  j.add(",\"particao\":");
  j.str(partition);
  j.add(",\"perfis\":%u,\"botoes\":%u,\"gpio\":[", kProfiles, kButtons);
  for (uint8_t i = 0; i < kButtons; ++i) j.add(i ? ",%d" : "%d", gpioByBit[i]);
  j.add("]}");
  return j.done();
}
