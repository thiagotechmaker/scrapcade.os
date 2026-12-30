#!/bin/sh
# ScrapCade: monta o initrd de PC e ARM: o busybox, o carregador e as bibliotecas que ele pede, o init, a atualizacao
# A/B e a logo com a barra. Grava o cpio (newc) com gzip -9.
#   sh montar-initrd.sh <TARGET_DIR> <saida.gz> [arquivo extra...]
# Os arquivos extras vao para a raiz do initrd (o cartao.sh do ARM). A montagem fica em $BUILD_DIR/tos-initramfs, com
# o ambiente que o Buildroot passa ao post-image de cada placa.
set -e
D=$(dirname "$0")
USO="uso: montar-initrd.sh <TARGET_DIR> <saida.gz> [arquivo extra...]"
TARGET_DIR=${1:?$USO}
SAIDA=${2:?$USO}
shift 2
: "${BUILD_DIR:?montar-initrd.sh: falta o BUILD_DIR do Buildroot}"
I=$BUILD_DIR/tos-initramfs
rm -rf "$I"
mkdir -p "$I/bin" "$I/lib" "$I/dev" "$I/proc" "$I/sys"
ln -s lib "$I/lib64"          # x86_64 procura as bibliotecas em /lib64
cp "$TARGET_DIR/bin/busybox" "$I/bin/"
cp -L "$TARGET_DIR/lib/$(cd "$TARGET_DIR/lib" && ls ld-linux*.so.* | head -1)" "$I/lib/"   # 64 bits: ld-linux-x86-64; 32: ld-linux.so.2; ARM: ld-linux-aarch64
# as bibliotecas que o busybox pede (e as que elas pedem): a lista muda conforme a compilacao (o de 32 bits pede a libtirpc)
falta="$TARGET_DIR/bin/busybox"
while [ -n "$falta" ]; do
  prox=""
  for f in $falta; do
    for l in $(readelf -d "$f" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'); do
      [ -e "$I/lib/$l" ] && continue
      o=$(ls "$TARGET_DIR/lib/$l" "$TARGET_DIR/usr/lib/$l" 2>/dev/null | head -1)
      [ -n "$o" ] || { echo "initrd: falta $l"; exit 1; }
      cp -L "$o" "$I/lib/"; prox="$prox $I/lib/$l"
    done
  done
  falta=$prox
done
ls "$I/lib"
cp "$D/initramfs/init" "$I/init"
cp "$D/initramfs/atualizacao.sh" "$I/atualizacao.sh"   # a atualizacao A/B, lida pelo init
cp "$D/initramfs/logo32.raw" "$D/initramfs/logo16.raw" "$D/initramfs/barra32.raw" "$D/initramfs/barra16.raw" "$I/"   # logo e barra animadas pelo initrd
for f in "$@"; do cp "$f" "$I/"; done   # os extras de cada placa
chmod 755 "$I/init"
( cd "$I" && find . | cpio -o -H newc --quiet | gzip -9 ) > "$SAIDA"
