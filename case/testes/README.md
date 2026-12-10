# Testes do gerador do case

Rodam em cima do `.venv-cad` (CadQuery), com os pacotes de [requirements.txt](requirements.txt):

```bash
.venv-cad/bin/pip install -r case/testes/requirements.txt
.venv-cad/bin/python -m pytest case/testes -q                          # rápidos (~1 min)
CASE_TESTES_LENTOS=1 .venv-cad/bin/python -m pytest case/testes -q     # inclui o tampo completo
```

| Arquivo | O que confere |
|---|---|
| [test_cli_e_saida.py](test_cli_e_saida.py) | Sem gerar geometria: linha de comando (flag desconhecida, repetida, fora da faixa), recusas de combinação, tudo o que o `--variantes` gera é aceito e tem nome único, emenda das metades longe da chave, carrier v2 contra o `hardware/leverless_carrier.kicad_pcb` (e que uma cota errada é pega), `case/saida` igual à do gerador atual (`conferir_saida.py`), peças de impressão do padrão, tabelas de `docs/case-variantes.md` e STEP com data fixa |
| [test_hypothesis.py](test_hypothesis.py) | Por propriedade: layout perturbado, tampão, pé, peça de teste de fixação e tampo inteiro saem com malha estanque ou param com mensagem clara |

O teste da saída versionada falha quando alguém muda `gerar_case.py`, `detalhes_web.py`, `glb_web.py`, `origem.py` ou `layouts/` (ou `carrier_v2.py`, nas variantes da carrier) sem gerar de novo. Nesse caso: `cd case && ../.venv-cad/bin/python gerar_case.py && ../.venv-cad/bin/python gerar_case.py --variantes`, depois `python3 case/tabelas_docs.py`.
