#!/usr/bin/env python3
# Confere que o S98diagnostico escreve o diagnostico inteiro mesmo quando quem o chamou termina antes do fim da espera.
# No boot, o tos-rcs abre o tty1 e o tty1 vira o terminal de controle da sessao; quando o tos-rcs termina (logo depois
# do S99scrapcade), o nucleo manda SIGHUP ao grupo de processos do terminal. Aqui um terminal falso faz o papel do tty1.
#   python3 tests/teste-diagnostico.py        (TOS_SH=<sh> escolhe o shell, por exemplo o busybox da imagem)
import os, pty, sys, tempfile, time

AQUI = os.path.dirname(os.path.abspath(__file__))
S98 = os.path.join(AQUI, "..", "external", "board", "common", "rootfs-overlay", "etc", "init.d", "S98diagnostico")
SH = os.environ.get("TOS_SH", "sh")

with tempfile.TemporaryDirectory() as d:
    diag = os.path.join(d, "diagnostico.txt")
    with open(S98) as f:
        script = f.read()
    for velho, novo in (("sleep 15", "sleep 1"), ("/userdata/system/logs/diagnostico.txt", diag)):
        if velho not in script:
            print(f"FALHA: o S98diagnostico nao tem mais {velho!r}: ajuste o teste")
            sys.exit(1)
        script = script.replace(velho, novo)
    copia = os.path.join(d, "S98diagnostico")
    with open(copia, "w") as f:
        f.write(script)
    pid, mestre = pty.fork()
    if pid == 0:   # lider da sessao com o terminal falso como terminal de controle, como o tos-rcs com o tty1
        os.execvp(SH, [SH, "-c", f'{SH} "{copia}" start > "{d}/boot.log" 2>&1 < /dev/null; exit 0'])
    os.waitpid(pid, 0)   # o lider saiu: o nucleo mandou SIGHUP ao grupo do terminal
    texto = ""
    for _ in range(80):   # ate 8 s; a espera aqui e de 1 s
        if os.path.exists(diag):
            with open(diag, errors="replace") as f:
                texto = f.read()
            if "== avisos do kernel" in texto:   # o ultimo bloco: o diagnostico saiu inteiro
                break
        time.sleep(0.1)
    os.close(mestre)

if "== nucleo:" in texto and "== avisos do kernel" in texto:
    print("ok: o diagnostico sai inteiro depois que quem o chamou termina")
    print("diagnostico: conferido")
    sys.exit(0)
print(f"FALHA: o diagnostico nao saiu inteiro depois que quem o chamou terminou (arquivo: {texto[:120]!r})")
print("diagnostico: 1 falha(s)")
sys.exit(1)
