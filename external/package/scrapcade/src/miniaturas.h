// ScrapCade - miniaturas 3D da fileira de consoles, desenhadas pelo processador. Licenca: GPLv3.
// Sem SDL: desenha triangulos numa imagem ARGB8888 (alfa direto), que o menu sobe para uma textura.
// Testado no PC que compila por tests/miniaturas/teste_desenho.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace Mini {

struct V3 {
    float x, y, z;
};
// A frente e a face em que a, b e c aparecem em sentido anti-horario. acesa: a cor sai sem luz (telas, luzes).
struct Tri {
    V3 a, b, c;
    uint32_t cor;
    bool acesa;
};
using Malha = std::vector<Tri>;
// ARGB8888 com alfa direto (nao pre-multiplicado); alfa 0 = transparente.
struct Imagem {
    int w = 0, h = 0;
    std::vector<uint32_t> px;
};

inline V3 menos(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 vetorial(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float escalar(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 normalizar(V3 v) {
    float l = std::sqrt(escalar(v, v));
    return l > 0 ? V3{v.x / l, v.y / l, v.z / l} : V3{0, 0, 0};
}

// Luz no espaco da camera (x a direita, y para cima, z para quem olha): de cima, a esquerda e da frente.
// Ambiente 0,38 mais direta 0,62 x max(0, n.L). Com acesa, a cor sai como entrou.
inline uint32_t sombrear(uint32_t cor, V3 normalNaCamera, bool acesa) {
    if (acesa) return cor;
    static const V3 L = normalizar({-0.45f, 0.75f, 0.50f});
    float s = 0.38f + 0.62f * std::max(0.0f, escalar(normalizar(normalNaCamera), L));
    auto canal = [&](int d) { return uint32_t(std::min(255L, std::lround(((cor >> d) & 0xFF) * s))) << d; };
    return (cor & 0xFF000000u) | canal(16) | canal(8) | canal(0);
}

// ------------------------------------------------------------------ camera e enquadramento

constexpr float INCLINACAO = 0.384f;   // a camera olha de cima a 22 graus
constexpr float DISTANCIA = 7.0f;      // da camera ao alvo: perspectiva leve
constexpr float ALVO_Y = 0.55f;        // altura do ponto para onde a camera olha (no eixo x = z = 0)

struct Camera {
    float s, c, py, pz;   // seno e cosseno da inclinacao; posicao da camera (x = 0)
};
inline const Camera &camera() {
    static const Camera k{std::sin(INCLINACAO), std::cos(INCLINACAO), ALVO_Y + DISTANCIA * std::sin(INCLINACAO),
                          DISTANCIA * std::cos(INCLINACAO)};
    return k;
}

// Ponto do mundo na camera: u = x/z e v = y/z (y para cima), z = profundidade (positiva a frente).
struct Proj {
    float u, v, z;
};
inline Proj projetar(V3 p) {
    const Camera &k = camera();
    float dy = p.y - k.py, dz = p.z - k.pz;
    float yc = dy * k.c - dz * k.s, zc = -(dy * k.s + dz * k.c);
    return {p.x / zc, yc / zc, zc};
}

// Enquadramento fixo, o mesmo para qualquer malha que caiba na cena padrao: o pedestal (raio 1,25, de y = -0,18
// a 0) mais o modelo dentro de |x| <= 1, |z| <= 1, 0 <= y <= 1,3, que girando cabe num cilindro de raio raiz de 2.
struct Quadro {
    float vBase, vTopo, uMax;   // v do fundo do pedestal, v do ponto mais alto, maior |u|
};
inline const Quadro &quadro() {
    static const Quadro q = [] {
        struct Anel {
            float raio, y;
            bool base;
        };
        const Anel aneis[] = {{1.25f, -0.18f, true}, {1.25f, 0, false}, {1.41421356f, 0, false}, {1.41421356f, 1.3f, false}};
        Quadro r{1e9f, -1e9f, 0};
        const int N = 720;
        for (int i = 0; i < N; i++) {
            float a = 6.2831853f * i / N;
            for (const Anel &an : aneis) {
                Proj p = projetar({an.raio * std::sin(a), an.y, an.raio * std::cos(a)});
                if (an.base) r.vBase = std::min(r.vBase, p.v);
                r.vTopo = std::max(r.vTopo, p.v);
                r.uMax = std::max(r.uMax, std::fabs(p.u));
            }
        }
        return r;
    }();
    return q;
}

// ------------------------------------------------------------------ desenho

// Buffers em ss vezes o tamanho, reaproveitados de uma chamada para outra e sempre limpos (zerados) no fim.
struct Tela {
    std::vector<uint32_t> cor;   // 0 = vazio; coberto = cor opaca
    std::vector<float> z;        // 1/z; 0 = vazio (infinitamente longe)
};
inline Tela &tela() {
    static thread_local Tela t;
    return t;
}

// Desenha a malha girada yaw em volta do eixo vertical, numa imagem w x h com ss x ss amostras por pixel.
// O fundo do pedestal cai a 85% da altura e a cena fica centrada na horizontal.
inline void desenhar(const Malha &m, float yaw, int w, int h, int ss, Imagem &saida) {
    if (w <= 0 || h <= 0) {
        saida.w = saida.h = 0;
        saida.px.clear();
        return;
    }
    ss = std::max(1, std::min(ss, 4));
    saida.w = w;
    saida.h = h;
    saida.px.assign(size_t(w) * h, 0);
    const int W = w * ss, H = h * ss;
    Tela &t = tela();
    if (t.cor.size() < size_t(W) * H) {   // os buffers estao zerados, entao crescer com zeros os mantem limpos
        t.cor.resize(size_t(W) * H, 0);
        t.z.resize(size_t(W) * H, 0.0f);
    }

    const Quadro &q = quadro();
    const float k = std::min(0.80f * H / (q.vTopo - q.vBase), 0.94f * W / (2 * q.uMax));
    const float cx = W / 2.0f, cy = 0.85f * H + k * q.vBase;
    const Camera &cam = camera();
    const float sy = std::sin(yaw), cy_ = std::cos(yaw);
    auto girar = [&](V3 v) { return V3{v.x * cy_ + v.z * sy, v.y, -v.x * sy + v.z * cy_}; };

    int rx0 = W, ry0 = H, rx1 = -1, ry1 = -1;   // retangulo que os triangulos ocuparam
    for (const Tri &tr : m) {
        const V3 p[3] = {girar(tr.a), girar(tr.b), girar(tr.c)};
        float X[3], Y[3], IZ[3];
        int64_t fx[3], fy[3];   // posicao na tela em ponto fixo (1/256 de pixel)
        bool atras = false;
        for (int i = 0; i < 3; i++) {
            Proj pr = projetar(p[i]);
            if (pr.z < 0.05f) {
                atras = true;
                break;
            }
            X[i] = std::max(-1e5f, std::min(1e5f, cx + k * pr.u));
            Y[i] = std::max(-1e5f, std::min(1e5f, cy - k * pr.v));
            IZ[i] = 1.0f / pr.z;
            fx[i] = std::llround(X[i] * 256);
            fy[i] = std::llround(Y[i] * 256);
        }
        if (atras) continue;
        // Area com sinal na tela (y para baixo): a frente (anti-horaria para quem olha) da negativa.
        int64_t area = (fx[1] - fx[0]) * (fy[2] - fy[0]) - (fy[1] - fy[0]) * (fx[2] - fx[0]);
        if (area >= 0) continue;   // costas ou triangulo sem area
        std::swap(fx[1], fx[2]);   // agora a area e positiva: dentro, as tres funcoes de aresta sao positivas
        std::swap(fy[1], fy[2]);
        std::swap(X[1], X[2]);
        std::swap(Y[1], Y[2]);
        std::swap(IZ[1], IZ[2]);

        int x0 = std::max(0, int(std::floor(std::min({X[0], X[1], X[2]}))));
        int x1 = std::min(W - 1, int(std::ceil(std::max({X[0], X[1], X[2]}))));
        int y0 = std::max(0, int(std::floor(std::min({Y[0], Y[1], Y[2]}))));
        int y1 = std::min(H - 1, int(std::ceil(std::max({Y[0], Y[1], Y[2]}))));
        if (x0 > x1 || y0 > y1) continue;

        // Cor: luz pela normal da face (da malha girada) no espaco da camera.
        V3 n = normalizar(vetorial(menos(p[1], p[0]), menos(p[2], p[0])));
        V3 nc{n.x, n.y * cam.c - n.z * cam.s, n.y * cam.s + n.z * cam.c};
        const uint32_t cor = sombrear(tr.cor, nc, tr.acesa) | 0xFF000000u;

        // 1/z como plano na tela: iz = A x + B y + C.
        float dx1 = X[1] - X[0], dy1 = Y[1] - Y[0], dz1 = IZ[1] - IZ[0];
        float dx2 = X[2] - X[0], dy2 = Y[2] - Y[0], dz2 = IZ[2] - IZ[0];
        float det = dx1 * dy2 - dx2 * dy1;
        if (det == 0) continue;
        const float A = (dz1 * dy2 - dz2 * dy1) / det, B = (dx1 * dz2 - dx2 * dz1) / det;
        const float C = IZ[0] - A * X[0] - B * Y[0];

        // Funcoes de aresta (a aresta i vai do vertice i+1 ao i+2). Regra de cima e da esquerda: um pixel bem em
        // cima da aresta so entra se ela for de cima (horizontal, indo para a direita) ou da esquerda (subindo).
        int64_t ex[3], ey[3], e[3];
        const int64_t PX0 = int64_t(x0) * 256 + 128, PY0 = int64_t(y0) * 256 + 128;
        for (int i = 0; i < 3; i++) {
            int a = (i + 1) % 3, b = (i + 2) % 3;
            int64_t dx = fx[b] - fx[a], dy = fy[b] - fy[a];
            bool cimaEsquerda = (dy == 0 && dx > 0) || dy < 0;
            e[i] = dx * (PY0 - fy[a]) - dy * (PX0 - fx[a]) - (cimaEsquerda ? 0 : 1);
            ex[i] = -dy * 256;
            ey[i] = dx * 256;
        }
        for (int y = y0; y <= y1; y++) {
            int64_t w0 = e[0], w1 = e[1], w2 = e[2];
            float iz = A * (x0 + 0.5f) + B * (y + 0.5f) + C;
            uint32_t *lc = &t.cor[size_t(y) * W];
            float *lz = &t.z[size_t(y) * W];
            for (int x = x0; x <= x1; x++) {
                if ((w0 | w1 | w2) >= 0 && iz > lz[x]) {
                    lz[x] = iz;
                    lc[x] = cor;
                }
                w0 += ex[0];
                w1 += ex[1];
                w2 += ex[2];
                iz += A;
            }
            e[0] += ey[0];
            e[1] += ey[1];
            e[2] += ey[2];
        }
        rx0 = std::min(rx0, x0);
        rx1 = std::max(rx1, x1);
        ry0 = std::min(ry0, y0);
        ry1 = std::max(ry1, y1);
    }
    if (rx1 < 0) return;

    // Reduz o retangulo por media em alfa pre-multiplicado (alfa = parte coberta; cor = media das amostras cobertas)
    // e volta para alfa direto; depois limpa o retangulo para a proxima chamada.
    const int ox0 = rx0 / ss, ox1 = rx1 / ss, oy0 = ry0 / ss, oy1 = ry1 / ss;
    const unsigned n = unsigned(ss * ss);
    for (int oy = oy0; oy <= oy1; oy++)
        for (int ox = ox0; ox <= ox1; ox++) {
            unsigned r = 0, g = 0, b = 0, cobertos = 0;
            for (int j = 0; j < ss; j++) {
                const uint32_t *l = &t.cor[size_t(oy * ss + j) * W + size_t(ox) * ss];
                for (int i = 0; i < ss; i++) {
                    uint32_t p = l[i];
                    if (p >> 24) {
                        r += (p >> 16) & 0xFF;
                        g += (p >> 8) & 0xFF;
                        b += p & 0xFF;
                        cobertos++;
                    }
                }
            }
            if (cobertos)
                saida.px[size_t(oy) * w + ox] = ((255 * cobertos + n / 2) / n) << 24 | (r / cobertos) << 16 |
                                                (g / cobertos) << 8 | (b / cobertos);
        }
    for (int y = oy0 * ss; y < (oy1 + 1) * ss; y++) {
        std::fill(t.cor.begin() + size_t(y) * W + size_t(ox0) * ss, t.cor.begin() + size_t(y) * W + size_t(ox1 + 1) * ss, 0u);
        std::fill(t.z.begin() + size_t(y) * W + size_t(ox0) * ss, t.z.begin() + size_t(y) * W + size_t(ox1 + 1) * ss, 0.0f);
    }
}

}  // namespace Mini
