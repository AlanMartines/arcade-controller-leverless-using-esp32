# Como contribuir

Obrigado pelo interesse! O projeto é documentado em português do Brasil, mas issues e pull requests em inglês ou espanhol também são bem-vindos.

## Regras do projeto

- **Tudo é gerado por código.** O case vem de `case/gerar_case.py` e a PCB do gerador em `hardware/`. Os sketches Arduino vêm de `firmware/arduino/gerar_sketch.py`. Corrija o gerador, nunca o arquivo gerado.
- **Medidas reais.** Toda medida de peça precisa de uma fonte (datasheet, STEP do fabricante ou paquímetro). Se for estimativa, diga isso no código e na documentação.
- **Firmware com o mínimo de bibliotecas.** Prefira as APIs nativas do ESP-IDF e da TinyUSB que já vêm no núcleo Arduino. Uma biblioteca nova precisa de uma boa justificativa.
- **Legal em torneio.** Não aceitamos turbo, macros nem "um botão aciona vários comandos" (EVO, Capcom Pro Tour, Tekken World Tour e Combo Breaker proíbem). O padrão de fábrica precisa continuar legal: SOCD Neutro.
- **Validação física só com teste real.** Não marque algo como testado em hardware sem ter montado ou impresso.

## Antes de abrir um pull request

```bash
cd firmware
pio test -e native                    # lógica (SOCD, perfis, atalhos, relatórios)
pio run -e esp32s3                    # compila
python3 arduino/gerar_sketch.py       # se mexeu em src/ ou lib/
```

Se mexeu no case, rode `python3 case/gerar_case.py` e confira que as verificações passam. O CI roda tudo isso, mais o ERC/DRC da PCB.

- A lógica nova vai para `firmware/lib/core/` e ganha teste em `firmware/test/test_core/`.
- O que depende do hardware fica em `firmware/src/`.
- Atualize o `CHANGELOG.md` na seção da próxima versão.
- Mudou pino? Atualize `docs/pinout.md` e `firmware/include/pins.h` juntos.

## Relatar um problema

Inclua:
- a versão do firmware (aparece no log da porta `UART` e na página de configuração);
- o modo USB;
- a placa usada;
- o sistema operacional ou console;
- o que esperava e o que aconteceu.

Para resultados de latência, siga [docs/latencia.md](docs/latencia.md).

## Versões e releases

O número da versão fica em `firmware/VERSION` e em `firmware/lib/core/src/version.h`. Uma tag `vX.Y.Z` igual a esse número dispara o workflow de release. Depois de mudar o firmware, rode `firmware/tools/gerar_bin_web.sh` para atualizar o binário do gravador web.
