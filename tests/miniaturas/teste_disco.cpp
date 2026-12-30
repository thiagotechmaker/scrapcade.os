// Reconhecer o disco do leitor (disco.h) com setores montados no proprio teste, sem leitor.
#include "teste.h"
#include "disco.h"
#include <algorithm>
#include <map>
#include <sstream>
using namespace Disco;

struct Falso {   // disco do teste: setores de 2048 bytes; setor que nao foi escrito nao le
    std::map<uint32_t, Setor> s;
    void poe(uint32_t lba, size_t pos, const std::string &b) {
        Setor &x = s[lba];   // setor novo nasce zerado
        std::copy(b.begin(), b.end(), x.begin() + pos);
    }
    static std::string le32(uint32_t v) { return {char(v), char(v >> 8), char(v >> 16), char(v >> 24)}; }
    static std::string registro(const std::string &nome, uint32_t lba, uint32_t tam, bool pasta) {
        std::string r(33, '\0');
        r += nome;
        if (r.size() % 2) r += '\0';
        r[0] = char(r.size());
        r.replace(2, 4, le32(lba));
        r.replace(10, 4, le32(tam));
        r[25] = pasta ? 2 : 0;
        r[32] = char(nome.size());
        return r;
    }
    // ISO9660 de uma faixa que comeca em base: descritor em base+16, raiz em base+18, arquivos de base+19 em diante
    // (inicios em LBA do disco). Nome terminado em "/" e pasta.
    void iso(uint32_t base, const std::string &sistema, const std::string &volume,
             const std::vector<std::pair<std::string, std::string>> &raiz) {
        auto campo = [](std::string t) { t.resize(32, ' '); return t; };
        const std::string ponto(1, '\0'), pontoPonto(1, '\1');
        poe(base, 0, ponto);
        poe(base + 16, 0, "\x01" "CD001" "\x01");
        poe(base + 16, 8, campo(sistema));
        poe(base + 16, 40, campo(volume));
        poe(base + 16, 156, registro(ponto, base + 18, 2048, true));
        std::string dir = registro(ponto, base + 18, 2048, true) + registro(pontoPonto, base + 18, 2048, true);
        uint32_t k = base + 19;
        for (auto &[nome, dado] : raiz) {
            bool pasta = nome.back() == '/';
            dir += registro(pasta ? nome.substr(0, nome.size() - 1) : nome, k, uint32_t(dado.size()), pasta);
            poe(k++, 0, dado.empty() ? ponto : dado);
        }
        poe(base + 18, 0, dir);
    }
    LerSetor ler() const {
        return [this](uint32_t lba, Setor &x) {
            auto it = s.find(lba);
            if (it == s.end()) return false;
            x = it->second;
            return true;
        };
    }
};
static Toc umaFaixa() { return {{{1, true, 0}}, 2000}; }
static std::string cnf(const std::string &boot) { return boot + "\r\nTCB = 4\r\n"; }
static const char *PCE = "\x82\xB1\x82\xCC\x83\x76\x83\x8D\x83\x4F\x83\x89\x83\x80\x82\xCC"
                         "\x92\x98\x8D\xEC\x8C\xA0\x82\xCD\x8A\x94\x8E\xAE\x89\xEF\x8E\xD0";

int main() {
    // lerSystemCnf
    auto b = lerSystemCnf("BOOT = cdrom:\\SLUS_005.94;1\r\nTCB = 4\r\n"); CHECK(!b.ps2 && b.codigo == "SLUS-00594");
    b = lerSystemCnf("BOOT2 = cdrom0:\\SLUS_200.62;1\nVER = 1.00\n");    CHECK(b.ps2 && b.codigo == "SLUS-20062");
    b = lerSystemCnf("boot=cdrom:\\\\sces_003.44;1");                     CHECK(!b.ps2 && b.codigo == "SCES-00344");
    b = lerSystemCnf("BOOT = cdrom:SLPS_012.34;1");                       CHECK(b.codigo == "SLPS-01234");
    b = lerSystemCnf("BOOT = cdrom:\\EXE\\MAIN.EXE;1");                   CHECK(!b.ps2 && b.codigo.empty());
    b = lerSystemCnf("");                                                  CHECK(!b.ps2 && b.codigo.empty());
    // marcaToc
    Toc t1{{{1, true, 0}, {2, false, 15000}}, 30000}, t2 = t1; t2.faixas[1].inicio = 15001;
    CHECK(marcaToc(t1) == marcaToc(t1)); CHECK(marcaToc(t1) != marcaToc(t2));
    CHECK(marcaToc(t1).size() == 8 && marcaToc(t1).find_first_not_of("0123456789abcdef") == std::string::npos);
    // reconhecer
    Falso nada;
    Info i = reconhecer({{{1, false, 0}, {2, false, 20000}}, 40000}, nada.ler());
    CHECK(i.problema == "musica" && i.console.empty() && i.marca.size() == 8);
    Falso ps1; ps1.iso(0, "PLAYSTATION", "TESTE", {{"SYSTEM.CNF;1", cnf("BOOT = cdrom:\\SLUS_005.94;1")}});
    i = reconhecer(umaFaixa(), ps1.ler()); CHECK(i.console == "psx" && i.codigo == "SLUS-00594" && i.volume == "TESTE" && i.problema.empty());
    Falso ps1b; ps1b.iso(0, "PLAYSTATION", "SEMCNF", {{"MAIN.EXE;1", "x"}});
    i = reconhecer(umaFaixa(), ps1b.ler()); CHECK(i.console == "psx" && i.codigo.empty());
    Falso ps2; ps2.iso(0, "PLAYSTATION", "DVD", {{"SYSTEM.CNF;1", cnf("BOOT2 = cdrom0:\\SLUS_200.62;1")}});
    i = reconhecer(umaFaixa(), ps2.ler()); CHECK(i.console == "ps2" && i.codigo == "SLUS-20062");
    Falso scd; scd.poe(0, 0, "SEGADISCSYSTEM  "); scd.poe(0, 0x150, "SONIC THE HEDGEHOG CD"); scd.poe(0, 0x180, "GM MK-4407 -00");
    i = reconhecer(umaFaixa(), scd.ler()); CHECK(i.console == "segacd" && i.codigo == "MK-4407" && i.titulo == "SONIC THE HEDGEHOG CD");
    Falso sat; sat.poe(0, 0, "SEGA SEGASATURN "); sat.poe(0, 0x20, "MK-81009  "); sat.poe(0, 0x60, "SONIC JAM");
    i = reconhecer(umaFaixa(), sat.ler()); CHECK(i.console == "saturn" && i.codigo == "MK-81009" && i.titulo == "SONIC JAM");
    Falso opera; opera.poe(0, 0, "\x01\x5A\x5A\x5A\x5A\x5A\x01"); opera.poe(0, 0x28, "CD-ROM");
    i = reconhecer(umaFaixa(), opera.ler()); CHECK(i.console == "3do" && i.volume == "CD-ROM");
    Falso ngcd; ngcd.iso(0, "", "NEOGEO", {{"IPL.TXT;1", "PRG.PRG,0,0\r\n"}});
    i = reconhecer(umaFaixa(), ngcd.ler()); CHECK(i.console == "neogeocd" && i.volume == "NEOGEO");
    Falso dvd; dvd.iso(0, "", "FILME", {{"VIDEO_TS/", ""}, {"AUDIO_TS/", ""}});
    i = reconhecer(umaFaixa(), dvd.ler()); CHECK(i.problema == "filme" && i.console.empty());
    Toc tp{{{1, false, 0}, {2, true, 3000}, {3, false, 90000}}, 120000};
    Falso pce; pce.poe(3000, 0, PCE); pce.poe(3016, 0, "");   // o setor 16 da faixa le, como num disco de verdade
    i = reconhecer(tp, pce.ler()); CHECK(i.console == "pcengine");
    Falso ge; ge.poe(0, 0, "x"); ge.poe(16, 8, "HACKER CD ROM SYSTEM");   // Games Express
    i = reconhecer(umaFaixa(), ge.ler()); CHECK(i.console == "pcengine");
    Falso extra; extra.iso(150000, "LINUX", "EXTRAS", {{"LEIAME.TXT;1", "x"}});
    i = reconhecer({{{1, false, 0}, {2, false, 20000}, {3, true, 150000}}, 160000}, extra.ler()); CHECK(i.problema == "musica");
    Falso dc; dc.poe(11702, 0, "SEGA SEGAKATANA SEGA ENTERPRISES"); dc.poe(11718, 0, "");
    i = reconhecer({{{1, false, 0}, {2, true, 11702}}, 20000}, dc.ler()); CHECK(i.console == "dreamcast");
    i = reconhecer(umaFaixa(), nada.ler()); CHECK(i.problema == "ilegivel");
    Falso pc; pc.iso(0, "LINUX", "DADOS", {{"LEIAME.TXT;1", "x"}});
    i = reconhecer(umaFaixa(), pc.ler()); CHECK(i.problema == "desconhecido");
    // um setor que o reconhecimento precisa e que nao leu (disco riscado, leitor acordando) da "ilegivel", para a vigia
    // tentar de novo, e nao um resultado pela metade: PlayStation sem codigo, PS2 como PlayStation, "desconhecido"
    Falso r16; r16.poe(0, 0, "x");                                    // o setor 16 nao le
    i = reconhecer(umaFaixa(), r16.ler()); CHECK(i.problema == "ilegivel" && i.marca.size() == 8);
    Falso rraiz = ps1; rraiz.s.erase(18);                             // a raiz nao le
    i = reconhecer(umaFaixa(), rraiz.ler()); CHECK(i.problema == "ilegivel" && i.console.empty());
    Falso rcnf = ps2; rcnf.s.erase(19);                               // o SYSTEM.CNF do PS2 nao le
    i = reconhecer(umaFaixa(), rcnf.ler()); CHECK(i.problema == "ilegivel" && i.console.empty() && i.codigo.empty());
    Falso rp; rp.iso(0, "PLAYSTATION", "DOIS", {}); rp.poe(16, 156 + 10, Falso::le32(4096));   // raiz de 2 setores: o 2o nao le
    i = reconhecer(umaFaixa(), rp.ler()); CHECK(i.problema == "ilegivel");
    Falso dc2; dc2.iso(0, "", "DADOS", {{"LEIAME.TXT;1", "x"}});   // a outra faixa de dados (onde pode estar o Dreamcast) nao le
    i = reconhecer({{{1, true, 0}, {2, true, 11702}}, 20000}, dc2.ler()); CHECK(i.problema == "ilegivel");
    // procurarNome
    std::istringstream idx("psx\tSCUS-94163\tFinal Fantasy VII (USA) (Disc 1)\npsx\tSLUS-00594\tJogo X (USA)\nsaturn\tMK-81009\tSonic Jam (USA)\n");
    CHECK(procurarNome(idx, "saturn", "MK-81009") == "Sonic Jam (USA)");
    idx.clear(); idx.seekg(0); CHECK(procurarNome(idx, "psx", "slus-00594") == "Jogo X (USA)");
    idx.clear(); idx.seekg(0); CHECK(procurarNome(idx, "psx", "MK-81009").empty());
    // Saturn e Sega CD da Sega dos EUA: o cabecalho tem "MK-81009" e o Redump guarda "81009"; o codigo exato vale primeiro
    std::istringstream mk("saturn\t81009\tPanzer Dragoon (USA) (5S)\nsegacd\t4407\tSonic CD (Europe)\nsegacd\tMK-4407\tSonic CD (USA)\n");
    CHECK(procurarNome(mk, "saturn", "MK-81009") == "Panzer Dragoon (USA) (5S)");
    mk.clear(); mk.seekg(0); CHECK(procurarNome(mk, "segacd", "MK-4407") == "Sonic CD (USA)");
    mk.clear(); mk.seekg(0); CHECK(procurarNome(mk, "segacd", "4407") == "Sonic CD (Europe)");
    mk.clear(); mk.seekg(0); CHECK(procurarNome(mk, "saturn", "MK-81010").empty());
    mk.clear(); mk.seekg(0); CHECK(procurarNome(mk, "psx", "MK-81009").empty());
    // nucleo
    CHECK(nucleo("psx") == "pcsx_rearmed"); CHECK(nucleo("segacd") == "genesis_plus_gx"); CHECK(nucleo("pcengine") == "mednafen_pce_fast");
    CHECK(nucleo("saturn") == "mednafen_saturn"); CHECK(nucleo("3do") == "opera"); CHECK(nucleo("neogeocd") == "neocd");
    CHECK(nucleo("ps2") == (PS2_PELO_LEITOR ? "pcsx2" : "")); CHECK(nucleo("dreamcast").empty()); CHECK(nucleo("").empty());
    // tituloItem e pastaSaves
    Info f; f.console = "psx"; f.marca = "1a2b3c4d";
    CHECK(tituloItem(f) == "Disco de PlayStation");
    f.nome = "Final Fantasy VII (USA) (Disc 2)"; CHECK(tituloItem(f) == "Final Fantasy VII"); CHECK(pastaSaves(f) == "Final Fantasy VII (USA)");
    f.nome = "Final Fantasy VII (USA) (Disc 1)"; CHECK(pastaSaves(f) == "Final Fantasy VII (USA)");
    // os discos de um jogo dividem a pasta: o nome vai ate o primeiro "(Disc N)" ou "(Disc A)", e o que vem depois
    // (o lado do jogo, a revisao) muda de disco para disco (nomes do indice)
    f.nome = "Metal Gear Solid (Japan) (Disc 1) (Ichi)"; CHECK(pastaSaves(f) == "Metal Gear Solid (Japan)");
    f.nome = "Metal Gear Solid (Japan) (Disc 2) (Ni)"; CHECK(pastaSaves(f) == "Metal Gear Solid (Japan)");
    f.nome = "Syphon Filter 2 (Europe) (Disc 1) (Rev 1)"; CHECK(pastaSaves(f) == "Syphon Filter 2 (Europe)");
    f.nome = "Gran Turismo 2 (Europe) (En,Fr,De,Es,It) (Disc 2) (Gran Turismo Mode)";
    CHECK(pastaSaves(f) == "Gran Turismo 2 (Europe) (En,Fr,De,Es,It)");
    f.nome = "Sister Princess 2 - Premium Fan Disc (Japan) (Disc B)";
    CHECK(pastaSaves(f) == "Sister Princess 2 - Premium Fan Disc (Japan)");
    f.nome = "Jogo (Disc Jockey) (USA)"; CHECK(pastaSaves(f) == "Jogo (Disc Jockey) (USA)");   // nao e numero de disco
    // o numero do disco: o mesmo "(Disc N)" ou "(Disc A)" que a pasta de saves corta, embaixo do nome do item
    f.nome = "Final Fantasy VII (USA) (Disc 2)"; CHECK(numeroDoDisco(f) == "2"); CHECK(legendaItem(f) == "disco 2 no leitor");
    f.nome = "Metal Gear Solid (Japan) (Disc 2) (Ni)"; CHECK(numeroDoDisco(f) == "2");
    f.nome = "Syphon Filter 2 (Europe) (Disc 1) (Rev 1)"; CHECK(numeroDoDisco(f) == "1");
    f.nome = "Sister Princess 2 - Premium Fan Disc (Japan) (Disc B)"; CHECK(numeroDoDisco(f) == "B");
    f.nome = "Jogo (USA) (Disc 10)"; CHECK(numeroDoDisco(f) == "10");
    f.nome = "Jogo (Disc Jockey) (USA)"; CHECK(numeroDoDisco(f).empty()); CHECK(legendaItem(f) == "no leitor");
    f.nome = "Sonic Jam (USA)"; CHECK(numeroDoDisco(f).empty()); CHECK(legendaItem(f) == "no leitor");
    f.nome = ""; CHECK(numeroDoDisco(f).empty()); CHECK(legendaItem(f) == "no leitor");
    f.nome = "Policenauts: Pilot Disk (Japan)"; CHECK(pastaSaves(f) == "Policenauts_ Pilot Disk (Japan)");
    f.nome = "Jogo Teste."; CHECK(pastaSaves(f) == "Jogo Teste");
    f.nome = ""; f.codigo = "SLUS-00594"; CHECK(pastaSaves(f) == "SLUS-00594");
    f.codigo = ""; f.volume = "NEOGEO"; CHECK(pastaSaves(f) == "NEOGEO 1a2b3c4d");
    f.volume = ""; CHECK(pastaSaves(f) == "disco 1a2b3c4d");
    f.nome = "a"; for (int k = 0; k < 150; k++) f.nome += "ç";   // 301 bytes: o corte cai no meio de um ç
    std::string p = pastaSaves(f); CHECK(p.size() == 119 && (unsigned char)p.back() == 0xA7);
    // o volume e o codigo vem crus do cabecalho do disco: cada byte que nao forma UTF-8 valido vira "_" (o mkdir no
    // exFAT recusa o nome com ele); o UTF-8 de verdade fica como esta
    f.nome = ""; f.volume = "JOGO\xE9X"; CHECK(pastaSaves(f) == "JOGO_X 1a2b3c4d");   // Latin-1
    f.volume = "A\x80" "B\xC0\xAF" "C\xED\xA0\x80" "D\xF5\x80" "E\xF0\x9F\x8E";   // solto, longo demais, metade de um par, fora do Unicode, cortado
    CHECK(pastaSaves(f) == "A_B__C___D__E___ 1a2b3c4d");
    f.volume = "Pok\xC3\xA9mon \xE2\x80\x94 \xF0\x9F\x8E\xAE"; CHECK(pastaSaves(f) == "Pok\xC3\xA9mon \xE2\x80\x94 \xF0\x9F\x8E\xAE 1a2b3c4d");
    f.volume = ""; f.codigo = "T-\xFF" "1"; CHECK(pastaSaves(f) == "T-_1");
    f.codigo = "";
    // avaliar
    auto tudo = [](const std::string &) { return true; };
    auto semGpgx = [](const std::string &n) { return n != "genesis_plus_gx"; };
    Info j; j.console = "psx"; j.marca = "1a2b3c4d";
    Aviso a = avaliar(j, tudo, ""); CHECK(a.jogavel && a.texto == "Disco de PlayStation no leitor" && a.ms == 4000);
    j.nome = "Final Fantasy VII (USA) (Disc 1)"; CHECK(avaliar(j, tudo, "").texto == "Disco 1 de Final Fantasy VII no leitor");
    j.nome = "Sister Princess 2 - Premium Fan Disc (Japan) (Disc B)";
    CHECK(avaliar(j, tudo, "").texto == "Disco B de Sister Princess 2 - Premium Fan Disc no leitor");
    j.nome = "Crash Bandicoot (USA)"; CHECK(avaliar(j, tudo, "").texto == "Crash Bandicoot no leitor");   // um disco so
    Info s; s.console = "segacd";   // 32 bits: o PicoDrive joga o arquivo, mas nao tem leitor
    a = avaliar(s, semGpgx, "");
    CHECK(!a.jogavel && a.texto == "Disco de Sega CD por enquanto só por arquivo: copie o jogo para o ScrapCade." && a.ms == 6000);
    Info sat2; sat2.console = "saturn";   // 32 bits: o Saturn nem existe
    a = avaliar(sat2, [](const std::string &n) { return n != "mednafen_saturn"; }, " só roda no ScrapCade OS de 64 bits.");
    CHECK(!a.jogavel && a.texto == "Disco de Sega Saturn só roda no ScrapCade OS de 64 bits.");
    Info d; d.console = "dreamcast";
    CHECK(avaliar(d, tudo, "").texto == "Disco de Dreamcast por enquanto só por arquivo: copie o jogo para o ScrapCade.");
    if (!PS2_PELO_LEITOR) { Info p2; p2.console = "ps2"; CHECK(!avaliar(p2, tudo, "").jogavel); }
    Info m; m.problema = "musica"; CHECK(avaliar(m, tudo, "").texto == "CD de música no leitor: o ScrapCade não toca CDs de música.");
    m.problema = "filme"; CHECK(avaliar(m, tudo, "").texto == "DVD de filme no leitor: o ScrapCade não toca filmes.");
    m.problema = "ilegivel";
    CHECK(avaliar(m, tudo, "").texto == "Não deu para ler esse disco. O leitor do PC não lê GameCube, Wii, Xbox nem Dreamcast: copie esses jogos como arquivo.");
    m.problema = "desconhecido"; a = avaliar(m, tudo, ""); CHECK(!a.jogavel && a.texto == "Esse disco não é um jogo que o ScrapCade conhece.");
    return falhas != 0;
}
