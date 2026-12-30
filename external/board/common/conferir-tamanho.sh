#!/bin/sh
# ScrapCade OS: o sistema cabe na particao? A soma de tos.squashfs, bzImage e initrd.gz (na versao de 32 bits,
# tos-32.squashfs, bzImage-32 e initrd-32.gz) fica em ate 950000000 bytes: assim a particao de 2 GB guarda a versao nova
# e a anterior, e a volta automatica continua possivel. Sai 1 acima disso ou com um arquivo faltando, e a construcao para.
#   sh conferir-tamanho.sh <pasta>        (o post-image-efi.sh chama sobre images/atualizacao)
LIMITE=950000000
P=${1:?uso: conferir-tamanho.sh <pasta>}
s=""
[ -e "$P/tos-32.squashfs" ] && [ ! -e "$P/tos.squashfs" ] && s=-32
total=0; falta=0
for f in "tos$s.squashfs" "bzImage$s" "initrd$s.gz"; do
  if [ -f "$P/$f" ]; then total=$((total + $(stat -c %s "$P/$f"))); else echo "falta: $f"; falta=1; fi
done
[ $falta = 0 ] || exit 1
echo "tamanho: $total bytes (limite $LIMITE)"
[ $total -le $LIMITE ] || { echo "tamanho: passou do limite em $((total - LIMITE)) bytes"; exit 1; }
exit 0
