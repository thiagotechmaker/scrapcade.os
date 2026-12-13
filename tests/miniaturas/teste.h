// Testes da fileira e das miniaturas no PC que compila (g++, sem SDL). tests/miniaturas/rodar.sh compila e roda
// cada teste_*.cpp. Cada CHECK que falha imprime arquivo, linha e a condicao; o teste termina com return falhas != 0.
#pragma once
#include <cstdio>

static int falhas;
#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::printf("%s:%d: falhou: %s\n", __FILE__, __LINE__, #cond);                \
            falhas++;                                                                     \
        }                                                                                 \
    } while (0)
