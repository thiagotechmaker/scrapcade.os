# ScrapCade OS: o menu em cada placa de video virtual (o tests/testar.sh e o tests/testar-32.sh chamam no fim).
# Liga o disco no QEMU, uma placa de cada vez, com BIOS ou UEFI, no modo normal, no de compatibilidade ou no de
# mensagens, e confere: o menu na tela, um jogo e a volta ao menu, a tela que o sistema diz usar (a linha "== tela:"
# do diagnostico.txt, escrita pelo tos-tela) e quantas vezes ele reiniciou sozinho.
#   /usr/bin/python3 tests/telas.py <x86_64|i686> [caso ...]      DISCO=<imagem> troca o disco de teste
# O disco nao muda (snapshot=on). Fotos em teste/telas/ (fora das teste/z_*.ppm que o conferir.py compara) e a folha
# em teste/telas.png. Imprime uma linha por caso e, no fim, "telas: <ok> de <total>"; sai com 0 so se todos passam.
import json, os, shutil, socket, subprocess, sys, threading, time, urllib.request
from PIL import Image, ImageChops, ImageDraw, ImageStat

TOS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(TOS)
ARQ = sys.argv[1] if len(sys.argv) > 1 else ""
if ARQ not in ("x86_64", "i686"):
    sys.exit("uso: telas.py <x86_64|i686> [caso ...]")

# A linha que o "tos-tela descrever" imprime, por camada da tela e motivo
LINHA = {
    "driver": "== tela: driver da placa de vídeo",
    "simples": "== tela: tela simples, sem driver para esta placa",
    "compatibilidade": "== tela: tela simples, modo de compatibilidade",
    "driver-falhou": "== tela: tela simples, o driver da placa falhou e o PC reiniciou sem ele",
    "virtualbox": "== tela: tela simples, VirtualBox (o driver da VMware fica de lado)",
    "falhou-sem-anotar": "== tela: nenhuma, o driver da placa falhou e não deu para anotar na SCRAP-DADOS",
    "falhou-de-novo": "== tela: nenhuma, o driver da placa falhou mesmo depois de reiniciar sem ele",
    "nenhuma": "== tela: nenhuma, o PC não montou tela gráfica e a placa não tem driver",
}
# caso: firmware, placa, entrada do menu de partida, o que confere alem do menu, camada esperada, reinicios esperados.
# A ramfb (o PC sem driver) e a virtio com 3D so entram no UEFI: a BIOS nao muda nada para o menu nelas.
# A cirrus tem driver desde a v0.25 (DRM_CIRRUS_QEMU, do linux-drivers.fragment); ate a v0.24.3 era a tela simples.
CASOS = {
    "uefi-std":             ("uefi", "std",        "normal", "jogo", "driver",          0),
    "uefi-qxl":             ("uefi", "qxl",        "normal", "jogo", "driver",          0),
    "uefi-virtio":          ("uefi", "virtio",     "normal", "jogo", "driver",          0),
    "uefi-vmware":          ("uefi", "vmware",     "normal", "jogo", "driver-falhou",   1),
    "uefi-cirrus":          ("uefi", "cirrus",     "normal", "jogo", "driver",          0),
    "uefi-ramfb":           ("uefi", "ramfb",      "normal", "jogo", "simples",         0),
    "uefi-virtio3d":        ("uefi", "virtio3d",   "normal", "jogo", "driver",          0),
    "bios-std":             ("bios", "std",        "normal", "eco",  "driver",          0),
    "bios-qxl":             ("bios", "qxl",        "normal", "",     "driver",          0),
    "bios-virtio":          ("bios", "virtio",     "normal", "",     "driver",          0),
    "bios-vmware":          ("bios", "vmware",     "normal", "",     "driver-falhou",   1),
    "bios-cirrus":          ("bios", "cirrus",     "normal", "",     "driver",          0),
    "compat-bios-std":      ("bios", "std",        "compat", "",     "compatibilidade", 0),
    "compat-bios-qxl":      ("bios", "qxl",        "compat", "",     "compatibilidade", 0),
    "compat-bios-virtio":   ("bios", "virtio",     "compat", "",     "compatibilidade", 0),
    "compat-bios-vmware":   ("bios", "vmware",     "compat", "",     "compatibilidade", 0),
    "compat-bios-cirrus":   ("bios", "cirrus",     "compat", "",     "compatibilidade", 0),
    "compat-uefi-std":      ("uefi", "std",        "compat", "",     "compatibilidade", 0),
    "compat-uefi-virtio":   ("uefi", "virtio",     "compat", "",     "compatibilidade", 0),
    "compat-uefi-ramfb":    ("uefi", "ramfb",      "compat", "",     "compatibilidade", 0),
    "compat-uefi-virtio3d": ("uefi", "virtio3d",   "compat", "",     "compatibilidade", 0),
    "virtualbox":           ("bios", "virtualbox", "normal", "",     "virtualbox",      0),
    "texto-cirrus":         ("bios", "cirrus",     "texto",  "",     "driver",          0),
}
CASOS32 = ["bios-virtio", "bios-vmware", "bios-cirrus", "compat-bios-virtio"]
VIDEO = {"std": ["-vga", "std"], "qxl": ["-vga", "qxl"], "virtio": ["-vga", "virtio"], "vmware": ["-vga", "vmware"],
         "cirrus": ["-vga", "cirrus"], "ramfb": ["-vga", "none", "-device", "ramfb"],
         "virtio3d": ["-vga", "none", "-device", "virtio-vga-gl"], "virtualbox": ["-vga", "vmware"]}

PORTA = 18080 if ARQ == "x86_64" else 18081
WEB = f"http://127.0.0.1:{PORTA}/"
DISCO = os.environ.get("DISCO", "teste/t-sc.img" if ARQ == "x86_64" else "teste/t32-sc.img")
ESPERA = (150, 300) if ARQ == "x86_64" else (300, 600)     # segundos ate a pagina: sem e com reinicio esperado
F = os.path.join(TOS, "teste", "telas")
HMP, QMP = os.path.join(F, "hmp.sock"), os.path.join(F, "qmp.sock")


def pixels(im):     # os pixels (r, g, b) da imagem (o getdata do Pillow sai na versao 14)
    b = im.convert("RGB").tobytes()
    return zip(b[0::3], b[1::3], b[2::3])


def claro(im):      # fracao da tela com algum canal acima de 30: 0,89 a 1 no menu, 0,03 a 0,06 no "CARREGANDO..."
    px = list(pixels(im.convert("RGB").resize((160, 100))))
    return sum(1 for p in px if max(p) > 30) / len(px)


def dif(a, b):      # diferenca media em %, em cinza e 160x100: a mesma conta do tests/conferir.py
    return ImageStat.Stat(ImageChops.difference(a.convert("L").resize((160, 100)),
                                                b.convert("L").resize((160, 100)))).mean[0] / 2.55


def menu_de_partida(im):    # o espera_menu do tests/testar.sh: SYSLINUX, GRUB em texto ou GRUB no UEFI
    im = im.convert("RGB")
    px = list(pixels(im.resize((80, 60))))
    c = sum(1 for p in px if max(p) > 30) / len(px)
    if im.size == (640, 480):
        return c > 0.5
    if im.size == (720, 400):
        return 0.1 < c < 0.6
    if im.size[0] < 800:
        return False
    w, h = im.size
    d = im.convert("L").point(lambda v: 255 if v >= 100 else 0).tobytes()
    return max(len(t) for y in range(h * 15 // 100, h * 75 // 100) for t in d[y * w:(y + 1) * w].split(b"\0")) / w > 0.4


def pagina(t=3):
    try:
        with urllib.request.urlopen(WEB, timeout=t) as r:
            return r.status == 200
    except Exception:
        return False


def registro(nome):     # um arquivo de Registros pela pagina do celular; None se nao deu para baixar
    try:
        with urllib.request.urlopen(WEB + "fs/baixar?p=Registros/" + nome, timeout=15) as r:
            return r.read().decode("utf-8", "replace")
    except Exception:
        return None


def primeira(texto):
    return texto.splitlines()[0] if texto else None


def pageflips(texto):   # erros de troca de tela do menu (o SDL escreve no scrapcade.log)
    return sum(1 for l in (texto or "").splitlines() if "pageflip" in l.lower())


def desenhos(texto):    # partidas do menu: cada uma escreve uma linha "scrapcade: <w>x<h>, desenho <nome>, u=<u>"
    return sum(1 for l in (texto or "").splitlines() if ", desenho " in l)


def quadros3d(m, teclas):   # virtio3d (sem foto): o registro, as teclas e o registro 10 s depois
    a = registro("scrapcade.log")
    m.tecla(*teclas)        # o menu parado nao desenha (nem erra): ir para o lado e voltar o faz desenhar
    time.sleep(10)
    return a, registro("scrapcade.log")


class Maq:
    def __init__(s, caso, args, env):
        s.caso, s.t0, s.resets, s.fotos = caso, time.time(), [], {}
        for k in (HMP, QMP):
            if os.path.exists(k):
                os.remove(k)
        s.p = subprocess.Popen(args, stdin=subprocess.DEVNULL, stdout=open(os.path.join(F, caso + ".log"), "w"),
                               stderr=subprocess.STDOUT, env=env)
        try:
            s.k = s.liga(HMP)
        except RuntimeError:
            s.p.kill()
            s.p.wait()
            raise
        s.k.settimeout(30)
        s.le()
        threading.Thread(target=s.eventos, daemon=True).start()

    def liga(s, caminho):
        for i in range(100):
            try:
                k = socket.socket(socket.AF_UNIX)
                k.connect(caminho)
                return k
            except OSError:
                time.sleep(0.1)
        raise RuntimeError("o QEMU nao abriu " + caminho)

    def le(s):
        b = b""
        while not b.rstrip().endswith(b"(qemu)"):
            d = s.k.recv(4096)
            if not d:
                raise RuntimeError("o QEMU fechou o monitor")
            b += d
        return b

    def hmp(s, c):
        s.k.sendall(c.encode() + b"\n")
        return s.le()

    def eventos(s):     # QMP: guarda a hora de cada RESET (o reinicio da maquina)
        try:
            f = s.liga(QMP).makefile("rwb")
            f.readline()
            f.write(b'{"execute": "qmp_capabilities"}\n')
            f.flush()
            for linha in f:
                try:
                    if json.loads(linha).get("event") == "RESET":
                        s.resets.append(time.time())
                except ValueError:
                    pass
        except Exception:
            pass

    def reinicios(s):   # so depois dos primeiros 10 s (antes, so o firmware reinicia); RESETs seguidos contam um
        n, ult = 0, None
        for t in s.resets:
            if t - s.t0 < 10:
                continue
            if ult is None or t - ult >= 10:
                n += 1
            ult = t
        return n

    def tecla(s, *t):
        for x in t:
            s.hmp("sendkey " + x)
            time.sleep(0.5)

    def foto(s, nome=None):
        p = os.path.join(F, "agora.ppm")
        if os.path.exists(p):
            os.remove(p)
        s.hmp("screendump " + p)
        for i in range(30):
            try:
                im = Image.open(p).convert("RGB")
                im.load()
                break
            except Exception:
                time.sleep(0.1)
        else:
            im = Image.new("RGB", (640, 400))       # sem tela para fotografar
        if nome:
            im.save(os.path.join(F, f"{s.caso}_{nome}.png"))
            s.fotos[nome] = im
        return im

    def web(s, t):
        fim = time.time() + t
        while time.time() < fim and s.p.poll() is None:
            if pagina():
                return True
            time.sleep(1)
        return False

    def muda(s, antes, t):  # espera a tela mudar mais de 2% (no maximo t s)
        fim = time.time() + t
        while time.time() < fim:
            time.sleep(1)
            if dif(s.foto(), antes) > 2:
                time.sleep(2)
                return True
        return False

    def fim(s):
        try:
            if s.p.poll() is None:
                s.k.sendall(b"quit\n")
        except OSError:
            pass
        try:
            s.p.wait(15)
        except subprocess.TimeoutExpired:
            s.p.kill()
            s.p.wait()


def maquina(fw, placa):
    if ARQ == "x86_64":
        a = ["qemu-system-x86_64", "-accel", "kvm", "-accel", "tcg", "-m", "2048", "-smp", "4", "-cpu", "max"]
    else:
        a = ["qemu-system-i386", "-accel", "kvm", "-accel", "tcg", "-cpu", "n270", "-m", "1024", "-smp", "2"]
    a += ["-display", "sdl,gl=on" if placa == "virtio3d" else "none",
          "-monitor", f"unix:{HMP},server,nowait", "-qmp", f"unix:{QMP},server,nowait",
          "-nic", f"user,model=e1000,hostfwd=tcp:127.0.0.1:{PORTA}-:8080",
          "-smbios", ("type=1,manufacturer=innotek GmbH,product=VirtualBox," if placa == "virtualbox" else "type=1,")
          + "serial=scrapcade-parado",      # o serial para o giro das miniaturas (fotos iguais)
          # sem o bootindex o OVMF as vezes cai no shell
          "-drive", f"file={DISCO},format=raw,if=none,id=d0,snapshot=on", "-device", "virtio-blk-pci,drive=d0,bootindex=0"]
    if fw == "uefi":
        a += ["-bios", "/usr/share/ovmf/OVMF.fd"]
    # a placa com 3D nao tem tela para fotografar: o QEMU desenha numa janela que nao aparece
    env = dict(os.environ, SDL_VIDEODRIVER="offscreen") if placa == "virtio3d" else None
    return a + VIDEO[placa], env


def espera_partida(m, t=90):    # nenhuma tecla antes disso: a SeaBIOS desiste do teclado
    fim = time.time() + t
    while time.time() < fim and m.p.poll() is None:
        if menu_de_partida(m.foto()):
            return True
        time.sleep(0.5)
    return False


def eco(m, espera):     # tecla apertada durante o "CARREGANDO..." sai escrita no canto de cima a esquerda?
    if not espera_partida(m):
        return "?"
    fim = time.time() + 60
    while time.time() < fim and menu_de_partida(m.foto()):
        time.sleep(0.5)
    fotos, ult, fim = [], 0.0, time.time() + espera
    while time.time() < fim and m.p.poll() is None and not pagina(1):
        m.hmp("sendkey down")
        time.sleep(0.5)
        if time.time() - ult >= 2:
            ult = time.time()
            fotos.append(m.foto())
    validas = [im for im in fotos if 0.01 < claro(im) < 0.15]       # com cara de "CARREGANDO..."
    for im in validas:
        if sum(1 for p in pixels(im.crop((0, 0, 160, 40))) if max(p) > 100) > 20:
            im.save(os.path.join(F, m.caso + "_eco.png"))
            return "sim"
    if validas:
        validas[-1].save(os.path.join(F, m.caso + "_eco.png"))
        return "nao"
    return "?"


def jogo(m, foto3d):    # menu -> consoles -> lista -> primeiro jogo; depois segura Esc e espera o menu voltar
    if foto3d:          # sem foto: vale o registro
        for i in range(2):      # sem foto para ver a tela mudar: o maximo da espera dos outros casos
            m.tecla("ret")
            time.sleep(8)
        antes = primeira(registro("retroarch.log"))
        d0 = desenhos(registro("scrapcade.log"))
        m.tecla("ret")
        time.sleep(20)
        m.hmp("sendkey esc 1000")
        time.sleep(5)
        volta = m.web(90)
        if volta:           # o menu partiu de novo (linha nova de desenho) e desenha sem erro na lista de jogos
            time.sleep(10)
            a, b = quadros3d(m, ("right", "left"))
            volta = a is not None and b is not None and desenhos(b) > d0 and pageflips(b) == pageflips(a)
        depois = primeira(registro("retroarch.log"))
        return {"jogo": "sim" if depois and depois != antes else "nao", "volta": "sim" if volta else "nao"}
    a = m.foto()
    m.tecla("ret")
    m.muda(a, 8)
    b = m.foto("consoles")
    m.tecla("ret")
    m.muda(b, 8)
    lista = m.foto("lista")
    antes = primeira(registro("retroarch.log"))
    m.tecla("ret")
    time.sleep(20)
    jg = m.foto("jogo")
    m.hmp("sendkey esc 1000")
    # o jogo de NES ja e claro: a volta tambem tem que sair da tela do jogo
    volta, fim = False, time.time() + 90
    while not volta and time.time() < fim:
        if m.web(max(1, fim - time.time())):
            time.sleep(4)
            v = m.foto("volta")
            volta = claro(v) > 0.5 and dif(v, jg) > 5
    depois = primeira(registro("retroarch.log"))
    return {"jogo": "sim" if depois and depois != antes and dif(jg, lista) > 5 else "nao",
            "volta": "sim" if volta else "nao"}


def camada(esperada):   # a linha "== tela:" do diagnostico.txt (espera ate 30 s pela esperada)
    achada, fim = None, time.time() + 30
    while time.time() < fim:
        ls = [l.strip() for l in (registro("diagnostico.txt") or "").splitlines() if l.startswith("== tela:")]
        if ls:
            achada = ls[0]
            if achada == LINHA[esperada]:
                break
        time.sleep(2)
    if achada is None:
        return "?"
    return next((k for k, v in LINHA.items() if v == achada), "outra")


def caso(nome):
    fw, placa, entrada, alem, esperada, reinic = CASOS[nome]
    espera = ESPERA[1 if reinic else 0]
    foto3d = placa == "virtio3d"
    r, m, relogio = {}, None, None
    try:
        m = Maq(nome, *maquina(fw, placa))
        relogio = threading.Timer(espera + 300, m.p.kill)     # tempo maximo do caso
        relogio.daemon = True
        relogio.start()
        if entrada != "normal":
            if espera_partida(m):
                m.tecla("up", "up", *(["down"] if entrada == "compat" else ["down", "down"]))
                m.foto("partida")
                m.tecla("ret")
            else:
                r["partida"] = "nao"
        if alem == "eco":
            r["eco"] = eco(m, espera)
        ok = m.web(espera)
        if foto3d:          # na tela dos perfis: "Novo perfil" e de volta
            time.sleep(10)
            a, b = quadros3d(m, ("right", "left"))
            novos = pageflips(b) - pageflips(a)
            r["menu"] = "sim" if ok and a is not None and b is not None and "desenho" in b and novos == 0 else "nao"
            r["pageflip"] = f"+{novos}"
        else:
            if ok:
                time.sleep(6)
            r["menu"] = "sim" if ok and claro(m.foto("menu")) > 0.5 else "nao"
        if alem == "jogo":
            r.update(jogo(m, foto3d) if ok else {"jogo": "nao", "volta": "nao"})
        r["camada"] = camada(esperada) if ok else "?"
        r["reinicios"] = m.reinicios()
        for n in ("scrapcade.log", "diagnostico.txt") if ok else ():     # para ver depois o que houve no caso
            t = registro(n)
            if t is not None:
                with open(os.path.join(F, f"{nome}_{n}"), "w", encoding="utf-8") as f:
                    f.write(t)
    except Exception as e:
        r["erro"] = type(e).__name__
    finally:
        if relogio:
            relogio.cancel()
        if m:
            m.fim()
    falhas = [k for k in ("partida", "menu", "jogo", "volta") if k in r and r[k] != "sim"]
    falhas += ["eco"] if "eco" in r and r["eco"] != "nao" else []
    falhas += [k for k, v in (("camada", esperada), ("reinicios", reinic)) if r.get(k) != v]
    falhas += ["erro"] if "erro" in r else []
    campos = ", ".join(f"{k} {r[k]}" for k in ("partida", "menu", "pageflip", "jogo", "volta", "eco", "camada",
                                                "reinicios", "erro") if k in r)
    print(f"tela {nome}: {campos} -> " + ("ok" if not falhas else "FALHA (" + ", ".join(falhas) + ")"), flush=True)
    time.sleep(2)
    fotos = m.fotos if m else {}
    return not falhas, fotos["menu"] if "menu" in fotos else (list(fotos.values()) or [None])[-1]


def folha(itens):       # uma foto de cada caso, com o resultado
    L, W, H = 4, 330, 232
    f = Image.new("RGB", (W * L, (len(itens) + L - 1) // L * H), (40, 40, 40))
    d = ImageDraw.Draw(f)
    for i, (n, ok, im) in enumerate(itens):
        x, y = i % L * W, i // L * H
        if im is not None:
            f.paste(im.convert("RGB").resize((320, 200)), (x + 5, y + 24))
        d.text((x + 6, y + 6), f"{n}: {'ok' if ok else 'FALHA'}", fill=(255, 255, 255) if ok else (255, 120, 120))
    f.save(os.path.join(TOS, "teste", "telas.png"))


if subprocess.run(["pgrep", "-f", "^qemu-system"], capture_output=True).stdout:
    sys.exit("telas: ja ha uma QEMU rodando (uma de cada vez)")
if not os.path.exists(DISCO):
    sys.exit(f"telas: falta o disco {DISCO}")
pedidos = sys.argv[2:] or (list(CASOS) if ARQ == "x86_64" else CASOS32)
for n in pedidos:
    if n not in CASOS:
        sys.exit(f"telas: caso desconhecido: {n}")
shutil.rmtree(F, ignore_errors=True)
os.makedirs(F)
itens = []
for n in pedidos:
    ok, im = caso(n)
    itens.append((n, ok, im))
folha(itens)
bons = sum(1 for n, ok, im in itens if ok)
print(f"telas: {bons} de {len(pedidos)}", flush=True)
sys.exit(0 if bons == len(pedidos) else 1)
