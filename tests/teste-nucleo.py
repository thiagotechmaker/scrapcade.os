#!/usr/bin/env python3
# Confere o external/board/common/conferir-nucleo.py com um Kconfig falso: opcao presente, m que ficou y, y que ficou
# m, dependencia faltando (no depends on e num if), opcao que nao existe (nem a citada so no texto de ajuda),
# desligada que ficou ligada, desligada que nao existe mais, opcao so de 64 bits na de 32, o arquivo de depois mandando,
# e o --arch arm64: procura as opcoes no arch/arm64, nao no arch/x86, e as regras de 32 bits nao valem.
#   python3 tests/teste-nucleo.py
import os, subprocess, sys, tempfile

AQUI = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(AQUI, "..", "external", "board", "common", "conferir-nucleo.py")
KCONFIG = """config A
	tristate "a"
	help
	  config Z aparece aqui so como texto de ajuda,
	  depends on C tambem.

config B
	tristate "b"
	depends on C

config D
	bool "d"
	depends on X86_64

if E
config F
	bool "f"
endif

config AMDTEE
	tristate "amdtee"
	depends on CRYPTO_DEV_SP_PSP
"""
# uma opcao em cada arquitetura: so a da compilacao conta
POR_ARCH = {"arch/x86/Kconfig": 'config SO_X86\n\tbool "so x86"\n', "arch/arm64/Kconfig": 'config SO_ARM\n\tbool "so arm"\n'}
falhas = 0


def caso(nome, final, saida, texto, pedido=None, pedidos=None, arch=None):
    global falhas
    with tempfile.TemporaryDirectory() as d:
        fonte = os.path.join(d, "fonte")
        os.makedirs(fonte)
        with open(os.path.join(fonte, "Kconfig"), "w") as f:
            f.write(KCONFIG)
        for rel, k in POR_ARCH.items():
            os.makedirs(os.path.dirname(os.path.join(fonte, rel)), exist_ok=True)
            with open(os.path.join(fonte, rel), "w") as f:
                f.write(k)
        cfg = os.path.join(d, ".config")
        with open(cfg, "w") as f:
            f.write(final + "\n")
        arquivos = []
        for i, p in enumerate(pedidos or [pedido]):
            arquivos.append(os.path.join(d, f"pedido{i}.fragment"))
            with open(arquivos[-1], "w") as f:
                f.write(p + "\n")
        cmd = [sys.executable, SCRIPT, "--fonte", fonte, "--final", cfg] + (["--arch", arch] if arch else []) + arquivos
        p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode == saida and texto in p.stdout.splitlines():
        print(f"ok: {nome}")
    else:
        falhas += 1
        print(f"FALHA: {nome}: esperado sair {saida} com a linha {texto!r}; saiu {p.returncode}:\n{p.stdout}{p.stderr}")


TODAS = "nucleo: 1 opcoes pedidas, todas presentes"
caso("presente", pedido="CONFIG_A=m", final="CONFIG_A=m", saida=0, texto=TODAS)
caso("m pedido, y final", pedido="CONFIG_A=m", final="CONFIG_A=y", saida=0, texto=TODAS)
caso("pedido y, ficou m", pedido="CONFIG_A=y", final="CONFIG_A=m", saida=1,
     texto="falta: CONFIG_A=y (pedido0.fragment:1): pedido y, ficou m")
caso("sem dependencia", pedido="CONFIG_B=m", final="", saida=1,
     texto="falta: CONFIG_B=m (pedido0.fragment:1): ficou de fora (depende de: C)")
caso("dentro de um if", pedido="CONFIG_F=y", final="", saida=1,
     texto="falta: CONFIG_F=y (pedido0.fragment:1): ficou de fora (depende de: E)")
caso("nao existe (so no texto de ajuda)", pedido="CONFIG_Z=m", final="", saida=1,
     texto="falta: CONFIG_Z=m (pedido0.fragment:1): nao existe nesta versao")
caso("desligado", pedido="# CONFIG_A is not set", final="CONFIG_A=m", saida=1,
     texto="falta: CONFIG_A=n (pedido0.fragment:1): pedido desligado, ficou ligado")
caso("desligado que nao existe mais", pedido="# CONFIG_Z is not set", final="", saida=1,
     texto="falta: CONFIG_Z=n (pedido0.fragment:1): nao existe nesta versao")
caso("so 64 bits, na de 32", pedido="CONFIG_D=y", final="", arch="i686", saida=0,
     texto="fora em 32 bits: CONFIG_D (X86_64)")
caso("so 64 bits, na de 64", pedido="CONFIG_D=y", final="", saida=1,
     texto="falta: CONFIG_D=y (pedido0.fragment:1): ficou de fora (depende de: X86_64)")
caso("arquivo de depois manda", pedidos=["CONFIG_A=y", "CONFIG_A=m"], final="CONFIG_A=m", saida=0, texto=TODAS)
# AMDTEE so nao liga na de 32 porque a dependencia dela (CRYPTO_DEV_SP_PSP) e de 64 bits: excecao em SEM_32, com motivo
caso("excecao de 32 bits com motivo (SEM_32)", pedido="CONFIG_AMDTEE=m", final="", arch="i686", saida=0,
     texto="fora em 32 bits: CONFIG_AMDTEE (depende de CRYPTO_DEV_SP_PSP, que so existe em 64 bits)")
caso("excecao de 32 bits nao vale na de 64", pedido="CONFIG_AMDTEE=m", final="", saida=1,
     texto="falta: CONFIG_AMDTEE=m (pedido0.fragment:1): ficou de fora (depende de: CRYPTO_DEV_SP_PSP)")
# pc_igual: no PC, a opcao que so existe no arch/arm64 continua sem existir
caso("pc_igual: no PC, opcao so do arch/arm64 nao existe", pedido="# CONFIG_SO_ARM is not set", final="", saida=1,
     texto="falta: CONFIG_SO_ARM=n (pedido0.fragment:1): nao existe nesta versao")
caso("arm64_acha: opcao so do arch/arm64 existe com --arch arm64", pedido="# CONFIG_SO_ARM is not set", final="",
     arch="arm64", saida=0, texto=TODAS)
caso("arm64_x86_falta: opcao so do arch/x86 falta com --arch arm64", pedido="CONFIG_SO_X86=y", final="",
     arch="arm64", saida=1, texto="falta: CONFIG_SO_X86=y (pedido0.fragment:1): nao existe nesta versao")
caso("arm64: as regras de 32 bits nao valem (AMDTEE)", pedido="CONFIG_AMDTEE=m", final="", arch="arm64", saida=1,
     texto="falta: CONFIG_AMDTEE=m (pedido0.fragment:1): ficou de fora (depende de: CRYPTO_DEV_SP_PSP)")

print("nucleo: conferencia testada" if falhas == 0 else f"nucleo: {falhas} falha(s)")
sys.exit(1 if falhas else 0)
