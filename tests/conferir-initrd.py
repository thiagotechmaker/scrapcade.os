#!/usr/bin/env python3
"""Confere o initrd.gz do ScrapCade no formato que o nucleo le:
- na frente, um cpio newc sem compressao com kernel/x86/microcode/GenuineIntel.bin e AuthenticAMD.bin, com esses
  nomes (o nucleo compara o comeco do nome: com ./ na frente ele nao acha);
- GenuineIntel.bin: correcoes inteiras (cabecalho de 48 bytes; tamanho 0 quer dizer 2000 bytes de dados e 2048 no
  total; soma zero) e nenhuma assinatura de um modelo de --fora, nem na tabela estendida;
- AuthenticAMD.bin: conteineres do AMD (DMA\\0, tabela de equivalencia e correcoes), um atras do outro;
- depois dos zeros de alinhamento, o cpio com gzip, com o init e o atualizacao.sh;
- com --alvo, as licencas do microcodigo no sistema;
- com --arch i686 (a versao de 32 bits), so o microcodigo ate 2015: Intel da familia 0f e da 06 abaixo do modelo 4e
  (tambem na tabela estendida), AMD ate a familia 16h; com --arch x86_64 (o padrao), tem de ter o de 2015 em diante
  (algum Intel da familia 06 a partir do modelo 4e e alguma familia AMD a partir da 17h).
Uso: conferir-initrd.py <initrd.gz> --fora <microcodigo-fora.txt> [--alvo <target>] [--arch {x86_64,i686}]"""
import argparse
import re
import struct
import sys
import zlib
from pathlib import Path

PASTA = "kernel/x86/microcode/"
INTEL, AMD = PASTA + "GenuineIntel.bin", PASTA + "AuthenticAMD.bin"
LICENCAS = ("usr/share/licenses/intel-microcode/license", "usr/share/licenses/linux-firmware/LICENSE.amd-ucode")


def le_cpio(dados, p=0):
    """{nome: (modo, conteudo)} do cpio newc que comeca no byte p, e o byte onde ele acaba; ValueError se quebrado."""
    arquivos = {}
    while True:
        cab = dados[p:p + 110]
        if len(cab) < 110 or cab[:6] not in (b"070701", b"070702"):
            raise ValueError(f"cpio quebrado no byte {p}")
        try:
            campos = [int(cab[6 + 8 * i:14 + 8 * i], 16) for i in range(13)]
        except ValueError:
            raise ValueError(f"cabecalho de cpio estragado no byte {p}") from None
        modo, tamanho, tam_nome = campos[1], campos[6], campos[11]
        nome = dados[p + 110:p + 110 + tam_nome].rstrip(b"\0").decode("utf-8", "replace")
        ini = (p + 110 + tam_nome + 3) & ~3
        if ini + tamanho > len(dados):
            raise ValueError(f"cpio cortado em {nome}")
        p = (ini + tamanho + 3) & ~3
        if nome == "TRAILER!!!":
            return arquivos, p
        arquivos[nome] = (modo, dados[ini:ini + tamanho])


def modelo(sig):
    """Familia e modelo ('06-8e') de uma assinatura do CPUID, como no nome dos arquivos da Intel."""
    fam, mod = (sig >> 8) & 0xF, (sig >> 4) & 0xF
    if fam in (6, 0xF):
        mod |= ((sig >> 16) & 0xF) << 4
    if fam == 0xF:
        fam += (sig >> 20) & 0xFF
    return f"{fam:02x}-{mod:02x}"


def intel(blob):
    """{modelo: {assinaturas como '06-8e-0a'}} das correcoes do GenuineIntel.bin (com as da tabela estendida), e os
    problemas achados."""
    modelos, problemas, p = {}, [], 0
    while p < len(blob):
        if len(blob) - p < 48:
            return modelos, problemas + [f"GenuineIntel.bin: {len(blob) - p} bytes soltos no fim"]
        ver, _, _, sig, _, carregador, _, tdados, total = struct.unpack_from("<9I", blob, p)
        tdados, total = tdados or 2000, total or 2048
        if ver != 1 or carregador != 1 or tdados % 4 or total < 48 + tdados or p + total > len(blob):
            return modelos, problemas + [f"GenuineIntel.bin: correcao estragada ou cortada no byte {p}"]
        if sum(struct.unpack_from(f"<{(48 + tdados) // 4}I", blob, p)) & 0xFFFFFFFF:
            problemas.append(f"GenuineIntel.bin: soma errada na correcao do byte {p}")
        sigs, resto = [sig], total - 48 - tdados
        if resto:
            e = p + 48 + tdados
            n = struct.unpack_from("<I", blob, e)[0] if resto >= 20 else -1
            if n < 0 or 20 + 12 * n > resto:
                return modelos, problemas + [f"GenuineIntel.bin: tabela estendida estragada no byte {e}"]
            sigs += [struct.unpack_from("<I", blob, e + 20 + 12 * i)[0] for i in range(n)]
        for s in sigs:
            modelos.setdefault(modelo(s), set()).add(f"{modelo(s)}-{s & 0xF:02x}")
        p += total
    return modelos, problemas


def familia_amd(sig):
    """A familia de uma assinatura do CPUID da AMD: a base, mais a estendida quando a base e 0xf."""
    fam = (sig >> 8) & 0xF
    return fam + ((sig >> 20) & 0xFF) if fam == 0xF else fam


def amd(blob):
    """As familias das tabelas de equivalencia do AuthenticAMD.bin, e os problemas achados: vazio, conteiner sem DMA\\0
    ou sem tabela de equivalencia, secao desconhecida, cortado."""
    familias = set()
    if not blob:
        return familias, ["AuthenticAMD.bin vazio"]
    p = 0
    while p < len(blob):
        if blob[p:p + 4] != b"DMA\0":
            return familias, [f"AuthenticAMD.bin: sem DMA\\0 no comeco do conteiner do byte {p}"]
        if p + 12 > len(blob):
            return familias, ["AuthenticAMD.bin cortado"]
        tipo, tam = struct.unpack_from("<II", blob, p + 4)
        if tipo != 0 or not tam:
            return familias, [f"AuthenticAMD.bin: conteiner sem a tabela de equivalencia no byte {p}"]
        if p + 12 + tam > len(blob):
            return familias, ["AuthenticAMD.bin cortado"]
        # a tabela: entradas de 16 bytes (<IIIHH), a primeira e a assinatura do CPUID; acaba na entrada zero
        for e in range(p + 12, p + 12 + tam - 15, 16):
            sig = struct.unpack_from("<I", blob, e)[0]
            if not sig:
                break
            familias.add(familia_amd(sig))
        p += 12 + tam
        while p + 8 <= len(blob) and blob[p:p + 4] != b"DMA\0":
            tipo, tam = struct.unpack_from("<II", blob, p)
            if tipo != 1:
                return familias, [f"AuthenticAMD.bin: secao desconhecida no byte {p}"]
            p += 8 + tam
    return familias, ([] if p == len(blob) else ["AuthenticAMD.bin cortado"])


def intel_ate_2015(m):
    """Se o modelo Intel ('06-4d') vai na versao de 32 bits: a familia 0f e a 06 abaixo do modelo 4e (o Skylake, de
    2015, e o primeiro que fica de fora)."""
    return m.startswith("0f-") or (m.startswith("06-") and int(m[3:], 16) < 0x4E)


def le_fora(caminho):
    """Os modelos ('06-ad') da lista; o que vem depois de # e comentario."""
    fora = set()
    for linha in Path(caminho).read_text(encoding="utf-8").splitlines():
        campo = linha.split("#", 1)[0].strip()
        if campo:
            if not re.fullmatch(r"[0-9a-f]{2}-[0-9a-f]{2}", campo):
                sys.exit(f"{caminho}: linha que nao e um modelo: {linha}")
            fora.add(campo)
    return fora


def problemas(initrd, fora, alvo=None, arch="x86_64"):
    """Os problemas do initrd e quantos modelos Intel o microcodigo tem."""
    dados = Path(initrd).read_bytes()
    achados, n, uc, fim = [], 0, {}, 0
    if dados[:6] in (b"070701", b"070702"):
        try:
            uc, fim = le_cpio(dados)
        except ValueError as e:
            return [f"microcodigo: {e}"], 0
    for nome in (INTEL, AMD):
        if nome not in uc or uc[nome][0] & 0o170000 != 0o100000:
            dica = f" (esta como ./{nome}, que o nucleo nao acha)" if "./" + nome in uc else ""
            achados.append(f"falta: {nome}{dica}")
    if INTEL in uc:
        modelos, p = intel(uc[INTEL][1])
        achados += p
        n = len(modelos)
        if not modelos and not p:
            achados.append("GenuineIntel.bin sem nenhuma correcao")
        achados += [f"modelo de servidor no microcodigo: {m} ({', '.join(sorted(modelos[m]))})"
                    for m in sorted(set(modelos) & fora)]
        if arch == "i686":
            achados += [f"microcodigo novo demais para a versao de 32 bits: {m} ({', '.join(sorted(modelos[m]))})"
                        for m in sorted(modelos) if not intel_ate_2015(m)]
        elif modelos and not p and not any(m.startswith("06-") and not intel_ate_2015(m) for m in modelos):
            achados.append("falta o microcodigo Intel de 2015 em diante")
    if AMD in uc:
        familias, p = amd(uc[AMD][1])
        achados += p
        if arch == "i686":
            achados += [f"microcodigo AMD novo demais para a versao de 32 bits: familia {f:02x}h"
                        for f in sorted(familias) if f >= 0x17]
        elif not p and not any(f >= 0x17 for f in familias):
            achados.append("falta o microcodigo AMD de 2017 em diante")
    while fim < len(dados) and dados[fim] == 0:
        fim += 1
    if dados[fim:fim + 2] != b"\x1f\x8b":
        achados.append(f"sem o cpio com gzip depois do microcodigo (byte {fim})")
    else:
        z = zlib.decompressobj(16 + zlib.MAX_WBITS)
        try:
            interno = z.decompress(dados[fim:])
            if not z.eof:
                raise ValueError("gzip cortado")
            arquivos, _ = le_cpio(interno)
        except (zlib.error, ValueError) as e:
            achados.append(f"cpio com gzip quebrado: {e}")
        else:
            nomes = {k[2:] if k.startswith("./") else k for k in arquivos}
            achados += [f"falta no initrd: {x}" for x in ("init", "atualizacao.sh") if x not in nomes]
    if alvo is not None:
        achados += [f"licenca que falta no sistema: {lic}" for lic in LICENCAS if not (Path(alvo) / lic).is_file()]
    return achados, n


def main():
    ap = argparse.ArgumentParser(description="Confere o microcodigo na frente do initrd e o initrd com gzip")
    ap.add_argument("initrd")
    ap.add_argument("--fora", required=True, help="microcodigo-fora.txt: os modelos que nao vao")
    ap.add_argument("--alvo", help="a pasta target, para conferir as licencas do microcodigo")
    ap.add_argument("--arch", choices=("x86_64", "i686"), default="x86_64",
                    help="i686: so o microcodigo ate 2015; x86_64 (o padrao): tem de ter o de 2015 em diante")
    a = ap.parse_args()
    achados, n = problemas(a.initrd, le_fora(a.fora), a.alvo, a.arch)
    if achados:
        for x in achados[:40]:
            print(x)
        print(f"initrd: {len(achados)} problema(s)")
        return 1
    ate = " ate 2015" if a.arch == "i686" else ""
    print(f"initrd: microcodigo intel ({n} modelos) e amd{ate}, sem servidor; init e atualizacao.sh presentes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
