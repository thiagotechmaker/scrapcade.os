// Mede o tempo das miniaturas no PC que compila (nao entra no rodar.sh):
//   g++ -std=c++17 -O2 -I external/package/scrapcade/src tests/miniaturas/medir.cpp -o /tmp/medir && /tmp/medir
// Para cada forma, 120 quadros com o yaw andando 0,0117 rad por quadro (0,7 rad/s a 60 quadros por segundo). O item do
// meio tem S = floor(areaH * 0,56): 506 px em 1080p, 675 em 1440p e 1012 em 4K; os dos lados, 62% dele. A
// superamostragem e a da fileira inteira, Fileira::superamostra(S):
//   parado  - o item do meio girando, em 1080p e em 1440p;
//   deslize - os dois itens que cruzam o meio no mesmo quadro: 506 e 410 em 1080p; em 4K, o par mais caro, 939 e 700;
//   4K      - o item do meio em 4K;
//   lado 4K - um item do lado em 4K, 628 px (um entra na fileira a cada passo do direcional segurado).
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

int ss(int S) { return Fileira::superamostra(S, false); }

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
         [](const Mini::Malha &m, float yaw, Mini::Imagem &a, Mini::Imagem &) { Mini::desenhar(m, yaw, 506, 506, ss(506), a); }},
        {"deslize 1080p", 3.0,
         [](const Mini::Malha &m, float yaw, Mini::Imagem &a, Mini::Imagem &b) {
             Mini::desenhar(m, yaw, 506, 506, ss(506), a);
             Mini::desenhar(m, yaw + 1.0f, 410, 410, ss(506), b);
         }},
        {"4K", 2.5,
         [](const Mini::Malha &m, float yaw, Mini::Imagem &a, Mini::Imagem &) { Mini::desenhar(m, yaw, 1012, 1012, ss(1012), a); }},
        {"parado 1440p", 2.0,
         [](const Mini::Malha &m, float yaw, Mini::Imagem &a, Mini::Imagem &) { Mini::desenhar(m, yaw, 675, 675, ss(675), a); }},
        {"deslize 4K", 3.0,
         [](const Mini::Malha &m, float yaw, Mini::Imagem &a, Mini::Imagem &b) {
             Mini::desenhar(m, yaw, 939, 939, ss(1012), a);
             Mini::desenhar(m, yaw + 1.0f, 700, 700, ss(1012), b);
         }},
        {"lado 4K", 2.5,
         [](const Mini::Malha &m, float yaw, Mini::Imagem &a, Mini::Imagem &) { Mini::desenhar(m, yaw, 628, 628, ss(1012), a); }},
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
