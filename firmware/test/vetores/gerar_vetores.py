# Gera firmware/test/vetores/protocolo3.json a partir da especificação
# (implementação independente em Python, para conferir o C++ e o JS).
# Uso: python3 firmware/test/vetores/gerar_vetores.py firmware/test/vetores/protocolo3.json
# Os bytes 1..3 da info são a versão do firmware (2.1.0 aqui): quem compara
# ignora esses bytes ("ignorar_bytes").
import json, struct, sys

def cfg(**kw):
    c = dict(modo=0, trava=False, ativo=0, orientacao=0, debounce_us=3000, debounce_confirma=False,
             layout_hid=0, oled_contraste=0x8F, oled_apagar_min=10, oled_layout=0, xinput_subtipo=0,
             perfis=[dict(socd=1, dpad=0, quatro_direcoes=False, remap=list(range(17))) for _ in range(4)])
    c.update(kw)
    return c

def enc_perfil(p):
    return bytes([p['socd'], p['dpad']] + p['remap'] + [1 if p['quatro_direcoes'] else 0])

def enc_config(c):
    g = bytes([3, c['modo'], int(c['trava']), c['ativo'], c['orientacao']]) + struct.pack('<H', c['debounce_us']) + \
        bytes([int(c['debounce_confirma']), c['layout_hid'], c['oled_contraste'], c['oled_apagar_min'],
               c['oled_layout'], c['xinput_subtipo']])
    return g + b''.join(enc_perfil(p) for p in c['perfis'])

def conformidade(p):
    seen = 0; twice = 0
    for t in p['remap']:
        if t >= 17: continue
        if seen & (1 << t): twice |= 1 << t
        seen |= 1 << t
    f = 0
    if twice & 0xF: f |= 1
    if twice & 0xFF0: f |= 2   # B1..B4 L1 R1 L2 R2 = bits 4..11
    return f

def enc_info(c, flags, situacao):
    b = bytes([3, 2, 1, 0, c['modo'], int(c['trava']), c['ativo'], 4, c['orientacao']]) + struct.pack('<H', c['debounce_us']) + \
        bytes([int(c['debounce_confirma']), c['layout_hid'], c['oled_contraste'], c['oled_apagar_min'],
               c['oled_layout'], c['xinput_subtipo'], flags, situacao, 0]) + bytes(conformidade(p) for p in c['perfis'])
    assert len(b) == 24
    return b

def sat16(v): return min(v, 0xFFFF)

def enc_stats(s):
    b = bytes([3, s['estado']]) + struct.pack('<I', s['voltas_s'])
    for k in ('laco', 'aperto', 'soltura'):
        h = s[k]
        b += struct.pack('<HHHI', sat16(h['p50']), sat16(h['p99']), sat16(h['max']), h['n'])
    b += struct.pack('<I', s['heap_min'])
    b += b''.join(struct.pack('<H', sat16(x)) for x in s['pilha_min'])
    b += struct.pack('<I', s['ligado_s']) + struct.pack('<H', sat16(s['rejeitados'])) + b'\0\0'
    assert len(b) == 56, len(b)
    return b

KEYS = [0x52, 0x51, 0x50, 0x4F, 0xE1, 0x1D, 0xE0, 0xE2, 0x06, 0x2C, 0x19, 0x1B, 0x22, 0x1E, 0x2E, 0x2D, 0x26]
def enc_teclado(mask):
    mod = 0; keys = []; over = False
    for i in range(17):
        if not mask & (1 << i): continue
        k = KEYS[i]
        if 0xE0 <= k <= 0xE7: mod |= 1 << (k - 0xE0)
        elif len(keys) < 6: keys.append(k)
        else: over = True
    if over: keys = [1] * 6
    return bytes([mod, 0] + keys + [0] * (6 - len(keys)))

hx = lambda b: b.hex()

perfis_golden = [
    dict(socd=1, dpad=0, quatro_direcoes=False, remap=list(range(17))),
    dict(socd=0, dpad=1, quatro_direcoes=False, remap=[0,1,2,3,5,4] + list(range(6, 17))),
    dict(socd=3, dpad=2, quatro_direcoes=False, remap=list(range(16)) + [255]),
    dict(socd=4, dpad=0, quatro_direcoes=False, remap=list(range(17))),
]
def v2perfis(ps): return b''.join(bytes([p['socd'], p['dpad']] + p['remap']) for p in ps)

import copy
g1 = cfg(modo=1, trava=True, ativo=2, perfis=copy.deepcopy(perfis_golden))
g2 = cfg(modo=1, trava=True, ativo=2, orientacao=3, perfis=copy.deepcopy(perfis_golden))
p3 = copy.deepcopy(perfis_golden); p3[0]['quatro_direcoes'] = True
g3 = cfg(modo=2, trava=False, ativo=1, orientacao=6, debounce_us=1000, debounce_confirma=True, layout_hid=1,
         oled_contraste=0x40, oled_apagar_min=5, oled_layout=1, xinput_subtipo=1, perfis=p3)
v1 = bytes([1, 1, 1, 2]) + v2perfis(perfis_golden)
v2 = bytes([2, 1, 1, 2, 3]) + v2perfis(perfis_golden)
v3 = enc_config(g3)

def mut(b, i, v):
    b = bytearray(b); b[i] = v; return bytes(b)

configs = [
    dict(nome="golden_v1 (firmware 2.0)", hex=hx(v1), valido=True, espera=g1, reencode_hex=hx(enc_config(g1))),
    dict(nome="golden_v2 (firmware 2.1): giro vira orientacao", hex=hx(v2), valido=True, espera=g2, reencode_hex=hx(enc_config(g2))),
    dict(nome="golden_v3", hex=hx(v3), valido=True, espera=g3, reencode_hex=hx(v3)),
    dict(nome="padrao de fabrica", hex=hx(enc_config(cfg())), valido=True, espera=cfg(), reencode_hex=hx(enc_config(cfg()))),
    dict(nome="v3 curto", hex=hx(v3[:-1]), valido=False),
    dict(nome="versao 4 (mais nova: somente leitura)", hex=hx(mut(v3, 0, 4)), valido=False, somente_leitura=True),
    dict(nome="modo 4 invalido", hex=hx(mut(v3, 1, 4)), valido=False),
    dict(nome="orientacao 8 invalida", hex=hx(mut(v3, 4, 8)), valido=False),
    dict(nome="debounce 10240 us invalido", hex=hx(mut(v3, 6, 0x28)), valido=False),
    dict(nome="v2 com giro 4 invalido", hex=hx(mut(v2, 4, 4)), valido=False),
    dict(nome="remap 17 invalido", hex=hx(mut(v3, 13 + 2, 17)), valido=False),
    dict(nome="4 direcoes = 2 invalido", hex=hx(mut(v3, 13 + 19, 2)), valido=False),
]

i1 = cfg(modo=3, ativo=2, orientacao=5, debounce_us=2500)
i1['perfis'][1]['remap'][4] = 0
infos = [
    dict(nome="teclado, perfil 3, aviso no perfil 2", config=i1, estado=4, situacao=8, hex=hx(enc_info(i1, 4, 8)),
         ignorar_bytes=[1, 2, 3]),
    dict(nome="padrao, modo seguro + somente leitura", config=cfg(), estado=3, situacao=0, hex=hx(enc_info(cfg(), 3, 0)),
         ignorar_bytes=[1, 2, 3]),
]

pp = dict(socd=2, dpad=1, quatro_direcoes=True, remap=[0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,255,4])
perfis = [dict(nome="ultima vence, analogico esq., 4 direcoes, R3 desligado, A1->B1", perfil=pp, hex=hx(enc_perfil(pp)))]

nomes = {1: "aplicar", 2: "salvar_reiniciar", 3: "fabrica", 4: "gravador", 5: "medir_liga", 6: "medir_desliga", 7: "zerar_telemetria"}
comandos = [dict(comando=k, nome=v, hex=hx(bytes([0x4C, 0x56, 3, k]))) for k, v in nomes.items()]
situacoes = {0: "ocioso", 1: "aceito", 2: "travado", 3: "aguardando_confirmacao", 4: "confirmacao_expirou",
             5: "comando_desconhecido", 6: "magico_ou_protocolo_errado", 7: "invalido", 8: "executado"}
respostas = [dict(situacao=k, nome=v, hex=hx(bytes([0x4C, 0x56, 3, k]))) for k, v in situacoes.items()]

st = dict(estado=5, voltas_s=0x01020304, laco=dict(p50=100, p99=70000, max=0x1234, n=7),
          aperto=dict(p50=900, p99=1023, max=1500, n=1000), soltura=dict(p50=511, p99=1023, max=2047, n=0xAABBCCDD),
          heap_min=123456, pilha_min=[1024, 2048, 0x0800, 0], ligado_s=3600, rejeitados=70000)
estat = [dict(nome="valores mistos (u16 saturam)", campos=st, hex=hx(enc_stats(st)))]

B = {n: 1 << i for i, n in enumerate("UP DOWN LEFT RIGHT B1 B2 B3 B4 L1 R1 L2 R2 S1 S2 L3 R3 A1".split())}
def m(*ns): return sum(B[n] for n in ns)
teclado = [dict(botoes=x, hex=hx(enc_teclado(x))) for x in [
    0, m('UP','B1','B2','B3','B4'), m('S2','A1','LEFT'), m('UP','RIGHT','L1','R1','L2','R2'),
    m('UP','RIGHT','L1','R1','L2','R2','S1','B1')]]

doc = {
    "descricao": "Vetores fixos do protocolo WebHID 3 e do formato de configuracao 3. "
                 "Conferidos pelo C++ (firmware/test/test_vetores) e pelo JS (node --test). "
                 "Gerados a partir da especificacao (lib/core/src/feature.h e config.h); "
                 "se mudar algo aqui, os dois lados precisam mudar junto.",
    "protocolo": 3, "formato_config": 3,
    "ids": {"gamepad": 1, "info": 2, "perfil0": 3, "comando": 7, "estatisticas": 8},
    "tamanhos": {"info": 24, "perfil": 20, "perfil_v2": 19, "comando": 4, "estatisticas": 56,
                 "config": 93, "config_v2": 81, "config_v1": 80},
    "botoes": list(B.keys()),
    "config": configs, "info": infos, "perfil": perfis,
    "comando": comandos, "resposta_comando": respostas,
    "estatisticas": estat, "teclado": teclado,
    "hid_layout": {
        "descricao": "bit HID (0 = botao 1) de cada botao, na ordem de 'botoes' (direcoes = -1)",
        "dinput": [-1, -1, -1, -1, 1, 2, 0, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12],
        "android": [-1, -1, -1, -1, 0, 1, 3, 4, 6, 7, 8, 9, 10, 11, 13, 14, 12],
    },
}
json.dump(doc, open(sys.argv[1], 'w'), indent=1, ensure_ascii=True)
print("ok")
