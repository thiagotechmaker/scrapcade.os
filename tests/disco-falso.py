#!/usr/bin/env python3
# Imagem falsa de CD/DVD para a bateria do leitor (tests/testar-disco.sh), sem nada de jogo de verdade: 1 MB com o
# que o menu procura em cada tipo de disco, nas posicoes que o external/package/scrapcade/src/disco.h le.
#   python3 -I tests/disco-falso.py <saida.iso> <psx|ps2|filme|segacd|saturn> [codigo]
# ISO9660: o descritor no setor 16, o terminador no 17, a raiz no 18 e os arquivos a partir do 19.
import struct
import sys

SETOR = 2048
SETORES = 512   # 1 MB
CODIGO_PADRAO = {'psx': 'SLUS-99999', 'ps2': 'SLUS-29999', 'segacd': 'T-99999', 'saturn': 'MK-99999'}


def ambos16(v):
    return struct.pack('<H', v) + struct.pack('>H', v)


def ambos32(v):
    return struct.pack('<I', v) + struct.pack('>I', v)


def texto(s, n):
    return s.encode('ascii').ljust(n, b' ')[:n]


def registro(nome, inicio, tamanho, pasta):
    """Uma entrada de pasta do ISO9660. nome em bytes: b'\\x00' e a propria pasta, b'\\x01' a de cima."""
    tam = 33 + len(nome) + (1 if len(nome) % 2 == 0 else 0)   # o registro tem tamanho par
    r = (bytes([tam, 0]) + ambos32(inicio) + ambos32(tamanho) + bytes(7) + bytes([2 if pasta else 0, 0, 0]) +
         ambos16(1) + bytes([len(nome)]) + nome)
    return r.ljust(tam, b'\x00')


def pasta(propria, de_cima, entradas):
    s = registro(b'\x00', propria, SETOR, True) + registro(b'\x01', de_cima, SETOR, True) + b''.join(entradas)
    assert len(s) <= SETOR
    return s.ljust(SETOR, b'\x00')


def arquivo_do_codigo(codigo):
    """SLUS-99999 -> SLUS_999.99 (o nome do executavel no disco, como no SYSTEM.CNF de verdade)."""
    letras, numero = codigo.split('-')
    return f'{letras}_{numero[:3]}.{numero[3:]}'


def main():
    if len(sys.argv) < 3 or sys.argv[2] not in ('psx', 'ps2', 'filme', 'segacd', 'saturn'):
        sys.exit('uso: disco-falso.py <saida.iso> <psx|ps2|filme|segacd|saturn> [codigo]')
    saida, tipo = sys.argv[1], sys.argv[2]
    codigo = sys.argv[3] if len(sys.argv) > 3 else CODIGO_PADRAO.get(tipo, '')
    img = bytearray(SETORES * SETOR)
    sistema, raiz = '', []
    if tipo in ('psx', 'ps2'):
        sistema = 'PLAYSTATION'
        chave, aparelho = ('BOOT2', 'cdrom0') if tipo == 'ps2' else ('BOOT', 'cdrom')
        cnf = f'{chave} = {aparelho}:\\{arquivo_do_codigo(codigo)};1\r\nVMODE = NTSC\r\n'.encode('ascii')
        img[19 * SETOR:19 * SETOR + len(cnf)] = cnf
        raiz.append(registro(b'SYSTEM.CNF;1', 19, len(cnf), False))
    elif tipo == 'filme':
        img[19 * SETOR:20 * SETOR] = pasta(19, 18, [])
        raiz.append(registro(b'VIDEO_TS', 19, SETOR, True))
    elif tipo == 'segacd':   # Sega CD: o cabecalho no setor 0
        img[0:16] = b'SEGADISCSYSTEM  '
        img[0x150:0x155] = b'TESTE'
        gm = f'GM {codigo.ljust(8)[:8]}-00'.encode('ascii')
        img[0x180:0x180 + len(gm)] = gm
    else:   # Saturn: o cabecalho no setor 0 (codigo em 0x20, regioes em 0x40, titulo em 0x60)
        img[0:16] = b'SEGA SEGASATURN '
        img[0x20:0x2A] = texto(codigo, 10)
        img[0x40:0x50] = texto('JTUE', 16)
        img[0x60:0xD0] = texto('TESTE', 112)
    d = bytearray(SETOR)   # descritor primario
    d[0], d[1:6], d[6] = 1, b'CD001', 1
    d[8:40] = texto(sistema, 32)
    d[40:72] = texto('TESTE', 32)
    d[80:88] = ambos32(SETORES)
    d[120:124], d[124:128], d[128:132] = ambos16(1), ambos16(1), ambos16(SETOR)
    d[156:190] = registro(b'\x00', 18, SETOR, True)
    d[881] = 1
    img[16 * SETOR:17 * SETOR] = d
    t = bytearray(SETOR)   # terminador
    t[0], t[1:6], t[6] = 255, b'CD001', 1
    img[17 * SETOR:18 * SETOR] = t
    img[18 * SETOR:19 * SETOR] = pasta(18, 18, raiz)
    with open(saida, 'wb') as f:
        f.write(img)


main()
