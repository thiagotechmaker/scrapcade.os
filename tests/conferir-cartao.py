#!/usr/bin/env python3
"""O cartão do Raspberry segue a decisão 5 do desenho da versão ARM?

    python3 tests/conferir-cartao.py <sdcard.img>

Sai com 0 e imprime "cartão ok"; se não, sai com 1 e diz o que falta. A tabela MBR e o tipo da FAT são lidos direto
do arquivo; o rótulo e os arquivos, com o mdir e o mtype do mtools na partição que começa em 1 MiB (@@1048576). O
mtools vem do PATH (o post-image do Buildroot tem o do host) ou da pasta host/bin da saída, ao lado de images/.

O cartão recém-gravado:
    SCRAPCADE (FAT32, 2 GiB, tabela MBR, tipo 0x0C, a partir de 1 MiB)
      config.txt                 512 bytes, os_prefix=a/, a linha initramfs e sem auto_initramfs
      start4.elf, fixup4.dat e LICENCE.broadcom
      a/                         tos.squashfs, Image, initrd.gz, as 14 descrições da placa, os 3 de overlays/,
                                 cmdline.txt com tos.pasta=a, a cópia do config.txt, tos-familia (rpi) e
                                 tos-completa ("<BUILD_ID> v<versão>", os do sistema quando a saída está ao lado)
    sem a pasta b/ e sem tryboot.txt: uma versão só, e nada para experimentar
"""
import os
import re
import shutil
import struct
import subprocess
import sys

MIB = 1048576
SETOR = 512
INICIO = MIB // SETOR                 # 2048: a partição começa em 1 MiB
SETORES = 2 * 1024 * MIB // SETOR     # 4194304: 2 GiB
DESCRICOES = [
    "bcm2711-rpi-4-a.dtb", "bcm2711-rpi-4-b.dtb", "bcm2711-rpi-400.dtb", "bcm2711-rpi-cm4-io.dtb",
    "bcm2711-rpi-cm4.dtb", "bcm2711-rpi-cm4s.dtb", "bcm2712-d-rpi-5-b.dtb", "bcm2712-rpi-5-b.dtb",
    "bcm2712-rpi-500.dtb", "bcm2712-rpi-cm5-cm4io.dtb", "bcm2712-rpi-cm5-cm5io.dtb", "bcm2712-rpi-cm5l-cm4io.dtb",
    "bcm2712-rpi-cm5l-cm5io.dtb", "bcm2712d0-rpi-5-b.dtb",
]
OVERLAYS = ["overlay_map.dtb", "vc4-kms-v3d-pi4.dtbo", "vc4-kms-v3d-pi5.dtbo"]
RAIZ = ["config.txt", "start4.elf", "fixup4.dat", "LICENCE.broadcom"]
PASTA_A = ["tos.squashfs", "Image", "initrd.gz", "cmdline.txt", "config.txt", "tos-familia", "tos-completa"]


def confere_tabela(img):
    """A tabela MBR com uma partição só (tipo 0x0C, de 1 MiB, com 2 GiB) e a FAT32 nela."""
    problemas = []
    with open(img, "rb") as f:
        mbr = f.read(SETOR)
        f.seek(MIB)
        fat = f.read(SETOR)
    if len(mbr) < SETOR or mbr[510:512] != b"\x55\xaa":
        return ["tabela: sem a assinatura do MBR"]
    usadas = []
    for i in range(4):
        e = 446 + 16 * i
        tipo = mbr[e + 4]
        inicio, setores = struct.unpack_from("<II", mbr, e + 8)
        if tipo:
            usadas.append((tipo, inicio, setores))
    if len(usadas) != 1:
        return [f"tabela: {len(usadas)} partições (esperava 1)"]
    tipo, inicio, setores = usadas[0]
    if tipo != 0x0C:
        problemas.append(f"tabela: partição do tipo 0x{tipo:02X} (esperava 0x0C)")
    if inicio != INICIO:
        problemas.append(f"tabela: a partição começa no setor {inicio} (esperava {INICIO}, 1 MiB)")
    if setores != SETORES:
        problemas.append(f"tabela: a partição tem {setores} setores (esperava {SETORES}, 2 GiB)")
    if len(fat) < SETOR or fat[82:90] != b"FAT32   " or fat[510:512] != b"\x55\xaa":
        problemas.append("partição: não é FAT32")
    return problemas


def ambiente(img):
    """O ambiente do mtools: o PATH de quem chamou, ou a pasta host/bin da saída do Buildroot ao lado de images/."""
    env = dict(os.environ, MTOOLS_SKIP_CHECK="1")
    if shutil.which("mdir", path=env.get("PATH")) is None:
        host = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(img)), "..", "host", "bin"))
        env["PATH"] = host + os.pathsep + env.get("PATH", "")
    return env


def valor(texto, nome):
    """O valor de <nome>= no os-release (com ou sem aspas); None se não tem."""
    m = re.search(rf'^{nome}="?([^"\n]*)"?$', texto, re.M)
    return m.group(1) if m else None


def confere_arquivos(img):
    """O rótulo, os arquivos da raiz e da a/, o que não pode estar lá e o conteúdo dos arquivos de texto."""
    env = ambiente(img)
    mdir = shutil.which("mdir", path=env["PATH"])
    mtype = shutil.which("mtype", path=env["PATH"])
    if not mdir or not mtype:
        return ["não achei o mdir e o mtype (mtools)"]
    alvo = f"{img}@@{MIB}"
    problemas = []

    r = subprocess.run([mdir, "-i", alvo, "::/"], env=env, capture_output=True)
    m = re.search(rb"Volume in drive .* is (.*)", r.stdout)
    rotulo = m.group(1).strip().decode(errors="replace") if m else ""
    if rotulo != "SCRAPCADE":
        problemas.append(f"rótulo: {rotulo or '(nenhum)'} (esperava SCRAPCADE)")

    r = subprocess.run([mdir, "-/", "-b", "-i", alvo, "::/"], env=env, capture_output=True)
    if r.returncode != 0:
        return problemas + ["não consegui listar os arquivos da FAT"]
    # a FAT não diferencia maiúsculas: o firmware acharia um TRYBOOT.TXT do mesmo jeito
    nomes = {l[3:].lower() for l in r.stdout.decode(errors="replace").splitlines() if l.startswith("::/")}
    esperados = RAIZ + [f"a/{n}" for n in PASTA_A + DESCRICOES] + [f"a/overlays/{n}" for n in OVERLAYS]
    for n in esperados:
        if n.lower() not in nomes:
            problemas.append(f"falta: {n}")
    if any(n == "b/" or n.startswith("b/") for n in nomes):
        problemas.append("sobra: a pasta b/ (o cartão novo tem uma versão só)")
    if "tryboot.txt" in nomes:
        problemas.append("sobra: tryboot.txt (só existe quando há uma versão para experimentar)")

    def le(nome):
        if nome.lower() not in nomes:
            return None   # a falta já foi dita
        r = subprocess.run([mtype, "-i", alvo, "::/" + nome], env=env, capture_output=True)
        if r.returncode != 0:
            problemas.append(f"não consegui ler {nome}")
            return None
        return r.stdout.decode(errors="replace")

    cfg = le("config.txt")
    if cfg is not None:
        linhas = cfg.splitlines()
        if len(cfg.encode(errors="replace")) != 512:
            problemas.append(f"config.txt: {len(cfg.encode(errors='replace'))} bytes (esperava 512)")
        pastas = [m.group(1) for m in (re.match(r"os_prefix=([ab])/\s*$", l) for l in linhas) if m]
        if pastas[:1] != ["a"]:
            problemas.append("config.txt: sem os_prefix=a/")
        if not any(re.match(r"initramfs\s+\S", l) for l in linhas):
            problemas.append("config.txt: sem a linha initramfs")
        if any(l.strip().startswith("auto_initramfs") for l in linhas):
            problemas.append("config.txt: com auto_initramfs")
        if "PASTA" in cfg:
            problemas.append("config.txt: com PASTA por trocar")
        cfg_a = le("a/config.txt")
        if cfg_a is not None and cfg_a != cfg:
            problemas.append("a/config.txt: diferente do config.txt da raiz")

    cmd = le("a/cmdline.txt")
    if cmd is not None:
        primeira = cmd.splitlines()[0] if cmd.splitlines() else ""
        if "tos.pasta=a" not in primeira.split():
            problemas.append("a/cmdline.txt: sem tos.pasta=a")
        if "PASTA" in cmd:
            problemas.append("a/cmdline.txt: com PASTA por trocar")

    fam = le("a/tos-familia")
    if fam is not None and fam.strip() != "rpi":
        problemas.append(f"a/tos-familia: {fam.strip() or '(vazio)'} (esperava rpi)")

    comp = le("a/tos-completa")
    if comp is not None:
        m = re.fullmatch(r"(\d{12}) v(\S+)\n?", comp)
        if not m:
            problemas.append(f"a/tos-completa: {comp.strip() or '(vazio)'} (esperava \"<BUILD_ID> v<versão>\")")
        else:
            osr = os.path.join(os.path.dirname(os.path.abspath(img)), "..", "target", "etc", "os-release")
            if os.path.isfile(osr):
                with open(osr, encoding="utf-8", errors="replace") as f:
                    texto = f.read()
                build, versao = valor(texto, "BUILD_ID"), valor(texto, "VERSION")
                if build is not None and build != m.group(1):
                    problemas.append(f"a/tos-completa: BUILD_ID {m.group(1)} (o do sistema é {build})")
                if versao is not None and versao != m.group(2):
                    problemas.append(f"a/tos-completa: versão {m.group(2)} (a do sistema é {versao})")
    return problemas


def confere(img):
    if not os.path.isfile(img):
        return [f"não achei {img}"]
    problemas = confere_tabela(img)
    if problemas:
        return problemas   # sem a tabela e a FAT certas, o mtools não tem o que ler
    return confere_arquivos(img)


def main(argv):
    if len(argv) != 2:
        print("uso: conferir-cartao.py <sdcard.img>", file=sys.stderr)
        return 2
    problemas = confere(argv[1])
    for p in problemas:
        print(f"cartão: {p}")
    if problemas:
        return 1
    print("cartão ok")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
