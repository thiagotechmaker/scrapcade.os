// Aparelho em que o menu roda: PC ou ARM, modelo, processador, nota de desempenho, consoles pesados e os que nao
// existem nesta versao. Le os exemplos de tests/dados/aparelho (o rodar.sh roda da raiz do repositorio).
#include "teste.h"
#include "aparelho.h"
#include <cmath>
#include <string>
using namespace Aparelho;
static const std::string D = "tests/dados/aparelho/";
static bool perto(double a, double b) { return std::fabs(a - b) < 1e-9; }
int main() {
    // ler_pi5: o modelo pela arvore de dispositivos, o processador pela tabela de partes
    Info p5 = ler(D + "pi5");
    CHECK(p5.arm);
    CHECK(p5.bits32 == (sizeof(void *) == 4));
    CHECK(p5.modelo == "Raspberry Pi 5 Model B");
    CHECK(p5.processador == "Cortex-A76");
    CHECK(p5.nucleos == 4);
    CHECK(perto(p5.ghz, 2.4));
    CHECK(p5.parte == 0xd0b);
    // ler_pi4
    Info p4 = ler(D + "pi4");
    CHECK(p4.arm && p4.modelo == "Raspberry Pi 4 Model B" && p4.processador == "Cortex-A72");
    CHECK(p4.nucleos == 4 && perto(p4.ghz, 1.8));
    // ler_arm_desconhecido: placa que nao e Raspberry, com um nucleo da tabela
    Info ad = ler(D + "arm-desconhecido");
    CHECK(ad.arm && ad.parte == 0xd03 && ad.processador == "Cortex-A53" && ad.modelo == "Placa de teste");
    // dois tipos de nucleo na mesma placa: vale o maior "CPU part"
    Info dt = ler(D + "arm-dois-tipos");
    CHECK(dt.arm && dt.parte == 0xd0b && dt.processador == "Cortex-A76" && dt.nucleos == 8);
    // parte fora da tabela
    CHECK(nomeDaParte(0xd99) == "ARM");
    // ler_pc
    Info pc = ler(D + "pc");
    CHECK(!pc.arm && pc.processador == "Processador de Teste 3000" && pc.nucleos == 4 && perto(pc.ghz, 3.3));
    CHECK(pc.modelo.empty() && pc.parte == 0);
    // PC sem cpufreq (como na maquina virtual): o maior "cpu MHz", como o menu fazia antes
    Info vm = ler(D + "pc-sem-cpufreq");
    CHECK(!vm.arm && vm.nucleos == 2 && perto(vm.ghz, 1.6));
    // modelo_sem_rev
    const char bruto[] = "Raspberry Pi 5 Model B Rev 1.0\0";
    CHECK(limparModelo(std::string(bruto, sizeof bruto - 1)) == "Raspberry Pi 5 Model B");
    // notas no ARM: Medio da Cortex-A76 em diante; video pelo processador baixa um nivel
    CHECK(nota(p5, false, nullptr) == 1);
    CHECK(nota(p4, false, nullptr) == 0);
    CHECK(nota(p5, true, nullptr) == 0);
    CHECK(nota(ad, false, nullptr) == 0);
    CHECK(nota(dt, false, nullptr) == 1);
    // nota_pc_igual: nucleos vezes GHz, menos de 5 Fraco, menos de 14 Medio
    std::string conta;
    Info a; a.nucleos = 4; a.ghz = 3.3;
    CHECK(nota(a, false, &conta) == 1);
    CHECK(conta == "4 núcleos de 3.3 GHz");
    Info b; b.nucleos = 8; b.ghz = 3.6;
    CHECK(nota(b, false, nullptr) == 2);
    CHECK(nota(b, true, &conta) == 1);
    CHECK(conta == "8 núcleos de 3.6 GHz, vídeo sem aceleração");
    Info c; c.nucleos = 2; c.ghz = 1.6;
    CHECK(nota(c, false, nullptr) == 0);
    CHECK(nota(vm, false, nullptr) == 0);
    // pesado_pi5 (nota 1)
    for (const char *s : {"n64", "psp", "dreamcast", "snes"}) CHECK(!pesado(p5, 1, s));
    for (const char *s : {"ps2", "gamecube", "wii", "3ds", "saturn"}) CHECK(pesado(p5, 1, s));
    // pesado_pi4 (nota 0)
    for (const char *s : {"n64", "dreamcast", "psp", "saturn", "ps2"}) CHECK(pesado(p4, 0, s));
    for (const char *s : {"snes", "psx"}) CHECK(!pesado(p4, 0, s));
    CHECK(!pesado(p5, 2, "ps2"));
    // pesado_pc_igual: os oito de antes, so no Fraco
    for (const char *s : {"ps2", "gamecube", "wii", "3ds", "xbox", "saturn", "dreamcast", "psp"}) {
        CHECK(pesado(pc, 0, s));
        CHECK(!pesado(pc, 1, s));
    }
    CHECK(!pesado(pc, 0, "n64") && !pesado(pc, 0, "snes"));
    // fora_arm
    CHECK(fora(p5, "ps3") && fora(p5, "xbox"));
    CHECK(!fora(p5, "psx") && !fora(p5, "n64"));
    // fora no PC: no de 64 bits nenhum; no de 32, os que so a receita de 64 bits leva
    Info pc64 = pc; pc64.bits32 = false;
    for (const char *s : {"ps3", "xbox", "ps2", "saturn"}) CHECK(!fora(pc64, s));
    Info pc32 = pc; pc32.bits32 = true;
    for (const char *s : {"dreamcast", "saturn", "ps2", "gamecube", "wii", "psp", "nds", "3ds", "xbox", "ps3"})
        CHECK(fora(pc32, s));
    for (const char *s : {"psx", "n64", "snes", "segacd"}) CHECK(!fora(pc32, s));
    // fora_texto: o fim da frase, depois de "O PlayStation 3"
    CHECK(foraTexto(p5) == " só roda no ScrapCade OS para PC de 64 bits.");
    CHECK(foraTexto(pc32) == " só roda no ScrapCade OS de 64 bits.");
    // instalar_suspender
    CHECK(!podeInstalar(p5) && !podeSuspender(p5));
    CHECK(podeInstalar(pc) && podeSuspender(pc));
    // os textos que falam desta maquina
    CHECK(std::string(texto(p5, "este PC", "este aparelho")) == "este aparelho");
    CHECK(std::string(texto(pc, "este PC", "este aparelho")) == "este PC");
    // escolherModo: o maior em area entre os de ate 1920x1080; no empate, o mais perto de 60 Hz; -1: fica no do monitor
    // tv_4k
    CHECK(escolherModo({{3840, 2160, 60}, {1920, 1080, 60}, {1920, 1080, 50}, {1280, 720, 60}}) == 1);
    // monitor_sxga
    CHECK(escolherModo({{1280, 1024, 60}, {1024, 768, 60}}) == 0);
    // hz_proximo
    CHECK(escolherModo({{1920, 1080, 59.94}, {1920, 1080, 60}, {1920, 1080, 30}}) == 1);
    // so_4k
    CHECK(escolherModo({{3840, 2160, 60}}) == -1);
    // sem modos (o SDL nao contou nenhum): fica no do monitor
    CHECK(escolherModo({}) == -1);
    return falhas != 0;
}
