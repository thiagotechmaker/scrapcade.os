#!/usr/bin/env python3
# Confere a pasta de firmware de uma construcao (a saida do Buildroot):
# - todo arquivo e atalho de target/lib/firmware esta no WHENCE (o atalho com o mesmo alvo), ou e de outro pacote;
# - /usr/share/licenses/linux-firmware tem o WHENCE do pacote e cada licenca citada nas secoes do que foi para a imagem;
# - nada casa com as linhas - da firmware-lista.txt (nem com as -32, na de 32 bits, nem com as -arm, no ARM).
#   python3 tests/conferir-firmware.py <saida> [--arch i686|arm64] [--lista <firmware-lista.txt>]
import argparse, importlib.util, os, sys
from pathlib import Path

sys.dont_write_bytecode = True   # importar o escolher-firmware.py nao deixa __pycache__ no repositorio
BOARD = Path(__file__).resolve().parent.parent / "external" / "board" / "common"


def escolher_firmware():
    spec = importlib.util.spec_from_file_location("escolher_firmware", BOARD / "escolher-firmware.py")
    ef = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(ef)
    return ef


def problemas(saida, arch, lista):
    ef = escolher_firmware()
    saida = Path(saida)
    fw = saida / "target" / "lib" / "firmware"
    lic = saida / "target" / "usr" / "share" / "licenses" / "linux-firmware"
    arvores = sorted(p for p in (saida / "build").glob("linux-firmware-*") if (p / "WHENCE").is_file())
    if not arvores:
        return [f"sem o linux-firmware extraido em {saida / 'build'}"]
    arvore = arvores[-1]   # a versao mais nova, como o post-build.sh
    if not (lic / "WHENCE").is_file():
        return [f"sem {lic / 'WHENCE'}"]
    achados = []
    if (lic / "WHENCE").read_bytes() != (arvore / "WHENCE").read_bytes():
        achados.append("o WHENCE da imagem nao e o do pacote")
    wh = ef.le_whence(arvore)
    donos = ef.le_donos(saida / "build" / "packages-file-list.txt")
    de_outros = {c for c, pacotes in donos.items() if pacotes - {"linux-firmware"}}
    tira = [(s, p) for s, p in ef.le_lista(Path(lista).read_text(encoding="utf-8").splitlines())
            if ef.tira_em(s, arch)]
    secoes = set()
    for raiz, pastas, arquivos in os.walk(fw):
        for nome in sorted(arquivos + pastas):
            p = os.path.join(raiz, nome)
            if nome in pastas and not os.path.islink(p):
                continue   # pasta de verdade: conta o que esta dentro
            rel = os.path.relpath(p, fw).replace(os.sep, "/")
            if rel in de_outros:
                continue
            if os.path.islink(p):
                if wh.atalhos.get(rel) != os.readlink(p):
                    achados.append(f"atalho que o WHENCE nao cita: {rel} -> {os.readlink(p)}")
            elif rel not in wh.arquivos:
                achados.append(f"fora do WHENCE: {rel}")
            achados += [f"a lista tira ({s} {padrao}): {rel}" for s, padrao in tira if ef.casa(padrao, rel)]
            secoes |= wh.secao.get(rel, set())
    for i in sorted(secoes):
        citadas, faltam = ef.licencas_do_paragrafo(wh.paragrafos[i], arvore, wh)
        achados += [f"licenca citada que o pacote nao tem: {t}" for t in sorted(faltam)]
        achados += [f"licenca que falta na imagem: {t}" for t in sorted(citadas) if not (lic / t).is_file()]
    return list(dict.fromkeys(achados))


def main(argv=None):
    a = argparse.ArgumentParser(description="Confere a pasta de firmware de uma construcao do ScrapCade OS.")
    a.add_argument("saida", help="pasta de saida do Buildroot (output/x86_64, output/i686 ou output/arm64)")
    a.add_argument("--arch", choices=("x86_64", "i686", "arm64"), default="x86_64")
    a.add_argument("--lista", default=str(BOARD / "firmware-lista.txt"), help="firmware-lista.txt")
    args = a.parse_args(argv)
    achados = problemas(args.saida, args.arch, args.lista)
    for linha in achados[:40]:
        print(linha)
    if len(achados) > 40:
        print(f"... e mais {len(achados) - 40}")
    print(f"firmware: {len(achados)} problema(s)" if achados else "firmware: nenhum fora da lista, licencas presentes")
    return 1 if achados else 0


if __name__ == "__main__":
    sys.exit(main())
