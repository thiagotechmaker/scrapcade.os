#!/usr/bin/env python3
# Confere o external/board/arm64/guarda-opengl.py: num sistema falso, um programa de usr/ que pede a libGL.so.1, a
# libGLX ou a libX11 para a compilacao do ARM, com o nome dele na saida; o que pede so o OpenGL ES e o EGL passa. As
# bibliotecas falsas sao compiladas aqui com o gcc da maquina (so o nome delas importa).
#   python3 tests/teste-guarda-opengl.py
import os, subprocess, sys, tempfile
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
SCRIPT = RAIZ / "external" / "board" / "arm64" / "guarda-opengl.py"
falhas = 0


def caso(nome, ok, detalhe=""):
    global falhas
    if ok:
        print(f"ok: {nome}")
    else:
        falhas += 1
        print(f"FALHA: {nome} {detalhe}")


def gcc(*args):
    subprocess.run(["gcc", *args], check=True, capture_output=True)


def programa(base, alvo, destino, *bibliotecas):
    """Um executavel em <alvo>/<destino> que pede as bibliotecas (pelo nome, como no NEEDED do readelf). O main.c e as
    bibliotecas falsas ficam em <base>."""
    (alvo / destino).parent.mkdir(parents=True, exist_ok=True)
    gcc("-o", str(alvo / destino), str(base / "main.c"), "-L", str(base / "libs"), "-Wl,--no-as-needed",
        *[f"-l:{b}" for b in bibliotecas])


def guarda(alvo):
    r = subprocess.run([sys.executable, str(SCRIPT), str(alvo)], capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


with tempfile.TemporaryDirectory() as t:
    d = Path(t)
    (d / "libs").mkdir()
    (d / "vazio.c").write_text("int vazio(void) { return 0; }\n")
    (d / "main.c").write_text("int main(void) { return 0; }\n")
    for nome in ("libGL.so.1", "libGLX.so.0", "libX11.so.6", "libGLESv2.so.2", "libEGL.so.1"):
        gcc("-shared", "-fPIC", f"-Wl,-soname,{nome}", "-o", str(d / "libs" / nome), str(d / "vazio.c"))

    limpo = d / "limpo"
    programa(d, limpo, "usr/bin/menu", "libGLESv2.so.2", "libEGL.so.1")
    (limpo / "usr/share/tos").mkdir(parents=True)
    (limpo / "usr/share/tos/texto.txt").write_text("nao e ELF\n")
    programa(d, limpo, "lib/fora-de-usr", "libGL.so.1")   # so usr/ conta
    rc, saida = guarda(limpo)
    caso("so OpenGL ES e EGL: passa", rc == 0 and "fora-de-usr" not in saida, f"(saida {rc}: {saida[-300:]!r})")

    for biblioteca in ("libGL.so.1", "libGLX.so.0", "libX11.so.6"):
        alvo = d / ("com-" + biblioteca)
        programa(d, alvo, "usr/bin/menu", "libGLESv2.so.2")
        programa(d, alvo, "usr/lib/libretro/culpado_libretro.so", biblioteca)
        rc, saida = guarda(alvo)
        caso(f"{biblioteca}: para a compilacao e diz quem pede", rc == 1
             and "/usr/lib/libretro/culpado_libretro.so" in saida and biblioteca in saida and "usr/bin/menu" not in saida,
             f"(saida {rc}: {saida[-300:]!r})")

print("guarda do OpenGL: testada" if falhas == 0 else f"guarda do OpenGL: {falhas} falha(s)")
sys.exit(1 if falhas else 0)
