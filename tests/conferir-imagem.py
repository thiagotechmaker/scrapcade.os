#!/usr/bin/env python3
"""Confere na saida de uma compilacao (output/x86_64 ou output/i686) o que so existe depois de compilar:
- o hid2hci do BlueZ em lib/udev (ou usr/lib/udev), com permissao de rodar, e a regra 97-hid2hci.rules no rules.d
  de la, citando 413c (os Bluetooth da Dell que ligam como teclado e mouse);
- o texto da versao no cabecalho do bzImage ("HdrS" no byte 0x202; no 0x20E, o ponteiro de 2 bytes para o texto, que
  fica 0x200 bytes depois do ponteiro), na forma "<versao> (<quem>@<pc>) <marca>": o nucleo compilado como
  scrapcade@scrapcade;
- a marca do nucleo no sistema, target/lib/modules/<versao>/tos-nucleo, igual a <marca>: no boot, o par nucleo e
  sistema e conferido por ela.
Uso: conferir-imagem.py <saida>"""
import argparse
import re
import struct
import sys
from pathlib import Path

QUEM = "scrapcade@scrapcade"
UDEV = ("lib/udev", "usr/lib/udev")


def versao_bzimage(dados: bytes) -> str:
    """O texto do campo kernel_version do cabecalho do bzImage, ate o byte zero."""
    if len(dados) < 0x210 or dados[0x202:0x206] != b"HdrS":
        raise ValueError("sem a assinatura HdrS no byte 0x202: nao e um bzImage")
    (ponteiro,) = struct.unpack_from("<H", dados, 0x20E)
    inicio = ponteiro + 0x200
    fim = dados.find(b"\0", inicio)
    if inicio >= len(dados) or fim < 0:
        raise ValueError(f"o ponteiro do texto da versao (0x{ponteiro:x}) passa do fim do arquivo")
    return dados[inicio:fim].decode("utf-8", "replace")


def primeiro(alvo: Path, nome: str):
    """O primeiro <alvo>/<pasta do udev>/<nome> que existe, ou None."""
    return next((alvo / d / nome for d in UDEV if (alvo / d / nome).is_file()), None)


def problemas(saida: Path) -> list[str]:
    saida = Path(saida)
    alvo = saida / "target"
    achados = []
    hid2hci = primeiro(alvo, "hid2hci")
    if hid2hci is None:
        achados.append("falta o hid2hci do BlueZ em target/lib/udev (BR2_PACKAGE_BLUEZ5_UTILS_TOOLS_HID2HCI)")
    elif not hid2hci.stat().st_mode & 0o111:
        achados.append(f"o hid2hci nao tem permissao de rodar: {hid2hci.relative_to(saida)}")
    regra = primeiro(alvo, "rules.d/97-hid2hci.rules")
    if regra is None:
        achados.append("falta a regra 97-hid2hci.rules em target/lib/udev/rules.d")
    elif "413c" not in regra.read_text(encoding="utf-8", errors="replace"):
        achados.append(f"a regra 97-hid2hci.rules nao cita 413c, os Bluetooth da Dell: {regra.relative_to(saida)}")
    bz = saida / "images" / "bzImage"
    if not bz.is_file():
        return achados + ["falta o bzImage: images/bzImage"]
    try:
        texto = versao_bzimage(bz.read_bytes())
    except ValueError as e:
        return achados + [f"bzImage: {e}"]
    m = re.fullmatch(r"(\S+) \(([^()]*)\) (.+)", texto)
    if not m:
        return achados + [f"o texto da versao do bzImage nao tem a forma '<versao> (<quem>@<pc>) <marca>': {texto!r}"]
    versao, quem, marca = m.groups()
    if quem != QUEM:
        achados.append(f"nucleo compilado como {quem}, e nao como {QUEM}")
    arq = alvo / "lib" / "modules" / versao / "tos-nucleo"
    if not arq.is_file():
        achados.append(f"falta a marca do nucleo no sistema: target/lib/modules/{versao}/tos-nucleo")
    else:
        no_sistema = arq.read_text(encoding="utf-8", errors="replace").rstrip("\n")
        if no_sistema != marca:
            achados.append(f"marca do nucleo diferente: o bzImage tem {marca!r} e o tos-nucleo tem {no_sistema!r}")
    return achados


def main():
    ap = argparse.ArgumentParser(description="Confere o hid2hci, o nome e a marca do nucleo na saida da compilacao")
    ap.add_argument("saida", help="a pasta da compilacao: output/x86_64 ou output/i686")
    a = ap.parse_args()
    achados = problemas(Path(a.saida))
    if achados:
        for x in achados:
            print(x)
        print(f"imagem: {len(achados)} problema(s)")
        return 1
    print("imagem: hid2hci, nucleo de scrapcade@scrapcade e marca do nucleo certos")
    return 0


if __name__ == "__main__":
    sys.exit(main())
