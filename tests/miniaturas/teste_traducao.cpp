// Frases da traducao para o ingles (data/en.txt): cada frase em portugues uma vez so. O menu passa por todas a cada
// texto novo, e uma repetida com outra traducao ficaria sem efeito (vale a primeira).
#include "teste.h"
#include <fstream>
#include <set>
#include <string>
int main() {
    std::ifstream in("external/package/scrapcade/data/en.txt");
    CHECK(in.is_open());
    std::set<std::string> vistas;
    int n = 0;
    for (std::string l; std::getline(in, l);) {
        size_t t = l.find('\t');
        if (l.empty() || l[0] == '#' || t == std::string::npos) continue;   // as mesmas linhas que o Idioma::carregar
        n++;
        const std::string pt = l.substr(0, t);
        const bool nova = vistas.insert(pt).second;
        if (!nova) std::printf("en.txt: frase repetida: %s\n", pt.c_str());
        CHECK(nova);
    }
    CHECK(n > 100);
    return falhas != 0;
}
