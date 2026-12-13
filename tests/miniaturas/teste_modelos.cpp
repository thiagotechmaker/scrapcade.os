// Os 22 modelos das miniaturas: cabem na caixa padrao e na imagem, ocupam bem, tem silhuetas diferentes,
// o aro sai na cor pedida e o corpo dos consoles sai na cor do item.
#include "teste.h"
#include "fileira.h"
#include "miniaturas.h"
#include <cmath>
#include <vector>
using Mini::Imagem;
using Mini::Malha;

static const uint32_t CINZA = 0xFF909090, VERDE = 0xFF2EE6A6;
static int alfa(uint32_t px) { return int(px >> 24); }

static void cada_forma_tem_modelo() {
    for (int i = 0; i < N_FORMAS; i++) {
        Malha m = Mini::modelo(Forma(i), CINZA);
        CHECK(m.size() >= 12);
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
        bool dentro = true;
        for (auto &t : m)
            for (auto v : {t.a, t.b, t.c}) {
                float c[3] = {v.x, v.y, v.z};
                for (int k = 0; k < 3; k++) lo[k] = std::min(lo[k], c[k]), hi[k] = std::max(hi[k], c[k]);
                if (std::fabs(v.x) > 1.001f || std::fabs(v.z) > 1.001f || v.y < -0.001f || v.y > 1.301f) dentro = false;
            }
        float maior = std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]});
        if (!dentro || maior < 0.6f) std::printf("forma %d: dentro=%d maior=%.2f\n", i, dentro, maior);
        CHECK(dentro);
        CHECK(maior >= 0.6f);
    }
}

static void cabe_na_imagem() {
    Imagem img;
    for (int i = 0; i < N_FORMAS; i++) {
        Malha c = Mini::cena(Forma(i), CINZA, VERDE);
        for (float yaw = 0; yaw <= 6.0f + 1e-4f; yaw += 0.5f) {
            Mini::desenhar(c, yaw, 96, 96, 1, img);
            int naBorda = 0;
            for (int y = 0; y < 96; y++)
                for (int x = 0; x < 96; x++)
                    if ((x < 2 || x > 93 || y < 2 || y > 93) && alfa(img.px[y * 96 + x])) naBorda++;
            if (naBorda) std::printf("forma %d, yaw %.1f: %d pixels na moldura\n", i, yaw, naBorda);
            CHECK(naBorda == 0);
        }
    }
}

static void ocupa_bem() {
    Imagem img;
    for (int i = 0; i < N_FORMAS; i++) {
        Mini::desenhar(Mini::cena(Forma(i), CINZA, VERDE), Fileira::YAW_DESCANSO, 96, 96, 1, img);
        int n = 0;
        for (uint32_t p : img.px) n += alfa(p) > 0;
        float f = n / float(96 * 96);
        if (f < 0.20f || f > 0.75f) std::printf("forma %d: ocupa %.0f%%\n", i, f * 100);
        CHECK(f >= 0.20f && f <= 0.75f);
    }
}

static void formas_distintas() {
    std::vector<std::vector<bool>> sil(N_FORMAS);
    Imagem img;
    for (int i = 0; i < N_FORMAS; i++) {
        Mini::desenhar(Mini::modelo(Forma(i), CINZA), Fileira::YAW_DESCANSO, 64, 64, 2, img);
        for (uint32_t p : img.px) sil[i].push_back(alfa(p) > 127);
    }
    for (int i = 0; i < N_FORMAS; i++)
        for (int j = i + 1; j < N_FORMAS; j++) {
            int d = 0;
            for (int k = 0; k < 64 * 64; k++) d += sil[i][k] != sil[j][k];
            if (d < 164) std::printf("formas %d e %d: so %d pixels diferentes\n", i, j, d);
            CHECK(d >= 164);
        }
}

static void aro_na_cor() {
    Imagem img;
    Mini::desenhar(Mini::cena(Forma::Nes, 0xFFC93636, 0xFF123456), Fileira::YAW_DESCANSO, 96, 96, 1, img);
    int n = 0;
    for (uint32_t p : img.px) n += p == 0xFF123456;
    CHECK(n > 0);
}

static float matiz(uint32_t p) {   // em graus; -1 para cinza
    float r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255;
    float mx = std::max({r, g, b}), mn = std::min({r, g, b}), d = mx - mn;
    if (d <= 0) return -1;
    float h = mx == r ? std::fmod((g - b) / d, 6.0f) : mx == g ? (b - r) / d + 2 : (r - g) / d + 4;
    h *= 60;
    return h < 0 ? h + 360 : h;
}

static void corpo_na_cor() {
    const uint32_t cor = 0xFF2040C0;
    const float alvo = matiz(cor);
    Imagem img;
    for (int i = 0; i <= int(Forma::NeoGeo); i++) {   // as seis familias e as 11 formas proprias
        Mini::desenhar(Mini::modelo(Forma(i), cor), Fileira::YAW_DESCANSO, 96, 96, 1, img);
        int opacos = 0, naCor = 0;
        for (uint32_t p : img.px) {
            if (!alfa(p)) continue;
            opacos++;
            float h = matiz(p), d = std::fabs(h - alvo);
            naCor += h >= 0 && std::min(d, 360 - d) <= 12;
        }
        float f = opacos ? naCor / float(opacos) : 0;
        if (f < 0.30f) std::printf("forma %d: so %.0f%% na cor do item\n", i, f * 100);
        CHECK(f >= 0.30f);
    }
}

int main() {
    cada_forma_tem_modelo();
    cabe_na_imagem();
    ocupa_bem();
    formas_distintas();
    aro_na_cor();
    corpo_na_cor();
    return falhas != 0;
}
