// Cópia A/B da configuração na partição `spiffs` (R2-P1.8).
//
// O núcleo Arduino (initArduino, esp32-hal-misc.c) apaga a NVS inteira se
// nvs_flash_init() devolver NO_FREE_PAGES ou NEW_VERSION_FOUND: somem
// perfis e mapeamento. A partição spiffs (1,5 MB na default_8MB.csv) não é
// usada pelo firmware nem tocada pelo gravador web. Guardamos nela o mesmo
// bloco `cfg` da NVS (encodeConfig), alternando entre dois setores de 4 KB:
//
//   setor A: offset 0     setor B: offset 4096
//   cabeçalho (14 bytes, little endian):
//     [0..3] "LVCF"   [4..7] seq (u32)   [8..9] len (u16)
//     [10..13] CRC-32 (IEEE 802.3, o do zlib) de [4..9] + carga
//   [14..14+len) carga = bloco da config (sem a senha do Wi-Fi)
//
// Escrita só depois de um nvs_commit OK, no setor que NÃO tem a cópia mais
// nova, com seq = mais nova + 1. No boot, sem `cfg` na NVS e com cópia
// válida: restaura, loga e marca "config restaurada" (relatórios 8 e 10).
// O padrão de fábrica apaga os dois setores. Aqui só a codificação e a
// escolha; o acesso à flash (esp_partition_*) é do firmware.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"

namespace cfgbackup {

constexpr uint32_t kSlotSize = 4096;
constexpr uint32_t kSlotOffset[2] = {0, 4096};
constexpr size_t kHeaderSize = 14;
constexpr size_t kMaxPayload = kSlotSize - kHeaderSize;
constexpr uint8_t kMagic[4] = {'L', 'V', 'C', 'F'};

// CRC-32 IEEE (polinômio refletido 0xEDB88320), encadeável: crc32(b, n2,
// crc32(a, n1)) == crc32(a+b). Mesmo valor de zlib.crc32 e esp_rom_crc32_le.
uint32_t crc32(const uint8_t* data, size_t len, uint32_t crc = 0);

// Monta o setor em `out` (cabeçalho + carga). Devolve kHeaderSize + len, ou
// 0 se len > kMaxPayload ou não couber em `cap`.
size_t encodeSlot(const uint8_t* payload, size_t len, uint32_t seq, uint8_t* out, size_t cap);

struct SlotInfo {
  bool valid = false;
  uint32_t seq = 0;
  uint16_t len = 0;
  const uint8_t* payload = nullptr;  // aponta para dentro do setor lido
};

// `slot`: bytes lidos da flash (`avail` deles, até kSlotSize). Setor apagado
// (0xFF), magic errado, len grande demais ou CRC errado = inválido.
SlotInfo decodeSlot(const uint8_t* slot, size_t avail);

// Índice (0 = A, 1 = B) da cópia válida mais nova (seq maior, com volta do
// contador), ou -1 se nenhuma.
int newestSlot(const SlotInfo& a, const SlotInfo& b);

struct WritePlan {
  uint8_t slot;  // 0 = A, 1 = B
  uint32_t seq;
};
// Onde e com que número gravar a próxima cópia.
WritePlan planWrite(const SlotInfo& a, const SlotInfo& b);

// false se a cópia mais nova já tem exatamente esta carga (não grava à toa).
bool needsWrite(const SlotInfo& a, const SlotInfo& b, const uint8_t* payload, size_t len);

// Restaura: a cópia mais nova cuja carga decodifica (decodeConfig, estrito);
// se ela não decodificar, tenta a outra. Devolve o índice usado ou -1 (aí
// `out` não muda).
int restore(const SlotInfo& a, const SlotInfo& b, Config& out);

}  // namespace cfgbackup
