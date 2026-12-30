#!/bin/sh
# O atualizador no cartao do ARM (external/board/common/rootfs-overlay/usr/bin/tos-atualizar) numa raiz falsa, sem
# QEMU, no PC que compila e no CI: sh tests/teste-atualizar-arm.sh
# O cartao e a pasta boot/ da raiz (config.txt, tryboot.txt, a/ e b/), e liga_o_pi faz o papel do firmware do Pi: le o
# tryboot.txt (reinicio com a marca) ou o config.txt e diz se a pasta do os_prefix esta completa. Comandos falsos no
# comeco do PATH: o curl serve o JSON da versao publicada e os arquivos de $SERVIDOR, anotando cada pedido em
# $RAIZ/curl.log; o mount anota em $RAIZ/chamadas; o uname -m diz $UNAME_M; o sync conta as chamadas e, na de numero
# $MORRE_NO_SYNC, mata o tos-atualizar, como uma falta de luz logo depois daquele sync. O reboot e $RAIZ/sbin/reboot.
cd "$(dirname "$0")/.." || exit 1
ATU=$PWD/external/board/common/rootfs-overlay/usr/bin/tos-atualizar
T=$(mktemp -d); VIGIAS=""
trap 'for v in $VIGIAS; do kill $v 2>/dev/null; done; rm -rf "$T"' EXIT
F=$T/falsos; mkdir -p "$F"
cat > "$F/curl" <<'X'
#!/bin/sh
saida=""; formato=""; url=""
while [ $# -gt 0 ]; do
  case "$1" in -o) saida=$2; shift ;; -w) formato=$2; shift ;; -H|-m) shift ;; http*) url=$1 ;; esac
  shift
done
case "$url" in
  */download/*)
    n=${url##*/}; echo "arquivo $n" >> "$TOS_RAIZ/curl.log"
    [ -f "$SERVIDOR/$n" ] || exit 22
    if [ -n "$saida" ]; then cat "$SERVIDOR/$n" > "$saida"; else cat "$SERVIDOR/$n"; fi ;;
  *)
    echo api >> "$TOS_RAIZ/curl.log"
    [ -n "$SEM_INTERNET" ] && exit 6
    c=200; j=$SERVIDOR/release.json; [ -f "$j" ] || { c=404; j=/dev/null; }
    if [ -n "$saida" ]; then cat "$j" > "$saida"; else cat "$j"; fi
    [ -n "$formato" ] && printf '%s' "$c" ;;
esac
exit 0
X
printf '#!/bin/sh\necho "mount $*" >> "$TOS_RAIZ/chamadas"\nexit 0\n' > "$F/mount"
printf '#!/bin/sh\n[ "$1" = -m ] && echo "$UNAME_M"\nexit 0\n' > "$F/uname"
cat > "$F/sync" <<'X'
#!/bin/sh
n=$(( $(cat "$TOS_RAIZ/syncs" 2>/dev/null || echo 0) + 1 ))
echo $n > "$TOS_RAIZ/syncs"
[ "$n" = "${MORRE_NO_SYNC:-0}" ] && kill -9 $PPID
exit 0
X
chmod +x "$F"/*

TAG_NOVA=v0.26.1-beta; BUILD_NOVA=202701011200
ZEROS=0000000000000000000000000000000000000000000000000000000000000000
cfg() {   # cfg <pasta>: o config.txt que liga a pasta (antes de completar os 512 bytes)
  printf '# ScrapCade OS: partida do Raspberry Pi.\narm_64bit=1\nos_prefix=%s/\nkernel=Image\n' "$1"
  printf 'initramfs initrd.gz followkernel\n[all]\n'
}
enche() {   # enche <arquivo>: completa com uma linha de "#" ate 512 bytes, como a imagem do cartao
  _n=$(wc -c < "$1"); { head -c $((511 - _n)) /dev/zero | tr '\0' '#'; echo; } >> "$1"
}
liga() {   # liga <pasta> [tentativa|firmware]: o sistema da pasta liga (cmdline dela, os-release, /tmp e /run novos)
  _l=$(cat "$B/$1/cmdline.txt")
  [ "$2" = tentativa ] && _l="$_l tos.tentativa=1"
  echo "$_l" > "$RAIZ/proc/cmdline"
  rm -rf "$RAIZ/proc/device-tree"
  if [ "$2" = firmware ]; then
    mkdir -p "$RAIZ/proc/device-tree/chosen/bootloader"
    printf '\000\000\000\001' > "$RAIZ/proc/device-tree/chosen/bootloader/tryboot"
  fi
  _c=$(cat "$B/$1/tos-completa"); _e=${_c#* }
  printf 'NAME="ScrapCade OS"\nVERSION="%s"\nBUILD_ID=%s\n' "${_e#v}" "${_c%% *}" > "$RAIZ/etc/os-release"
  rm -rf "$RAIZ/tmp"; mkdir -p "$RAIZ/tmp"; rm -f "$RAIZ/run-tos-tentativa" "$RAIZ/run-tos-vigia"
  if [ -n "$2" ]; then   # na tentativa, o initrd liga o vigia: o pinger e o relogio que o derruba
    sleep 60 & PINGER=$!
    sleep 60 & TEMPO=$!
    VIGIAS="$VIGIAS $PINGER $TEMPO"; echo "$PINGER $TEMPO" > "$RAIZ/run-tos-vigia"
  fi
}
base() {   # base: raiz nova, comum ao cartao e ao pen drive de PC
  RAIZ=$(mktemp -d "$T/raiz.XXXXXX"); B=$RAIZ/boot
  mkdir -p "$B" "$RAIZ/proc" "$RAIZ/etc" "$RAIZ/tmp" "$RAIZ/sbin" "$RAIZ/userdata"
  echo "35.27 120.00" > "$RAIZ/proc/uptime"
  printf '#!/bin/sh\necho reboot >> "%s/chamadas"\n' "$RAIZ" > "$RAIZ/sbin/reboot"; chmod +x "$RAIZ/sbin/reboot"
  : > "$RAIZ/chamadas"
}
cartao() {   # cartao: o cartao recem-gravado, com a v0.26.0-beta em a/ (ligada pelo config.txt) e sem b/
  base; mkdir -p "$B/a/overlays"
  cfg a > "$B/config.txt"; enche "$B/config.txt"; cp "$B/config.txt" "$B/a/config.txt"
  for _f in tos.squashfs Image initrd.gz bcm2711-rpi-4-b.dtb overlays/vc4-kms-v3d-pi4.dtbo; do echo "a $_f" > "$B/a/$_f"; done
  echo 'console=tty1 quiet loglevel=3 tos.pasta=a' > "$B/a/cmdline.txt"
  echo rpi > "$B/a/tos-familia"; echo "202612300000 v0.26.0-beta" > "$B/a/tos-completa"
  echo start4 > "$B/start4.elf"
  echo "/dev/mmcblk0p1 /boot vfat ro,relatime 0 0" > "$RAIZ/proc/mounts"
  UNAME_M=aarch64
  liga a
}
cartao_pc() {   # cartao_pc: o pen drive de PC (boot/boot), sem tos.pasta no cmdline
  base; mkdir -p "$B/boot"
  for _f in tos.squashfs bzImage initrd.gz; do echo "agora $_f" > "$B/boot/$_f"; done
  echo 'BOOT_IMAGE=/boot/bzImage quiet' > "$RAIZ/proc/cmdline"
  echo "/dev/sda1 /boot vfat ro,relatime 0 0" > "$RAIZ/proc/mounts"
  printf 'NAME="ScrapCade OS"\nVERSION="0.26.0-beta"\nBUILD_ID=202612300000\n' > "$RAIZ/etc/os-release"
  UNAME_M=x86_64
}
servidor() {   # servidor <arm|pc|arm-pc>: a v0.26.1-beta publicada, com os arquivos do ARM, do PC ou dos dois
  SERVIDOR=$(mktemp -d "$T/servidor.XXXXXX")
  echo "$BUILD_NOVA" > "$SERVIDOR/BUILD_ID"
  case "$1" in *arm*)
    head -c 4096 /dev/urandom > "$SERVIDOR/tos-arm64.squashfs"
    _w=$(mktemp -d "$T/partida.XXXXXX"); mkdir -p "$_w/overlays"
    for _f in Image initrd.gz bcm2711-rpi-4-b.dtb bcm2712-rpi-5-b.dtb overlays/vc4-kms-v3d-pi4.dtbo; do echo "b $_f" > "$_w/$_f"; done
    echo 'console=tty1 quiet loglevel=3 tos.pasta=PASTA' > "$_w/cmdline.txt"
    { cfg PASTA; echo auto_initramfs=1; } > "$_w/config.txt"; enche "$_w/config.txt"
    echo rpi > "$_w/tos-familia"
    tar -cf - -C "$_w" . | gzip -c > "$SERVIDOR/partida-arm64-rpi.tar.gz"
    ( cd "$SERVIDOR" && sha256sum tos-arm64.squashfs partida-arm64-rpi.tar.gz ) > "$SERVIDOR/SHA256SUMS-arm64"
    echo "$ZEROS  scrapcade-os-v0.26.1-beta-raspberry-pi.img.xz" >> "$SERVIDOR/SHA256SUMS-arm64" ;;
  esac
  case "$1" in *pc*)
    for _f in tos.squashfs bzImage initrd.gz; do echo "pc $_f" > "$SERVIDOR/$_f"; done
    ( cd "$SERVIDOR" && sha256sum tos.squashfs bzImage initrd.gz ) > "$SERVIDOR/SHA256SUMS" ;;
  esac
  publica
}
publica() {   # o JSON da API no formato do GitHub: o "uploader" de cada arquivo fica entre o "name" e o "size"
  {
    printf '{"url":"https://api.github.com/repos/x/y/releases/1","tag_name":"%s","name":"%s","assets":[' "$TAG_NOVA" "$TAG_NOVA"
    _s=""
    for _a in "$SERVIDOR"/*; do
      _n=${_a##*/}
      [ "$_n" = release.json ] && continue
      case "$_n" in tos-arm64.squashfs) _t=524288000 ;; partida-arm64-*) _t=52428800 ;; *) _t=$(wc -c < "$_a") ;; esac
      printf '%s{"url":"https://api.github.com/repos/x/y/releases/assets/1","id":1,"name":"%s","label":"",' "$_s" "$_n"
      printf '"uploader":{"login":"x","id":1,"type":"User","site_admin":false},"content_type":"application/octet-stream",'
      printf '"state":"uploaded","size":%s,"download_count":0,' "$_t"
      printf '"browser_download_url":"https://github.com/thiagotechmaker/scrapcade.os/releases/download/%s/%s"}' "$TAG_NOVA" "$_n"
      _s=,
    done
    printf '],"body":"Notas, com virgulas, da versao"}\n'
  } > "$T/release.json"
  mv "$T/release.json" "$SERVIDOR/release.json"
}
atu() {   # atu <argumentos>: o tos-atualizar na raiz falsa (saida em $RAIZ/out, codigo em $RAIZ/saida)
  TOS_RAIZ=$RAIZ SERVIDOR=$SERVIDOR UNAME_M=$UNAME_M MORRE_NO_SYNC=${MORRE:-0} SEM_INTERNET=$SEM_INTERNET \
    PATH="$F:$PATH" sh "$ATU" "$@" > "$RAIZ/out" 2> "$RAIZ/err"
  echo $? > "$RAIZ/saida"
}
liga_o_pi() {   # liga_o_pi <com_tryboot>: o papel do firmware: ok:<pasta> ou incompleta:<pasta>
  _c=$B/config.txt
  [ "$1" = 1 ] && [ -f "$B/tryboot.txt" ] && _c=$B/tryboot.txt
  _x=$(sed -n 's|^os_prefix=\(.*\)/$|\1|p' "$_c" | head -1)
  for _f in tos.squashfs Image initrd.gz cmdline.txt; do [ -f "$B/$_x/$_f" ] || { echo "incompleta:$_x"; return; }; done
  echo "ok:$_x"
}
falhas=0
confere() { if eval "$2"; then :; else echo "falhou: $1"; falhas=$((falhas + 1)); fi; }
saiu() { [ "$(cat "$RAIZ/saida")" = "$1" ]; }
deu() { [ "$(cat "$RAIZ/out")" = "$1" ]; }
chamou() { grep -qxF "$1" "$RAIZ/chamadas"; }
pediu() { grep -qxF "arquivo $1" "$RAIZ/curl.log" 2>/dev/null; }
pediu_algum() { grep -q '^arquivo' "$RAIZ/curl.log" 2>/dev/null; }
igual() { [ "$(sha256sum < "$1")" = "$(sha256sum < "$2")" ]; }
tam() { [ "$(wc -c < "$1")" -eq "$2" ]; }
somas() { (cd "$B/$1" && find . -type f | sort | while read -r f; do sha256sum "$f"; done); }
erro_no_painel() { grep -q "^0 ERRO" "$RAIZ/tmp/tos-atualizar.txt" 2>/dev/null; }
b_completa() {   # b/ com a v0.26.1-beta inteira
  [ "$(cat "$B/b/tos-completa" 2>/dev/null)" = "$BUILD_NOVA $TAG_NOVA" ] || return 1
  for _f in tos.squashfs Image initrd.gz cmdline.txt config.txt tos-familia bcm2712-rpi-5-b.dtb overlays/vc4-kms-v3d-pi4.dtbo; do
    [ -f "$B/b/$_f" ] || return 1
  done
  [ ! -e "$B/b/partida-arm64-rpi.tar.gz" ] && [ ! -e "$B/b/SHA256SUMS-arm64" ] && [ ! -e "$B/b/tos-arm64.squashfs" ]
}
morto() {   # morto <pid>: o processo acabou (ou so resta o registro dele, esperando o pai)
  [ -n "$1" ] && { [ ! -d "/proc/$1" ] || [ "$(sed 's/.*) //' "/proc/$1/stat" 2>/dev/null | cut -d' ' -f1)" = Z ]; }
}
espera() { _e=0; while [ $_e -lt 30 ]; do eval "$1" && return 0; sleep 0.1; _e=$((_e + 1)); done; return 1; }

# atualiza_bem: verificar, instalar na b/, reiniciar pela tentativa, confirmar no menu, e a a/ vira a anterior
cartao; servidor arm-pc
cp "$B/config.txt" "$T/config-antes"; somas a > "$T/a-antes"
atu verificar
confere atualiza_bem_verificar 'saiu 0 && deu "0.26.0-beta|0.26.1-beta|550|"'
atu instalar
confere atualiza_bem_instalar 'saiu 0 && deu pronta && b_completa && tam "$B/tryboot.txt" 512 &&
  igual "$B/tryboot.txt" "$B/b/config.txt" && grep -qx "os_prefix=b/" "$B/tryboot.txt" &&
  igual "$B/config.txt" "$T/config-antes" && [ "$(somas a)" = "$(cat "$T/a-antes")" ]'
confere atualiza_bem_so_leitura '[ "$(tail -n 1 "$RAIZ/chamadas")" = "mount -o remount,ro $RAIZ/boot" ]'
confere atualiza_bem_arquivos 'pediu tos-arm64.squashfs && pediu partida-arm64-rpi.tar.gz && pediu SHA256SUMS-arm64 &&
  ! pediu tos.squashfs && ! pediu bzImage && ! pediu SHA256SUMS'
cp "$B/tryboot.txt" "$T/tryboot-antes"
atu reiniciar
confere atualiza_bem_reiniciar '[ -f "$B/tos-tentou" ] && [ -f "$RAIZ/run-tos-tentativa" ] && chamou reboot'
confere atualiza_bem_liga_tryboot '[ "$(liga_o_pi 1)" = ok:b ]'
liga b tentativa
atu confirmar
confere atualiza_bem_confirmar 'saiu 0 && deu confirmada && igual "$B/config.txt" "$T/tryboot-antes" &&
  [ ! -e "$B/tryboot.txt" ] && [ ! -e "$B/tos-tentou" ] && espera "morto $PINGER && morto $TEMPO"'
confere atualiza_bem_liga '[ "$(liga_o_pi 0)" = ok:b ]'
atu verificar
confere atualiza_bem_anterior 'saiu 0 && deu "0.26.1-beta||0|0.26.0-beta"'

# voltar_para_anterior: rodando a b/, a anterior e a a/
atu voltar
confere voltar_para_anterior 'saiu 0 && deu pronta && igual "$B/tryboot.txt" "$B/a/config.txt"'
atu reiniciar
confere voltar_para_anterior_liga '[ -f "$B/tos-tentou" ] && [ "$(liga_o_pi 1)" = ok:a ]'
liga a tentativa
atu confirmar
confere voltar_para_anterior_confirmar 'deu confirmada && grep -qx "os_prefix=a/" "$B/config.txt" &&
  tam "$B/config.txt" 512 && [ "$(liga_o_pi 0)" = ok:a ] && [ ! -e "$B/tryboot.txt" ]'
# sem_internet: a versao anterior continua oferecida
SEM_INTERNET=1; atu verificar; SEM_INTERNET=
confere sem_internet 'saiu 0 && deu "0.26.0-beta|erro|0|0.26.1-beta"'

# falta_de_luz_em_cada_sync: o instalar morre logo depois de cada sync; o cartao sempre liga uma pasta inteira
cartao; servidor arm; rm -f "$RAIZ/syncs"; atu instalar; N=$(cat "$RAIZ/syncs" 2>/dev/null || echo 0)
confere falta_de_luz_syncs 'saiu 0 && [ "$N" -ge 3 ]'
k=1; ultimo=""
while [ "$k" -le "$N" ]; do
  cartao; servidor arm; cp "$B/config.txt" "$T/config-antes"; somas a > "$T/a-antes"
  MORRE=$k; atu instalar; MORRE=0
  confere "falta_de_luz_sync_$k" '! saiu 0 && [ "$(cat "$RAIZ/syncs")" = "$k" ] && [ "$(liga_o_pi 0)" = ok:a ] &&
    igual "$B/config.txt" "$T/config-antes" && [ "$(somas a)" = "$(cat "$T/a-antes")" ]'
  if [ -f "$B/tryboot.txt" ]; then
    ultimo=$k
    confere "falta_de_luz_sync_${k}_tryboot" '[ "$(liga_o_pi 1)" = ok:b ] && tam "$B/tryboot.txt" 512 && b_completa'
  fi
  k=$((k + 1))
done
confere falta_de_luz_ultimo_sync_com_tryboot '[ "$ultimo" = "$N" ]'

# falta_de_luz_no_confirmar: o config.txt e sempre um dos dois conteudos de 512 bytes, e a partida seguinte (sem a
# marca, gasta pela falta de luz) nunca marca como falha a pasta que ligou
prepara_tentativa() {
  cartao; servidor arm; atu instalar; atu reiniciar
  cp "$B/config.txt" "$T/cfg-velho"; cp "$B/tryboot.txt" "$T/cfg-novo"
  liga b tentativa
}
prepara_tentativa; rm -f "$RAIZ/syncs"; atu confirmar; C=$(cat "$RAIZ/syncs" 2>/dev/null || echo 0)
confere falta_de_luz_confirmar_syncs 'deu confirmada && [ "$C" -ge 1 ]'
k=1
while [ "$k" -le "$C" ]; do
  prepara_tentativa; rm -f "$RAIZ/syncs"; MORRE=$k; atu confirmar; MORRE=0
  x=$(liga_o_pi 0); x=${x#ok:}
  confere "falta_de_luz_confirmar_$k" 'tam "$B/config.txt" 512 &&
    { igual "$B/config.txt" "$T/cfg-velho" || igual "$B/config.txt" "$T/cfg-novo"; } && [ "$(liga_o_pi 0)" = "ok:$x" ]'
  liga "$x"; atu confirmar
  confere "falta_de_luz_confirmar_${k}_depois" '[ ! -e "$B/$x/tos-falhou" ] && ! deu voltou'
  k=$((k + 1))
done

# tentou_e_ja_trocou: a luz caiu depois de o config.txt passar para a b/ e antes de o tryboot.txt sair
cartao; servidor arm; atu instalar; atu reiniciar
cp "$B/tryboot.txt" "$B/config.txt"
liga b
atu confirmar
confere tentou_e_ja_trocou 'saiu 0 && ! deu voltou && [ ! -e "$B/b/tos-falhou" ] && [ ! -e "$B/tryboot.txt" ] &&
  [ ! -e "$B/tos-tentou" ] && [ "$(liga_o_pi 0)" = ok:b ]'

# tentativa_pelo_firmware: a marca vem do Pi (chosen/bootloader/tryboot), sem tos.tentativa no cmdline
cartao; servidor arm; atu instalar; atu reiniciar; cp "$B/tryboot.txt" "$T/tryboot-antes"
liga b firmware
atu confirmar
confere tentativa_pelo_firmware 'deu confirmada && igual "$B/config.txt" "$T/tryboot-antes" && espera "morto $PINGER && morto $TEMPO"'

# versao_que_falhou: a b/ nao chegou ao menu, o vigia reiniciou o Pi e ele voltou para a a/ (config.txt)
cartao; servidor arm; atu instalar; atu reiniciar
liga a
atu confirmar
confere versao_que_falhou 'saiu 0 && deu voltou && [ "$(cat "$B/b/tos-falhou" 2>/dev/null)" = "$TAG_NOVA" ] &&
  [ ! -e "$B/tryboot.txt" ] && [ ! -e "$B/tos-tentou" ] && [ "$(liga_o_pi 0)" = ok:a ]'
atu verificar
confere versao_que_falhou_verificar 'saiu 0 && deu "0.26.0-beta|falhou:0.26.1-beta|550|"'
rm -f "$RAIZ/curl.log"; atu instalar
confere versao_que_falhou_recusa '! saiu 0 && erro_no_painel && ! pediu_algum && [ -f "$B/b/tos-falhou" ] &&
  [ ! -e "$B/tryboot.txt" ]'
atu instalar de-novo
confere versao_que_falhou_de_novo 'saiu 0 && deu pronta && b_completa && [ ! -e "$B/b/tos-falhou" ] &&
  grep -qx "os_prefix=b/" "$B/tryboot.txt"'

# voltar_sem_anterior: so a a/
cartao; atu voltar
confere voltar_sem_anterior 'saiu 0 && deu erro && [ ! -e "$B/tryboot.txt" ]'

# hash_errado: nada muda e a b/ sai
cartao; servidor arm; cp "$B/config.txt" "$T/config-antes"; somas a > "$T/a-antes"
sed "1s/^[0-9a-f]*/$ZEROS/" "$SERVIDOR/SHA256SUMS-arm64" > "$T/s"; cat "$T/s" > "$SERVIDOR/SHA256SUMS-arm64"
atu instalar
confere hash_errado '! saiu 0 && [ ! -e "$B/b" ] && [ ! -e "$B/tryboot.txt" ] &&
  grep -q "ERRO: os arquivos baixados não conferem" "$RAIZ/tmp/tos-atualizar.txt" &&
  igual "$B/config.txt" "$T/config-antes" && [ "$(somas a)" = "$(cat "$T/a-antes")" ] &&
  [ "$(tail -n 1 "$RAIZ/chamadas")" = "mount -o remount,ro $RAIZ/boot" ]'

# versao_sem_arm: a versao publicada so tem os arquivos do PC
cartao; servidor pc; atu verificar
confere versao_sem_arm 'saiu 0 && deu "0.26.0-beta||0|"'
rm -f "$RAIZ/curl.log"; atu instalar
confere versao_sem_arm_instalar '! saiu 0 && ! pediu_algum && [ ! -e "$B/b" ]'

# pc_nunca_pega_arm: o PC baixa so os arquivos dele, mesmo com os do ARM publicados
cartao_pc; servidor arm-pc; atu verificar
confere pc_verificar 'saiu 0 && case "$(cat "$RAIZ/out")" in "0.26.0-beta|0.26.1-beta|"*) true ;; *) false ;; esac'
atu instalar
confere pc_nunca_pega_arm 'saiu 0 && pediu tos.squashfs && pediu bzImage && pediu SHA256SUMS && ! pediu tos-arm64.squashfs &&
  ! pediu partida-arm64-rpi.tar.gz && ! pediu SHA256SUMS-arm64 && [ "$(cat "$B/boot/tos.squashfs")" = "pc tos.squashfs" ]'
atu reiniciar
confere pc_reiniciar 'chamou reboot && [ ! -e "$RAIZ/run-tos-tentativa" ]'

# aarch64_sem_pasta: ARM sem tos.pasta no cmdline nao sabe onde gravar e nao baixa nada
cartao; servidor arm; echo 'console=tty1 quiet' > "$RAIZ/proc/cmdline"; rm -f "$RAIZ/curl.log"
atu verificar
confere aarch64_sem_pasta 'saiu 0 && deu "0.26.0-beta|erro|0"'
atu instalar
confere aarch64_sem_pasta_instalar '! saiu 0 && [ ! -e "$RAIZ/curl.log" ] && [ ! -e "$B/b" ]'

# prazo: tos.prazo = 3 vezes o boot medido, no minimo 90; e o confirmar mede o boot pelo /proc/uptime
for c in 20:90 50:150 -:90; do
  cartao; servidor arm
  [ "${c%%:*}" = - ] || echo "${c%%:*}" > "$RAIZ/tmp/tos-tempo-ligar"
  atu instalar
  confere "prazo_${c%%:*}" 'saiu 0 &&
    [ "$(cat "$B/b/cmdline.txt")" = "console=tty1 quiet loglevel=3 tos.pasta=b tos.prazo=${c#*:}" ]'
done
cartao; atu confirmar
confere tempo_ligar 'saiu 0 && [ "$(cat "$RAIZ/tmp/tos-tempo-ligar")" = 35 ] && deu ""'

# config_512: o config.txt da pasta nova
cartao; servidor arm; atu instalar
confere config_512 'tam "$B/b/config.txt" 512 && [ "$(tail -c 1 "$B/b/config.txt" | wc -l)" -eq 1 ] &&
  grep -qx "os_prefix=b/" "$B/b/config.txt" && grep -qx "initramfs initrd.gz followkernel" "$B/b/config.txt" &&
  ! grep -q auto_initramfs "$B/b/config.txt" && ! grep -q PASTA "$B/b/config.txt" && grep -qx "\[all\]" "$B/b/config.txt"'
# pronta: ja baixada, falta reiniciar
atu verificar
confere pronta 'saiu 0 && deu "0.26.0-beta|pronta|0|"'
rm -f "$RAIZ/curl.log"; atu instalar
confere pronta_instalar 'saiu 0 && deu pronta && ! pediu tos-arm64.squashfs && ! pediu partida-arm64-rpi.tar.gz'
# baixando: outra atualizacao em andamento
mkdir "$RAIZ/tmp/tos-atualizar.trava"; atu verificar; rmdir "$RAIZ/tmp/tos-atualizar.trava"
confere baixando 'saiu 0 && deu "0.26.0-beta|baixando|0|"'

# reiniciar_sem_tryboot e reiniciar_tryboot_curto: reinicio normal
cartao; atu reiniciar
confere reiniciar_sem_tryboot '[ ! -e "$B/tos-tentou" ] && [ ! -e "$RAIZ/run-tos-tentativa" ] && chamou reboot'
cartao; head -c 100 "$B/config.txt" > "$B/tryboot.txt"; atu reiniciar
confere reiniciar_tryboot_curto '[ ! -e "$B/tryboot.txt" ] && [ ! -e "$B/tos-tentou" ] && [ ! -e "$RAIZ/run-tos-tentativa" ] &&
  chamou reboot'

echo "teste-atualizar-arm: $falhas falhas"; exit $falhas
