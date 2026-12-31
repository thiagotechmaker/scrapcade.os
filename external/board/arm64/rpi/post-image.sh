#!/bin/sh
# ScrapCade OS: o cartao do Raspberry Pi e os arquivos da atualizacao do ARM. O Buildroot chama no fim, com o
# BINARIES_DIR, o TARGET_DIR, o BUILD_DIR e o PATH com as ferramentas do host (mkfs.fat, mcopy, genimage, xz).
#   images/sdcard.img      tabela MBR com a SCRAPCADE (FAT32, 2 GiB, tipo 0x0C, a partir de 1 MiB): config.txt
#                          (os_prefix=a/), start4.elf, fixup4.dat, LICENCE.broadcom e a pasta a/ com a versao inteira.
#                          A SCRAP-DADOS e criada no primeiro boot, no resto do cartao.
#   images/scrapcade-os-v<versao>-raspberry-pi.img.xz      o cartao para gravar
#   images/atualizacao/    tos-arm64.squashfs, partida-arm64-rpi.tar.gz e SHA256SUMS-arm64, que o tos-atualizar baixa
# A pasta b/ e o tryboot.txt sao do tos-atualizar: o cartao novo tem so a a/ e nenhum tryboot.txt.
set -e
: "${BINARIES_DIR:?}" "${TARGET_DIR:?}" "${BUILD_DIR:?}"
B=$(cd "$(dirname "$0")" && pwd)
I=$BINARIES_DIR
VER=$(sed -n 's/^VERSION="\{0,1\}\([^"]*\)"\{0,1\}/\1/p' "$TARGET_DIR/etc/os-release")
ID=$(sed -n 's/^BUILD_ID=//p' "$TARGET_DIR/etc/os-release")
[ -n "$VER" ] && [ -n "$ID" ] || { echo "cartao: falta o VERSION ou o BUILD_ID no os-release"; exit 1; }
IMG=scrapcade-os-v$VER-raspberry-pi.img.xz

completa_512() {   # o config.txt tem sempre 512 bytes, completados com comentario (o mesmo jeito do tos-atualizar)
  n=$(wc -c < "$1")
  [ "$n" -le 511 ] || { echo "cartao: $1 tem mais de 511 bytes"; exit 1; }
  { head -c $((511 - n)) /dev/zero | tr '\0' '#'; echo; } >> "$1"
}

# 1. o initrd: o mesmo do PC, com o cartao.sh (acha a pasta da versao no cartao)
sh "$B/../../common/montar-initrd.sh" "$TARGET_DIR" "$I/initrd.gz" "$B/../initramfs/cartao.sh"

# 2. a pasta a/: a versao inteira, com a letra dela no lugar do PASTA
W=$BUILD_DIR/tos-cartao
rm -rf "$W"; mkdir -p "$W/a/overlays"
cp "$I/rootfs.squashfs" "$W/a/tos.squashfs"
cp "$I/Image" "$I/initrd.gz" "$I"/*.dtb "$B/tos-familia" "$W/a/"
cp "$I"/overlays/* "$W/a/overlays/"
sed 's/tos\.pasta=PASTA/tos.pasta=a/' "$B/cmdline.txt" > "$W/a/cmdline.txt"
sed 's|^os_prefix=PASTA/|os_prefix=a/|' "$B/config.txt" > "$W/a/config.txt"
completa_512 "$W/a/config.txt"
echo "$ID v$VER" > "$W/a/tos-completa"

# 3. a raiz: o config.txt que liga a a/ e a partida do Pi 4 com a licenca dela (a atualizacao nunca mexe nestes tres)
cp "$W/a/config.txt" "$W/config.txt"
cp "$I"/rpi-partida/* "$W/"

# 4. a FAT32 de 2 GiB (arquivo esparso); -h 2048: os setores antes da particao, que comeca em 1 MiB
rm -f "$I/cartao.vfat"
truncate -s 2G "$I/cartao.vfat"
mkfs.fat -F 32 -n SCRAPCADE -h 2048 "$I/cartao.vfat" > /dev/null
mcopy -s -i "$I/cartao.vfat" "$W"/* ::/

# 5. a tabela MBR, com a particao em 1 MiB
cat > "$W.cfg" <<'FIM'
image sdcard.img {
	hdimage {
		partition-table-type = "mbr"
	}
	partition scrapcade {
		image = "cartao.vfat"
		partition-type = 0xC
		offset = 1M
	}
}
FIM
support/scripts/genimage.sh -c "$W.cfg"
rm -rf "$I/cartao.vfat" "$W" "$W.cfg"

# 6. o cartao para gravar
xz -T0 -6 -c "$I/sdcard.img" > "$I/$IMG"

# 7. a atualizacao: o sistema, a partida da familia (com o PASTA por trocar: o tos-atualizar poe a letra) e os hashes
U=$I/atualizacao
P=$BUILD_DIR/tos-partida
rm -rf "$U" "$P"; mkdir -p "$U" "$P/overlays"
cp "$I/rootfs.squashfs" "$U/tos-arm64.squashfs"
cp "$I/Image" "$I/initrd.gz" "$I"/*.dtb "$B/cmdline.txt" "$B/config.txt" "$B/tos-familia" "$P/"
cp "$I"/overlays/* "$P/overlays/"
( cd "$P" && tar --format=ustar --sort=name --owner=0 --group=0 --numeric-owner -cf "$U/partida-arm64-rpi.tar" * )
gzip -n -9 "$U/partida-arm64-rpi.tar"
rm -rf "$P"
( cd "$U" && sha256sum tos-arm64.squashfs partida-arm64-rpi.tar.gz ) > "$U/SHA256SUMS-arm64"
( cd "$I" && sha256sum "$IMG" ) >> "$U/SHA256SUMS-arm64"

# 8. o sistema cabe no cartao junto com a versao anterior, e o cartao segue o desenho; se nao, a construcao para aqui
sh "$B/../../common/conferir-tamanho.sh" "$U"
python3 "$B/../../../../tests/conferir-cartao.py" "$I/sdcard.img"
