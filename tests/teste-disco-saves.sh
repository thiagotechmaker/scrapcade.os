#!/bin/sh
# Saves do jogo do disco por fora do RetroArch (usr/share/tos/disco.sh), no PC que compila: sh tests/teste-disco-saves.sh
cd "$(dirname "$0")/.." || exit 1
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
DEVS=$T/dev; mkdir -p "$DEVS" "$T/s"
. external/board/common/rootfs-overlay/usr/share/tos/disco.sh
falhas=0; ok() { if eval "$1"; then :; else echo "falhou: $1"; falhas=$((falhas+1)); fi; }
ok '[ "$(disco_pasta "Final Fantasy VII (USA)")" = "Final Fantasy VII (USA)" ]'
ok '[ "$(disco_pasta "../x")" = sem-nome ] && [ "$(disco_pasta "")" = sem-nome ] && [ "$(disco_pasta ..)" = sem-nome ]'
ok 'disco_digito 1 && [ "$DISCO_D" = 1 ] && [ -z "$DISCO_LINK" ]'
ok '! disco_digito ""'
for d in 0 1 2 3 4 5 6 7 8; do : > "$DEVS/sg$d"; done; : > "$DEVS/sg12"
ok 'disco_digito 12 && [ "$DISCO_D" = 9 ] && [ "$(readlink "$DEVS/sg9")" = "$DEVS/sg12" ]'
rm "$DEVS/sg9"; : > "$DEVS/sg9"
ok '! disco_digito 12'
: > "$T/s/disco.srm"; : > "$T/s/disco.state.auto"; disco_antes "$T/s" 1
ok '[ -f "$T/s/drive1.srm" ] && [ -f "$T/s/drive1.state.auto" ] && [ ! -e "$T/s/disco.srm" ]'
disco_depois "$T/s" 1
ok '[ -f "$T/s/disco.srm" ] && [ -f "$T/s/disco.state.auto" ] && [ ! -e "$T/s/drive1.srm" ]'
rm "$T/s/"*; : > "$T/s/drive3.srm"; disco_antes "$T/s" 1     # desligou no meio do jogo com o leitor no sg3
ok '[ -f "$T/s/drive1.srm" ] && [ ! -e "$T/s/drive3.srm" ]'
echo "teste-disco-saves: $falhas falhas"; exit $falhas
