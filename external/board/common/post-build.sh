#!/bin/sh
# ScrapCade: a parte do post-build que vale para PC e ARM. O post-build de cada placa faz o que e so dela (GRUB,
# microcodigo) e chama este, com o ambiente que o Buildroot passa (TARGET_DIR, BUILD_DIR, BINARIES_DIR, BR2_CONFIG).

set -e

BOARD_DIR=$(dirname "$0")

# ScrapCade: boot e desligamento sem texto na tela (tos-rcs manda as mensagens dos servicos para um registro)
sed -i -e 's|^::sysinit:/etc/init.d/rcS$|::sysinit:/usr/bin/tos-rcs start|' \
	-e 's|^::shutdown:/etc/init.d/rcK$|::shutdown:/usr/bin/tos-rcs stop|' "$TARGET_DIR/etc/inittab"

# ScrapCade: Samba e SSH so ligam se o usuario quiser (painel Sistema). Samba vem ligado; SSH desligado.
for s in S91smb S50dropbear; do
	[ -f "$TARGET_DIR/etc/init.d/$s" ] || continue
	mv "$TARGET_DIR/etc/init.d/$s" "$TARGET_DIR/etc/init.d/servico-$s"
done
cat > "$TARGET_DIR/etc/init.d/S91tos-rede" <<'EOF'
#!/bin/sh
# ScrapCade: compartilhamento na rede (Samba, padrao ligado) e acesso remoto (SSH, padrao desligado)
C=/userdata/system/configs
estado() { [ -f "$C/$1" ] && cat "$C/$1" || echo "$2"; }
case "$1" in
  start|restart)
    [ "$(estado samba on)" = on ] && /etc/init.d/servico-S91smb start || /etc/init.d/servico-S91smb stop
    [ "$(estado ssh off)" = on ] && /etc/init.d/servico-S50dropbear start || /etc/init.d/servico-S50dropbear stop
    ;;
  stop)
    /etc/init.d/servico-S91smb stop; /etc/init.d/servico-S50dropbear stop
    ;;
esac >/dev/null 2>&1
exit 0
EOF
chmod 755 "$TARGET_DIR/etc/init.d/S91tos-rede"

# ScrapCade: numero da compilacao (ano mes dia hora minuto); a atualizacao so troca por uma mais nova
sed -i '/^BUILD_ID=/d' "$TARGET_DIR/etc/os-release"
# TOS_BUILD_ID: a compilacao de 32 bits usa o mesmo numero da de 64 bits (as duas saem na mesma versao publicada)
echo "BUILD_ID=${TOS_BUILD_ID:-$(date +%Y%m%d%H%M)}" >> "$TARGET_DIR/etc/os-release"

# ScrapCade: versao (SemVer) do arquivo VERSION na raiz do repositorio; e a que aparece no menu, no .iso e na tag
VER=$(tr -d ' \r\n' < "$BOARD_DIR/../../../VERSION" 2>/dev/null)
[ -n "$VER" ] || VER=0.0.0-dev
sed -i -e "s/^VERSION=.*/VERSION=\"$VER\"/" -e "s/^PRETTY_NAME=.*/PRETTY_NAME=\"ScrapCade OS v$VER\"/" \
	-e '/^VERSION_ID=/d' "$TARGET_DIR/etc/os-release"
echo "VERSION_ID=$VER" >> "$TARGET_DIR/etc/os-release"
printf 'ScrapCade OS v%s (\\l)\n\n' "$VER" > "$TARGET_DIR/etc/issue"

# ScrapCade: firmwares que os drivers pedem (o modinfo dos modulos), com os atalhos do WHENCE e as licencas. Sai de
# lib/firmware o resto, menos o que outros pacotes puseram la; o relatorio vai para images/firmware.txt.
FW_ARCH=""
if grep -q '^BR2_i386=y' "$BR2_CONFIG"; then FW_ARCH="--arch i686"; fi
if grep -q '^BR2_aarch64=y' "$BR2_CONFIG"; then FW_ARCH="--arch arm64"; fi
python3 "$BOARD_DIR/escolher-firmware.py" --alvo "$TARGET_DIR" --pacote "$(ls -d "$BUILD_DIR"/linux-firmware-* | tail -1)" \
	--lista "$BOARD_DIR/firmware-lista.txt" --donos "$BUILD_DIR/packages-file-list.txt" $FW_ARCH \
	--relatorio "$BINARIES_DIR/firmware.txt"

# ScrapCade: sem as ferramentas que so servem para compilar (o Clang e parentes, que vem com o Mesa); cada biblioteca
# so sai se nada que fica a pede
python3 "$BOARD_DIR/tirar-ferramentas.py" "$TARGET_DIR"
