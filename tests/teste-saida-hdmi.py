#!/usr/bin/env python3
# Confere a regra 50 do WirePlumber (etc/wireplumber/wireplumber.conf.d/50-scrapcade-saida.conf): o padrao do nome casa
# o HDMI dos dois jeitos que o PipeWire da nome as saidas, o "hdmi" dos perfis do ACP (...hdmi-stereo) e o "HDMI" das
# receitas do ALSA, o UCM (...HiFi__HDMI1__sink), e nao casa caixas, fones nem entradas. E a regra so baixa a
# prioridade do HDMI: abaixo de toda saida que nao e HDMI (o WirePlumber da 1000 ao aparelho 0 e 744 menos 16 por
# aparelho aos outros: 312 no aparelho 27) e acima de 0, para o HDMI continuar padrao quando e a unica saida.
# Os nomes sao conferidos com o grep -E: busca sem ancora, diferenciando maiusculas, como o WirePlumber.
#   python3 tests/teste-saida-hdmi.py
import re
import subprocess
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
CONF = RAIZ / "external/board/common/rootfs-overlay/etc/wireplumber/wireplumber.conf.d/50-scrapcade-saida.conf"
HDMI = ["alsa_output.pci-0000_00_1f.3.hdmi-stereo",
        "alsa_output.pci-0000_00_1f.3.hdmi-stereo-extra2",
        "alsa_output.pci-0000_00_1f.3-platform-skl_hda_dsp_generic.HiFi__HDMI1__sink",
        "alsa_output.pci-0000_00_1f.3-platform-sof_sdw.HiFi__HDMI3__sink",
        "alsa_output.pci-0000_01_00.1.hdmi-surround"]
OUTRAS = ["alsa_output.pci-0000_00_1f.3.analog-stereo",
          "alsa_output.pci-0000_00_1f.3-platform-skl_hda_dsp_generic.HiFi__Speaker__sink",
          "alsa_output.pci-0000_00_1f.3-platform-skl_hda_dsp_generic.HiFi__Headphones__sink",
          "alsa_output.usb-Generic_USB_Audio-00.analog-stereo",
          "alsa_input.usb-HDMI_Capture-02.analog-stereo"]
falhas = 0


def caso(nome, ok, detalhe=""):
    global falhas
    if ok:
        print(f"ok: {nome}")
    else:
        falhas += 1
        print(f"FALHA: {nome} {detalhe}")


texto = "\n".join(l.split("#", 1)[0] for l in CONF.read_text(encoding="utf-8").splitlines())   # sem os comentarios
padroes = re.findall(r'node\.name\s*=\s*"~([^"]*)"', texto)
acoes = re.findall(r'actions\s*=\s*\{\s*([\w.-]+)\s*=', texto)
props = re.findall(r'update-props\s*=\s*\{([^}]*)\}', texto)


def casados(nomes):
    """Os nomes que algum padrao casa, pelo grep -E."""
    achados = set()
    for p in padroes:
        r = subprocess.run(["grep", "-E", "--", p], input="".join(n + "\n" for n in nomes),
                           capture_output=True, text=True)
        if r.returncode > 1:
            print(f"FALHA: o grep -E recusou o padrao {p!r}: {r.stderr.strip()}")
            sys.exit(1)
        achados |= set(r.stdout.splitlines())
    return achados


caso("o .conf tem padrao de nome", bool(padroes), f"(sem node.name = \"~...\": {texto!r})")
faltam = [n for n in HDMI if n not in casados(HDMI)]
caso("HDMI do ACP e do UCM casam", not faltam, f"(nao casam: {faltam}; padroes: {padroes})")
sobram = sorted(casados(OUTRAS))
caso("caixas, fones e entradas nao casam", not sobram, f"(casam: {sobram}; padroes: {padroes})")
pares = [dict(re.findall(r'([\w.]+)\s*=\s*([^,\s]+)', p)) for p in props]
ok = (bool(acoes) and set(acoes) == {"update-props"} and len(pares) == len(acoes)
      and all(set(d) == {"priority.session", "priority.driver"} for d in pares)
      and all(d["priority.session"] == d["priority.driver"] and re.fullmatch(r"\d+", d["priority.driver"])
              and 0 < int(d["priority.driver"]) < 312 for d in pares))
caso("a regra so baixa a prioridade", ok, f"(acoes: {acoes}; update-props: {pares})")

print("saida hdmi: conferida" if falhas == 0 else f"saida hdmi: {falhas} falha(s)")
sys.exit(1 if falhas else 0)
