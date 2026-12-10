#include "wifi_screen.h"

#include <string.h>

namespace {

void copyLine(char* dst, const char* src) {
  size_t i = 0;
  for (; src != nullptr && src[i] != 0 && i < kWifiScreenCols; ++i) dst[i] = src[i];
  dst[i] = 0;
}

}  // namespace

void formatWifiScreen(const char* ssid, const char* password, bool (*drawable)(char), WifiScreen& out) {
  out = WifiScreen{};
  copyLine(out.line[0], "WIFI 192.168.4.1");
  copyLine(out.line[1], ssid);
  if (password == nullptr) return;
  copyLine(out.line[2], "SENHA:");
  bool fits = password[0] != 0 && strlen(password) <= kWifiScreenCols;
  for (const char* c = password; fits && *c; ++c) fits = drawable == nullptr || drawable(*c);
  copyLine(out.line[3], fits ? password : "(A ESCOLHIDA)");
}
