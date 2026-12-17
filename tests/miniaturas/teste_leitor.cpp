// Vigia do leitor de disco: os leitores no /sys (uma pasta falsa) e quando ler o disco, sem leitor.
#include "teste.h"
#include "leitor.h"
#include <filesystem>
#include <fstream>
#include <unistd.h>
namespace fs = std::filesystem;
int main() {
    fs::path t = fs::temp_directory_path() / ("leitor-" + std::to_string(getpid()));
    for (const char *p : {"block/sr0/device/scsi_generic/sg1", "block/sr1/device/scsi_generic/sg3", "block/sr10/device/scsi_generic/sg12",
                          "block/sda/device/scsi_generic/sg0", "block/sr2/device"})
        fs::create_directories(t / p);
    auto u = Leitor::unidades(t.string());
    CHECK(u.size() == 4);
    if (u.size() == 4) {
        CHECK(u[0].bloco == "/dev/sr0" && u[0].sg == "/dev/sg1");  CHECK(u[1].bloco == "/dev/sr1" && u[1].sg == "/dev/sg3");
        CHECK(u[2].bloco == "/dev/sr2" && u[2].sg.empty());        CHECK(u[3].bloco == "/dev/sr10" && u[3].sg == "/dev/sg12");
    }
    CHECK(Leitor::unidades((t / "nao-existe").string()).empty());
    fs::remove_all(t);
    int lidas = 0;
    auto ok = [&](Disco::Info &i) { lidas++; i.console = "psx"; i.marca = "aaaa0001"; return true; };
    auto falha = [&](Disco::Info &) { lidas++; return false; };
    Leitor::Vigia v;
    CHECK(v.passo("", ok));                                            // o primeiro passo sempre avisa o menu
    CHECK(!v.passo("", ok)); CHECK(lidas == 0);                        // leitor vazio: nada lido
    CHECK(v.passo("/dev/sr0", ok)); CHECK(lidas == 1); CHECK(v.temDisco() && v.info.console == "psx");
    CHECK(!v.passo("/dev/sr0", ok)); CHECK(lidas == 1);                // o mesmo disco: nao le de novo
    CHECK(v.passo("", ok)); CHECK(!v.temDisco());                      // tirou o disco
    CHECK(!v.passo("/dev/sr0", falha)); CHECK(!v.passo("/dev/sr0", falha));   // leitor acordando
    CHECK(v.passo("/dev/sr0", ok)); CHECK(v.temDisco());
    CHECK(v.passo("/dev/sr1", ok)); CHECK(v.bloco == "/dev/sr1");      // o disco foi para o outro leitor
    CHECK(v.passo("", ok));
    CHECK(!v.passo("/dev/sr0", falha)); CHECK(!v.passo("", ok)); CHECK(!v.temDisco());   // tirado no meio da leitura: o menu nem soube
    Leitor::Vigia w;                                                   // o menu abriu com o disco ainda acordando
    CHECK(w.passo("/dev/sr0", falha)); CHECK(!w.temDisco());           // o primeiro passo avisa: "lendo"
    CHECK(w.passo("", ok)); CHECK(!w.temDisco() && w.bloco.empty());   // tirado antes de ler: o menu sabia, e fica sabendo que saiu
    CHECK(!w.passo("", ok));
    Leitor::Vigia r; r.passo("", ok); lidas = 0;                       // disco riscado
    CHECK(!r.passo("/dev/sr0", falha)); CHECK(!r.passo("/dev/sr0", falha)); CHECK(r.passo("/dev/sr0", falha));
    CHECK(r.temDisco() && r.info.problema == "ilegivel" && r.info.marca == "ilegivel" && r.info.console.empty());
    CHECK(!r.passo("/dev/sr0", falha)); CHECK(lidas == 3);             // e nao le mais
    // o disco lido, guardado num arquivo: o menu que abre na volta de um jogo pega o resultado sem ler setores
    const std::string arq = (fs::temp_directory_path() / ("lido-" + std::to_string(getpid()))).string();
    Disco::Info d; d.console = "psx"; d.codigo = "SLUS-00594"; d.nome = "Jogo: \"x\"\n12:3 (USA)"; d.volume = "V\xE9"; d.marca = "1a2b3c4d";
    Leitor::guardar(arq, "/dev/sr0", d);
    Disco::Info l;
    CHECK(Leitor::lembrar(arq, "/dev/sr0", "1a2b3c4d", l));
    CHECK(l.console == "psx" && l.codigo == d.codigo && l.nome == d.nome && l.volume == d.volume && l.marca == d.marca &&
          l.titulo.empty() && l.problema.empty());
    CHECK(!Leitor::lembrar(arq, "/dev/sr1", "1a2b3c4d", l));         // outro leitor
    CHECK(!Leitor::lembrar(arq, "/dev/sr0", "ffff0000", l));         // outro disco: outro indice de faixas
    Leitor::esquecer(arq); CHECK(!Leitor::lembrar(arq, "/dev/sr0", "1a2b3c4d", l));
    { std::ofstream(arq) << "8:/dev/sr0\n8:1a2b3c4d\n3:ps"; } CHECK(!Leitor::lembrar(arq, "/dev/sr0", "1a2b3c4d", l));   // cortado
    // anotar, depois de cada aviso da vigia: guarda o disco lido, ate o ilegivel com indice de faixas; o leitor vazio apaga
    Leitor::Vigia a; a.passo("/dev/sr0", ok); Leitor::anotar(arq, a);
    CHECK(Leitor::lembrar(arq, "/dev/sr0", "aaaa0001", l) && l.console == "psx");
    auto riscado = [&](Disco::Info &i) { i.marca = "bbbb0002"; i.problema = "ilegivel"; return false; };   // o indice leu, os setores nao
    Leitor::Vigia b; b.passo("/dev/sr0", riscado); b.passo("/dev/sr0", riscado); b.passo("/dev/sr0", riscado);
    Leitor::anotar(arq, b);
    CHECK(Leitor::lembrar(arq, "/dev/sr0", "bbbb0002", l) && l.problema == "ilegivel" && l.console.empty());
    Leitor::Vigia c; c.passo("/dev/sr0", falha); c.passo("/dev/sr0", falha); c.passo("/dev/sr0", falha);   // sem indice de faixas
    Leitor::anotar(arq, c);
    CHECK(Leitor::lembrar(arq, "/dev/sr0", "bbbb0002", l));          // nada a guardar: o de antes fica (nunca bate com ele)
    CHECK(!Leitor::lembrar(arq, "/dev/sr0", "ilegivel", l));
    Leitor::Vigia e; e.passo("", ok); Leitor::anotar(arq, e);        // leitor vazio: esquece
    CHECK(!Leitor::lembrar(arq, "/dev/sr0", "bbbb0002", l));
    fs::remove(arq);
    // o fim da vigia (o menu vai sair ou virar o tos-jogar): depois de parar, nem guarda resultado nem avisa o menu
    int avisos = 0;
    Leitor::Estado st; st.bloco = "/dev/sr0";
    CHECK(Leitor::entregar(st, [&] { avisos++; })); CHECK(avisos == 1);
    Leitor::Estado x; CHECK(Leitor::novidade(x) && x.bloco == "/dev/sr0"); CHECK(!Leitor::novidade(x));
    CHECK(!Leitor::parou()); Leitor::parar(); CHECK(Leitor::parou());
    CHECK(!Leitor::entregar(st, [&] { avisos++; })); CHECK(avisos == 1); CHECK(!Leitor::novidade(x));
    return falhas != 0;
}
