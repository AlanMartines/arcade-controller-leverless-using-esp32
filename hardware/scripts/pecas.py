#!/usr/bin/env python3
"""Tabela única de peças da carrier (A-P3.62): (valor, footprint) -> (código LCSC, descrição).

Usada por:
  - gen_schematic.py: preenche o campo LCSC de cada símbolo (e para com erro se faltar a linha);
  - gerar_bom_cpl.py: coluna Comment das BOMs (e para com erro se faltar a linha);
  - conferir_fab.py: confere o LCSC das BOMs e a tabela "Códigos LCSC" do hardware/README.md.

O footprint é o nome sem a biblioteca (o que sai na BOM e na CPL). LCSC vazio = peça sem código
(barras de pinos genéricas, jacks, o 4,7 nF de 200 V): pode ir só para a bom-manual. Para as peças
de solda manual o código é uma sugestão (coluna "LCSC Part # (sugerido)").
Mude o valor de uma peça aqui e no gerador ao mesmo tempo: a conferência acusa a divergência.
"""

R0603 = "R_0603_1608Metric"
R0805 = "R_0805_2012Metric"
C0603 = "C_0603_1608Metric"
C0805 = "C_0805_2012Metric"

PECAS = {
    # ---- SMD montado pela JLCPCB
    ("330", R0603): ("C23138", "330R 1% 0603"),
    ("5.1k", R0603): ("C23186", "5.1k 1% 0603 (CC do USB-C)"),
    ("0", R0603): ("C21189", "0R 0603 (jumper)"),
    ("100k", R0603): ("C25803", "100k 1% 0603 (referência do SRV05-4; aceita 0R)"),
    ("2.2", R0603): ("C20686", "2.2R 1% 0603 (amortece o bulk do VBUS)"),
    ("0", R0805): ("C17477", "0R 0805 (blindagem do USB-C para o GND)"),
    ("0_ou_PTC_500mA", "Fuse_0805_2012Metric"): ("C17477", "0R 0805 (ou PTC 500mA 0805)"),
    ("100nF", C0603): ("C14663", "100nF 50V X7R 0603"),
    ("4.7uF", C0805): ("C1779", "4.7uF 25V X5R 0805 (bulk do VBUS)"),
    ("SS14", "D_SMA"): ("C2480", "Schottky SS14 40V 1A SMA"),
    ("SMAJ5.0A", "D_SMA"): ("C113952", "TVS SMAJ5.0A unidirecional SMA (VBUS)"),
    ("SRV05-4", "SOT-23-6"): ("C2687126", "ESD SRV05-4 SOT-23-6"),
    ("USBLC6-2SC6", "SOT-23-6"): ("C7519", "ESD USBLC6-2SC6 SOT-23-6"),
    ("USB_C_HRO_TYPE-C-31-M-12", "USB_C_Receptacle_HRO_TYPE-C-31-M-12_Borda"):
        ("C165948", "USB-C 16P HRO TYPE-C-31-M-12"),
    # ---- footprints SMD não montados (DNP)
    ("10k", R0603): ("C25804", "10k 1% 0603 (pull-up opcional)"),
    ("1nF", C0603): ("C1588", "1nF 50V X7R 0603 (filtro opcional)"),
    ("1M", R0805): ("C17514", "1M 1% 0805 (blindagem, opção RC)"),
    ("4.7nF_200V", C0805): ("", "4.7nF >=200V 0805 (blindagem, opção RC)"),
    # ---- THT de solda manual
    ("Borne_2P_3.5mm", "TerminalBlock_Phoenix_PT-1,5-2-3.5-H_1x02_P3.50mm_Horizontal"):
        ("C474892", "Borne de parafuso 2 vias 3,5 mm (KF350-3.5-2P ou equivalente)"),
    ("DevKit_J1_Socket", "PinSocket_1x22_P2.54mm_Vertical"): ("", "Barra fêmea 1x22 2,54 mm, 8,5 mm de altura"),
    ("DevKit_J3_Socket_2x22", "PinSocket_2x22_P2.54mm_Vertical"): ("", "Barra fêmea 2x22 2,54 mm, 8,5 mm de altura"),
    ("EXP_I2C", "PinHeader_1x04_P2.54mm_Vertical"):
        ("", "Barra de pinos macho 1x4 2,54 mm (EXP: GND 3V3 SCL SDA, a ordem do módulo OLED)"),
    ("JLF_JST_NH_5P", "JST_NH_B5P-SHF-1AA_1x05_P2.50mm_Vertical"):
        ("C265087", "JST NH B5P-SHF-1AA (5 vias, entrada por cima)"),
    # ---- conectores opcionais (THT)
    ("BROOK_2x10", "PinHeader_2x10_P2.54mm_Vertical"):
        ("C492427", "Barra de pinos macho 2x10 2,54 mm (chicote Brook de 20 vias)"),
    ("BROOK_JST_PH_4P", "JST_PH_S4B-PH-K_1x04_P2.00mm_Horizontal"):
        ("C157926", "JST PH S4B-PH-K-S (4 vias, entrada lateral; chicote Brook A2/L3/R3)"),
    ("LOCK_JST_PH_2P", "JST_PH_B2B-PH-K_1x02_P2.00mm_Vertical"):
        ("C131337", "JST PH B2B-PH-K-S (2 vias; chave de trava)"),
    ("Jack_3.5mm", "Jack_3.5mm_Switronic_ST-005-G_horizontal"):
        ("", "Jack 3,5 mm de placa de 4 terminais (Switronic ST-005-G; chave assistiva)"),
    ("TESTE_1x6", "PinHeader_1x06_P2.54mm_Vertical"):
        ("", "Barra de pinos macho 1x6 2,54 mm (pads de acesso: GND IO47 IO40 IO39 EN IO0)"),
}


def fp_nome(fp):
    """'Lib:Nome' ou 'Nome' -> 'Nome'."""
    return fp.split(":", 1)[-1]


def peca(valor, fp):
    """(lcsc, descrição) da peça; KeyError com mensagem clara se faltar a linha."""
    k = (valor, fp_nome(fp))
    if k not in PECAS:
        raise KeyError(f"peça sem linha em hardware/scripts/pecas.py: valor {valor!r}, footprint {fp_nome(fp)!r}")
    return PECAS[k]
