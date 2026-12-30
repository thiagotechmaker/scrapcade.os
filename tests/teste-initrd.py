#!/usr/bin/env python3
# Testa o tests/conferir-initrd.py com initrds montados aqui, no formato que o nucleo le: na frente, um cpio newc sem
# compressao com o microcodigo; depois, o cpio com gzip. O certo passa e conta os modelos. Falha, dizendo o que achou:
# sem o microcodigo (como o initrd de antes), com modelo de servidor (no cabecalho ou so na tabela estendida), com nome
# que o nucleo nao acha, com correcao Intel cortada ou de soma errada, com o AMD vazio, sem DMA ou cortado, sem o
# atualizacao.sh e sem as licencas. Na versao de 32 bits (--arch i686), so o microcodigo ate 2015 (Intel da familia
# 0f e da 06 abaixo do modelo 4e, tambem na tabela estendida; AMD ate a familia 16h); na de 64 (o padrao), falha sem o
# de 2015 em diante. Confere tambem o formato de external/board/x86_64/microcodigo-fora.txt.
#   python3 tests/teste-initrd.py
import gzip
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True
RAIZ = Path(__file__).resolve().parent.parent
CONFERIR = RAIZ / "tests" / "conferir-initrd.py"
LISTA = RAIZ / "external" / "board" / "x86_64" / "microcodigo-fora.txt"
falhas = 0


def caso(nome, ok, detalhe=""):
    global falhas
    if ok:
        print(f"ok: {nome}")
    else:
        falhas += 1
        print(f"FALHA: {nome} {detalhe}")


def cpio(entradas):
    """cpio newc como o GNU cpio grava: cabecalho de 110 bytes, nome e dados alinhados em 4, TRAILER!!! e zeros ate 512."""
    out = bytearray()
    for i, (nome, modo, dados) in enumerate(list(entradas) + [("TRAILER!!!", 0, b"")]):
        n = nome.encode() + b"\0"
        campos = (i + 1, modo, 0, 0, 1, 0, len(dados), 0, 0, 0, 0, len(n), 0)
        out += b"070701" + b"".join(b"%08X" % c for c in campos) + n
        out += bytes(-len(out) % 4) + dados
        out += bytes(-len(out) % 4)
    return bytes(out + bytes(-len(out) % 512))


def assinatura(fms):
    """'06-8e-0a' -> assinatura do CPUID: familia base nos bits 8-11 (0f mais a estendida, nos bits 20-27, acima de 0f),
    modelo nos bits 4-7 e o estendido nos bits 16-19, passo nos bits 0-3."""
    f, m, s = (int(x, 16) for x in fms.split("-"))
    base, ext = (0xF, f - 0xF) if f >= 0xF else (f, 0)
    return (ext << 20) | ((m >> 4) << 16) | (base << 8) | ((m & 0xF) << 4) | s


def intel(fms, ext=(), zero=False):
    """Uma correcao Intel: cabecalho de 48 bytes, os dados e, com ext, a tabela estendida; a soma do cabecalho e dos
    dados fecha em zero. zero=True grava 0 nos dois tamanhos (0 quer dizer 2000 bytes de dados e 2048 no total)."""
    dados = bytes(range(256)) * (7 if zero else 3) + bytes(208)   # 2000 ou 976 bytes
    tabela = b""
    if ext:
        tabela = struct.pack("<II", len(ext), 0) + bytes(12) + b"".join(struct.pack("<III", assinatura(e), 1, 0) for e in ext)
    tdados, total = (0, 0) if zero else (len(dados), 48 + len(dados) + len(tabela))
    corpo = bytearray(struct.pack("<9I", 1, 0x11, 0x05122026, assinatura(fms), 0, 1, 1, tdados, total) + bytes(12) + dados)
    soma = sum(struct.unpack(f"<{len(corpo) // 4}I", corpo)) & 0xFFFFFFFF
    struct.pack_into("<I", corpo, 16, -soma & 0xFFFFFFFF)
    return bytes(corpo) + tabela


def amd(familias=(0x15, 0x17)):
    """Um conteiner do AMD por familia, um atras do outro: DMA\\0, a tabela de equivalencia (tipo 0: uma entrada com a
    assinatura da familia e a entrada zero, que fecha a tabela) e uma correcao (tipo 1)."""
    out = b""
    for fam in familias:
        tabela = struct.pack("<IIIHH", assinatura(f"{fam:02x}-01-00"), 0, 0, 0x1000 + fam, 0) + bytes(16)
        out += b"DMA\0" + struct.pack("<II", 0, len(tabela)) + tabela + struct.pack("<II", 1, 32) + bytes(range(32))
    return out


PASTAS = [("kernel", 0o40755, b""), ("kernel/x86", 0o40755, b""), ("kernel/x86/microcode", 0o40755, b"")]
INTEL_CERTO = intel("06-8e-0a") + intel("0f-04-0a", zero=True) + intel("06-9e-0a", ext=("06-9e-0b",))


def initrd(gi=INTEL_CERTO, ai=None, prefixo="", interno=("init", "atualizacao.sh"), so_gzip=False):
    """O microcodigo (GenuineIntel.bin gi e AuthenticAMD.bin ai) num cpio sem compressao, e o cpio com gzip depois."""
    resto = gzip.compress(cpio([("bin", 0o40755, b"")] + [(n, 0o100755, b"#!/bin/sh\n") for n in interno]))
    if so_gzip:
        return resto
    uc = cpio([(prefixo + n, m, d) for n, m, d in PASTAS] +
              [(prefixo + "kernel/x86/microcode/GenuineIntel.bin", 0o100644, gi),
               (prefixo + "kernel/x86/microcode/AuthenticAMD.bin", 0o100644, amd() if ai is None else ai)])
    return uc + resto


FORA = "06-2e  # Nehalem-EX: so servidor\n06-ad  # Granite Rapids: so servidor\n"
LICENCAS = ("usr/share/licenses/intel-microcode/license", "usr/share/licenses/linux-firmware/LICENSE.amd-ucode")


def confere(dados, alvo=None, arch=None):
    """Roda o conferir-initrd.py num initrd.gz com esses bytes; com alvo, cria essas licencas e passa --alvo; com arch,
    passa --arch."""
    with tempfile.TemporaryDirectory() as d:
        Path(d, "initrd.gz").write_bytes(dados)
        Path(d, "fora.txt").write_text(FORA)
        cmd = [sys.executable, str(CONFERIR), str(Path(d, "initrd.gz")), "--fora", str(Path(d, "fora.txt"))]
        if alvo is not None:
            a = Path(d, "alvo")
            a.mkdir()
            for lic in alvo:
                (a / lic).parent.mkdir(parents=True, exist_ok=True)
                (a / lic).write_text("licenca\n")
            cmd += ["--alvo", str(a)]
        if arch is not None:
            cmd += ["--arch", arch]
        r = subprocess.run(cmd, capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


OK = "initrd: microcodigo intel (3 modelos) e amd, sem servidor; init e atualizacao.sh presentes\n"
rc, out = confere(initrd())
caso("o initrd certo passa e conta os modelos (tabela estendida, tamanhos 0 e familia 0f)", rc == 0 and out == OK,
     f"({rc}: {out!r})")
rc, out = confere(initrd(so_gzip=True))
caso("so o cpio com gzip, como o initrd de antes: falta o microcodigo",
     rc == 1 and "falta: kernel/x86/microcode/GenuineIntel.bin" in out and "falta: kernel/x86/microcode/AuthenticAMD.bin" in out,
     f"({rc}: {out!r})")
rc, out = confere(initrd(gi=intel("06-8e-0a") + intel("06-ad-01")))
caso("modelo de servidor no cabecalho da correcao", rc == 1 and "06-ad-01" in out, f"({rc}: {out!r})")
rc, out = confere(initrd(gi=intel("06-8e-0a", ext=("06-2e-06",))))
caso("modelo de servidor so na tabela estendida", rc == 1 and "06-2e-06" in out, f"({rc}: {out!r})")
rc, out = confere(initrd(prefixo="./"))
caso("nome com ./ na frente, que o nucleo nao acha", rc == 1 and "falta: kernel/x86/microcode/GenuineIntel.bin" in out,
     f"({rc}: {out!r})")
UMA = intel("06-8e-0a")
rc, out = confere(initrd(gi=UMA[:-4]))
caso("correcao Intel cortada", rc == 1 and "GenuineIntel.bin" in out, f"({rc}: {out!r})")
estragada = bytearray(UMA)
estragada[100] ^= 1
rc, out = confere(initrd(gi=bytes(estragada)))
caso("correcao Intel com a soma errada", rc == 1 and "soma" in out, f"({rc}: {out!r})")
rc, out = confere(initrd(ai=b""))
caso("AuthenticAMD.bin vazio", rc == 1 and "AuthenticAMD.bin" in out, f"({rc}: {out!r})")
rc, out = confere(initrd(ai=b"XYZ\0" + amd()[4:]))
caso("AuthenticAMD.bin sem DMA na frente", rc == 1 and "AuthenticAMD.bin" in out, f"({rc}: {out!r})")
rc, out = confere(initrd(ai=amd()[:-10]))
caso("AuthenticAMD.bin cortado", rc == 1 and "AuthenticAMD.bin" in out, f"({rc}: {out!r})")
rc, out = confere(initrd(interno=("init",)))
caso("sem o atualizacao.sh no cpio com gzip", rc == 1 and "atualizacao.sh" in out, f"({rc}: {out!r})")
rc, out = confere(initrd(), alvo=LICENCAS)
caso("com --alvo e as duas licencas no sistema", rc == 0 and out == OK, f"({rc}: {out!r})")
rc, out = confere(initrd(), alvo=LICENCAS[:1])
caso("com --alvo e sem a licenca da AMD", rc == 1 and "LICENSE.amd-ucode" in out, f"({rc}: {out!r})")

OK32 = "initrd: microcodigo intel (3 modelos) e amd ate 2015, sem servidor; init e atualizacao.sh presentes\n"
INTEL_32 = intel("06-1c-02") + intel("0f-04-0a", zero=True) + intel("06-4d-08")
AMD_32 = amd((0x10, 0x15, 0x16))
rc, out = confere(initrd(gi=INTEL_32, ai=AMD_32), arch="i686")
caso("32 bits certo: so o microcodigo ate 2015, e conta os modelos", rc == 0 and out == OK32, f"({rc}: {out!r})")
rc, out = confere(initrd(gi=INTEL_32 + intel("06-4e-03"), ai=AMD_32), arch="i686")
caso("32 bits com o 06-4e: novo demais",
     rc == 1 and "microcodigo novo demais para a versao de 32 bits: 06-4e (06-4e-03)" in out, f"({rc}: {out!r})")
rc, out = confere(initrd(gi=INTEL_32 + intel("06-3c-03", ext=("06-8e-0a",)), ai=AMD_32), arch="i686")
caso("32 bits com o 06-8e so na tabela estendida", rc == 1 and "06-8e" in out and "06-3c" not in out,
     f"({rc}: {out!r})")
rc, out = confere(initrd(gi=INTEL_32 + intel("13-01-00"), ai=AMD_32), arch="i686")
caso("32 bits com a familia 13 da Intel", rc == 1 and "13-01" in out, f"({rc}: {out!r})")
rc, out = confere(initrd(gi=INTEL_32, ai=amd((0x10, 0x15, 0x16, 0x17))), arch="i686")
caso("32 bits com o AMD 17h",
     rc == 1 and "microcodigo AMD novo demais para a versao de 32 bits: familia 17h" in out and "16h" not in out,
     f"({rc}: {out!r})")
rc, out = confere(initrd(gi=intel("06-1c-02") + intel("0f-04-0a", zero=True)))
caso("64 bits sem a Intel de 2015 em diante", rc == 1 and "falta o microcodigo Intel de 2015 em diante" in out,
     f"({rc}: {out!r})")
rc, out = confere(initrd(ai=amd((0x15,))))
caso("64 bits sem o AMD de 2017 em diante", rc == 1 and "falta o microcodigo AMD de 2017 em diante" in out,
     f"({rc}: {out!r})")

linhas = ([l for l in LISTA.read_text(encoding="utf-8").splitlines() if l.strip() and not l.startswith("#")]
          if LISTA.is_file() else [])
ruins = [l for l in linhas if not re.fullmatch(r"[0-9a-f]{2}-[0-9a-f]{2}  # [^:#]+: .+", l)]
modelos = [l[:5] for l in linhas]
caso("a lista de fora: um modelo por linha, com nome e motivo, sem repetir",
     bool(linhas) and not ruins and len(set(modelos)) == len(modelos), f"({ruins or modelos or 'sem a lista'})")

print("initrd: conferencia testada" if falhas == 0 else f"initrd: {falhas} falha(s)")
sys.exit(1 if falhas else 0)
