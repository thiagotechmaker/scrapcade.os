#!/bin/sh
# A partida pelo cartao do ARM (external/board/arm64/initramfs/cartao.sh e o tos-tentativa) numa raiz falsa, sem QEMU,
# no PC que compila e no CI: sh tests/teste-cartao.sh
# Cada caso monta uma raiz nova (TOS_RAIZ) e usa comandos falsos no comeco do PATH: mount e umount anotam a chamada em
# $RAIZ/chamadas; o mount "monta" o disco falso $RAIZ/discos/<nome> (copia o que ele tem para o ponto de montagem) e
# falha sem ele; o umount esvazia o ponto; o watchdog anota os argumentos e dorme. O que o firmware do Pi diz fica em
# $RAIZ/proc/device-tree/chosen/bootloader (tryboot e boot-mode, 4 bytes cada, como no Pi).
cd "$(dirname "$0")/.." || exit 1
CARTAO=$PWD/external/board/arm64/initramfs/cartao.sh
TENTATIVA=$PWD/external/package/tos-tentativa/tos-tentativa.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F=$T/falsos; mkdir -p "$F"
cat > "$F/mount" <<'X'
#!/bin/sh
echo "mount $*" >> "$TOS_RAIZ/chamadas"
eval "ponto=\${$#}"; eval "disco=\${$(($# - 1))}"
[ -d "$TOS_RAIZ/discos/${disco##*/}" ] || exit 1
cp -R "$TOS_RAIZ/discos/${disco##*/}/." "$ponto/"
X
cat > "$F/umount" <<'X'
#!/bin/sh
echo "umount $*" >> "$TOS_RAIZ/chamadas"
case "$1" in "$TOS_RAIZ"/?*) find "$1" -mindepth 1 -delete ;; esac
X
cat > "$F/watchdog" <<'X'
#!/bin/sh
echo "watchdog $*" >> "$TOS_RAIZ/chamadas"
exec sleep 60
X
chmod +x "$F"/*
HOJE='/dev/sd* /dev/nvme*n* /dev/mmcblk* /dev/vd* /dev/sr*'   # a lista de discos do init de PC

raiz() {   # raiz nova: cmdline vazio, sem o que o firmware do Pi diz, sem discos e sem o vigia (dev/watchdog)
  RAIZ=$(mktemp -d "$T/raiz.XXXXXX"); DT=$RAIZ/proc/device-tree/chosen/bootloader
  mkdir -p "$DT" "$RAIZ/boot" "$RAIZ/dev" "$RAIZ/discos"
  : > "$RAIZ/proc/cmdline"; : > "$RAIZ/chamadas"
}
cmdline() { echo "$1" > "$RAIZ/proc/cmdline"; }
tryboot() { printf "$1" > "$DT/tryboot"; }                 # tryboot '\000\000\000\001'
modo() { printf "\000\000\000\00$1" > "$DT/boot-mode"; }   # modo <0 a 7>: o boot-mode do firmware (u32 big-endian)
disco() {   # disco <nome> <a|b|pc>: um cartao com a pasta a/ ou b/, ou o pen drive do ScrapCade de PC (boot/)
  case $2 in pc) d=$RAIZ/discos/$1/boot ;; *) d=$RAIZ/discos/$1/$2 ;; esac
  mkdir -p "$d"; echo sistema > "$d/tos.squashfs"
}
cartao() {   # cartao <comandos>: le o cartao.sh como o init le e roda os comandos (saida em $RAIZ/out e $RAIZ/saida)
  (
    export TOS_RAIZ="$RAIZ" PATH="$F:$PATH"
    . "$CARTAO"
    eval "$1"
  ) > "$RAIZ/out"
  echo $? > "$RAIZ/saida"
}
falhas=0
confere() { if eval "$2"; then :; else echo "falhou: $1"; falhas=$((falhas + 1)); fi; }
saiu() { [ "$(cat "$RAIZ/saida")" = "$1" ]; }
deu() { [ "$(cat "$RAIZ/out")" = "$1" ]; }
chamou() { grep -qxF "$1" "$RAIZ/chamadas"; }
morto() {   # morto <pid>: o processo acabou (ou so resta o registro dele, esperando o pai)
  [ -n "$1" ] && { [ ! -d "/proc/$1" ] || [ "$(sed 's/.*) //' "/proc/$1/stat" 2>/dev/null | cut -d' ' -f1)" = Z ]; }
}

# pasta_do_cartao: a pasta da versao (o cmdline.txt de cada pasta tem tos.pasta=); so uma letra minuscula
raiz; cmdline "console=tty1 tos.pasta=b quiet"; cartao pasta_do_cartao
confere pasta 'saiu 0 && deu b'
raiz; cmdline "console=tty1 quiet"; cartao pasta_do_cartao
confere pasta_sem 'saiu 0 && deu ""'
raiz; cmdline "console=tty1 tos.pasta=../x quiet"; cartao pasta_do_cartao
confere pasta_estranha 'saiu 0 && deu ""'

# tentativa_unica: o Pi ligou pelo tryboot.txt (o firmware diz no device-tree), ou a maquina virtual diz no cmdline
raiz; tryboot '\000\000\000\001'; cartao tentativa_unica
confere tentativa 'saiu 0'
raiz; tryboot '\000\000\000\000'; cartao tentativa_unica
confere tentativa_nao 'saiu 1'
raiz; cmdline "console=ttyAMA0 tos.pasta=b tos.tentativa=1"; cartao tentativa_unica
confere tentativa_cmdline 'saiu 0'
raiz; cartao tentativa_unica
confere tentativa_sem_nada 'saiu 1'

# discos_do_boot: so o tipo de disco de onde o Pi ligou (boot-mode 1 cartao, 4 e 5 USB, 6 NVMe); sem ele, os de hoje
raiz; modo 1; cartao discos_do_boot; confere discos_cartao 'saiu 0 && deu "/dev/mmcblk*"'
raiz; modo 4; cartao discos_do_boot; confere discos_usb 'saiu 0 && deu "/dev/sd*"'
raiz; modo 5; cartao discos_do_boot; confere discos_usb_bcm 'saiu 0 && deu "/dev/sd*"'
raiz; modo 6; cartao discos_do_boot; confere discos_nvme 'saiu 0 && deu "/dev/nvme*n*"'
raiz; modo 2; cartao discos_do_boot; confere discos_rede 'saiu 0 && deu "$HOJE"'
raiz; cartao discos_do_boot; confere discos_sem_firmware 'saiu 0 && deu "$HOJE"'

# tenta_cartao: monta so leitura e confere a pasta; sem ela, desmonta
raiz; disco mmcblk0p1 a; cartao 'tenta_cartao /dev/mmcblk0p1 a'
confere tenta 'saiu 0 && chamou "mount -o ro /dev/mmcblk0p1 $RAIZ/boot" && [ -f "$RAIZ/boot/a/tos.squashfs" ] &&
               ! grep -q ^umount "$RAIZ/chamadas"'
raiz; disco sda1 pc; cartao 'tenta_cartao /dev/sda1 a'
confere tenta_pen_drive_de_pc 'saiu 1 && chamou "umount $RAIZ/boot" && [ ! -e "$RAIZ/boot/boot" ]'
raiz; disco mmcblk0p1 b; cartao 'tenta_cartao /dev/mmcblk0p1 a'
confere tenta_outra_pasta 'saiu 1 && chamou "umount $RAIZ/boot"'
raiz; cartao 'tenta_cartao /dev/sdc1 a'
confere tenta_sem_disco 'saiu 1 && chamou "mount -o ro /dev/sdc1 $RAIZ/boot" && ! grep -q ^umount "$RAIZ/chamadas"'

# acha_cartao: o primeiro disco com a pasta, deixado montado
raiz; disco sda1 pc; disco sdb1 a; cartao 'acha_cartao a /dev/sda1 /dev/sdb1'
confere acha 'saiu 0 && deu /dev/sdb1 && [ -f "$RAIZ/boot/a/tos.squashfs" ]'
raiz; disco sda1 pc; cartao 'acha_cartao a /dev/sda1'
confere acha_nada 'saiu 1 && deu ""'

# dois ScrapCade de ARM (cartao USB e cartao SD) e um pen drive de PC, com o Pi ligado pelo USB: so os /dev/sd*, e
# o padrao que o discos_do_boot da e expandido como no init (aqui, dentro da raiz falsa)
raiz; modo 4; disco sda pc; disco sdb a; disco mmcblk0 a
: > "$RAIZ/dev/sda"; : > "$RAIZ/dev/sdb"; : > "$RAIZ/dev/mmcblk0"
cartao 'set --; for d in $TOS_RAIZ$(discos_do_boot); do set -- "$@" "${d#$TOS_RAIZ}"; done; acha_cartao a "$@"'
confere dois_cartoes_e_pen_drive_de_pc 'saiu 0 && deu /dev/sdb && chamou "mount -o ro /dev/sda $RAIZ/boot" &&
                                        ! grep -q mmcblk0 "$RAIZ/chamadas"'

# prazo_do_vigia: tos.prazo= (segundos), no minimo 90
raiz; cartao prazo_do_vigia; confere prazo 'saiu 0 && deu 90'
raiz; cmdline "tos.pasta=b tos.prazo=45"; cartao prazo_do_vigia; confere prazo_curto 'saiu 0 && deu 90'
raiz; cmdline "tos.pasta=b tos.prazo=300"; cartao prazo_do_vigia; confere prazo_longo 'saiu 0 && deu 300'
raiz; cmdline "tos.pasta=b tos.prazo=abc"; cartao prazo_do_vigia; confere prazo_estranho 'saiu 0 && deu 90'

# liga_vigia: o watchdog do BusyBox alimenta o vigia (-T 15 -t 5); depois do prazo, morre (kill -9, sem desarmar) e o
# vigia reinicia o aparelho 15 s depois
raiz; : > "$RAIZ/dev/watchdog"
cartao 'liga_vigia 1; s=$?; sleep 3; if morto "$VIGIA_PINGER"; then echo morto; else echo vivo; fi
        [ -n "$VIGIA_TEMPO" ] || echo sem_tempo; kill -9 $VIGIA_PINGER $VIGIA_TEMPO 2>/dev/null; exit $s'
confere vigia 'saiu 0 && chamou "watchdog -T 15 -t 5 -F $RAIZ/dev/watchdog" && deu morto'
raiz; cartao 'liga_vigia 1'
confere vigia_sem_dispositivo 'saiu 1 && ! grep -q ^watchdog "$RAIZ/chamadas"'

# tos-tentativa: com a marca /run-tos-tentativa, reinicia com "0 tryboot"; aqui, so o ensaio (imprime a chamada)
if gcc -std=gnu99 -Wall -Werror -o "$T/tos-tentativa" "$TENTATIVA"; then
  raiz; : > "$RAIZ/run-tos-tentativa"
  TOS_RAIZ=$RAIZ TOS_TENTATIVA_ENSAIO=1 "$T/tos-tentativa" > "$RAIZ/out"; echo $? > "$RAIZ/saida"
  confere tentativa_c 'saiu 0 && deu "reboot RESTART2 0 tryboot"'
  raiz; TOS_RAIZ=$RAIZ TOS_TENTATIVA_ENSAIO=1 "$T/tos-tentativa" > "$RAIZ/out"; echo $? > "$RAIZ/saida"
  confere tentativa_c_sem_marca 'saiu 0 && deu ""'
else
  echo "falhou: tentativa_c (o tos-tentativa nao compilou)"; falhas=$((falhas + 1))
fi

echo "teste-cartao: $falhas falhas"; exit $falhas
