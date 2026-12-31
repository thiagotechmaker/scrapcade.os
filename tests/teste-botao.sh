#!/bin/sh
# O botao de energia (external/board/common/rootfs-overlay/usr/bin/tos-botao-energia) sem QEMU, no PC que compila e
# no CI: sh tests/teste-botao.sh
# Uma copia do script le um /proc/cpuinfo falso (com "CPU part": ARM; com "model name": PC) e chama comandos falsos,
# que anotam o que receberam em $T/chamadas: kill, tos-sair-combo e tos-suspender; o pidof diz o menu aberto ($MENU) e
# o pgrep, o tos-jogar ($JOGO). No ARM o Raspberry nao suspende: jogando, o botao fecha o jogo; so com o menu, o menu
# abre as opcoes de energia; sem os dois (ligando), nada. No PC, o de antes.
# O fim confere o --fechar do tos-sair-combo de verdade: os processos que o tos-jogar abriu saem, e ele segue.
cd "$(dirname "$0")/.." || exit 1
O=$PWD/external/board/common/rootfs-overlay/usr/bin
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F=$T/falsos; mkdir -p "$F"
falso() {   # falso <arquivo> <nome anotado>
  printf '#!/bin/sh\nif [ $# -gt 0 ]; then echo "%s $*"; else echo "%s"; fi >> "%s/chamadas"\n' "$2" "$2" "$T" > "$F/$1"
}
falso kill-falso kill; falso tos-sair-combo-falso tos-sair-combo; falso tos-suspender-falso tos-suspender
printf '#!/bin/sh\n[ "$1" = scrapcade ] && [ -n "$MENU" ] && { echo "$MENU"; exit 0; }\nexit 1\n' > "$F/pidof"
printf '#!/bin/sh\n[ -n "$JOGO" ] && { echo "$JOGO"; exit 0; }\nexit 1\n' > "$F/pgrep"
chmod +x "$F"/*
printf 'processor\t: 0\nBogoMIPS\t: 108.00\nCPU implementer\t: 0x41\nCPU part\t: 0xd0b\n' > "$T/cpuinfo-arm"
printf 'processor\t: 0\nmodel name\t: Processador de Teste 3000\n' > "$T/cpuinfo-pc"
sed -e "s#/proc/cpuinfo#$T/cpuinfo#g; s#/tmp/tos-botao-energia.ultimo#$T/ultimo#g; s#kill -USR1#$F/kill-falso -USR1#g" \
    -e "s#/usr/bin/tos-sair-combo#$F/tos-sair-combo-falso#g; s#/usr/bin/tos-suspender#$F/tos-suspender-falso#g" \
    "$O/tos-botao-energia" > "$T/botao"
falhas=0
caso() {   # caso <nome> <arm|pc> <evento> <pid do menu> <pid do tos-jogar> <o que o botao fez ("": nada)>
  cp "$T/cpuinfo-$2" "$T/cpuinfo"; rm -f "$T/ultimo"; : > "$T/chamadas"
  MENU=$4 JOGO=$5 PATH="$F:$PATH" sh "$T/botao" "$3" > /dev/null 2>&1
  if [ "$(cat "$T/chamadas")" != "$6" ]; then
    echo "falhou: $1 (esperava '$6', veio '$(tr '\n' '|' < "$T/chamadas")')"; falhas=$((falhas + 1))
  fi
}
caso arm_jogando arm energia ""  4321 "tos-sair-combo --fechar 4321"
caso arm_menu    arm energia 555 ""   "kill -USR1 555"
caso arm_ligando arm energia ""  ""   ""
caso arm_tampa   arm tampa   ""  ""   ""
caso pc_menu     pc  energia 555 ""   "kill -USR1 555"
caso pc_jogando  pc  energia ""  4321 "tos-suspender"

# o --fechar do tos-sair-combo de verdade: um tos-jogar falso (um sh esperando dois processos de jogo); os dois saem,
# o sh segue (como o tos-jogar, que volta ao menu) e fica a marca de que o jogo foi fechado de proposito
sed "s#/tmp/tos-saiu-forcado#$T/saiu-forcado#g" "$O/tos-sair-combo" > "$T/sair-combo"
sh -c "sleep 300 & echo \$! > '$T/s1'; sleep 300 & echo \$! > '$T/s2'; wait; echo seguiu > '$T/seguiu'" &
J=$!
sleep 0.5
python3 "$T/sair-combo" --fechar $J > /dev/null 2>&1
i=0; while [ $i -lt 50 ] && [ ! -s "$T/seguiu" ]; do sleep 0.1; i=$((i + 1)); done
if [ ! -s "$T/seguiu" ]; then echo "falhou: fechar (os processos do jogo nao sairam, ou o tos-jogar saiu junto)"; falhas=$((falhas + 1)); fi
if [ ! -f "$T/saiu-forcado" ]; then echo "falhou: fechar_marca (sem a marca do jogo fechado de proposito)"; falhas=$((falhas + 1)); fi
kill $J $(cat "$T/s1" "$T/s2" 2>/dev/null) 2>/dev/null   # o tos-jogar falso primeiro: sem ele, nada escreve depois

if [ $falhas -eq 0 ]; then echo "teste-botao: tudo certo"; else echo "teste-botao: $falhas falha(s)"; fi
[ $falhas -eq 0 ]
