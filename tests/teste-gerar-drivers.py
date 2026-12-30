#!/usr/bin/env python3
# Confere as regras do scripts/gerar-drivers.py (desenho da v0.25, decisao 3; e, com --alvo arm64, o desenho da versao
# ARM) com um codigo do nucleo falso, uma configuracao do Arch falsa e a nossa. O fechamento pelas dependencias precisa
# do nucleo de verdade e e conferido pela construcao (a conferencia do nucleo); aqui o script roda com --sem-fechamento.
#   python3 tests/teste-gerar-drivers.py
import os, re, subprocess, sys, tempfile

AQUI = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(AQUI, "..", "scripts", "gerar-drivers.py")
KCONFIG = {
    "drivers/net/ethernet/foo/Kconfig": "config FOO\n\ttristate \"foo\"\n",
    "drivers/ata/Kconfig": "config SATA_AHCI\n\ttristate \"ahci\"\n\nconfig SATA_NV\n\ttristate \"nv\"\n",
    "drivers/media/Kconfig": "config TV\n\ttristate \"tv\"\n",
    "drivers/hid/Kconfig": "config HIDRAW\n\tbool \"hidraw\"\n\nconfig BAZ\n\ttristate \"baz\"\n",
    "drivers/net/ethernet/mellanox/Kconfig": "config MLX\n\ttristate \"mlx\"\n",
    "drivers/gpu/drm/Kconfig": "config BAR\n\tbool \"bar\"\n\nconfig DRM_NUMERO\n\tint \"numero\"\n",
    "drivers/platform/x86/Kconfig": "config QUX\n\ttristate \"qux\"\n",
    "drivers/net/ethernet/intel/Kconfig": ("config E1000E\n\ttristate \"e1000e\"\n\n"
                                           "config ICE\n\ttristate \"ice\"\n\n"
                                           "config ICE_SWITCHDEV\n\tbool \"switchdev\"\n\tdepends on ICE\n"),
    "drivers/net/ethernet/intel/Makefile": "obj-$(CONFIG_E1000E) += e1000e/\nobj-$(CONFIG_ICE) += ice/\n",
    "drivers/acpi/Kconfig": "config ACPI_BATTERY\n\ttristate \"bateria\"\n\nconfig ACPI_DEBUG\n\tbool \"debug\"\n",
    "drivers/nvme/host/Kconfig": "config BLK_DEV_NVME\n\ttristate \"nvme\"\n",
    "drivers/net/Kconfig": "config VMXNET3\n\ttristate \"vmxnet3\"\n\nconfig TUN\n\ttristate \"tun\"\n",
}
ARCH = """#
# Automatically generated file; DO NOT EDIT.
# Linux/x86 6.18.68 Kernel Configuration
#
CONFIG_FOO=y
CONFIG_SATA_AHCI=m
CONFIG_SATA_NV=m
CONFIG_TV=m
CONFIG_HIDRAW=y
CONFIG_MLX=m
CONFIG_BAR=y
CONFIG_DRM_NUMERO=5
CONFIG_BAZ=m
CONFIG_QUX=m
CONFIG_E1000E=m
CONFIG_ICE=m
CONFIG_ICE_SWITCHDEV=y
CONFIG_ACPI_BATTERY=m
CONFIG_ACPI_DEBUG=y
CONFIG_BLK_DEV_NVME=m
CONFIG_VMXNET3=m
CONFIG_TUN=m
"""
# o fragmento do PC que o script escrevia antes do --alvo arm64, com a data trocada por <data>: sem --alvo, a saida
# continua igual, byte a byte
FRAGMENTO_PC = """# ScrapCade: drivers por tipo de peca (desenho da v0.25, decisao 3)
# Arquivo gerado por scripts/gerar-drivers.py em <data>, a partir da configuracao
# do Arch (Linux/x86 6.18.68). Nao edite a mao: mude as regras no script e gere de novo.
# As escolhas deliberadas ficam no linux-tos.fragment, que vem depois deste e manda.

# --- rede por cabo, por USB e Wi-Fi (2 opcoes)
CONFIG_E1000E=m
CONFIG_FOO=m

# --- discos, cartoes e leitores (3 opcoes)
CONFIG_BLK_DEV_NVME=y
CONFIG_SATA_AHCI=y
CONFIG_SATA_NV=y

# --- video (1 opcoes)
CONFIG_BAR=y

# --- teclas, bateria e energia de notebook (1 opcoes)
CONFIG_ACPI_BATTERY=m

# --- maquinas virtuais (1 opcoes)
CONFIG_VMXNET3=m

# resumo: rede por cabo, por USB e Wi-Fi 2; discos, cartoes e leitores 3; video 1; teclas, bateria e energia de notebook 1; maquinas virtuais 1; total 8
# resumo: de fora: HIDRAW (decisao 8) 1; ja na nossa configuracao 1; o linux-tos.fragment manda 1; rede de servidor 3; o nosso nucleo nao deixa 0
"""
falhas = 0


def confere(nome, ok, saida):
    global falhas
    if ok:
        print(f"ok: {nome}")
    else:
        falhas += 1
        print(f"FALHA: {nome}\n{saida}")


with tempfile.TemporaryDirectory() as d:
    fonte = os.path.join(d, "fonte")
    for rel, texto in KCONFIG.items():
        os.makedirs(os.path.dirname(os.path.join(fonte, rel)), exist_ok=True)
        with open(os.path.join(fonte, rel), "w") as f:
            f.write(texto)
    arquivos = {"arch.config": ARCH, "linux.config": "CONFIG_BAZ=y\n",
                "linux-tos.fragment": "# CONFIG_QUX is not set\n"}
    for nome, texto in arquivos.items():
        with open(os.path.join(d, nome), "w") as f:
            f.write(texto)
    saida = os.path.join(d, "linux-drivers.fragment")
    p = subprocess.run([sys.executable, SCRIPT, "--fonte", fonte, "--arch-config", os.path.join(d, "arch.config"),
                        "--nosso", os.path.join(d, "linux.config"), os.path.join(d, "linux-tos.fragment"),
                        "--saida", saida, "--sem-fechamento"], capture_output=True, text=True)
    texto = open(saida).read() if os.path.exists(saida) else ""
    linhas = texto.splitlines()
    pedidas = {l.split("=")[0]: l for l in linhas if l.startswith("CONFIG_")}
    mostra = f"saiu {p.returncode}\n{p.stdout}{p.stderr}\n--- fragmento ---\n{texto}"

    def tem(linha):
        return linha in linhas

    def sem(nome):
        return nome not in pedidas and f"# {nome} is not set" not in linhas

    confere("rodou", p.returncode == 0 and texto, mostra)
    confere("tristate do Arch em y vira m", tem("CONFIG_FOO=m"), mostra)
    confere("embutido (SATA_AHCI) vira y", tem("CONFIG_SATA_AHCI=y"), mostra)
    confere("todo SATA_* de drivers/ata e embutido", tem("CONFIG_SATA_NV=y"), mostra)
    confere("embutido fora de drivers/ata (BLK_DEV_NVME)", tem("CONFIG_BLK_DEV_NVME=y"), mostra)
    confere("fora dos tipos de peca (TV)", sem("CONFIG_TV"), mostra)
    confere("fica de fora (HIDRAW)", sem("CONFIG_HIDRAW"), mostra)
    confere("rede de servidor por pasta (mellanox)", sem("CONFIG_MLX"), mostra)
    confere("rede de servidor no Kconfig da Intel (ICE e o que depende dele)",
            sem("CONFIG_ICE") and sem("CONFIG_ICE_SWITCHDEV") and tem("CONFIG_E1000E=m"), mostra)
    confere("bool vale y", tem("CONFIG_BAR=y"), mostra)
    confere("opcao que nao e y nem m fica de fora", sem("CONFIG_DRM_NUMERO"), mostra)
    confere("nao rebaixa o que a nossa tem em y (BAZ)", sem("CONFIG_BAZ"), mostra)
    confere("o linux-tos.fragment manda (QUX)", sem("CONFIG_QUX"), mostra)
    confere("opcao avulsa (ACPI_BATTERY) entra, o resto de drivers/acpi nao",
            tem("CONFIG_ACPI_BATTERY=m") and sem("CONFIG_ACPI_DEBUG"), mostra)
    def secao(nome):   # as linhas CONFIG_ da secao "# --- <nome> (N opcoes)" do fragmento
        i = next((n for n, l in enumerate(linhas) if l.startswith(f"# --- {nome} (")), len(linhas))
        fim = next((n for n in range(i + 1, len(linhas)) if linhas[n].startswith("# ---")), len(linhas))
        return [l for l in linhas[i + 1:fim] if l.startswith("CONFIG_")]

    confere("placa de rede da VMware (VMXNET3, Kconfig em drivers/net) nas maquinas virtuais; o resto de drivers/net nao",
            "CONFIG_VMXNET3=m" in secao("maquinas virtuais") and sem("CONFIG_TUN"), mostra)
    confere("cabecalho com a versao do Arch e o aviso",
            any("6.18.68" in l for l in linhas[:6]) and any("gerado" in l for l in linhas[:6]), mostra)
    confere("resumo no fim", any(l.startswith("# resumo") for l in linhas[-15:]), mostra)
    confere("pc_igual: sem --alvo, o fragmento e o de antes do --alvo arm64, byte a byte",
            re.sub(r" em \d\d/\d\d/\d{4},", " em <data>,", texto) == FRAGMENTO_PC, mostra)

# com o Kconfig de cima, como no nucleo de verdade: so entra o que um source alcanca, e o if em volta do source vale
# para o arquivo chamado (ICE_EXTRA so depende do ICE por esse if)
KCONFIG2 = {
    "Kconfig": ('source "drivers/net/ethernet/intel/Kconfig"\n'
                'if ICE\nsource "drivers/net/ethernet/intel/extra/Kconfig"\nendif\n'),
    "drivers/net/ethernet/intel/Kconfig": "config ICE\n\ttristate \"ice\"\n\nconfig IGC\n\ttristate \"igc\"\n",
    "drivers/net/ethernet/intel/Makefile": "obj-$(CONFIG_ICE) += ice/\nobj-$(CONFIG_IGC) += igc/\n",
    "drivers/net/ethernet/intel/extra/Kconfig": "config ICE_EXTRA\n\tbool \"extra\"\n",
    "drivers/gpu/drm/orfao/Kconfig": "config ORFAO\n\ttristate \"orfao\"\n",
}
with tempfile.TemporaryDirectory() as d:
    fonte = os.path.join(d, "fonte")
    for rel, texto in KCONFIG2.items():
        os.makedirs(os.path.dirname(os.path.join(fonte, rel)), exist_ok=True)
        with open(os.path.join(fonte, rel), "w") as f:
            f.write(texto)
    for nome, texto in {"arch.config": "CONFIG_ICE=m\nCONFIG_IGC=m\nCONFIG_ICE_EXTRA=y\nCONFIG_ORFAO=m\n",
                        "linux.config": "", "linux-tos.fragment": ""}.items():
        with open(os.path.join(d, nome), "w") as f:
            f.write(texto)
    saida = os.path.join(d, "linux-drivers.fragment")
    p = subprocess.run([sys.executable, SCRIPT, "--fonte", fonte, "--arch-config", os.path.join(d, "arch.config"),
                        "--nosso", os.path.join(d, "linux.config"), os.path.join(d, "linux-tos.fragment"),
                        "--saida", saida, "--sem-fechamento"], capture_output=True, text=True)
    linhas = open(saida).read().splitlines() if os.path.exists(saida) else []
    mostra = f"saiu {p.returncode}\n{p.stdout}{p.stderr}\n--- fragmento ---\n" + "\n".join(linhas)
    confere("Kconfig de cima: o if em volta do source vale (ICE_EXTRA sai com o ICE)",
            "CONFIG_IGC=m" in linhas and not any(l.startswith(("CONFIG_ICE=", "CONFIG_ICE_EXTRA=")) for l in linhas),
            mostra)
    confere("Kconfig de cima: arquivo que nenhum source alcanca nao entra (ORFAO)",
            not any(l.startswith("CONFIG_ORFAO=") for l in linhas), mostra)

# um passo do fechamento (acrescenta) sem o nucleo: numa configuracao final de mentira, FILHA e SATA_X cairam porque
# PAI e PAI2 (fora dos tipos de peca) nao estao ligados. Um bool liga com a dependencia em m; um embutido precisa de y.
sys.dont_write_bytecode = True
import importlib.util
especie = importlib.util.spec_from_file_location("gerar_drivers", SCRIPT)
gd = importlib.util.module_from_spec(especie)
especie.loader.exec_module(gd)
KCONFIG3 = {
    "drivers/media/Kconfig": "config PAI\n\ttristate \"pai\"\n\nconfig PAI2\n\ttristate \"pai2\"\n",
    "drivers/gpu/drm/Kconfig": "config FILHA\n\tbool \"filha\"\n\tdepends on PAI\n",
    "drivers/ata/Kconfig": "config SATA_X\n\ttristate \"x\"\n\tdepends on PAI2\n",
}
with tempfile.TemporaryDirectory() as d:
    for rel, texto in KCONFIG3.items():
        os.makedirs(os.path.dirname(os.path.join(d, rel)), exist_ok=True)
        with open(os.path.join(d, rel), "w") as f:
            f.write(texto)
    kc = gd.Kconfig(d)
    arch = {"PAI": "m", "PAI2": "m", "FILHA": "y", "SATA_X": "m"}
    pedidos, _ = gd.escolhe(kc, arch, {}, set(), set())
    gd.acrescenta(kc, pedidos, {}, arch, set(), set())
    mostra = f"pedidos: {pedidos}"
    confere("fechamento: bool que caiu pede a dependencia em m (PAI)", pedidos.get("PAI", [None])[0] == "m", mostra)
    confere("fechamento: embutido que caiu pede a dependencia em y (PAI2)", pedidos.get("PAI2", [None])[0] == "y",
            mostra)



def fonte_falsa(d, arquivos):
    for rel, texto in arquivos.items():
        os.makedirs(os.path.dirname(os.path.join(d, rel)), exist_ok=True)
        with open(os.path.join(d, rel), "w") as f:
            f.write(texto)
    return gd.Kconfig(d)


def fechamento(arquivos, arch, final, pedidos_a_mais=None):
    """Um passo do fechamento numa fonte falsa; devolve (pedidos, erro)."""
    try:
        with tempfile.TemporaryDirectory() as d:
            kc = fonte_falsa(d, arquivos)
            pedidos, _ = gd.escolhe(kc, arch, {}, set(), set())
            pedidos.update(pedidos_a_mais or {})
            gd.acrescenta(kc, pedidos, final, arch, set(), set(), puxados=set())
            return pedidos, ""
    except Exception as e:
        return {}, repr(e)


# so entra o que faz a condicao valer: FC != m ja vale com FC desligado, e ligar FC em m atrapalharia
p, erro = fechamento({
    "drivers/misc/Kconfig": 'config HV\n\ttristate "hv"\n\nconfig FC\n\ttristate "fc"\n',
    "drivers/scsi/Kconfig": 'config HYPERV_STORAGE\n\ttristate "storvsc"\n\tdepends on HV\n\tdepends on m || FC != m\n'},
    {"HV": "m", "FC": "m", "HYPERV_STORAGE": "m"}, {})
confere("fechamento: so puxa o que faz falta (HV em y para o embutido; FC atrapalharia)",
        p.get("HV", [None])[0] == "y" and "FC" not in p, f"pedidos: {p} {erro}")

p, erro = fechamento({
    "drivers/i2c/busses/Kconfig": 'config I2C_DW\n\ttristate "dw"\n',
    "drivers/mfd/Kconfig": 'config PMIC\n\tbool "pmic"\n\tdepends on I2C_DW=y\n',
    "drivers/tty/Kconfig": 'config SDB\n\ttristate "sdb"\n\nconfig TTYPORT\n\tbool "tty"\n\tdepends on SDB != m\n'},
    {"I2C_DW": "m", "PMIC": "y", "SDB": "y", "TTYPORT": "y"}, {"I2C_DW": "m", "SDB": "m"},
    {"SDB": ["m", gd.DEPENDENCIAS], "TTYPORT": ["y", gd.DEPENDENCIAS]})
confere("fechamento: 'X=y' e 'X != m' pedem X em y (I2C_DW, SDB)",
        p.get("I2C_DW", [None])[0] == "y" and p.get("SDB", [None])[0] == "y", f"pedidos: {p} {erro}")

p, erro = fechamento({
    "net/6lowpan/Kconfig": 'config 6LOWPAN\n\ttristate "6lowpan"\n',
    "drivers/bluetooth/Kconfig": 'config BT_6LOWPAN\n\ttristate "bt"\n\tdepends on 6LOWPAN\n'},
    {"6LOWPAN": "m", "BT_6LOWPAN": "m"}, {})
confere("fechamento: simbolo que comeca com numero (6LOWPAN)", p.get("6LOWPAN", [None])[0] == "m",
        f"pedidos: {p} {erro}")

p, erro = fechamento({
    "mm/Kconfig": 'config ZONE_X\n\tbool "zone"\n',
    "drivers/gpu/drm/Kconfig": 'config SVM_X\n\tbool "svm"\n\tdepends on ZONE_X\n'},
    {"ZONE_X": "y", "SVM_X": "y"}, {})
confere("fechamento: nao liga parte central do nucleo (mm/)", "SVM_X" in p and "ZONE_X" not in p,
        f"pedidos: {p} {erro}")

p, erro = fechamento({
    "drivers/net/ethernet/intel/Kconfig": 'config LIBX\n\ttristate "libx" if COMPILE_TEST\n',
    "drivers/misc/Kconfig": 'config EXP\n\tbool "exp"\n',
    "drivers/gpu/drm/Kconfig": 'config FOOX\n\tbool "foox" if EXP\n'},
    {"LIBX": "m", "EXP": "y", "FOOX": "y"}, {})
confere("pergunta que so aparece com COMPILE_TEST conta como sem pergunta (LIBX)", "LIBX" not in p and "FOOX" in p,
        f"pedidos: {p} {erro}")
confere("fechamento: a condicao da pergunta tambem puxa (EXP)", p.get("EXP", [None])[0] == "y", f"pedidos: {p} {erro}")

try:
    with tempfile.TemporaryDirectory() as d:
        kc = fonte_falsa(d, {
            "drivers/media/Kconfig": 'config D1\n\ttristate "d1"\n\nconfig D2\n\ttristate "d2"\n',
            "drivers/gpu/drm/Kconfig": 'config A\n\tbool "a"\n\tdepends on D1\n'})
        p = {"A": ["y", "video"], "D1": ["m", gd.DEPENDENCIAS], "D2": ["m", gd.DEPENDENCIAS]}
        gd.solta_sobras(kc, p, {"D1", "D2"}, [{"A": "y", "D1": "m", "D2": "m"}])
        erro = ""
except Exception as e:
    erro = repr(e)
confere("fechamento: tira a dependencia puxada que nenhuma opcao ligada usa (D2)",
        not erro and "D2" not in p and "D1" in p, f"pedidos: {p} {erro}")

# "nunca rebaixar" vale para o que a nossa configuracao final ja tem em y, escrito ou nao (HIDX e y por padrao)
try:
    with tempfile.TemporaryDirectory() as d:
        kc = fonte_falsa(d, {"drivers/hid/Kconfig": 'config HIDX\n\ttristate "hidx"\n\nconfig HIDW\n\ttristate "hidw"\n'})
        p, _ = gd.escolhe(kc, {"HIDX": "m", "HIDW": "m"}, {}, set(), set(), base={"HIDX": "y", "HIDW": "m"})
        erro = ""
except Exception as e:
    p, erro = {}, repr(e)
confere("nao rebaixa o que a configuracao final de hoje tem em y (HIDX), e o resto segue a regra (HIDW)",
        p.get("HIDX", [None])[0] == "y" and p.get("HIDW", [None])[0] == "m", f"pedidos: {p} {erro}")

# no fim do fragmento, o pedido y que so fica m (A, que continua pedido em m) nao aparece como "fica de fora" (C)
try:
    with tempfile.TemporaryDirectory() as d:
        caminho = os.path.join(d, "linux-drivers.fragment")
        gd.escreve(caminho, {"A": ["m", gd.DEPENDENCIAS]}, {"A": "B; pedido y, so fica m", "C": "D"}, "6.18", {})
        with open(caminho) as f:
            texto = f.read()
except Exception as e:
    texto = repr(e)
confere("o fim do fragmento diz 'fica em m' (A) e 'fica de fora' (C)",
        "# fica em m: CONFIG_A (depende de: B; pedido y, so fica m)\n" in texto and "CONFIG_A=m\n" in texto and
        "# fica de fora: CONFIG_C (depende de: D)\n" in texto, texto[-300:])

# --alvo arm64 (desenho da versao ARM): so controles, rede USB e Wi-Fi USB, Bluetooth e som USB. Dentro deles, so o que
# depende de um simbolo que comeca com USB (contando os if e menu em volta) e o que depende de uma opcao escolhida
# assim; net/wireless, net/mac80211, net/bluetooth e o nucleo do HID (drivers/hid/Kconfig) entram inteiros. O
# linux-arm64.fragment (o --nosso) vem depois e manda.
KCONFIG_ARM = {
    "drivers/hid/Kconfig": 'config HID_X\n\ttristate "hid-x"\n',
    "drivers/hid/i2c-hid/Kconfig": 'config I2C_HID_X\n\ttristate "i2c-hid"\n\tdepends on I2C\n',
    "drivers/net/ethernet/intel/Kconfig": 'config E1000\n\ttristate "e1000"\n\tdepends on PCI\n',
    "drivers/net/wireless/Kconfig": ('config W_PCI\n\ttristate "w-pci"\n\tdepends on PCI\n\n'
                                     'config W_PCI_EXTRA\n\tbool "w-pci-extra"\n\tdepends on W_PCI\n\n'
                                     'config W_USB\n\ttristate "w-usb"\n\tdepends on USB\n'),
    "drivers/net/usb/Kconfig": ('menuconfig USB_NET_DRIVERS\n\ttristate "usb-net"\n\tdepends on USB\n\n'
                                'if USB_NET_DRIVERS\n\nconfig USB_RTL_X\n\ttristate "r8152"\n\nendif\n'),
    "drivers/bluetooth/Kconfig": ('config BT_HCIBTUSB\n\ttristate "btusb"\n\tdepends on USB\n\n'
                                  'config BT_HCIBTUSB_MTK\n\tbool "mtk"\n\tdepends on BT_HCIBTUSB\n\n'
                                  'config BT_HCIUART\n\ttristate "bt-uart"\n\tdepends on SERIAL_DEV_BUS\n'),
    "drivers/input/joystick/Kconfig": ('config JOYSTICK_XPAD\n\ttristate "xpad"\n\tdepends on USB_ARCH_HAS_HCD\n\n'
                                       'config JOYSTICK_XPAD_FF\n\tbool "xpad-ff"\n\tdepends on JOYSTICK_XPAD\n'),
    "sound/usb/Kconfig": 'config SND_USB_AUDIO\n\ttristate "usb-audio"\n\tdepends on USB\n',
    "net/mac80211/Kconfig": 'config MAC80211_X\n\ttristate "mac80211"\n',
    "net/bluetooth/Kconfig": 'config BT_X\n\ttristate "bt"\n',
    "drivers/gpu/drm/i915/Kconfig": 'config DRM_I915\n\ttristate "i915"\n\tdepends on PCI\n',
    "drivers/platform/x86/Kconfig": 'config QUX_USB\n\ttristate "qux"\n\tdepends on USB\n',
}
ARCH_ARM = "# Linux/x86 6.18.68 Kernel Configuration\n" + "".join(
    f"CONFIG_{n}={'y' if n in ('W_PCI_EXTRA', 'BT_HCIBTUSB_MTK', 'JOYSTICK_XPAD_FF') else 'm'}\n"
    for n in ("HID_X", "I2C_HID_X", "E1000", "W_PCI", "W_PCI_EXTRA", "W_USB", "USB_NET_DRIVERS", "USB_RTL_X",
              "BT_HCIBTUSB", "BT_HCIBTUSB_MTK", "BT_HCIUART", "JOYSTICK_XPAD", "JOYSTICK_XPAD_FF", "SND_USB_AUDIO",
              "MAC80211_X", "BT_X", "DRM_I915", "QUX_USB"))
with tempfile.TemporaryDirectory() as d:
    fonte = os.path.join(d, "fonte")
    for rel, texto in KCONFIG_ARM.items():
        os.makedirs(os.path.dirname(os.path.join(fonte, rel)), exist_ok=True)
        with open(os.path.join(fonte, rel), "w") as f:
            f.write(texto)
    for nome, texto in {"arch.config": ARCH_ARM, "linux-arm64.fragment": "CONFIG_SQUASHFS=y\n"}.items():
        with open(os.path.join(d, nome), "w") as f:
            f.write(texto)
    saida = os.path.join(d, "linux-usb.fragment")
    p = subprocess.run([sys.executable, SCRIPT, "--alvo", "arm64", "--fonte", fonte,
                        "--arch-config", os.path.join(d, "arch.config"), "--nosso", os.path.join(d, "linux-arm64.fragment"),
                        "--saida", saida, "--sem-fechamento"], capture_output=True, text=True)
    texto = open(saida).read() if os.path.exists(saida) else ""
    linhas = texto.splitlines()
    mostra = f"saiu {p.returncode}\n{p.stdout}{p.stderr}\n--- fragmento ---\n{texto}"

    def entra(*nomes):
        return all(any(l.startswith(f"CONFIG_{n}=") for l in linhas) for n in nomes)

    def fica_fora(*nomes):
        return not any(l.startswith(tuple(f"CONFIG_{n}=" for n in nomes)) for l in linhas)

    def secao_arm(nome):
        i = next((n for n, l in enumerate(linhas) if l.startswith(f"# --- {nome} (")), len(linhas))
        fim = next((n for n in range(i + 1, len(linhas)) if linhas[n].startswith("# ---")), len(linhas))
        return [l for l in linhas[i + 1:fim] if l.startswith("CONFIG_")]

    confere("arm64: rodou", p.returncode == 0 and texto, mostra)
    confere("arm64_so_usb: o nucleo do HID entra inteiro (HID_X, m no Arch)", "CONFIG_HID_X=m" in linhas, mostra)
    confere("arm64_so_usb: Wi-Fi USB (depends on USB) entra; Wi-Fi PCI e a opcao dele nao",
            "CONFIG_W_USB=m" in linhas and fica_fora("W_PCI", "W_PCI_EXTRA"), mostra)
    confere("arm64_so_usb: Bluetooth USB entra; o da porta serial (SERIAL_DEV_BUS) nao",
            "CONFIG_BT_HCIBTUSB=m" in linhas and fica_fora("BT_HCIUART"), mostra)
    confere("arm64_so_usb: som USB entra", "CONFIG_SND_USB_AUDIO=m" in linhas, mostra)
    confere("arm64_so_usb: controle USB (USB_ARCH_HAS_HCD) entra", "CONFIG_JOYSTICK_XPAD=m" in linhas, mostra)
    confere("arm64_so_usb: rede por cabo de PC, video e notebook nao (E1000, DRM_I915, QUX_USB mesmo com USB)",
            fica_fora("E1000", "DRM_I915", "QUX_USB"), mostra)
    confere("arm64_so_usb: HID por I2C (drivers/hid/i2c-hid, fora do nucleo do HID) nao", fica_fora("I2C_HID_X"), mostra)
    confere("arm64_dentro_de_if_usb: opcao sem depends propria dentro de 'if USB_NET_DRIVERS' entra",
            "CONFIG_USB_RTL_X=m" in linhas and "CONFIG_USB_NET_DRIVERS=m" in linhas, mostra)
    confere("arm64_opcao_de_driver_usb: o que depende de uma opcao escolhida pelo USB entra (vibracao do xpad, MediaTek)",
            "CONFIG_JOYSTICK_XPAD_FF=y" in linhas and "CONFIG_BT_HCIBTUSB_MTK=y" in linhas, mostra)
    confere("arm64: net/mac80211 e net/bluetooth entram inteiros", entra("MAC80211_X", "BT_X"), mostra)
    confere("arm64: secoes por tipo (Wi-Fi USB e mac80211 na rede, btusb no Bluetooth, xpad nos controles)",
            "CONFIG_W_USB=m" in secao_arm("rede USB e Wi-Fi USB") and "CONFIG_MAC80211_X=m" in secao_arm("rede USB e Wi-Fi USB")
            and "CONFIG_BT_HCIBTUSB=m" in secao_arm("Bluetooth") and "CONFIG_JOYSTICK_XPAD=m" in secao_arm("controles")
            and "CONFIG_SND_USB_AUDIO=m" in secao_arm("som USB"), mostra)
    confere("arm64: cabecalho com o --alvo arm64 e o linux-arm64.fragment, que manda",
            any("--alvo arm64" in l for l in linhas[:6]) and any("linux-arm64.fragment" in l for l in linhas[:6]), mostra)

print("gerar-drivers: regras conferidas" if falhas == 0 else f"gerar-drivers: {falhas} falha(s)")
sys.exit(1 if falhas else 0)
