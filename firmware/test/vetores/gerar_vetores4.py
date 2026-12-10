# Gera firmware/test/vetores/protocolo4.json a partir da especificação
# (implementação independente em Python, para conferir o C++ e o JS).
# Uso: python3 firmware/test/vetores/gerar_vetores4.py firmware/test/vetores/protocolo4.json
#
# Especificação: lib/core/src/feature.h (protocolo WebHID 4), config.h
# (formato v4), conformity.h, ruleset.h e consoles.h (minis retrô, bytes do
# GP2040-CE no commit 8d1d58a56f28c4009c78b92fa98048a19efd8521).
# As regras por jogo vêm de docs/regras.json (A-P3.37).
# Os bytes 1..3 da info são a versão do firmware (2.1.0 aqui): quem compara
# ignora esses bytes ("ignorar_bytes"). O protocolo3.json (protocolo 3,
# formato v3) fica só como histórico.
import copy
import json
import struct
import sys
from pathlib import Path

NOMES_BOTOES = "UP DOWN LEFT RIGHT B1 B2 B3 B4 L1 R1 L2 R2 S1 S2 L3 R3 A1".split()
B = {n: 1 << i for i, n in enumerate(NOMES_BOTOES)}
CAPTURE = 1 << 17
ALL = (1 << 17) - 1


def m(*ns):
    return sum(B[n] for n in ns)


# ------------------------------------------------------------ regras ----
# Lidas de docs/regras.json (fonte única, A-P3.37); test_r2 confere o
# ruleset.h contra o mesmo arquivo. SOCD: 0 Cima prioritário, 1 Neutro,
# 2 Última vence, 3 Primeira vence, 4 Bypass.
def ler_regras():
    raiz = Path(__file__).resolve().parents[3]
    jogos = json.loads((raiz / "docs" / "regras.json").read_text(encoding="utf-8"))["jogos"]
    return [dict(id=j["id"], nome=j["nome"], socd_permitidos=j["socd_permitidos"],
                 quatro_direcoes=j["quatro_direcoes"]) for j in sorted(jogos, key=lambda j: j["id"])]


REGRAS = ler_regras()


# ------------------------------------------------------------ config ----
def nome_bytes(texto, tam):
    b = texto.encode("ascii")
    assert len(b) < tam
    return b + bytes(tam - len(b))


def perfil(i=0, **kw):
    p = dict(socd=1, dpad=0, quatro_direcoes=False, remap=list(range(17)), ativado=True,
             jogo_alvo=0, alternar=0, nome=f"Perfil {i + 1}")
    p.update(kw)
    return p


def cfg(**kw):
    c = dict(modo=0, trava=False, ativo=0, orientacao=0, debounce_us=3000, debounce_confirma=False,
             layout_hid=0, oled_contraste=0x8F, oled_apagar_min=10, oled_layout=0, xinput_subtipo=0,
             nome_usb="", sem_radio=False, xinput_completo=False,
             perfis=[perfil(i) for i in range(4)])
    c.update(kw)
    return c


def enc_perfil(p):
    b = bytes([p['socd'], p['dpad']] + p['remap'] + [int(p['quatro_direcoes']), int(p['ativado']),
                                                   p['jogo_alvo']])
    b += struct.pack('<I', p['alternar']) + nome_bytes(p['nome'], 12)
    assert len(b) == 38, len(b)
    return b


def opcoes(c):
    return (1 if c['sem_radio'] else 0) | (2 if c['xinput_completo'] else 0)


def enc_global_v3(c, versao):
    return bytes([versao, c['modo'], int(c['trava']), c['ativo'], c['orientacao']]) + \
        struct.pack('<H', c['debounce_us']) + \
        bytes([int(c['debounce_confirma']), c['layout_hid'], c['oled_contraste'], c['oled_apagar_min'],
               c['oled_layout'], c['xinput_subtipo']])


def enc_config(c):
    g = enc_global_v3(c, 4) + bytes([opcoes(c)]) + nome_bytes(c['nome_usb'], 20)
    assert len(g) == 34
    return g + b''.join(enc_perfil(p) for p in c['perfis'])


def enc_config_v3(c):
    return enc_global_v3(c, 3) + b''.join(
        bytes([p['socd'], p['dpad']] + p['remap'] + [int(p['quatro_direcoes'])]) for p in c['perfis'])


def v2perfis(ps):
    return b''.join(bytes([p['socd'], p['dpad']] + p['remap']) for p in ps)


# ------------------------------------------------------ conformidade ----
def conformidade(p):
    seen = 0
    twice = 0
    for t in p['remap']:
        if t >= 17:
            continue
        if seen & (1 << t):
            twice |= 1 << t
        seen |= 1 << t
    f = 0
    if twice & m('UP', 'DOWN', 'LEFT', 'RIGHT'):
        f |= 1
    if twice & m('B1', 'B2', 'B3', 'B4', 'L1', 'R1', 'L2', 'R2', 'L3', 'R3'):
        f |= 2
    if p['quatro_direcoes'] and not REGRAS[p['jogo_alvo']]['quatro_direcoes']:
        f |= 8  # só quando o jogo-alvo proíbe (A-P3.37)
    if p['socd'] not in REGRAS[p['jogo_alvo']]['socd_permitidos']:
        f |= 16
    if p['alternar']:
        f |= 32
    return f


# ------------------------------------------------------ relatórios ----
def enc_info(c, flags, situacao):
    b = bytes([4, 2, 1, 0, c['modo'], int(c['trava']), c['ativo'], 4, c['orientacao']]) + \
        struct.pack('<H', c['debounce_us']) + \
        bytes([int(c['debounce_confirma']), c['layout_hid'], c['oled_contraste'], c['oled_apagar_min'],
               c['oled_layout'], c['xinput_subtipo'], flags, situacao, opcoes(c)]) + \
        bytes(conformidade(p) for p in c['perfis']) + nome_bytes(c['nome_usb'], 20)
    assert len(b) == 44, len(b)
    return b


def sat16(v):
    return min(v, 0xFFFF)


def sat24(v):
    return min(v, 0xFFFFFF)


def enc_stats(s):
    b = bytes([4, s['estado']]) + struct.pack('<I', s['voltas_s'])
    for k in ('laco', 'aperto', 'soltura'):
        h = s[k]
        b += struct.pack('<HHHI', sat16(h['p50']), sat16(h['p99']), sat16(h['max']), h['n'])
    b += struct.pack('<I', s['heap_min'])
    b += b''.join(struct.pack('<H', sat16(x)) for x in s['pilha_min'])
    b += struct.pack('<I', s['ligado_s']) + struct.pack('<H', sat16(s['rejeitados']))
    b += struct.pack('<HHHH', sat16(s['pollings_s']), sat16(s['polling_p99_us']),
                     sat16(s['isr_usbd_p50_us']), sat16(s['isr_usbd_p99_us'])) + b'\0'
    assert len(b) == 63, len(b)
    return b


def enc_historico(h):
    n = min(len(h['entradas']), 10)
    b = struct.pack('<H', h['revisao']) + bytes([n])
    for e in h['entradas'][:n]:
        b += sat24(e['mascara']).to_bytes(3, 'little') + sat24(e['dt_us']).to_bytes(3, 'little')
    b += bytes(63 - len(b))
    assert len(b) == 63
    return b


def enc_diag(d):
    t = d['autoteste']
    b = bytes([4, d['estado']]) + struct.pack('<I', d['presa_mascara']) + \
        bytes([d['presa_motivo'], t['estado']]) + struct.pack('<II', t['curtos'], t['nao_testados']) + \
        bytes([t['pares'], t['par_a'], t['par_b'], d['gravacao']]) + \
        struct.pack('<II', d['gravacao_max_us'], d['gpio_divergencias']) + \
        bytes.fromhex(d['elf_sha256']) + nome_bytes(d['build'], 25)[:24] + \
        bytes([min(d['gravacoes'], 255), d['carga']['estado'],
               (d['carga']['perfis_refeitos'] & 0x0F) | (0x10 if d['carga']['global_refeito'] else 0)])
    assert len(b) == 63, len(b)
    return b


def enc_travamento(t):
    if not t['presente']:
        return bytes(58)
    n = min(len(t['enderecos']), 8)
    b = bytes([1, n]) + nome_bytes(t['tarefa'], 17)[:16] + struct.pack('<I', t['pc'])
    b += b''.join(struct.pack('<I', a) for a in t['enderecos'][:n]) + bytes(4 * (8 - n))
    b += bytes.fromhex(t['elf'])  # A-P3.15: 4 bytes do elf_sha256 de quem travou
    assert len(b) == 58, len(b)
    return b


KEYS = [0x52, 0x51, 0x50, 0x4F, 0xE1, 0x1D, 0xE0, 0xE2, 0x06, 0x2C, 0x19, 0x1B, 0x22, 0x1E, 0x2E, 0x2D, 0x26]


def enc_teclado(mask):
    mod = 0
    keys = []
    over = False
    for i in range(17):
        if not mask & (1 << i):
            continue
        k = KEYS[i]
        if 0xE0 <= k <= 0xE7:
            mod |= 1 << (k - 0xE0)
        elif len(keys) < 6:
            keys.append(k)
        else:
            over = True
    if over:
        keys = [1] * 6
    return bytes([mod, 0] + keys + [0] * (6 - len(keys)))


# --------------------------------------------------- minis retrô ----
# Transcrição dos drivers do GP2040-CE (src/drivers/*/…Driver.cpp, process()).
def dir8(mask):
    d = mask & m('UP', 'DOWN', 'LEFT', 'RIGHT')
    tab = {B['UP']: 0, m('UP', 'RIGHT'): 1, B['RIGHT']: 2, m('DOWN', 'RIGHT'): 3, B['DOWN']: 4,
           m('DOWN', 'LEFT'): 5, B['LEFT']: 6, m('UP', 'LEFT'): 7}
    return tab.get(d, 8)


def eixos_astro(d):
    MIN, MID, MAX = 0x00, 0x7F, 0xFF
    return [(MID, MIN), (MAX, MIN), (MAX, MID), (MAX, MAX), (MID, MAX), (MIN, MAX), (MIN, MID),
            (MIN, MIN), (MID, MID)][d]


def botoes(mask, mapa):
    v = 0
    for nome, bit in mapa:
        if mask & B[nome]:
            v |= bit
    return v


ASTRO = [('B1', 0x40), ('B2', 0x20), ('B3', 0x80), ('B4', 0x10), ('R1', 0x100), ('R2', 0x200),
         ('S1', 0x1000), ('S2', 0x2000)]
EGRET = [('B1', 1 << 4), ('B2', 1 << 2), ('B3', 1 << 8), ('B4', 1 << 3), ('R1', 1 << 0), ('R2', 1 << 1),
         ('S1', 1 << 7), ('S2', 1 << 6), ('A1', 1 << 9)]
NEOGEO = [('B3', 1 << 0), ('B1', 1 << 1), ('B4', 1 << 3), ('B2', 1 << 4), ('S1', 1 << 10), ('S2', 1 << 11),
          ('A1', 1 << 9), ('L1', 1 << 6), ('L2', 1 << 7), ('R1', 1 << 2), ('R2', 1 << 5)]
MDMINI = [('B1', 0x40), ('B2', 0x20), ('B3', 0x80), ('B4', 0x10), ('R1', 0x100), ('R2', 0x200),
          ('S2', 0x2000), ('S1', 0x1000)]
PCE = [('B1', 1 << 1), ('B2', 1 << 2), ('S1', 1 << 8), ('S2', 1 << 9)]
PSC = [('S2', 1 << 8), ('S1', 1 << 9), ('B1', 1 << 2), ('B2', 1 << 1), ('B3', 1 << 3), ('B4', 1 << 0),
       ('L1', 1 << 6), ('R1', 1 << 7), ('L2', 1 << 4), ('R2', 1 << 5)]
PSC_DPAD = [0x0400, 0x0800, 0x1800, 0x2800, 0x2400, 0x2000, 0x1000, 0x0000, 0x1400]


def retro(modo, mask):
    d = dir8(mask)
    if modo == 4:  # Astro City mini
        x, y = eixos_astro(d)
        return bytes([1, 0x7F, 0x7F, x, y]) + struct.pack('<H', 0x0F | botoes(mask, ASTRO)) + b'\0'
    if modo == 5:  # Egret II mini
        x, y = eixos_astro(d)
        return struct.pack('<H', botoes(mask, EGRET)) + bytes([x, y])
    if modo == 6:  # NEOGEO mini
        return struct.pack('<H', botoes(mask, NEOGEO)) + bytes([0x0F if d == 8 else d]) + bytes([0x80] * 4) + \
            bytes(14)
    if modo == 7:  # Mega Drive mini
        x = y = 0x7F
        if mask & B['LEFT']:
            x = 0x00
        if mask & B['RIGHT']:
            x = 0xFF
        if mask & B['UP']:
            y = 0x00
        if mask & B['DOWN']:
            y = 0xFF
        return bytes([1, 0x7F, 0x7F, x, y]) + struct.pack('<H', 0x0F | botoes(mask, MDMINI)) + b'\0'
    if modo == 8:  # PC Engine mini
        return struct.pack('<H', botoes(mask, PCE)) + bytes([0x0F if d == 8 else d]) + bytes([0x80] * 4) + b'\0'
    if modo == 9:  # PlayStation Classic
        return struct.pack('<H', PSC_DPAD[d] | botoes(mask, PSC))
    raise ValueError(modo)


hx = lambda b: b.hex()  # noqa: E731


def mut(b, i, v):
    b = bytearray(b)
    b[i] = v
    return bytes(b)


# --------------------------------------------------------- vetores ----
perfis_golden = [
    perfil(0, socd=1, dpad=0),
    perfil(1, socd=0, dpad=1, remap=[0, 1, 2, 3, 5, 4] + list(range(6, 17))),
    perfil(2, socd=3, dpad=2, remap=list(range(16)) + [255]),
    perfil(3, socd=4, dpad=0),
]
g1 = cfg(modo=1, trava=True, ativo=2, perfis=copy.deepcopy(perfis_golden))
g2 = cfg(modo=1, trava=True, ativo=2, orientacao=3, perfis=copy.deepcopy(perfis_golden))
p3 = copy.deepcopy(perfis_golden)
p3[0]['quatro_direcoes'] = True
g3 = cfg(modo=2, trava=False, ativo=1, orientacao=6, debounce_us=1000, debounce_confirma=True, layout_hid=1,
         oled_contraste=0x40, oled_apagar_min=5, oled_layout=1, xinput_subtipo=1, perfis=p3)
v1 = bytes([1, 1, 1, 2]) + v2perfis(perfis_golden)
v2 = bytes([2, 1, 1, 2, 3]) + v2perfis(perfis_golden)
v3 = enc_config_v3(g3)

p4 = copy.deepcopy(p3)
p4[0].update(nome="SF6 torneio", jogo_alvo=1, socd=1)
p4[1].update(nome="Tekken", jogo_alvo=2, socd=0, alternar=B['B1'] | B['L3'])
p4[2].update(nome="Treino ~#\"\\", jogo_alvo=0, ativado=False)
p4[3].update(nome="Z", jogo_alvo=6, socd=4)
g4 = cfg(modo=9, trava=False, ativo=1, orientacao=2, debounce_us=500, layout_hid=0, oled_layout=2,
         nome_usb="Meu Leverless 01", sem_radio=True, xinput_completo=True, perfis=p4)
v4 = enc_config(g4)

GP = 34  # tamanho do global v4
PP = 38  # tamanho do perfil v4

configs = [
    dict(nome="golden_v1 (firmware 2.0)", hex=hx(v1), valido=True, espera=g1, reencode_hex=hx(enc_config(g1))),
    dict(nome="golden_v2 (firmware 2.1): giro vira orientacao", hex=hx(v2), valido=True, espera=g2,
         reencode_hex=hx(enc_config(g2))),
    dict(nome="golden_v3 (firmware 2.1.x): campos novos no padrao", hex=hx(v3), valido=True, espera=g3,
         reencode_hex=hx(enc_config(g3))),
    dict(nome="golden_v4", hex=hx(v4), valido=True, espera=g4, reencode_hex=hx(v4)),
    dict(nome="padrao de fabrica", hex=hx(enc_config(cfg())), valido=True, espera=cfg(),
         reencode_hex=hx(enc_config(cfg()))),
    dict(nome="v4 curto", hex=hx(v4[:-1]), valido=False),
    dict(nome="v3 curto", hex=hx(v3[:-1]), valido=False),
    dict(nome="v1 com 1 byte a mais (tamanho exato, A-P3.9)", hex=hx(v1 + b'\0'), valido=False),
    dict(nome="v3 com 1 byte a mais", hex=hx(v3 + b'\0'), valido=False),
    dict(nome="v4 com 1 byte a mais", hex=hx(v4 + b'\0'), valido=False),
    dict(nome="versao 5 (mais nova: somente leitura)", hex=hx(mut(v4, 0, 5)), valido=False, somente_leitura=True),
    dict(nome="modo 10 (XInput composto reservado) invalido", hex=hx(mut(v4, 1, 10)), valido=False),
    dict(nome="modo 11 invalido", hex=hx(mut(v4, 1, 11)), valido=False),
    dict(nome="orientacao 8 invalida", hex=hx(mut(v4, 4, 8)), valido=False),
    dict(nome="debounce 10240 us invalido", hex=hx(mut(v4, 6, 0x28)), valido=False),
    dict(nome="opcoes com bit 2 invalido", hex=hx(mut(v4, 13, 4)), valido=False),
    dict(nome="nome USB com 0x7F invalido", hex=hx(mut(v4, 14, 0x7F)), valido=False),
    dict(nome="nome USB sem zero no fim invalido", hex=hx(v4[:14] + b'A' * 20 + v4[34:]), valido=False),
    dict(nome="v2 com giro 4 invalido", hex=hx(mut(v2, 4, 4)), valido=False),
    dict(nome="remap 17 invalido", hex=hx(mut(v4, GP + 2, 17)), valido=False),
    dict(nome="4 direcoes = 2 invalido", hex=hx(mut(v4, GP + 19, 2)), valido=False),
    dict(nome="ativado = 2 invalido", hex=hx(mut(v4, GP + 20, 2)), valido=False),
    dict(nome="perfil ativo (2) desativado invalido", hex=hx(mut(v4, GP + PP + 20, 0)), valido=False),
    dict(nome="jogo-alvo 7 invalido", hex=hx(mut(v4, GP + 21, 7)), valido=False),
    dict(nome="alternar com bit 17 invalido", hex=hx(mut(v4, GP + 24, 2)), valido=False),
    dict(nome="nome de perfil vazio invalido", hex=hx(v4[:GP + 26] + bytes(12) + v4[GP + 38:]), valido=False),
    dict(nome="nome de perfil com 0x1F invalido", hex=hx(mut(v4, GP + 27, 0x1F)), valido=False),
    dict(nome="nome de perfil com lixo depois do zero invalido", hex=hx(mut(v4, GP + 3 * PP + 26 + 5, 0x41)),
         valido=False),
    dict(nome="nome de perfil sem zero no fim invalido", hex=hx(mut(v4, GP + 26 + 11, 0x41)), valido=False),
]

# Carga tolerante (loadConfig, A-P2.7): campo do global inválido volta ao
# padrão daquele campo e o resto fica; perfil inválido volta ao padrão dele.
# estado: 0 ok, 1 recuperada, 2 vazia, 3 invalida (fábrica), 4 mais nova.
def g4_com(**kw):
    c = copy.deepcopy(g4)
    c.update(kw)
    return c


def g4_perfil_padrao(i):
    c = copy.deepcopy(g4)
    c['perfis'][i] = perfil(i)
    return c


carga = [
    dict(nome="v4 inteira", hex=hx(v4), estado=0, perfis_refeitos=0, global_refeito=False, espera=g4),
    dict(nome="modo 11: so o modo volta ao padrao, perfis ficam", hex=hx(mut(v4, 1, 11)), estado=1,
         perfis_refeitos=0, global_refeito=True, espera=g4_com(modo=0)),
    dict(nome="orientacao 8: so a orientacao volta", hex=hx(mut(v4, 4, 8)), estado=1, perfis_refeitos=0,
         global_refeito=True, espera=g4_com(orientacao=0)),
    dict(nome="debounce 10240: so o debounce volta", hex=hx(mut(v4, 6, 0x28)), estado=1, perfis_refeitos=0,
         global_refeito=True, espera=g4_com(debounce_us=3000)),
    dict(nome="nome USB com 0x7F: so o nome volta", hex=hx(mut(v4, 14, 0x7F)), estado=1, perfis_refeitos=0,
         global_refeito=True, espera=g4_com(nome_usb="")),
    dict(nome="trava 2: falha fechada (trava ligada)", hex=hx(mut(v4, 2, 2)), estado=1, perfis_refeitos=0,
         global_refeito=True, espera=g4_com(trava=True)),
    dict(nome="opcao nova 0x80: os bits conhecidos ficam", hex=hx(mut(v4, 13, v4[13] | 0x80)), estado=1,
         perfis_refeitos=0, global_refeito=True, espera=g4),
    dict(nome="remap 17 no perfil 1: so ele volta", hex=hx(mut(v4, GP + 2, 17)), estado=1, perfis_refeitos=1,
         global_refeito=False, espera=g4_perfil_padrao(0)),
    dict(nome="v4 com 1 byte a mais: le e marca recuperada", hex=hx(v4 + b'\0'), estado=1, perfis_refeitos=0,
         global_refeito=False, espera=g4),
    dict(nome="vazia", hex="", estado=2, perfis_refeitos=0, global_refeito=False, espera=cfg()),
    dict(nome="v4 curto: fabrica", hex=hx(v4[:-1]), estado=3, perfis_refeitos=0, global_refeito=False,
         espera=cfg()),
    dict(nome="versao 5: fabrica, sem gravar", hex=hx(mut(v4, 0, 5)), estado=4, perfis_refeitos=0,
         global_refeito=False, espera=cfg()),
]

i1 = cfg(modo=3, ativo=2, orientacao=5, debounce_us=2500, nome_usb="Arcade", sem_radio=True)
i1['perfis'][1]['remap'][4] = 0
i1['perfis'][0].update(quatro_direcoes=True, jogo_alvo=1, socd=2)
i1['perfis'][3].update(alternar=B['B2'], remap=[0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 14, 16])
infos = [
    dict(nome="teclado, perfil 3, avisos variados, sem radio, nome USB", config=i1, estado=0xA4, situacao=8,
         hex=hx(enc_info(i1, 0xA4, 8)), ignorar_bytes=[1, 2, 3]),
    dict(nome="padrao, modo seguro + somente leitura", config=cfg(), estado=3, situacao=0,
         hex=hx(enc_info(cfg(), 3, 0)), ignorar_bytes=[1, 2, 3]),
]

pp = perfil(1, socd=2, dpad=1, quatro_direcoes=True, remap=[0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 255, 4],
            jogo_alvo=3, alternar=0x00010010, nome="2XKO ranked")
perfis = [dict(nome="ultima vence, analogico esq., 4 direcoes, R3 desligado, A1->B1, 2XKO, alternar",
               perfil=pp, hex=hx(enc_perfil(pp)), avisos=conformidade(pp))]

conform = []
for nome, p in [
    ("padrao", perfil(0)),
    ("direcao duplicada", perfil(0, remap=[0, 0] + list(range(2, 17)))),
    ("L3 duplicado (ataque)", perfil(0, remap=list(range(15)) + [14, 16])),
    ("R3 duplicado (ataque)", perfil(0, remap=list(range(14)) + [15, 15, 16])),
    ("4 direcoes no Livre (aceito)", perfil(0, quatro_direcoes=True)),
    ("4 direcoes no SF6 (proibido)", perfil(0, quatro_direcoes=True, jogo_alvo=1, socd=1)),
    ("4 direcoes no Tekken 8 (aceito)", perfil(0, quatro_direcoes=True, jogo_alvo=2, socd=0)),
    ("4 direcoes nos outros SNK (proibido)", perfil(0, quatro_direcoes=True, jogo_alvo=6, socd=1)),
    ("SF6 com Bypass", perfil(0, jogo_alvo=1, socd=4)),
    ("SF6 com Neutro", perfil(0, jogo_alvo=1, socd=1)),
    ("Tekken com Neutro", perfil(0, jogo_alvo=2, socd=1)),
    ("Fatal Fury com Cima prioritario", perfil(0, jogo_alvo=4, socd=0)),
    ("EVO com Bypass", perfil(0, jogo_alvo=5, socd=4)),
    ("alternar", perfil(0, alternar=B['B4'])),
    ("tudo junto", perfil(0, quatro_direcoes=True, jogo_alvo=3, socd=3, alternar=1,
                          remap=[0, 0, 2, 3, 4, 4] + list(range(6, 17)))),
]:
    conform.append(dict(nome=nome, perfil=p, avisos=conformidade(p)))

NOMES_CMD = {1: "aplicar", 2: "salvar_reiniciar", 3: "fabrica", 4: "gravador", 5: "medir_liga",
             6: "medir_desliga", 7: "zerar_telemetria", 8: "teste_polling_liga", 9: "teste_polling_desliga",
             10: "autoteste_curtos", 11: "apagar_travamento"}
BLOQUEADOS = {2, 3, 4, 8, 10, 11}
CONFIRMA = {3, 4}
comandos = [dict(comando=k, nome=v, hex=hx(bytes([0x4C, 0x56, 4, k])), bloqueado_pela_trava=k in BLOQUEADOS,
                 precisa_confirmar=k in CONFIRMA) for k, v in NOMES_CMD.items()]
situacoes = {0: "ocioso", 1: "aceito", 2: "travado", 3: "aguardando_confirmacao", 4: "confirmacao_expirou",
             5: "comando_desconhecido", 6: "magico_ou_protocolo_errado", 7: "invalido", 8: "executado",
             9: "gravacao_falhou", 10: "desatualizado"}
respostas = [dict(situacao=k, nome=v, hex=hx(bytes([0x4C, 0x56, 4, k]))) for k, v in situacoes.items()]

st = dict(estado=0xA5, voltas_s=0x01020304, laco=dict(p50=100, p99=70000, max=0x1234, n=7),
          aperto=dict(p50=900, p99=1023, max=1500, n=1000), soltura=dict(p50=511, p99=1023, max=2047, n=0xAABBCCDD),
          heap_min=123456, pilha_min=[1024, 2048, 0x0800, 0], ligado_s=3600, rejeitados=70000,
          pollings_s=1000, polling_p99_us=1023, isr_usbd_p50_us=31, isr_usbd_p99_us=70000)
estat = [dict(nome="valores mistos (u16 saturam)", campos=st, hex=hx(enc_stats(st)))]

hist_cheio = dict(revisao=0x1234, entradas=[dict(mascara=(m('DOWN', 'RIGHT') if i % 2 else m('B3')) | (CAPTURE if i == 9 else 0),
                                                 dt_us=1000 * i + 7) for i in range(10)])
hist_cheio['entradas'][3]['dt_us'] = 0x2000000  # satura em 0xFFFFFF
historico = [
    dict(nome="vazio", campos=dict(revisao=0, entradas=[]), hex=hx(enc_historico(dict(revisao=0, entradas=[])))),
    dict(nome="3 entradas", campos=dict(revisao=3, entradas=[dict(mascara=0, dt_us=16000),
                                                             dict(mascara=m('DOWN'), dt_us=250),
                                                             dict(mascara=m('DOWN', 'B1'), dt_us=0)]),
         hex=None),
    dict(nome="cheio, Capture e dt saturado", campos=hist_cheio, hex=hx(enc_historico(hist_cheio))),
]
historico[1]['hex'] = hx(enc_historico(historico[1]['campos']))

diag_campos = dict(estado=0x0B, presa_mascara=B['DOWN'] | B['A1'], presa_motivo=2,
                   autoteste=dict(estado=3, curtos=B['B1'] | B['B2'], nao_testados=B['S2'], pares=1,
                                  par_a=4, par_b=5),
                   gravacao_max_us=123456, gpio_divergencias=70000, elf_sha256="0123456789abcdef",
                   build="v2.1.0-12-g1a2b3c4-dirty", gravacao=3, gravacoes=42,
                   carga=dict(estado=1, perfis_refeitos=0b0101, global_refeito=True))
diag_campos['estado'] |= 16  # sem cópia A/B (A-P3.29)
diag_vazio = dict(estado=0, presa_mascara=0, presa_motivo=0,
                  autoteste=dict(estado=0, curtos=0, nao_testados=0, pares=0, par_a=255, par_b=255),
                  gravacao_max_us=0, gpio_divergencias=0, elf_sha256="0000000000000000", build="sem-git",
                  gravacao=0, gravacoes=0, carga=dict(estado=0, perfis_refeitos=0, global_refeito=False))
diagnostico = [dict(nome="tudo preenchido", campos=diag_campos, hex=hx(enc_diag(diag_campos))),
               dict(nome="nada", campos=diag_vazio, hex=hx(enc_diag(diag_vazio)))]

trav = dict(presente=True, tarefa="loopTask", pc=0x42001234,
            enderecos=[0x42001234, 0x42005678, 0x40379abc], elf="9f3a00c7")
travamento = [dict(nome="ausente", campos=dict(presente=False, tarefa="", pc=0, enderecos=[], elf="00000000"),
                   hex=hx(bytes(58))),
              dict(nome="loopTask, 3 enderecos", campos=trav, hex=hx(enc_travamento(trav)))]

retro_masks = [0, m('UP'), m('UP', 'RIGHT'), m('RIGHT'), m('DOWN', 'RIGHT'), m('DOWN'), m('DOWN', 'LEFT'),
               m('LEFT'), m('UP', 'LEFT'), m('LEFT', 'RIGHT'), m('UP', 'DOWN', 'LEFT'),
               m('B1', 'B2', 'B3', 'B4'), m('L1', 'R1', 'L2', 'R2'), m('S1', 'S2', 'A1', 'L3', 'R3'), ALL]
NOMES_RETRO = {4: "astro_city_mini", 5: "egret_ii_mini", 6: "neogeo_mini", 7: "mega_drive_mini",
               8: "pc_engine_mini", 9: "ps_classic"}
retro_vet = [dict(modo=k, nome=v, tamanho=len(retro(k, 0)),
                  relatorios=[dict(botoes=x, hex=hx(retro(k, x))) for x in retro_masks])
             for k, v in NOMES_RETRO.items()]

teclado = [dict(botoes=x, hex=hx(enc_teclado(x))) for x in [
    0, m('UP', 'B1', 'B2', 'B3', 'B4'), m('S2', 'A1', 'LEFT'), m('UP', 'RIGHT', 'L1', 'R1', 'L2', 'R2'),
    m('UP', 'RIGHT', 'L1', 'R1', 'L2', 'R2', 'S1', 'B1')]]

xinput_led = [dict(hex=h, jogador=j) for h, j in [
    ("010302", 1), ("010305", 4), ("010306", 1), ("010309", 4), ("010301", 0), ("01030a", 0),
    ("010300", 0), ("0103", 0), ("000800000000", 0), ("020302", 0)]]

doc = {
    "descricao": "Vetores fixos do protocolo WebHID 4 e do formato de configuracao 4. "
                 "Conferidos pelo C++ (firmware/test/test_vetores) e pelo JS (node --test). "
                 "Gerados por firmware/test/vetores/gerar_vetores4.py a partir da especificacao "
                 "(lib/core/src/feature.h, config.h, conformity.h, ruleset.h e consoles.h); "
                 "se mudar algo aqui, os dois lados precisam mudar junto.",
    "protocolo": 4, "formato_config": 4,
    "ids": {"ps3": 0, "gamepad": 1, "info": 2, "perfil0": 3, "comando": 7, "estatisticas": 8, "historico": 9,
            "diagnostico": 10, "travamento": 11},
    "tamanhos": {"info": 44, "perfil": 38, "perfil_v3": 20, "perfil_v2": 19, "comando": 4, "estatisticas": 63,
                 "historico": 63, "diagnostico": 63, "travamento": 58, "ps3": 8, "max_relatorio": 63,
                 "config": 186, "config_v3": 93, "config_v2": 81, "config_v1": 80,
                 "nome_perfil": 12, "nome_usb": 20, "historico_entradas": 10, "build": 24},
    "ps3_hex": "2126010700000000",
    "botoes": NOMES_BOTOES,
    "modos": {"0": "hid", "1": "xinput", "2": "switch", "3": "teclado", "4": "astro_city_mini",
              "5": "egret_ii_mini", "6": "neogeo_mini", "7": "mega_drive_mini", "8": "pc_engine_mini",
              "9": "ps_classic", "10": "xinput_composto (reservado: recusado)"},
    "situacoes": {str(k): v for k, v in situacoes.items()},
    "diagnostico_estado": {"1": "travamento", "2": "config_restaurada", "4": "chave_trava",
                           "8": "sem_radio", "16": "sem_copia_ab"},
    "gravacao_resultado": {"0": "nenhuma", "1": "pendente", "2": "ok", "3": "erro_nvs", "4": "modo_seguro",
                           "5": "somente_leitura"},
    "carga_estado": {"0": "ok", "1": "recuperada", "2": "vazia", "3": "invalida", "4": "mais_nova"},
    "avisos": {"1": "DIRECAO_DUPLICADA", "2": "ATAQUE_DUPLICADO", "4": "DIRECAO_E_ALAVANCA",
               "8": "MODO_4_DIRECOES", "16": "SOCD_FORA_DA_REGRA", "32": "TOGGLE_ATIVO"},
    "regras": REGRAS,
    "config": configs, "carga_tolerante": carga, "info": infos, "perfil": perfis, "conformidade": conform,
    "comando": comandos, "resposta_comando": respostas,
    "estatisticas": estat, "historico": historico, "diagnostico": diagnostico, "travamento": travamento,
    "retro": retro_vet, "xinput_led": xinput_led, "teclado": teclado,
    "hid_layout": {
        "descricao": "bit HID (0 = botao 1) de cada botao, na ordem de 'botoes' (direcoes = -1)",
        "dinput": [-1, -1, -1, -1, 1, 2, 0, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12],
        "android": [-1, -1, -1, -1, 0, 1, 3, 4, 6, 7, 8, 9, 10, 11, 13, 14, 12],
    },
}
with open(sys.argv[1], 'w') as f:
    json.dump(doc, f, indent=1, ensure_ascii=True)
    f.write("\n")
print("ok")
