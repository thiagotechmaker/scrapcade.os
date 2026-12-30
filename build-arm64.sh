#!/bin/bash
# Compila o ScrapCade OS para ARM de 64 bits (Raspberry Pi 4 e 5). Uso: bash build-arm64.sh [BUILD_ID da versao de 64 bits]
# Com o BUILD_ID, as compilacoes saem com o mesmo numero e vao juntas na mesma versao publicada.
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
TOS=$(cd "$(dirname "$0")" && pwd)
OUT=$TOS/output/arm64
LOG=$OUT/build.log
mkdir -p "$OUT"
[ -n "$1" ] && export TOS_BUILD_ID=$1
# arquivos editados pelo Windows (\\wsl$) perdem o +x: devolve a permissao que o git registra
git -C "$TOS" ls-files -s | awk '$1=="100755"{print $4}' | (cd "$TOS" && xargs -r -d '\n' chmod +x)
{
  date
  make -C "$TOS/buildroot" BR2_EXTERNAL="$TOS/external" O="$OUT" tos_arm64_defconfig
  # pacotes em paralelo (BR2_PER_PACKAGE_DIRECTORIES): usa todos os nucleos
  make -j"$(nproc)" -C "$TOS/buildroot" BR2_EXTERNAL="$TOS/external" O="$OUT"
  echo "EXIT=$?"
  date
} > "$LOG" 2>&1
tail -3 "$LOG"
