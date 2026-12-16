// ScrapCade - regras da fileira de consoles (a tela inicial com as miniaturas 3D). Licenca: GPLv3.
// Sem SDL: selecao, o que abre ao ligar, textos, forma e cor de cada item, posicoes e angulos.
// Testado no PC que compila por tests/miniaturas/teste_fileira.cpp.
//
// Os itens sao os ids das listas que o LB/RB percorre: "" e Todos, "*rec" Continuar jogando, "*fav" Favoritos,
// "*top" Mais jogados, "*col:<nome>" uma colecao, "*disco:<console>" o disco do leitor (sempre o primeiro) e os
// outros sao consoles (o id do catalogo).
#pragma once
#include "catalogo.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace Fileira {

constexpr float ESCALA_LADO = 0.62f;   // item do lado: 62% do tamanho do item do meio
constexpr float YAW_LADO = 0.5f;       // item do lado virado 0,5 rad para o centro
constexpr float YAW_DESCANSO = 0.6f;   // angulo do item do meio quando ele chega (mostra a frente e um lado)
constexpr float GIRO = 0.7f;           // giro do item do meio, em rad/s
constexpr float ESCURO_LADO = 0.12f;   // item do lado um pouco mais escuro
constexpr float BRILHO_VAZIO = 0.55f;  // console que aparece na fileira sem nenhum jogo

inline int indice(const std::vector<std::string> &v, const std::string &id) {
    auto it = std::find(v.begin(), v.end(), id);
    return it == v.end() ? -1 : int(it - v.begin());
}

// O disco do leitor: o item "*disco:<console>", o primeiro da fileira enquanto o disco esta no leitor.
inline bool ehDisco(const std::string &id) { return id.rfind("*disco:", 0) == 0; }
inline std::string consoleDoDisco(const std::string &id) { return ehDisco(id) ? id.substr(7) : ""; }

// A fileira sem o item de disco que houver e, com idDisco nao vazio, com ele na frente.
inline std::vector<std::string> comDisco(std::vector<std::string> itens, const std::string &idDisco) {
    itens.erase(std::remove_if(itens.begin(), itens.end(), ehDisco), itens.end());
    if (!idDisco.empty()) itens.insert(itens.begin(), idDisco);
    return itens;
}

// A fileira mudou com ela na tela: a selecao fica no mesmo item; se ele sumiu, no primeiro vizinho da esquerda
// que continua; senao, no primeiro item.
inline int manterSelecao(const std::vector<std::string> &antigos, const std::vector<std::string> &novos,
                         const std::string &id) {
    int i = indice(novos, id);
    if (i >= 0) return i;
    for (int k = indice(antigos, id) - 1; k >= 0; k--) {
        int j = indice(novos, antigos[k]);
        if (j >= 0) return j;
    }
    return 0;
}

// Anda n itens com volta: sempre de 0 a total - 1.
inline int pular(int atual, int n, int total) {
    if (total <= 0) return 0;
    int r = (atual + n) % total;
    return r < 0 ? r + total : r;
}

// Item da fileira ao ligar: o console do ultimo jogo aberto (o que vem antes da primeira "/"), ou Todos.
inline int inicial(const std::vector<std::string> &itens, const std::string &ultimoJogo) {
    const int todos = std::max(indice(itens, ""), 0);   // Todos: com o Disco na frente, nao e mais o 0
    size_t b = ultimoJogo.find('/');
    if (b == std::string::npos) return todos;
    const int i = indice(itens, ultimoJogo.substr(0, b));
    return i >= 0 ? i : todos;
}

// Jogo que fica no meio ao abrir uma lista: o lembrado dela, senao o ultimo aberto, senao o primeiro.
inline int jogoInicial(const std::vector<std::string> &chaves, const std::string &memoria, const std::string &ultimo) {
    int i = indice(chaves, memoria);
    if (i < 0) i = indice(chaves, ultimo);
    return std::max(i, 0);
}

// O que o menu mostra ao abrir. marcador: a lista de onde o ultimo jogo foi aberto ("" e Todos), gravado ao abrir
// o jogo e apagado quando ele fecha. Com "Todos os jogos" na Tela inicial, sempre a lista Todos, como ate a v0.22.
// Jogo do disco ("*disco:<console>"): a fileira na Tela inicial de consoles, ou Todos no carrossel, com disco = true.
struct Abertura {
    bool fileira;
    std::string lista;
    bool disco = false;   // o ultimo jogo aberto foi o do leitor
};
inline Abertura aoAbrir(bool consoles, bool temMarcador, const std::string &marcador,
                        const std::vector<std::string> &itens) {
    if (temMarcador && ehDisco(marcador)) return {consoles, "", true};
    if (!consoles) return {false, ""};
    if (!temMarcador) return {true, ""};
    return {false, indice(itens, marcador) >= 0 ? marcador : ""};
}

// Disco novo no leitor, ou a volta de um jogo do disco: a selecao vai para o item do disco agora, com a tela inicial
// na frente; depois, se ninguem apertou nada desde que o menu abriu (a tela de perfis do boot); senao, fica onde a
// pessoa esta (um painel que ela abriu).
enum class IrDisco { Agora, Depois, Nao };
inline IrDisco irParaDisco(bool discoNovo, bool voltouDoDisco, bool telaInicialNaFrente, bool semTeclaAinda) {
    if (!discoNovo && !voltouDoDisco) return IrDisco::Nao;
    if (telaInicialNaFrente) return IrDisco::Agora;
    return semTeclaAinda ? IrDisco::Depois : IrDisco::Nao;
}

// Texto embaixo do nome do item (o menu traduz pelo en.txt).
inline std::string contagem(int n) {
    if (n <= 0) return "nenhum jogo ainda";
    if (n == 1) return "1 jogo";
    return std::to_string(n) + " jogos";
}

// Quantos itens da fileira sao consoles (nao sao Todos nem listas especiais).
inline int consoles(const std::vector<std::string> &itens) {
    int n = 0;
    for (auto &i : itens)
        if (!i.empty() && i[0] != '*') n++;
    return n;
}

inline const Sys *sistema(const std::string &id) {
    for (auto &s : SYSTEMS)
        if (s.id == id) return &s;
    return nullptr;
}

constexpr uint32_t COR_COLECAO = 0xFF8A8F98;

inline Forma forma(const std::string &id) {
    if (id.empty()) return Forma::Todos;
    if (id == "*rec") return Forma::Continuar;
    if (id == "*fav") return Forma::Favoritos;
    if (id == "*top") return Forma::MaisJogados;
    if (id.rfind("*col:", 0) == 0) return Forma::Colecao;
    if (ehDisco(id)) return Forma::Disco;
    const Sys *s = sistema(id);
    return s ? s->forma : Forma::Cartucho;
}

inline uint32_t cor(const std::string &id) {
    if (id.empty()) return 0xFF2B68C8;
    if (id == "*rec") return 0xFF2EE6A6;
    if (id == "*fav") return 0xFFFFC83D;
    if (id == "*top") return 0xFFF0782A;
    if (id.rfind("*col:", 0) == 0) return COR_COLECAO;
    const Sys *s = sistema(ehDisco(id) ? consoleDoDisco(id) : id);   // o disco tem a cor do console dele
    return s ? s->color : COR_COLECAO;
}

// off: distancia do item ao meio, em itens (fracionaria durante o deslize; negativa a esquerda).
inline float escala(float off) { return 1 - (1 - ESCALA_LADO) * std::min(std::fabs(off), 1.0f); }
inline float brilho(float off) { return 1 - ESCURO_LADO * std::min(std::fabs(off), 1.0f); }

// Mesmo calculo do coverX() do carrossel de capas, com o lado da miniatura no lugar da largura da capa.
inline float deslocX(float off, float lado, float largTela) {
    float a = std::fabs(off);
    float pertoX = lado * (1 + ESCALA_LADO) / 2 + largTela * 0.010f, longeX = lado * ESCALA_LADO + largTela * 0.008f;
    float x = std::min(a, 1.0f) * pertoX + std::max(a - 1, 0.0f) * longeX;
    return off < 0 ? -x : x;
}

// Angulo da miniatura: do lado, a frente virada para o centro; no meio, o angulo de descanso mais o giro.
inline float yaw(float off, float segundosNoCentro, bool gira) {
    float a = std::min(std::fabs(off), 1.0f), sinal = off < 0 ? -1.0f : 1.0f;
    return a * (-YAW_LADO * sinal) + (1 - a) * (YAW_DESCANSO + (gira ? GIRO * segundosNoCentro : 0));
}


// O item do meio gira sozinho? So no PC medio ou forte (0 leve, 1 medio, 2 forte) e com a placa de video desenhando:
// sem aceleracao, cada quadro da tela inteira sai do processador, e o giro a 60 quadros por segundo ocupava todos os
// nucleos (377% numa maquina virtual de 4 nucleos). Parado, ele fica no angulo de descanso, como no leve.
inline bool gira(int desempenho, bool videoAcelerado) { return desempenho > 0 && videoAcelerado; }

// Superamostragem das miniaturas (2 = 2x2 amostras por pixel, para suavizar as bordas), a mesma para a fileira inteira,
// pelo tamanho do item do meio: 2 so enquanto o do meio cabe em 1024 amostras de lado (1080p: 506 px); passando disso,
// e no tema 8 bits, 1. O custo cresce com (lado x ss)^2: assim nenhum item custa mais que o do meio em 1080p (com o
// corte em 700 px por item, o do meio em 1440p e os dos lados em 4K custavam mais), e o deslize nao troca de
// suavizacao no meio do caminho.
inline int superamostra(int ladoMeio, bool pixel) { return (pixel || 2 * ladoMeio > 1024) ? 1 : 2; }

}  // namespace Fileira
