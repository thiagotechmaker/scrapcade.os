// ScrapCade: o aparelho em que o menu roda, PC ou ARM. So a biblioteca padrao, sem SDL, como o disco.h: o teste
// tests/miniaturas/teste_aparelho.cpp le os exemplos de tests/dados/aparelho.
//   PC: a nota de desempenho, os consoles pesados e os textos sao os de antes da versao ARM.
//   ARM: o modelo vem da arvore de dispositivos e o processador do "CPU part" do /proc/cpuinfo (a tabela abaixo).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

namespace Aparelho {

struct Info {
    bool arm = false;          // o /proc/cpuinfo tem "CPU part"
    bool bits32 = false;       // sizeof(void *) == 4
    std::string modelo;        // ARM: /proc/device-tree/model sem o 0 final e sem " Rev x.y"; PC: ""
    std::string processador;   // ARM: nome pela tabela de partes; PC: a linha "model name"
    int nucleos = 0;           // linhas "processor"
    double ghz = 0;            // cpuinfo_max_freq / 1e6; sem ele (maquina virtual), o maior "cpu MHz"
    int parte = 0;             // o maior "CPU part" visto (placas com dois tipos de nucleo)
};

// Nucleos ARM conhecidos, do mais fraco ao mais forte: da Cortex-A76 (a do Pi 5) em diante a nota e "Medio"
struct Parte { int id; const char *nome; };
inline const std::vector<Parte> &partes() {
    static const std::vector<Parte> t = {
        {0xd03, "Cortex-A53"},  {0xd04, "Cortex-A35"},  {0xd05, "Cortex-A55"}, {0xd07, "Cortex-A57"},
        {0xd08, "Cortex-A72"},  {0xd09, "Cortex-A73"},  {0xd0a, "Cortex-A75"}, {0xd0b, "Cortex-A76"},
        {0xd0c, "Neoverse-N1"}, {0xd0d, "Cortex-A77"},  {0xd41, "Cortex-A78"}, {0xd44, "Cortex-X1"},
        {0xd47, "Cortex-A710"}, {0xd48, "Cortex-X2"},   {0xd4d, "Cortex-A715"}, {0xd4e, "Cortex-X3"},
        {0xd81, "Cortex-A720"}, {0xd82, "Cortex-X4"},
    };
    return t;
}
inline int posDaParte(int parte) {   // -1: fora da tabela
    const auto &t = partes();
    for (size_t k = 0; k < t.size(); k++)
        if (t[k].id == parte) return int(k);
    return -1;
}
inline std::string nomeDaParte(int parte) {
    int k = posDaParte(parte);
    return k < 0 ? "ARM" : partes()[k].nome;
}

// O texto da arvore de dispositivos termina com o byte 0, e o " Rev 1.0" do fim e a revisao da placa
inline std::string limparModelo(std::string m) {
    m = m.substr(0, m.find('\0'));
    size_t r = m.rfind(" Rev ");
    if (r != std::string::npos) m.erase(r);
    while (!m.empty() && (m.back() == ' ' || m.back() == '\n')) m.pop_back();
    return m;
}

// raiz: "" no aparelho; nos testes, a pasta de um exemplo
inline Info ler(const std::string &raiz = "") {
    Info i;
    i.bits32 = sizeof(void *) == 4;
    double mhz = 0;
    std::ifstream ci(raiz + "/proc/cpuinfo");
    for (std::string l; std::getline(ci, l);) {
        size_t c = l.find(':');
        std::string v = c == std::string::npos ? "" : l.substr(c + 1);
        while (!v.empty() && (v[0] == ' ' || v[0] == '\t')) v.erase(0, 1);
        if (l.rfind("processor", 0) == 0) i.nucleos++;
        else if (l.rfind("CPU part", 0) == 0) {
            i.arm = true;
            i.parte = std::max(i.parte, int(strtol(v.c_str(), nullptr, 16)));
        } else if (l.rfind("model name", 0) == 0 && i.processador.empty()) i.processador = v;
        else if (l.rfind("cpu MHz", 0) == 0) mhz = std::max(mhz, atof(v.c_str()));
    }
    std::ifstream mx(raiz + "/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq");
    long khz = 0;
    if (mx >> khz && khz > 0) mhz = khz / 1000.0;
    i.ghz = mhz / 1000.0;
    if (i.arm) {
        i.processador = nomeDaParte(i.parte);
        std::ifstream mo(raiz + "/proc/device-tree/model", std::ios::binary);
        i.modelo = limparModelo(std::string(std::istreambuf_iterator<char>(mo), std::istreambuf_iterator<char>()));
    }
    return i;
}

// 0 Fraco, 1 Medio, 2 Forte. conta: o que o painel mostra, como "4 núcleos de 3.3 GHz".
inline int nota(const Info &i, bool videoPorSoftware, std::string *conta) {
    int n;
    if (i.arm) {
        n = posDaParte(i.parte) >= posDaParte(0xd0b) ? 1 : 0;
    } else {
        double pontos = i.nucleos * i.ghz;   // ex.: 2 nucleos de 1,6 GHz = 3,2
        n = pontos < 5 ? 0 : pontos < 14 ? 1 : 2;
    }
    if (videoPorSoftware && n > 0) n--;
    if (conta) {
        char b[160];
        snprintf(b, sizeof b, "%d núcleos de %.1f GHz%s", i.nucleos, i.ghz, videoPorSoftware ? ", vídeo sem aceleração" : "");
        *conta = b;
    }
    return n;
}

inline bool podeInstalar(const Info &i) { return !i.arm; }   // no ARM o cartao ja e o sistema
inline bool podeSuspender(const Info &i) { return !i.arm; }  // o Raspberry nao suspende

// Console pesado para a nota escolhida: o jogo abre mesmo assim, com o aviso na tela de abertura
inline bool pesado(const Info &i, int nota, const std::string &console) {
    static const std::set<std::string> pc = {"ps2", "gamecube", "wii", "3ds", "xbox", "saturn", "dreamcast", "psp"};
    static const std::set<std::string> arm0 = {"n64", "dreamcast", "psp", "saturn", "ps2", "gamecube", "wii", "3ds"};
    static const std::set<std::string> arm1 = {"saturn", "ps2", "gamecube", "wii", "3ds"};
    if (!i.arm) return nota == 0 && pc.count(console);
    if (nota == 0) return arm0.count(console);
    if (nota == 1) return arm1.count(console);
    return false;
}

// O console nao existe nesta versao. No PC de 32 bits, os que so a receita de 64 bits leva.
inline bool fora(const Info &i, const std::string &console) {
    static const std::set<std::string> arm = {"ps3", "xbox"};
    static const std::set<std::string> pc32 = {"dreamcast", "saturn", "ps2", "gamecube", "wii",
                                               "psp",       "nds",    "3ds", "xbox",     "ps3"};
    if (i.arm) return arm.count(console);
    return i.bits32 && pc32.count(console);
}
// O fim da frase, depois de "O PlayStation 3" ou de "Disco de Sega Saturn"
inline std::string foraTexto(const Info &i) {
    return i.arm ? " só roda no ScrapCade OS para PC de 64 bits." : " só roda no ScrapCade OS de 64 bits.";
}

// Os textos que falam desta maquina: no ARM, "este aparelho" no lugar de "este PC" e "este computador"
inline const char *texto(const Info &i, const char *pc, const char *arm) { return i.arm ? arm : pc; }

// Modo de tela no ARM: numa TV 4K o menu e os jogos abririam em 3840x2160, pesado demais para a placa. Vale o maior em
// area entre os de ate 1920x1080; no empate, o mais perto de 60 Hz. -1: nenhum serve, e fica o modo do monitor
struct Modo { int w, h; double hz; };
inline int escolherModo(const std::vector<Modo> &modos) {
    int melhor = -1;
    for (size_t k = 0; k < modos.size(); k++) {
        const Modo &m = modos[k];
        if (m.w > 1920 || m.h > 1080) continue;
        if (melhor >= 0) {
            const Modo &b = modos[melhor];
            long am = long(m.w) * m.h, ab = long(b.w) * b.h;
            if (am < ab || (am == ab && std::fabs(m.hz - 60) >= std::fabs(b.hz - 60))) continue;
        }
        melhor = int(k);
    }
    return melhor;
}

}  // namespace Aparelho
