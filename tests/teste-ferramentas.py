#!/usr/bin/env python3
# A retirada das ferramentas de compilar (external/board/x86_64/tirar-ferramentas.py, chamado pelo post-build.sh) numa
# pasta de sistema falsa, sem QEMU, no PC que compila e no CI: python3 tests/teste-ferramentas.py
# Os ELF falsos comecam com a marca do ELF e dizem o que pedem, uma linha "NEEDED <biblioteca>" cada; um readelf falso
# no comeco do PATH imprime essas linhas como o readelf -d.
import os, subprocess, sys, tempfile

AQUI = os.path.dirname(os.path.abspath(__file__))
TIRAR = os.path.join(AQUI, "..", "external", "board", "x86_64", "tirar-ferramentas.py")
MIB = 1048576
falhas = 0


def caso(nome, certo, detalhe=""):
    global falhas
    print(("ok: " if certo else "FALHA: ") + nome + ("" if certo else f" {detalhe}"))
    falhas += 0 if certo else 1


def elf(alvo, caminho, *pede, tamanho=0):
    """ELF falso em alvo/caminho que pede as bibliotecas dadas; com tamanho, o arquivo cresce ate la (esparso)"""
    c = os.path.join(alvo, caminho)
    os.makedirs(os.path.dirname(c), exist_ok=True)
    with open(c, "wb") as f:
        f.write(b"\x7fELF\n" + "".join(f"NEEDED {p}\n" for p in pede).encode())
        if tamanho:
            f.truncate(tamanho)


def atalho(alvo, caminho, destino):
    os.symlink(destino, os.path.join(alvo, caminho))


def texto(alvo, caminho):
    c = os.path.join(alvo, caminho)
    os.makedirs(os.path.dirname(c), exist_ok=True)
    with open(c, "w") as f:
        f.write("x" * 100 + "\n")


def tamanho(alvo, caminhos):
    """bytes de cada caminho (atalho pelo proprio tamanho, pasta pelo que tem dentro)"""
    total = 0
    for c in caminhos:
        c = os.path.join(alvo, c)
        if os.path.isdir(c) and not os.path.islink(c):
            total += sum(os.lstat(os.path.join(r, n)).st_size for r, _, ns in os.walk(c) for n in ns)
        else:
            total += os.lstat(c).st_size
    return total


def roda(alvo, falso):
    r = subprocess.run([sys.executable, "-B", TIRAR, alvo], capture_output=True, text=True,
                       env=dict(os.environ, PATH=falso + os.pathsep + os.environ.get("PATH", "")))
    return r.returncode, r.stdout + r.stderr


SAEM = ["usr/bin/diagtool", "usr/bin/llvm-spirv", "usr/bin/spirv-opt", "usr/bin/spirv-lesspipe.sh", "usr/lib/clang",
        "usr/lib/libclang-cpp.so.21.1", "usr/lib/libclang-cpp.so", "usr/lib/libclang.so.21.1.8", "usr/lib/libclang.so.21.1",
        "usr/lib/libclang.so", "usr/lib/libSPIRV-Tools-lint.so", "usr/lib/libSPIRV-Tools-diff.so", "usr/lib/libLTO.so.21.1",
        "usr/lib/libLTO.so"]
FICAM = ["usr/lib/libSPIRV-Tools.so", "usr/lib/libvulkan_radeon.so", "usr/lib/libLLVM.so.21.1", "usr/bin/programa",
         "usr/lib/libRemarks.so.21.1", "usr/lib/libRemarks.so", "usr/lib/libmantem.so", "usr/lib/libLLVMSPIRVLib.so.21.1",
         "usr/lib/libLLVMSPIRVLib.so", "usr/lib/libSPIRV-Tools-link.so", "usr/lib/libSPIRV-Tools-opt.so"]
FICOU = ["otimizacao: ficou libRemarks.so.21.1 (pedida por usr/bin/programa)",
         "otimizacao: ficou libLLVMSPIRVLib.so.21.1 (pedida por usr/lib/libmantem.so)",
         "otimizacao: ficou libSPIRV-Tools-link.so (pedida por usr/lib/libLLVMSPIRVLib.so.21.1)",
         "otimizacao: ficou libSPIRV-Tools-opt.so (pedida por usr/lib/libSPIRV-Tools-link.so)"]

with tempfile.TemporaryDirectory() as d:
    falso = os.path.join(d, "falsos")
    os.mkdir(falso)
    with open(os.path.join(falso, "readelf"), "w") as f:
        f.write('#!/bin/sh\n[ "$1" = -d ] || exit 1\n'
                "sed -n 's/^NEEDED \\(.*\\)/ 0x0000000000000001 (NEEDED)             Shared library: [\\1]/p' \"$2\"\n")
    os.chmod(os.path.join(falso, "readelf"), 0o755)
    alvo = os.path.join(d, "alvo")
    # os programas que so servem para compilar saem sempre
    elf(alvo, "usr/bin/diagtool", "libclang-cpp.so.21.1")
    elf(alvo, "usr/bin/llvm-spirv", "libLLVMSPIRVLib.so.21.1")
    elf(alvo, "usr/bin/spirv-opt", "libSPIRV-Tools-opt.so")
    texto(alvo, "usr/bin/spirv-lesspipe.sh")
    texto(alvo, "usr/lib/clang/21/include/stddef.h")
    # o Clang: so pedido pelos programas que saem
    elf(alvo, "usr/lib/libclang-cpp.so.21.1", "libLLVM.so.21.1", tamanho=3 * MIB)
    atalho(alvo, "usr/lib/libclang-cpp.so", "libclang-cpp.so.21.1")
    elf(alvo, "usr/lib/libclang.so.21.1.8", "libclang-cpp.so.21.1", tamanho=2 * MIB)
    atalho(alvo, "usr/lib/libclang.so.21.1", "libclang.so.21.1.8")
    atalho(alvo, "usr/lib/libclang.so", "libclang.so.21.1")
    elf(alvo, "usr/lib/libLTO.so.21.1", "libLLVM.so.21.1")
    atalho(alvo, "usr/lib/libLTO.so", "libLTO.so.21.1")
    # quem fica e nao esta na lista: o Vulkan da AMD, o LLVM e a biblioteca principal do SPIRV-Tools
    elf(alvo, "usr/lib/libvulkan_radeon.so", "libLLVM.so.21.1", "libSPIRV-Tools.so")
    elf(alvo, "usr/lib/libLLVM.so.21.1")
    elf(alvo, "usr/lib/libSPIRV-Tools.so")
    # pedidas por quem fica: o libRemarks por um programa; o libLLVMSPIRVLib por uma biblioteca, e dele em diante uma
    # cadeia (o link, que pede o opt); o lint e o diff tambem pedem o opt, mas saem
    elf(alvo, "usr/bin/programa", "libRemarks.so.21.1")
    elf(alvo, "usr/lib/libRemarks.so.21.1")
    atalho(alvo, "usr/lib/libRemarks.so", "libRemarks.so.21.1")
    elf(alvo, "usr/lib/libmantem.so", "libLLVMSPIRVLib.so.21.1")
    elf(alvo, "usr/lib/libLLVMSPIRVLib.so.21.1", "libSPIRV-Tools-link.so")
    atalho(alvo, "usr/lib/libLLVMSPIRVLib.so", "libLLVMSPIRVLib.so.21.1")
    elf(alvo, "usr/lib/libSPIRV-Tools-link.so", "libSPIRV-Tools-opt.so")
    elf(alvo, "usr/lib/libSPIRV-Tools-opt.so", "libSPIRV-Tools.so")
    elf(alvo, "usr/lib/libSPIRV-Tools-lint.so", "libSPIRV-Tools-opt.so")
    elf(alvo, "usr/lib/libSPIRV-Tools-diff.so", "libSPIRV-Tools-opt.so")
    esperado = f"otimizacao: tirou {tamanho(alvo, SAEM) / MIB:.1f} MB"

    volta, saida = roda(alvo, falso)
    linhas = saida.splitlines()
    caso("roda sem erro", volta == 0, f"(saiu {volta}: {saida!r})")
    restou = [c for c in SAEM if os.path.lexists(os.path.join(alvo, c))]
    caso("saem os programas de compilar e as bibliotecas que so eles pediam, com os atalhos", not restou, f"(ficaram {restou})")
    sumiu = [c for c in FICAM if not os.path.lexists(os.path.join(alvo, c))]
    caso("fica o que alguem que fica pede, seguindo a cadeia ate nao mudar", not sumiu, f"(sumiram {sumiu})")
    caso("diz cada biblioteca que ficou e quem a pediu", sorted(l for l in linhas if " ficou " in l) == sorted(FICOU),
         f"(saida: {saida!r})")
    caso("diz quanto tirou", esperado in linhas, f"(esperado {esperado!r}; saida: {saida!r})")

    volta, saida = roda(alvo, falso)
    linhas = saida.splitlines()
    caso("na segunda vez nao tira mais nada", volta == 0 and "otimizacao: tirou 0.0 MB" in linhas
         and sorted(l for l in linhas if " ficou " in l) == sorted(FICOU), f"(saiu {volta}: {saida!r})")

print("ferramentas: conferido" if falhas == 0 else f"ferramentas: {falhas} falha(s)")
sys.exit(1 if falhas else 0)
