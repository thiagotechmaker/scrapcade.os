#!/usr/bin/env python3
# ScrapCade OS: tira do sistema as ferramentas que so servem para compilar (o Clang e parentes, que vem com o Mesa). Os
# programas saem sempre. Cada biblioteca so sai se nenhum ELF que fica a pede (NEEDED do readelf -d), repetido ate nao
# mudar: uma biblioteca que fica pode pedir outra da lista. Imprime quanto tirou e cada biblioteca que ficou, com quem a
# pediu. Chamado pelo post-build.sh:
#   python3 tirar-ferramentas.py <pasta do sistema (TARGET_DIR)>
import glob, os, re, shutil, subprocess, sys

PROGRAMAS = ("usr/bin/diagtool", "usr/bin/llvm-spirv", "usr/bin/spirv-*", "usr/lib/clang")
BIBLIOTECAS = ("libclang-cpp.so*", "libclang.so*", "libLLVMSPIRVLib.so*", "libSPIRV-Tools-lint.so",
               "libSPIRV-Tools-reduce.so", "libSPIRV-Tools-link.so", "libSPIRV-Tools-diff.so", "libSPIRV-Tools-opt.so",
               "libLTO.so*", "libRemarks.so*")   # em usr/lib, com os atalhos


def tamanho(caminho):
    """bytes de um arquivo ou atalho (o proprio atalho), ou de tudo dentro de uma pasta"""
    if os.path.isdir(caminho) and not os.path.islink(caminho):
        return sum(os.lstat(os.path.join(r, n)).st_size for r, _, ns in os.walk(caminho) for n in ns)
    return os.lstat(caminho).st_size


def elfs(alvo):
    """todo arquivo comum do sistema (atalho nao) que comeca com a marca do ELF"""
    achados = []
    for raiz, _, nomes in os.walk(alvo):
        for n in nomes:
            c = os.path.join(raiz, n)
            if os.path.islink(c) or not os.path.isfile(c):
                continue
            try:
                with open(c, "rb") as f:
                    if f.read(4) == b"\x7fELF":
                        achados.append(c)
            except OSError:
                pass
    return sorted(achados)


def pedidas(arquivo):
    """as bibliotecas que o ELF pede (NEEDED)"""
    r = subprocess.run(["readelf", "-d", arquivo], capture_output=True, text=True, errors="replace")
    return set(re.findall(r"\(NEEDED\).*\[(.*)\]", r.stdout))


def main():
    alvo = sys.argv[1]
    tirou = 0
    for padrao in PROGRAMAS:
        for c in sorted(glob.glob(os.path.join(alvo, padrao))):
            tirou += tamanho(c)
            if os.path.isdir(c) and not os.path.islink(c):
                shutil.rmtree(c)
            else:
                os.remove(c)
    grupos = {}   # padrao -> os arquivos e atalhos dele em usr/lib
    for padrao in BIBLIOTECAS:
        achados = sorted(glob.glob(os.path.join(alvo, "usr", "lib", padrao)))
        if achados:
            grupos[padrao] = achados
    pede = {e: pedidas(e) for e in elfs(alvo)}
    sai = set(grupos)
    mudou = True
    while mudou:
        mudou = False
        dentro = {c for p in sai for c in grupos[p]}
        ficam = [e for e in pede if e not in dentro]
        for p in sorted(sai):
            nomes = {os.path.basename(c) for c in grupos[p]}
            quem = [e for e in ficam if pede[e] & nomes]
            if quem:
                nome = sorted(pede[quem[0]] & nomes)[0]
                print(f"otimizacao: ficou {nome} (pedida por {os.path.relpath(quem[0], alvo)})")
                sai.discard(p)
                mudou = True
    for p in sorted(sai):
        for c in grupos[p]:
            tirou += os.lstat(c).st_size
            os.remove(c)
    print(f"otimizacao: tirou {tirou / 1048576:.1f} MB")


if __name__ == "__main__":
    main()
