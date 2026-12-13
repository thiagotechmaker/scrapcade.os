// Mede o tempo das miniaturas no PC que compila (nao entra no rodar.sh):
//   g++ -std=c++17 -O2 -I external/package/scrapcade/src tests/miniaturas/medir.cpp -o /tmp/medir && /tmp/medir
// Para cada forma, 120 quadros com o yaw andando 0,0117 rad por quadro (0,7 rad/s a 60 quadros por segundo):
//   parado  - o item do meio em 1080p: 506 x 506 com ss = 2;
//   deslize - os dois itens que cruzam o meio, no mesmo quadro: 506 x 506 e 410 x 410, ambos com ss = 2;
//   4K      - o item do meio em 4K: 1012 x 1012 com ss = 1.
// E a montagem: cena() das 22 formas, uma vez. Sai com erro se a media da pior forma passar do limite.
#include "fileira.h"
#include "miniaturas.h"
#include <chrono>
#include <cstdio>
#include <functional>

namespace {
using Relogio = std::chrono::steady_clock;

double ms(Relogio::time_point a, Relogio::time_point b) {
    return std::chrono::duration<double, std::milli>(b - a).count();
}

struct Cenario {
    const char *nome;
    double limite;   // ms, na media da pior forma
    std::function<void(const Mini::Malha &, float, Mini::Imagem &, Mini::Imagem &)> quadro;
};
}  // namespace

int main() {
    const int QUADROS = 120;
    const float PASSO = 0.0117f;
    const uint32_t COR = 0xFF909090, BORDA = 0xFF2EE6A6;

    const auto t0 = Relogio::now();
    std::vector<Mini::Malha> cenas;
    for (int f = 0; f < N_FORMAS; f++) cenas.push_back(Mini::cena(Forma(f), COR, BORDA));
    const double montagem = ms(t0, Relogio::now());

    const Cenario cenarios[] = {
        {"parado 1080p", 2.0,
         [](const Mini::Malha &m, float yaw, Mini::Imagem &a, Mini::Imagem &) { Mini::desenhar(m, yaw, 506, 506, 2, a); }},
        {"deslize 1080p", 3.0,
         [](const Mini::Malha &m, float yaw, Mini::Imagem &a, Mini::Imagem &b) {
             Mini::desenhar(m, yaw, 506, 506, 2, a);
             Mini::desenhar(m, yaw + 1.0f, 410, 410, 2, b);
         }},
        {"4K", 2.5,
         [](const Mini::Malha &m, float yaw, Mini::Imagem &a, Mini::Imagem &) { Mini::desenhar(m, yaw, 1012, 1012, 1, a); }},
    };

    Mini::Imagem a, b;
    Mini::desenhar(cenas[0], 0, 1012, 1012, 1, a);   // os buffers crescem uma vez so, antes de medir
    bool passou = true;
    std::printf("%-14s %12s %12s %10s  %s\n", "cenario", "media pior", "pior quadro", "limite", "pior forma");
    for (const Cenario &c : cenarios) {
        double piorMedia = 0, piorQuadro = 0;
        int piorForma = 0;
        for (int f = 0; f < N_FORMAS; f++) {
            double soma = 0;
            float yaw = Fileira::YAW_DESCANSO;
            for (int i = 0; i < QUADROS; i++, yaw += PASSO) {
                const auto q0 = Relogio::now();
                c.quadro(cenas[f], yaw, a, b);
                const double d = ms(q0, Relogio::now());
                soma += d;
                piorQuadro = std::max(piorQuadro, d);
            }
            if (soma / QUADROS > piorMedia) piorMedia = soma / QUADROS, piorForma = f;
        }
        const bool ok = piorMedia <= c.limite;
        passou = passou && ok;
        std::printf("%-14s %9.2f ms %9.2f ms %7.1f ms  %d%s\n", c.nome, piorMedia, piorQuadro, c.limite, piorForma,
                    ok ? "" : "  PASSOU DO LIMITE");
    }
    const bool okMontagem = montagem <= 10.0;
    passou = passou && okMontagem;
    std::printf("%-14s %9.2f ms %12s %7.1f ms%s\n", "montagem", montagem, "-", 10.0, okMontagem ? "" : "  PASSOU DO LIMITE");
    return passou ? 0 : 1;
}
