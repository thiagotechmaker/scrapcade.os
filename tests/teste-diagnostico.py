#!/usr/bin/env python3
# Confere que o S98diagnostico escreve o diagnostico inteiro mesmo quando quem o chamou termina antes do fim da espera,
# a secao dos firmwares que faltaram (as linhas "Direct firmware load for ... failed" do nucleo, sem repetir), a do
# microcodigo (as linhas "microcode:" do comeco do boot, que o tail dos avisos do kernel cortaria) e a do video 3D (a
# saida do tos-video e se o X tem o modulo glamor).
# No boot, o tos-rcs abre o tty1 e o tty1 vira o terminal de controle da sessao; quando o tos-rcs termina (logo depois
# do S99scrapcade), o nucleo manda SIGHUP ao grupo de processos do terminal. Aqui um terminal falso faz o papel do tty1,
# um dmesg falso, o do nucleo, e um tos-video falso, o da imagem.
#   python3 tests/teste-diagnostico.py        (TOS_SH=<sh> escolhe o shell, por exemplo o busybox da imagem)
import os, pty, sys, tempfile, time

AQUI = os.path.dirname(os.path.abspath(__file__))
S98 = os.path.join(AQUI, "..", "external", "board", "common", "rootfs-overlay", "etc", "init.d", "S98diagnostico")
SH = os.environ.get("TOS_SH", "sh")
falhas = 0


def caso(nome, ok, detalhe=""):
    global falhas
    if ok:
        print(f"ok: {nome}")
    else:
        falhas += 1
        print(f"FALHA: {nome} {detalhe}")


VIDEO = ("vulkan=placa\nvulkan_nome=AMD Radeon Graphics (RADV RENOIR)\n"
         "opengl=placa\nopengl_nome=AMD Radeon Graphics (radeonsi, renoir, ACO, DRM 3.61)\n")


def roda(d, dmesg, glamor=False):
    """Roda o S98diagnostico como no boot (espera de 1 s), com um dmesg falso que mostra o texto dado e um tos-video
    falso que imprime VIDEO; com glamor=True, o modulo glamor do X existe. Devolve o diagnostico escrito."""
    diag = os.path.join(d, "diagnostico.txt")
    falso = os.path.join(d, "bin")
    modulo = os.path.join(d, "libglamoregl.so")
    with open(S98) as f:
        script = f.read()
    for velho, novo in (("sleep 15", "sleep 1"), ("/userdata/system/logs/diagnostico.txt", diag),
                        ("/usr/bin/tos-video", os.path.join(falso, "tos-video")),
                        ("/usr/lib/xorg/modules/libglamoregl.so", modulo)):
        if velho not in script:
            print(f"FALHA: o S98diagnostico nao tem mais {velho!r}: ajuste o teste")
            sys.exit(1)
        script = script.replace(velho, novo)
    copia = os.path.join(d, "S98diagnostico")
    with open(copia, "w") as f:
        f.write(script)
    os.mkdir(falso)
    with open(os.path.join(d, "dmesg.txt"), "w") as f:
        f.write(dmesg)
    with open(os.path.join(d, "video.txt"), "w") as f:
        f.write(VIDEO)
    for nome, texto in (("dmesg", "dmesg.txt"), ("tos-video", "video.txt")):
        with open(os.path.join(falso, nome), "w") as f:
            f.write(f'#!/bin/sh\ncat "{d}/{texto}"\n')
        os.chmod(os.path.join(falso, nome), 0o755)
    if glamor:
        open(modulo, "w").close()
    ambiente = dict(os.environ, PATH=falso + os.pathsep + os.environ.get("PATH", ""))
    pid, mestre = pty.fork()
    if pid == 0:   # lider da sessao com o terminal falso como terminal de controle, como o tos-rcs com o tty1
        os.execvpe(SH, [SH, "-c", f'{SH} "{copia}" start > "{d}/boot.log" 2>&1 < /dev/null; exit 0'], ambiente)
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
    return texto


REDE = "[    5.000] r8169 0000:02:00.0 eth0: Link is Up - 1Gbps/Full\n"
FALTOU = ("[    3.100] iwlwifi 0000:00:14.3: Direct firmware load for iwlwifi-sc-a0-wh-a0-c99.ucode failed with error -2\n"
          "[    3.101] iwlwifi 0000:00:14.3: Direct firmware load for iwlwifi-sc-a0-wh-a0-c99.ucode failed with error -2\n"
          "[    4.200] Bluetooth: hci0: Direct firmware load for rtl_bt/rtl8761cu_fw.bin failed with error -2\n" + REDE)
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, FALTOU)
caso("o diagnostico sai inteiro depois que quem o chamou termina", "== nucleo:" in texto and "== avisos do kernel" in texto,
     f"(arquivo: {texto[:120]!r})")
caso("os firmwares que faltaram, um por linha e sem repetir",
     "== firmwares que faltaram\niwlwifi-sc-a0-wh-a0-c99.ucode\nrtl_bt/rtl8761cu_fw.bin\n== avisos do kernel" in texto,
     f"(arquivo: ...{texto[-300:]!r})")
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, REDE)
caso("sem firmware faltando: nenhum", "== firmwares que faltaram\nnenhum\n== avisos do kernel" in texto,
     f"(arquivo: ...{texto[-300:]!r})")
caso("sem linha do microcodigo: nenhuma", "== microcodigo\nnenhuma linha do nucleo\n== firmwares que faltaram" in texto,
     f"(arquivo: ...{texto[-300:]!r})")
caso("sem o modulo glamor: nao", "== glamor no X: nao\n" in texto, f"(arquivo: {texto[:400]!r})")
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, REDE, glamor=True)
caso("a saida do tos-video na secao do video 3D, e o glamor do X",
     "== video 3D\n" + VIDEO + "== glamor no X: sim\n" in texto, f"(arquivo: {texto[:400]!r})")
MICRO = ("[    0.000000] microcode: Current revision: 0x000000f4\n"
         "[    0.000000] microcode: Updated early from: 0x000000f0\n")
DRM = "".join(f"[    6.{i:03d}] [drm] amdgpu 0000:03:00.0: linha {i}\n" for i in range(100))
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, MICRO + DRM + REDE)
caso("as linhas do microcodigo na secao delas, mesmo com muitos avisos do kernel depois",
     "== microcodigo\n" + MICRO + "== firmwares que faltaram" in texto, f"(arquivo: ...{texto[-300:]!r})")

print("diagnostico: conferido" if falhas == 0 else f"diagnostico: {falhas} falha(s)")
sys.exit(1 if falhas else 0)
