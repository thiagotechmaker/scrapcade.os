#!/usr/bin/env python3
# Confere que o S98diagnostico escreve o diagnostico inteiro mesmo quando quem o chamou termina antes do fim da espera,
# a secao dos firmwares que faltaram (as linhas "Direct firmware load for ... failed" do nucleo, sem repetir e sem as
# versoes que o driver so tenta: a pasta tem um da mesma familia), a do
# microcodigo (as linhas "microcode:" do comeco do boot, que o tail dos avisos do kernel cortaria), a do video 3D (a
# saida do tos-video e se o X tem o modulo glamor) e a do som (os cartoes e os codecs do ALSA, a decisao do S12som e as
# saidas do PipeWire), e a dos discos (cada um de /sys/block, menos loop, ram e zram). A primeira linha diz o aparelho
# (o que a placa mae conta em /sys/class/dmi/id), e o diagnostico de outro PC (outra primeira linha ou outro
# processador) vira o diagnostico-anterior.txt antes de o novo ser gravado; um vazio ou cortado (a energia caiu
# durante a gravacao) nao apaga o anterior.
# No boot, o tos-rcs abre o tty1 e o tty1 vira o terminal de controle da sessao; quando o tos-rcs termina (logo depois
# do S99scrapcade), o nucleo manda SIGHUP ao grupo de processos do terminal, as vezes antes de o subshell da espera
# comecar (o PC ocupado no boot: um caso atrasa o comeco dele). Aqui um terminal falso faz o papel do tty1,
# um dmesg falso, o do nucleo, um tos-video falso, o da imagem, e um wpctl falso, o do PipeWire, e pastas falsas, o
# /sys/block e o /lib/firmware.
#   python3 tests/teste-diagnostico.py        (TOS_SH=<sh> escolhe o shell, por exemplo o busybox da imagem)
import os, pty, re, struct, sys, tempfile, time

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
CARTOES = (" 0 [PCH            ]: HDA-Intel - HDA Intel PCH\n"
           "                      HDA Intel PCH at 0x6001120000 irq 151\n")
CODECS = {"codec#0": "Codec: Realtek ALC257\nAddress: 0\nVendor Id: 0x10ec0257\n",
          "codec#2": "Codec: Intel Tiger Lake HDMI\nAddress: 2\nVendor Id: 0x8086280b\n"}
WPCTL = ("PipeWire 'pipewire-0' [1.2.8, root@scrapcade, cookie:1234]\n"
         " \u2514\u2500 Clients:\n        33. WirePlumber                         [1.2.8, root@scrapcade, pid:180]\n\n"
         "Audio\n \u251c\u2500 Devices:\n \u2502      45. alsa_card.pci-0000_00_1f.3          [alsa]\n \u2502  \n"
         " \u251c\u2500 Sinks:\n"
         " \u2502  *   47. alsa_output.pci-0000_00_1f.3.analog-stereo [vol: 0.40]\n"
         " \u2502      48. alsa_output.pci-0000_00_1f.3.hdmi-stereo [vol: 0.40]\n \u2502  \n"
         " \u251c\u2500 Sources:\n \u2502  \n \u2514\u2500 Streams:\n\n"
         "Video\n \u251c\u2500 Devices:\n \u2502  \n \u251c\u2500 Sinks:\n \u2502  \n \u251c\u2500 Sources:\n \u2502  \n\n"
         "Settings\n \u2514\u2500 Default Configured Devices:\n")
INSPECT = ('id 45, type PipeWire:Interface:Device\n    api.acp.auto-port = "false"\n'
           '    api.alsa.card.name = "HDA Intel PCH"\n    api.alsa.path = "hw:0"\n    api.alsa.use-ucm = "false"\n'
           '  * device.name = "alsa_card.pci-0000_00_1f.3"\n')
# nome: (setores de 512 bytes, removivel, arquivo do modelo em device/, o modelo como o nucleo mostra)
BLOCOS = {"loop0": (2048, 0, None, None), "ram0": (8192, 0, None, None), "zram0": (1048576, 0, None, None),
          "mmcblk0": (131072, 0, "name", "SD64G"),
          "nvme0n1": (1000215216, 0, "model", "Samsung SSD 970 EVO Plus 500GB          "),
          "sda": (125829120, 1, "model", "Ultra           "), "vda": (6291456, 0, None, None)}
DISCOS = ("mmcblk0 0.1 removivel=0 SD64G\nnvme0n1 512.1 removivel=0 Samsung SSD 970 EVO Plus 500GB\n"
          "sda 64.4 removivel=1 Ultra\nvda 3.2 removivel=0")


CPU_PC = "processor\t: 0\nmodel name\t: Processador de Teste 3000\ncpu MHz\t\t: 2400.000\n"


def roda(d, dmesg, glamor=False, som=False, atraso=False, discos=False, firmware=(), dmi=None, antes=None,
         anterior=None, cpuinfo=None, dt=None, freq=None):
    """Roda o S98diagnostico como no boot (espera de 1 s), com um dmesg falso que mostra o texto dado, um tos-video
    falso que imprime VIDEO e um wpctl falso; com glamor=True, o modulo glamor do X existe; com som=True, o ALSA tem
    CARTOES e CODECS, o S12som decidiu e o wpctl mostra WPCTL (so com o PipeWire do sistema, em /run/pipewire); com
    atraso=True, o subshell da espera so comeca meio segundo depois de nascer, quando quem o chamou ja saiu (o PC
    ocupado no boot); com discos=True, o /sys/block (sempre falso) tem os BLOCOS; firmware: os caminhos, relativos,
    que o /lib/firmware (sempre falso) tem, vazios; dmi: os campos do /sys/class/dmi/id (sempre falso; None: sem a
    pasta); antes e anterior: o que o diagnostico.txt e o diagnostico-anterior.txt ja tem (None: nao existem). Devolve
    o diagnostico escrito (com antes, so quando ele mudou). cpuinfo: o /proc/cpuinfo (sempre falso; None: um de PC,
    CPU_PC); dt: os arquivos da arvore de dispositivos (sempre falsa), em bytes; freq: o cpuinfo_max_freq em kHz."""
    diag = os.path.join(d, "diagnostico.txt")
    falso = os.path.join(d, "bin")
    modulo = os.path.join(d, "libglamoregl.so")
    asound = os.path.join(d, "asound")
    with open(S98) as f:
        script = f.read()
    for velho, novo in (("sleep 15", "sleep 1"), ("/userdata/system/logs/diagnostico.txt", diag),
                        ("/usr/bin/tos-video", os.path.join(falso, "tos-video")),
                        ("/usr/lib/xorg/modules/libglamoregl.so", modulo), ("/proc/asound", asound),
                        ("/run/tos-som.txt", os.path.join(d, "tos-som.txt"))):
        if velho not in script:
            print(f"FALHA: o S98diagnostico nao tem mais {velho!r}: ajuste o teste")
            sys.exit(1)
        script = script.replace(velho, novo)
    blocos = os.path.join(d, "block")
    script = script.replace("/sys/block", blocos)   # sem a conferencia acima: e a secao nova (sem ela, o caso dos discos falha)
    pasta_fw = os.path.join(d, "firmware")
    script = script.replace("/lib/firmware", pasta_fw)   # sem conferencia: o S98 de antes nao lia a pasta (o caso falha)
    pasta_dmi = os.path.join(d, "dmi")
    script = script.replace("/sys/class/dmi/id", pasta_dmi)   # sem conferencia, pelo mesmo motivo
    pasta_dt = os.path.join(d, "device-tree")
    script = script.replace("/proc/device-tree", pasta_dt)   # sem conferencia: o S98 de antes nao lia a arvore
    pasta_cpu = os.path.join(d, "cpu")
    script = script.replace("/sys/devices/system/cpu", pasta_cpu)
    # o cpuinfo decide entre PC e ARM: sempre falso, para o teste dar o mesmo em qualquer maquina
    script = script.replace("/proc/cpuinfo", os.path.join(d, "cpuinfo"))
    if atraso:
        if script.count("\n(\n") != 1:
            print("FALHA: o S98diagnostico nao abre mais a espera com '(' numa linha so: ajuste o teste")
            sys.exit(1)
        script = script.replace("\n(\n", "\n(\n  sleep 0.5\n")
    copia = os.path.join(d, "S98diagnostico")
    with open(copia, "w") as f:
        f.write(script)
    os.mkdir(falso)
    os.mkdir(pasta_fw)
    if dmi is not None:
        os.mkdir(pasta_dmi)
        for campo, valor in dmi.items():
            with open(os.path.join(pasta_dmi, campo), "w") as f:
                f.write(valor + "\n")
    with open(os.path.join(d, "cpuinfo"), "w") as f:
        f.write(CPU_PC if cpuinfo is None else cpuinfo)
    for nome, valor in (dt or {}).items():
        os.makedirs(os.path.dirname(os.path.join(pasta_dt, nome)), exist_ok=True)
        with open(os.path.join(pasta_dt, nome), "wb") as f:
            f.write(valor)
    if freq is not None:
        os.makedirs(os.path.join(pasta_cpu, "cpu0", "cpufreq"))
        with open(os.path.join(pasta_cpu, "cpu0", "cpufreq", "cpuinfo_max_freq"), "w") as f:
            f.write(freq + "\n")
    if antes is not None:
        with open(diag, "w") as f:
            f.write(antes)
    if anterior is not None:
        with open(os.path.join(d, "diagnostico-anterior.txt"), "w") as f:
            f.write(anterior)
    for nome in firmware:
        os.makedirs(os.path.dirname(os.path.join(pasta_fw, nome)), exist_ok=True)
        open(os.path.join(pasta_fw, nome), "w").close()
    with open(os.path.join(d, "dmesg.txt"), "w") as f:
        f.write(dmesg)
    with open(os.path.join(d, "video.txt"), "w") as f:
        f.write(VIDEO)
    for nome, texto in (("dmesg", "dmesg.txt"), ("tos-video", "video.txt")):
        with open(os.path.join(falso, nome), "w") as f:
            f.write(f'#!/bin/sh\ncat "{d}/{texto}"\n')
        os.chmod(os.path.join(falso, nome), 0o755)
    with open(os.path.join(falso, "wpctl"), "w") as f:
        f.write(f'#!/bin/sh\n[ -f "{d}/wpctl.txt" ] && [ "$PIPEWIRE_RUNTIME_DIR" = /run/pipewire ] || '
                '{ echo "Could not connect to PipeWire"; exit 1; }\n'
                f'case "$*" in "status -n") exec cat "{d}/wpctl.txt" ;; "inspect 45") exec cat "{d}/inspect.txt" ;; esac\n'
                'echo "Object not found"\nexit 1\n')
    os.chmod(os.path.join(falso, "wpctl"), 0o755)
    if som:
        os.makedirs(os.path.join(asound, "card0"))
        with open(os.path.join(asound, "cards"), "w") as f:
            f.write(CARTOES)
        for nome, texto in CODECS.items():
            with open(os.path.join(asound, "card0", nome), "w") as f:
                f.write(texto)
        with open(os.path.join(d, "tos-som.txt"), "w") as f:
            f.write("nada: tem codec analogico\n")
        with open(os.path.join(d, "wpctl.txt"), "w", encoding="utf-8") as f:
            f.write(WPCTL)
        with open(os.path.join(d, "inspect.txt"), "w") as f:
            f.write(INSPECT)
    if discos:
        for nome, (setores, removivel, arquivo, modelo) in BLOCOS.items():
            os.makedirs(os.path.join(blocos, nome, "device"))
            for a, v in (("size", setores), ("removable", removivel)):
                with open(os.path.join(blocos, nome, a), "w") as f:
                    f.write(f"{v}\n")
            if arquivo:
                with open(os.path.join(blocos, nome, "device", arquivo), "w") as f:
                    f.write(modelo + "\n")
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
            with open(diag, encoding="utf-8", errors="replace") as f:
                texto = f.read()
            if "== avisos do kernel" in texto and texto != antes:   # o ultimo bloco: o diagnostico saiu inteiro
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
# o driver tenta versoes mais novas que a da imagem antes da que tem: essas nao faltaram (a mesma familia na pasta:
# sem a compressao do fim e sem o -N ou -cN antes da extensao); a pasta e a do nome, mesmo numa subpasta
TENTOU = "".join(f"[    3.{i:03d}] Direct firmware load for {n} failed with error -2\n" for i, n in enumerate((
    "iwlwifi-sc-a0-wh-b0-c101.ucode", "iwlwifi-sc-a0-wh-b0-c99.ucode", "iwlwifi-sc-a0-wh-a0-c99.ucode",
    "rtl_bt/rtl8761cu_fw.bin", "ath10k/QCA6174/hw3.0/firmware-6.bin"))) + REDE
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, TENTOU, firmware=("iwlwifi-sc-a0-wh-b0-101.ucode", "iwlwifi-sc-a0-wh-b0.pnvm",
                                      "rtl_bt/rtl8761bu_fw.bin", "ath10k/QCA6174/hw3.0/firmware-4.bin.zst"))
caso("as versoes que o driver tenta antes da que a imagem tem nao aparecem",
     "== firmwares que faltaram\niwlwifi-sc-a0-wh-a0-c99.ucode\nrtl_bt/rtl8761cu_fw.bin\n== avisos do kernel" in texto,
     f"(arquivo: ...{texto[-400:]!r})")
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, "[    3.001] Direct firmware load for iwlwifi-sc-a0-wh-b0-c99.ucode failed with error -2\n" + REDE,
                 firmware=("iwlwifi-sc-a0-wh-b0-101.ucode",))
caso("so tentativas de versoes que a imagem tem: nenhum",
     "== firmwares que faltaram\nnenhum\n== avisos do kernel" in texto, f"(arquivo: ...{texto[-300:]!r})")
MICRO = ("[    0.000000] microcode: Current revision: 0x000000f4\n"
         "[    0.000000] microcode: Updated early from: 0x000000f0\n")
DRM = "".join(f"[    6.{i:03d}] [drm] amdgpu 0000:03:00.0: linha {i}\n" for i in range(100))
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, MICRO + DRM + REDE)
caso("as linhas do microcodigo na secao delas, mesmo com muitos avisos do kernel depois",
     "== microcodigo\n" + MICRO + "== firmwares que faltaram" in texto, f"(arquivo: ...{texto[-300:]!r})")
caso("sem PipeWire e sem a decisao do S12som: o erro do wpctl e a falta da decisao",
     "reserva: sem decisao (o S12som nao rodou)\nsaidas do PipeWire:\nCould not connect to PipeWire\n== rede" in texto,
     f"(arquivo: {texto[:1200]!r})")
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, REDE, som=True)
caso("a secao do som: os cartoes, cada codec, a decisao do S12som, as saidas do PipeWire e as receitas de cada aparelho",
     "== som\n" + CARTOES + "  card0: Realtek ALC257, 0x10ec0257\n  card0: Intel Tiger Lake HDMI, 0x8086280b\n"
     "reserva: nada: tem codec analogico\nsaidas do PipeWire:\n"
     " \u2502  *   47. alsa_output.pci-0000_00_1f.3.analog-stereo [vol: 0.40]\n"
     " \u2502      48. alsa_output.pci-0000_00_1f.3.hdmi-stereo [vol: 0.40]\n"
     "aparelhos do PipeWire (receitas do ALSA: api.alsa.use-ucm):\n"
     '  alsa_card.pci-0000_00_1f.3: api.alsa.card.name="HDA Intel PCH" api.alsa.use-ucm="false"\n== rede' in texto,
     f"(arquivo: {texto[:1400]!r})")
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, REDE, discos=True)
s = re.search(r"== discos\n(.*?)\n== ", texto, re.S)
caso("os discos: um por linha, com o tamanho em GB, se e removivel e o modelo, sem loop, ram e zram",
     s is not None and s.group(1) == DISCOS, f"(secao: {s.group(1) if s else None!r})")
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, REDE, atraso=True)
caso("a espera que so comeca depois que quem a chamou saiu nao morre com o SIGHUP",
     "== nucleo:" in texto and "== avisos do kernel" in texto, f"(arquivo: {texto[:120]!r})")



def le_anterior(d):
    try:
        with open(os.path.join(d, "diagnostico-anterior.txt")) as f:
            return f.read()
    except FileNotFoundError:
        return None


DMI = {"sys_vendor": "Fabricante X ", "product_name": "Modelo Y", "board_vendor": "Placas Z", "board_name": "P-1"}
APARELHO = "== aparelho: Fabricante X Modelo Y (placa: Placas Z P-1)"
with tempfile.TemporaryDirectory() as d:
    primeiro = roda(d, REDE, dmi=DMI)
linhas = primeiro.splitlines()
caso("a primeira linha diz o aparelho",
     linhas[:1] == [APARELHO] and len(linhas) > 1 and linhas[1].startswith("== ScrapCade"), f"(comeco: {linhas[:2]!r})")
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, REDE)
caso("sem /sys/class/dmi/id: aparelho desconhecido",
     texto.startswith("== aparelho: desconhecido\n== ScrapCade") and "== avisos do kernel" in texto,
     f"(comeco: {texto[:120]!r})")
# um diagnostico inteiro acaba na secao dos avisos do kernel; so um inteiro vira o anterior
FIM = "== avisos do kernel\n[    0.500000] nada de mais\n"
OUTRO = ("== aparelho: Outro PC\n== ScrapCade 0.25.1-beta  Mon Dec 28 10:00:00 -03 2026\n== processador:  Outro\n"
         + FIM)
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, REDE, dmi=DMI, antes=OUTRO)
    ant = le_anterior(d)
caso("o diagnostico de outro PC vira o anterior", ant == OUTRO and texto.startswith(APARELHO), f"(anterior: {ant!r})")
ANTIGO = "== ScrapCade 0.25.0-beta  Wed Dec 23 10:00:00 -03 2026\n" + "\n".join(linhas[2:]) + "\n"
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, REDE, dmi=DMI, antes=ANTIGO)
    ant = le_anterior(d)
caso("o diagnostico antigo, sem a linha do aparelho, vira o anterior", ant == ANTIGO, f"(anterior: {ant!r})")
OUTRA_CPU = re.sub(r"^== processador:.*$", "== processador:  Outro processador", primeiro, flags=re.M)
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, REDE, dmi=DMI, antes=OUTRA_CPU)
    ant = le_anterior(d)
caso("outro processador no mesmo aparelho vira o anterior", OUTRA_CPU != primeiro and ant == OUTRA_CPU,
     f"(anterior: {ant!r})")
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, REDE, dmi=DMI, antes=primeiro, anterior="velho\n")
    ant = le_anterior(d)
caso("o mesmo PC regrava e nao mexe no anterior",
     ant == "velho\n" and texto != primeiro and texto.startswith(APARELHO) and "== avisos do kernel" in texto,
     f"(anterior: {ant!r}; comeco: {texto[:120]!r})")
PC_A = "== aparelho: PC A\n== ScrapCade 0.24.3-beta  Mon Dec 21 10:00:00 -03 2026\n"
PC_B = "== aparelho: PC B\n== ScrapCade 0.25.0-beta  Thu Dec 24 10:00:00 -03 2026\n" + FIM
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, REDE, dmi=DMI, antes=PC_B, anterior=PC_A)
    ant = le_anterior(d)
caso("terceiro PC: o anterior passa a ser o do ultimo PC diferente", ant == PC_B, f"(anterior: {ant!r})")
# a energia caiu enquanto o diagnostico era gravado: na partida seguinte ele esta vazio, cortado ou com zeros no lugar
# do texto (o FAT gravou o tamanho e nao os dados), e o do outro PC tem de continuar no anterior
CORTADO = "\n".join(linhas[:2]) + "\n"
for nome, antes in (("vazio", ""), ("cortado do mesmo PC", CORTADO), ("com zeros no lugar do texto", "\0" * 4096)):
    with tempfile.TemporaryDirectory() as d:
        texto = roda(d, REDE, dmi=DMI, antes=antes, anterior=OUTRO)
        ant = le_anterior(d)
    caso(f"diagnostico {nome} nao apaga o anterior", ant == OUTRO and texto.startswith(APARELHO),
         f"(anterior: {ant!r}; comeco: {texto[:80]!r})")

# ARM (o /proc/cpuinfo com "CPU part"): o aparelho pela arvore de dispositivos (sem o " Rev x.y" e o 0 do fim), o
# processador pela tabela de partes do menu e o firmware da placa pelo chosen/bootloader do Raspberry
PI5_CPU = "".join(f"processor\t: {i}\nBogoMIPS\t: 108.00\nCPU implementer\t: 0x41\nCPU part\t: 0xd0b\n\n"
                  for i in range(4)) + "Serial\t\t: 0000000000000000\nModel\t\t: Raspberry Pi 5 Model B Rev 1.0\n"
PI5_DT = {"model": b"Raspberry Pi 5 Model B Rev 1.0\0",
          "chosen/bootloader/build-timestamp": struct.pack(">I", 1735689600),   # 2025-01-01 00:00 UTC
          "chosen/bootloader/version": b"teste1234\0"}
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, REDE, cpuinfo=PI5_CPU, dt=PI5_DT, freq="2400000")
arm = texto.splitlines()
caso("Pi 5: o aparelho pela arvore de dispositivos", arm[:1] == ["== aparelho: Raspberry Pi 5 Model B"],
     f"(comeco: {arm[:2]!r})")
caso("Pi 5: nucleos, nome e GHz do processador", "== processador: 4 núcleos Cortex-A76 de 2.4 GHz" in arm,
     f"(linhas: {[l for l in arm if l.startswith('== processador')]!r})")
caso("Pi 5: a data e a versao do firmware da placa", "== firmware da placa: 2025-01-01 (teste1234)" in arm,
     f"(linhas: {[l for l in arm if l.startswith('== firmware')]!r})")
caso("PC: as linhas de antes, sem a do firmware da placa",
     "== processador:  Processador de Teste 3000" in linhas
     and not any(l.startswith("== firmware da placa") for l in linhas), f"(comeco: {linhas[:4]!r})")
# a maquina virtual ARM da bateria: sem cpufreq e sem o bootloader do Raspberry
VIRT_CPU = "".join(f"processor\t: {i}\nCPU implementer\t: 0x41\nCPU part\t: 0xd08\n\n" for i in range(4))
with tempfile.TemporaryDirectory() as d:
    texto = roda(d, REDE, cpuinfo=VIRT_CPU, dt={"model": b"linux,dummy-virt\0"})
arm = texto.splitlines()
caso("ARM sem cpufreq nem bootloader: so o que se sabe",
     arm[:1] == ["== aparelho: linux,dummy-virt"] and "== processador: 4 núcleos Cortex-A72" in arm
     and "== firmware da placa: desconhecido" in arm, f"(comeco: {arm[:5]!r})")
# a tabela de partes do S98diagnostico e a do menu (o aparelho.h) sao a mesma
with open(S98, encoding="utf-8") as f:
    s98 = dict(re.findall(r"(0x[0-9a-f]{3})\) *n=([\w-]+)", f.read()))
with open(os.path.join(AQUI, "..", "external", "package", "scrapcade", "src", "aparelho.h"), encoding="utf-8") as f:
    menu = dict(re.findall(r'\{(0x[0-9a-f]{3}), *"([\w-]+)"\}', f.read()))
caso("a tabela de partes do diagnostico e a do menu", s98 == menu and len(menu) > 10,
     f"(so no diagnostico: {sorted(set(s98.items()) - set(menu.items()))}; "
     f"so no menu: {sorted(set(menu.items()) - set(s98.items()))})")

print("diagnostico: conferido" if falhas == 0 else f"diagnostico: {falhas} falha(s)")
sys.exit(1 if falhas else 0)
