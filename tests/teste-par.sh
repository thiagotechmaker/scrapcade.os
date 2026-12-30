#!/bin/sh
# O par nucleo e sistema (initramfs/atualizacao.sh e o servico S02nucleo) numa raiz falsa, sem QEMU, no PC que
# compila e no CI: sh tests/teste-par.sh
# Cada caso monta uma raiz nova (TOS_RAIZ) e usa comandos falsos no comeco do PATH: reboot, mount e umount anotam a
# chamada em $RAIZ/chamadas; uname imprime $RAIZ/uname (com -v, $RAIZ/uname-v: a marca do nucleo); blkid acha a
# SCRAP-DADOS ($RAIZ/dados) so se existir
# $RAIZ/tem-dados; sync e sleep voltam na hora. Cada arquivo do pen drive tem uma palavra, para conferir as trocas.
cd "$(dirname "$0")/.." || exit 1
ATU=$PWD/external/board/common/initramfs/atualizacao.sh
S02=$PWD/external/board/common/rootfs-overlay/etc/init.d/S02nucleo
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F=$T/falsos; mkdir -p "$F"
for c in reboot mount umount; do printf '#!/bin/sh\necho "%s $*" >> "$TOS_RAIZ/chamadas"\n' $c > "$F/$c"; done
cat > "$F/uname" <<'X'
#!/bin/sh
if [ "$1" = -v ]; then cat "$TOS_RAIZ/uname-v"; else cat "$TOS_RAIZ/uname"; fi
X
cat > "$F/blkid" <<'X'
#!/bin/sh
[ -f "$TOS_RAIZ/tem-dados" ] && echo '/dev/sdb2: LABEL="SCRAP-DADOS" UUID="1A2B-3C4D" TYPE="exfat"'
exit 0
X
printf '#!/bin/sh\nexit 0\n' > "$F/sync"; cp "$F/sync" "$F/sleep"
chmod +x "$F"/*
# a marca do nucleo (o uname -v), com espacos e um "#" na frente, como a de verdade; e a de outra compilacao
MARCA='#9 SMP PREEMPT_DYNAMIC Mon Dec 29 10:18:50 -03 2026'
OUTRA='#8 SMP PREEMPT_DYNAMIC Wed Dec 23 10:18:50 -03 2026'

raiz() {   # raiz nova: pen drive com a versao nova (nucleo 6.18.70), sem nenhuma anterior
  RAIZ=$(mktemp -d "$T/raiz.XXXXXX"); B=$RAIZ/boot/boot
  mkdir -p "$B" "$RAIZ/proc" "$RAIZ/lower/lib/modules" "$RAIZ/dados" "$RAIZ/lib/modules" "$RAIZ/userdata/system"
  : > "$RAIZ/proc/cmdline"; : > "$RAIZ/chamadas"
  echo 6.18.70 > "$RAIZ/uname"; echo "$MARCA" > "$RAIZ/uname-v"
  echo nova > "$B/tos.squashfs"; echo bz-nova > "$B/bzImage"; echo ir-nova > "$B/initrd.gz"
}
# modulos <versao> [pasta]: o sistema montado em /lower (ou na pasta, para o S02nucleo) tem os modulos deste nucleo,
# da mesma compilacao (marca igual ao uname -v); sem_marca: os modulos sem a marca; outra_marca: de outra compilacao
modulos() { sem_marca "$@"; echo "$MARCA" > "$RAIZ/${2:-lower/lib/modules}/$1/tos-nucleo"; }
sem_marca() { mkdir -p "$RAIZ/${2:-lower/lib/modules}/$1"; }
outra_marca() { sem_marca "$@"; echo "$OUTRA" > "$RAIZ/${2:-lower/lib/modules}/$1/tos-nucleo"; }
nucleo_anterior() { echo bz-anterior > "$B/bzImage-anterior"; echo ir-anterior > "$B/initrd-anterior.gz"; }
em_teste() { echo "$1" > "$B/tos-testando"; echo v0.25.0-beta > "$B/tos-nova-versao"; }
par() {    # par <funcao>: le o atualizacao.sh como o init le, escolhe o SIS como o init e chama a funcao
  (
    export TOS_RAIZ="$RAIZ" PATH="$F:$PATH"
    fala() { echo "fala $*" >> "$TOS_RAIZ/chamadas"; }
    SIS=tos.squashfs
    for a in $(cat "$RAIZ/proc/cmdline"); do case "$a" in tos.sistema=*) SIS=${a#tos.sistema=} ;; esac; done
    . "$ATU"
    "$1"
  )
  echo $? > "$RAIZ/saida"
}
s02() { TOS_RAIZ=$RAIZ PATH="$F:$PATH" sh "$S02" start; }
foto() { (cd "$B" && for f in *; do printf '%s=%s\n' "$f" "$(cat "$f")"; done); }
falhas=0
confere() { if eval "$2"; then :; else echo "falhou: $1"; falhas=$((falhas + 1)); fi; }
tem() { [ "$(cat "$B/$1" 2>/dev/null)" = "$2" ]; }       # tem <arquivo do pen drive> <palavra>
sem() { for f in "$@"; do [ ! -e "$B/$f" ] || return 1; done; }
saiu() { [ "$(cat "$RAIZ/saida")" = "$1" ]; }
reiniciou() { grep -q '^reboot' "$RAIZ/chamadas"; }
falou() { grep -qxF "fala $1" "$RAIZ/chamadas"; }
soltou_lower() {   # desmontou o /lower antes de mexer no pen drive (o sistema montado prende o espaco do arquivo)
  l=$(grep -n "^umount $RAIZ/lower\$" "$RAIZ/chamadas" | head -1 | cut -d: -f1)
  r=$(grep -n '^reboot' "$RAIZ/chamadas" | head -1 | cut -d: -f1)
  [ -n "$l" ] && [ -n "$r" ] && [ "$l" -lt "$r" ]
}
NAO_COMBINA="ScrapCade: o nucleo nao combina com o sistema; voltando para a versao anterior."
TRES_VEZES="ScrapCade: a versao nova nao ligou 3 vezes; voltando para a anterior."

# confere_par: o sistema tem os modulos do nucleo que ligou, da mesma compilacao (a marca do nucleo igual ao uname -v)
raiz; modulos 6.18.70; par confere_par
confere modulos_presentes 'saiu 0 && ! reiniciou'

# o mesmo numero de nucleo (6.18.70), mas o sistema sem a marca ou com a de outra compilacao: par errado
raiz; sem_marca 6.18.70; echo anterior > "$B/tos-anterior.squashfs"; nucleo_anterior; em_teste 1; par confere_par
confere sem_marca_volta 'tem tos.squashfs anterior && tem bzImage bz-anterior && reiniciou && falou "$NAO_COMBINA"'
raiz; outra_marca 6.18.70; echo anterior > "$B/tos-anterior.squashfs"; nucleo_anterior; em_teste 1; par confere_par
confere outra_marca_volta 'tem tos.squashfs anterior && tem bzImage bz-anterior && reiniciou && falou "$NAO_COMBINA"'
raiz; outra_marca 6.18.70; echo anterior > "$B/tos-anterior.squashfs"; nucleo_anterior
echo "quiet tos.sistema=tos-anterior.squashfs" > "$RAIZ/proc/cmdline"; antes=$(foto); par confere_par
confere outra_marca_entrada_anterior 'reiniciou && [ "$(foto)" = "$antes" ]'
raiz; outra_marca 6.18.70; nucleo_anterior; antes=$(foto); par confere_par
confere outra_marca_sem_teste 'saiu 1 && ! reiniciou && [ "$(foto)" = "$antes" ]'

raiz; modulos 6.12.47; echo anterior > "$B/tos-anterior.squashfs"; nucleo_anterior
echo "quiet tos.sistema=tos-anterior.squashfs" > "$RAIZ/proc/cmdline"; antes=$(foto); par confere_par
confere sistema_anterior_reinicia 'reiniciou'
confere sistema_anterior_nao_mexe '[ "$(foto)" = "$antes" ]'

raiz; modulos 6.12.47; echo anterior > "$B/tos-anterior.squashfs"; nucleo_anterior; em_teste 1; par confere_par
confere 2gb_sistema 'tem tos.squashfs anterior && tem tos-com-problema.squashfs nova'
confere 2gb_nucleo 'tem bzImage bz-anterior && tem bzImage-com-problema bz-nova'
confere 2gb_initrd 'tem initrd.gz ir-anterior && tem initrd-com-problema.gz ir-nova'
confere 2gb_marcas 'sem tos-testando tos-nova-versao tos-anterior.squashfs bzImage-anterior initrd-anterior.gz'
confere 2gb_reinicia 'reiniciou && soltou_lower && falou "$NAO_COMBINA"'

raiz; modulos 6.12.47; nucleo_anterior; em_teste 1; : > "$RAIZ/tem-dados"
echo /.anterior/tos-anterior.squashfs > "$B/tos-anterior-nos-dados"
mkdir -p "$RAIZ/dados/.anterior"; echo anterior > "$RAIZ/dados/.anterior/tos-anterior.squashfs"; par confere_par
confere 1gb_trocado 'tem tos.squashfs anterior && tem bzImage bz-anterior && tem initrd.gz ir-anterior'
confere 1gb_trocado_marcas 'sem tos-anterior-nos-dados tos-testando tos-nova-versao bzImage-anterior initrd-anterior.gz'
confere 1gb_trocado_reinicia 'reiniciou && soltou_lower && falou "$NAO_COMBINA"'
confere 1gb_trocado_dados 'grep -q "^mount .*$RAIZ/dados\$" "$RAIZ/chamadas" && grep -q "^umount $RAIZ/dados\$" "$RAIZ/chamadas"'

raiz; modulos 6.12.47; nucleo_anterior; em_teste 0; echo antiga > "$B/tos.squashfs"
echo /.atualizacao/tos.squashfs > "$B/tos-trocar-pelos-dados"; par confere_par
confere 1gb_sem_dados 'tem bzImage bz-anterior && tem initrd.gz ir-anterior && tem tos.squashfs antiga'
confere 1gb_sem_dados_marcas 'sem tos-trocar-pelos-dados tos-testando tos-nova-versao'
confere 1gb_sem_dados_reinicia 'reiniciou && falou "$NAO_COMBINA"'

raiz; modulos 6.12.47; nucleo_anterior; antes=$(foto); par confere_par
confere sem_saida 'saiu 1 && ! reiniciou && [ "$(foto)" = "$antes" ]'

raiz; modulos 6.12.47; em_teste 1; par confere_par
confere sem_anterior 'saiu 1 && ! reiniciou && sem tos-testando && tem tos.squashfs nova && tem bzImage bz-nova'

raiz; modulos 6.12.47; nucleo_anterior; em_teste 1
echo /.anterior/tos-anterior.squashfs > "$B/tos-anterior-nos-dados"; par confere_par
confere 1gb_trocado_sem_dados 'saiu 1 && ! reiniciou && sem tos-testando && tem tos.squashfs nova && tem bzImage bz-nova'
confere sem_anterior_monta_de_novo 'grep -q "^mount -t squashfs -o ro $B/tos.squashfs $RAIZ/lower\$" "$RAIZ/chamadas"'

raiz; modulos 6.12.47; nucleo_anterior; em_teste 1; : > "$RAIZ/tem-dados"
echo /.anterior/tos-anterior.squashfs > "$B/tos-anterior-nos-dados"; par confere_par
confere 1gb_trocado_sem_arquivo 'saiu 1 && ! reiniciou && sem tos-testando && tem tos.squashfs nova'
confere 1gb_trocado_sem_arquivo_solta 'grep -q "^umount $RAIZ/dados\$" "$RAIZ/chamadas"'

# conta_tentativa: na terceira partida sem chegar ao ScrapCade, volta; antes disso, so conta
raiz; echo anterior > "$B/tos-anterior.squashfs"; nucleo_anterior; em_teste 2; par conta_tentativa
confere terceira_volta 'tem tos.squashfs anterior && tem bzImage bz-anterior && sem tos-testando'
confere terceira_reinicia 'reiniciou && falou "$TRES_VEZES"'
raiz; echo anterior > "$B/tos-anterior.squashfs"; nucleo_anterior; em_teste 0; par conta_tentativa
confere primeira_conta 'tem tos-testando 1 && tem tos.squashfs nova && ! reiniciou'
raiz; echo anterior > "$B/tos-anterior.squashfs"; nucleo_anterior; em_teste 1
echo "quiet tos.sistema=tos-anterior.squashfs" > "$RAIZ/proc/cmdline"; par conta_tentativa
confere entrada_anterior_nao_conta 'tem tos-testando 1 && ! reiniciou'
raiz; nucleo_anterior; em_teste 2; echo /.anterior/tos-anterior.squashfs > "$B/tos-anterior-nos-dados"
par conta_tentativa
confere terceira_sem_dados_sem_laco 'sem tos-testando && ! reiniciou && tem tos.squashfs nova'

# S02nucleo: quem entra pelo initrd antigo
L=userdata/system/logs/nucleo.log
raiz; echo "quiet tos.sistema=tos-anterior.squashfs" > "$RAIZ/proc/cmdline"; s02
confere s02_entrada_anterior 'tail -n 1 "$RAIZ/$L" | grep -q " nucleo 6.18.70: o sistema nao tem os modulos dele; voltando para a entrada normal\$" && reiniciou'
raiz; s02
confere s02_anota 'tail -n 1 "$RAIZ/$L" | grep -q " nucleo 6.18.70: o sistema nao tem os modulos dele\$" && ! reiniciou'
raiz; modulos 6.18.70 lib/modules; s02
confere s02_modulos_certos '[ ! -e "$RAIZ/$L" ] && ! reiniciou'
raiz; sem_marca 6.18.70 lib/modules; s02
confere s02_sem_marca 'tail -n 1 "$RAIZ/$L" | grep -q " nucleo 6.18.70: os modulos do sistema sao de outra compilacao do nucleo\$" && ! reiniciou'
raiz; outra_marca 6.18.70 lib/modules; echo "quiet tos.sistema=tos-anterior.squashfs" > "$RAIZ/proc/cmdline"; s02
confere s02_outra_marca_entrada_anterior 'tail -n 1 "$RAIZ/$L" | grep -q " nucleo 6.18.70: os modulos do sistema sao de outra compilacao do nucleo; voltando para a entrada normal\$" && reiniciou'

echo "teste-par: $falhas falhas"; exit $falhas
