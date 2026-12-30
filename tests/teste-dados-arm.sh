#!/bin/sh
# A particao de dados (usr/share/tos/dados.sh, que o S00dados carrega) numa raiz falsa, sem QEMU, no PC que compila e
# no CI: sh tests/teste-dados-arm.sh
# No PC vale a primeira SCRAP-DADOS de qualquer disco, como sempre. No cartao do ARM (tos.pasta= no cmdline), so a do
# disco de onde o sistema ligou (o /run-tos-boot do initrd); sem ela, o criar faz uma nesse disco. Comandos falsos no
# comeco do PATH: o blkid imprime $RAIZ/blkid; o sfdisk, o partx e o mkfs.exfat anotam a chamada em $RAIZ/chamadas.
cd "$(dirname "$0")/.." || exit 1
DADOS=$PWD/external/board/common/rootfs-overlay/usr/share/tos/dados.sh
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F=$T/falsos; mkdir -p "$F"
printf '#!/bin/sh\ncat "$TOS_RAIZ/blkid"\nexit 0\n' > "$F/blkid"
cat > "$F/sfdisk" <<'X'
#!/bin/sh
echo "sfdisk $*" >> "$TOS_RAIZ/chamadas"
case "$1" in
  -d) echo "label: dos" ;;
  -F) echo "Unpartitioned space $2: 27.95 GiB, 30010000000 bytes, 58613281 sectors" ;;
  --append) cat > /dev/null ;;
esac
exit 0
X
for c in partx mkfs.exfat; do printf '#!/bin/sh\necho "%s $*" >> "$TOS_RAIZ/chamadas"\n' $c > "$F/$c"; done
printf '#!/bin/sh\nexit 0\n' > "$F/sleep"
chmod +x "$F"/*

raiz() {   # raiz nova: sem tos.pasta (PC), sem discos
  RAIZ=$(mktemp -d "$T/raiz.XXXXXX")
  mkdir -p "$RAIZ/proc" "$RAIZ/sys/class/block" "$RAIZ/dev"
  : > "$RAIZ/proc/cmdline"; : > "$RAIZ/proc/mounts"; : > "$RAIZ/blkid"; : > "$RAIZ/chamadas"
}
arm() { echo "console=tty1 tos.pasta=a quiet" > "$RAIZ/proc/cmdline"; }
boot() {   # boot <particao> <disco>: de onde o sistema ligou (/run-tos-boot), montada em /boot, e o sysfs dela
  echo "$1" > "$RAIZ/run-tos-boot"
  echo "$1 /boot vfat ro,relatime 0 0" > "$RAIZ/proc/mounts"
  p=${1##*/}
  mkdir -p "$RAIZ/sys/devices/plataforma/$2/$p"; echo 1 > "$RAIZ/sys/devices/plataforma/$2/$p/partition"
  ln -s "../../devices/plataforma/$2/$p" "$RAIZ/sys/class/block/$p"
}
dados_em() {   # dados_em <particao>...: particoes com o rotulo SCRAP-DADOS, nessa ordem no blkid
  for p in "$@"; do echo "$p: LABEL=\"SCRAP-DADOS\" UUID=\"1A2B-3C4D\" BLOCK_SIZE=\"512\" TYPE=\"exfat\""; done >> "$RAIZ/blkid"
}
dados() {   # dados <funcao> [argumentos]: le o dados.sh como o S00dados le e chama a funcao (saida em out e saida)
  (
    export TOS_RAIZ="$RAIZ" PATH="$F:$PATH"
    msg() { echo "msg $1" >> "$TOS_RAIZ/chamadas"; }
    . "$DADOS"
    "$@"
  ) > "$RAIZ/out"
  echo $? > "$RAIZ/saida"
}
falhas=0
confere() { if eval "$2"; then :; else echo "falhou: $1"; falhas=$((falhas + 1)); fi; }
saiu() { [ "$(cat "$RAIZ/saida")" = "$1" ]; }
deu() { [ "$(cat "$RAIZ/out")" = "$1" ]; }
chamou() { grep -qxF "$1" "$RAIZ/chamadas"; }

# disco_de: o disco de uma particao
for c in /dev/mmcblk0p1:/dev/mmcblk0 /dev/sda1:/dev/sda /dev/nvme0n1p1:/dev/nvme0n1 /dev/sdaa12:/dev/sdaa \
         /dev/mmcblk0p12:/dev/mmcblk0; do
  raiz; dados disco_de "${c%%:*}"
  confere "disco_de ${c%%:*}" 'saiu 0 && deu "${c#*:}"'
done

# no PC, a primeira SCRAP-DADOS de qualquer disco (a escolha de hoje)
raiz; boot /dev/sda1 sda; dados_em /dev/sdb2 /dev/sda2; dados dados
confere pc_igual 'saiu 0 && deu /dev/sdb2'

# no cartao do ARM, so a do disco de onde o sistema ligou
raiz; arm; boot /dev/mmcblk0p1 mmcblk0; dados_em /dev/sda2 /dev/mmcblk0p2; dados dados
confere arm_cartao 'saiu 0 && deu /dev/mmcblk0p2'
raiz; arm; boot /dev/sda1 sda; dados_em /dev/mmcblk0p2 /dev/sda2; dados dados
confere arm_usb 'saiu 0 && deu /dev/sda2'
raiz; arm; boot /dev/nvme0n1p1 nvme0n1; dados_em /dev/sda2 /dev/nvme0n1p2; dados dados
confere arm_nvme 'saiu 0 && deu /dev/nvme0n1p2'

# so o pen drive de PC tem SCRAP-DADOS: nenhuma, e o criar faz uma no cartao
raiz; arm; boot /dev/mmcblk0p1 mmcblk0; dados_em /dev/sda2; dados dados
confere arm_so_outro 'saiu 0 && deu ""'
dados criar
confere arm_so_outro_cria 'chamou "sfdisk --append --no-reread /dev/mmcblk0" && ! grep -q sda "$RAIZ/chamadas"'
# o criar de sempre, no PC: no disco de onde o sistema ligou
raiz; boot /dev/sdb1 sdb; dados criar
confere pc_cria 'chamou "sfdisk --append --no-reread /dev/sdb"'

# o numero da particao casado por inteiro: sda nao pega sdaa1, e mmcblk0 nao pega mmcblk01 nem mmcblk01p2
raiz; dados_em /dev/sdaa1 /dev/mmcblk01 /dev/mmcblk01p2; dados dados_do_disco /dev/sda
confere nomes_sda 'saiu 0 && deu ""'
dados dados_do_disco /dev/mmcblk0
confere nomes_mmcblk 'saiu 0 && deu ""'
raiz; dados_em /dev/sdaa1 /dev/sda3 /dev/mmcblk01p2 /dev/mmcblk0p2; dados dados_do_disco /dev/sda
confere nomes_sda_certo 'saiu 0 && deu /dev/sda3'
dados dados_do_disco /dev/mmcblk0
confere nomes_mmcblk_certo 'saiu 0 && deu /dev/mmcblk0p2'

echo "teste-dados-arm: $falhas falhas"; exit $falhas
