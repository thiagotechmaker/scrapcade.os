#!/bin/sh
# ScrapCade OS: o sistema cabe na particao? A soma de tos.squashfs, bzImage e initrd.gz (na versao de 32 bits,
# tos-32.squashfs, bzImage-32 e initrd-32.gz; no ARM, tos-arm64.squashfs e a partida da placa,
# partida-arm64-<familia>.tar.gz) fica em ate 950000000 bytes: assim a particao de 2 GB guarda a versao nova e a
# anterior, e a volta automatica continua possivel (no cartao do ARM, as duas pastas cabem mesmo com a partida
# descompactada). Sai 1 acima disso ou com um arquivo faltando, e a construcao para.
#   sh conferir-tamanho.sh <pasta>        (os post-image do PC e do Raspberry chamam sobre images/atualizacao)
LIMITE=950000000
P=${1:?uso: conferir-tamanho.sh <pasta>}
total=0; falta=0
soma() {   # soma <arquivo> <nome>: o tamanho entra na conta; sem o arquivo, diz o que falta
  if [ -f "$1" ]; then total=$((total + $(stat -c %s "$1"))); else echo "falta: $2"; falta=1; fi
}
if [ -e "$P/tos-arm64.squashfs" ] && [ ! -e "$P/tos.squashfs" ]; then
  # ARM: o sistema, um so para todo ARM, e a partida de cada familia de placa
  soma "$P/tos-arm64.squashfs" tos-arm64.squashfs
  achou=""
  for f in "$P"/partida-arm64-*.tar.gz; do
    [ -f "$f" ] && { soma "$f" "${f##*/}"; achou=1; }
  done
  [ -n "$achou" ] || { echo "falta: partida-arm64-*.tar.gz"; falta=1; }
else
  s=""
  [ -e "$P/tos-32.squashfs" ] && [ ! -e "$P/tos.squashfs" ] && s=-32
  for f in "tos$s.squashfs" "bzImage$s" "initrd$s.gz"; do soma "$P/$f" "$f"; done
fi
[ $falta = 0 ] || exit 1
echo "tamanho: $total bytes (limite $LIMITE)"
[ $total -le $LIMITE ] || { echo "tamanho: passou do limite em $((total - LIMITE)) bytes"; exit 1; }
exit 0
