// A forma da miniatura de cada sistema do catalogo (a fileira de consoles desenha essa forma na cor do sistema).
#include "teste.h"
#include "catalogo.h"
#include <map>
int main() {
    using F = Forma;
    const std::map<std::string, F> esperado = {
        {"nes", F::Nes}, {"snes", F::Snes}, {"n64", F::N64}, {"gb", F::GameBoy}, {"gbc", F::GameBoy}, {"gba", F::Gba},
        {"megadrive", F::MegaDrive}, {"psx", F::Psx}, {"ps2", F::Ps2}, {"gamecube", F::GameCube}, {"arcade", F::Fliperama},
        {"neogeo", F::NeoGeo},
        {"mastersystem", F::Cartucho}, {"sg1000", F::Cartucho}, {"sega32x", F::Cartucho}, {"pcengine", F::Cartucho},
        {"atari2600", F::Cartucho}, {"atari5200", F::Cartucho}, {"atari7800", F::Cartucho}, {"jaguar", F::Cartucho},
        {"colecovision", F::Cartucho}, {"intellivision", F::Cartucho}, {"odyssey2", F::Cartucho}, {"vectrex", F::Cartucho},
        {"virtualboy", F::Cartucho},
        {"segacd", F::Disco}, {"saturn", F::Disco}, {"dreamcast", F::Disco}, {"3do", F::Disco}, {"neogeocd", F::Disco},
        {"ps3", F::Disco}, {"xbox", F::Disco}, {"wii", F::Disco},
        {"gamegear", F::PortatilDeitado}, {"lynx", F::PortatilDeitado}, {"ngp", F::PortatilDeitado},
        {"wswan", F::PortatilDeitado}, {"psp", F::PortatilDeitado},
        {"nds", F::Dobravel}, {"3ds", F::Dobravel},
        {"dos", F::Computador}, {"msx", F::Computador}, {"c64", F::Computador}, {"amiga", F::Computador}, {"atarist", F::Computador},
        {"scummvm", F::CaixaPc}, {"easyrpg", F::CaixaPc}, {"doom", F::CaixaPc}, {"quake", F::CaixaPc},
        {"cavestory", F::CaixaPc}, {"halflife", F::CaixaPc}, {"ports", F::CaixaPc},
    };
    CHECK(SYSTEMS.size() == 52 && esperado.size() == 52);
    for (auto &s : SYSTEMS) {
        auto it = esperado.find(s.id);
        CHECK(it != esperado.end() && s.forma == it->second);
    }
    Sys novo{"novo", "", "Novo", "X", 0xFF000000, {".x"}};
    CHECK(novo.forma == F::Cartucho);
    return falhas != 0;
}
