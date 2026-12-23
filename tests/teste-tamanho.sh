#!/bin/sh
# O limite de tamanho do sistema (external/board/x86_64/conferir-tamanho.sh), sem QEMU, no PC que compila e no CI:
# sh tests/teste-tamanho.sh. Cada caso monta uma pasta como a images/atualizacao com arquivos esparsos (truncate), que
# tem o tamanho pedido sem ocupar o disco.
cd "$(dirname "$0")/.." || exit 1
C=$PWD/external/board/x86_64/conferir-tamanho.sh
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

echo "teste-tamanho: $falhas falhas"
exit $falhas
