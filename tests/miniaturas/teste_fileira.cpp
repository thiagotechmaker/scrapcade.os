// Regras da fileira de consoles: selecao, o que abre ao ligar, textos, forma e cor de cada item, posicoes e angulos.
#include "teste.h"
#include "fileira.h"
#include <cmath>
static bool perto(float a, float b) { return std::fabs(a - b) < 1e-4f; }
int main() {
    using V = std::vector<std::string>;
    // manter_selecao: um item aparece ou some com a fileira na tela
    CHECK(Fileira::manterSelecao({"", "*fav", "nes", "snes"}, {"", "nes", "snes"}, "*fav") == 0);
    CHECK(Fileira::manterSelecao({"", "*fav", "nes", "snes"}, {"", "nes", "snes"}, "snes") == 2);
    CHECK(Fileira::manterSelecao({"", "nes", "snes"}, {"", "*rec", "*fav", "nes", "snes"}, "nes") == 3);
    CHECK(Fileira::manterSelecao({"", "nes", "snes"}, {"", "nes"}, "snes") == 1);
    CHECK(Fileira::manterSelecao({"", "nes"}, {""}, "nes") == 0);
    CHECK(Fileira::manterSelecao(V{}, {"", "nes"}, "psx") == 0);
    // pular
    CHECK(Fileira::pular(3, -5, 17) == 15); CHECK(Fileira::pular(15, 5, 17) == 3);
    CHECK(Fileira::pular(0, 5, 3) == 2);    CHECK(Fileira::pular(0, -1, 1) == 0);
    // inicial e jogoInicial
    CHECK(Fileira::inicial({"", "nes", "snes"}, "snes/Corrida.sfc") == 2);
    CHECK(Fileira::inicial({"", "nes", "snes"}, "") == 0);
    CHECK(Fileira::inicial({"", "nes", "snes"}, "psx/Disco.cue") == 0);
    CHECK(Fileira::jogoInicial({"nes/a", "nes/b", "nes/c"}, "nes/c", "nes/b") == 2);
    CHECK(Fileira::jogoInicial({"nes/a", "nes/b", "nes/c"}, "", "nes/b") == 1);
    CHECK(Fileira::jogoInicial({"nes/a", "nes/b", "nes/c"}, "psx/z", "snes/q") == 0);
    CHECK(Fileira::jogoInicial({}, "", "") == 0);
    // ao_abrir: volta de um jogo e reinicio do menu
    auto a = Fileira::aoAbrir(false, true, "snes", {"", "snes"}); CHECK(!a.fileira && a.lista == "");
    a = Fileira::aoAbrir(true, true, "snes", {"", "snes"});       CHECK(!a.fileira && a.lista == "snes");
    a = Fileira::aoAbrir(true, true, "*col:Velha", {"", "snes"}); CHECK(!a.fileira && a.lista == "");
    a = Fileira::aoAbrir(true, true, "", {"", "snes"});           CHECK(!a.fileira && a.lista == "");
    a = Fileira::aoAbrir(true, false, "", {"", "snes"});          CHECK(a.fileira);
    a = Fileira::aoAbrir(false, false, "", {"", "snes"});         CHECK(!a.fileira && a.lista == "");
    // contagem, consoles, forma, cor
    CHECK(Fileira::contagem(0) == "nenhum jogo ainda"); CHECK(Fileira::contagem(1) == "1 jogo"); CHECK(Fileira::contagem(14) == "14 jogos");
    CHECK(Fileira::consoles({"", "*rec", "*fav", "*col:RPG", "nes", "snes"}) == 2);
    CHECK(Fileira::forma("") == Forma::Todos);      CHECK(Fileira::forma("*rec") == Forma::Continuar);
    CHECK(Fileira::forma("*fav") == Forma::Favoritos); CHECK(Fileira::forma("*top") == Forma::MaisJogados);
    CHECK(Fileira::forma("*col:RPG") == Forma::Colecao); CHECK(Fileira::forma("snes") == Forma::Snes);
    CHECK(Fileira::forma("sega32x") == Forma::Cartucho); CHECK(Fileira::forma("nao-existe") == Forma::Cartucho);
    CHECK(Fileira::cor("") == 0xFF2B68C8);   CHECK(Fileira::cor("*rec") == 0xFF2EE6A6); CHECK(Fileira::cor("*fav") == 0xFFFFC83D);
    CHECK(Fileira::cor("*top") == 0xFFF0782A); CHECK(Fileira::cor("*col:x") == 0xFF8A8F98); CHECK(Fileira::cor("nes") == 0xFFC93636);
    CHECK(Fileira::cor("nao-existe") == 0xFF8A8F98);
    // gira: o do meio gira sozinho so no medio e no forte, e so com video acelerado (sem aceleracao, cada quadro
    // da tela inteira sai do processador e o giro ocupava todos os nucleos)
    CHECK(!Fileira::gira(0, true)); CHECK(Fileira::gira(1, true)); CHECK(Fileira::gira(2, true));
    CHECK(!Fileira::gira(0, false)); CHECK(!Fileira::gira(1, false)); CHECK(!Fileira::gira(2, false));
    // superamostra: o 2x2 vale para a fileira inteira, pelo tamanho do item do meio, so enquanto o do meio cabe em
    // 1024 amostras de lado (1080p: 506 px); passando disso, e no tema 8 bits, 1. Nenhum item custa mais que o do meio
    // em 1080p (em 1440p e nos lados em 4K custava ate 1,8 vez), e o deslize nao troca de suavizacao no caminho
    CHECK(Fileira::superamostra(506, false) == 2);    // 1080p
    CHECK(Fileira::superamostra(375, false) == 2);    // 1280x800
    CHECK(Fileira::superamostra(675, false) == 1);    // 1440p
    CHECK(Fileira::superamostra(1012, false) == 1);   // 4K
    CHECK(Fileira::superamostra(506, true) == 1);     // 8 bits
    {
        bool limitado = true;
        for (int S = 1; S <= 2000; S++) limitado = limitado && S * Fileira::superamostra(S, false) <= std::max(1024, S);
        CHECK(limitado);
    }
    // posicoes e angulos
    CHECK(perto(Fileira::escala(0), 1)); CHECK(perto(Fileira::escala(-3), 0.62f)); CHECK(perto(Fileira::brilho(1), 0.88f));
    CHECK(perto(Fileira::deslocX(1, 100, 1000), 91)); CHECK(perto(Fileira::deslocX(2, 100, 1000), 161));
    CHECK(perto(Fileira::deslocX(-1, 100, 1000), -91));
    CHECK(perto(Fileira::yaw(1, 0, false), -0.5f)); CHECK(perto(Fileira::yaw(-1, 0, false), 0.5f));
    CHECK(perto(Fileira::yaw(2, 5, true), -0.5f));  CHECK(perto(Fileira::yaw(0, 0, true), 0.6f));
    CHECK(perto(Fileira::yaw(0, 2, true), 2.0f));   CHECK(perto(Fileira::yaw(0, 2, false), 0.6f));
    CHECK(perto(Fileira::yaw(0.5f, 0, false), 0.05f));
    // disco: o item *disco:<console> na frente da fileira
    using V = std::vector<std::string>;
    CHECK(Fileira::ehDisco("*disco:psx")); CHECK(!Fileira::ehDisco("")); CHECK(!Fileira::ehDisco("psx"));
    CHECK(Fileira::consoleDoDisco("*disco:segacd") == "segacd");
    CHECK(Fileira::comDisco({"", "nes"}, "*disco:psx") == V({"*disco:psx", "", "nes"}));
    CHECK(Fileira::comDisco({"*disco:psx", "", "nes"}, "") == V({"", "nes"}));
    CHECK(Fileira::comDisco({"*disco:psx", "", "nes"}, "*disco:saturn") == V({"*disco:saturn", "", "nes"}));
    CHECK(Fileira::forma("*disco:psx") == Forma::Disco); CHECK(Fileira::cor("*disco:psx") == 0xFF7D8494);
    CHECK(Fileira::cor("*disco:saturn") == 0xFF3A3F8F); CHECK(Fileira::consoles({"*disco:psx", "", "nes"}) == 1);
    CHECK(Fileira::manterSelecao({"*disco:psx", "", "nes"}, {"", "nes"}, "*disco:psx") == 0);
    CHECK(Fileira::manterSelecao({"", "nes"}, {"*disco:psx", "", "nes"}, "nes") == 2);
    // Tela inicial com o Disco na frente: sem ultimo jogo (ou com o console dele fora da fileira) e Todos, nao o 0
    CHECK(Fileira::inicial({"*disco:psx", "", "nes"}, "") == 1);
    CHECK(Fileira::inicial({"*disco:psx", "", "nes"}, "snes/Corrida.sfc") == 1);
    CHECK(Fileira::inicial({"*disco:psx", "", "nes"}, "nes/Aventura.nes") == 2);
    a = Fileira::aoAbrir(true, true, "*disco:psx", {"", "snes"});  CHECK(a.fileira && a.lista == "" && a.disco);
    a = Fileira::aoAbrir(false, true, "*disco:psx", {"", "snes"}); CHECK(!a.fileira && a.lista == "" && a.disco);
    a = Fileira::aoAbrir(true, true, "snes", {"", "snes"});        CHECK(!a.disco);
    using Fileira::IrDisco;
    CHECK(Fileira::irParaDisco(true, false, true, false) == IrDisco::Agora);
    CHECK(Fileira::irParaDisco(false, true, true, false) == IrDisco::Agora);    // voltou de um jogo do disco
    CHECK(Fileira::irParaDisco(true, false, false, true) == IrDisco::Depois);   // tela de perfis do boot
    CHECK(Fileira::irParaDisco(true, false, false, false) == IrDisco::Nao);     // painel aberto pela pessoa
    CHECK(Fileira::irParaDisco(false, false, true, true) == IrDisco::Nao);      // o mesmo disco de antes
    return falhas != 0;
}
