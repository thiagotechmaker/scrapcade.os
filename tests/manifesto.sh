#!/bin/bash
# ScrapCade: o conteudo de uma pasta numa lista, para conferir que duas compilacoes deram o mesmo resultado (o "PC
# igual" do plano da v0.26): o sha256 de cada arquivo e o alvo de cada atalho, em ordem de caminho. Ficam de fora o
# etc/os-release e o etc/issue, que levam o numero e a versao da compilacao.
#   bash tests/manifesto.sh <pasta>
#   linha de arquivo: <sha256>  ./caminho        linha de atalho: -> <alvo>  ./caminho
set -eo pipefail
[ -d "${1:-}" ] || { echo "uso: bash tests/manifesto.sh <pasta>" >&2; exit 2; }
cd "$1"
export LC_ALL=C
TAB=$(printf '\t')
{
  find . -type f ! -path ./etc/os-release ! -path ./etc/issue -print0 | xargs -0 -r sha256sum |
    awk '{ h = $1; c = substr($0, length(h) + 3); printf "%s\t%s  %s\n", c, h, c }'
  find . -type l -printf '%p\t-> %l  %p\n'
} | sort -t "$TAB" -k1,1 | cut -f2-
