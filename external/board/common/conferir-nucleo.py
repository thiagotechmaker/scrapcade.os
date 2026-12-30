#!/usr/bin/env python3
# ScrapCade: confere que toda opcao pedida nos nossos arquivos do nucleo (a configuracao e os fragmentos) esta na
# configuracao final. Roda pelo gancho TOS_CONFERIR_NUCLEO do external/external.mk, logo depois de configurar o
# nucleo; se faltar alguma, a construcao para (desenho da v0.25, decisao 3: nenhum driver some sem ninguem ver).
#   conferir-nucleo.py --fonte <LINUX_DIR> --final <LINUX_DIR>/.config [--arch i686|arm64] <arquivo pedido>...
# Os pedidos sao "CONFIG_X=y|m" e "# CONFIG_X is not set", lidos na ordem dos arquivos: o de depois manda.
# Pedido m que ficou y esta certo. Com --arch arm64, as opcoes vem do arch/arm64 (e nao do arch/x86), e as regras de 32
# bits nao valem.
import argparse, os, re, sys

# Na de 32 bits, opcao pedida que nao liga ali por outro motivo que nao um "depends on" de 64 bits:
# "CONFIG_X": "motivo". Exceção nova so com o motivo escrito.
SEM_32 = {
    # a ligacao com o 64 bits passa por outra opcao (desenho da v0.25, decisao 3; lista do scripts/gerar-drivers.py)
    "CONFIG_AMDTEE": "depende de CRYPTO_DEV_SP_PSP, que so existe em 64 bits",
    "CONFIG_AMD_PMF": "depende de AMDTEE e AMD_SFH_HID, que so existem em 64 bits",
    "CONFIG_I2C_KEBA": "depende de KEBA_CP500, que so existe em 64 bits",
    "CONFIG_INTEL_ISHTP_ECLITE": "depende de INTEL_ISH_HID, que so existe em 64 bits",
    "CONFIG_INTEL_PLR_TPMI": "depende de INTEL_TPMI, que so existe em 64 bits",
    "CONFIG_INTEL_RAPL_TPMI": "depende de INTEL_TPMI, que so existe em 64 bits",
    "CONFIG_LIBNVDIMM": "depende de PHYS_ADDR_T_64BIT, que sem PAE a de 32 bits nao tem",
    "CONFIG_VIRTIO_PMEM": "depende de LIBNVDIMM, que fica de fora na de 32 bits",
}

PEDIDO = re.compile(r"(CONFIG_\w+)=([ymn])\s*$|# (CONFIG_\w+) is not set\s*$")
SO_64 = re.compile(r"(?<![!\w])(X86_64|64BIT)\b")
# pastas da fonte sem Kconfig da compilacao: as outras arquiteturas (fica so a de PASTA_ARCH), os testes do proprio
# kconfig e a documentacao
FORA = {"scripts": lambda p: p == "kconfig", ".": lambda p: p == "Documentation"}
PASTA_ARCH = {"x86_64": "x86", "i686": "x86", "arm64": "arm64"}


def erro(msg):
    print(f"nucleo: {msg}", file=sys.stderr)
    sys.exit(2)


def le_pedidos(arquivos):
    """nome -> (valor y|m|n, arquivo, linha), na ordem do ultimo pedido de cada opcao."""
    pedidos = {}
    for arq in arquivos:
        if not os.path.isfile(arq):
            erro(f"falta o arquivo pedido {arq}")
        for n, l in enumerate(open(arq, encoding="utf-8", errors="replace"), 1):
            m = PEDIDO.match(l.rstrip("\n"))
            if m:
                nome, valor = (m.group(1), m.group(2)) if m.group(1) else (m.group(3), "n")
                pedidos.pop(nome, None)
                pedidos[nome] = (valor, os.path.basename(arq), n)
    return pedidos


def le_final(caminho):
    if not os.path.isfile(caminho):
        erro(f"falta a configuracao final {caminho}")
    final = {}
    for l in open(caminho, encoding="utf-8", errors="replace"):
        m = re.match(r"(CONFIG_\w+)=(.*)$", l.rstrip("\n"))
        if m:
            final[m.group(1)] = m.group(2)
    return final


def limpa(expr):
    return " ".join(re.sub(r"\s#.*$", "", expr).split())


def le_kconfig(caminho, rel, simbolos):
    """Cada bloco config/menuconfig: o arquivo, as condicoes (depends on do bloco e if, menu e choice em volta) e se
    tem pergunta. O texto de ajuda fica de fora."""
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
            bloco = {"arquivo": rel, "condicoes": [c for quadro in pilha for c in quadro], "pergunta": False}
            simbolos.setdefault("CONFIG_" + resto.split()[0], []).append(bloco)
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
        elif kw == "prompt" or (kw in ("bool", "tristate", "string", "hex", "int") and resto.startswith('"')):
            if bloco is not None:
                bloco["pergunta"] = True
        elif kw in ("comment", "source", "rsource", "osource", "orsource", "mainmenu"):
            atual = bloco = None


def simbolos_da_fonte(fonte, pasta_arch="x86"):
    if not os.path.isdir(fonte):
        erro(f"falta a fonte do nucleo {fonte}")
    fora = dict(FORA, arch=lambda p: p != pasta_arch)
    simbolos = {}
    for raiz, pastas, arquivos in os.walk(fonte):
        rel = os.path.relpath(raiz, fonte)
        pastas[:] = sorted(p for p in pastas if not p.startswith(".") and not (rel in fora and fora[rel](p)))
        for a in sorted(arquivos):
            if a.startswith("Kconfig"):
                c = os.path.join(raiz, a)
                le_kconfig(c, os.path.relpath(c, fonte), simbolos)
    return simbolos


def main():
    ap = argparse.ArgumentParser(description="Confere as opcoes pedidas do nucleo na configuracao final.")
    ap.add_argument("--fonte", required=True, help="pasta da fonte do nucleo (LINUX_DIR)")
    ap.add_argument("--final", required=True, help="configuracao final (LINUX_DIR/.config)")
    ap.add_argument("--arch", choices=tuple(PASTA_ARCH), default="x86_64")
    ap.add_argument("pedidos", nargs="+", help="a configuracao e os fragmentos, na ordem do Buildroot")
    a = ap.parse_args()
    pedidos, final, simbolos = le_pedidos(a.pedidos), le_final(a.final), simbolos_da_fonte(a.fonte, PASTA_ARCH[a.arch])
    faltas, fora32 = [], []
    for nome, (valor, arq, linha) in pedidos.items():
        agora = final.get(nome, "n")
        if valor == "n":
            motivo = ("nao existe nesta versao" if nome not in simbolos else
                      "pedido desligado, ficou ligado" if agora not in ("n", "") else None)
        elif agora == "y" or (valor == "m" and agora == "m"):
            motivo = None
        elif valor == "y" and agora == "m":
            motivo = "pedido y, ficou m"
        elif nome not in simbolos:
            motivo = "nao existe nesta versao"
        else:
            b = simbolos[nome][0]
            motivo = f"ficou de fora (depende de: {' && '.join(b['condicoes']) or '-'})"
            if not b["pergunta"] and not b["condicoes"]:
                motivo = "ficou de fora (depende de: -; sem pergunta, so liga quando outra opcao a escolhe)"
        if motivo is None:
            continue
        condicoes = " && ".join(simbolos[nome][0]["condicoes"]) if nome in simbolos else ""
        if a.arch == "i686" and nome in SEM_32:
            fora32.append(f"fora em 32 bits: {nome} ({SEM_32[nome]})")
        elif a.arch == "i686" and SO_64.search(condicoes):
            fora32.append(f"fora em 32 bits: {nome} ({condicoes})")
        else:
            faltas.append(f"falta: {nome}={valor} ({arq}:{linha}): {motivo}")
    for l in fora32 + faltas:
        print(l)
    if faltas:
        print(f"nucleo: {len(faltas)} de {len(pedidos)} opcoes pedidas faltando")
        return 1
    print(f"nucleo: {len(pedidos) - len(fora32)} opcoes pedidas, todas presentes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
