#!/bin/bash
# Testes da fileira de consoles e das miniaturas no PC que compila (g++, sem SDL): bash tests/miniaturas/rodar.sh
# Compila e roda cada tests/miniaturas/teste_*.cpp. Sai com erro se algum teste nao compilar ou tiver falha.
cd "$(dirname "$0")/../.." || exit 1
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
erro=0
for t in tests/miniaturas/teste_*.cpp; do
  n=$(basename "$t" .cpp)
  if ! g++ -std=c++17 -O2 -Wall -Wno-unused-function -Werror -I external/package/scrapcade/src -o "$B/$n" "$t"; then
    echo "$n: nao compilou"; erro=1; continue
  fi
  saida=$("$B/$n"); r=$?
  [ -n "$saida" ] && echo "$saida"
  echo "$n: $(printf '%s' "$saida" | grep -c ': falhou: ') falhas"
  [ $r -eq 0 ] || erro=1
done
exit $erro
