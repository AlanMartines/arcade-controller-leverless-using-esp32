# Só para o Dependabot (ecossistema docker) avisar de versão nova da imagem
# do KiCad usada no CI (A-P3.50). Nenhum workflow constrói esta imagem: eles
# usam a mesma referência em "container: image:". Quando o Dependabot subir a
# linha abaixo, troque a referência em .github/workflows/{ci,hardware,release}.yml;
# o firmware/tools/conferir_versoes_fixas.py (job "gerados") falha enquanto
# as referências forem diferentes.
FROM kicad/kicad:9.0.8@sha256:cd1c0b6f3b35a1ad61ccfab1a5243ef0f7db554a7b6908dc942fca779598f865
