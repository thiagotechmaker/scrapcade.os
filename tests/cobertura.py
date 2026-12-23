#!/usr/bin/env python3
# Regua de cobertura: cruza a lista publica de pecas de PC (tests/dados/pecas-pci.tsv, tirada da
# linuxhw/DevicePopulation, licenca CC-BY-4.0) com os drivers, os firmwares e o Vulkan de uma saida do Buildroot.
# Mede, em % dos PCs da lista (pela quantidade de cada peca, nao por modelo): rede por cabo sem driver, Wi-Fi que
# nao funciona, video com Vulkan e video sem nenhum driver.
#   cobertura.py <saida> --arch x86_64|i686 [--anterior tests/dados/cobertura-anterior.txt]
# Com --anterior, a ultima linha diz se alguma medida piorou mais de 0,05 ponto, e entao sai 1.
import argparse, fnmatch, glob, os, re, sys

AQUI = os.path.dirname(os.path.abspath(__file__))
PECAS = os.path.join(AQUI, "dados", "pecas-pci.tsv")
CABO, WIFI, VULKAN, SEM_DRIVER = ("rede por cabo sem driver", "wi-fi que nao funciona", "video com vulkan",
                                  "video sem nenhum driver")
MEDIDAS = (CABO, WIFI, VULKAN, SEM_DRIVER)
# classe PCI de cada secao da lista (base, subclasse; None = qualquer). A Net/other da lista e de placas por cabo
# (82579LM, I211, RTL8125...); os Wi-Fi estao todos na Net/wireless.
CLASSE = {"Ethernet controller": ("02", "00"), "Net/ethernet": ("02", "00"), "Net/other": ("02", "00"),
          "Net/wireless": ("02", "80"), "Graphics card": ("03", None)}
SECOES_CABO = ("Ethernet controller", "Net/ethernet", "Net/other")
# Wi-Fi que tem driver mas so funciona com o firmware dele (os cinco chips medidos no desenho)
AX211 = "iwlwifi-so-a0-gf-a0-*.ucode"
WIFI_FIRMWARE = {"8086:2725": "iwlwifi-ty-a0-gf-a0-*.ucode",                                     # AX210
                 "8086:51f0": AX211, "8086:7af0": AX211, "8086:54f0": AX211, "8086:51f1": AX211, "8086:7a70": AX211,
                 "168c:003e": "ath10k/QCA6174/hw3.0/firmware-*.bin",                             # QCA6174
                 "17cb:1103": "ath11k/WCN6855/hw2.*/amss.bin",                                   # WCN6855
                 "17cb:1101": "ath11k/QCA6390/hw2.0/amss.bin"}                                   # QCA6390
# Intel sem o Vulkan do Mesa (anv): 3a a 5a geracao e Atoms (IVB, HSW, BDW, CHV, VLV) e as mais antigas
INTEL_SEM_VULKAN = re.compile(r"(INTEL|XE)_(I8|I9|G33|G4|GM45|PNV|PINEVIEW|ILK|IRONLAKE|SNB|IVB|HSW|VLV|BDW|CHV)")
AMD_SEM_VULKAN = {"TAHITI", "PITCAIRN", "VERDE", "OLAND", "HAINAN",           # SI: ficam com o driver radeon
                  "BONAIRE", "HAWAII", "KAVERI", "KABINI", "MULLINS"}         # CIK: idem
# NVIDIA da GTX 900 em diante (Maxwell 2, Pascal, Volta, Turing, Ampere, Ada, Blackwell), por faixa de modelo
NVIDIA_VULKAN = ((0x13c0, 0x143f), (0x1600, 0x167f), (0x17c0, 0x17ff), (0x15f0, 0x15ff), (0x1b00, 0x1dff),
                 (0x1e00, 0x21ff), (0x2200, 0x25ff), (0x2600, 0x28ff), (0x2900, 0x2fff))
# alias pci: de cada campo, todos os digitos ou "*" (largura fixa: o "d" que separa os campos e tambem um digito)
ALIAS_PCI = re.compile(r"pci:v(\*|[0-9A-Fa-f]{8})d(\*|[0-9A-Fa-f]{8})sv(\*|[0-9A-Fa-f]{8})sd(\*|[0-9A-Fa-f]{8})"
                       r"bc(\*|[0-9A-Fa-f]{2})sc(\*|[0-9A-Fa-f]{2})i(\*|[0-9A-Fa-f]{2}\*?)")


def erro(msg):
    print(f"cobertura: {msg}", file=sys.stderr)
    sys.exit(2)


def le_pecas(caminho):
    pecas = []
    for n, l in enumerate(open(caminho, encoding="utf-8"), 1):
        l = l.rstrip("\n")
        if not l or l.startswith("#"):
            continue
        c = l.split("\t")
        if len(c) != 4 or c[0] not in CLASSE or not re.fullmatch(r"[0-9a-f]{4}:[0-9a-f]{4}", c[1]) or not c[2].isdigit():
            erro(f"{caminho}:{n}: linha fora do formato")
        pecas.append((c[0], c[1], int(c[2])))
    return pecas


def versao_nucleo(saida):
    """A versao de target/lib/modules do nucleo desta saida (o target guarda as pastas de nucleos antigos)."""
    mods = os.path.join(saida, "target", "lib", "modules")
    vers = sorted(os.listdir(mods)) if os.path.isdir(mods) else []
    try:
        m = re.search(r'^BR2_LINUX_KERNEL_VERSION="([^"]+)"', open(os.path.join(saida, ".config")).read(), re.M)
        if m and m.group(1) in vers:
            return m.group(1)
    except OSError:
        pass
    if len(vers) == 1:
        return vers[0]
    erro(f"nao sei qual nucleo usar em {mods}: {vers}")


class Drivers:
    """Os padroes pci: dos modulos (modules.alias) e dos embutidos (modules.builtin.modinfo)."""

    def __init__(self, pasta):
        self.exatos, self.do_fabricante, self.outros = {}, {}, []
        with open(os.path.join(pasta, "modules.alias"), encoding="latin-1") as f:
            for l in f:
                p = l.split()
                if len(p) == 3 and p[0] == "alias":
                    self._soma(p[1], p[2])
        p = os.path.join(pasta, "modules.builtin.modinfo")
        if os.path.exists(p):
            for s in open(p, "rb").read().split(b"\0"):
                m = re.fullmatch(r"([\w-]+)\.alias=(.*)", s.decode("latin-1"))
                if m:
                    self._soma(m.group(2), m.group(1))

    def _soma(self, alias, mod):
        if not alias.startswith("pci:"):
            return
        m = ALIAS_PCI.fullmatch(alias)
        if not m:   # um driver que a regua nao le some da conta sem ninguem ver: melhor parar
            erro(f"alias pci fora do formato: {alias} ({mod})")
        v, d, _, _, bc, sc, _ = (x.upper() for x in m.groups())
        if "*" in v:
            self.outros.append((v, d, bc, sc, mod))
        elif "*" in d:
            self.do_fabricante.setdefault(v, []).append((v, d, bc, sc, mod))
        else:
            self.exatos.setdefault((v, d), []).append((v, d, bc, sc, mod))

    def de(self, ident, classe):
        """Os modulos que pegam a peca <ident> (vvvv:dddd) de uma secao da lista."""
        v, d = ("0000" + x.upper() for x in ident.split(":"))
        r = set()
        for pv, pd, bc, sc, mod in self.exatos.get((v, d), []) + self.do_fabricante.get(v, []) + self.outros:
            if not (fnmatch.fnmatchcase(v, pv) and fnmatch.fnmatchcase(d, pd)):
                continue
            if "*" in pd:   # padrao por classe: so vale com a classe da secao
                if pv == "*" and bc == "*":
                    continue
                if bc != "*" and not fnmatch.fnmatchcase(classe[0], bc):
                    continue
                if sc != "*" and classe[1] is not None and not fnmatch.fnmatchcase(classe[1], sc):
                    continue
            r.add(mod)
        return r


def familias_intel(nucleo):
    """Modelo -> nome da familia, do arquivo de modelos do nucleo (i915_pciids.h ate a 6.12, pciids.h depois)."""
    fam = {}
    for h in sorted(glob.glob(os.path.join(nucleo, "include", "drm", "intel", "*pciids.h"))):
        for bloco in open(h, encoding="latin-1").read().split("#define ")[1:]:
            nome = re.match(r"\w+", bloco)
            for i in re.findall(r"0x([0-9A-Fa-f]{4})\b", bloco) if nome else ():
                fam.setdefault(i.lower(), nome.group(0))
    return fam


def chips_amd(nucleo):
    """Modelo -> chip, da lista de placas do amdgpu (amdgpu_drv.c)."""
    p = os.path.join(nucleo, "drivers", "gpu", "drm", "amd", "amdgpu", "amdgpu_drv.c")
    chips = {}
    if os.path.exists(p):
        for d, chip in re.findall(r"\{\s*0x1002\s*,\s*0x([0-9A-Fa-f]{4})\s*,[^}]*?CHIP_([A-Z0-9_]+)",
                                  open(p, encoding="latin-1").read()):
            chips.setdefault(d.lower(), chip)
    return chips


def tem_firmware(firmware, padrao):
    """Algum arquivo do padrao existe (seguindo atalhos), em lib/firmware ou em lib/firmware/intel/iwlwifi."""
    return any(os.path.exists(p) for raiz in (firmware, os.path.join(firmware, "intel", "iwlwifi"))
               for p in glob.glob(os.path.join(raiz, padrao)))


def mede(saida):
    versao = versao_nucleo(saida)
    nucleo = os.path.join(saida, "build", f"linux-{versao}")
    if not os.path.isdir(nucleo):
        erro(f"falta {nucleo}")
    drivers = Drivers(os.path.join(saida, "target", "lib", "modules", versao))
    firmware = os.path.join(saida, "target", "lib", "firmware")
    icd = lambda padrao: bool(glob.glob(os.path.join(saida, "target", "usr", "share", "vulkan", "icd.d", padrao)))
    fam, chips = familias_intel(nucleo), chips_amd(nucleo)
    tem_intel, tem_amd = icd("intel_icd*.json"), icd("radeon_icd*.json")
    tem_nvidia = icd("nouveau_icd*.json") and os.path.isdir(os.path.join(firmware, "nvidia"))

    def com_vulkan(ident, mods):
        v, d = ident.split(":")
        if v == "8086":
            return tem_intel and bool(mods & {"i915", "xe"}) and d in fam and not INTEL_SEM_VULKAN.match(fam[d])
        if v == "1002":
            return tem_amd and "amdgpu" in mods and d in chips and chips[d] not in AMD_SEM_VULKAN
        if v == "10de":
            return tem_nvidia and "nouveau" in mods and any(a <= int(d, 16) <= b for a, b in NVIDIA_VULKAN)
        return False

    pecas = le_pecas(PECAS)
    video = {ident for secao, ident, _ in pecas if secao == "Graphics card"}

    def segunda_metade(ident):
        # segunda funcao de video das placas Intel antigas (2a43 da 2a42, 27a6 da 27a2, 2792 da 2592...): fica sem
        # driver de proposito e nao e uma placa a mais, entao sai das contas de video. A primeira esta na lista.
        v, d = ident.split(":")
        n = int(d, 16)
        vizinhas = (f"8086:{n - k:04x}" for k in (1, 4, 0x200) if n > k)
        return v == "8086" and any(x in video and drivers.de(x, CLASSE["Graphics card"]) for x in vizinhas)

    total, conta = dict.fromkeys(MEDIDAS, 0), dict.fromkeys(MEDIDAS, 0)
    for secao, ident, qtd in pecas:
        mods = drivers.de(ident, CLASSE[secao])
        if secao in SECOES_CABO:
            total[CABO] += qtd
            conta[CABO] += 0 if mods else qtd
        elif secao == "Net/wireless":
            padrao = WIFI_FIRMWARE.get(ident)
            total[WIFI] += qtd
            conta[WIFI] += qtd if not mods or (padrao and not tem_firmware(firmware, padrao)) else 0
        elif secao == "Graphics card":
            if not mods and segunda_metade(ident):
                continue
            total[VULKAN] += qtd
            total[SEM_DRIVER] += qtd
            if not mods:
                conta[SEM_DRIVER] += qtd
            elif com_vulkan(ident, mods):
                conta[VULKAN] += qtd
    return {m: 100.0 * conta[m] / total[m] if total[m] else 0.0 for m in MEDIDAS}


def piores(arch, medidas, anterior):
    antes = {}
    for l in open(anterior, encoding="utf-8"):
        m = re.fullmatch(r"(\S+) (.+)=([0-9.]+)", l.strip())
        if m and m.group(1) == arch:
            antes[m.group(2)] = float(m.group(3))
    r = []
    for med in MEDIDAS:
        if med in antes:
            agora = float(f"{medidas[med]:.1f}")
            if (antes[med] - agora if med == VULKAN else agora - antes[med]) > 0.05:
                r.append(f"{med} {antes[med]:.1f} -> {agora:.1f}")
    return r


def main():
    ap = argparse.ArgumentParser(description="Cobertura de drivers, firmwares e Vulkan pela lista publica de pecas.")
    ap.add_argument("saida", help="pasta de saida do Buildroot (output/x86_64 ou output/i686)")
    ap.add_argument("--arch", required=True, choices=("x86_64", "i686"))
    ap.add_argument("--anterior", help="medidas da versao anterior (tests/dados/cobertura-anterior.txt)")
    a = ap.parse_args()
    medidas = mede(a.saida)
    for med in MEDIDAS:
        print(f"cobertura {a.arch}: {med} {medidas[med]:.1f}%")
    if a.anterior:
        r = piores(a.arch, medidas, a.anterior)
        print("cobertura: piorou: " + "; ".join(r) if r else "cobertura: nenhuma piorou")
        return 1 if r else 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
