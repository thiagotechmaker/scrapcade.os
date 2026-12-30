#!/bin/sh
# O relogio do ARM (external/board/arm64/rootfs-overlay/etc/init.d/S03relogio) numa raiz falsa, sem QEMU, no PC que
# compila e no CI: sh tests/teste-relogio.sh
# Comandos falsos no comeco do PATH: o date +%s imprime $AGORA, e o date -s @N anota "date -s @N" em $RAIZ/chamadas; o
# sleep anota "sleep N" e espera de verdade (no maximo 30 s), para a gravacao de hora em hora nao girar sem parar.
cd "$(dirname "$0")/.." || exit 1
S03=$PWD/external/board/arm64/rootfs-overlay/etc/init.d/S03relogio
DORME=$(command -v sleep)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F=$T/falsos; mkdir -p "$F"
cat > "$F/date" <<'X'
#!/bin/sh
case "$1" in
  +%s) echo "${AGORA:-0}" ;;
  *) echo "date $*" >> "$TOS_RAIZ/chamadas" ;;
esac
X
printf '#!/bin/sh\necho "sleep $*" >> "$TOS_RAIZ/chamadas"\nexec %s 30\n' "$DORME" > "$F/sleep"
chmod +x "$F"/*
COMPILACAO=1797000000

raiz() {   # raiz nova: a hora da compilacao gravada no sistema, sem hora.txt
  RAIZ=$(mktemp -d "$T/raiz.XXXXXX")
  mkdir -p "$RAIZ/userdata/system" "$RAIZ/usr/share/tos" "$RAIZ/tmp"
  echo $COMPILACAO > "$RAIZ/usr/share/tos/hora-da-compilacao"; : > "$RAIZ/chamadas"
}
s03() { AGORA=$2 TOS_RAIZ=$RAIZ PATH="$F:$PATH" sh "$S03" "$1" > /dev/null 2>&1; }   # s03 <start|stop> <AGORA>
pid() { cat "$RAIZ/tmp/tos-relogio.pid" 2>/dev/null; }
para() { [ -n "$(pid)" ] && kill "$(pid)" 2>/dev/null; return 0; }   # sem o stop, que grava o hora.txt
falhas=0
confere() { if eval "$2"; then :; else echo "falhou: $1"; falhas=$((falhas + 1)); fi; }
chamou() { grep -qxF "$1" "$RAIZ/chamadas"; }
acertou() { grep -q "^date -s" "$RAIZ/chamadas"; }
morto() {   # morto <pid>: o processo acabou (ou so resta o registro dele, esperando o pai)
  [ -n "$1" ] && { [ ! -d "/proc/$1" ] || [ "$(sed 's/.*) //' "/proc/$1/stat" 2>/dev/null | cut -d' ' -f1)" = Z ]; }
}
espera() {   # espera <comandos>: ate 3 s para a condicao valer
  i=0; while [ $i -lt 30 ]; do eval "$1" && return 0; "$DORME" 0.1; i=$((i + 1)); done; return 1
}

# ao ligar com a data atrasada (Pi sem relogio com bateria): a maior entre o hora.txt e a hora da compilacao
raiz; echo 1798000000 > "$RAIZ/userdata/system/hora.txt"; s03 start 0
confere atrasado_com_hora 'chamou "date -s @1798000000"'
para
raiz; s03 start 0
confere atrasado_sem_hora 'chamou "date -s @1797000000"'
para
raiz; echo abc > "$RAIZ/userdata/system/hora.txt"; s03 start 0
confere hora_lixo 'chamou "date -s @1797000000"'
para
raiz; echo 1796000000 > "$RAIZ/userdata/system/hora.txt"; s03 start 0
confere hora_antes_da_compilacao 'chamou "date -s @1797000000"'
para
# em dia: nao mexe
raiz; echo 1798000000 > "$RAIZ/userdata/system/hora.txt"; s03 start 1799000000
confere em_dia '! acertou && [ -n "$(pid)" ]'
para

# de hora em hora em segundo plano, e o stop para a gravacao e grava a hora de agora
raiz; s03 start 1799000000; p=$(pid)
confere gravando 'espera "chamou \"sleep 3600\"" && [ -n "$p" ] && ! morto "$p"'
s03 stop 1799000500
confere parar '[ "$(cat "$RAIZ/userdata/system/hora.txt" 2>/dev/null)" = 1799000500 ] && espera "morto $p"'
para

echo "teste-relogio: $falhas falhas"; exit $falhas
