#!/usr/bin/env python3
# Confere o external/board/common/escolher-firmware.py numa arvore falsa do linux-firmware: o que os drivers pedem,
# os atalhos do WHENCE, a versao mais nova do iwlwifi, a lista de fora, as licencas e a limpeza da pasta de firmware.
# Confere tambem o tests/conferir-firmware.py na pasta que ele deixa, e que cada firmware avulso do external.mk tem o
# trecho do WHENCE e o sha256.
#   python3 tests/teste-firmware.py
import importlib.util, os, posixpath, re, struct, subprocess, sys, tempfile
from pathlib import Path

sys.dont_write_bytecode = True   # importar o script nao deixa __pycache__ no repositorio
RAIZ = Path(__file__).resolve().parent.parent
SCRIPT = RAIZ / "external" / "board" / "common" / "escolher-firmware.py"
CONFERIR = RAIZ / "tests" / "conferir-firmware.py"
falhas = 0


def caso(nome, ok, detalhe=""):
    global falhas
    if ok:
        print(f"ok: {nome}")
    else:
        falhas += 1
        print(f"FALHA: {nome} {detalhe}")


if not SCRIPT.exists():
    print(f"FALHA: {SCRIPT} nao existe")
    print("firmware: 1 falha(s)")
    sys.exit(1)
spec = importlib.util.spec_from_file_location("escolher_firmware", SCRIPT)
ef = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ef)

WHENCE = """\
Arquivo de exemplo, no formato do WHENCE do linux-firmware.

--------------------------------------------------------------------------

Driver: a - placa A

File: a/x.bin
Link: l1 -> l2
Link: l2 -> a/x.bin
Link: l3 -> a/sumiu.bin

Licence: Redistributable. See LICENCE.a for details.

--------------------------------------------------------------------------

Driver: iwlwifi - Wi-Fi

File: iwlwifi-ab-c0-72.ucode
File: iwlwifi-ab-c0-77.ucode
File: i915/kbl_dmc_ver1_04.bin
File: "b/nome com espaco.bin"

Licence: Redistributable. See LICENSE.b and GPL-2 for details.

--------------------------------------------------------------------------

Driver: nouveau

File: nvidia/tu102/gsp/x.bin
Link: nvidia/tu104/gsp -> ../tu102/gsp

Licence: Redistributable. See nv/LICENCE.nv for details.

--------------------------------------------------------------------------

Driver: e - placa sem o texto da licenca

File: e/y.bin

Licence: Redistributable. See LICENCE.sumiu for details.

--------------------------------------------------------------------------

Driver: c e d - placas de varios arquivos

File: c/um.bin
File: c/dois.bin
File: d/firmware-5.bin

Licence: Redistributable. See LICENCE.a for details.

--------------------------------------------------------------------------

Driver: iwlwifi - um chip de varios passos (o modinfo declara o passo a0; a placa vendida e b0)

File: intel/iwlwifi/iwlwifi-zz-b0-fm-c0-98.ucode
File: intel/iwlwifi/iwlwifi-zz-b0-fm-c0-100.ucode
File: intel/iwlwifi/iwlwifi-zz-b0-fm-c0-c98.ucode
File: intel/iwlwifi/iwlwifi-zz-b0-fm-c0-c101.ucode
File: intel/iwlwifi/iwlwifi-zz-b0-fm-c0.pnvm
File: intel/iwlwifi/iwlwifi-zz-b0-gf4-a0-100.ucode
Link: iwlwifi-zz-b0-fm-c0-98.ucode -> intel/iwlwifi/iwlwifi-zz-b0-fm-c0-98.ucode
Link: iwlwifi-zz-b0-fm-c0-100.ucode -> intel/iwlwifi/iwlwifi-zz-b0-fm-c0-100.ucode
Link: iwlwifi-zz-b0-fm-c0-c98.ucode -> intel/iwlwifi/iwlwifi-zz-b0-fm-c0-c98.ucode
Link: iwlwifi-zz-b0-fm-c0-c101.ucode -> intel/iwlwifi/iwlwifi-zz-b0-fm-c0-c101.ucode
Link: iwlwifi-zz-b0-fm-c0.pnvm -> intel/iwlwifi/iwlwifi-zz-b0-fm-c0.pnvm
Link: iwlwifi-zz-b0-gf4-a0-100.ucode -> intel/iwlwifi/iwlwifi-zz-b0-gf4-a0-100.ucode

Licence: Redistributable. See LICENSE.b for details.

--------------------------------------------------------------------------

Driver: f - placa com a linha SPDX, como no WHENCE de 2026

File: f/z.bin

Licence: Redistributable. See LICENCE.a for details
SPDX-License-Identifier: LicenseRef-LICENCE.a
"""


def arvore(d):
    """Arvore falsa do linux-firmware (sem os atalhos, como no pacote: quem cria os atalhos e quem instala)."""
    a = Path(d) / "linux-firmware-20250101"
    for nome, texto in (("WHENCE", WHENCE), ("a/x.bin", "xxx"), ("LICENCE.a", "licenca a"),
                        ("iwlwifi-ab-c0-72.ucode", "72"), ("iwlwifi-ab-c0-77.ucode", "77"),
                        ("i915/kbl_dmc_ver1_04.bin", "dmc"), ("b/nome com espaco.bin", "espaco"),
                        ("LICENSE.b", "licenca b"), ("GPL-2", "gpl"), ("nvidia/tu102/gsp/x.bin", "gsp"),
                        ("nv/LICENCE.nv", "licenca nv"), ("e/y.bin", "y"), ("fora/solto.bin", "solto"),
                        ("c/um.bin", "um"), ("c/dois.bin", "dois"), ("d/firmware-5.bin", "f5"), ("f/z.bin", "z")) + tuple(
                        (f"intel/iwlwifi/iwlwifi-zz-b0-{v}", v) for v in ("fm-c0-98.ucode", "fm-c0-100.ucode",
                        "fm-c0-c98.ucode", "fm-c0-c101.ucode", "fm-c0.pnvm", "gf4-a0-100.ucode")):
        (a / nome).parent.mkdir(parents=True, exist_ok=True)
        (a / nome).write_text(texto)
    return a


def ko(caminho, campos, classe=64):
    """Modulo falso: um ELF so com a secao .modinfo, onde ficam as linhas firmware=... que o modinfo mostra."""
    modinfo = b"".join(c.encode() + b"\0" for c in campos)
    shstr = b"\0.modinfo\0.shstrtab\0"
    if classe == 64:
        cab, fmt, s = 64, "<IIQQQQIIQQ", 64
        e = b"\x7fELF" + bytes([2, 1, 1]) + bytes(9)
        e += struct.pack("<HHIQQQIHHHHHH", 1, 62, 1, 0, 0, cab + len(modinfo) + len(shstr), 0, cab, 0, 0, s, 3, 2)
    else:
        cab, fmt, s = 52, "<10I", 40
        e = b"\x7fELF" + bytes([1, 1, 1]) + bytes(9)
        e += struct.pack("<HHIIIIIHHHHHH", 1, 3, 1, 0, 0, cab + len(modinfo) + len(shstr), 0, cab, 0, 0, s, 3, 2)
    secoes = struct.pack(fmt, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
    secoes += struct.pack(fmt, 1, 1, 0, 0, cab, len(modinfo), 0, 0, 1, 0)
    secoes += struct.pack(fmt, 10, 3, 0, 0, cab + len(modinfo), len(shstr), 0, 0, 1, 0)
    Path(caminho).parent.mkdir(parents=True, exist_ok=True)
    Path(caminho).write_bytes(e + modinfo + shstr + secoes)


def escolhe(pedidos, lista=(), arch="x86_64"):
    with tempfile.TemporaryDirectory() as d:
        return ef.escolher(set(pedidos), arvore(d), list(lista), arch)


# --- a escolha
e = escolhe({"a/x.bin"})
caso("pedido direto", e.arquivos == {"a/x.bin"} and e.licencas == {"LICENCE.a"} and not e.faltando,
     f"(arquivos {e.arquivos}, licencas {e.licencas})")
e = escolhe({"l1"})
caso("atalho em cadeia", e.atalhos == {"l1": "l2", "l2": "a/x.bin"} and "a/x.bin" in e.arquivos,
     f"(atalhos {e.atalhos}, arquivos {e.arquivos})")
e = escolhe({"l3"})
caso("atalho sem alvo", e.faltando == {"l3"} and "l3" not in e.atalhos and not e.arquivos,
     f"(faltando {e.faltando}, atalhos {e.atalhos})")
e = escolhe({"nvidia/tu104/gsp/x.bin"})
caso("atalho de pasta", e.atalhos == {"nvidia/tu104/gsp": "../tu102/gsp"} and e.arquivos == {"nvidia/tu102/gsp/x.bin"}
     and e.licencas == {"nv/LICENCE.nv"}, f"(atalhos {e.atalhos}, arquivos {e.arquivos}, licencas {e.licencas})")
e = escolhe({"iwlwifi-ab-c0-89.ucode"})
caso("versao mais nova", e.arquivos == {"iwlwifi-ab-c0-77.ucode"} and not e.faltando,
     f"(arquivos {e.arquivos}, faltando {e.faltando})")
caso("licenca citada pelo nome do arquivo (GPL-2)", e.licencas == {"LICENSE.b", "GPL-2"}, f"(licencas {e.licencas})")
e = escolhe({"b/nome com espaco.bin"})
caso("nome com espaco, entre aspas no WHENCE", e.arquivos == {"b/nome com espaco.bin"}, f"(arquivos {e.arquivos})")
e32, e64 = escolhe({"nvidia/tu102/gsp/x.bin"}, ["-32 nvidia/tu1*/**"], "i686"), escolhe({"nvidia/tu102/gsp/x.bin"}, ["-32 nvidia/tu1*/**"])
caso("fora em 32 bits", e32.fora == {"nvidia/tu102/gsp/x.bin"} and not e32.arquivos and not e32.faltando
     and e64.arquivos == {"nvidia/tu102/gsp/x.bin"} and not e64.fora, f"(32: fora {e32.fora}; 64: arquivos {e64.arquivos})")
e = escolhe({"nvidia/tu104/gsp/x.bin"}, ["- nvidia/tu102/**"])
caso("fora pelo alvo final do atalho", e.fora == {"nvidia/tu104/gsp/x.bin"} and not e.atalhos and not e.arquivos,
     f"(fora {e.fora}, atalhos {e.atalhos})")
e = escolhe({"z/nao.bin", "qcom/coisa.mbn"}, ["- qcom/**"])
caso("o que a lista tira nao conta como falta", e.faltando == {"z/nao.bin"} and e.fora == {"qcom/coisa.mbn"},
     f"(faltando {e.faltando}, fora {e.fora})")
e = escolhe(set(), ["+ iwlwifi-ab-*", "+ l*"])
caso("+ inclui o que existe na arvore", e.arquivos == {"iwlwifi-ab-c0-72.ucode", "iwlwifi-ab-c0-77.ucode", "a/x.bin"}
     and e.atalhos == {"l1": "l2", "l2": "a/x.bin"} and not e.faltando, f"(arquivos {e.arquivos}, faltando {e.faltando})")
e = escolhe(set(), ["+ iwlwifi-ab-*", "- iwlwifi-ab-c0-72*"])
caso("- ganha do +", e.arquivos == {"iwlwifi-ab-c0-77.ucode"}, f"(arquivos {e.arquivos})")
caso("* nao passa de uma pasta para outra; ** passa", ef.casa("intel/ibt-*", "intel/ibt-1.sfi")
     and not ef.casa("intel/ibt-*", "intel/ibt-x/y.sfi") and ef.casa("ath11k/**", "ath11k/a/b.bin"))
e = escolhe({"c/*.bin"})
caso("pedido com curinga", e.arquivos == {"c/um.bin", "c/dois.bin"} and not e.faltando,
     f"(arquivos {e.arquivos}, faltando {e.faltando})")
e = escolhe({"z/*.bin"})
caso("curinga que nao acha nada falta", e.faltando == {"z/*.bin"}, f"(faltando {e.faltando})")
e = escolhe({"d/firmware-4.bin", "d/firmware-5.bin"})
caso("outra versao da mesma peca atende o pedido", e.arquivos == {"d/firmware-5.bin"} and not e.faltando,
     f"(arquivos {e.arquivos}, faltando {e.faltando})")
e = escolhe({"d/firmware-4.bin"})
caso("sem a outra versao escolhida, o pedido falta", e.faltando == {"d/firmware-4.bin"}, f"(faltando {e.faltando})")
e = escolhe({"iwlwifi-zz-a0-fm-b0-c99.ucode"})
z = "intel/iwlwifi/iwlwifi-zz-b0-"
caso("iwlwifi: outros passos do chip, na versao que o driver tenta (c99, 101, 100)",
     e.arquivos == {z + "fm-c0-100.ucode", z + "fm-c0.pnvm", z + "gf4-a0-100.ucode"}
     and set(e.atalhos) == {"iwlwifi-zz-b0-fm-c0-100.ucode", "iwlwifi-zz-b0-fm-c0.pnvm", "iwlwifi-zz-b0-gf4-a0-100.ucode"}
     and not e.faltando, f"(arquivos {sorted(e.arquivos)}, faltando {e.faltando})")
e = escolhe({"iwlwifi-zz-a0-hr-b0-100.ucode"})
caso("iwlwifi: outro radio do mesmo chip nao atende o pedido", e.faltando == {"iwlwifi-zz-a0-hr-b0-100.ucode"},
     f"(faltando {e.faltando}, trocados {e.trocados})")
e = escolhe({"iwlwifi-zz-a0-fm-b0-c99.ucode"}, ["-32 intel/iwlwifi/iwlwifi-zz-*"], "i686")
caso("iwlwifi: familia que a lista tira na de 32 nao conta como falta", e.fora == {"iwlwifi-zz-a0-fm-b0-c99.ucode"}
     and not e.faltando and not e.arquivos, f"(fora {e.fora}, faltando {e.faltando}, arquivos {e.arquivos})")
try:
    e = escolhe({"f/z.bin"})
    caso("licenca pela linha SPDX (LicenseRef-<arquivo>)", e.arquivos == {"f/z.bin"} and e.licencas == {"LICENCE.a"},
         f"(arquivos {e.arquivos}, licencas {e.licencas})")
except ef.NaoDistribuivel as erro:
    caso("licenca pela linha SPDX (LicenseRef-<arquivo>)", False, f"(levantou NaoDistribuivel: {erro})")
try:
    escolhe({"fora/solto.bin"})
    caso("fora do WHENCE", False, "(nao levantou NaoDistribuivel)")
except ef.NaoDistribuivel as erro:
    caso("fora do WHENCE", "fora/solto.bin" in str(erro), f"({erro})")
try:
    escolhe({"e/y.bin"})
    caso("licenca citada que nao existe", False, "(nao levantou NaoDistribuivel)")
except ef.NaoDistribuivel as erro:
    caso("licenca citada que nao existe", "LICENCE.sumiu" in str(erro), f"({erro})")
try:
    escolhe(set(), ["* coisa"])
    caso("linha errada na lista", False, "(nao levantou ValueError)")
except ValueError:
    caso("linha errada na lista", True)

# --- o modulo
with tempfile.TemporaryDirectory() as d:
    ko(f"{d}/m64.ko", ["license=GPL", "firmware=a/x.bin", "firmware=l1"])
    ko(f"{d}/m32.ko", ["firmware=l3", "author=x"], classe=32)
    caso("firmware de modulo de 64 e de 32 bits", ef.firmwares_do_modulo(f"{d}/m64.ko") == ["a/x.bin", "l1"]
         and ef.firmwares_do_modulo(f"{d}/m32.ko") == ["l3"],
         f"({ef.firmwares_do_modulo(f'{d}/m64.ko')}, {ef.firmwares_do_modulo(f'{d}/m32.ko')})")

# --- a construcao: pedidos dos modulos, copia, atalhos, licencas, relatorio e limpeza
with tempfile.TemporaryDirectory() as d:
    a = arvore(Path(d) / "build")   # como numa saida do Buildroot: build/linux-firmware-*, build/packages-file-list.txt
    alvo = Path(d) / "target"
    mods = alvo / "lib/modules/6.18.70"
    ko(mods / "kernel/drivers/x/placa.ko", ["firmware=l1", "firmware=z/nao.bin", "firmware=iwlwifi-ab-c0-89.ucode",
                                             "firmware=regulatory.db"])
    (mods / "modules.builtin.modinfo").write_bytes(b"i915.license=GPL\0i915.firmware=i915/kbl_dmc_ver1_04.bin\0")
    fw = alvo / "lib/firmware"
    for nome in ("velho.bin", "regulatory.db", "intel/sof/x.ri"):
        (fw / nome).parent.mkdir(parents=True, exist_ok=True)
        (fw / nome).write_text("antigo")
    (fw / "atalho-velho").symlink_to("velho.bin")
    donos = Path(d) / "build" / "packages-file-list.txt"
    donos.write_text("linux-firmware,./lib/firmware/velho.bin\nwireless-regdb,./lib/firmware/regulatory.db\n"
                     "sof-bin,./lib/firmware/intel/sof/x.ri\nbusybox,./bin/busybox\n")
    lista = Path(d) / "firmware-lista.txt"
    lista.write_text("# so um comentario\n")
    rel = Path(d) / "images/firmware.txt"
    rel.parent.mkdir()
    cmd = [sys.executable, str(SCRIPT), "--alvo", str(alvo), "--pacote", str(a), "--lista", str(lista),
           "--donos", str(donos), "--relatorio", str(rel)]
    r1 = subprocess.run(cmd, capture_output=True, text=True)
    r2 = subprocess.run(cmd, capture_output=True, text=True)   # de novo, sobre o que a primeira deixou
    caso("roda duas vezes seguidas", r1.returncode == 0 and r2.returncode == 0, f"({r1.stderr[-300:]} {r2.stderr[-300:]})")
    caso("embutido", (fw / "i915/kbl_dmc_ver1_04.bin").read_text() == "dmc")
    caso("atalhos instalados", os.readlink(fw / "l1") == "l2" and os.readlink(fw / "l2") == "a/x.bin"
         and (fw / "l1").read_text() == "xxx")
    caso("versao mais nova instalada", (fw / "iwlwifi-ab-c0-77.ucode").exists() and not (fw / "iwlwifi-ab-c0-72.ucode").exists())
    lic = alvo / "usr/share/licenses/linux-firmware"
    caso("licencas instaladas", sorted(p.name for p in lic.iterdir()) == ["GPL-2", "LICENCE.a", "LICENSE.b", "WHENCE"],
         f"({sorted(p.name for p in lic.iterdir()) if lic.exists() else 'sem a pasta'})")
    caso("limpeza", not (fw / "velho.bin").exists() and not os.path.lexists(fw / "atalho-velho")
         and (fw / "regulatory.db").exists() and (fw / "intel/sof/x.ri").exists())
    texto = rel.read_text() if rel.exists() else ""
    caso("relatorio", "escolhidos: 3 arquivos, 0 MB" in texto and "faltando: z/nao.bin (placa)" in texto, f"({texto!r})")
    caso("arquivo de outro pacote nao falta (regulatory.db do wireless-regdb)", "regulatory.db" not in texto, f"({texto!r})")

    # a conferencia da pasta de firmware (tests/conferir-firmware.py), nesta mesma saida
    def confere(*extra):
        r = subprocess.run([sys.executable, str(CONFERIR), d, *extra], capture_output=True, text=True)
        return r.returncode, r.stdout + r.stderr
    rc, saida = confere("--lista", str(lista))
    caso("conferencia: a pasta que o escolher deixou passa", rc == 0
         and "firmware: nenhum fora da lista, licencas presentes" in saida, f"(saida {rc}: {saida[-300:]!r})")
    (fw / "plantado.bin").write_text("x")
    rc, saida = confere("--lista", str(lista))
    caso("conferencia: arquivo fora do WHENCE", rc == 1 and "plantado.bin" in saida, f"(saida {rc}: {saida[-300:]!r})")
    (fw / "plantado.bin").unlink()
    (lic / "LICENCE.a").rename(Path(d) / "LICENCE.a")
    rc, saida = confere("--lista", str(lista))
    caso("conferencia: licenca que falta na imagem", rc == 1 and "LICENCE.a" in saida, f"(saida {rc}: {saida[-300:]!r})")
    (Path(d) / "LICENCE.a").rename(lic / "LICENCE.a")
    tirar = Path(d) / "tirar.txt"
    tirar.write_text("- a/**\n-32 i915/**\n")
    rc, saida = confere("--lista", str(tirar))
    rc32, saida32 = confere("--lista", str(tirar), "--arch", "i686")
    caso("conferencia: arquivo que a lista tira (e o -32 so na de 32)", rc == 1 and "a/x.bin" in saida
         and "i915/" not in saida and rc32 == 1 and "i915/kbl_dmc_ver1_04.bin" in saida32,
         f"(64: {saida[-200:]!r}; 32: {saida32[-200:]!r})")
    tirar.write_text("-arm i915/**\n")
    rc_arm, saida_arm = confere("--lista", str(tirar), "--arch", "arm64")
    rc_pc, saida_pc = confere("--lista", str(tirar))
    tirar.write_text("-32 i915/**\n")
    rc_arm32, saida_arm32 = confere("--lista", str(tirar), "--arch", "arm64")
    caso("conferencia: o -arm so no ARM, e o -32 nao vale no ARM", rc_arm == 1 and "i915/kbl_dmc_ver1_04.bin" in saida_arm
         and rc_pc == 0 and rc_arm32 == 0,
         f"(arm: {saida_arm[-200:]!r}; pc: {saida_pc[-200:]!r}; arm -32: {saida_arm32[-200:]!r})")
    ko(mods / "kernel/drivers/x/solto.ko", ["firmware=fora/solto.bin"])
    r3 = subprocess.run(cmd, capture_output=True, text=True)
    caso("a construcao para com arquivo fora do WHENCE", r3.returncode != 0 and "fora/solto.bin" in r3.stderr,
         f"(saida {r3.returncode}: {r3.stderr[-200:]!r})")

# --- o ARM: --arch arm64 pela linha de comando, como no post-build. As regras -32 nao valem; as -arm tiram so no ARM.
def roda_arch(arch, regra):
    """O escolher numa construcao que pede o firmware do i915 (embutido), com uma regra so na lista.
    Devolve (saida, o arquivo ficou na imagem?, o fim do stderr)."""
    with tempfile.TemporaryDirectory() as d:
        a = arvore(Path(d) / "build")
        alvo = Path(d) / "target"
        mods = alvo / "lib/modules/6.18.70"
        mods.mkdir(parents=True)
        (mods / "modules.builtin.modinfo").write_bytes(b"i915.firmware=i915/kbl_dmc_ver1_04.bin\0")
        donos = Path(d) / "build" / "packages-file-list.txt"
        donos.write_text("busybox,./bin/busybox\n")
        lista = Path(d) / "firmware-lista.txt"
        lista.write_text(regra + "\n")
        r = subprocess.run([sys.executable, str(SCRIPT), "--alvo", str(alvo), "--pacote", str(a), "--lista", str(lista),
                            "--donos", str(donos), "--arch", arch, "--relatorio", str(Path(d) / "firmware.txt")],
                           capture_output=True, text=True)
        return r.returncode, (alvo / "lib/firmware/i915/kbl_dmc_ver1_04.bin").exists(), r.stderr[-300:]


r = roda_arch("arm64", "-32 i915/**")
caso("arm64_32_nao_tira: regra -32 com --arch arm64, o arquivo fica", r[:2] == (0, True), f"({r})")
r = roda_arch("arm64", "-arm i915/**")
caso("arm64_tira_arm: regra -arm com --arch arm64, o arquivo sai", r[:2] == (0, False), f"({r})")
r64, r32 = roda_arch("x86_64", "-arm i915/**"), roda_arch("i686", "-arm i915/**")
caso("pc_ignora_arm: regra -arm com --arch x86_64 e com i686, o arquivo fica",
     r64[:2] == (0, True) and r32[:2] == (0, True), f"(64: {r64}; 32: {r32})")

# --- firmwares avulsos de uma etiqueta mais nova do linux-firmware: o external.mk, o .hash e o trecho do WHENCE
mk = (RAIZ / "external" / "external.mk").read_text(encoding="utf-8")
etiqueta = re.search(r"^TOS_FIRMWARE_ETIQUETA = (\d{8})$", mk, re.M)
bloco = re.search(r"^TOS_FIRMWARE_AVULSO = ((?:[^\n]*\\\n)*[^\n]*)$", mk, re.M)
avulsos = set(bloco.group(1).replace("\\\n", " ").split()) if bloco else set()
nomes = sorted(posixpath.basename(a) for a in avulsos)
trecho = RAIZ / "external" / "board" / "common" / f"firmware-{etiqueta.group(1) if etiqueta else ''}.whence"
hashes = RAIZ / "external" / "board" / "common" / "patches" / "linux-firmware" / "linux-firmware.hash"
juntos = bool(etiqueta and avulsos) and trecho.exists() and hashes.exists()
caso("avulsos: a etiqueta e a lista no external.mk, o trecho do WHENCE e o .hash", juntos,
     f"(etiqueta {etiqueta and etiqueta.group(1)}, avulsos {sorted(avulsos)}, trecho {trecho.exists()}, hash {hashes.exists()})")
if juntos:
    with tempfile.TemporaryDirectory() as d:
        (Path(d) / "WHENCE").write_bytes(trecho.read_bytes())
        wh = ef.le_whence(Path(d))
    caso("avulsos: cada um com File: no trecho do WHENCE, e so eles", wh.arquivos == avulsos, f"(trecho {sorted(wh.arquivos)})")
    caso("avulsos: cada secao do trecho cita a licenca", len(wh.paragrafos) > 1 and all(p.strip() for p in wh.paragrafos[1:]),
         f"({wh.paragrafos})")
    com_hash = sorted(l.split()[2] for l in hashes.read_text(encoding="utf-8").splitlines() if l.startswith("sha256"))
    caso("avulsos: cada um com sha256, e so eles", com_hash == nomes, f"(hash {com_hash}, avulsos {nomes})")
    caso("avulsos: nomes que nao se repetem nem batem com o WHENCE e as licencas (o check-hash compara pelo nome)",
         len(set(nomes)) == len(nomes) and not any(n == "WHENCE" or n.startswith(("LICENCE", "LICENSE")) for n in nomes),
         f"({nomes})")

print("firmware: escolha testada" if falhas == 0 else f"firmware: {falhas} falha(s)")
sys.exit(1 if falhas else 0)
