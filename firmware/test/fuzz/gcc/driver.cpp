// Substituto do libFuzzer para quando só há gcc (sem clang): chama
// LLVMFuzzerTestOneInput com entradas pseudoaleatórias (e mutações de
// sementes) por N segundos, sob -fsanitize=address,undefined. Não guia por
// cobertura: é bem mais fraco que o libFuzzer, serve de fumaça.
//
//   g++ -std=gnu++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all
//       -Ilib/core/src test/fuzz/<alvo>.cpp test/fuzz/gcc/driver.cpp lib/core/src/*.cpp -o alvo
//   ./alvo 60
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include <vector>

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
  std::vector<uint8_t> keep;  // última entrada, base de mutações
  const clock_t end = clock() + static_cast<clock_t>(seconds * CLOCKS_PER_SEC);
  unsigned long runs = 0;
  while (clock() < end) {
    std::vector<uint8_t> in;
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
    LLVMFuzzerTestOneInput(in.data(), in.size());
    if (rnd() % 16 == 0) keep = in;
    ++runs;
  }
  printf("ok: %lu execuções\n", runs);
  return 0;
}
