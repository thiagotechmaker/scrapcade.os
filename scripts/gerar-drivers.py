#!/usr/bin/env python3
# ScrapCade: escreve o external/board/x86_64/linux-drivers.fragment com os drivers que o Arch liga no 6.18, por tipo
# de peca (desenho da v0.25, decisao 3), e, com --alvo arm64, o external/board/arm64/linux-usb.fragment do nucleo do
# Raspberry: so controles, rede USB e Wi-Fi USB, Bluetooth e som USB (desenho da versao ARM). As regras sao os dados
# abaixo: mude aqui e gere de novo.
#   python3 scripts/gerar-drivers.py --fonte <codigo do nucleo> --arch-config <configuracao do Arch> \
#       --nosso <linux.config> <linux-tos.fragment> [<linux-i686.fragment>] --saida <linux-drivers.fragment>
#   python3 scripts/gerar-drivers.py --alvo arm64 --fonte <codigo do nucleo do Raspberry> --arch-config <a mesma> \
#       --nosso <linux-arm64.fragment> --saida <linux-usb.fragment>
# O fechamento pelas dependencias roda o merge_config.sh e o "make olddefconfig" do proprio nucleo em pastas
# temporarias, com ARCH=x86_64 e ARCH=i386 (com --alvo arm64, ARCH=arm64 por cima do bcm2711_defconfig): o --fonte
# precisa ser um codigo limpo, extraido do zero, e o flex e o bison precisam estar no PATH (os do Buildroot servem:
# output/x86_64/host/bin). --sem-fechamento pula essa parte.
import argparse, collections, datetime, glob, os, re, subprocess, sys, tempfile

TIPOS = [
    ("rede por cabo, por USB e Wi-Fi", ("drivers/net/ethernet/", "drivers/net/usb/", "drivers/net/wireless/",
                                       "drivers/net/phy/", "drivers/net/mdio/", "net/wireless/", "net/mac80211/")),
    ("Bluetooth", ("drivers/bluetooth/", "net/bluetooth/")),
    ("som PCI, HDA, USB, Intel e AMD", ("sound/pci/", "sound/hda/", "sound/usb/", "sound/x86/", "sound/soc/intel/",
                                        "sound/soc/amd/", "sound/soc/sof/", "sound/soc/codecs/", "drivers/soundwire/")),
    ("discos, cartoes e leitores", ("drivers/ata/", "drivers/nvme/host/", "drivers/mmc/", "drivers/memstick/",
                                    "drivers/misc/cardreader/", "drivers/usb/storage/")),
    ("controles", ("drivers/hid/", "drivers/input/joystick/")),
    ("video", ("drivers/gpu/drm/",)),
    ("teclas, bateria e energia de notebook", ("drivers/platform/x86/", "drivers/power/supply/", "drivers/input/misc/",
                                               "drivers/leds/")),
    ("chips dos tablets e mini-PCs Atom", ("drivers/pinctrl/intel/", "drivers/mfd/", "drivers/i2c/busses/",
                                           "drivers/extcon/", "drivers/dma/dw/", "drivers/gpio/")),
    ("frequencia do processador", ("drivers/cpufreq/", "drivers/powercap/")),
    ("maquinas virtuais", ("drivers/virtio/", "drivers/hv/", "drivers/net/hyperv/", "drivers/virt/vboxguest/")),
]
PARTIDA = "embutidos para a partida (USB e discos)"   # embutidos fora dos caminhos acima
DEPENDENCIAS = "dependencias do que o Arch liga"      # o que o fechamento acrescenta fora dos caminhos acima
AVULSAS = {
    **dict.fromkeys(("ACPI_AC", "ACPI_BATTERY", "ACPI_BUTTON", "ACPI_VIDEO", "ACPI_FAN", "ACPI_THERMAL", "ACPI_TAD"),
                    "teclas, bateria e energia de notebook"),
    # com o Kconfig numa pasta de cima (drivers/net/Kconfig, drivers/block/Kconfig...), fora dos caminhos dos tipos
    **dict.fromkeys(("VIRTIO_NET", "VMXNET3", "VIRTIO_BLK", "SCSI_VIRTIO", "VMW_PVSCSI", "HYPERV_STORAGE",
                     "HYPERV_KEYBOARD", "MOUSE_PS2_VMMOUSE", "VBOXSF_FS"), "maquinas virtuais"),
    "BLK_DEV_SR": "discos, cartoes e leitores",
}
# rede de servidor: pastas inteiras, e pastas que dividem o Kconfig com outros drivers (saem pelo Makefile de cima)
SERVIDOR = tuple(f"drivers/net/ethernet/{v}/" for v in (
    "mellanox", "chelsio", "emulex", "qlogic", "cavium", "huawei", "netronome", "sfc", "cisco", "brocade", "amazon",
    "google", "microsoft", "pensando", "fungible"))
SERVIDOR_SUBPASTAS = ("drivers/net/ethernet/intel/ice", "drivers/net/ethernet/intel/i40e",
                      "drivers/net/ethernet/intel/iavf", "drivers/net/ethernet/intel/idpf",
                      "drivers/net/ethernet/intel/fm10k", "drivers/net/ethernet/broadcom/bnxt")
FICAM_DE_FORA = {"HID_MULTITOUCH": "so serve para apontar", "HIDRAW": "decisao 8", "DRM_AMDGPU_SI": "decisao 6",
                 "DRM_AMDGPU_CIK": "decisao 6"}
# o initrd nao carrega modulos: o que acha o disco do sistema vai embutido (mais todo SATA_* de drivers/ata/)
EMBUTIDOS = {"SATA_AHCI", "ATA_PIIX", "BLK_DEV_NVME", "VMD",
             "USB_XHCI_HCD", "USB_XHCI_PCI", "USB_EHCI_HCD", "USB_EHCI_PCI", "USB_OHCI_HCD", "USB_OHCI_HCD_PCI",
             "USB_UHCI_HCD", "USB_STORAGE", "USB_UAS",
             "MMC", "MMC_BLOCK", "MMC_SDHCI", "MMC_SDHCI_PCI", "MMC_SDHCI_ACPI", "MISC_RTSX_PCI", "MMC_REALTEK_PCI",
             "MISC_RTSX_USB", "MMC_REALTEK_USB",
             "VIRTIO_PCI", "VIRTIO_BLK", "SCSI_VIRTIO", "VMW_PVSCSI", "HYPERV", "HYPERV_STORAGE", "BLK_DEV_SR"}
# o fechamento nao liga partes centrais do nucleo nem subsistemas de servidor: quem depende delas fica de fora, com o
# motivo no fim do fragmento
NAO_PUXA_DE = ("arch/x86/kvm/", "arch/x86/xen/", "block/", "init/", "kernel/", "lib/", "mm/", "security/", "virt/",
               "drivers/fpga/", "drivers/infiniband/", "drivers/staging/", "drivers/vdpa/", "drivers/vfio/")
RODADAS = 10
# --alvo arm64 (desenho da versao ARM): o nucleo do Raspberry leva do PC so estes tipos. Dentro deles, so o que depende
# de USB (usb_arm64); os conjuntos de INTEIROS_ARM64 e o nucleo do HID (o drivers/hid/Kconfig, com os drivers dos
# controles por Bluetooth) entram inteiros. O resto do Pi vem do bcm2711_defconfig.
TIPOS_ARM64 = [
    ("controles", ("drivers/hid/", "drivers/input/joystick/")),
    ("rede USB e Wi-Fi USB", ("drivers/net/usb/", "drivers/net/wireless/", "net/wireless/", "net/mac80211/")),
    ("Bluetooth", ("drivers/bluetooth/", "net/bluetooth/")),
    ("som USB", ("sound/usb/",)),
]
INTEIROS_ARM64 = ("net/wireless/", "net/mac80211/", "net/bluetooth/")
NUCLEO_HID = "drivers/hid/Kconfig"
DEFCONFIG_ARM64 = "bcm2711_defconfig"
SO_64 = re.compile(r"(?<![!\w])(X86_64|64BIT)\b")
SIMBOLO = re.compile(r"\b(?=\w*[A-Z])[A-Z0-9_]+\b")   # 6LOWPAN e 64BIT tambem sao nomes
TOKENS = re.compile(r'\|\||&&|!=|<=|>=|[!()=<>]|"[^"]*"|[\w.\-]+')


def erro(msg):
    print(f"gerar-drivers: {msg}", file=sys.stderr)
    sys.exit(2)


def le_config(caminho):
    """nome (sem CONFIG_) -> y, m, n ou o valor escrito."""
    valores = {}
    for l in open(caminho, encoding="utf-8", errors="replace"):
        m = re.match(r"CONFIG_(\w+)=(.*)$", l.rstrip("\n")) or re.match(r"# CONFIG_(\w+) (is) not set$", l.rstrip("\n"))
        if m:
            valores[m.group(1)] = "n" if m.group(2) == "is" else m.group(2)
    return valores


def limpa(expr):
    return " ".join(re.sub(r"\s#.*$", "", expr).split())


class Kconfig:
    """Os blocos config/menuconfig, seguindo os source a partir do Kconfig de cima (ou, sem ele, todo Kconfig*):
    nome -> lista de {arquivo, tipo, pergunta, condicoes}; as condicoes juntam os depends on do bloco e os if, menu
    e choice em volta, inclusive os do arquivo que fez o source."""

    def __init__(self, fonte, srcarch="x86"):
        self.fonte, self.srcarch, self.simbolos, self.lidos, self._termos = fonte, srcarch, {}, set(), {}
        self._usb = None
        if os.path.isfile(os.path.join(fonte, "Kconfig")):
            self.le("Kconfig", [])
        else:
            for raiz, pastas, arquivos in os.walk(fonte):
                pastas.sort()
                for a in sorted(arquivos):
                    if a.startswith("Kconfig"):
                        self.le(os.path.relpath(os.path.join(raiz, a), fonte), [])

    def le(self, rel, fora):
        caminho = os.path.join(self.fonte, rel)
        if (rel, tuple(fora)) in self.lidos or not os.path.isfile(caminho):
            return
        self.lidos.add((rel, tuple(fora)))
        pilha, atual, bloco, ajuda = [], None, None, None
        linhas = open(caminho, encoding="utf-8", errors="replace").read().split("\n")
        i = 0
        while i < len(linhas):
            bruta = linhas[i]
            i += 1
            while bruta.endswith("\\") and i < len(linhas):
                bruta = bruta[:-1] + " " + linhas[i]
                i += 1
            exp = bruta.expandtabs(8)
            recuo = len(exp) - len(exp.lstrip())
            if ajuda is not None:
                if not exp.strip() or recuo > ajuda:
                    continue
                ajuda = None
            l = exp.strip()
            if not l or l.startswith("#"):
                continue
            kw, _, resto = l.partition(" ")
            resto = resto.strip()
            if kw in ("config", "menuconfig") and resto:
                bloco = {"arquivo": rel, "tipo": None, "pergunta": False,
                         "condicoes": fora + [c for quadro in pilha for c in quadro]}
                self.simbolos.setdefault(resto.split()[0], []).append(bloco)
                atual = bloco["condicoes"]
            elif kw == "if":
                pilha.append([limpa(resto)])
                atual = bloco = None
            elif kw in ("menu", "choice"):
                pilha.append([])
                atual, bloco = pilha[-1], None
            elif kw in ("endif", "endmenu", "endchoice"):
                if pilha:
                    pilha.pop()
                atual = bloco = None
            elif kw == "depends" and resto.startswith("on"):
                if atual is not None:
                    atual.append(limpa(resto[2:]))
            elif kw in ("help", "---help---"):
                ajuda = recuo
            elif kw in ("bool", "tristate", "string", "int", "hex", "def_bool", "def_tristate", "prompt"):
                if bloco is not None:
                    if kw != "prompt":
                        bloco["tipo"] = kw.replace("def_", "")
                    m = None if kw.startswith("def_") else re.match(r'"(?:[^"\\]|\\.)*"\s*(?:if\s+(.+))?$', resto)
                    se = limpa(m.group(1) or "") if m else ""
                    if m and se != "COMPILE_TEST":   # pergunta que so aparece para testar a compilacao nao conta
                        bloco["pergunta"] = True
                        if se:
                            bloco["condicoes"].append(se)
            elif kw in ("source", "rsource", "osource", "orsource"):
                alvo = resto.strip('"')
                atual = bloco = None
                if "$(" in alvo.replace("$(SRCARCH)", ""):
                    continue
                alvo = alvo.replace("$(SRCARCH)", self.srcarch)
                if kw in ("rsource", "orsource"):
                    alvo = os.path.join(os.path.dirname(rel), alvo)
                cond = fora + [c for quadro in pilha for c in quadro]
                for achado in sorted(glob.glob(os.path.join(self.fonte, alvo))):
                    self.le(os.path.relpath(achado, self.fonte), cond)
            elif kw in ("comment", "mainmenu"):
                atual = bloco = None

    def tipo(self, nome):
        return next((d["tipo"] for d in self.simbolos.get(nome, []) if d["tipo"]), None)

    def pergunta(self, nome):
        return any(d["pergunta"] for d in self.simbolos.get(nome, []))

    def condicoes(self, nome):
        """As condicoes da primeira definicao com pergunta (ou da primeira), numa expressao so."""
        defs = self.simbolos.get(nome, [])
        d = next((d for d in defs if d["pergunta"]), defs[0] if defs else None)
        return " && ".join(f"({c})" if "||" in c else c for c in d["condicoes"]) if d else ""

    def termos(self, nome):
        """Simbolos citados nas condicoes de todas as definicoes."""
        if nome not in self._termos:
            self._termos[nome] = {t for d in self.simbolos.get(nome, []) for c in d["condicoes"]
                                  for t in SIMBOLO.findall(c)}
        return self._termos[nome]


def conjuncoes(cond):
    """Os termos de uma condicao ligados por && no nivel de fora."""
    partes, nivel, atual = [], 0, ""
    for c in cond:
        nivel += (c == "(") - (c == ")")
        atual += c
        if nivel == 0 and atual.endswith("&&"):
            partes.append(atual[:-2])
            atual = ""
    return [p.strip() for p in partes + [atual] if p.strip()]


def rede_de_servidor(kc, fonte):
    fora = {n for n, defs in kc.simbolos.items()
            if any(d["arquivo"].startswith(SERVIDOR + tuple(s + "/" for s in SERVIDOR_SUBPASTAS)) for d in defs)}
    for sub in SERVIDOR_SUBPASTAS:
        mk = os.path.join(fonte, os.path.dirname(sub), "Makefile")
        if os.path.isfile(mk):
            alvo = re.escape(os.path.basename(sub))
            fora |= set(re.findall(r"obj-\$\(CONFIG_(\w+)\)\s*\+=\s*" + alvo + r"/", open(mk).read()))
    mudou = True
    while mudou:   # e o que depende deles em toda definicao (um termo ligado por &&)
        mudou = False
        for n, defs in kc.simbolos.items():
            if n not in fora and defs and all(any(t in fora for c in d["condicoes"] for t in conjuncoes(c)) for d in defs):
                fora.add(n)
                mudou = True
    return fora


def usb_arm64(kc):
    """--alvo arm64: as opcoes dos TIPOS_ARM64 cuja condicao (com os if e menu em volta) cita um simbolo que comeca com
    USB, e as que dependem de uma opcao escolhida assim (a vibracao do xpad, o btusb da MediaTek)."""
    if kc._usb is None:
        prefixos = tuple(p for _, ps in TIPOS_ARM64 for p in ps)
        candidatas = {n for n, defs in kc.simbolos.items() if any(d["arquivo"].startswith(prefixos) for d in defs)}
        usb = {n for n in candidatas if any(t.startswith("USB") for t in kc.termos(n))}
        novas = usb
        while novas:
            novas = {n for n in candidatas - usb if kc.termos(n) & usb}
            usb |= novas
        kc._usb = usb
    return kc._usb


def grupo(kc, nome, alvo=None):
    defs = kc.simbolos.get(nome, [])
    if alvo == "arm64":   # so os TIPOS_ARM64; dentro deles, o que entra inteiro e o que depende de USB
        if not (nome in usb_arm64(kc) or
                any(d["arquivo"].startswith(INTEIROS_ARM64) or d["arquivo"] == NUCLEO_HID for d in defs)):
            return None
        return next((t for t, prefixos in TIPOS_ARM64 if any(d["arquivo"].startswith(prefixos) for d in defs)), None)
    if nome in AVULSAS:
        return AVULSAS[nome]
    for tipo, prefixos in TIPOS:
        if any(d["arquivo"].startswith(prefixos) for d in defs):
            return tipo
    return PARTIDA if nome in EMBUTIDOS else None


def embutido(kc, nome):
    return nome in EMBUTIDOS or (nome.startswith("SATA_") and
                                 any(d["arquivo"].startswith("drivers/ata/") for d in kc.simbolos.get(nome, [])))


def escolhe(kc, arch, nosso, tos, servidor, base=None, alvo=None):
    """nome -> [valor, grupo], e quantas ficaram de fora por cada motivo. nosso: o que os nossos arquivos escrevem;
    base: a configuracao final de hoje, sem este fragmento (o que ja e y nela, escrito ou por padrao, continua y)."""
    pedidos, motivos, base = {}, collections.Counter(), base or {}
    manda = "o linux-arm64.fragment manda" if alvo == "arm64" else "o linux-tos.fragment manda"
    for nome in sorted(kc.simbolos):
        g, tipo = grupo(kc, nome, alvo), kc.tipo(nome)
        if g is None or tipo not in ("bool", "tristate") or arch.get(nome) not in ("y", "m"):
            continue
        valor = "y" if tipo == "bool" or embutido(kc, nome) or base.get(nome) == "y" else "m"
        motivo = ("sem pergunta (so liga quando outra opcao escolhe)" if not kc.pergunta(nome) else
                  f"{nome} ({FICAM_DE_FORA[nome]})" if nome in FICAM_DE_FORA else
                  "rede de servidor" if nome in servidor else
                  manda if nome in tos else
                  "ja na nossa configuracao" if nosso.get(nome) in ("y", valor) else None)
        if motivo:
            motivos[motivo] += 1
        else:
            pedidos[nome] = [valor, g]
    return pedidos, motivos


def escreve(caminho, pedidos, fora, versao_arch, motivos, alvo=None):
    contagem = collections.Counter(g for v, g in pedidos.values())
    hoje = f"{datetime.date.today():%d/%m/%Y}"
    if alvo == "arm64":
        ordem = [t for t, _ in TIPOS_ARM64] + [DEPENDENCIAS]
        cabecalho = ("# ScrapCade: drivers USB do nucleo ARM (desenho da versao ARM): controles, rede USB e Wi-Fi USB,\n"
                     "# Bluetooth e som USB\n"
                     f"# Arquivo gerado por scripts/gerar-drivers.py --alvo arm64 em {hoje}, a partir da configuracao\n"
                     f"# do Arch (Linux/x86 {versao_arch}). Nao edite a mao: mude as regras no script e gere de novo.\n"
                     "# O linux-arm64.fragment vem depois deste e manda.\n")
    else:
        ordem = [t for t, _ in TIPOS] + [PARTIDA, DEPENDENCIAS]
        cabecalho = ("# ScrapCade: drivers por tipo de peca (desenho da v0.25, decisao 3)\n"
                     f"# Arquivo gerado por scripts/gerar-drivers.py em {hoje}, a partir da configuracao\n"
                     f"# do Arch (Linux/x86 {versao_arch}). Nao edite a mao: mude as regras no script e gere de novo.\n"
                     "# As escolhas deliberadas ficam no linux-tos.fragment, que vem depois deste e manda.\n")
    with open(caminho, "w", encoding="utf-8", newline="\n") as f:
        f.write(cabecalho)
        for g in ordem:
            nomes = sorted(n for n, (v, gr) in pedidos.items() if gr == g)
            if nomes:
                f.write(f"\n# --- {g} ({len(nomes)} opcoes)\n")
                f.writelines(f"CONFIG_{n}={pedidos[n][0]}\n" for n in nomes)
        if fora:
            f.write(f"\n# --- o Arch liga e o nosso nucleo nao deixa ({len(fora)})\n")
            f.writelines(f"# {'fica em m' if c.endswith('so fica m') else 'fica de fora'}: CONFIG_{n} "
                         f"(depende de: {c or '-'})\n" for n, c in sorted(fora.items()))
        f.write("\n# resumo: " + "; ".join(f"{g} {contagem[g]}" for g in ordem if contagem[g]) +
                f"; total {len(pedidos)}\n")
        f.write("# resumo: de fora: " + "; ".join(f"{m} {n}" for m, n in sorted(motivos.items())) +
                f"; o nosso nucleo nao deixa {len(fora)}\n")


def configura(fonte, arch, arquivos, pasta, defconfig=None):
    """A configuracao final que o nucleo monta com estes arquivos (como o Buildroot faz: com um defconfig, ele vira
    primeiro a .config inteira, e os arquivos entram por cima dela)."""
    antes = []
    if defconfig:
        antes = [["make", "-s", "-C", fonte, f"O={pasta}", f"ARCH={arch}", defconfig]]
        arquivos = [os.path.join(pasta, ".config")] + arquivos
    for cmd in antes + [[os.path.join(fonte, "scripts", "kconfig", "merge_config.sh"), "-m", "-O", pasta] + arquivos,
                        ["make", "-s", "-C", fonte, f"O={pasta}", f"ARCH={arch}", "olddefconfig"]]:
        p = subprocess.run(cmd, capture_output=True, text=True)
        if p.returncode:
            erro(f"falhou: {' '.join(cmd)}\n{p.stdout[-2000:]}{p.stderr[-2000:]}")
    return le_config(os.path.join(pasta, ".config"))


def caidos(pedidos, final):
    return [n for n, (v, g) in pedidos.items() if final.get(n, "n") not in ("y", "m") or (v == "y" and final[n] == "m")]


def avalia(expr, cfg):
    """Valor de uma expressao do Kconfig com os valores de cfg: 0 (n), 1 (m) ou 2 (y). O que nao der para ler vale 2."""
    if not expr.strip() or "$(" in expr:
        return 2
    toks, pos = TOKENS.findall(expr), 0

    def bruto(t):
        if t.startswith('"'):
            return t[1:-1]
        return t if t in ("y", "m", "n") or re.fullmatch(r"-?\d+|0x[0-9a-fA-F]+", t) else cfg.get(t, "n")

    def primario():
        nonlocal pos
        t = toks[pos]
        pos += 1
        if t != "(":
            return {"y": 2, "m": 1}.get(bruto(t), 0), bruto(t)
        v = ou()
        if toks[pos] != ")":
            raise ValueError(expr)
        pos += 1
        return v, None

    def comparacao():
        nonlocal pos
        v, b = primario()
        if pos < len(toks) and toks[pos] in ("=", "!=", "<", ">", "<=", ">="):
            op = toks[pos]
            pos += 1
            v2, b2 = primario()
            if op in ("=", "!="):
                return 2 if ((b if b is not None else str(v)) == (b2 if b2 is not None else str(v2))) == (op == "=") else 0
            try:
                x, y = int(b, 0), int(b2, 0)
            except (TypeError, ValueError):
                return 2
            return 2 if {"<": x < y, ">": x > y, "<=": x <= y, ">=": x >= y}[op] else 0
        return v

    def nao():
        nonlocal pos
        if toks[pos] == "!":
            pos += 1
            return 2 - nao()
        return comparacao()

    def e():
        nonlocal pos
        v = nao()
        while pos < len(toks) and toks[pos] == "&&":
            pos += 1
            v = min(v, nao())
        return v

    def ou():
        nonlocal pos
        v = e()
        while pos < len(toks) and toks[pos] == "||":
            pos += 1
            v = max(v, e())
        return v

    try:
        v = ou()
    except (IndexError, ValueError):
        return 2
    return v if pos == len(toks) else 2


def liga(cond, final, alvos, precisa):
    """O menor pedaco de alvos (simbolo -> m ou y) que faz a condicao valer pelo menos 'precisa' (1 = m, 2 = y) por
    cima da configuracao final; {} se nao da."""
    def vale(sel):
        return avalia(cond, {**final, **sel})
    atual = dict(alvos)
    while vale(atual) < precisa:   # tira o que atrapalha ou sobe m para y, um por vez
        trocas = [{k: x for k, x in atual.items() if k != s} for s in sorted(atual)]
        trocas += [{**atual, s: "y"} for s in sorted(atual) if atual[s] == "m"]
        melhor = max(trocas, key=vale, default=None)
        if melhor is None or vale(melhor) <= vale(atual):
            return {}
        atual = melhor
    for s in sorted(atual):        # e tira o que nao faz falta, ou desce de y para m
        sem = {k: x for k, x in atual.items() if k != s}
        if vale(sem) >= precisa:
            atual = sem
        elif atual[s] == "y" and alvos[s] == "m" and vale({**atual, s: "m"}) >= precisa:
            atual[s] = "m"
    return atual


def nao_puxa(kc, nome):
    return any(d["arquivo"].startswith(NAO_PUXA_DE) for d in kc.simbolos.get(nome, []))


def acrescenta(kc, pedidos, final, arch, tos, servidor, puxados=None, de_32=False, alvo=None):
    """Uma rodada do fechamento: para cada opcao que caiu, o menor pedaco do que o Arch liga e nos nao que faz a
    condicao dela valer. Nao entram o que fica de fora, a rede de servidor, o que o linux-tos.fragment cita e as partes
    centrais do nucleo (NAO_PUXA_DE). O que entra novo vai para puxados."""
    puxados = set() if puxados is None else puxados
    novos = 0
    for n in caidos(pedidos, final):
        cond = kc.condicoes(n)
        if de_32 and SO_64.search(cond):
            continue
        precisa = 2 if pedidos[n][0] == "y" and kc.tipo(n) == "tristate" else 1   # um bool liga com dependencia em m
        alvos = {}
        for s in sorted(kc.termos(n)):
            tipo = kc.tipo(s)
            if (s == n or arch.get(s) not in ("y", "m") or tipo not in ("bool", "tristate") or not kc.pergunta(s) or
                    s in FICAM_DE_FORA or s in servidor or s in tos or nao_puxa(kc, s) or final.get(s) == "y"):
                continue
            alvos[s] = "y" if (tipo == "bool" or embutido(kc, s) or precisa == 2 or
                               (s in pedidos and pedidos[s][0] == "y")) else "m"
        for s, v in liga(cond, final, alvos, precisa).items():
            if s not in pedidos:
                pedidos[s] = [v, grupo(kc, s, alvo) or DEPENDENCIAS]
                puxados.add(s)
                novos += 1
            elif v == "y" and pedidos[s][0] == "m":
                pedidos[s][0] = "y"
                novos += 1
    return novos


def solta_sobras(kc, pedidos, puxados, finais):
    """Tira as dependencias puxadas que nenhuma opcao pedida e ligada (em alguma das configuracoes finais) usa mais."""
    tirados, mudou = [], True
    while mudou:
        mudou = False
        for s in sorted(puxados & set(pedidos)):
            if not any(n != s and s in kc.termos(n) and any(f.get(n) in ("y", "m") for f in finais) for n in pedidos):
                del pedidos[s]
                tirados.append(s)
                mudou = True
    return tirados


def fecha_arm64(a, kc, arch, nosso, tos, servidor, versao, fora, puxados, tirados):
    """O fechamento do --alvo arm64: o do PC numa arquitetura so, ARCH=arm64 por cima do bcm2711_defconfig, com o
    fragmento gerado antes e o linux-arm64.fragment depois (a ordem da receita). Preenche fora, puxados e tirados."""
    with tempfile.TemporaryDirectory() as tmp:
        frag, pasta = os.path.join(tmp, "linux-usb.fragment"), os.path.join(tmp, "arm64")
        os.makedirs(pasta)

        def final(arquivos):
            return configura(a.fonte, "arm64", arquivos, pasta, DEFCONFIG_ARM64)

        base = {n: v for n, v in final([a.nosso[0]]).items() if v == "y"}   # a de hoje, sem este fragmento
        pedidos, motivos = escolhe(kc, arch, nosso, tos, servidor, base, alvo="arm64")
        arquivos = [frag, a.nosso[0]]
        for rodada in range(1, RODADAS + 1):
            escreve(frag, pedidos, {}, versao, motivos, "arm64")
            novos = acrescenta(kc, pedidos, final(arquivos), arch, tos, servidor, puxados, alvo="arm64")
            print(f"fechamento: rodada {rodada}, {novos} opcoes acrescentadas")
            if not novos:
                break
        for volta in range(5):   # tira o que nao liga e as dependencias que sobraram, ate parar de mudar
            escreve(frag, pedidos, {}, versao, motivos, "arm64")
            cfg = final(arquivos)
            caiu = caidos(pedidos, cfg)
            for n in caiu:
                if cfg.get(n) == "m":   # pedido y que so fica m: pede m, e a linha do fim mostra por que
                    fora[n] = f"{kc.condicoes(n)}; pedido y, so fica m"
                    pedidos[n][0] = "m"
                else:
                    fora[n] = kc.condicoes(n)
                    del pedidos[n]
            if caiu:
                escreve(frag, pedidos, {}, versao, motivos, "arm64")
                cfg = final(arquivos)
            sobras = solta_sobras(kc, pedidos, puxados, [cfg])
            tirados += sobras
            print(f"fechamento: conferencia {volta + 1}, {len(caiu)} opcoes nao ligam, {len(sobras)} dependencias soltas")
            if not caiu and not sobras:
                break
    return pedidos, motivos


def main():
    ap = argparse.ArgumentParser(description="Escreve o linux-drivers.fragment a partir da configuracao do Arch.")
    ap.add_argument("--fonte", required=True, help="codigo do nucleo, limpo")
    ap.add_argument("--arch-config", required=True, help="configuracao do nucleo do Arch")
    ap.add_argument("--nosso", nargs="+", required=True, metavar="ARQUIVO",
                    help="linux.config, linux-tos.fragment e, para a de 32 bits, linux-i686.fragment; com --alvo arm64, "
                         "so o linux-arm64.fragment")
    ap.add_argument("--saida", required=True)
    ap.add_argument("--sem-fechamento", action="store_true", help="nao roda o nucleo (para os testes)")
    ap.add_argument("--alvo", choices=("arm64",), help="o linux-usb.fragment do nucleo do Raspberry")
    a = ap.parse_args()
    if a.alvo and len(a.nosso) != 1:
        erro("com --alvo arm64, --nosso pede so o linux-arm64.fragment")
    if not a.alvo and not 2 <= len(a.nosso) <= 3:
        erro("--nosso pede a linux.config, o linux-tos.fragment e, se houver, o linux-i686.fragment")
    for c in [a.arch_config] + a.nosso:
        if not os.path.isfile(c):
            erro(f"falta o arquivo {c}")
    texto_arch = open(a.arch_config, encoding="utf-8", errors="replace").read(400)
    versao = (re.search(r"# Linux/\S+ (\S+) Kernel Configuration", texto_arch) or [None, "?"])[1]
    # o arquivo que manda: o linux-tos.fragment no PC; no ARM, o proprio linux-arm64.fragment
    arch, tos = le_config(a.arch_config), set(le_config(a.nosso[0 if a.alvo else 1]))
    nosso = le_config(a.nosso[0])
    if len(a.nosso) == 3:
        nosso.update(le_config(a.nosso[2]))
    kc = Kconfig(a.fonte, "arm64" if a.alvo else "x86")
    servidor = rede_de_servidor(kc, a.fonte)
    fora, so_32, puxados, tirados = {}, {}, set(), []
    if a.sem_fechamento:
        pedidos, motivos = escolhe(kc, arch, nosso, tos, servidor, alvo=a.alvo)
    elif a.alvo:
        pedidos, motivos = fecha_arm64(a, kc, arch, nosso, tos, servidor, versao, fora, puxados, tirados)
    else:
        with tempfile.TemporaryDirectory() as tmp:
            frag = os.path.join(tmp, "linux-drivers.fragment")
            p64, p32 = os.path.join(tmp, "x86_64"), os.path.join(tmp, "i386")
            os.makedirs(p64)
            os.makedirs(p32)
            hoje64 = [a.nosso[0], a.nosso[1]]   # a configuracao de hoje, sem este fragmento
            hoje32 = hoje64 + ([a.nosso[2]] if len(a.nosso) == 3 else [])
            base = {n: v for f in (configura(a.fonte, "x86_64", hoje64, p64), configura(a.fonte, "i386", hoje32, p32))
                    for n, v in f.items() if v == "y"}
            pedidos, motivos = escolhe(kc, arch, nosso, tos, servidor, base)
            a64 = [a.nosso[0], frag, a.nosso[1]]
            a32 = a64 + ([a.nosso[2]] if len(a.nosso) == 3 else [])
            for rodada in range(1, RODADAS + 1):
                escreve(frag, pedidos, {}, versao, motivos)
                novos = acrescenta(kc, pedidos, configura(a.fonte, "x86_64", a64, p64), arch, tos, servidor, puxados)
                escreve(frag, pedidos, {}, versao, motivos)
                novos += acrescenta(kc, pedidos, configura(a.fonte, "i386", a32, p32), arch, tos, servidor, puxados,
                                    de_32=True)
                print(f"fechamento: rodada {rodada}, {novos} opcoes acrescentadas")
                if not novos:
                    break
            for volta in range(5):   # tira o que nao liga e as dependencias que sobraram, ate parar de mudar
                escreve(frag, pedidos, {}, versao, motivos)
                final64 = configura(a.fonte, "x86_64", a64, p64)
                caiu = caidos(pedidos, final64)
                for n in caiu:
                    if final64.get(n) == "m":   # pedido y que so fica m: pede m, e a linha do fim mostra por que
                        fora[n] = f"{kc.condicoes(n)}; pedido y, so fica m"
                        pedidos[n][0] = "m"
                    else:
                        fora[n] = kc.condicoes(n)
                        del pedidos[n]
                escreve(frag, pedidos, {}, versao, motivos)
                final32 = configura(a.fonte, "i386", a32, p32)
                if caiu:
                    final64 = configura(a.fonte, "x86_64", a64, p64)
                sobras = solta_sobras(kc, pedidos, puxados, [final64, final32])
                tirados += sobras
                print(f"fechamento: conferencia {volta + 1}, {len(caiu)} opcoes nao ligam, {len(sobras)} dependencias soltas")
                if not caiu and not sobras:
                    break
            so_32 = {n: kc.condicoes(n) for n in caidos(pedidos, final32)}
    escreve(a.saida, pedidos, fora, versao, motivos, a.alvo)
    contagem = collections.Counter(g for v, g in pedidos.values())
    for g, n in sorted(contagem.items(), key=lambda x: -x[1]):
        print(f"{g}: {n}")
    print(f"total: {len(pedidos)} opcoes; o nosso nucleo nao deixa: {len(fora)}")
    for m, n in sorted(motivos.items()):
        print(f"de fora, {m}: {n}")
    for n, c in sorted(so_32.items()):
        print(f"{'fora em 32 bits' if SO_64.search(c) else 'so na de 32 (SEM_32?)'}: CONFIG_{n} ({c})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
