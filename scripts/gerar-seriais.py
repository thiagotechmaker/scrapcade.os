#!/usr/bin/env python3
# ScrapCade OS: indice de codigos de disco para nomes de jogos (data/seriais.idx do menu).
#
# Uso: python3 -I scripts/gerar-seriais.py <pasta dos .dat> <saida.idx>
#
# Le os .dat do Redump que o libretro-database guarda em metadat/redump/ (formato clrmamepro), numa versao fixa:
# https://github.com/libretro/libretro-database, commit 78e7c2022fae3416dd02092ebe3c8b317f389998.
# Os dados sao do libretro-database, sob a licenca CC BY-SA 4.0.
#
# Saida: gzip com linhas "console<TAB>CODIGO<TAB>nome", em ordem de console e codigo. Para o mesmo console e codigo,
# fica o primeiro nome em ordem alfabetica. O gzip sai sem data e sem nome, para dar os mesmos bytes a cada vez.
# So usa a biblioteca padrao do Python.
import gzip
import os
import re
import sys

# arquivo .dat -> console do ScrapCade; arquivo que falta e pulado
ARQUIVOS = {
    'Sony - PlayStation.dat': 'psx',
    'Sony - PlayStation 2.dat': 'ps2',
    'Sega - Saturn.dat': 'saturn',
    'Sega - Mega-CD - Sega CD.dat': 'segacd',
}

# texto entre aspas, um parentese ou uma palavra solta
TOKEN = re.compile(r'"([^"]*)"|([()])|([^\s()"]+)')


def jogos(texto):
    """Cada bloco game ( ... ): o name do proprio jogo (nao o do rom de dentro) e os serial."""
    fichas = [(m.group(1) is not None, m.group(1) if m.group(1) is not None else (m.group(2) or m.group(3)))
              for m in TOKEN.finditer(texto)]
    nivel, atual, k = 0, None, 0
    while k < len(fichas):
        aspas, t = fichas[k]
        if not aspas and t == '(':
            nivel += 1
        elif not aspas and t == ')':
            nivel -= 1
            if nivel == 0 and atual is not None:
                yield atual
                atual = None
        elif nivel == 0 and not aspas and t == 'game':
            atual = {'name': None, 'serial': []}
        elif atual is not None and not aspas and k + 1 < len(fichas) and fichas[k + 1][0]:
            valor = fichas[k + 1][1]
            if t == 'name' and nivel == 1:
                atual['name'] = valor
            elif t == 'serial':
                atual['serial'].append(valor)
            k += 1
        k += 1


def main():
    if len(sys.argv) != 3:
        sys.exit('uso: gerar-seriais.py <pasta dos .dat> <saida.idx>')
    pasta, saida = sys.argv[1], sys.argv[2]
    nomes = {}   # (console, codigo) -> conjunto de nomes
    for arquivo, console in ARQUIVOS.items():
        caminho = os.path.join(pasta, arquivo)
        if not os.path.isfile(caminho):
            continue
        with open(caminho, encoding='utf-8', errors='replace') as f:
            texto = f.read()
        antes = len(nomes)
        for jogo in jogos(texto):
            if not jogo['name']:
                continue
            for serial in jogo['serial']:
                for codigo in serial.split(','):
                    codigo = codigo.strip().upper()
                    if codigo:
                        nomes.setdefault((console, codigo), set()).add(jogo['name'])
        print(f'{console}: {len(nomes) - antes} códigos')
    linhas = ''.join(f'{console}\t{codigo}\t{min(n)}\n' for (console, codigo), n in sorted(nomes.items()))
    if os.path.dirname(saida):
        os.makedirs(os.path.dirname(saida), exist_ok=True)
    with open(saida, 'wb') as f, gzip.GzipFile(filename='', mode='wb', fileobj=f, mtime=0) as z:
        z.write(linhas.encode('utf-8'))


if __name__ == '__main__':
    main()
