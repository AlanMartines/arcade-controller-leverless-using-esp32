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
(cd firmware/web && npm test)                    # contrato do protocolo das páginas (Node 22; rode de dentro da pasta)
reuse lint                                       # licença de cada arquivo (ver "Dependências Python" abaixo)
PYTHONPATH=. mkdocs build --strict               # site de documentação, se mexeu em docs/*.md ou no mkdocs.yml
```

- No Node 22, `node --test firmware/web/test/` não funciona (o argumento virou um padrão de arquivo). Rode `npm test` de dentro de `firmware/web`: ele passa os padrões `test/*.test.js` e `test/e2e/*.test.mjs`. Sem eles, o Node 22 recente também roda os `.ts` do Playwright e falha.
- `firmware/tools/descritores.snapshot.txt` só muda de propósito: `conferir_descritores.py --atualizar`, e explique no PR.
- Fuzz: `CXX=clang++ firmware/tools/fuzz.sh -t 60` (precisa de clang com libFuzzer; o CI roda toda semana).
- Se mexeu no case, rode `cd case && ../.venv-cad/bin/python gerar_case.py` e confira que as verificações passam. O CI também gera as variantes quando `case/**` muda.

O CI roda tudo isso, mais o zizmor nos workflows, a compilação do sketch com o `arduino-cli` (core esp32 4.0.0) e o ERC/DRC da PCB.

- A lógica nova vai para `firmware/lib/core/` e ganha teste em `firmware/test/` (`test_core`, `test_v3`, `test_propriedades` ou `test_vetores`).
- Mudou o protocolo das páginas? Atualize os vetores em `firmware/test/vetores/` (`gerar_vetores.py`): o C++ e o JavaScript são testados contra eles.
- O que depende do hardware fica em `firmware/src/`.
- Não edite arquivos gerados: `firmware/src/web_page.h`, os sketches de `firmware/arduino/`, `docs/configurar/protocolo.js`, `docs/gravar/firmware/`, as saídas do case e o `hardware/fab/`.
- Atualize o `CHANGELOG.md` na seção [Não lançado].
- Página nova em `docs/`? Inclua no `nav` do [mkdocs.yml](mkdocs.yml); links para fora de `docs/` (`../case/...`) viram links do GitHub no site.
- Mudou pino? Atualize `docs/pinout.md` e `firmware/include/pins.h` juntos.

## Dependências Python (com hash)

As ferramentas Python do CI e do case são instaladas com versão exata e hash de cada pacote, inclusive as dependências indiretas. Cada lista tem dois arquivos:

| Arquivo editado à mão (`.in`) | Arquivo travado (`.txt`, gerado) | Para quê |
|---|---|---|
| `firmware/requirements-ci.in` | `firmware/requirements-ci.txt` | PlatformIO, gcovr e o que os testes usam |
| `firmware/ferramentas-ci.in` | `firmware/ferramentas-ci.txt` | reuse, zizmor, pytest e outras ferramentas de conferência |
| `case/requirements.in` | `case/requirements.txt` | CadQuery e o gerador do case |

Para mudar uma versão: edite só o `.in` e gere o `.txt` de novo, com o mesmo Python do CI (o `python-version` do `actions/setup-python` nos workflows):

```bash
pip install uv
uv pip compile --generate-hashes --python-version 3.12 \
  --python-platform x86_64-manylinux_2_39 \
  firmware/requirements-ci.in -o firmware/requirements-ci.txt
# o mesmo para firmware/ferramentas-ci.in e case/requirements.in
```

O comando exato fica no cabeçalho de cada `.txt`. O `--python-platform` fixa a plataforma do CI (Linux x86-64), para que o lock não mude conforme a máquina de quem gera.

Para instalar como o CI (num ambiente virtual):

```bash
python3 -m venv .venv-ci && . .venv-ci/bin/activate
pip install --require-hashes -r firmware/requirements-ci.txt
```

- Não edite o `.txt` à mão: um hash que não bate faz o `pip` recusar a instalação inteira, que é o objetivo.
- Gere o `.txt` com a mesma versão do Python e a mesma plataforma do CI; outra combinação pode escolher outros pacotes.
- O Dependabot abre PRs para essas listas; confira no PR que só mudou o que devia.
- O site usa `mkdocs` e `mkdocs-material` com versão exata (ver o cabeçalho do [mkdocs.yml](mkdocs.yml)).

## Relatar um problema ou um teste

Use os formulários de issue do GitHub:
- **Bug:** algo não funciona como descrito.
- **Relato de hardware:** o resultado de um teste numa placa ou num console, seguindo o roteiro de [docs/compatibilidade.md](docs/compatibilidade.md). É o que mais ajuda agora: nada foi testado em hardware.
- **Medição de latência:** siga [docs/latencia.md](docs/latencia.md).
- **Pedido de recurso.**

Dúvidas: comece pelo [manual de uso](docs/uso.md) e pelos [problemas comuns](docs/problemas.md). As Discussions (dúvidas, ideias e a galeria "Mostre seu controle") ainda não estão ligadas no repositório; até lá, uma dúvida que a documentação não responde pode virar issue de bug ou de recurso.

## Licença das contribuições

Ao enviar um pull request, você licencia a contribuição sob a licença do caminho que ela altera: MIT para código, CERN-OHL-P-2.0 para hardware e case, CC BY 4.0 para documentação e imagens (ver a seção *Licença* do [README](README.md#licença)). Arquivo novo precisa estar coberto pelo [REUSE.toml](REUSE.toml): o CI roda `reuse lint`.

## Versões e releases

### Política de versões

O projeto segue o [SemVer](https://semver.org/lang/pt-BR/) (`MAJOR.MINOR.PATCH`), contado do ponto de vista de quem já tem um controle montado:

- **MAJOR** quando a atualização pede ação do jogador ou quebra algo que funcionava: a configuração gravada não é migrada (volta ao padrão), um combo de boot ou atalho muda de significado, um pino muda, um modo USB sai, ou páginas antigas do configurador deixam de funcionar com o firmware novo sem aviso.
- **MINOR** para recurso novo compatível: modo USB novo, campo novo na configuração com migração automática, versão nova do protocolo das páginas (publicada junto com as páginas que a entendem), opção nova no menu.
- **PATCH** para correção que não muda nada disso.
- **Padrão de fábrica e regras de torneio:** mudar o SOCD padrão (Neutro) ou relaxar um aviso de conformidade conta como MAJOR, mesmo sem quebrar nada técnico.
- **Pré-release:** `X.Y.Z-rc.N` (por exemplo `2.2.0-rc.1`). A tag `vX.Y.Z-rc.N` publica uma *pre-release* no GitHub; o gravador web do site continua na última versão estável.
- **Build entre tags:** o firmware mostra o `git describe --tags --dirty` do build (log serial, configurador, página do Wi-Fi e tela Sobre do OLED), por exemplo `v2.1.0-14-gabc1234-dirty`. Num relato de bug, informe esse texto, não só o número da versão.

### Como lançar

O número da versão fica em `firmware/VERSION` e em `firmware/lib/core/src/version.h`. Para lançar:

1. `firmware/tools/subir_versao.sh X.Y.Z [--data AAAA-MM-DD] --com-bin`: atualiza `VERSION` e `version.h`, regera o sketch, transforma [Não lançado] em `## [X.Y.Z] - data` (e abre um [Não lançado] vazio) e regera as partes do gravador web e o `manifest.json` (`firmware/tools/gerar_bin_web.sh`). Recusa versão igual ou menor e [Não lançado] vazio. No fim, roda o `conferir_versao.py`.
2. `python3 firmware/tools/conferir_versao.py`: confere VERSION, `version.h`, o manifest do gravador (e que nenhuma parte cai na NVS) e o CHANGELOG.
3. Rode o workflow *release* pelo botão (*Run workflow*) com `dry_run` ligado (o padrão): ele gera tudo e sobe como artefato, sem publicar.
4. Crie a tag `vX.Y.Z`: ela publica a release, com o corpo tirado da seção do CHANGELOG, as somas SHA-256, a atestação de proveniência, o `THIRD_PARTY_NOTICES.txt` e os textos de `LICENSES/`.
5. Confira a release (ver "Conferir um binário" no [SECURITY.md](SECURITY.md#conferir-um-binário)).

## Submissão ao OpenStickCommunity/Hardware

O [OpenStickCommunity/Hardware](https://github.com/OpenStickCommunity/Hardware) reúne projetos abertos de controles. As regras de lá: quem submete tem de ser o dono do copyright, o projeto tem de trazer uma licença e, se a licença pede atribuição, dizer como atribuir. Cada projeto fica numa pasta com README. Checklist antes de submeter:

- [ ] **Montagem real:** pelo menos uma unidade montada e testada, com fotos (ver [Montagens](docs/montagens.md)). Hoje não há nenhuma.
- [ ] **Quem submete:** o dono do copyright (AlanMartines). Contribuições de terceiros incluídas no que for submetido precisam do consentimento dos autores, ou ficam de fora.
- [ ] **Escopo:** decidir o que vai: o case (STL/3MF/STEP de `case/saida/`), a PCB carrier v2 (`hardware/`, com o pacote de fabricação) ou os dois.
- [ ] **Licença na pasta:** CERN-OHL-P-2.0 para hardware e case (copiar `LICENSES/CERN-OHL-P-2.0.txt` como `LICENSE`), CC BY 4.0 para fotos e textos.
- [ ] **Como atribuir:** "Leverless Arcade Controller — ESP32-S3, por AlanMartines e colaboradores, CERN-OHL-P-2.0, https://github.com/AlanMartines/arcade-controller-leverless-using-esp32".
- [ ] **Vewlix:** se a versão arcade stick for incluída, citar o FightStickLayoutProject (JasensCustoms, CC BY-SA 4.0) e o slagcoin.com como fonte das medidas, como na seção *Licença* do [README](README.md#licença). Nenhum arquivo de lá foi copiado; só as medidas.
- [ ] **README da pasta:** o que é, foto, lista de peças ([docs/bom.md](docs/bom.md)), firmware (link para este repositório e para o gravador web), o que foi e o que não foi testado.
- [ ] **Firmware:** deixar claro que o firmware não é o GP2040-CE (é próprio, para ESP32-S3) e que segue a mesma convenção de botões e modos.
