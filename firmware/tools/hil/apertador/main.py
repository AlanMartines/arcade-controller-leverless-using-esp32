# Apertador da bancada HIL (MicroPython no RP2040/Raspberry Pi Pico).
#
# Protocolo pela serial USB (uma linha por comando, resposta "ok ..." ou "erro ..."):
#   M <hex>   máscara de botões apertados (bit n = GPIO n do Pico = bit n de buttons.h)
#   S         solta tudo
#   V         versão do protocolo
# Botão solto = pino como entrada (alta impedância); apertado = saída em 0 V.
# O Pico nunca põe 3,3 V no borne do controle.
import sys

from machine import Pin

VERSAO = "apertador 1"
N_BOTOES = 17
pinos = [Pin(n, Pin.IN) for n in range(N_BOTOES)]


def aplicar(mascara):
    for n, p in enumerate(pinos):
        if mascara >> n & 1:
            p.init(Pin.OUT, value=0)
        else:
            p.init(Pin.IN)


aplicar(0)
while True:
    linha = sys.stdin.readline().strip()
    if not linha:
        continue
    try:
        if linha[0] == "M":
            m = int(linha[1:].strip(), 16)
            aplicar(m)
            print("ok %x" % m)
        elif linha[0] == "S":
            aplicar(0)
            print("ok 0")
        elif linha[0] == "V":
            print("ok " + VERSAO)
        else:
            print("erro comando")
    except ValueError:
        print("erro valor")
