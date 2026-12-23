#!/bin/sh
# As funcoes do tos-video que decidem placa, processador ou nenhum, sem EGL nem Vulkan, no PC que compila e no CI:
# sh tests/teste-tos-video.sh
cd "$(dirname "$0")/.." || exit 1
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
gcc -std=c99 -Wall -Werror -DTOS_VIDEO_TESTE -o "$T/teste" tests/teste-tos-video.c || { echo "teste-tos-video: nao compilou"; exit 1; }
"$T/teste"
