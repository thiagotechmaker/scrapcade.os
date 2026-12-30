# ScrapCade: a atualizacao A/B no initrd. O init le este arquivo no comeco e usa tres funcoes:
#   conta_tentativa  versao nova ainda em teste: conta as partidas; na terceira sem chegar ao ScrapCade, volta
#   volta_anterior   poe de volta a versao anterior, no arranjo que estiver no pen drive, e reinicia
#   confere_par      logo depois de montar o /lower: o sistema tem os modulos do nucleo que ligou, da mesma compilacao?
# Todo caminho comeca com $TOS_RAIZ, vazio no initrd de verdade (tests/teste-par.sh usa uma raiz falsa).

volta_dos_dados() {   # pen drive de 1 GB, ja trocado: a anterior esta na SCRAP-DADOS; devolve 1 se nao der
  local b="$TOS_RAIZ/boot/boot" dev ant
  dev=$(blkid | sed -n 's/^\([^:]*\):.*LABEL="SCRAP-DADOS".*/\1/p' | head -1)
  mkdir -p "$TOS_RAIZ/dados"
  [ -n "$dev" ] && mount -t exfat "$dev" "$TOS_RAIZ/dados" 2>/dev/null || return 1
  ant="$TOS_RAIZ/dados$(cat "$b/tos-anterior-nos-dados")"
  [ -f "$ant" ] || { umount "$TOS_RAIZ/dados"; return 1; }
  fala "$1"
  rm -f "$b/tos.squashfs"
  cp "$ant" "$b/tos.squashfs"
  [ -f "$b/bzImage-anterior" ] && mv "$b/bzImage-anterior" "$b/bzImage"
  [ -f "$b/initrd-anterior.gz" ] && mv "$b/initrd-anterior.gz" "$b/initrd.gz"
  rm -f "$b/tos-anterior-nos-dados"
  sync
  umount "$TOS_RAIZ/dados"
}

volta_anterior() {   # volta_anterior <mensagem>: so devolve (1) quando nao ha anterior; ai a partida segue com esta
  local b="$TOS_RAIZ/boot/boot"
  mount -o remount,rw "$TOS_RAIZ/boot" 2>/dev/null
  if [ -f "$b/tos-anterior.squashfs" ]; then
    # pen drive de 2 GB: a de agora fica com os nomes "com problema" e a anterior volta para os nomes normais
    fala "$1"
    mv "$b/tos.squashfs" "$b/tos-com-problema.squashfs"
    mv "$b/tos-anterior.squashfs" "$b/tos.squashfs"
    [ -f "$b/bzImage-anterior" ] && mv "$b/bzImage" "$b/bzImage-com-problema" && mv "$b/bzImage-anterior" "$b/bzImage"
    [ -f "$b/initrd-anterior.gz" ] && mv "$b/initrd.gz" "$b/initrd-com-problema.gz" && mv "$b/initrd-anterior.gz" "$b/initrd.gz"
  elif [ -f "$b/tos-anterior-nos-dados" ] && volta_dos_dados "$1"; then
    :
  elif [ -f "$b/tos-trocar-pelos-dados" ]; then
    # pen drive de 1 GB sem a troca (a SCRAP-DADOS nao apareceu): o sistema ainda e o anterior; volta o nucleo dele
    fala "$1"
    [ -f "$b/bzImage-anterior" ] && mv "$b/bzImage-anterior" "$b/bzImage"
    [ -f "$b/initrd-anterior.gz" ] && mv "$b/initrd-anterior.gz" "$b/initrd.gz"
    rm -f "$b/tos-trocar-pelos-dados"
  else
    # nenhuma anterior para voltar: para de contar, e a partida segue sem reiniciar em laco
    rm -f "$b/tos-testando"
    sync
    mount -o remount,ro "$TOS_RAIZ/boot" 2>/dev/null
    return 1
  fi
  rm -f "$b/tos-testando" "$b/tos-nova-versao"
  sync
  mount -o remount,ro "$TOS_RAIZ/boot" 2>/dev/null
  reboot -f
}

conta_tentativa() {   # usa o SIS que o init escolheu (tos.sistema= no menu de boot)
  local b="$TOS_RAIZ/boot/boot" n
  [ "$SIS" = tos.squashfs ] && [ -f "$b/tos-testando" ] || return 0
  [ -f "$b/tos-anterior-nos-dados" ] || [ -f "$b/tos-anterior.squashfs" ] || return 0
  mount -o remount,rw "$TOS_RAIZ/boot" 2>/dev/null
  n=$(cat "$b/tos-testando" 2>/dev/null); n=$((${n:-0} + 1))
  if [ "$n" -ge 3 ]; then
    volta_anterior "ScrapCade: a versao nova nao ligou 3 vezes; voltando para a anterior."
    return 0
  fi
  echo "$n" > "$b/tos-testando"
  sync
  mount -o remount,ro "$TOS_RAIZ/boot" 2>/dev/null
}

confere_par() {   # usa o SIS que o init montou em /lower
  local v
  v=$(uname -r)
  # par certo: os modulos deste nucleo, da mesma compilacao (a marca que a construcao grava igual ao uname -v)
  [ "$(cat "$TOS_RAIZ/lower/lib/modules/$v/tos-nucleo" 2>/dev/null)" = "$(uname -v)" ] && return 0
  # entrada "Sistema anterior" com um nucleo de outro par: reinicia, e a partida seguinte vem pela entrada normal
  grep -q "tos.sistema=" "$TOS_RAIZ/proc/cmdline" && { reboot -f; return 1; }
  if [ -f "$TOS_RAIZ/boot/boot/tos-testando" ]; then
    umount "$TOS_RAIZ/lower"   # o sistema montado prende o espaco do arquivo, e a troca pode precisar dele
    volta_anterior "ScrapCade: o nucleo nao combina com o sistema; voltando para a versao anterior." && return 1
    mount -t squashfs -o ro "$TOS_RAIZ/boot/boot/$SIS" "$TOS_RAIZ/lower"   # sem anterior: segue com este
  fi
  return 1   # a partida segue sem os modulos, e o S02nucleo anota
}
