#!/usr/bin/env python3
"""ScrapCade: poe na imagem so os firmwares que os drivers pedem, com os atalhos do WHENCE e as licencas.

Roda no post-build:
  escolher-firmware.py --alvo <TARGET_DIR> --pacote <pasta do linux-firmware> --lista <firmware-lista.txt>
                       --donos <BUILD_DIR>/packages-file-list.txt [--arch i686|arm64]
                       --relatorio <BINARIES_DIR>/firmware.txt

Pedidos: as linhas firmware= de cada modulo (.ko) e de modules.builtin.modinfo, mais os padroes + da lista.
Cada nome entra pelo proprio arquivo, por atalhos do WHENCE (Link:, de arquivo ou de pasta) ou, num <base>-<N>.ucode
que nao existe, pela versao mais nova abaixo de N (o iwlwifi tenta do N para baixo). Os padroes - (e -32 na de 32
bits, -arm no ARM) tiram o nome, e ele nao conta como falta. So vai o que o WHENCE cita, com as licencas citadas na
secao de cada arquivo. No fim, lib/firmware tem so o escolhido e o que outros pacotes puseram ali.
Pedido com curinga (* ou ?) vale como padrao. Pedido que falta conta como atendido quando outra versao da mesma peca
(o mesmo nome com outro -<numero>) foi escolhida, e no iwlwifi quando outro passo do mesmo chip, com o mesmo radio,
foi escolhido.
"""
import argparse
import functools
import os
import posixpath
import re
import shutil
import struct
import sys
from dataclasses import dataclass, field
from pathlib import Path


class NaoDistribuivel(Exception):
    """Arquivo pedido que o WHENCE nao cita, ou licenca citada que a arvore nao tem: nao pode ir na imagem."""


@dataclass
class Escolha:
    arquivos: set = field(default_factory=set)   # caminhos relativos dos arquivos de verdade
    atalhos: dict = field(default_factory=dict)  # atalho -> alvo, como o WHENCE escreve (relativo a pasta do atalho)
    licencas: set = field(default_factory=set)   # textos de licenca citados nas secoes escolhidas (o WHENCE vai sempre)
    faltando: set = field(default_factory=set)   # nomes pedidos que a arvore nao tem
    fora: set = field(default_factory=set)       # nomes pedidos que a lista tirou
    trocados: set = field(default_factory=set)   # pedidos atendidos por outra versao ou outro passo do chip


@dataclass
class Whence:
    arquivos: set     # nomes das linhas File: e RawFile:
    atalhos: dict     # Link: atalho -> alvo
    secao: dict       # nome -> indices das secoes onde aparece
    paragrafos: list  # por secao: o paragrafo da licenca (Licence:/License: ate a linha em branco)


def tira_aspas(s):
    s = s.strip()
    return s[1:-1] if len(s) >= 2 and s[0] == s[-1] == '"' else s


def le_whence(arvore):
    arquivos, atalhos, secao, paragrafos = set(), {}, {}, [""]
    na_licenca = False
    for linha in (Path(arvore) / "WHENCE").read_text(encoding="utf-8", errors="replace").splitlines():
        if re.fullmatch(r"-{10,}\s*", linha):   # separador de secao
            paragrafos.append("")
            na_licenca = False
            continue
        i = len(paragrafos) - 1
        m = re.match(r"(File|RawFile|Link):\s*(.*)$", linha)
        if m:
            na_licenca = False
            if m.group(1) == "Link":
                nome, seta, alvo = m.group(2).partition(" -> ")
                if not seta:
                    raise ValueError(f"WHENCE: atalho sem ' -> ': {linha!r}")
                nome, alvo = tira_aspas(nome), tira_aspas(alvo)
                atalhos[nome] = alvo
            else:
                nome = tira_aspas(m.group(2))
                arquivos.add(nome)
            secao.setdefault(nome, set()).add(i)
            continue
        if re.match(r"Licen[cs]e:", linha):
            na_licenca = True
        elif not linha.strip() or re.match(r"(Driver|Version|Info|Source):", linha):
            na_licenca = False
        if na_licenca:
            paragrafos[i] += linha + "\n"
    return Whence(arquivos, atalhos, secao, paragrafos)


def le_lista(linhas):
    """Linhas da firmware-lista.txt -> [(sinal, padrao)], sinal '+', '-', '-32' ou '-arm'; '#' comeca um comentario."""
    regras = []
    for n, linha in enumerate(linhas, 1):
        linha = linha.split("#", 1)[0].strip()
        if not linha:
            continue
        partes = linha.split()
        if len(partes) != 2 or partes[0] not in ("+", "-", "-32", "-arm"):
            raise ValueError(f"lista de firmware, linha {n}: esperava '+ padrao', '- padrao', '-32 padrao' ou "
                             f"'-arm padrao': {linha!r}")
        regras.append((partes[0], partes[1]))
    return regras


def tira_em(sinal, arch):
    """A regra tira o nome nesta arquitetura? '-' em todas, '-32' so na de 32 bits, '-arm' so no ARM."""
    return sinal == "-" or (sinal == "-32" and arch == "i686") or (sinal == "-arm" and arch == "arm64")


@functools.lru_cache(maxsize=None)
def _regex(padrao):
    # padrao de shell: * e ? ficam dentro de uma pasta; ** atravessa pastas
    return re.compile(".*".join("".join("[^/]*" if c == "*" else "[^/]" if c == "?" else re.escape(c) for c in pedaco)
                                for pedaco in padrao.split("**")))


def casa(padrao, caminho):
    return _regex(padrao).fullmatch(caminho) is not None


def _escapa(caminho):
    return caminho.startswith("/") or caminho == ".." or caminho.startswith("../")


def resolve(nome, wh, arvore, limite=40):
    """Segue os atalhos do WHENCE (de arquivo ou de pasta) ate um arquivo de verdade: (arquivo ou None, passos)."""
    passos, atual = {}, nome
    for _ in range(limite):
        if _escapa(atual):
            return None, passos
        if (arvore / atual).is_file():
            return atual, passos
        partes = atual.split("/")
        for i in range(len(partes), 0, -1):
            prefixo = "/".join(partes[:i])
            if prefixo in wh.atalhos:
                passos[prefixo] = wh.atalhos[prefixo]
                atual = posixpath.normpath(posixpath.join(posixpath.dirname(prefixo), wh.atalhos[prefixo], *partes[i:]))
                break
        else:
            return None, passos
    return None, passos


def mais_nova(nome, wh, arvore):
    """Para <base>-<N>.ucode: o <base>-<M>.ucode do WHENCE com o maior M < N que existe, ou None."""
    m = re.fullmatch(r"(.+)-(\d+)\.ucode", nome)
    if not m:
        return None
    base, n = m.group(1), int(m.group(2))
    padrao = re.compile(re.escape(base) + r"-(\d+)\.ucode")
    candidatos = []
    for c in wh.arquivos | set(wh.atalhos):
        mm = padrao.fullmatch(c)
        if mm and int(mm.group(1)) < n:
            candidatos.append((int(mm.group(1)), c))
    for _, c in sorted(candidatos, reverse=True):
        if resolve(c, wh, arvore)[0]:
            return c
    return None


# iwlwifi-<familia>[-<passo>-<radio>-<passo>]-[c]<versao>.ucode; o prefixo muda com o passo do chip e do radio
IWL = re.compile(r"(iwlwifi-([^-./]+)(?:-[^/]*?)?)-(c?)(\d+)\.ucode")


def _vale(c, n, teto):
    """O iwlwifi do 6.18 tenta do teto para baixo; no esquema novo (cN) desce ate c99 e pula para 101 (iwl-drv.c)."""
    tc, tn = teto
    if tc:
        return (c and 99 <= n <= tn) or (not c and n <= 101)
    return not c and n <= tn


def variantes_iwlwifi(pedidos, nomes):
    """O modinfo do iwlwifi declara passos de amostra (a0) e nem todos os radios; a placa vendida pede o prefixo dela.
    -> para cada prefixo de uma familia pedida (nomes da raiz do WHENCE), a versao mais nova que o driver tenta, abaixo
    do teto pedido para o prefixo (ou, sem pedido, para a familia), e o .pnvm do prefixo."""
    tetos = {}
    for p in pedidos:
        m = IWL.fullmatch(p)
        if m:
            v = (bool(m.group(3)), int(m.group(4)))
            for chave in (m.group(1), "familia:" + m.group(2)):
                tetos[chave] = max(tetos.get(chave, v), v)
    melhores = {}
    for nome in nomes:
        m = IWL.fullmatch(nome)
        if not m or "familia:" + m.group(2) not in tetos:
            continue
        pre, v = m.group(1), (bool(m.group(3)), int(m.group(4)))
        if _vale(*v, tetos.get(pre, tetos["familia:" + m.group(2)])) and (pre not in melhores or v > melhores[pre][0]):
            melhores[pre] = (v, nome)
    return {nome for _, nome in melhores.values()} | {f"{pre}.pnvm" for pre in melhores if f"{pre}.pnvm" in nomes}


def _peca(nome):
    """(pasta, nome sem o -<numero> da versao, extensao): firmware-4.bin e firmware-5.bin sao a mesma peca."""
    m = re.fullmatch(r"(.*/)?([^/]*?)(?:-\d+)?(\.[^/.]+)", nome)
    return (m.group(1) or "", m.group(2), m.group(3)) if m else None


def _chip_iwl(nome):
    """(chip, radio, extensao) de um nome do iwlwifi, sem os passos e a versao: o mesmo chip com o mesmo radio."""
    m = re.fullmatch(r"iwlwifi-([^-./]+)-[a-z]\d(?:-([^-./]+)-[a-z]\d)?(?:-c?\d+)?\.(ucode|pnvm)", nome)
    return (m.group(1), m.group(2), m.group(3)) if m else None


def licencas_do_paragrafo(texto, arvore, wh):
    """Arquivos da arvore citados no paragrafo da licenca (LICENCE.x, GPL-2, wfx/LICENCE.wf200...) e os que faltam.
    A linha SPDX do WHENCE de 2026 cita o mesmo arquivo como LicenseRef-<arquivo>."""
    achadas, faltam = set(), set()
    for t in re.findall(r"[\w./+\-]+", texto):
        t = t.rstrip(".,;:")
        if t.startswith("LicenseRef-"):
            t = t[len("LicenseRef-"):]
        if not t or _escapa(t) or ".." in t.split("/"):
            continue
        if (arvore / t).is_file() and t not in wh.arquivos and t != "WHENCE":
            achadas.add(t)
        elif re.search(r"LICEN[CS]E", t):
            faltam.add(t)
    return achadas, faltam


def escolher(pedidos, arvore, lista, arch):
    """Os arquivos, atalhos e licencas para os nomes pedidos. lista: as linhas da firmware-lista.txt."""
    arvore = Path(arvore)
    wh = le_whence(arvore)
    regras = le_lista(lista)
    tira = [p for s, p in regras if tira_em(s, arch)]
    mais = [p for s, p in regras if s == "+"]

    def tirado(nome):
        return any(casa(p, nome) for p in tira)

    nomes = {n for n in wh.arquivos | set(wh.atalhos) if resolve(n, wh, arvore)[0]}   # os que existem
    curingas = {p for p in pedidos if "*" in p or "?" in p}
    simples = set(pedidos) - curingas
    por_curinga = {p: {n for n in nomes if casa(p, n)} for p in curingas}
    extras = {n for n in nomes if any(casa(p, n) for p in mais)}
    extras |= set().union(*por_curinga.values()) if por_curinga else set()
    extras |= variantes_iwlwifi(simples, {n for n in nomes if "/" not in n})
    e = Escolha()
    escolhidos, tirados = set(), set()
    for nome in sorted(simples | extras):
        if tirado(nome):
            tirados.add(nome)
            if nome in pedidos:
                e.fora.add(nome)
            continue
        arq, passos = resolve(nome, wh, arvore)
        if arq is None:
            outro = mais_nova(nome, wh, arvore)
            if outro:
                arq, passos = resolve(outro, wh, arvore)
        if arq is None:
            e.faltando.add(nome)
            continue
        if tirado(arq):
            tirados.add(nome)
            if nome in pedidos:
                e.fora.add(nome)
            continue
        if arq not in wh.arquivos:
            raise NaoDistribuivel(f"{arq} (pedido como {nome}) esta no linux-firmware, mas o WHENCE nao cita: "
                                  "sem licenca, nao pode ir na imagem")
        e.arquivos.add(arq)
        e.atalhos.update(passos)
        escolhidos.add(nome)
    for p in sorted(curingas):
        if tirado(p):
            e.fora.add(p)
        elif not por_curinga[p] & escolhidos:
            (e.fora if por_curinga[p] else e.faltando).add(p)
    for destino, base in ((e.trocados, escolhidos), (e.fora, tirados)):   # atendido por outro nome, ou tirado com ele
        pecas = {_peca(n) for n in base} - {None}
        chips = {_chip_iwl(n) for n in base} - {None}
        for n in sorted(e.faltando - curingas):
            if _peca(n) in pecas or _chip_iwl(n) in chips:
                e.faltando.discard(n)
                destino.add(n)
    secoes = set()
    for n in e.arquivos | set(e.atalhos):
        secoes |= wh.secao.get(n, set())
    for i in sorted(secoes):
        achadas, faltam = licencas_do_paragrafo(wh.paragrafos[i], arvore, wh)
        if faltam:
            donos = sorted(n for n in e.arquivos | set(e.atalhos) if i in wh.secao.get(n, ()))
            raise NaoDistribuivel(f"a licenca de {donos[0]} cita {', '.join(sorted(faltam))}, que o linux-firmware nao tem")
        e.licencas |= achadas
    return e


def firmwares_do_modulo(ko):
    """As linhas firmware= da secao .modinfo do modulo, na ordem (o que o modinfo -F firmware mostra)."""
    d = Path(ko).read_bytes()
    if d[:4] != b"\x7fELF" or d[4] not in (1, 2) or d[5] not in (1, 2):
        raise ValueError(f"{ko}: nao e um modulo ELF")
    o = "<" if d[5] == 1 else ">"
    if d[4] == 2:
        shoff, = struct.unpack_from(o + "Q", d, 0x28)
        shentsize, shnum, shstrndx = struct.unpack_from(o + "HHH", d, 0x3A)
        fmt = o + "IIQQQQIIQQ"
    else:
        shoff, = struct.unpack_from(o + "I", d, 0x20)
        shentsize, shnum, shstrndx = struct.unpack_from(o + "HHH", d, 0x2E)
        fmt = o + "10I"
    secoes = [struct.unpack_from(fmt, d, shoff + i * shentsize) for i in range(shnum)]
    nomes = d[secoes[shstrndx][4]:secoes[shstrndx][4] + secoes[shstrndx][5]]
    for s in secoes:
        if nomes[s[0]:nomes.find(b"\0", s[0])] == b".modinfo":
            return [x[9:].decode(errors="replace") for x in d[s[4]:s[4] + s[5]].split(b"\0") if x.startswith(b"firmware=")]
    return []


def firmwares_embutidos(arquivo):
    """(modulo, firmware) das linhas <modulo>.firmware=<nome> de modules.builtin.modinfo."""
    if not Path(arquivo).exists():
        return []
    saida = []
    for item in Path(arquivo).read_bytes().split(b"\0"):
        chave, igual, valor = item.decode(errors="replace").partition("=")
        modulo, ponto, campo = chave.rpartition(".")
        if igual and ponto and campo == "firmware" and valor:
            saida.append((modulo, valor))
    return saida


def pedidos_da_imagem(alvo):
    """nome do firmware -> modulos que pedem, de todos os nucleos em <alvo>/lib/modules."""
    pedidos = {}
    base = Path(alvo) / "lib/modules"
    for versao in sorted(base.iterdir()) if base.is_dir() else []:
        comprimidos = sorted(versao.rglob("*.ko.*"))
        if comprimidos:
            raise ValueError(f"modulos comprimidos ({comprimidos[0]}): o escolher-firmware.py so le .ko")
        for ko in sorted(versao.rglob("*.ko")):
            for n in firmwares_do_modulo(ko):
                pedidos.setdefault(n, set()).add(ko.name[:-3])
        for modulo, n in firmwares_embutidos(versao / "modules.builtin.modinfo"):
            pedidos.setdefault(n, set()).add(modulo)
    return pedidos


def le_donos(arquivo):
    """caminho dentro de lib/firmware -> pacotes que o puseram la (packages-file-list.txt do Buildroot)."""
    donos = {}
    for linha in Path(arquivo).read_text(encoding="utf-8", errors="replace").splitlines():
        pacote, virgula, caminho = linha.partition(",")   # o caminho pode ter virgula; o nome do pacote nao
        for prefixo in ("./lib/firmware/", "./usr/lib/firmware/"):
            if virgula and caminho.startswith(prefixo):
                donos.setdefault(caminho[len(prefixo):], set()).add(pacote)
    return donos


def instala(e, arvore, alvo, donos):
    fw = Path(alvo) / "lib/firmware"
    fw.mkdir(parents=True, exist_ok=True)
    de_outros = {c for c, pacotes in donos.items() if pacotes - {"linux-firmware"}}
    # limpeza: sai o que nao foi escolhido nem e de outro pacote (inclusive o que construcoes antigas deixaram)
    for raiz, pastas, arquivos in os.walk(fw, topdown=False):
        for nome in arquivos + pastas:
            p = os.path.join(raiz, nome)
            rel = os.path.relpath(p, fw).replace(os.sep, "/")
            if rel in de_outros:
                continue
            if os.path.islink(p):
                if e.atalhos.get(rel) != os.readlink(p):
                    os.unlink(p)
            elif os.path.isfile(p) and rel not in e.arquivos:
                os.unlink(p)
        if os.path.abspath(raiz) != os.path.abspath(fw) and not os.listdir(raiz):
            os.rmdir(raiz)
    for rel in sorted(e.arquivos):
        if rel in de_outros:   # o arquivo do outro pacote fica
            continue
        origem, destino = arvore / rel, fw / rel
        if destino.is_file() and not destino.is_symlink():
            so, sd = origem.stat(), destino.stat()
            if so.st_size == sd.st_size and so.st_mtime_ns == sd.st_mtime_ns:
                continue
            destino.unlink()
        destino.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(origem, destino)
    for rel, para in sorted(e.atalhos.items()):
        if rel in de_outros:
            continue
        p = fw / rel
        if p.is_symlink():
            if os.readlink(p) == para:
                continue
            p.unlink()
        elif p.exists():
            raise RuntimeError(f"{p} ja existe e nao e atalho (devia apontar para {para})")
        p.parent.mkdir(parents=True, exist_ok=True)
        os.symlink(para, p)
    for rel in e.atalhos:
        if not os.path.exists(fw / rel):
            raise RuntimeError(f"atalho quebrado na imagem: {rel} -> {e.atalhos[rel]}")
    lic = Path(alvo) / "usr/share/licenses/linux-firmware"
    if lic.exists():
        shutil.rmtree(lic)
    for rel in ["WHENCE"] + sorted(e.licencas):
        (lic / rel).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(arvore / rel, lic / rel)


def relatorio(e, pedidos, arvore, de_outros=0):
    total = sum((arvore / r).stat().st_size for r in e.arquivos)
    linhas = [f"escolhidos: {len(e.arquivos)} arquivos, {round(total / 1048576)} MB",
              f"atalhos: {len(e.atalhos)}", f"licencas: {len(e.licencas)} textos e o WHENCE",
              f"tirados pela lista: {len(e.fora)}", f"atendidos por outra versao ou outro passo do chip: {len(e.trocados)}",
              f"de outros pacotes: {de_outros}"]
    linhas += [f"faltando: {n} ({', '.join(sorted(pedidos.get(n, {'lista'})))})" for n in sorted(e.faltando)]
    return "\n".join(linhas) + "\n"


def main(argv=None):
    p = argparse.ArgumentParser(description="Firmwares que os drivers pedem, com os atalhos do WHENCE e as licencas.")
    p.add_argument("--alvo", required=True, help="TARGET_DIR")
    p.add_argument("--pacote", required=True, help="pasta do linux-firmware extraido")
    p.add_argument("--lista", required=True, help="firmware-lista.txt")
    p.add_argument("--donos", required=True, help="packages-file-list.txt")
    p.add_argument("--arch", choices=("x86_64", "i686", "arm64"), default="x86_64")
    p.add_argument("--relatorio", required=True, help="onde escrever o firmware.txt")
    a = p.parse_args(argv)
    arvore, alvo = Path(a.pacote), Path(a.alvo)
    donos = le_donos(a.donos)
    try:
        pedidos = pedidos_da_imagem(alvo)
        outros = {n for n in pedidos if donos.get(n, {"linux-firmware"}) - {"linux-firmware"}}   # regulatory.db...
        e = escolher(set(pedidos) - outros, arvore, Path(a.lista).read_text(encoding="utf-8").splitlines(), a.arch)
    except (NaoDistribuivel, ValueError) as erro:
        print(f"escolher-firmware: {erro}", file=sys.stderr)
        return 1
    instala(e, arvore, alvo, donos)
    texto = relatorio(e, pedidos, arvore, len(outros))
    Path(a.relatorio).write_text(texto, encoding="utf-8")
    print(texto, end="")
    return 0


if __name__ == "__main__":
    sys.exit(main())
