// Vigia do leitor de disco: os leitores no /sys (uma pasta falsa) e quando ler o disco, sem leitor.
#include "teste.h"
#include "leitor.h"
#include <filesystem>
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
    Leitor::Vigia r; r.passo("", ok); lidas = 0;                       // disco riscado
    CHECK(!r.passo("/dev/sr0", falha)); CHECK(!r.passo("/dev/sr0", falha)); CHECK(r.passo("/dev/sr0", falha));
    CHECK(r.temDisco() && r.info.problema == "ilegivel" && r.info.marca == "ilegivel" && r.info.console.empty());
    CHECK(!r.passo("/dev/sr0", falha)); CHECK(lidas == 3);             // e nao le mais
    return falhas != 0;
}
