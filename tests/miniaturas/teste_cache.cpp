// Cache dos fundos do menu: guarda ate o maximo e solta o usado ha mais tempo.
#include "teste.h"
#include "cache.h"
#include <vector>
int main() {
    std::vector<int> soltos;
    Cache::LRU<int> c(2, [&](int &v) { soltos.push_back(v); });
    c.guardar("a", 1);
    c.guardar("b", 2);
    CHECK(c.tamanho() == 2 && soltos.empty());
    CHECK(c.achar("a") && *c.achar("a") == 1);   // o "a" passa a ser o usado mais recente
    c.guardar("c", 3);                             // passa do maximo: sai o "b", usado ha mais tempo
    CHECK(c.tamanho() == 2);
    CHECK(soltos == std::vector<int>{2});
    CHECK(c.achar("b") == nullptr);
    CHECK(c.achar("a") && c.achar("c"));
    c.guardar("c", 4);                             // a mesma chave: solta o valor antigo e guarda o novo
    CHECK(soltos == (std::vector<int>{2, 3}));
    CHECK(c.achar("c") && *c.achar("c") == 4 && c.tamanho() == 2);
    c.limpar();                                    // troca de perfil ou de tema: solta tudo
    CHECK(c.tamanho() == 0 && soltos.size() == 4 && !c.achar("a"));
    // a fileira passando por 60 cores seguidas: nunca mais que o maximo, ficam as ultimas
    int soltas = 0;
    Cache::LRU<int> f(6, [&](int &) { soltas++; });
    for (int i = 0; i < 60; i++) f.guardar(std::to_string(i), i);
    CHECK(f.tamanho() == 6 && soltas == 54);
    CHECK(f.achar("59") && f.achar("54") && !f.achar("53"));
    return falhas != 0;
}
