#!/usr/bin/env python3
# Confere as regras do tests/cobertura.py numa saida falsa, sem compilacao: driver pelo id e pela classe, a segunda
# metade das placas Intel antigas, o firmware dos Wi-Fi medidos (atalho quebrado conta como falta), o Vulkan da Intel
# (6a geracao em diante), da AMD (amdgpu sem SI e CIK) e da NVIDIA (GTX 900 em diante, com firmware) e a comparacao
# com a medida anterior.
#   python3 tests/teste-cobertura.py
import os, shutil, subprocess, sys, tempfile

AQUI = os.path.dirname(os.path.abspath(__file__))
falhas = 0


def confere(nome, obtido, esperado):
    global falhas
    if obtido == esperado:
        print(f"ok: {nome}")
    else:
        falhas += 1
        print(f"FALHA: {nome}\n  esperado: {esperado!r}\n  obtido:   {obtido!r}")


def escreve(caminho, texto):
    os.makedirs(os.path.dirname(caminho), exist_ok=True)
    with open(caminho, "w", encoding="utf-8") as f:
        f.write(texto)


PECAS = "\n".join([
    "# lista falsa do teste",
    "# Colunas: secao, id, quantidade, nome.",
    "Graphics card\t8086:1916\t10\tSkylake GT2 (6a geracao)",
    "Graphics card\t8086:0416\t10\tHaswell GT2",
    "Graphics card\t8086:2a42\t10\tGM45",
    "Graphics card\t8086:2a43\t10\tGM45, segunda metade",
    "Graphics card\t8086:0be1\t10\tAtom D2xxx, sem driver",
    "Graphics card\t1002:67df\t10\tPolaris 10",
    "Graphics card\t1002:6798\t10\tTahiti (SI)",
    "Graphics card\t1002:4752\t10\tRage XL",
    "Graphics card\t10de:1c82\t10\tGTX 1050 Ti",
    "Graphics card\t10de:128b\t10\tGT 710 (Kepler)",
    "Graphics card\t1a03:2000\t10\tASPEED",
    "Graphics card\t8086:1132\t20\ti815: a vizinha 0f32 tem driver, mas nao esta na lista",
    "Ethernet controller\t1af4:1041\t5\tVirtio",
    "Net/ethernet\t10ec:8168\t30\tRTL8111",
    "Net/ethernet\t10ec:8125\t10\tRTL8125, sem driver",
    "Net/ethernet\t14e4:1677\t5\tBroadcom por cabo",
    "Net/ethernet\t8086:15d7\t10\tI219-LM: modelo com d no numero",
    "Net/other\t8086:1502\t10\t82579LM",
    "Net/wireless\t8086:2725\t10\tAX210, atalho quebrado",
    "Net/wireless\t8086:51f0\t10\tAX211, firmware na raiz",
    "Net/wireless\t168c:003e\t10\tQCA6174, firmware por atalho",
    "Net/wireless\t8086:2723\t10\tAX200",
    "Net/wireless\t14e4:43b1\t10\tBroadcom sem fio, sem driver",
    "Net/wireless\t17cb:1103\t10\tWCN6855, sem driver",
    ""])

ALIAS = "\n".join([
    "# Aliases extracted from modules themselves.",
    "alias pci:v00008086d00001916sv*sd*bc03sc*i* i915",
    "alias pci:v00008086d00000416sv*sd*bc03sc*i* i915",
    "alias pci:v00008086d00002A42sv*sd*bc03sc*i* i915",
    "alias pci:v00008086d00000F32sv*sd*bc03sc*i* i915",
    "alias pci:v00008086d000015D7sv*sd*bc*sc*i* e1000e",
    "alias pci:v00001002d000067DFsv*sd*bc*sc*i* amdgpu",
    "alias pci:v00001002d00006798sv*sd*bc*sc*i* amdgpu",
    "alias pci:v00001002d*sv*sd*bc03sc00i00* amdgpu",
    "alias pci:v000010DEd*sv*sd*bc03sc*i* nouveau",
    "alias pci:v00001AF4d*sv*sd*bc*sc*i* virtio_pci",
    "alias pci:v*d*sv*sd*bc*sc*i* nada",
    "alias pci:v000014E4d*sv*sd*bc02sc00i* broadcom_cabo",
    "alias pci:v00008086d00002725sv*sd*bc*sc*i* iwlwifi",
    "alias pci:v00008086d000051F0sv*sd*bc*sc*i* iwlwifi",
    "alias pci:v00008086d00002723sv*sd*bc*sc*i* iwlwifi",
    "alias pci:v0000168Cd0000003Esv*sd*bc*sc*i* ath10k_pci",
    "alias pci:v000010ECd00008168sv*sd*bc*sc*i* r8169",
    "alias usb:v0BDAp8153d*dc*dsc*dp*ic*isc*ip*in* r8152",
    ""])

PCIIDS = """#define INTEL_GM45_IDS(MACRO__, ...) \\
	MACRO__(0x2a42, ## __VA_ARGS__) /* GM45_G */

#define INTEL_HSW_GT2_IDS(MACRO__, ...) \\
	MACRO__(0x0416, ## __VA_ARGS__) /* GT2 mobile */

#define INTEL_SKL_GT2_IDS(MACRO__, ...) \\
	MACRO__(0x1916, ## __VA_ARGS__) /* ULT GT2 */
"""

AMDGPU = """static const struct pci_device_id pciidlist[] = {
	{0x1002, 0x6798, PCI_ANY_ID, PCI_ANY_ID, 0, 0, CHIP_TAHITI},
	{0x1002, 0x67DF, PCI_ANY_ID, PCI_ANY_ID, 0, 0, CHIP_POLARIS10},
	{ PCI_DEVICE(0x1002, PCI_ANY_ID),
	  .class = PCI_CLASS_DISPLAY_VGA << 8,
	  .class_mask = 0xffffff,
	  .driver_data = CHIP_IP_DISCOVERY },
	{0, 0, 0}
};
"""


def monta(base):
    t = os.path.join(base, "tests")
    os.makedirs(os.path.join(t, "dados"))
    shutil.copy(os.path.join(AQUI, "cobertura.py"), t)
    escreve(os.path.join(t, "dados", "pecas-pci.tsv"), PECAS)
    s = os.path.join(base, "saida")
    escreve(f"{s}/.config", 'BR2_LINUX_KERNEL_VERSION="9.9.9"\n')
    m = f"{s}/target/lib/modules/9.9.9"
    escreve(f"{m}/modules.alias", ALIAS)
    with open(f"{m}/modules.builtin.modinfo", "wb") as f:
        f.write(b"e1000e.alias=pci:v00008086d00001502sv*sd*bc*sc*i*\0e1000e.license=GPL\0")
    os.makedirs(f"{s}/target/lib/modules/1.0.0")   # nucleo antigo que ficou no target: nao conta
    k = f"{s}/build/linux-9.9.9"
    escreve(f"{k}/include/drm/intel/i915_pciids.h", PCIIDS)
    escreve(f"{k}/drivers/gpu/drm/amd/amdgpu/amdgpu_drv.c", AMDGPU)
    for n in ("intel_icd..json", "radeon_icd..json", "nouveau_icd..json", "lvp_icd..json"):
        escreve(f"{s}/target/usr/share/vulkan/icd.d/{n}", "{}\n")
    fw = f"{s}/target/lib/firmware"
    escreve(f"{fw}/nvidia/gp107/acr/ucode_load.bin", "x")
    os.makedirs(f"{fw}/intel/iwlwifi")
    os.symlink("nao-existe.ucode", f"{fw}/intel/iwlwifi/iwlwifi-ty-a0-gf-a0-89.ucode")
    escreve(f"{fw}/iwlwifi-so-a0-gf-a0-89.ucode", "x")
    escreve(f"{fw}/ath10k/QCA6174/hw3.0/firmware-6.bin.real", "x")
    os.symlink("firmware-6.bin.real", f"{fw}/ath10k/QCA6174/hw3.0/firmware-6.bin")
    return os.path.join(t, "cobertura.py"), s


def roda(script, saida, *extra):
    p = subprocess.run([sys.executable, script, saida, *extra], capture_output=True, text=True)
    return p.returncode, p.stdout.splitlines(), p.stderr


if not os.path.isfile(os.path.join(AQUI, "cobertura.py")):
    print("FALHA: falta tests/cobertura.py")
    sys.exit(1)

with tempfile.TemporaryDirectory() as base:
    script, saida = monta(base)
    medidas = ["cobertura x86_64: rede por cabo sem driver 14.3%",
               "cobertura x86_64: wi-fi que nao funciona 50.0%",
               "cobertura x86_64: video com vulkan 25.0%",
               "cobertura x86_64: video sem nenhum driver 33.3%"]
    e, linhas, erro = roda(script, saida, "--arch", "x86_64")
    confere("as quatro medidas, sem comparar", (e, linhas), (0, medidas))
    if erro:
        print(erro)

    e, linhas, _ = roda(script, saida, "--arch", "i686")
    confere("o nome da versao nas linhas", linhas[:1], ["cobertura i686: rede por cabo sem driver 14.3%"])

    ant = os.path.join(base, "anterior.txt")
    escreve(ant, "x86_64 rede por cabo sem driver=14.3\nx86_64 wi-fi que nao funciona=50.0\n"
                 "x86_64 video com vulkan=25.0\nx86_64 video sem nenhum driver=33.3\ni686 video com vulkan=0.0\n")
    e, linhas, _ = roda(script, saida, "--arch", "x86_64", "--anterior", ant)
    confere("igual a anterior: nenhuma piorou", (e, linhas), (0, medidas + ["cobertura: nenhuma piorou"]))

    escreve(ant, "x86_64 rede por cabo sem driver=14.1\nx86_64 wi-fi que nao funciona=50.0\n"
                 "x86_64 video com vulkan=25.2\nx86_64 video sem nenhum driver=33.3\n")
    e, linhas, _ = roda(script, saida, "--arch", "x86_64", "--anterior", ant)
    confere("piorou: rede subiu e vulkan desceu", (e, linhas[-1:]),
            (1, ["cobertura: piorou: rede por cabo sem driver 14.1 -> 14.3; video com vulkan 25.2 -> 25.0"]))

    escreve(ant, "x86_64 rede por cabo sem driver=14.5\nx86_64 wi-fi que nao funciona=50.1\n"
                 "x86_64 video com vulkan=24.8\nx86_64 video sem nenhum driver=33.4\n")
    e, linhas, _ = roda(script, saida, "--arch", "x86_64", "--anterior", ant)
    confere("melhorou: nenhuma piorou", (e, linhas[-1:]), (0, ["cobertura: nenhuma piorou"]))

    shutil.rmtree(os.path.join(saida, "target/lib/firmware/nvidia"))
    e, linhas, _ = roda(script, saida, "--arch", "x86_64")
    confere("NVIDIA sem o firmware: sem Vulkan", linhas[2:3], ["cobertura x86_64: video com vulkan 16.7%"])

    with open(os.path.join(saida, "target/lib/modules/9.9.9/modules.alias"), "a") as f:
        f.write("alias pci:v00008086d0000ZZZZsv*sd*bc*sc*i* quebrado\n")
    e, linhas, erro = roda(script, saida, "--arch", "x86_64")
    confere("alias pci fora do formato para a regua", (e, "fora do formato" in erro), (2, True))

print("cobertura: regras conferidas" if falhas == 0 else f"cobertura: {falhas} falha(s)")
sys.exit(1 if falhas else 0)
