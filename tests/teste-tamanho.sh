#!/bin/sh
# O limite de tamanho do sistema (external/board/common/conferir-tamanho.sh), sem QEMU, no PC que compila e no CI:
# sh tests/teste-tamanho.sh. Cada caso monta uma pasta como a images/atualizacao com arquivos esparsos (truncate), que
# tem o tamanho pedido sem ocupar o disco.
cd "$(dirname "$0")/.." || exit 1
C=$PWD/external/board/common/conferir-tamanho.sh
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
pasta() {   # pasta <arquivo=bytes>...: pasta nova com cada arquivo do tamanho dado
  P=$(mktemp -d "$T/pasta.XXXXXX")
  for a in "$@"; do truncate -s "${a#*=}" "$P/${a%%=*}"; done
}
roda() { saida=$(sh "$C" "$P" 2>&1); volta=$?; }
falhas=0
confere() { if eval "$2"; then :; else echo "falhou: $1 (saiu $volta: $saida)"; falhas=$((falhas + 1)); fi; }

# 64 bits no limite: 900000000 + 49999999 + 1
pasta tos.squashfs=900000000 bzImage=49999999 initrd.gz=1; roda
confere no_limite '[ $volta = 0 ] && echo "$saida" | grep -qx "tamanho: 950000000 bytes (limite 950000000)"'

# um byte acima do limite
pasta tos.squashfs=900000000 bzImage=49999999 initrd.gz=2; roda
confere um_byte_acima '[ $volta = 1 ]'

# sem o initrd
pasta tos.squashfs=900000000 bzImage=49999999; roda
confere sem_initrd '[ $volta = 1 ] && echo "$saida" | grep -qx "falta: initrd.gz"'

# 32 bits: os mesmos arquivos com -32 no nome (o post-image-efi.sh os renomeia)
pasta tos-32.squashfs=900000000 bzImage-32=49999999 initrd-32.gz=1; roda
confere 32_no_limite '[ $volta = 0 ] && echo "$saida" | grep -qx "tamanho: 950000000 bytes (limite 950000000)"'
pasta tos-32.squashfs=900000000 bzImage-32=49999999 initrd-32.gz=2; roda
confere 32_um_byte_acima '[ $volta = 1 ]'
pasta tos-32.squashfs=900000000 bzImage-32=49999999; roda
confere 32_sem_initrd '[ $volta = 1 ] && echo "$saida" | grep -qx "falta: initrd-32.gz"'

# ARM de 64 bits: o sistema e a partida da placa (tos-arm64.squashfs e partida-arm64-<familia>.tar.gz, do post-image
# do Raspberry), sem bzImage nem initrd; a pasta do ARM e reconhecida pelo tos-arm64.squashfs
pasta tos-arm64.squashfs=900000000 partida-arm64-rpi.tar.gz=49999999; roda
confere arm64_um_byte_abaixo '[ $volta = 0 ] && echo "$saida" | grep -qx "tamanho: 949999999 bytes (limite 950000000)"'
pasta tos-arm64.squashfs=900000000 partida-arm64-rpi.tar.gz=50000001; roda
confere arm64_um_byte_acima '[ $volta = 1 ] && echo "$saida" | grep -qx "tamanho: passou do limite em 1 bytes"'
pasta tos-arm64.squashfs=900000000; roda
confere arm64_sem_partida '[ $volta = 1 ] && echo "$saida" | grep -qxF "falta: partida-arm64-*.tar.gz"'

echo "teste-tamanho: $falhas falhas"
exit $falhas
