# Como contribuir

Obrigado pelo interesse! O projeto é documentado em português do Brasil, mas issues e pull requests em inglês ou espanhol também são bem-vindos.

Ao participar, você aceita o [Código de Conduta](CODE_OF_CONDUCT.md). Falhas de segurança vão pelo relato privado descrito no [SECURITY.md](SECURITY.md), nunca por issue pública.

## Regras do projeto

- **Tudo é gerado por código.** O case vem de `case/gerar_case.py` e a PCB do gerador em `hardware/`. Os sketches Arduino vêm de `firmware/arduino/gerar_sketch.py`. Corrija o gerador, nunca o arquivo gerado.
- **Medidas reais.** Toda medida de peça precisa de uma fonte (datasheet, STEP do fabricante ou paquímetro). Se for estimativa, diga isso no código e na documentação.
- **Firmware com o mínimo de bibliotecas.** Prefira as APIs nativas do ESP-IDF e da TinyUSB que já vêm no núcleo Arduino. Uma biblioteca nova precisa de uma boa justificativa.
- **Regras de torneio.** Não aceitamos turbo, macros nem "um botão aciona vários comandos" (EVO, Capcom Pro Tour, Tekken World Tour e Combo Breaker proíbem). O padrão de fábrica continua SOCD Neutro. Não escreva "legal em torneio" de forma genérica: cada evento tem a sua regra, e a referência é [docs/torneio.md](docs/torneio.md).
- **Validação física só com teste real.** Não marque algo como testado em hardware sem ter montado ou impresso.

## Antes de abrir um pull request

Os mesmos comandos do CI, todos a partir da raiz do repositório:

```bash
cd firmware
pio test -e native                    # lógica (SOCD, perfis, atalhos, relatórios, protocolo)
pio test -e native_asan               # a mesma, com AddressSanitizer e UBSan (-O1 -Werror)
pio test -e native_cov && gcovr       # cobertura; o gcovr (>= 8) lê firmware/gcovr.cfg e falha abaixo do limite
pio run -e esp32s3                    # compila o firmware
cd ..

python3 firmware/tools/gerar_pagina.py     # se mexeu em firmware/web/ (gera web_page.h e docs/configurar/protocolo.js)
python3 firmware/arduino/gerar_sketch.py   # se mexeu em src/, include/, lib/ ou na página (rode DEPOIS do gerar_pagina)
python3 firmware/tools/gerar_pagina.py --conferir
python3 firmware/arduino/gerar_sketch.py --conferir
python3 firmware/tools/conferir_descritores.py   # descritores USB contra o snapshot e os tamanhos dos relatórios
python3 firmware/tools/conferir_versao.py        # VERSION, version.h, manifest do gravador e CHANGELOG
(cd firmware/web && node --test)                 # contrato do protocolo das páginas (Node 22; rode de dentro da pasta)
reuse lint                                       # licença de cada arquivo (pip install reuse)
```

- No Node 22, `node --test firmware/web/test/` não funciona (o argumento virou um padrão de arquivo). Rode `node --test` de dentro de `firmware/web`. Todo `.js` em `firmware/web/test/` roda como teste.
- `firmware/tools/descritores.snapshot.txt` só muda de propósito: `conferir_descritores.py --atualizar`, e explique no PR.
- Fuzz: `CXX=clang++ firmware/tools/fuzz.sh -t 60` (precisa de clang com libFuzzer; o CI roda toda semana).
- Se mexeu no case, rode `cd case && ../.venv-cad/bin/python gerar_case.py` e confira que as verificações passam. O CI também gera as variantes quando `case/**` muda.

O CI roda tudo isso, mais o zizmor nos workflows, a compilação do sketch com o `arduino-cli` (core esp32 4.0.0) e o ERC/DRC da PCB.

- A lógica nova vai para `firmware/lib/core/` e ganha teste em `firmware/test/` (`test_core`, `test_v3`, `test_propriedades` ou `test_vetores`).
- Mudou o protocolo das páginas? Atualize os vetores em `firmware/test/vetores/` (`gerar_vetores.py`): o C++ e o JavaScript são testados contra eles.
- O que depende do hardware fica em `firmware/src/`.
- Não edite arquivos gerados: `firmware/src/web_page.h`, os sketches de `firmware/arduino/`, `docs/configurar/protocolo.js`, `docs/gravar/firmware/`, as saídas do case e o `hardware/fab/`.
- Atualize o `CHANGELOG.md` na seção [Não lançado].
- Mudou pino? Atualize `docs/pinout.md` e `firmware/include/pins.h` juntos.

## Relatar um problema ou um teste

Use os formulários de issue do GitHub:
- **Bug:** algo não funciona como descrito.
- **Relato de hardware:** o resultado de um teste numa placa ou num console, seguindo o roteiro de [docs/compatibilidade.md](docs/compatibilidade.md). É o que mais ajuda agora: nada foi testado em hardware.
- **Medição de latência:** siga [docs/latencia.md](docs/latencia.md).
- **Pedido de recurso.**

Dúvidas e ideias soltas vão para as Discussions.

## Licença das contribuições

Ao enviar um pull request, você licencia a contribuição sob a licença do caminho que ela altera: MIT para código, CERN-OHL-P-2.0 para hardware e case, CC BY 4.0 para documentação e imagens (ver a seção *Licença* do [README](README.md#licença)). Arquivo novo precisa estar coberto pelo [REUSE.toml](REUSE.toml): o CI roda `reuse lint`.

## Versões e releases

O número da versão fica em `firmware/VERSION` e em `firmware/lib/core/src/version.h`. Para lançar:

1. `firmware/tools/subir_versao.sh X.Y.Z [--data AAAA-MM-DD] --com-bin`: atualiza `VERSION` e `version.h`, regera o sketch, transforma [Não lançado] em `## [X.Y.Z] - data` (e abre um [Não lançado] vazio) e regera as partes do gravador web e o `manifest.json` (`firmware/tools/gerar_bin_web.sh`). Recusa versão igual ou menor e [Não lançado] vazio. No fim, roda o `conferir_versao.py`.
2. `python3 firmware/tools/conferir_versao.py`: confere VERSION, `version.h`, o manifest do gravador (e que nenhuma parte cai na NVS) e o CHANGELOG.
3. Rode o workflow *release* pelo botão (*Run workflow*) com `dry_run` ligado (o padrão): ele gera tudo e sobe como artefato, sem publicar.
4. Crie a tag `vX.Y.Z`: ela publica a release, com o corpo tirado da seção do CHANGELOG, as somas SHA-256 e a atestação de proveniência.
