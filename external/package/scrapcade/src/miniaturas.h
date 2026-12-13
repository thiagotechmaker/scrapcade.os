// ScrapCade - miniaturas 3D da fileira de consoles, desenhadas pelo processador. Licenca: GPLv3.
// Sem SDL: desenha triangulos numa imagem ARGB8888 (alfa direto), que o menu sobe para uma textura.
// Testado no PC que compila por tests/miniaturas/teste_desenho.cpp e teste_modelos.cpp.
#pragma once
#include "catalogo.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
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

// 1/c arredondado para cima em ponto fixo (2^20): (r * INVERSOS.v[c]) >> 20 da o mesmo que r / c para r <= 4080 e
// c <= 16, sem dividir.
struct Inversos {
    uint32_t v[17];
    constexpr Inversos() : v{} {
        for (unsigned c = 1; c <= 16; c++) v[c] = ((1u << 20) + c - 1) / c;
    }
};
inline constexpr Inversos INVERSOS{};

// Uma linha da saida a partir de SS linhas de amostras: alfa = parte coberta; cor = media das amostras cobertas.
template <int SS>
inline void reduzirLinha(const uint32_t *amostras, int W, int ox0, int ox1, uint32_t *saida) {
    constexpr unsigned N = SS * SS;
    for (int ox = ox0; ox <= ox1; ox++) {
        unsigned r = 0, g = 0, b = 0, cobertos = 0;
        for (int j = 0; j < SS; j++) {
            const uint32_t *l = amostras + size_t(j) * W + size_t(ox) * SS;
            for (int i = 0; i < SS; i++) {
                const uint32_t p = l[i];
                if (p) {   // amostra coberta: cor opaca, nunca 0
                    r += (p >> 16) & 0xFF;
                    g += (p >> 8) & 0xFF;
                    b += p & 0xFF;
                    cobertos++;
                }
            }
        }
        if (!cobertos) {
            saida[ox] = 0;
            continue;
        }
        const uint32_t inv = INVERSOS.v[cobertos];
        saida[ox] = ((255 * cobertos + N / 2) / N) << 24 | ((r * inv) >> 20) << 16 | ((g * inv) >> 20) << 8 | ((b * inv) >> 20);
    }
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
    saida.px.resize(size_t(w) * h);   // cada pixel e escrito uma vez so, no fim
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
        // Em cada linha, o trecho onde as tres funcoes ficam >= 0 sai por conta (o mesmo teste de antes, sem passar
        // pixel a pixel pela caixa inteira do triangulo).
        const int64_t largura = x1 - x0;
        for (int y = y0; y <= y1; y++) {
            int64_t lo = 0, hi = largura;
            for (int i = 0; i < 3 && lo <= hi; i++) {
                const int64_t v = e[i], d = ex[i];
                if (d > 0) {
                    if (v < 0) lo = std::max(lo, (-v + d - 1) / d);
                } else if (d < 0) {
                    hi = v < 0 ? -1 : std::min(hi, v / -d);
                } else if (v < 0) {
                    hi = -1;
                }
            }
            if (lo <= hi) {
                uint32_t *lc = &t.cor[size_t(y) * W];
                float *lz = &t.z[size_t(y) * W];
                float iz = A * (x0 + lo + 0.5f) + B * (y + 0.5f) + C;
                for (int x = x0 + int(lo), xf = x0 + int(hi); x <= xf; x++, iz += A)
                    if (iz > lz[x]) {
                        lz[x] = iz;
                        lc[x] = cor;
                    }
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
    uint32_t *out = saida.px.data();
    if (rx1 < 0) {
        std::fill(out, out + size_t(w) * h, 0u);
        return;
    }

    // Reduz o retangulo usado (alfa direto) e deixa o resto da imagem transparente; depois limpa o retangulo das
    // amostras para a proxima chamada.
    const int ox0 = rx0 / ss, ox1 = rx1 / ss, oy0 = ry0 / ss, oy1 = ry1 / ss;
    std::fill(out, out + size_t(oy0) * w, 0u);
    std::fill(out + size_t(oy1 + 1) * w, out + size_t(w) * h, 0u);
    for (int oy = oy0; oy <= oy1; oy++) {
        uint32_t *lo = out + size_t(oy) * w;
        std::fill(lo, lo + ox0, 0u);
        std::fill(lo + ox1 + 1, lo + w, 0u);
        const uint32_t *am = &t.cor[size_t(oy) * ss * W];
        switch (ss) {
        case 1: std::memcpy(lo + ox0, am + ox0, size_t(ox1 - ox0 + 1) * sizeof(uint32_t)); break;
        case 2: reduzirLinha<2>(am, W, ox0, ox1, lo); break;
        case 3: reduzirLinha<3>(am, W, ox0, ox1, lo); break;
        default: reduzirLinha<4>(am, W, ox0, ox1, lo); break;
        }
    }
    for (int y = oy0 * ss; y < (oy1 + 1) * ss; y++) {
        std::fill(t.cor.begin() + size_t(y) * W + size_t(ox0) * ss, t.cor.begin() + size_t(y) * W + size_t(ox1 + 1) * ss, 0u);
        std::fill(t.z.begin() + size_t(y) * W + size_t(ox0) * ss, t.z.begin() + size_t(y) * W + size_t(ox1 + 1) * ss, 0.0f);
    }
}

// ------------------------------------------------------------------ pecas

// t < 0 escurece (para o preto) e t > 0 clareia (para o branco), sem mudar o matiz.
inline uint32_t tom(uint32_t c, float t) {
    auto canal = [&](int d) {
        float v = float((c >> d) & 0xFF);
        v = t < 0 ? v * (1 + t) : v + (255 - v) * t;
        return uint32_t(std::lround(std::max(0.0f, std::min(255.0f, v)))) << d;
    };
    return 0xFF000000u | canal(16) | canal(8) | canal(0);
}

// Face plana (convexa, ou em estrela a partir do primeiro vertice) com a normal para fora: vira triangulos em
// leque, cada um no sentido anti-horario visto de fora.
inline void face(Malha &m, const V3 *v, size_t k, V3 n, uint32_t cor, bool acesa) {
    for (size_t i = 1; i + 1 < k; i++) {
        Tri t{v[0], v[i], v[i + 1], cor, acesa};
        if (escalar(vetorial(menos(t.b, t.a), menos(t.c, t.a)), n) < 0) std::swap(t.b, t.c);
        m.push_back(t);
    }
}
inline void face(Malha &m, std::initializer_list<V3> v, V3 n, uint32_t cor, bool acesa) {
    face(m, v.begin(), v.size(), n, cor, acesa);
}

inline void anexar(Malha &m, const Malha &p) { m.insert(m.end(), p.begin(), p.end()); }

// Caixa de (x0, y0, z0) a (x1, y1, z1). lado: outra cor para as faces da esquerda e da direita.
inline void caixa(Malha &m, float x0, float y0, float z0, float x1, float y1, float z1, uint32_t cor, bool acesa = false,
                  uint32_t lado = 0) {
    const uint32_t cl = lado ? lado : cor;
    face(m, {{x0, y1, z0}, {x1, y1, z0}, {x1, y1, z1}, {x0, y1, z1}}, {0, 1, 0}, cor, acesa);
    face(m, {{x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}}, {0, -1, 0}, cor, acesa);
    face(m, {{x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}}, {0, 0, 1}, cor, acesa);
    face(m, {{x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0}}, {0, 0, -1}, cor, acesa);
    face(m, {{x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}}, {-1, 0, 0}, cl, acesa);
    face(m, {{x1, y0, z0}, {x1, y0, z1}, {x1, y1, z1}, {x1, y1, z0}}, {1, 0, 0}, cl, acesa);
}

// Cilindro de 'lados' lados com a base em (cx, cy, cz) e altura h ao longo do eixo ('x', 'y' ou 'z').
// rTopo >= 0 faz um tronco de cone (raio r embaixo e rTopo em cima).
inline void cilindro(Malha &m, float cx, float cy, float cz, float r, float h, uint32_t cor, char eixo = 'y',
                     bool acesa = false, int lados = 20, float rTopo = -1) {
    const float r1 = rTopo < 0 ? r : rTopo;
    auto P = [&](float a, float t, float rr) -> V3 {
        float u = std::cos(a) * rr, w = std::sin(a) * rr;
        if (eixo == 'y') return {cx + u, cy + t, cz + w};
        if (eixo == 'z') return {cx + u, cy + w, cz + t};
        return {cx + t, cy + u, cz + w};
    };
    auto radial = [&](float a) -> V3 {
        float u = std::cos(a), w = std::sin(a);
        if (eixo == 'y') return {u, 0, w};
        if (eixo == 'z') return {u, w, 0};
        return {0, u, w};
    };
    const V3 cima = eixo == 'y' ? V3{0, 1, 0} : eixo == 'z' ? V3{0, 0, 1} : V3{1, 0, 0};
    const V3 baixo{-cima.x, -cima.y, -cima.z}, c0 = P(0, 0, 0), c1 = P(0, h, 0);
    for (int i = 0; i < lados; i++) {
        float a0 = 6.2831853f * i / lados, a1 = 6.2831853f * (i + 1) / lados;
        face(m, {P(a0, 0, r), P(a1, 0, r), P(a1, h, r1), P(a0, h, r1)}, radial((a0 + a1) / 2), cor, acesa);
        if (r1 > 0) face(m, {c1, P(a0, h, r1), P(a1, h, r1)}, cima, cor, acesa);
        if (r > 0) face(m, {c0, P(a0, 0, r), P(a1, 0, r)}, baixo, cor, acesa);
    }
}

// Prisma: o poligono convexo pts estendido ao longo do eixo, de a0 a a1. Eixo 'x': pts sao (z, y); eixo 'z': (x, y).
struct P2 {
    float u, v;
};
inline void prisma(Malha &m, const std::vector<P2> &pts, float a0, float a1, char eixo, uint32_t cor, bool acesa = false) {
    auto P = [&](P2 p, float a) -> V3 { return eixo == 'x' ? V3{a, p.v, p.u} : V3{p.u, p.v, a}; };
    float mu = 0, mv = 0;
    for (auto &p : pts) mu += p.u, mv += p.v;
    mu /= pts.size();
    mv /= pts.size();
    const size_t n = pts.size();
    for (size_t i = 0; i < n; i++) {
        P2 a = pts[i], b = pts[(i + 1) % n];
        float nu = b.v - a.v, nv = -(b.u - a.u);
        if (nu * ((a.u + b.u) / 2 - mu) + nv * ((a.v + b.v) / 2 - mv) < 0) nu = -nu, nv = -nv;
        face(m, {P(a, a0), P(b, a0), P(b, a1), P(a, a1)}, eixo == 'x' ? V3{0, nv, nu} : V3{nu, nv, 0}, cor, acesa);
    }
    std::vector<V3> t0, t1;
    for (auto &p : pts) t0.push_back(P(p, a0)), t1.push_back(P(p, a1));
    const V3 e = eixo == 'x' ? V3{1, 0, 0} : V3{0, 0, 1};
    face(m, t1.data(), t1.size(), e, cor, acesa);
    face(m, t0.data(), t0.size(), {-e.x, -e.y, -e.z}, cor, acesa);
}

// Estrela de cinco pontas de frente (+z), com centro (cx, cy, cz), raios R e r e espessura d.
inline void estrela(Malha &m, float cx, float cy, float cz, float R, float r, float d, uint32_t cor) {
    V3 P[10];
    for (int i = 0; i < 10; i++) {
        float t = i * 3.14159265f / 5, q = i % 2 ? r : R;
        P[i] = {cx + std::sin(t) * q, cy + std::cos(t) * q, 0};
    }
    const float zf = cz + d / 2, zb = cz - d / 2;
    for (int i = 0; i < 10; i++) {
        V3 a = P[i], b = P[(i + 1) % 10];
        face(m, {{cx, cy, zf}, {a.x, a.y, zf}, {b.x, b.y, zf}}, {0, 0, 1}, cor, false);
        face(m, {{cx, cy, zb}, {a.x, a.y, zb}, {b.x, b.y, zb}}, {0, 0, -1}, cor, false);
        float nx = b.y - a.y, ny = -(b.x - a.x);
        if (nx * ((a.x + b.x) / 2 - cx) + ny * ((a.y + b.y) / 2 - cy) < 0) nx = -nx, ny = -ny;
        face(m, {{a.x, a.y, zf}, {b.x, b.y, zf}, {b.x, b.y, zb}, {a.x, a.y, zb}}, {nx, ny, 0}, cor, false);
    }
}

inline void esfera(Malha &m, float cx, float cy, float cz, float r, uint32_t cor, bool acesa = false) {
    const int n = 12, k = 6;
    auto P = [&](float t, float p) -> V3 {
        return {cx + r * std::sin(t) * std::cos(p), cy + r * std::cos(t), cz + r * std::sin(t) * std::sin(p)};
    };
    for (int i = 0; i < k; i++)
        for (int j = 0; j < n; j++) {
            float t0 = i * 3.14159265f / k, t1 = (i + 1) * 3.14159265f / k;
            float p0 = j * 6.2831853f / n, p1 = (j + 1) * 6.2831853f / n, tm = (t0 + t1) / 2, pm = (p0 + p1) / 2;
            face(m, {P(t0, p0), P(t0, p1), P(t1, p1), P(t1, p0)},
                 {std::sin(tm) * std::cos(pm), std::cos(tm), std::sin(tm) * std::sin(pm)}, cor, acesa);
        }
}

// A malha girada em volta do eixo ('x', 'y' ou 'z') que passa pelo pivo (px, py, pz).
inline Malha girada(Malha p, char eixo, float a, float px, float py, float pz) {
    const float c = std::cos(a), s = std::sin(a);
    auto R = [&](V3 v) -> V3 {
        float x = v.x - px, y = v.y - py, z = v.z - pz;
        if (eixo == 'x') return {px + x, py + y * c - z * s, pz + y * s + z * c};
        if (eixo == 'y') return {px + x * c + z * s, py + y, pz - x * s + z * c};
        return {px + x * c - y * s, py + x * s + y * c, pz + z};
    };
    for (auto &t : p) t.a = R(t.a), t.b = R(t.b), t.c = R(t.c);
    return p;
}

// Encaixa o modelo na caixa padrao: a mesma escala nos tres eixos para caber em w x h x d, centrado em x e z e
// apoiado em y = 0.
inline void encaixar(Malha &m, float w = 2.0f, float h = 1.3f, float d = 2.0f) {
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    for (auto &t : m)
        for (V3 v : {t.a, t.b, t.c}) {
            const float c[3] = {v.x, v.y, v.z};
            for (int k = 0; k < 3; k++) lo[k] = std::min(lo[k], c[k]), hi[k] = std::max(hi[k], c[k]);
        }
    const float s = std::min({w / (hi[0] - lo[0]), h / (hi[1] - lo[1]), d / (hi[2] - lo[2])});
    const float cx = (lo[0] + hi[0]) / 2, cz = (lo[2] + hi[2]) / 2;
    auto E = [&](V3 v) -> V3 { return {(v.x - cx) * s, (v.y - lo[1]) * s, (v.z - cz) * s}; };
    for (auto &t : m) t.a = E(t.a), t.b = E(t.b), t.c = E(t.c);
}

// ------------------------------------------------------------------ modelos
// So forma e cor, sem letra, logotipo ou marca. O corpo dos consoles vai na cor do item (e em tons dela); os
// detalhes, em tons neutros ou acesos. Medidas de partida: a previa aprovada (previas/consoles-3d.html).

constexpr uint32_t PRETO = 0xFF1E1E22, GRAFITE = 0xFF3A3A40, CINZA_ESC = 0xFF55555C, CINZA_MED = 0xFF7A7A82,
                   CLARO = 0xFFD8D8DE, LED = 0xFFFF3030, LED_VERDE = 0xFF36D16B, PRATA = 0xFFC9D2DE,
                   SUPORTE = 0xFF2B2F3F, ETIQUETA = 0xFFE9DFC6;

inline Malha mNes(uint32_t c) {
    Malha m;
    caixa(m, -1, 0, -.8, 1, .62, .8, c);
    caixa(m, -.96, .62, -.02, .96, .66, .76, tom(c, -.25));
    caixa(m, -1, 0, .8, 1, .3, .83, PRETO);
    caixa(m, .3, .08, .83, .52, .21, .85, CLARO);
    caixa(m, .62, .08, .83, .84, .21, .85, CLARO);
    caixa(m, -.86, .1, .83, -.66, .2, .86, CINZA_MED);
    caixa(m, -.6, .1, .83, -.4, .2, .86, CINZA_MED);
    caixa(m, -.32, .13, .83, -.27, .17, .86, LED, true);
    for (int i = 0; i < 6; i++) caixa(m, -.9, .62, -.76 + i * .12, .9, .645, -.71 + i * .12, tom(c, -.2));
    encaixar(m);
    return m;
}

inline Malha mSnes(uint32_t c) {   // o modelo do Brasil, da Europa e do Japao: mais fundo que largo
    Malha m;
    caixa(m, -.83, 0, -1, .83, .36, 1, c);
    prisma(m, {{-.95, .36}, {.3, .36}, {.1, .58}, {-.95, .58}}, -.7, .7, 'x', tom(c, -.08));
    caixa(m, -.42, .58, -.75, .42, .6, -.25, PRETO);
    caixa(m, -.66, .36, .25, -.42, .42, .55, CINZA_MED);
    caixa(m, .42, .36, .25, .66, .42, .55, CINZA_MED);
    caixa(m, -.12, .36, .4, .12, .41, .6, GRAFITE);
    caixa(m, -.55, .1, 1, -.25, .24, 1.02, GRAFITE);
    caixa(m, .25, .1, 1, .55, .24, 1.02, GRAFITE);
    caixa(m, -.03, .29, 1, .03, .32, 1.02, LED, true);
    encaixar(m);
    return m;
}

inline Malha mN64(uint32_t c) {   // asas baixas dos lados e a corcova do meio, de frente a fundo
    Malha m;
    caixa(m, -.95, 0, -.73, .95, .3, .73, c);
    prisma(m, {{-.66, .3}, {.66, .3}, {.5, .7}, {-.5, .7}}, -.73, .6, 'z', tom(c, .1));
    caixa(m, -.32, .7, -.5, .32, .72, -.12, PRETO);
    caixa(m, -.26, .72, -.46, .26, .735, -.16, CINZA_ESC);
    caixa(m, -.4, .7, .2, -.22, .74, .42, GRAFITE);
    caixa(m, .22, .7, .2, .4, .74, .42, GRAFITE);
    for (int i = 0; i < 4; i++) caixa(m, -.66 + i * .34, .07, .73, -.46 + i * .34, .21, .75, CINZA_ESC);
    caixa(m, .7, .3, .52, .76, .32, .58, LED, true);
    encaixar(m);
    return m;
}

inline Malha mMegaDrive(uint32_t c) {   // corpo fino com a area redonda levantada
    Malha m;
    caixa(m, -1, 0, -.76, 1, .22, .76, c);
    cilindro(m, .1, .22, -.1, .68, .16, tom(c, .22), 'y', false, 28);
    cilindro(m, .1, .22, -.1, .6, .18, tom(c, -.2), 'y', false, 28);
    caixa(m, -.32, .4, -.2, .52, .415, -.02, PRETO);
    caixa(m, -.88, .22, .38, -.62, .26, .62, GRAFITE);
    caixa(m, -.84, .05, .76, -.62, .16, .78, GRAFITE);
    caixa(m, -.54, .05, .76, -.32, .16, .78, GRAFITE);
    caixa(m, -.94, .22, .66, -.9, .25, .7, LED, true);
    for (int i = 0; i < 4; i++) caixa(m, .5, .03 + i * .045, .76, .92, .055 + i * .045, .77, GRAFITE);
    encaixar(m);
    return m;
}

inline Malha mPsx(uint32_t c) {
    Malha m;
    caixa(m, -1, 0, -.7, 1, .44, .7, c);
    cilindro(m, -.22, .44, -.08, .6, .03, tom(c, -.07), 'y', false, 28);
    cilindro(m, -.22, .44, -.08, .17, .05, tom(c, -.15), 'y', false, 16);
    cilindro(m, .68, .44, -.34, .13, .035, CINZA_MED, 'y', false, 14);
    cilindro(m, .68, .44, 0, .07, .035, CINZA_MED, 'y', false, 12);
    cilindro(m, .68, .44, .32, .13, .035, CINZA_MED, 'y', false, 14);
    caixa(m, -.78, .08, .7, -.5, .2, .72, CINZA_ESC);
    caixa(m, -.38, .08, .7, -.1, .2, .72, CINZA_ESC);
    caixa(m, -.78, .26, .7, -.5, .32, .715, PRETO);
    caixa(m, -.38, .26, .7, -.1, .32, .715, PRETO);
    caixa(m, .58, .44, .5, .64, .452, .56, LED_VERDE, true);
    encaixar(m);
    return m;
}

inline Malha mPs2(uint32_t c) {   // deitado, com a gaveta aberta e o disco; a parte de cima avanca; frisos a direita
    Malha m;
    caixa(m, -1, 0, -.59, 1, .27, .5, c);
    caixa(m, -1, .27, -.59, 1, .52, .59, c);
    for (int i = 0; i < 6; i++) caixa(m, .6 + i * .065, .52, -.55, .635 + i * .065, .55, .55, tom(c, -.3));
    caixa(m, -.82, .33, .59, -.02, .39, 1.29, tom(c, -.35));
    cilindro(m, -.42, .39, .93, .34, .012, PRATA, 'y', true, 28);
    cilindro(m, -.42, .402, .93, .06, .004, PRETO, 'y', false, 12);
    caixa(m, .5, .37, .59, .6, .43, .605, CINZA_MED);
    caixa(m, .68, .37, .59, .78, .43, .605, CINZA_MED);
    caixa(m, -.8, .07, .5, -.58, .19, .52, PRETO);
    caixa(m, -.5, .07, .5, -.28, .19, .52, PRETO);
    caixa(m, -.8, .21, .5, -.58, .25, .52, PRETO);
    caixa(m, -.5, .21, .5, -.28, .25, .52, PRETO);
    caixa(m, .55, .15, .5, .6, .19, .52, LED_VERDE, true);
    encaixar(m);
    return m;
}

inline Malha mGameCube(uint32_t c) {
    Malha m;
    caixa(m, -.6, 0, -.6, .6, .84, .6, c);
    cilindro(m, 0, .84, -.04, .42, .03, tom(c, .12), 'y', false, 28);
    cilindro(m, 0, .84, -.04, .12, .05, tom(c, -.15), 'y', false, 16);
    const uint32_t alca = tom(c, -.3);
    caixa(m, -.52, .84, -.58, -.42, 1.06, -.46, alca);
    caixa(m, .42, .84, -.58, .52, 1.06, -.46, alca);
    caixa(m, -.52, 1.0, -.58, .52, 1.08, -.46, alca);
    cilindro(m, -.36, .84, .46, .07, .03, GRAFITE, 'y', false, 12);
    cilindro(m, 0, .84, .48, .05, .03, GRAFITE, 'y', false, 12);
    cilindro(m, .36, .84, .46, .07, .03, GRAFITE, 'y', false, 12);
    for (int i = 0; i < 4; i++) caixa(m, -.46 + i * .24, .1, .6, -.3 + i * .24, .26, .62, PRETO);
    encaixar(m, 1.7, 1.3, 2);
    return m;
}

inline Malha mGameBoy(uint32_t c) {
    Malha f;
    caixa(f, -.45, 0, -.16, .45, 1.48, .16, c);
    caixa(f, -.38, .78, .16, .38, 1.37, .18, GRAFITE);
    caixa(f, -.25, .86, .18, .25, 1.29, .19, 0xFF9BBC0F, true);
    caixa(f, -.33, .46, .16, -.11, .53, .205, PRETO);
    caixa(f, -.255, .385, .16, -.185, .605, .205, PRETO);
    cilindro(f, .28, .56, .16, .07, .04, GRAFITE, 'z', false, 12);
    cilindro(f, .11, .47, .16, .07, .04, GRAFITE, 'z', false, 12);
    caixa(f, -.13, .24, .16, -.03, .27, .18, CINZA_MED);
    caixa(f, .03, .24, .16, .13, .27, .18, CINZA_MED);
    for (int i = 0; i < 5; i++) caixa(f, .12 + i * .05, .06, .16, .145 + i * .05, .2, .172, tom(c, -.3));
    Malha m = girada(f, 'x', -.26, 0, 0, 0);
    caixa(m, -.28, 0, -.66, .28, .5, -.24, SUPORTE);
    encaixar(m, 1.4, 1.22, 2);
    return m;
}

inline Malha mGba(uint32_t c) {
    Malha f;
    caixa(f, -.5, 0, -.12, .5, .82, .12, c);
    cilindro(f, -.5, .41, -.12, .41, .24, c, 'z', false, 24);
    cilindro(f, .5, .41, -.12, .41, .24, c, 'z', false, 24);
    caixa(f, -.38, .18, .12, .38, .7, .14, PRETO);
    caixa(f, -.3, .25, .14, .3, .63, .15, 0xFF8FB8DE, true);
    caixa(f, -.74, .42, .12, -.54, .48, .165, PRETO);
    caixa(f, -.67, .35, .12, -.61, .55, .165, PRETO);
    cilindro(f, .6, .5, .12, .055, .04, CLARO, 'z', false, 12);
    cilindro(f, .72, .41, .12, .055, .04, CLARO, 'z', false, 12);
    caixa(f, -.8, .74, -.1, -.5, .84, .1, tom(c, -.25));
    caixa(f, .5, .74, -.1, .8, .84, .1, tom(c, -.25));
    Malha m = girada(f, 'x', -.2, 0, 0, 0);
    caixa(m, -.35, 0, -.5, .35, .4, -.15, SUPORTE);
    encaixar(m, 1.7, 1.2, 2);
    return m;
}

inline Malha mFliperama(uint32_t c) {   // gabinete: frente num tom escuro da cor, lados na cor
    const uint32_t k = tom(c, -.55);
    Malha m;
    caixa(m, -.45, 0, -.8, .45, .72, .2, k, false, c);
    caixa(m, -.45, .72, -.8, .45, 1.72, 0, k, false, c);
    caixa(m, -.45, .72, 0, .45, .86, .52, GRAFITE, false, c);
    Malha tela;
    caixa(tela, -.37, .93, .01, .37, 1.42, .03, 0xFF3CC8F0, true);
    anexar(m, girada(tela, 'x', -.22, 0, 1.42, .02));
    caixa(m, -.45, 1.5, 0, .45, 1.72, .16, 0xFFFFD34E, true);
    cilindro(m, -.22, .86, .36, .022, .13, PRETO, 'y', false, 8);
    esfera(m, -.22, 1.02, .36, .06, 0xFFE53935, true);
    cilindro(m, .04, .86, .33, .042, .025, 0xFFFFD34E, 'y', true, 10);
    cilindro(m, .16, .86, .37, .042, .025, 0xFF3FA9F5, 'y', true, 10);
    cilindro(m, .28, .86, .33, .042, .025, 0xFFE53935, 'y', true, 10);
    caixa(m, -.12, .25, .2, .12, .45, .21, GRAFITE);
    caixa(m, -.05, .34, .21, .05, .38, .22, 0xFFFFB020, true);
    encaixar(m);
    return m;
}

inline Malha mNeoGeo(uint32_t c) {   // console largo e baixo com o cartucho grande encaixado
    Malha m;
    caixa(m, -1.62, 0, -1.18, 1.62, .6, 1.18, c);
    caixa(m, -1.55, .6, -1.1, 1.55, .66, .2, tom(c, -.2));
    caixa(m, -1.2, .55, -.82, 1.2, 1.9, -.46, GRAFITE);
    caixa(m, -1.06, .66, -.46, 1.06, 1.7, -.44, ETIQUETA);
    caixa(m, -1.06, 1.5, -.44, 1.06, 1.7, -.43, tom(c, .15));
    for (int i = 0; i < 8; i++) caixa(m, -.95 + i * .26, 1.9, -.74, -.83 + i * .26, 1.95, -.54, PRETO);
    caixa(m, -1.4, .25, 1.18, -.7, .35, 1.2, PRETO);
    caixa(m, .2, .15, 1.18, .6, .4, 1.21, GRAFITE);
    caixa(m, .8, .15, 1.18, 1.2, .4, 1.21, GRAFITE);
    caixa(m, 1.35, .2, 1.18, 1.5, .35, 1.22, CINZA_MED);
    caixa(m, -.5, .27, 1.18, -.42, .33, 1.21, LED, true);
    encaixar(m);
    return m;
}

// --- familias (o console sem forma propria usa a da familia, na cor dele)

inline Malha mCartucho(uint32_t c) {   // corpo em cunha com o cartucho encaixado atras
    Malha m;
    prisma(m, {{.7, 0}, {.7, .16}, {-.1, .46}, {-.7, .46}, {-.7, 0}}, -.95, .95, 'x', c);
    caixa(m, -.9, .46, -.7, .9, .5, -.1, tom(c, -.25));
    caixa(m, -.27, .5, -.6, .27, 1.16, -.36, GRAFITE);
    caixa(m, -.22, .54, -.36, .22, 1.04, -.35, ETIQUETA);
    caixa(m, -.22, .92, -.35, .22, 1.04, -.345, tom(c, .15));
    for (int i = 0; i < 4; i++) caixa(m, -.2 + i * .12, 1.16, -.54, -.14 + i * .12, 1.19, -.42, PRETO);
    caixa(m, -.8, .05, .7, -.56, .13, .72, PRETO);
    caixa(m, -.46, .05, .7, -.22, .13, .72, PRETO);
    caixa(m, .55, .5, -.5, .75, .56, -.3, CINZA_MED);
    caixa(m, .7, .06, .7, .78, .1, .72, LED, true);
    encaixar(m);
    return m;
}

inline Malha mDisco(uint32_t c) {   // tampa de cima aberta para tras, com o disco a mostra
    Malha m;
    caixa(m, -.85, 0, -.75, .85, .42, .75, c);
    cilindro(m, 0, .42, 0, .6, .005, PRETO, 'y', false, 32);
    cilindro(m, 0, .425, 0, .52, .012, PRATA, 'y', true, 32);
    cilindro(m, 0, .437, 0, .07, .003, PRETO, 'y', false, 12);
    Malha tampa;
    caixa(tampa, -.72, .42, -.7, .72, .48, .7, tom(c, -.12));
    anexar(m, girada(tampa, 'x', -1.8, 0, .45, -.7));
    caixa(m, -.7, .14, .75, -.45, .26, .77, PRETO);
    caixa(m, -.35, .14, .75, -.1, .26, .77, PRETO);
    caixa(m, .45, .16, .75, .7, .24, .77, CINZA_MED);
    caixa(m, .74, .3, .75, .78, .34, .78, LED, true);
    encaixar(m);
    return m;
}

inline Malha mPortatil(uint32_t c) {   // portatil na horizontal, deitado para tras num suporte
    Malha f;
    caixa(f, -1.2, 0, -.13, 1.2, .9, .13, c);
    caixa(f, -.55, .12, .13, .55, .8, .15, PRETO);
    caixa(f, -.46, .2, .15, .46, .72, .16, 0xFF9FC7B0, true);
    caixa(f, -.95, .4, .13, -.65, .5, .17, GRAFITE);
    caixa(f, -.85, .3, .13, -.75, .6, .17, GRAFITE);
    cilindro(f, .75, .52, .13, .07, .04, CLARO, 'z', false, 12);
    cilindro(f, .92, .4, .13, .07, .04, CLARO, 'z', false, 12);
    Malha m = girada(f, 'x', -1.08, 0, 0, 0);
    caixa(m, -.6, -.06, -.7, .6, .2, -.2, SUPORTE);
    encaixar(m);
    return m;
}

inline Malha mDobravel(uint32_t c) {   // aberto: a metade de baixo deitada e a de cima em pe, cada uma com uma tela
    Malha m;
    caixa(m, -.75, 0, -.5, .75, .14, .5, c);
    caixa(m, -.38, .14, -.36, .38, .15, .26, PRETO);
    caixa(m, -.32, .15, -.31, .32, .155, .21, 0xFFBFD8E6, true);
    caixa(m, -.66, .14, -.05, -.5, .17, .05, GRAFITE);
    caixa(m, -.63, .14, -.1, -.53, .17, .1, GRAFITE);
    cilindro(m, .55, .14, -.06, .045, .03, CLARO, 'y', false, 10);
    cilindro(m, .62, .14, .04, .045, .03, CLARO, 'y', false, 10);
    cilindro(m, -.75, .19, -.5, .06, 1.5, tom(c, -.2), 'x', false, 12);
    Malha t;   // metade de cima na posicao fechada (tela virada para baixo), depois aberta
    caixa(t, -.75, .14, -.5, .75, .24, .5, c);
    caixa(t, -.4, .13, -.38, .4, .14, .28, PRETO);
    caixa(t, -.34, .125, -.33, .34, .13, .23, 0xFFBFD8E6, true);
    anexar(m, girada(t, 'x', -1.92, 0, .19, -.5));
    encaixar(m);
    return m;
}

inline Malha mComputador(uint32_t c) {   // computador de teclado (corpo em cunha)
    Malha m;
    prisma(m, {{-.45, 0}, {.45, 0}, {.45, .1}, {-.45, .3}}, -1, 1, 'x', c);
    for (int r = 0; r < 4; r++)
        for (int j = 0; j < 12; j++) {
            float z = .3f - r * .15f, y = .1f + (.45f - z) * .222f;
            caixa(m, -.86 + j * .145, y - .02, z - .06, -.74 + j * .145, y + .03, z + .06, GRAFITE);
        }
    caixa(m, -.4, .09, .36, .4, .14, .43, GRAFITE);
    caixa(m, 1, .08, -.3, 1.02, .14, .1, PRETO);
    caixa(m, .8, .17, .3, .9, .19, .38, LED, true);
    encaixar(m);
    return m;
}

inline Malha mCaixaPc(uint32_t c) {   // caixa grande de jogo de PC em pe, com o disco deitado na frente
    Malha m;
    caixa(m, -.55, 0, -.18, .55, 1.4, .18, c, false, tom(c, -.3));
    caixa(m, -.45, .25, .18, .45, .95, .19, tom(c, -.45));
    caixa(m, -.45, 1.05, .18, .45, 1.25, .19, CLARO);
    caixa(m, -.45, .08, .18, .1, .16, .19, tom(c, .4));
    cilindro(m, .55, 0, .62, .34, .02, PRATA, 'y', true, 28);
    cilindro(m, .55, .02, .62, .06, .004, PRETO, 'y', false, 12);
    encaixar(m);
    return m;
}

// --- especiais: cores proprias (madeira, papelao, dourado) e a cor do item nos detalhes

inline Malha mTodos(uint32_t c) {   // caixote de madeira com cartuchos e um disco
    const uint32_t mad = 0xFF8B5A2B, madClara = 0xFFA8743F, madEsc = 0xFF6B4420;
    Malha m;
    caixa(m, -.9, 0, -.5, .9, .08, .5, madEsc);
    caixa(m, -.9, .08, .42, .9, .42, .5, madClara);
    caixa(m, -.9, .08, -.5, .9, .42, -.42, mad);
    caixa(m, -.9, .08, -.42, -.82, .42, .42, mad);
    caixa(m, .82, .08, -.42, .9, .42, .42, mad);
    caixa(m, -.9, .24, .5, .9, .26, .51, madEsc);
    const uint32_t corpos[5] = {0xFFCBCBCB, 0xFF2A2A2E, 0xFF8A8A92, 0xFF4A4A50, 0xFFB0B0B8};
    for (int i = 0; i < 5; i++) {
        float x = -.76 + i * .27, h = .78 + (i % 2) * .1;
        caixa(m, x, .08, -.28, x + .2, h, .28, corpos[i]);
        caixa(m, x + .03, h - .3, .28, x + .17, h - .06, .29, c);
    }
    cilindro(m, .66, .43, 0, .33, .04, PRATA, 'x', true, 28);
    encaixar(m);
    return m;
}

inline Malha mContinuar(uint32_t c) {   // TV de tubo com o sinal de play
    Malha m;
    caixa(m, -.75, 0, -.55, .75, 1.05, .5, 0xFF2B2D38);
    caixa(m, -.62, .14, .5, .42, .92, .52, tom(c, -.45), true);
    prisma(m, {{-.2, .33}, {-.2, .73}, {.14, .53}}, .52, .56, 'z', 0xFFFFFFFF, true);
    cilindro(m, .58, .7, .5, .07, .05, CLARO, 'z', false, 12);
    cilindro(m, .58, .45, .5, .07, .05, CLARO, 'z', false, 12);
    for (float a : {.5f, -.5f}) {
        Malha antena;
        cilindro(antena, 0, 1.05, 0, .02, .62, 0xFF9AA0B0, 'y', false, 6);
        anexar(m, girada(antena, 'z', a, 0, 1.05, 0));
    }
    encaixar(m);
    return m;
}

inline Malha mFavoritos(uint32_t c) {   // estrela dourada num suporte
    Malha m;
    estrela(m, 0, 1, 0, .78, .34, .22, 0xFFFFC83D);
    cilindro(m, 0, 0, 0, .05, .72, 0xFF3A3F55, 'y', false, 10);
    cilindro(m, 0, 0, 0, .3, .08, 0xFF3A3F55, 'y', false, 24);
    cilindro(m, 0, .08, 0, .22, .02, c, 'y', false, 24);
    encaixar(m);
    return m;
}

inline Malha mTrofeu(uint32_t c) {
    const uint32_t ouro = 0xFFE3B22A, ouroEsc = tom(ouro, -.35);
    Malha m;
    caixa(m, -.42, 0, -.34, .42, .26, .34, 0xFF2A2A30);
    caixa(m, -.24, .07, .34, .24, .19, .35, c);
    caixa(m, -.3, .26, -.24, .3, .32, .24, ouroEsc);
    cilindro(m, 0, .32, 0, .07, .28, ouro, 'y', false, 16);
    cilindro(m, 0, .56, 0, .14, .06, ouro, 'y', false, 16);
    cilindro(m, 0, .62, 0, .16, .5, ouro, 'y', false, 24, .46);
    cilindro(m, 0, 1.12, 0, .46, .03, ouro, 'y', false, 24);
    cilindro(m, 0, 1.15, 0, .4, .004, ouroEsc, 'y', false, 24);
    for (float s : {-1.0f, 1.0f}) {   // alcas
        caixa(m, std::min(s * .42f, s * .64f), 1.0, -.04, std::max(s * .42f, s * .64f), 1.06, .04, ouro);
        caixa(m, std::min(s * .58f, s * .64f), .74, -.04, std::max(s * .58f, s * .64f), 1.06, .04, ouro);
        caixa(m, std::min(s * .3f, s * .64f), .74, -.04, std::max(s * .3f, s * .64f), .8, .04, ouro);
    }
    encaixar(m);
    return m;
}

inline Malha mColecao(uint32_t c) {   // caixa de papelao aberta, com cartuchos
    const uint32_t pap = 0xFFB88A55, papEsc = 0xFF9A7040, papClaro = 0xFFCDA06A;
    Malha m;
    caixa(m, -.75, 0, -.55, .75, .06, .55, papEsc);
    caixa(m, -.75, .06, .49, .75, .72, .55, pap);
    caixa(m, -.75, .06, -.55, .75, .72, -.49, pap);
    caixa(m, -.75, .06, -.49, -.69, .72, .49, papEsc);
    caixa(m, .69, .06, -.49, .75, .72, .49, papEsc);
    Malha a, b, d, e;
    caixa(a, -.75, .72, .49, .75, 1.12, .53, papClaro);
    anexar(m, girada(a, 'x', .7, 0, .72, .53));
    caixa(b, -.75, .72, -.53, .75, 1.12, -.49, papClaro);
    anexar(m, girada(b, 'x', -.7, 0, .72, -.53));
    caixa(d, .71, .72, -.49, .75, 1.0, .49, papClaro);
    anexar(m, girada(d, 'z', -.7, .75, .72, 0));
    caixa(e, -.75, .72, -.49, -.71, 1.0, .49, papClaro);
    anexar(m, girada(e, 'z', .7, -.75, .72, 0));
    const uint32_t corpos[4] = {0xFF2A2A2E, 0xFFCBCBCB, 0xFF5A5A62, 0xFF8A8A92};
    for (int i = 0; i < 4; i++) {
        float x = -.55 + i * .3, h = .9 + (i % 2) * .12;
        caixa(m, x, .06, -.3, x + .22, h, .3, corpos[i]);
        caixa(m, x + .03, h - .28, .3, x + .19, h - .06, .31, c);
    }
    encaixar(m);
    return m;
}

// O modelo da forma encaixado na caixa padrao (|x| <= 1, |z| <= 1, 0 <= y <= 1,3), com o corpo na cor do item.
inline Malha modelo(Forma f, uint32_t cor) {
    switch (f) {
    case Forma::Cartucho: return mCartucho(cor);
    case Forma::Disco: return mDisco(cor);
    case Forma::PortatilDeitado: return mPortatil(cor);
    case Forma::Dobravel: return mDobravel(cor);
    case Forma::Computador: return mComputador(cor);
    case Forma::CaixaPc: return mCaixaPc(cor);
    case Forma::Nes: return mNes(cor);
    case Forma::Snes: return mSnes(cor);
    case Forma::N64: return mN64(cor);
    case Forma::GameBoy: return mGameBoy(cor);
    case Forma::Gba: return mGba(cor);
    case Forma::MegaDrive: return mMegaDrive(cor);
    case Forma::Psx: return mPsx(cor);
    case Forma::Ps2: return mPs2(cor);
    case Forma::GameCube: return mGameCube(cor);
    case Forma::Fliperama: return mFliperama(cor);
    case Forma::NeoGeo: return mNeoGeo(cor);
    case Forma::Todos: return mTodos(cor);
    case Forma::Continuar: return mContinuar(cor);
    case Forma::Favoritos: return mFavoritos(cor);
    case Forma::MaisJogados: return mTrofeu(cor);
    case Forma::Colecao: return mColecao(cor);
    }
    return mCartucho(cor);
}

// O item inteiro: o pedestal escuro com o aro aceso na corBorda, e o modelo em cima.
inline Malha cena(Forma f, uint32_t cor, uint32_t corBorda) {
    Malha m;
    cilindro(m, 0, -.18, 0, 1.21, .18, 0xFF1C1F26, 'y', false, 48);
    cilindro(m, 0, -.05, 0, 1.25, .045, corBorda, 'y', true, 48);
    anexar(m, modelo(f, cor));
    return m;
}

}  // namespace Mini
