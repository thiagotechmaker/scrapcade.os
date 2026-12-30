// ScrapCade - o disco no leitor do PC. Reconhece o console pelo indice de faixas e por alguns setores (quem chama
// entrega os setores: este arquivo nao toca no leitor) e decide o nome do item, a pasta de saves e o aviso.
// Sem SDL e sem nada do x86. Licenca: GPLv3. Testado no PC que compila por tests/miniaturas/teste_disco.cpp.
#pragma once
#include "catalogo.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <istream>
#include <sstream>
#include <string>
#include <vector>

namespace Disco {

using Setor = std::array<uint8_t, 2048>;
using LerSetor = std::function<bool(uint32_t lba, Setor &s)>;   // false: o setor nao leu
struct Faixa { int numero; bool dados; uint32_t inicio; };      // inicio: LBA
struct Toc { std::vector<Faixa> faixas; uint32_t fim = 0; };    // fim: LBA do lead-out
struct Info {
    std::string console;    // "psx" "ps2" "segacd" "saturn" "3do" "neogeocd" "pcengine" "dreamcast"; "" se nao e jogo
    std::string problema;   // "" (jogo), "musica", "filme", "ilegivel", "desconhecido"
    std::string codigo, titulo, volume, marca, nome;   // nome: do indice de codigos (o vigia preenche)
};
struct Boot { bool ps2 = false; std::string codigo; };

// O comeco da faixa de dados de um PC Engine CD: o aviso de direitos em japones, em Shift-JIS (o teste do Mednafen)
inline const char MAGIA_PCE[] = "\x82\xB1\x82\xCC\x83\x76\x83\x8D\x83\x4F\x83\x89\x83\x80\x82\xCC"
                                "\x92\x98\x8D\xEC\x8C\xA0\x82\xCD\x8A\x94\x8E\xAE\x89\xEF\x8E\xD0";

inline bool comeca(const Setor &s, size_t pos, const char *m, size_t n) { return std::memcmp(s.data() + pos, m, n) == 0; }
inline uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }
inline std::string maiusculas(std::string t) {
    for (char &c : t) c = char(std::toupper((unsigned char)c));
    return t;
}
// sem os caracteres de "fora" nas duas pontas
inline std::string aparar(const std::string &t, const std::string &fora) {
    size_t a = t.find_first_not_of(fora);
    if (a == std::string::npos) return "";
    return t.substr(a, t.find_last_not_of(fora) - a + 1);
}
// texto de um cabecalho: sem espacos nem bytes zero nas pontas
inline std::string texto(const Setor &s, size_t pos, size_t n) {
    return aparar(std::string(reinterpret_cast<const char *>(s.data()) + pos, n), std::string(" \0", 2));
}

// SYSTEM.CNF de um disco da Sony: a linha BOOT2 (PS2) ou BOOT (PlayStation) e o codigo tirado do executavel
// ("cdrom:\SLUS_005.94;1" vira "SLUS-00594"). O codigo so vale no formato AAAA-NNNNN.
inline Boot lerSystemCnf(const std::string &txt) {
    Boot b;
    std::string valor;
    bool achou = false;
    std::istringstream in(txt);
    std::string linha;
    while (std::getline(in, linha)) {
        size_t eq = linha.find('=');
        if (eq == std::string::npos) continue;
        std::string chave = maiusculas(aparar(linha.substr(0, eq), " \t\r"));
        if (chave == "BOOT2") {
            b.ps2 = true;
            valor = linha.substr(eq + 1);
            achou = true;
            break;
        }
        if (chave == "BOOT" && !achou) {
            valor = linha.substr(eq + 1);
            achou = true;
        }
    }
    if (!achou) return b;
    std::string v = aparar(valor, " \t\r");
    size_t barra = v.find_last_of("\\:");
    if (barra != std::string::npos) v = v.substr(barra + 1);
    size_t pv = v.find(';');
    if (pv != std::string::npos) v = v.substr(0, pv);
    std::string c;
    for (char ch : v)
        if (ch != '.') c += ch == '_' ? '-' : char(std::toupper((unsigned char)ch));
    bool ok = c.size() == 10 && c[4] == '-';
    for (int k = 0; ok && k < 4; k++) ok = std::isalpha((unsigned char)c[k]);
    for (int k = 5; ok && k < 10; k++) ok = std::isdigit((unsigned char)c[k]);
    if (ok) b.codigo = c;
    return b;
}

// Marca do disco pelo indice de faixas (FNV-1a de 32 bits): separa dois discos sem codigo nem nome
inline std::string marcaToc(const Toc &toc) {
    uint32_t h = 2166136261u;
    auto byte = [&h](uint8_t v) { h = (h ^ v) * 16777619u; };
    auto quatro = [&byte](uint32_t v) { for (int k = 0; k < 4; k++) byte(uint8_t(v >> (8 * k))); };
    for (const Faixa &f : toc.faixas) {
        byte(uint8_t(f.numero));
        byte(f.dados ? 1 : 0);
        quatro(f.inicio);
    }
    quatro(toc.fim);
    char s[9];
    std::snprintf(s, sizeof s, "%08x", h);
    return s;
}

// Uma entrada de pasta do ISO9660 (inicio em LBA do disco)
struct Entrada { std::string nome; uint32_t inicio, tamanho; bool pasta; };
// "SYSTEM.CNF;1" -> "SYSTEM.CNF": sem a versao, sem o ponto do fim e em maiusculas
inline std::string nomeIso(std::string n) {
    size_t pv = n.find(';');
    if (pv != std::string::npos) n.erase(pv);
    if (!n.empty() && n.back() == '.') n.pop_back();
    return maiusculas(n);
}
// As entradas de uma pasta (no maximo 16 setores). false se algum setor nao leu: a pasta pela metade esconderia um
// arquivo que esta no disco.
inline bool lerPasta(const LerSetor &ler, uint32_t inicio, uint32_t tamanho, std::vector<Entrada> &saida) {
    uint32_t n = std::min<uint32_t>((tamanho + 2047) / 2048, 16);
    for (uint32_t k = 0; k < n; k++) {
        Setor s;
        if (!ler(inicio + k, s)) return false;
        size_t pos = 0;
        while (pos + 34 <= s.size()) {
            size_t tam = s[pos];
            if (tam == 0) break;   // o resto do setor esta vazio: a pasta segue no proximo
            size_t ln = s[pos + 32];
            if (tam < 34 || pos + tam > s.size() || 33 + ln > tam) break;
            saida.push_back({std::string(reinterpret_cast<const char *>(s.data()) + pos + 33, ln), le32(&s[pos + 2]),
                             le32(&s[pos + 10]), (s[pos + 25] & 2) != 0});
            pos += tam;
        }
    }
    return n > 0;
}
inline const Entrada *achar(const std::vector<Entrada> &v, const std::string &nome, bool pasta) {
    for (const Entrada &e : v)
        if (e.pasta == pasta && nomeIso(e.nome) == nome) return &e;
    return nullptr;
}

// Qual disco esta no leitor. As regras valem nesta ordem: sem faixa de dados e CD de musica; o setor 0 da primeira
// faixa de dados (Sega CD, Saturn, 3DO); o ISO9660 (PlayStation e PS2 pelo SYSTEM.CNF, Neo Geo CD, DVD de filme);
// PC Engine CD; Dreamcast; e por fim a primeira faixa de audio (CD Extra: musica com dados no fim). Um setor que as
// regras precisam e que nao leu (disco riscado, leitor acordando) da "ilegivel", para o vigia tentar de novo, e nao
// um resultado pela metade (o PS2 como PlayStation, o PlayStation sem codigo).
inline Info reconhecer(const Toc &toc, const LerSetor &ler) {
    Info i;
    i.marca = marcaToc(toc);
    auto ilegivel = [&i] {
        Info r;
        r.marca = i.marca;
        r.problema = "ilegivel";
        return r;
    };
    const Faixa *dados = nullptr;
    for (const Faixa &f : toc.faixas)
        if (f.dados) {
            dados = &f;
            break;
        }
    if (!dados) {
        i.problema = "musica";
        return i;
    }
    const uint32_t base = dados->inicio;
    Setor s0;
    if (!ler(base, s0)) return ilegivel();
    if (comeca(s0, 0, "SEGADISCSYSTEM  ", 16)) {
        i.console = "segacd";
        i.titulo = texto(s0, 0x150, 48);
        if (i.titulo.empty()) i.titulo = texto(s0, 0x120, 48);
        i.codigo = texto(s0, 0x183, 8);   // "GM MK-4407 -00" -> "MK-4407"
        return i;
    }
    if (comeca(s0, 0, "SEGA SEGASATURN ", 16)) {
        i.console = "saturn";
        i.codigo = texto(s0, 0x20, 10);
        i.titulo = texto(s0, 0x60, 112);
        return i;
    }
    if (comeca(s0, 0, "\x01\x5A\x5A\x5A\x5A\x5A\x01", 7)) {
        i.console = "3do";
        i.volume = texto(s0, 0x28, 32);
        return i;
    }
    Setor pvd;
    if (!ler(base + 16, pvd)) return ilegivel();   // toda faixa de dados tem o setor 16 (a menor tem 300 setores)
    if (pvd[0] == 1 && comeca(pvd, 1, "CD001", 5)) {
        std::string sistema = texto(pvd, 8, 32);
        i.volume = texto(pvd, 40, 32);
        std::vector<Entrada> raiz;
        if (!lerPasta(ler, le32(&pvd[156 + 2]), le32(&pvd[156 + 10]), raiz)) return ilegivel();
        if (sistema == "PLAYSTATION") {
            i.console = "psx";
            if (const Entrada *cnf = achar(raiz, "SYSTEM.CNF", false)) {
                Setor c;
                if (!ler(cnf->inicio, c)) return ilegivel();   // sem o SYSTEM.CNF o PS2 passaria por PlayStation
                Boot b = lerSystemCnf(std::string(reinterpret_cast<const char *>(c.data()),
                                                  std::min<uint32_t>(cnf->tamanho, uint32_t(c.size()))));
                if (b.ps2) i.console = "ps2";
                i.codigo = b.codigo;
            }
            return i;
        }
        if (achar(raiz, "IPL.TXT", false)) {
            i.console = "neogeocd";
            return i;
        }
        if (achar(raiz, "VIDEO_TS", true)) {
            i.problema = "filme";
            return i;
        }
    }
    if (comeca(s0, 0, MAGIA_PCE, 32) ||
        (toc.faixas.front().dados && comeca(pvd, 8, "HACKER CD ROM SYSTEM", 20))) {   // Games Express
        i.console = "pcengine";
        return i;
    }
    for (const Faixa &f : toc.faixas) {
        if (!f.dados) continue;
        Setor x = s0;
        if (f.inicio != base && !ler(f.inicio, x)) return ilegivel();
        if (comeca(x, 0, "SEGA SEGAKATANA ", 16)) {
            i.console = "dreamcast";
            return i;
        }
    }
    i.problema = toc.faixas.front().dados ? "desconhecido" : "musica";
    return i;
}

// Nome do jogo pelo codigo do disco. O indice tem linhas "console<TAB>CODIGO<TAB>nome"; vale a primeira que bate.
// No Saturn e no Sega CD da Sega dos EUA, o cabecalho tem "MK-81009" e o Redump guarda "81009": sem o codigo
// exato no indice, vale o codigo sem o "MK-".
inline std::string procurarNome(std::istream &indice, const std::string &console, const std::string &codigo) {
    if (console.empty() || codigo.empty()) return "";
    const std::string alvo = maiusculas(codigo);
    std::string semMk;
    if ((console == "saturn" || console == "segacd") && alvo.compare(0, 3, "MK-") == 0) semMk = alvo.substr(3);
    std::string linha, outro;
    while (std::getline(indice, linha)) {
        if (!linha.empty() && linha.back() == '\r') linha.pop_back();
        size_t t1 = linha.find('\t');
        if (t1 == std::string::npos || linha.compare(0, t1, console) != 0) continue;
        size_t t2 = linha.find('\t', t1 + 1);
        if (t2 == std::string::npos) continue;
        const std::string c = maiusculas(linha.substr(t1 + 1, t2 - t1 - 1));
        if (c == alvo) return linha.substr(t2 + 1);
        if (!semMk.empty() && outro.empty() && c == semMk) outro = linha.substr(t2 + 1);
    }
    return outro;
}

// O PS2 pelo leitor: o LRPS2 le o /dev/srN como .iso (o tos-jogar liga /tmp/tos-disco.iso a ele)
constexpr bool PS2_PELO_LEITOR = true;

// O nucleo que joga o console pelo leitor ("" se o console nao joga pelo leitor)
inline std::string nucleo(const std::string &console) {
    if (console == "psx") return "pcsx_rearmed";
    if (console == "segacd") return "genesis_plus_gx";
    if (console == "pcengine") return "mednafen_pce_fast";
    if (console == "saturn") return "mednafen_saturn";
    if (console == "3do") return "opera";
    if (console == "neogeocd") return "neocd";
    if (console == "ps2" && PS2_PELO_LEITOR) return "pcsx2";
    return "";
}

inline std::string nomeConsole(const std::string &id) {
    for (const Sys &s : SYSTEMS)
        if (s.id == id) return s.name;
    return id;
}

// Texto do item na fileira: o nome do jogo ou "Disco de <console>"
inline std::string tituloItem(const Info &i) {
    if (!i.nome.empty()) return titleOf(i.nome);
    return "Disco de " + nomeConsole(i.console);
}

// Onde comeca o " (Disc 2)" ou " (Disc A)" do nome oficial (npos num jogo de um disco so) e, em qual, o "2" ou o "A".
// "(Disc Jockey)" nao conta: depois de "Disc " vem um numero ou uma letra so, e o ")".
inline size_t trechoDoDisco(const std::string &nome, std::string *qual = nullptr) {
    for (size_t k = nome.find(" (Disc "); k != std::string::npos; k = nome.find(" (Disc ", k + 1)) {
        size_t g = k + 7, f = g;
        while (f < nome.size() && std::isdigit((unsigned char)nome[f])) f++;
        if (f == g && f < nome.size() && std::isalpha((unsigned char)nome[f])) f++;   // "(Disc A)": uma letra so
        if (f > g && f < nome.size() && nome[f] == ')') {
            if (qual) *qual = nome.substr(g, f - g);
            return k;
        }
    }
    return std::string::npos;
}

// O numero (ou a letra) do disco num jogo de varios discos: "2" em "Final Fantasy VII (USA) (Disc 2)"; senao ""
inline std::string numeroDoDisco(const Info &i) {
    std::string q;
    trechoDoDisco(i.nome, &q);
    return q;
}

// Embaixo do nome do item na fileira: "no leitor", ou "disco 2 no leitor" num jogo de varios discos
inline std::string legendaItem(const Info &i) {
    const std::string q = numeroDoDisco(i);
    return q.empty() ? "no leitor" : "disco " + q + " no leitor";
}

// Cada byte que nao forma UTF-8 valido (solto, longo demais, metade de um par, fora do Unicode, cortado) vira "_"
inline std::string utf8Valido(const std::string &t) {
    std::string r;
    for (size_t k = 0; k < t.size();) {
        const unsigned char c = (unsigned char)t[k];
        size_t n = 0;
        unsigned char lo = 0x80, hi = 0xBF;   // limites do segundo byte
        if (c < 0x80) n = 1;
        else if (c >= 0xC2 && c <= 0xDF) n = 2;
        else if (c >= 0xE0 && c <= 0xEF) n = 3, lo = c == 0xE0 ? 0xA0 : 0x80, hi = c == 0xED ? 0x9F : 0xBF;
        else if (c >= 0xF0 && c <= 0xF4) n = 4, lo = c == 0xF0 ? 0x90 : 0x80, hi = c == 0xF4 ? 0x8F : 0xBF;
        bool ok = n > 0 && k + n <= t.size();
        for (size_t j = 1; ok && j < n; j++) {
            const unsigned char d = (unsigned char)t[k + j];
            ok = j == 1 ? d >= lo && d <= hi : d >= 0x80 && d <= 0xBF;
        }
        if (ok) {
            r.append(t, k, n);
            k += n;
        } else {
            r += '_';
            k++;
        }
    }
    return r;
}

// Pasta de saves do disco, valida no exFAT e sempre a mesma para o mesmo jogo. Os discos de um jogo dividem a pasta:
// o nome vai ate o primeiro "(Disc 1)", "(Disc 2)", "(Disc A)"... (trechoDoDisco), porque o que vem depois (o lado do
// jogo, a revisao) muda de um disco para o outro. Sem nome, o codigo; sem codigo, o volume e a marca do indice de faixas.
inline std::string pastaSaves(const Info &i) {
    std::string p = i.nome;
    const size_t k = trechoDoDisco(p);
    if (k != std::string::npos) p.erase(k);
    if (p.empty()) p = i.codigo;
    if (p.empty()) p = i.volume.empty() ? "disco " + i.marca : i.volume + " " + i.marca;
    p = utf8Valido(p);   // o volume e o codigo vem crus do cabecalho do disco
    for (char &c : p)
        if ((unsigned char)c < 0x20 || std::strchr("\"*/:<>?\\|", c)) c = '_';
    p = aparar(p, " .");
    if (p.size() > 120) {
        size_t n = 120;
        while (n > 0 && ((unsigned char)p[n] & 0xC0) == 0x80) n--;   // nao parte um caractere UTF-8
        p = aparar(p.substr(0, n), " .");
    }
    if (p.empty()) p = "disco " + i.marca;
    return p;
}

struct Aviso { bool jogavel; std::string texto; uint32_t ms; };

// O aviso de quando o disco entra e se ele vira item. temNucleo: o nucleo existe nesta versao.
// foraTexto: o console nao existe nesta versao, e o fim do aviso (Aparelho::foraTexto); vazio quando ele existe.
inline Aviso avaliar(const Info &i, const std::function<bool(const std::string &nucleo)> &temNucleo,
                     const std::string &foraTexto) {
    if (i.problema == "musica") return {false, "CD de música no leitor: o ScrapCade não toca CDs de música.", 6000};
    if (i.problema == "filme") return {false, "DVD de filme no leitor: o ScrapCade não toca filmes.", 6000};
    if (i.problema == "ilegivel")
        return {false,
                "Não deu para ler esse disco. O leitor do PC não lê GameCube, Wii, Xbox nem Dreamcast: copie esses "
                "jogos como arquivo.",
                6000};
    if (!i.problema.empty() || i.console.empty())
        return {false, "Esse disco não é um jogo que o ScrapCade conhece.", 6000};
    const std::string n = nucleo(i.console);
    if (!n.empty() && temNucleo(n)) {   // num jogo de varios discos, qual deles: "Disco 2 de Final Fantasy VII no leitor"
        const std::string q = numeroDoDisco(i);
        return {true, (q.empty() ? "" : "Disco " + q + " de ") + tituloItem(i) + " no leitor", 4000};
    }
    const std::string c = "Disco de " + nomeConsole(i.console);
    if (!foraTexto.empty()) return {false, c + foraTexto, 6000};
    return {false, c + " por enquanto só por arquivo: copie o jogo para o ScrapCade.", 6000};
}

}  // namespace Disco
