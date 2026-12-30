#!/usr/bin/env python3
# ScrapCade (ARM): o Raspberry Pi so tem OpenGL ES. Para a compilacao (saida 1) se algum ELF de usr/ pede a biblioteca
# do OpenGL de PC (libGL.so, libGLX) ou a do X (libX11), e imprime cada um com o que pede. Le o NEEDED do readelf -d
# pelo elfs() e pelo pedidas() do tirar-ferramentas.py. Chamado pelo post-build.sh do ARM:
#   python3 guarda-opengl.py <pasta do sistema (TARGET_DIR)>
import importlib.util, os, re, sys

sys.dont_write_bytecode = True   # importar o tirar-ferramentas.py nao deixa __pycache__ no repositorio
COMUM = os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir, "common", "tirar-ferramentas.py")
DE_PC = re.compile(r"^(libGL\.so|libGLX|libX11)")


def tirar_ferramentas():
    spec = importlib.util.spec_from_file_location("tirar_ferramentas", COMUM)
    tf = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(tf)
    return tf


def culpados(alvo):
    """[(caminho no sistema, [bibliotecas de PC que ele pede])], dos ELF de <alvo>/usr"""
    tf = tirar_ferramentas()
    achados = []
    for e in tf.elfs(os.path.join(alvo, "usr")):
        de_pc = sorted(b for b in tf.pedidas(e) if DE_PC.match(b))
        if de_pc:
            achados.append(("/" + os.path.relpath(e, alvo).replace(os.sep, "/"), de_pc))
    return achados


def main():
    achados = culpados(sys.argv[1])
    for caminho, de_pc in achados:
        print(f"pede o OpenGL de PC ou o X: {caminho} ({', '.join(de_pc)})")
    print(f"guarda do OpenGL: {len(achados)} programa(s) pedem o OpenGL de PC ou o X" if achados
          else "guarda do OpenGL: nenhum programa pede o OpenGL de PC ou o X")
    return 1 if achados else 0


if __name__ == "__main__":
    sys.exit(main())
