// Substituto do libFuzzer para quando só há gcc (sem clang): chama
// LLVMFuzzerTestOneInput com entradas pseudoaleatórias (e mutações de
// sementes) por N segundos, sob -fsanitize=address,undefined. Não guia por
// cobertura: é bem mais fraco que o libFuzzer, serve de fumaça.
//
//   g++ -std=gnu++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all
//       -Ilib/core/src test/fuzz/<alvo>.cpp test/fuzz/gcc/driver.cpp lib/core/src/*.cpp -o alvo
//   ./alvo 60 [PASTA_OU_ARQUIVO...]
//
// A-P3.34: as pastas/arquivos depois do tempo são sementes (como o corpus do
// libFuzzer): cada uma roda uma vez de cara e depois vira base de mutações.
#include <dirent.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>

#include <string>
#include <vector>

namespace {

// Entrada em execução: se o alvo abortar, vai para ./crash-gcc (para repetir
// com `./alvo 0 crash-gcc`). Não é seguro em sinal, mas é só ferramenta.
const std::vector<uint8_t>* gCurrent = nullptr;

void onAbort(int sig) {
  if (gCurrent != nullptr) {
    if (FILE* f = fopen("crash-gcc", "wb")) {
      fwrite(gCurrent->data(), 1, gCurrent->size(), f);
      fclose(f);
      fprintf(stderr, "entrada que quebrou: crash-gcc (%zu bytes)\n", gCurrent->size());
    }
  }
  signal(sig, SIG_DFL);
  raise(sig);
}

void loadFile(const std::string& path, std::vector<std::vector<uint8_t>>& out) {
  FILE* f = fopen(path.c_str(), "rb");
  if (f == nullptr) return;
  std::vector<uint8_t> buf;
  int c;
  while ((c = fgetc(f)) != EOF && buf.size() < (1u << 16)) buf.push_back(static_cast<uint8_t>(c));
  fclose(f);
  out.push_back(buf);
}

void loadPath(const std::string& path, std::vector<std::vector<uint8_t>>& out) {
  struct stat st;
  if (stat(path.c_str(), &st) != 0) return;
  if (!S_ISDIR(st.st_mode)) {
    loadFile(path, out);
    return;
  }
  DIR* d = opendir(path.c_str());
  if (d == nullptr) return;
  while (const dirent* e = readdir(d)) {
    if (e->d_name[0] == '.') continue;
    loadFile(path + "/" + e->d_name, out);
  }
  closedir(d);
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size);

int main(int argc, char** argv) {
  const double seconds = argc > 1 ? atof(argv[1]) : 10;
  uint32_t s = 0x12345678u;
  auto rnd = [&s]() {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
  };
  std::vector<std::vector<uint8_t>> seeds;
  for (int i = 2; i < argc; ++i) loadPath(argv[i], seeds);
  signal(SIGABRT, onAbort);
  signal(SIGSEGV, onAbort);
  for (const auto& in : seeds) {
    gCurrent = &in;
    LLVMFuzzerTestOneInput(in.data(), in.size());
  }
  std::vector<uint8_t> keep;  // última entrada, base de mutações
  const clock_t end = clock() + static_cast<clock_t>(seconds * CLOCKS_PER_SEC);
  unsigned long runs = 0;
  while (clock() < end) {
    std::vector<uint8_t> in;
    if (!seeds.empty() && rnd() % 4 == 0) keep = seeds[rnd() % seeds.size()];
    if (!keep.empty() && (rnd() & 1)) {
      in = keep;
      const unsigned flips = 1 + rnd() % 8;
      for (unsigned i = 0; i < flips; ++i) in[rnd() % in.size()] = static_cast<uint8_t>(rnd());
      if (rnd() % 4 == 0) in.resize(rnd() % (in.size() + 16));
    } else {
      in.resize(rnd() % 300);
      for (auto& b : in) b = static_cast<uint8_t>(rnd());
      // Às vezes começa com uma versão ou mágico conhecido.
      if (!in.empty() && rnd() % 2) in[0] = static_cast<uint8_t>(rnd() % 5);
    }
    gCurrent = &in;
    LLVMFuzzerTestOneInput(in.data(), in.size());
    if (rnd() % 16 == 0) keep = in;
    ++runs;
  }
  printf("ok: %zu sementes, %lu execuções\n", seeds.size(), runs);
  return 0;
}
