#!/bin/sh
# ScrapCade: o post-build do ARM (Raspberry Pi 4 e 5). Faz a parte comum e depois o que e so do cartao: a ultima linha
# do desligamento, a hora da compilacao e a guarda do OpenGL de PC.

set -e

BOARD_DIR=$(dirname "$0")

# ScrapCade: o que vale para PC e ARM (inittab, Samba e SSH, versao, firmwares com --arch arm64 e ferramentas)
sh "$BOARD_DIR/../common/post-build.sh" "$@"

# ScrapCade: a tentativa unica de uma versao nova (tos-tentativa) e a ultima coisa do desligamento, depois do
# umount -a -r
grep -qx '::shutdown:/usr/sbin/tos-tentativa' "$TARGET_DIR/etc/inittab" ||
	echo '::shutdown:/usr/sbin/tos-tentativa' >> "$TARGET_DIR/etc/inittab"

# ScrapCade: a hora da compilacao, em segundos desde 1970: o S03relogio nunca deixa o relogio do Pi, que nao tem
# bateria, antes dela. O BUILD_ID sai do date do post-build comum no fuso de quem compila (o Buildroot so exporta
# TZ=UTC com BR2_REPRODUCIBLE, que as receitas nao ligam); lido no mesmo fuso, da o instante da compilacao de 64 bits.
ID=$(sed -n 's/^BUILD_ID=//p' "$TARGET_DIR/etc/os-release")
QUANDO=$(echo "$ID" | sed -n -E 's/^([0-9]{4})([0-9]{2})([0-9]{2})([0-9]{2})([0-9]{2})$/\1-\2-\3 \4:\5/p')
[ -n "$QUANDO" ] || { echo "post-build: BUILD_ID fora do formato AAAAMMDDhhmm: '$ID'" >&2; exit 1; }
mkdir -p "$TARGET_DIR/usr/share/tos"
date -d "$QUANDO" +%s > "$TARGET_DIR/usr/share/tos/hora-da-compilacao"

# ScrapCade: o Pi so tem OpenGL ES. Para aqui se algum programa de usr/ pede a libGL, a libGLX ou a libX11.
python3 "$BOARD_DIR/guarda-opengl.py" "$TARGET_DIR"
