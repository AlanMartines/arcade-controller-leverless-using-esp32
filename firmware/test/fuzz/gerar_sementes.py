#!/usr/bin/env python3
"""Gera as sementes do fuzzing a partir dos vetores (A-P3.34).

Uso: python3 firmware/test/fuzz/gerar_sementes.py

Lê firmware/test/vetores/protocolo4.json (gerado por gerar_vetores4.py) e
escreve em firmware/test/fuzz/corpus/<alvo>/ os arquivos "v_*" (sobrescreve
só esses; as sementes feitas à mão continuam). Determinístico: rodar de novo
não muda nada se os vetores não mudaram.
"""
from __future__ import annotations

import json
import struct
import sys
import zlib
from pathlib import Path

AQUI = Path(__file__).resolve().parent
VETORES = AQUI.parent / "vetores" / "protocolo4.json"
CORPUS = AQUI / "corpus"

SLOT_MAGIC = b"LVCF"


def slot(payload: bytes, seq: int) -> bytes:
    """Setor da cópia A/B (config_backup.h): magic, seq u32, len u16, crc u32
    (CRC-32 de seq+len e depois da carga)."""
    meio = struct.pack("<IH", seq, len(payload))
    crc = zlib.crc32(payload, zlib.crc32(meio)) & 0xFFFFFFFF
    return SLOT_MAGIC + meio + struct.pack("<I", crc) + payload


def escrever(alvo: str, nome: str, dados: bytes, feitos: set[Path]) -> None:
    pasta = CORPUS / alvo
    pasta.mkdir(parents=True, exist_ok=True)
    arq = pasta / f"v_{nome}"
    arq.write_bytes(dados)
    feitos.add(arq)


def main() -> int:
    vet = json.loads(VETORES.read_text(encoding="utf-8"))
    feitos: set[Path] = set()
    configs = [(c["nome"], bytes.fromhex(c["hex"]), c["valido"]) for c in vet["config"]]

    # fuzz_decode_config: cada blob dos vetores, como está.
    for i, (_, blob, _) in enumerate(configs):
        escrever("fuzz_decode_config", f"config{i:02d}", blob, feitos)

    # fuzz_backup_slot, modo cru (data[0] >= 0x10): duas cópias com seq em
    # volta, CRC errado e uma apagada; e o modo estruturado (data[0] < 0x10).
    validos = [b for _, b, ok in configs if ok]
    for i, blob in enumerate(validos):
        a = slot(blob, 0xFFFFFFFF)
        b = slot(blob, 0)  # 0 é mais novo que 0xFFFFFFFF (volta)
        escrever("fuzz_backup_slot", f"volta{i:02d}", a + b, feitos)
        ruim = bytearray(slot(blob, 7))
        ruim[-1] ^= 0x55
        escrever("fuzz_backup_slot", f"crc_errado{i:02d}", bytes(ruim) + b"\xff" * len(ruim), feitos)
    # Estruturado: [modo<0x10][tipo A][seq A][carga...][tipo B][seq B][carga...]
    for versao in range(1, 6):
        tipo = 1 | ((versao - 1) << 2)  # montado, sem corrupção
        corrompe = 2 | ((versao - 1) << 2)
        corpo = bytes([0x00, tipo]) + struct.pack("<I", 5) + bytes(range(1, 200))
        escrever("fuzz_backup_slot", f"montado_v{versao}", corpo, feitos)
        corpo = bytes([0x00, corrompe]) + struct.pack("<I", 9) + bytes(range(1, 200))
        escrever("fuzz_backup_slot", f"corrompido_v{versao}", corpo, feitos)

    # fuzz_set_feature: [trava][id][len][bytes]...; 0xFE = mudança externa.
    ids = vet["ids"]
    perfil = bytes.fromhex(vet["perfil"][0]["hex"])
    info = bytes.fromhex(vet["info"][0]["hex"])
    aplicar = bytes.fromhex(vet["comando"][0]["hex"])

    def bloco(i: int, dados: bytes) -> bytes:
        return bytes([i, len(dados)]) + dados

    escrever("fuzz_set_feature", "perfil_aplicar",
             b"\x00" + bloco(ids["perfil0"], perfil) + bloco(ids["comando"], aplicar), feitos)
    escrever("fuzz_set_feature", "info_aplicar",
             b"\x00" + bloco(ids["info"], info) + bloco(ids["comando"], aplicar), feitos)
    escrever("fuzz_set_feature", "desatualizada",
             b"\x00" + bloco(ids["perfil0"], perfil) + bytes([0xFE, 0]) + bloco(ids["comando"], aplicar),
             feitos)
    escrever("fuzz_set_feature", "trava_por_fora",
             b"\x00" + bloco(ids["info"], info) + bytes([0xFE, 1]) + bloco(ids["comando"], aplicar), feitos)
    for c in vet["comando"]:
        escrever("fuzz_set_feature", f"comando{c['comando']:02d}_travado",
                 b"\x01" + bloco(ids["comando"], bytes.fromhex(c["hex"])), feitos)

    # fuzz_web_api: [flags][caminho]\0[host]\0[origin]\0
    def web(flags: int, caminho: str, host: str, origem: str) -> bytes:
        return bytes([flags]) + caminho.encode() + b"\0" + host.encode() + b"\0" + origem.encode() + b"\0"

    casos = {
        "post_ip": web(1, "/api/config", "192.168.4.1", "http://192.168.4.1"),
        "senha_padrao_nome": web(3, "/api/senha", "LEVERLESS.local:80", "http://leverless.local/"),
        "rebinding": web(1, "/api/config", "evil.com", "http://evil.com"),
        "porta_errada": web(0, "/", "192.168.4.1:8080", ""),
        "esquema_maiusculo": web(1, "/x", "192.168.4.1", "HTTP://192.168.4.1"),
        "barra_dupla": web(1, "/x", "192.168.4.1", "http://192.168.4.1//"),
    }
    for nome, dados in casos.items():
        escrever("fuzz_web_api", nome, dados, feitos)

    # Remove "v_*" que os vetores não geram mais.
    for pasta in CORPUS.iterdir():
        for arq in pasta.glob("v_*"):
            if arq not in feitos:
                arq.unlink()
    print(f"{len(feitos)} sementes em {CORPUS.relative_to(AQUI.parent.parent)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
