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

    bool temDisco() const { return !bloco.empty() && lido; }

    // bloco: o primeiro leitor que diz ter disco ("" = nenhum); ler: tenta reconhecer o disco desse leitor.
    // true quando o menu precisa saber: o primeiro passo, disco lido, ilegivel na 3a falha seguida, e disco que o
    // menu conhecia e saiu ou mudou de leitor
    bool passo(const std::string &b, const std::function<bool(Disco::Info &)> &ler) {
        bool avisa = primeiro;
        primeiro = false;
        if (b != bloco) {
            if (temDisco()) avisa = true;   // o menu conhecia esse disco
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

// Le o indice de faixas e os setores que o reconhecimento pede. false quando o indice nao le, quando o disco nao deu
// para ler (o leitor pode estar acordando: a vigia tenta de novo) e quando o disco saiu durante a leitura.
inline bool lerDisco(const std::string &bloco, const NomePorCodigo &nome, Disco::Info &info) {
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

// Abre a linha de execucao da vigia (solta, para sempre): a cada 2 s, o primeiro leitor com disco. Quando o menu
// precisa saber, guarda o Estado e chama avisar().
inline void comecar(NomePorCodigo nome, std::function<void()> avisar) {
    std::thread([nome, avisar] {
        Vigia v;
        for (;;) {
            Unidade agora;
            for (const Unidade &u : unidades())
                if (presente(u.bloco)) {
                    agora = u;
                    break;
                }
            if (v.passo(agora.bloco, [&](Disco::Info &i) { return lerDisco(agora.bloco, nome, i); })) {
                {
                    std::lock_guard<std::mutex> l(muEstado);
                    ultimo = Estado{v.temDisco(), v.bloco, v.bloco.empty() ? "" : agora.sg, v.info};
                }
                temNovidade = true;
                if (avisar) avisar();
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
