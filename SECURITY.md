# Segurança

## Como reportar uma vulnerabilidade

**Não abra uma issue pública.** Use o relato privado do GitHub:

1. Abra a aba **Security** do repositório.
2. Clique em **Report a vulnerability** ([link direto](https://github.com/AlanMartines/arcade-controller-leverless-using-esp32/security/advisories/new)).
3. Descreva o problema, a versão do firmware (ou o commit) e como reproduzir.

É um projeto de hobby, mantido por uma pessoa. A meta é responder em até 14 dias e combinar com você a data de publicação depois da correção. Relatos em português, inglês ou espanhol.

## Versões cobertas

| Versão | Recebe correção de segurança |
|---|---|
| A última release e o `main` | Sim |
| Versões anteriores | Não: atualize pelo [gravador web](https://alanmartines.github.io/arcade-controller-leverless-using-esp32/gravar/) |

## Modelo de ameaças

O controle é um dispositivo USB sem segredos importantes. O que proteger:
- a **integridade do firmware** (ninguém troca o firmware sem o dono saber);
- a **configuração** (ninguém muda SOCD, mapeamento ou modo durante uma partida);
- a **senha do Wi-Fi** do modo configuração;
- o **computador** onde o controle está ligado (o controle não pode virar porta de ataque).

### Pelo cabo USB (WebHID)

- No modo HID, qualquer programa no computador pode ler e escrever os relatórios de configuração (feature reports), sem senha. Isso é igual em todo controle configurável por USB. No navegador, o WebHID só abre o controle depois que você escolhe o dispositivo e permite, site por site.
- **Ações destrutivas pedem confirmação física.** "Entrar no gravador" (para regravar o firmware) e "padrão de fábrica" só acontecem se o jogador segurar Start por 2 s no controle, em até 10 s. Um programa sozinho não consegue regravar o controle. Enquanto o controle espera, nada vai para o jogo. O padrão de fábrica confirmado assim funciona também no modo seguro: é a saída de um laço de travamentos causado pela configuração gravada.
- **Com a trava (modo torneio) ligada**, o controle recusa desligar a trava, reiniciar, trocar o modo USB, entrar no gravador e voltar ao padrão de fábrica. A trava só desliga no próprio controle (`S1` + `S2` + `A1` por 2 s). Os outros ajustes continuam aceitos. Com a chave de trava física opcional (ver [docs/pinout.md](docs/pinout.md)) em LOCK, nem esse atalho destrava.
- Os comandos levam um número mágico (`'L','V'`) e a versão do protocolo; pedidos de outra versão são recusados.
- No Linux, a regra udev sugerida dá acesso a todo dispositivo com o VID da Espressif (303A) para quem está logado na máquina. Quando o projeto tiver um PID próprio ([pedido-pid.md](docs/pedido-pid.md)), a regra vai ficar restrita ao controle.
- Os modos XInput, Switch e teclado não têm canal de configuração.

### Pelo Wi-Fi (modo configuração)

O Wi-Fi só existe quando o jogador segura `S2` ao conectar o cabo. Jogando, o rádio fica desligado. Com a opção *Wi-Fi desativado* da configuração, o modo nem sobe (o OLED mostra `SEM RADIO`), e o configurador pelo cabo continua funcionando. O modo desliga sozinho depois de 10 minutos sem pedido aceito da página. Se o servidor da página não subir, o rádio é desligado.

Proteções:
- WPA2/WPA3 (`WIFI_AUTH_WPA2_WPA3_PSK`) e **um aparelho por vez**.
- **Senha padrão:** sem display, a senha é `leverless`, que está publicada. Enquanto ela não for trocada, a API só aceita ler o estado e trocar a senha. Com display, o controle cria uma senha aleatória de 10 caracteres na primeira vez e mostra na tela.
- **Origem conferida:** todo pedido precisa de um `Host` igual a `192.168.4.1` (com ou sem `:80`), contra DNS rebinding; um GET com outro `Host` é redirecionado para a página. Os pedidos que mudam algo precisam também do cabeçalho `X-Leverless` e, se o navegador mandar `Origin`, que seja o da própria página. Um `Host` ou `Origin` longo demais para o buffer conta como presente e inválido (403 ou redirecionamento), nunca como ausente.
- **Com a trava ligada**, a página não consegue trocar o modo USB, desligar a trava nem voltar ao padrão de fábrica. *Sair* continua valendo (só sai do modo Wi-Fi). O padrão de fábrica pedido pela página também exige segurar Start 2 s no controle.
- Política de segurança de conteúdo (CSP) restrita, sem scripts de fora.
- Tempo limite de 3 s, com no máximo 3 tentativas, para receber e enviar dados, para que um cliente lento não trave o servidor.
- **A página não atualiza o firmware, de propósito.** Não há OTA (ver a decisão abaixo).

Riscos que continuam:
- Se o modo Wi-Fi estiver ligado com a senha padrão, alguém por perto pode entrar antes do dono e trocar a senha. O dono recupera com o padrão de fábrica (`S1` + `S2` + `A1` ao conectar, com a trava desligada). Por isso: troque a senha padrão, ou use o display.
- **Troca de senha:** depois de gravar a senha nova, o controle reconfigura a rede (cerca de 0,5 s depois) e derruba o aparelho conectado; a senha antiga, inclusive a padrão, deixa de valer na hora. Se a reconfiguração falhar, o log avisa e a senha nova só vale no próximo boot: nesse caso, use *Sair*. Não testado numa placa.
- O prazo de inatividade (10 min) só é renovado por pedidos aceitos da página. Os testes automáticos de portal cativo dos celulares e os pedidos recusados (outro `Host` ou `Origin`) não contam. Mesmo assim, saia com *Sair* em vez de esperar o prazo.
- A senha do Wi-Fi fica na flash sem criptografia (ver abaixo).

### Firmware publicado

- O binário das releases é compilado no GitHub Actions, com as actions fixadas por SHA, as ferramentas com versão exata e as dependências Python instaladas com hash (`pip install --require-hashes`).
- **O binário do gravador web depende de como o Pages é publicado.** Com o Pages pelo Actions (variável `PAGES_POR_ACTIONS` ligada), o [`pages.yml`](.github/workflows/pages.yml) baixa as partes da última release estável, confere a soma e a atestação de cada uma e só então monta o gravador. **Hoje (dezembro de 2026) essa variável ainda não está ligada**: o Pages serve a pasta `docs/` do branch, e os `.bin` de [`docs/gravar/firmware/`](docs/gravar/firmware/) são um build local versionado no git, **sem atestação**. Nesse caso, `gh attestation verify` falha para eles, e isso não indica adulteração, só a falta da atestação. Quem precisa de um binário conferido grava as partes da release pelo `esptool` (ver abaixo e o [manual](docs/uso.md#pela-porta-uart-sempre-funciona)), ou compara o build id e o `elf_sha256` que o configurador mostra com os da release.
- As releases têm atestação de proveniência (Sigstore) e somas SHA-256. A release é criada como rascunho, conferida e só então publicada.
- O firmware informa o build exato (`git describe`, no log serial, no configurador e na página do Wi-Fi) e o `elf_sha256` da imagem, para comparar com a release.
- O gravador web e o configurador são servidos do próprio GitHub Pages, sem CDN. As bibliotecas copiadas (ESP Web Tools, three.js) têm versão e hash registrados em `docs/vendor.json`, conferidos no CI.
- O repositório é avaliado pelo [OpenSSF Scorecard](https://scorecard.dev/viewer/?uri=github.com/AlanMartines/arcade-controller-leverless-using-esp32) e pelo CodeQL.

### Conferir um binário

Com o [GitHub CLI](https://cli.github.com/) (2.81 ou mais novo para os comandos `gh release verify*`):

```bash
REPO=AlanMartines/arcade-controller-leverless-using-esp32
TAG=vX.Y.Z                                   # a versão que você baixou
BIN=leverless-esp32s3-$TAG-merged.bin        # ou qualquer outro arquivo da release

# A release existe, é imutável e tem a atestação do GitHub
gh release verify $TAG --repo $REPO

# O arquivo baixado é o mesmo que foi publicado na release
gh release verify-asset $TAG $BIN --repo $REPO

# O arquivo foi compilado pelo workflow deste repositório (proveniência)
gh attestation verify $BIN --repo $REPO

# Sem consultar a API: com o bundle .sigstore.json anexado à release
gh attestation verify $BIN --repo $REPO --bundle <bundle>.sigstore.json

# Só as somas
sha256sum -c --ignore-missing SHA256SUMS-firmware.txt
```

Os nomes exatos dos arquivos (inclusive o do bundle) estão na página de cada release. As releases até a 2.1.0 não são imutáveis nem têm o bundle anexado: para elas, só `gh attestation verify` (com a API) e as somas funcionam.

### Acesso físico

Quem tem o controle na mão consegue regravar o firmware pela porta `UART` (botões BOOT e RST da DevKit) e ler a flash. Isso é esperado num projeto aberto.

## Decisão: secure boot e flash encryption desligados

O ESP32-S3 tem secure boot e criptografia da flash. **Por enquanto, o projeto não liga nenhum dos dois.** Motivos:

- **São irreversíveis.** Os dois gravam eFuses. Um erro de chave ou de configuração pode deixar a placa sem conserto.
- **Impedem o uso aberto.** Com secure boot, só firmware assinado com a chave do dono roda. Quem compila a própria versão, ou grava pelo gravador web, teria que lidar com chaves por placa.
- **O controle não guarda segredo que justifique.** O único segredo é a senha do Wi-Fi do modo configuração, que não dá acesso a mais nada.
- **A ameaça real é outra.** Num torneio, a preocupação é um controle com turbo ou macro. Isso se resolve com as regras do evento e com a inspeção do controle, não com criptografia.

A decisão pode mudar se o projeto virar produto, ou se surgir um segredo que precise de proteção. Fica registrada aqui para não ser revista sem motivo.

## Decisão: sem atualização pelo Wi-Fi (OTA)

O firmware só é atualizado pelo cabo: pela porta `UART` (gravador web ou esptool) ou pela porta `USB` com confirmação física no controle. **Não há OTA pelo Wi-Fi, e isso é de propósito.** Motivos:

- **Sem volta automática.** O núcleo Arduino-ESP32 chama `esp_ota_mark_app_valid_cancel_rollback()` antes do `setup()`. Uma imagem nova que trave depois disso nunca volta sozinha à anterior; o jogador teria de abrir o case e regravar pela `UART`.
- **Superfície de ataque.** O modo Wi-Fi tem uma senha padrão publicada (sem display). Uma rota que grava firmware transformaria um descuido com a senha em troca de firmware.
- **Pouco ganho.** Quem joga já tem o cabo na mão, e a atualização pela porta `USB` não exige abrir o case.

Requisitos para reabrir a decisão (todos juntos):

1. **Validação tardia:** compilar com `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE` e `verifyRollbackLater()` retornando verdadeiro, e só marcar a imagem como válida depois de a USB montar (`usbMounted`) e de 30 s estáveis sem reinício; sem isso, o bootloader volta à imagem anterior.
2. **Confirmação física:** segurar Start por 2 s no controle, como na atualização pela USB.
3. **Recusada com a trava** (modo torneio) ligada, por chave ou por software.
4. **Lista de imagens aceitas:** o `elf_sha256` da imagem enviada tem de estar numa lista publicada com a release (assinada pela atestação), não basta um arquivo qualquer.
5. **Sem anti-rollback por eFuse:** queimar eFuses de versão é irreversível e impediria voltar a uma versão anterior por escolha do dono.
6. Senha do Wi-Fi já trocada (nunca com a senha padrão).

