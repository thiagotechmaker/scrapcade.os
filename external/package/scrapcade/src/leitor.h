// ScrapCade - vigia do leitor de CD e DVD. Acha os leitores no /sys, pergunta a cada 2 s se ha disco (sem ler nada
// com o leitor vazio) e le o disco uma vez, numa linha de execucao propria, fora do desenho do menu. O menu pega o
// resultado com novidade(). Sem SDL e sem nada do x86. Licenca: GPLv3.
// Testado no PC que compila por tests/miniaturas/teste_leitor.cpp (a Vigia e os leitores numa pasta /sys falsa).
#pragma once
#include "disco.h"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <climits>   // o CDSL_CURRENT do linux/cdrom.h usa INT_MAX
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <functional>
#include <linux/cdrom.h>
#include <mutex>
#include <string>
#include <sys/ioctl.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace Leitor {

struct Unidade { std::string bloco, sg; };   // "/dev/sr0", "/dev/sg1" ("" sem o SCSI generico)

// numero depois do prefixo ("sr10" -> 10), ou -1 se o nome nao e prefixo + numero
inline int numero(const std::string &nome, const char *prefixo) {
    size_t n = std::strlen(prefixo);
    if (nome.size() <= n || nome.compare(0, n, prefixo) != 0) return -1;
    for (size_t k = n; k < nome.size(); k++)
        if (!std::isdigit((unsigned char)nome[k])) return -1;
    return std::atoi(nome.c_str() + n);
}

// Os nomes de uma pasta que sao prefixo + numero, com o numero
inline std::vector<std::pair<int, std::string>> numerados(const std::string &pasta, const char *prefixo) {
    std::vector<std::pair<int, std::string>> r;
    DIR *d = opendir(pasta.c_str());
    if (!d) return r;
    while (dirent *e = readdir(d)) {
        int k = numero(e->d_name, prefixo);
        if (k >= 0) r.push_back({k, e->d_name});
    }
    closedir(d);
    std::sort(r.begin(), r.end());
    return r;
}

// Os leitores de disco (sr<numero>) em ordem de numero, cada um com o seu /dev/sg
inline std::vector<Unidade> unidades(const std::string &sys = "/sys") {
    std::vector<Unidade> r;
    for (auto &[k, nome] : numerados(sys + "/block", "sr")) {
        (void)k;
        Unidade u{"/dev/" + nome, ""};
        auto sg = numerados(sys + "/block/" + nome + "/device/scsi_generic", "sg");
        if (!sg.empty()) u.sg = "/dev/" + sg.front().second;
        r.push_back(u);
    }
    return r;
}

// Quando ler o disco e quando avisar o menu
struct Vigia {
    std::string bloco;   // leitor com o disco de agora ("" = nenhum)
    Disco::Info info;
    bool lido = false;     // o disco de agora ja foi lido (ou dado como ilegivel)
    int falhas = 0;        // tentativas seguidas que nao leram
    bool primeiro = true;
    bool menuSabe = false;   // o ultimo aviso ao menu tinha um disco (lido ou ainda lendo)

    bool temDisco() const { return !bloco.empty() && lido; }

    // bloco: o primeiro leitor que diz ter disco ("" = nenhum); ler: tenta reconhecer o disco desse leitor.
    // true quando o menu precisa saber: o primeiro passo, disco lido, ilegivel na 3a falha seguida, e disco que o
    // menu conhecia (lido ou ainda lendo) e saiu ou mudou de leitor
    bool passo(const std::string &b, const std::function<bool(Disco::Info &)> &ler) {
        bool avisa = mudou(b, ler);
        if (avisa) menuSabe = !bloco.empty();
        return avisa;
    }

  private:
    bool mudou(const std::string &b, const std::function<bool(Disco::Info &)> &ler) {
        bool avisa = primeiro;
        primeiro = false;
        if (b != bloco) {
            if (menuSabe) avisa = true;   // o menu conhecia esse disco
            bloco = b;
            info = Disco::Info{};
            lido = false;
            falhas = 0;
        }
        if (bloco.empty() || lido) return avisa;
        Disco::Info i;   // cada tentativa comeca do zero
        if (ler(i)) {
            info = i;
            lido = true;
            falhas = 0;
            return true;
        }
        if (++falhas >= 3) {   // disco riscado ou que o leitor nao le: um aviso so, e nao le mais
            info = Disco::Info{};
            info.problema = "ilegivel";
            info.marca = i.marca.empty() ? "ilegivel" : i.marca;
            lido = true;
            return true;
        }
        return avisa;
    }
};

// O disco lido, guardado num arquivo do /tmp para o menu que abre na volta de um jogo: com o mesmo leitor e o mesmo
// indice de faixas, o resultado vem dele, sem ler setores (na hora e sem barulho, ate o de um disco que nao deu para
// ler). Cada campo com o tamanho na frente ("8:/dev/sr0"): o nome do jogo pode ter de tudo.
constexpr const char *LIDO = "/tmp/tos-disco-lido";

inline void guardar(const std::string &arq, const std::string &bloco, const Disco::Info &i) {
    std::string t;
    for (const std::string *c : {&bloco, &i.marca, &i.console, &i.problema, &i.codigo, &i.titulo, &i.volume, &i.nome})
        t += std::to_string(c->size()) + ":" + *c + "\n";
    const std::string novo = arq + ".novo";
    FILE *f = std::fopen(novo.c_str(), "we");   // "e": o arquivo nao fica aberto no tos-jogar
    if (!f) return;
    bool ok = std::fwrite(t.data(), 1, t.size(), f) == t.size();
    ok = std::fclose(f) == 0 && ok;
    if (ok) std::rename(novo.c_str(), arq.c_str());   // de uma vez: quem le nunca pega o arquivo pela metade
    else std::remove(novo.c_str());
}

// O disco guardado, se e o deste leitor com este indice de faixas
inline bool lembrar(const std::string &arq, const std::string &bloco, const std::string &marca, Disco::Info &i) {
    if (marca.empty() || marca == "ilegivel") return false;
    FILE *f = std::fopen(arq.c_str(), "re");
    if (!f) return false;
    std::string t;
    char buf[4096];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) t.append(buf, n);
    std::fclose(f);
    std::string c[8];
    size_t p = 0;
    for (std::string &campo : c) {
        size_t dois = t.find(':', p);
        if (dois == std::string::npos || dois == p || dois - p > 9) return false;
        for (size_t k = p; k < dois; k++)
            if (!std::isdigit((unsigned char)t[k])) return false;
        size_t n = std::stoul(t.substr(p, dois - p));
        if (dois + 1 + n >= t.size() || t[dois + 1 + n] != '\n') return false;   // cortado
        campo = t.substr(dois + 1, n);
        p = dois + 2 + n;
    }
    if (c[0] != bloco || c[1] != marca) return false;
    i = Disco::Info{};
    i.marca = c[1], i.console = c[2], i.problema = c[3], i.codigo = c[4], i.titulo = c[5], i.volume = c[6], i.nome = c[7];
    return true;
}

inline void esquecer(const std::string &arq) { std::remove(arq.c_str()); }

// Depois de cada aviso da vigia: guarda o disco lido (o ilegivel tambem, pela marca do indice de faixas: um disco
// riscado nao e lido de novo) e esquece com o leitor vazio. "Lendo" e ilegivel sem indice nao mudam o arquivo.
inline void anotar(const std::string &arq, const Vigia &v) {
    if (v.bloco.empty()) esquecer(arq);
    else if (v.temDisco() && !v.info.marca.empty() && v.info.marca != "ilegivel") guardar(arq, v.bloco, v.info);
}

struct Estado { bool temDisco = false; std::string bloco, sg; Disco::Info info; };   // bloco sem temDisco: ainda lendo
using NomePorCodigo = std::function<std::string(const std::string &console, const std::string &codigo)>;

inline int abrir(const std::string &bloco) { return open(bloco.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC); }

// O leitor diz que tem um disco pronto (com o leitor vazio, nada e lido)
inline bool presente(const std::string &bloco) {
    int fd = abrir(bloco);
    if (fd < 0) return false;
    int r = ioctl(fd, CDROM_DRIVE_STATUS, CDSL_CURRENT);
    close(fd);
    return r == CDS_DISC_OK;
}

// Le o indice de faixas e os setores que o reconhecimento pede (o disco guardado em lido, com o mesmo indice, sem ler
// setores). false quando o indice nao le, quando o disco nao deu para ler (o leitor pode estar acordando: a vigia
// tenta de novo) e quando o disco saiu durante a leitura.
inline bool lerDisco(const std::string &bloco, const NomePorCodigo &nome, Disco::Info &info, const std::string &lido = LIDO) {
    int fd = abrir(bloco);
    if (fd < 0) return false;
    Disco::Toc toc;
    cdrom_tochdr h{};
    bool ok = ioctl(fd, CDROMREADTOCHDR, &h) == 0;
    for (int n = h.cdth_trk0; ok && n <= h.cdth_trk1; n++) {
        cdrom_tocentry e{};
        e.cdte_track = uint8_t(n);
        e.cdte_format = CDROM_LBA;
        ok = ioctl(fd, CDROMREADTOCENTRY, &e) == 0;
        if (ok) toc.faixas.push_back({n, (e.cdte_ctrl & CDROM_DATA_TRACK) != 0, uint32_t(e.cdte_addr.lba)});
    }
    if (ok) {
        cdrom_tocentry e{};
        e.cdte_track = CDROM_LEADOUT;
        e.cdte_format = CDROM_LBA;
        ok = ioctl(fd, CDROMREADTOCENTRY, &e) == 0;
        if (ok) toc.fim = uint32_t(e.cdte_addr.lba);
    }
    if (!ok || toc.faixas.empty()) {
        close(fd);
        return false;
    }
    if (lembrar(lido, bloco, Disco::marcaToc(toc), info)) {   // o disco que ja estava no leitor (a volta de um jogo)
        close(fd);
        std::fprintf(stderr, "scrapcade: disco lembrado %s %s\n", bloco.c_str(), info.marca.c_str());   // a bateria le
        return true;
    }
    info = Disco::reconhecer(toc, [fd](uint32_t lba, Disco::Setor &s) {
        return pread(fd, s.data(), s.size(), off_t(lba) * 2048) == ssize_t(s.size());
    });
    close(fd);
    if (!info.codigo.empty() && nome) info.nome = nome(info.console, info.codigo);
    if (info.problema == "ilegivel") return false;
    return presente(bloco);
}

// O resultado da vigia para o laco principal do menu
inline std::mutex muEstado;
inline Estado ultimo;
inline std::atomic<bool> temNovidade{false};

// O fim da vigia: o menu chama parar() antes de soltar a tela (SDL_Quit) para sair ou virar o tos-jogar. Depois dele
// a vigia nao guarda resultado, nao chama avisar() nem procura nome, e sai do laco. O muVigia() nunca e destruido: a
// linha pode seguir viva ate o fim do processo (presa num disco que demora a ler).
inline std::mutex &muVigia() {
    static std::mutex *m = new std::mutex;
    return *m;
}
inline bool parada = false;   // sob muVigia()
inline void parar() {
    std::lock_guard<std::mutex> l(muVigia());
    parada = true;
}
inline bool parou() {
    std::lock_guard<std::mutex> l(muVigia());
    return parada;
}

// Guarda o resultado novo e avisa o menu; false depois de parar() (com a vigia parada, nada chega ao menu)
inline bool entregar(const Estado &e, const std::function<void()> &avisar) {
    std::lock_guard<std::mutex> l(muVigia());
    if (parada) return false;
    {
        std::lock_guard<std::mutex> m(muEstado);
        ultimo = e;
    }
    temNovidade = true;
    if (avisar) avisar();
    return true;
}

// Abre a linha de execucao da vigia (solta, ate o parar()): a cada 2 s, o primeiro leitor com disco. Quando o menu
// precisa saber, guarda o disco lido em LIDO, o Estado para o menu e chama avisar().
inline void comecar(NomePorCodigo nome, std::function<void()> avisar) {
    // o nome pelo indice de codigos usa coisas do menu que somem na saida dele: com a vigia parada, nao procura, e o
    // parar() espera a procura que ja comecou
    NomePorCodigo nomeSeAtiva = [nome](const std::string &console, const std::string &codigo) {
        std::lock_guard<std::mutex> l(muVigia());
        return nome && !parada ? nome(console, codigo) : std::string();
    };
    std::thread([nomeSeAtiva, avisar] {
        Vigia v;
        while (!parou()) {
            Unidade agora;
            for (const Unidade &u : unidades())
                if (presente(u.bloco)) {
                    agora = u;
                    break;
                }
            if (v.passo(agora.bloco, [&](Disco::Info &i) { return lerDisco(agora.bloco, nomeSeAtiva, i); })) {
                anotar(LIDO, v);
                if (!entregar(Estado{v.temDisco(), v.bloco, v.bloco.empty() ? "" : agora.sg, v.info}, avisar)) return;
            }
            std::this_thread::sleep_for(std::chrono::seconds(2));
        }
    }).detach();
}

// O laco principal pega o resultado novo (false se nada mudou desde a ultima vez)
inline bool novidade(Estado &e) {
    if (!temNovidade.exchange(false)) return false;
    std::lock_guard<std::mutex> l(muEstado);
    e = ultimo;
    return true;
}

}  // namespace Leitor
