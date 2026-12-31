#!/bin/sh
# O control.txt do PortMaster (external/board/common/rootfs-overlay/usr/share/tos/portmaster/control.txt) sem QEMU,
# no PC que compila e no CI: sh tests/teste-portmaster.sh
# O bash le uma copia dele com a pasta do PortMaster trocada por uma falsa (um device_info.txt que, como o dos
# portateis, supoe aarch64; um funcs.txt vazio; os ajudantes sem sufixo, de aarch64, e os .x86_64) e com um uname falso
# no comeco do PATH. No ARM (aarch64): param_device, DEVICE_ARCH e libinterpose de aarch64, e os ajudantes de aarch64
# ficam (o .x86_64 nao passa por cima). No PC (x86_64): os de x86_64, como antes.
cd "$(dirname "$0")/.." || exit 1
C=$PWD/external/board/common/rootfs-overlay/usr/share/tos/portmaster/control.txt
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
falhas=0
roda() {   # roda <o que o uname falso diz>: le o control.txt e anota param_device, DEVICE_ARCH e GPTOKEYB2 em $P/saida
  P=$T/$1; mkdir -p "$P/pm" "$P/falsos"
  printf '#!/bin/sh\necho %s\n' "$1" > "$P/falsos/uname"; chmod +x "$P/falsos/uname"
  echo 'DEVICE_ARCH="${DEVICE_ARCH:-aarch64}"' > "$P/pm/device_info.txt"
  : > "$P/pm/funcs.txt"
  for b in gptokeyb gptokeyb2 xdelta3; do echo aarch64 > "$P/pm/$b"; echo x86_64 > "$P/pm/$b.x86_64"; done
  echo 'a: 1' > "$P/gamecontrollerdb.txt"
  sed "s#/roms/ports/PortMaster#$P/pm#g; s#/tmp/gamecontrollerdb.txt#$P/gamecontrollerdb.txt#g" "$C" > "$P/control.txt"
  PATH="$P/falsos:$PATH" bash -c '. "$1"; get_controls; echo "param_device=$param_device"
    echo "DEVICE_ARCH=$DEVICE_ARCH"; echo "GPTOKEYB2=$GPTOKEYB2"' _ "$P/control.txt" > "$P/saida" 2>&1
}
confere() { if eval "$2"; then :; else echo "falhou: $1 ($(tr '\n' '|' < "$P/saida"))"; falhas=$((falhas + 1)); fi; }
tem() { grep -qF "$1" "$P/saida"; }

roda aarch64
confere arm_param_device 'tem "param_device=aarch64"'
confere arm_device_arch 'tem "DEVICE_ARCH=aarch64"'
confere arm_libinterpose 'tem "libinterpose.aarch64.so"'
confere arm_ajudantes '[ "$(cat "$P/pm/gptokeyb")" = aarch64 ] && [ -f "$P/pm/gptokeyb.x86_64" ]'
roda x86_64
confere pc_param_device 'tem "param_device=x86_64"'
confere pc_device_arch 'tem "DEVICE_ARCH=x86_64"'
confere pc_libinterpose 'tem "libinterpose.x86_64.so"'
confere pc_ajudantes '[ "$(cat "$P/pm/gptokeyb")" = x86_64 ] && [ ! -f "$P/pm/gptokeyb.x86_64" ]'

if [ $falhas -eq 0 ]; then echo "teste-portmaster: tudo certo"; else echo "teste-portmaster: $falhas falha(s)"; fi
[ $falhas -eq 0 ]
