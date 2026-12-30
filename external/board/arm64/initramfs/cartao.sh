# ScrapCade: a partida pelo cartao do ARM (Raspberry Pi). So o initrd de ARM tem este arquivo; o init le no comeco.
# O cartao tem duas pastas de versao (a/ e b/). O firmware do Pi liga a do config.txt, ou a do tryboot.txt na tentativa
# unica de uma versao nova, e o cmdline.txt de cada pasta diz qual e ela (tos.pasta=). Funcoes:
#   pasta_do_cartao  imprime a pasta (tos.pasta=, so uma letra minuscula); fora disso, nada
#   tentativa_unica  0 se o Pi ligou pelo tryboot.txt (ou com tos.tentativa=1, na maquina virtual)
#   discos_do_boot   os padroes de disco do tipo de onde o Pi ligou (boot-mode do firmware); sem ele, os de hoje
#   tenta_cartao     tenta_cartao <disco> <pasta>: monta so leitura em /boot e confere <pasta>/tos.squashfs
#   acha_cartao      acha_cartao <pasta> <disco>...: imprime o primeiro disco com a pasta e o deixa montado
#   prazo_do_vigia   tos.prazo= (segundos ate o vigia reiniciar o Pi), no minimo 90
#   liga_vigia       liga_vigia <segundos>: arma o vigia do aparelho; os PIDs ficam em VIGIA_PINGER e VIGIA_TEMPO
# Todo caminho comeca com $TOS_RAIZ, vazio no initrd de verdade (tests/teste-cartao.sh usa uma raiz falsa).

valor_do_cmdline() {   # valor_do_cmdline <nome>: o valor do ultimo <nome>= do cmdline (nada, se nao tiver)
  local a v=""
  for a in $(cat "$TOS_RAIZ/proc/cmdline" 2>/dev/null); do case "$a" in "$1"=*) v=${a#"$1"=} ;; esac; done
  echo "$v"
}

pasta_do_cartao() {
  local p
  p=$(valor_do_cmdline tos.pasta)
  case "$p" in [a-z]) echo "$p" ;; esac
  return 0
}

bytes_do_firmware() {   # bytes_do_firmware <propriedade>: os bytes de chosen/bootloader/<propriedade> em hexadecimal
  local f="$TOS_RAIZ/proc/device-tree/chosen/bootloader/$1"
  [ -f "$f" ] && od -An -tx1 "$f" | tr -d ' \n'
}

tentativa_unica() {
  [ "$(bytes_do_firmware tryboot)" = 00000001 ] && return 0
  [ "$(valor_do_cmdline tos.tentativa)" = 1 ]
}

discos_do_boot() {   # boot-mode: 1 cartao SD, 4 e 5 USB, 6 NVMe (os mesmos numeros do BOOT_ORDER do Pi)
  case "$(bytes_do_firmware boot-mode)" in
    00000001) echo '/dev/mmcblk*' ;;
    00000004|00000005) echo '/dev/sd*' ;;
    00000006) echo '/dev/nvme*n*' ;;
    *) echo '/dev/sd* /dev/nvme*n* /dev/mmcblk* /dev/vd* /dev/sr*' ;;
  esac
}

tenta_cartao() {
  mount -o ro "$1" "$TOS_RAIZ/boot" 2>/dev/null || return 1
  [ -f "$TOS_RAIZ/boot/$2/tos.squashfs" ] && return 0
  umount "$TOS_RAIZ/boot"; return 1
}

acha_cartao() {
  local p="$1" d
  shift
  for d in "$@"; do tenta_cartao "$d" "$p" && { echo "$d"; return 0; }; done
  return 1
}

prazo_do_vigia() {
  local n
  n=$(valor_do_cmdline tos.prazo)
  case "$n" in ''|*[!0-9]*) n=90 ;; esac
  [ "$n" -ge 90 ] 2>/dev/null || n=90
  echo "$n"
}

liga_vigia() {
  # o watchdog do BusyBox alimenta o vigia a cada 5 s; sem alimento, o vigia reinicia o aparelho em 15 s. Depois do
  # prazo, morre com kill -9, sem desarmar (com SIGTERM ele desarma); a confirmacao do boot desarma antes disso.
  [ -e "$TOS_RAIZ/dev/watchdog" ] || return 1
  watchdog -T 15 -t 5 -F "$TOS_RAIZ/dev/watchdog" > /dev/null 2>&1 &
  VIGIA_PINGER=$!
  ( sleep "$1"; kill -9 "$VIGIA_PINGER" ) > /dev/null 2>&1 &
  VIGIA_TEMPO=$!
  return 0
}
