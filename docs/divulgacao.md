# Plano de divulgação

Onde e quando apresentar o projeto. Cada fase só começa quando a anterior tem algo concreto para mostrar: divulgar um controle que ninguém montou atrai gente que vai se frustrar. As regras de cada comunidade mudam; confira antes de postar.

## Estado hoje (dezembro de 2026)

- Firmware compila, com testes no PC e no CI.
- **Nada testado em hardware.** O case não foi impresso e a placa não foi montada.
- Por isso, só a fase 0 faz sentido agora.

## Fase 0 — diário de projeto (já pode)

**Onde:** um projeto no [Hackaday.io](https://hackaday.io/), com logs de projeto.

**O que postar:**
- o que é o projeto e por que ESP32-S3 (USB nativo, Wi-Fi só para configurar, custo);
- o que já existe só em software (firmware, gerador do case, PCB, páginas no navegador);
- o que **ainda não foi testado**, com a mesma franqueza do README;
- um log por marco: primeira impressão, primeira montagem, primeiro teste em cada modo.

**Material:** `docs/social.png`, capturas do visualizador 3D (`docs/visualizador/capturas/`), link para o site.

## Fase 1 — arquivos para imprimir (depois da primeira impressão)

**Gatilho:** o tampo, a base e a peça de teste impressos pelo menos uma vez, com as medidas conferidas.

**Onde:** [Printables](https://www.printables.com/) e [MakerWorld](https://makerworld.com/).

**Cuidados:**
- A licença do case é a CERN-OHL-P-2.0. Os formulários dessas plataformas oferecem uma lista fechada de licenças, e não foi confirmado se a CERN-OHL-P está entre elas. Se não estiver, publique os STL sob **CC BY 4.0** (compatível com o espírito permissivo) e aponte para o repositório como fonte.
- Fotos da peça impressa, não só renderizações.
- Diga que a montagem completa ainda não foi testada, se for o caso.

## Fase 2 — comunidade de jogos de luta (depois do teste em hardware)

**Gatilho:** pelo menos um controle montado e testado no PC (HID e XInput), com o relato na [matriz de compatibilidade](compatibilidade.md). De preferência, latência medida ([latencia.md](latencia.md)).

**Onde:**
- [r/fightsticks](https://www.reddit.com/r/fightsticks/) (as regras atuais sobre autopromoção não foram conferidas: leia antes);
- Lemmy [!arcadesticks](https://old.lemmy.world/c/arcadesticks);
- [tip line do Hackaday](https://hackaday.com/submit-a-tip/), com o link do diário da fase 0.

**Mensagem:** o que o projeto tem de diferente (validador de torneio, latência medida pelo próprio firmware, case e PCB gerados por código, tudo aberto), o que foi testado e o que não foi. Sem comparar com produtos comerciais de forma depreciativa.

## Kit de divulgação

| Item | Onde está | Situação |
|---|---|---|
| Imagem social 1280×640 | `docs/social.png` | pronto |
| Capturas do modelo 3D | `docs/visualizador/capturas/` | pronto (renderizações) |
| GIF ou vídeo curto | gerado por script (proposta R2-P2.44) | falta |
| Fotos da montagem real | [Montagens](montagens.md) | falta (nada montado) |
| Texto curto em pt, en e es | README.md, README.en.md, README.es.md | pronto (resumos) |

## Cuidados gerais

- Não prometer o que não foi testado: use as mesmas palavras do README ("sem teste em hardware").
- Não escrever "legal em torneio" de forma genérica; aponte para a [tabela por evento](torneio.md).
- Venda de unidades montadas tem exigências próprias (homologação): ver a seção "Regulatório" do README.
- Nomes de marcas (Hit Box, Sanwa, Xbox, Nintendo...) só para descrever compatibilidade, nunca sugerindo afiliação.
