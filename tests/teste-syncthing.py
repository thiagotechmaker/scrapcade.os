#!/usr/bin/env python3
# Confere que o S48syncthing cadastra a pasta de saves mesmo quando quem o chamou termina antes. No boot, o tos-rcs abre
# o tty1, e o tty1 vira o terminal de controle da sessao; quando o tos-rcs termina, o nucleo manda SIGHUP ao grupo de
# processos do terminal, e o subshell que espera o Syncthing subir morria no primeiro "folders list". Aqui um terminal
# falso faz o papel do tty1, e um syncthing falso, o do Syncthing: o "config folders list" demora 1 s (o servico ainda
# subindo), anota a chamada e imprime as pastas cadastradas; o "config folders add" anota o que cadastrou.
#   python3 tests/teste-syncthing.py        (TOS_SH=<sh> escolhe o shell, por exemplo o busybox da imagem)
import os, pty, sys, tempfile, time

AQUI = os.path.dirname(os.path.abspath(__file__))
S48 = os.path.join(AQUI, "..", "external", "board", "common", "rootfs-overlay", "etc", "init.d", "S48syncthing")
SH = os.environ.get("TOS_SH", "sh")
falhas = 0


def caso(nome, ok, detalhe=""):
    global falhas
    if ok:
        print(f"ok: {nome}")
    else:
        falhas += 1
        print(f"FALHA: {nome} {detalhe}")


def le(caminho):
    try:
        with open(caminho) as f:
            return f.read()
    except FileNotFoundError:
        return ""


def roda(d, pastas=""):
    """Roda o S48syncthing start como no boot, com os caminhos dentro de d, um syncthing falso e um start-stop-daemon
    falso; pastas e o que o "config folders list" imprime. Volta quando o lider da sessao sai (o SIGHUP ja foi)."""
    falso = os.path.join(d, "bin")
    os.mkdir(falso)
    with open(S48) as f:
        script = f.read()
    for velho, novo in (("/userdata/system/configs/syncthing", os.path.join(d, "liga")),
                        ("/userdata/system/logs/syncthing.log", os.path.join(d, "logs", "syncthing.log")),
                        ("/userdata/system/syncthing", os.path.join(d, "home")),
                        ("HOME=/userdata/system", f"HOME={d}"),
                        ("/userdata/saves", os.path.join(d, "saves")),
                        ("/var/run/syncthing.pid", os.path.join(d, "syncthing.pid")),
                        ("/usr/bin/syncthing", os.path.join(falso, "syncthing"))):
        if velho not in script:
            print(f"FALHA: o S48syncthing nao tem mais {velho!r}: ajuste o teste")
            sys.exit(1)
        script = script.replace(velho, novo)
    copia = os.path.join(d, "S48syncthing")
    with open(copia, "w") as f:
        f.write(script)
    open(os.path.join(d, "liga"), "w").close()
    with open(os.path.join(d, "pastas"), "w") as f:
        f.write(pastas)
    with open(os.path.join(falso, "syncthing"), "w") as f:
        f.write('#!/bin/sh\ncase "$*" in\n'
                f'  *"config folders list"*) sleep 1; echo x >> "{d}/listou"; cat "{d}/pastas" ;;\n'
                f'  *"config folders add"*) echo "$*" >> "{d}/adicionou" ;;\n'
                'esac\nexit 0\n')
    with open(os.path.join(falso, "start-stop-daemon"), "w") as f:
        f.write("#!/bin/sh\nexit 0\n")
    for nome in ("syncthing", "start-stop-daemon"):
        os.chmod(os.path.join(falso, nome), 0o755)
    ambiente = dict(os.environ, PATH=falso + os.pathsep + os.environ.get("PATH", ""))
    pid, mestre = pty.fork()
    if pid == 0:   # lider da sessao com o terminal falso como terminal de controle, como o tos-rcs com o tty1
        os.execvpe(SH, [SH, "-c", f'{SH} "{copia}" start > "{d}/boot.log" 2>&1 < /dev/null; exit 0'], ambiente)
    os.waitpid(pid, 0)   # o lider saiu: o nucleo mandou SIGHUP ao grupo do terminal
    return mestre


def espera(condicao):
    """Ate 8 s, olhando a cada 0,1 s; devolve se a condicao ficou verdadeira."""
    for _ in range(80):
        if condicao():
            return True
        time.sleep(0.1)
    return False


with tempfile.TemporaryDirectory() as d:
    mestre = roda(d)
    saves = os.path.join(d, "saves")
    entrou = espera(lambda: "--id scrapcade-saves" in le(os.path.join(d, "adicionou")))
    texto = le(os.path.join(d, "adicionou"))
    os.close(mestre)
caso("a pasta de saves entra depois que quem chamou o servico termina",
     entrou and f"--path {saves}" in texto, f"(adicionou: {texto!r})")

with tempfile.TemporaryDirectory() as d:
    mestre = roda(d, pastas="scrapcade-saves\n")
    listou = espera(lambda: le(os.path.join(d, "listou")).count("\n") >= 2)
    time.sleep(0.5)
    texto = le(os.path.join(d, "adicionou"))
    os.close(mestre)
caso("com a pasta ja cadastrada, nao cadastra de novo", listou and texto == "",
     f"(listou 2 vezes: {listou}; adicionou: {texto!r})")

print("syncthing: conferido" if falhas == 0 else f"syncthing: {falhas} falha(s)")
sys.exit(1 if falhas else 0)
