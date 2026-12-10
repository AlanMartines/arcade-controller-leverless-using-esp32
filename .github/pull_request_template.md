## O que muda

<!-- Uma ou duas frases. Ligue a issue: "Fecha #123". -->

## Como foi testado

- [ ] `cd firmware && pio test -e native` (e `native_asan`, se mexeu em `lib/core`)
- [ ] `pio run -e esp32s3` compila
- [ ] Regenerei os arquivos gerados que dependem do que mudei (`gerar_sketch.py`, `gerar_pagina.py`, `gerar_case.py`, `gerar_bin_web.sh`) em vez de editá-los à mão
- [ ] Testei numa placa real: <!-- qual placa, modo e sistema; se não testou, deixe desmarcado e diga -->

## Lista de conferência

- [ ] O `CHANGELOG.md` tem uma linha em **[Não lançado]**
- [ ] Mudou pino? `docs/pinout.md` e `firmware/include/pins.h` juntos
- [ ] Medida nova de peça tem fonte (datasheet, desenho ou paquímetro), ou está marcada como estimativa
- [ ] Nada de turbo, macro nem "um botão, vários comandos"; o padrão de fábrica continua com SOCD Neutro
- [ ] Nenhuma biblioteca nova no firmware (ou a justificativa está acima)
- [ ] Arquivo novo coberto pelo `REUSE.toml` (`reuse lint` passa)
- [ ] Página nova em `docs/` está no `nav` do `mkdocs.yml` (`PYTHONPATH=. mkdocs build --strict` passa)

Ao enviar, você concorda em licenciar a contribuição sob a licença do caminho que ela altera (MIT para código, CERN-OHL-P-2.0 para hardware e case, CC BY 4.0 para documentação).
