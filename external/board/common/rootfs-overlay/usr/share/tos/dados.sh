# ScrapCade: a particao de dados SCRAP-DADOS (o S00dados carrega este arquivo; so POSIX, para o busybox ash).
#   dados           a SCRAP-DADOS que o sistema usa. No PC, a primeira de qualquer disco, como sempre. No cartao do ARM
#                   (tos.pasta= no cmdline), so a do disco de onde o sistema ligou (o /run-tos-boot do initrd): um pen
#                   drive de PC ligado junto nao entra.
#   criar           cria a SCRAP-DADOS no espaco livre do disco de onde o sistema ligou (no primeiro boot)
#   disco_de        disco_de <particao>: /dev/mmcblk0p1 -> /dev/mmcblk0, /dev/sda1 -> /dev/sda
#   dados_do_disco  dados_do_disco <disco>: a SCRAP-DADOS desse disco, pela saida do blkid
# Os pen drives gravados antes da troca de nome usam TOS-DADOS e continuam valendo. Todo caminho comeca com $TOS_RAIZ,
# vazio no sistema de verdade (tests/teste-dados-arm.sh usa uma raiz falsa).

particoes_de_dados() { blkid | sed -n 's/^\([^:]*\):.*LABEL="\(SCRAP-DADOS\|TOS-DADOS\)".*/\1/p'; }

disco_de() {
  case "${1##*/}" in
    mmcblk*p[0-9]*|nvme*p[0-9]*|loop*p[0-9]*) echo "${1%p[0-9]*}" ;;   # disco que termina em numero: particao com p
    mmcblk*|nvme*|loop*) echo "$1" ;;
    *[0-9]) echo "${1%%[0-9]*}" ;;                                     # sda1, vdb2: o numero vem direto
    *) echo "$1" ;;
  esac
}

dados_do_disco() {   # o numero da particao e casado por inteiro: /dev/sda nao pega /dev/sdaa1
  local pre="$1" p r
  case "$1" in *[0-9]) pre="$1p" ;; esac
  for p in $(particoes_de_dados); do
    r=${p#"$pre"}
    [ "$r" != "$p" ] || continue
    case "$r" in ''|*[!0-9]*) continue ;; esac
    echo "$p"; return 0
  done
  return 0
}

dados() {
  case " $(cat "$TOS_RAIZ/proc/cmdline" 2>/dev/null) " in
    *" tos.pasta="*) dados_do_disco "$(disco_de "$(cat "$TOS_RAIZ/run-tos-boot" 2>/dev/null)")" ;;
    *) particoes_de_dados | head -1 ;;
  esac
}

criar() {
  boot=$(cat "$TOS_RAIZ/run-tos-boot" 2>/dev/null)
  case "$boot" in /dev/sr*|"") return 1 ;; esac            # DVD ou .iso: nao da para criar
  part=${boot##*/}
  [ -e "$TOS_RAIZ/sys/class/block/$part/partition" ] || return 1   # .iso gravado direto: sem tabela de particoes
  disco=$(basename "$(readlink -f "$TOS_RAIZ/sys/class/block/$part/..")")
  dev=/dev/$disco
  grep -q " /boot vfat" "$TOS_RAIZ/proc/mounts" || return 1        # o .iso (iso9660) nao ganha particao
  tipo=$(sfdisk -d "$dev" 2>/dev/null | sed -n 's/^label: *//p')
  # GPT gravado num disco maior: leva a copia da tabela para o fim do disco de verdade
  [ "$tipo" = gpt ] && sfdisk --relocate gpt-bak-std "$dev" >/dev/null 2>&1
  livre=$(sfdisk -F "$dev" 2>/dev/null | sed -n 's/.* \([0-9]*\) bytes.*/\1/p' | head -1)
  [ -n "$livre" ] && [ "$livre" -gt 1073741824 ] || return 1   # menos de 1 GB livre: deixa quieto
  msg "ScrapCade: criando a particao de dados (SCRAP-DADOS) no espaco livre do disco..."
  if [ "$tipo" = gpt ]; then novotipo=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7; else novotipo=7; fi
  echo ",,$novotipo" | sfdisk --append --no-reread "$dev" >/dev/null 2>&1 || return 1
  n=$(sfdisk -l "$dev" 2>/dev/null | grep -c "^$dev")
  partx -a --nr "$n" "$dev" 2>/dev/null || partx -u "$dev" 2>/dev/null || true
  sleep 1
  case "$disco" in nvme*|mmcblk*|loop*) novo=${dev}p$n ;; *) novo=$dev$n ;; esac
  [ -b "$TOS_RAIZ$novo" ] || return 1
  mkfs.exfat -L SCRAP-DADOS "$novo" >/dev/null 2>&1 || return 1
  msg "ScrapCade: particao de dados pronta."
}
