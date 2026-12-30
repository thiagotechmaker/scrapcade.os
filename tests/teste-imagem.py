#!/usr/bin/env python3
# Testa o tests/conferir-imagem.py com saidas de compilacao montadas aqui: um bzImage com o cabecalho que o nucleo x86
# usa ("HdrS" no byte 0x202 e, no 0x20E, o ponteiro do texto da versao, que fica 0x200 bytes depois do ponteiro) e um
# target com o hid2hci, a regra 97-hid2hci.rules e a marca do nucleo em lib/modules/<versao>/tos-nucleo. A imagem
# certa passa, tambem com a marca terminando em quebra de linha e com o hid2hci e a regra em usr/lib/udev. Falha,
# dizendo o que achou: sem o hid2hci, hid2hci sem permissao de rodar, sem a regra, regra sem 413c, nucleo compilado
# com outro nome, sem a marca, marca diferente, bzImage sem HdrS, ponteiro fora do arquivo e sem o bzImage.
#   python3 tests/teste-imagem.py
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True
RAIZ = Path(__file__).resolve().parent.parent
CONFERIR = RAIZ / "tests" / "conferir-imagem.py"
VERSAO = "6.18.70"
MARCA = "#9 SMP PREEMPT_DYNAMIC Mon Dec 29 10:18:50 -03 2026"
OUTRA = "#8 SMP PREEMPT_DYNAMIC Wed Dec 23 10:18:50 -03 2026"
CERTO = f"{VERSAO} (scrapcade@scrapcade) {MARCA}"
OK = "imagem: hid2hci, nucleo de scrapcade@scrapcade e marca do nucleo certos"
REGRA = ('ATTR{bInterfaceClass}=="03", ATTRS{idVendor}=="413c", ATTRS{bmAttributes}=="e0", \\\n'
         '  RUN+="hid2hci --method=dell --devpath=%p", ENV{HID2HCI_SWITCH}="1"\n')
falhas = 0


def caso(nome, ok, detalhe=""):
    global falhas
    if ok:
        print(f"ok: {nome}")
    else:
        falhas += 1
        print(f"FALHA: {nome} {detalhe}")


def bzimage(texto=CERTO, hdrs=b"HdrS", ponteiro=0x300):
    """bzImage falso: zeros, a assinatura no 0x202, o ponteiro no 0x20E e o texto no ponteiro + 0x200, ate o zero."""
    dados = bytearray(0x800)
    dados[0x202:0x206] = hdrs
    struct.pack_into("<H", dados, 0x20E, ponteiro)
    t = texto.encode() + b"\0"
    dados[0x500:0x500 + len(t)] = t
    return bytes(dados)


def confere(bz=None, hid2hci="lib/udev", modo=0o755, regra=REGRA, regras="lib/udev/rules.d", marca=MARCA,
            sem_bzimage=False):
    """Monta <saida>/images/bzImage e <saida>/target num diretorio temporario e roda o conferidor nele.
    hid2hci, regra ou marca None: o arquivo nao existe."""
    with tempfile.TemporaryDirectory() as t:
        saida = Path(t)
        (saida / "images").mkdir()
        if not sem_bzimage:
            (saida / "images" / "bzImage").write_bytes(bzimage() if bz is None else bz)
        alvo = saida / "target"
        if hid2hci is not None:
            p = alvo / hid2hci / "hid2hci"
            p.parent.mkdir(parents=True)
            p.write_bytes(b"\x7fELF")
            p.chmod(modo)
        if regra is not None:
            p = alvo / regras / "97-hid2hci.rules"
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(regra)
        mods = alvo / "lib" / "modules" / VERSAO
        mods.mkdir(parents=True)
        if marca is not None:
            (mods / "tos-nucleo").write_text(marca)
        r = subprocess.run([sys.executable, str(CONFERIR), str(saida)], capture_output=True, text=True)
        return r.returncode, (r.stdout + r.stderr).strip()


rc, out = confere()
caso("imagem certa passa", rc == 0 and out == OK, f"({rc}: {out!r})")
rc, out = confere(marca=MARCA + "\n")
caso("marca com a quebra de linha no fim passa", rc == 0 and out == OK, f"({rc}: {out!r})")
rc, out = confere(hid2hci="usr/lib/udev", regras="usr/lib/udev/rules.d")
caso("hid2hci e regra em usr/lib/udev passam", rc == 0 and out == OK, f"({rc}: {out!r})")
rc, out = confere(hid2hci=None)
caso("sem o hid2hci", rc == 1 and "hid2hci" in out and out.endswith("imagem: 1 problema(s)"), f"({rc}: {out!r})")
rc, out = confere(modo=0o644)
caso("hid2hci sem permissao de rodar", rc == 1 and "hid2hci" in out, f"({rc}: {out!r})")
rc, out = confere(regra=None)
caso("sem a regra 97-hid2hci.rules", rc == 1 and "97-hid2hci.rules" in out, f"({rc}: {out!r})")
rc, out = confere(regra='ACTION=="remove", GOTO="hid2hci_end"\n')
caso("regra sem 413c", rc == 1 and "413c" in out, f"({rc}: {out!r})")
rc, out = confere(bz=bzimage(f"{VERSAO} (alguem@outro-pc) {MARCA}"))
caso("nucleo de alguem@outro-pc", rc == 1 and "scrapcade@scrapcade" in out, f"({rc}: {out!r})")
rc, out = confere(marca=None)
caso("sem o tos-nucleo", rc == 1 and "tos-nucleo" in out, f"({rc}: {out!r})")
rc, out = confere(marca=OUTRA)
caso("marca diferente", rc == 1 and ("marca" in out or "tos-nucleo" in out), f"({rc}: {out!r})")
rc, out = confere(bz=bzimage(hdrs=b"\0\0\0\0"))
caso("bzImage sem HdrS", rc == 1 and "HdrS" in out, f"({rc}: {out!r})")
rc, out = confere(bz=bzimage(ponteiro=0xFF00))
caso("ponteiro da versao fora do arquivo", rc == 1 and "bzImage" in out, f"({rc}: {out!r})")
rc, out = confere(sem_bzimage=True)
caso("sem o bzImage", rc == 1 and "bzImage" in out, f"({rc}: {out!r})")

print("imagem: conferidor testado" if falhas == 0 else f"imagem: {falhas} falha(s)")
sys.exit(1 if falhas else 0)
