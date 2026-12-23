#!/bin/sh
# O tos-rpcs3-desenho (muda so o "Renderer:" do bloco "Video:" de primeiro nivel do config.yml do RPCS3), sem QEMU,
# no PC que compila e no CI: sh tests/teste-rpcs3.sh
cd "$(dirname "$0")/.." || exit 1
DES=$PWD/external/board/common/rootfs-overlay/usr/bin/tos-rpcs3-desenho
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
falhas=0
caso() {   # caso <nome> <0 = passou>
  if [ "$2" = 0 ]; then echo "ok: $1"; else echo "FALHA: $1"; falhas=$((falhas+1)); fi
}
roda() {   # roda <entrada (texto do printf) ou -> <valor> <esperado (texto do printf)> <saida esperada>
  f=$T/config.yml; rm -f "$f"
  [ "$1" = - ] || printf "$1" > "$f"
  sh "$DES" "$f" "$2" > /dev/null 2> "$T/erro"; s=$?
  printf "$3" > "$T/esperado"
  [ "$s" = "$4" ] && cmp -s "$f" "$T/esperado"
}
roda - OpenGL 'Video:\n  Renderer: OpenGL\n' 0; caso "sem arquivo: cria o bloco" $?
A='Core:\n  PPU Decoder: Recompiler (LLVM)\n'
V='  Resolution: 1280x720\n  Vulkan:\n    Adapter: AMD Radeon\n'
S='Audio:\n  Renderer: Cubeb\n'
roda "${A}Video:\n  Renderer: Vulkan\n$V$S" OpenGL "${A}Video:\n  Renderer: OpenGL\n$V$S" 0
caso "outros blocos intactos: so o Renderer do Video muda" $?
roda "${A}Video:\n$V$S" Vulkan "${A}Video:\n  Renderer: Vulkan\n$V$S" 0
caso "Video sem Renderer: a chave logo depois de Video:" $?
roda "$A$S" Vulkan "$A${S}Video:\n  Renderer: Vulkan\n" 0
caso "sem Video: o bloco no fim" $?
roda "${A}Video:\n  Renderer: Vulkan\n$V$S" Vulkan "${A}Video:\n  Renderer: Vulkan\n$V$S" 0
caso "ja certo: igual ao de antes" $?
# o sh tambem sai 2 quando nao acha o script: a mensagem de uso mostra que foi o script que recusou
roda "${A}Video:\n  Renderer: Vulkan\n$V$S" Direct3D "${A}Video:\n  Renderer: Vulkan\n$V$S" 2 && grep -q "^uso: tos-rpcs3-desenho" "$T/erro"
caso "valor invalido: sai 2 sem mexer, com a mensagem de uso" $?
echo "teste-rpcs3: $falhas falhas"
[ $falhas = 0 ]
