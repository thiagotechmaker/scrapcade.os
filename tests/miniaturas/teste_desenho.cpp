// Desenho das miniaturas pelo processador: profundidade, costas, luz, bordas suaves, alfa direto e enquadramento.
#include "teste.h"
#include "miniaturas.h"
#include <cmath>
using Mini::Imagem;
using Mini::Malha;
using Mini::Tri;
using Mini::V3;

static Malha quadrado(float z, uint32_t cor, bool acesa) {   // de frente para a camera (a frente aponta para +z)
    V3 a{-0.5f, 0.2f, z}, b{0.5f, 0.2f, z}, c{0.5f, 1.2f, z}, d{-0.5f, 1.2f, z};
    return {Tri{a, b, c, cor, acesa}, Tri{a, c, d, cor, acesa}};
}
static void quad(Malha &m, V3 a, V3 b, V3 c, V3 d, uint32_t cor, bool acesa) {
    m.push_back({a, b, c, cor, acesa});
    m.push_back({a, c, d, cor, acesa});
}
static Malha caixa(uint32_t cor) {   // cubo de lado 1 sobre y = 0, faces anti-horarias vistas de fora
    float l = -0.5f, r = 0.5f, y0 = 0, y1 = 1, t = -0.5f, f = 0.5f;
    Malha m;
    quad(m, {l, y0, f}, {r, y0, f}, {r, y1, f}, {l, y1, f}, cor, true);   // frente (+z)
    quad(m, {r, y0, t}, {l, y0, t}, {l, y1, t}, {r, y1, t}, cor, true);   // fundo (-z)
    quad(m, {r, y0, f}, {r, y0, t}, {r, y1, t}, {r, y1, f}, cor, true);   // direita (+x)
    quad(m, {l, y0, t}, {l, y0, f}, {l, y1, f}, {l, y1, t}, cor, true);   // esquerda (-x)
    quad(m, {l, y1, f}, {r, y1, f}, {r, y1, t}, {l, y1, t}, cor, true);   // tampa (+y)
    quad(m, {l, y0, t}, {r, y0, t}, {r, y0, f}, {l, y0, f}, cor, true);   // base (-y)
    return m;
}
static Malha disco(float raio, float y0, float y1) {   // cilindro de 32 lados com as tampas
    Malha m;
    const int N = 32;
    const uint32_t cor = 0xFF606060;
    for (int i = 0; i < N; i++) {
        float a0 = 6.2831853f * i / N, a1 = 6.2831853f * (i + 1) / N;
        V3 p0{raio * std::sin(a0), 0, raio * std::cos(a0)}, p1{raio * std::sin(a1), 0, raio * std::cos(a1)};
        V3 b0{p0.x, y0, p0.z}, b1{p1.x, y0, p1.z}, t0{p0.x, y1, p0.z}, t1{p1.x, y1, p1.z};
        quad(m, b0, b1, t1, t0, cor, false);                       // lado
        m.push_back({V3{0, y1, 0}, t0, t1, cor, false});           // tampa de cima
        m.push_back({V3{0, y0, 0}, b1, b0, cor, false});           // tampa de baixo
    }
    return m;
}
static int alfa(uint32_t px) { return int(px >> 24); }
static int opacos(const Imagem &img) {
    int n = 0;
    for (uint32_t p : img.px) n += alfa(p) > 0;
    return n;
}
static Malha junta(Malha a, const Malha &b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

static void profundidade_independe_da_ordem() {
    Malha vermelho = quadrado(0.3f, 0xFFFF0000, true), azul = quadrado(-0.3f, 0xFF0000FF, true);
    Imagem so, soAzul, i1, i2;
    Mini::desenhar(vermelho, 0, 64, 64, 1, so);
    long sx = 0, sy = 0, n = 0;   // centro do quadrado vermelho na imagem
    for (int y = 0; y < so.h; y++)
        for (int x = 0; x < so.w; x++)
            if (alfa(so.px[y * so.w + x]) > 0) sx += x, sy += y, n++;
    CHECK(n > 0);
    if (n == 0) return;
    int c = int(sy / n) * 64 + int(sx / n);
    Mini::desenhar(azul, 0, 64, 64, 1, soAzul);
    CHECK(soAzul.px[c] == 0xFF0000FF);   // o azul sozinho tambem cobre o centro: o teste e de profundidade
    Mini::desenhar(junta(vermelho, azul), 0, 64, 64, 1, i1);
    Mini::desenhar(junta(azul, vermelho), 0, 64, 64, 1, i2);
    CHECK(i1.px[c] == 0xFFFF0000);
    CHECK(i2.px[c] == 0xFFFF0000);
}

static void costas_descartadas() {
    Malha m = quadrado(0, 0xFFFF0000, true);
    for (auto &t : m) std::swap(t.b, t.c);   // sentido horario: as costas viradas para a camera
    Imagem img;
    Mini::desenhar(m, 0, 64, 64, 1, img);
    CHECK(img.w == 64 && img.h == 64 && opacos(img) == 0);
}

static void luz() {
    uint32_t cima = Mini::sombrear(0xFF808080, {0, 1, 0}, false), baixo = Mini::sombrear(0xFF808080, {0, -1, 0}, false);
    CHECK((cima & 0xFF) > (baixo & 0xFF));
    for (int s = 0; s < 24; s += 8) CHECK(std::fabs(float((baixo >> s) & 0xFF) - 0.38f * 0x80) <= 1.0f);
    CHECK((baixo >> 24) == 0xFF);
    CHECK(Mini::sombrear(0xFF123456, {0, -1, 0}, true) == 0xFF123456);
}

static void bordas_suaves() {
    Imagem img;
    auto meios = [&]() {
        int n = 0;
        for (uint32_t p : img.px) n += alfa(p) > 0 && alfa(p) < 255;
        return n;
    };
    Mini::desenhar(caixa(0xFF909090), 0.6f, 96, 96, 2, img);
    CHECK(opacos(img) > 0 && meios() > 0);
    Mini::desenhar(caixa(0xFF909090), 0.6f, 96, 96, 1, img);
    CHECK(opacos(img) > 0 && meios() == 0);
}

static void alfa_direto() {
    Imagem img;
    Mini::desenhar(quadrado(0, 0xFFFF0000, true), 0.3f, 64, 64, 2, img);
    int bordas = 0, erradas = 0;
    for (uint32_t p : img.px) {
        if (alfa(p) == 0) continue;
        bordas += alfa(p) < 255;
        erradas += (p & 0xFFFFFF) != 0xFF0000;
    }
    CHECK(bordas > 0);
    CHECK(erradas == 0);
}

static void enquadramento() {
    Imagem img;
    Mini::desenhar(disco(1.25f, -0.18f, 0), 0, 100, 100, 1, img);
    int ultima = -1;
    long soma = 0, n = 0;
    for (int y = 0; y < img.h; y++)
        for (int x = 0; x < img.w; x++)
            if (alfa(img.px[y * img.w + x]) > 0) ultima = y, soma += x, n++;
    CHECK(ultima >= 82 && ultima <= 88);
    CHECK(n > 0 && soma / double(n) >= 47 && soma / double(n) <= 53);
}

static void tamanhos_estranhos() {
    Imagem img;
    Mini::desenhar(caixa(0xFF909090), 0, 0, 50, 2, img);
    CHECK(img.w == 0 && img.h == 0 && img.px.empty());
    Mini::desenhar(caixa(0xFF909090), 0, 50, 0, 2, img);
    CHECK(img.w == 0 && img.h == 0 && img.px.empty());
    Mini::desenhar(caixa(0xFF909090), 0, -5, -5, 2, img);
    CHECK(img.w == 0 && img.h == 0 && img.px.empty());
    Mini::desenhar(caixa(0xFF909090), 0, 1, 1, 2, img);
    CHECK(img.w == 1 && img.h == 1 && img.px.size() == 1);
    Mini::desenhar(Malha{}, 0, 8, 8, 2, img);
    CHECK(img.w == 8 && img.h == 8 && opacos(img) == 0);
}

int main() {
    profundidade_independe_da_ordem();
    costas_descartadas();
    luz();
    bordas_suaves();
    alfa_direto();
    enquadramento();
    tamanhos_estranhos();
    return falhas != 0;
}
