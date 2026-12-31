// ScrapCade - o menu do ScrapCade OS (conversao do ScrapCade do iChroma para C++/SDL2); versao no arquivo VERSION
//
// Modo jogo do ScrapCade: carrossel de capas com perspectiva e reflexo, filtros LB/RB (Todos, Favoritos,
// Mais jogados e cada console), barra de cima com logo do console, emulador, filtro, hora, data e IP,
// faixa com o nome do jogo e barra de botoes. Mesmas medidas e cores do iChroma (Carousel.java,
// CarouselGL.java, Theme.java, Home.java, HintBar.java).
//
// Jogos: ROMS_DIR/<console>/ (padrao /userdata/roms). Capas: <console>/images/<jogo>.png ou .jpg.
// Fundo do jogo: <console>/images/<jogo>-fundo.png. Licenca: GPLv3.
//
// Fase B: dados dos jogos pelo CRC (meta.h), capas e fundos baixados do acervo libretro (capas.h) e
// organizacao automatica da pasta "Jogos novos" (organizar.h), tudo numa thread de fundo.
#include "gfx.h"
#include "catalogo.h"
#include "fileira.h"
#include "miniaturas.h"
#include "meta.h"
#include "disco.h"
#include "aparelho.h"
#include "leitor.h"
#include "capas.h"
#include "cache.h"
#include "organizar.h"
#include "envio.h"
#include "bios.h"
#include "usb.h"
#include "rede.h"
#include "pixel_fonte.h"

#include <algorithm>
#include <arpa/inet.h>
#include <csignal>
#include <ctime>
#include <dirent.h>
#include <fstream>
#include <ifaddrs.h>
#include <map>
#include <memory>
#include <netinet/in.h>
#include <sstream>
#include <strings.h>
#include <sys/stat.h>
#include <mutex>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <sys/reboot.h>
#include <unistd.h>
#include <functional>
#include <thread>
#include <tuple>
#include <atomic>
#include <cmath>
#include <SDL_mixer.h>


// ------------------------------------------------------------------ preferencias (favoritos, jogados, tema)

static std::map<std::string, std::string> prefs;

static void loadPrefs() {
    std::ifstream f(CONF_FILE);
    std::string l;
    while (std::getline(f, l)) {
        size_t p = l.find('=');
        if (p != std::string::npos) prefs[l.substr(0, p)] = l.substr(p + 1);
    }
}

static void savePrefs() {
    mkdirs(CONF_FILE.substr(0, CONF_FILE.rfind('/')));
    std::string tmp = CONF_FILE + ".tmp";
    {
        std::ofstream f(tmp);
        for (auto &kv : prefs) f << kv.first << "=" << kv.second << "\n";
    }
    rename(tmp.c_str(), CONF_FILE.c_str());
}

// perfis de jogador (definidos mais abaixo, na secao "perfis de jogador")
struct Perfil { std::string id, nome, hash; int avatar; };
extern std::vector<Perfil> perfis;
extern int perfilAtual;
static void drawAvatar(const Perfil *p, int av, float x, float y, float s);
static std::string emuNome(const Sys *s, const std::string &core = "");
static bool servico(const std::string &nome, const char *padrao);
static void redraw();
static void ligarSSH();
// Consoles com mais de um emulador: o primeiro e o padrao
struct Nucleo { const char *so, *nome; };
static std::vector<Nucleo> nucleos(const std::string &id) {
    // o primeiro instalado e o padrao; a imagem de 32 bits (PCs antigos) so leva os mais leves
    if (id == "snes")
        return {{"snes9x", "Snes9x"}, {"bsnes", "bsnes (mais preciso, mais pesado)"}, {"snes9x2010", "Snes9x 2010 (mais leve)"}};
    if (id == "nes") return {{"mesen", "Mesen"}, {"fceumm", "FCEUmm (mais leve)"}};
    if (id == "megadrive") return {{"genesis_plus_gx", "Genesis Plus GX"}, {"picodrive", "PicoDrive (mais leve)"}};
    if (id == "gba") return {{"mgba", "mGBA"}, {"gpsp", "gpSP (mais leve)"}};
    if (id == "arcade") return {{"fbneo", "FBNeo"}, {"mame2003_plus", "MAME 2003-Plus (romset 0.78)"}};
    if (id == "mastersystem" || id == "segacd" || id == "gamegear" || id == "sg1000")
        return {{"genesis_plus_gx", "Genesis Plus GX"}, {"picodrive", "PicoDrive (mais leve)"}};
    return {};
}

// ------------------------------------------------------------------ bateria (notebooks) e modos de energia
// Le direto do kernel (/sys/class/power_supply e /sys/devices/system/cpu), sem programa extra.

struct Bateria { bool tem = false, carregando = false; int pct = 0; };
static std::string lerSys(const std::string &p) {
    std::ifstream in(p);
    std::string v;
    std::getline(in, v);
    return v;
}
static Bateria lerBateria() {
    Bateria b;
    DIR *d = opendir("/sys/class/power_supply");
    if (!d) return b;
    while (dirent *e = readdir(d)) {
        std::string n = e->d_name, base = "/sys/class/power_supply/" + n;
        if (n[0] == '.' || lerSys(base + "/type") != "Battery") continue;
        std::string c = lerSys(base + "/capacity");
        if (c.empty()) continue;
        b.tem = true;
        b.pct = atoi(c.c_str());
        std::string st = lerSys(base + "/status");
        b.carregando = st == "Charging" || st == "Full";
        break;
    }
    closedir(d);
    return b;
}

static const char *ENERGIA[] = {"Economia", "Moderado", "Máximo"};
static int energia = 1;
static const std::string ENERGIA_FILE = "/userdata/system/configs/energia";

static bool energiaDisponivel() { return isFile("/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor"); }

static void escreverSys(const std::string &p, const std::string &v) {
    FILE *f = fopen(p.c_str(), "w");
    if (f) { fputs(v.c_str(), f); fclose(f); }
}

// Economia: menos frequencia e sem turbo. Moderado: equilibrado. Maximo: frequencia alta o tempo todo.
static void aplicarEnergia(int m) {
    energia = std::max(0, std::min(2, m));
    std::string driver = lerSys("/sys/devices/system/cpu/cpu0/cpufreq/scaling_driver");
    bool pstate = driver == "intel_pstate" || driver == "amd-pstate-epp";
    std::string disp = lerSys("/sys/devices/system/cpu/cpu0/cpufreq/scaling_available_governors");
    std::string gov;
    if (pstate) gov = energia == 2 ? "performance" : "powersave";   // nesses drivers o EPP faz o ajuste fino
    else if (energia == 0) gov = "powersave";
    else if (energia == 2) gov = "performance";
    else gov = disp.find("schedutil") != std::string::npos ? "schedutil" : "ondemand";
    static const char *EPP[] = {"power", "balance_performance", "performance"};
    DIR *d = opendir("/sys/devices/system/cpu");
    while (d) {
        dirent *e = readdir(d);
        if (!e) break;
        std::string n = e->d_name;
        if (n.compare(0, 3, "cpu") != 0 || !isdigit((unsigned char)n[3 < n.size() ? 3 : 0])) continue;
        std::string c = "/sys/devices/system/cpu/" + n + "/cpufreq/";
        escreverSys(c + "scaling_governor", gov);
        if (pstate) escreverSys(c + "energy_performance_preference", EPP[energia]);
    }
    if (d) closedir(d);
    escreverSys("/sys/devices/system/cpu/intel_pstate/no_turbo", energia == 0 ? "1" : "0");
    escreverSys("/sys/devices/system/cpu/cpufreq/boost", energia == 0 ? "0" : "1");
    mkdirs("/userdata/system/configs");
    std::ofstream(ENERGIA_FILE) << energia << "\n";
}

static bool isFav(const Game &g) { return prefs.count("fav|" + g.key()) > 0; }
static long quando(const Game &g) {   // ultima vez que o jogo foi aberto (para o "Continuar jogando")
    auto it = prefs.find("quando|" + g.key());
    return it == prefs.end() ? 0 : atol(it->second.c_str());
}
static int plays(const Game &g) {
    auto it = prefs.find("plays|" + g.key());
    return it == prefs.end() ? 0 : atoi(it->second.c_str());
}

// ------------------------------------------------------------------ temas (Theme.java)

// Temas proprios, desenhados aqui (sem imagem de marca): os ultimos tres lembram epocas dos videogames
enum { CARBONO, NEON, ARCADE, CLARO, AURORA, PIXEL, PORTATIL, OCEANO, NTEMAS };
static const char *THEME_NAMES[NTEMAS] = {"Carbono", "Neon", "Arcade", "Claro", "Aurora", "8 bits", "Portátil", "Oceano"};
static int theme = AURORA;

// Temas do usuario: cada pasta em SCRAP-DADOS/themes/<pasta> vira um tema a mais na lista.
//   fundo.png / fundo.jpg  imagem de fundo (preenche a tela)
//   tema.txt               nome=Meu tema | base=Aurora (cartoes e cores de um tema pronto) | destaque=#32E6A8
//   avatares/*.png         avatares a mais para escolher ao criar um perfil (tambem em themes/avatares)
// As imagens ficam so no aparelho de quem colocou: o ScrapCade nao traz nenhuma.
static const std::string THEMES_DIR = "/userdata/themes";
struct TemaUser { std::string pasta, nome, fundo; int base; uint32_t destaque; bool temDestaque; };
static std::vector<TemaUser> temasUser;
static int temaUser = -1;                       // -1: tema pronto; senao, indice em temasUser
static std::vector<std::string> avatarExtras;   // caminhos das imagens de avatar do usuario

static uint32_t corHex(std::string h, bool &ok) {
    if (!h.empty() && h[0] == '#') h = h.substr(1);
    ok = h.size() == 6 && strspn(h.c_str(), "0123456789abcdefABCDEF") == 6;
    return ok ? 0xFF000000u | uint32_t(strtoul(h.c_str(), nullptr, 16)) : 0;
}

static void lerAvatares(const std::string &dir) {
    std::vector<std::string> v;
    if (DIR *d = opendir(dir.c_str())) {
        while (dirent *e = readdir(d)) {
            std::string n = e->d_name;
            if (!n.empty() && n[0] != '.' && (endsWith(n, ".png") || endsWith(n, ".jpg") || endsWith(n, ".jpeg")))
                v.push_back(dir + "/" + n);
        }
        closedir(d);
    }
    std::sort(v.begin(), v.end());
    for (auto &x : v) if (avatarExtras.size() < 24) avatarExtras.push_back(x);
}

// Le a pasta themes de novo (temas colocados com o ScrapCade ligado aparecem sem reiniciar)
static void scanTemas() {
    std::string atual = temaUser >= 0 && temaUser < int(temasUser.size()) ? temasUser[temaUser].pasta : "";
    temasUser.clear();
    avatarExtras.clear();
    mkdirs(THEMES_DIR + "/avatares");
    std::vector<std::string> dirs;
    if (DIR *d = opendir(THEMES_DIR.c_str())) {
        while (dirent *e = readdir(d)) {
            std::string n = e->d_name;
            struct stat st;
            if (!n.empty() && n[0] != '.' && stat((THEMES_DIR + "/" + n).c_str(), &st) == 0 && S_ISDIR(st.st_mode))
                dirs.push_back(n);
        }
        closedir(d);
    }
    std::sort(dirs.begin(), dirs.end());
    for (auto &n : dirs) {
        std::string p = THEMES_DIR + "/" + n;
        if (n == "avatares") { lerAvatares(p); continue; }
        lerAvatares(p + "/avatares");
        TemaUser t{n, n, "", CARBONO, 0, false};
        for (const char *f : {"/fundo.png", "/fundo.jpg", "/fundo.jpeg"})
            if (isFile(p + f)) { t.fundo = p + f; break; }
        std::ifstream in(p + "/tema.txt");
        std::string l;
        while (std::getline(in, l)) {
            if (!l.empty() && l.back() == '\r') l.pop_back();
            size_t q = l.find('=');
            if (q == std::string::npos) continue;
            std::string k = lower(l.substr(0, q)), v = l.substr(q + 1);
            while (!v.empty() && v[0] == ' ') v.erase(0, 1);
            if (k == "nome" && !v.empty()) {
                t.nome = v.substr(0, 24);
            } else if (k == "base") {
                for (int i = 0; i < NTEMAS; i++)
                    if (lower(v) == lower(THEME_NAMES[i])) t.base = i;
            } else if (k == "destaque") {
                t.destaque = corHex(v, t.temDestaque);
            }
        }
        if (!t.fundo.empty() || isFile(p + "/tema.txt")) temasUser.push_back(t);
    }
    temaUser = -1;
    for (size_t i = 0; i < temasUser.size(); i++)
        if (temasUser[i].pasta == atual) temaUser = int(i);
}

static std::string temaNome() { return temaUser >= 0 ? temasUser[temaUser].nome : THEME_NAMES[theme]; }

// Tema salvo no perfil: "theme" = tema pronto (ou a base do tema do usuario), "tema_usuario" = pasta
static void aplicarTemaPrefs() {
    theme = prefs.count("theme") ? std::max(0, std::min(NTEMAS - 1, atoi(prefs["theme"].c_str()))) : AURORA;
    temaUser = -1;
    auto it = prefs.find("tema_usuario");
    if (it == prefs.end() || it->second.empty()) return;
    for (size_t i = 0; i < temasUser.size(); i++)
        if (temasUser[i].pasta == it->second) { temaUser = int(i); theme = temasUser[i].base; }
}

static uint32_t accent(uint32_t col) {
    if (temaUser >= 0 && temasUser[temaUser].temDestaque) return temasUser[temaUser].destaque;
    if (theme == AURORA) return 0xFF32E6A8;
    if (theme == PIXEL) return 0xFFFFD34E;
    if (theme == PORTATIL) return 0xFFB8DC48;
    if (theme == OCEANO) return 0xFF5CE1E6;
    return lighten(col, 0.35f);
}
static uint32_t band(uint32_t col) {
    if (theme == CLARO || theme == AURORA) return col;
    if (theme == NEON) return darken(col, 0.55f);
    if (theme == ARCADE) return blend(col, 0xFFFF3EA5, 0.45f);
    if (theme == PIXEL) return col;
    if (theme == PORTATIL) return blend(col, 0xFF2F5A1F, 0.65f);
    if (theme == OCEANO) return blend(col, 0xFF0A4C6E, 0.45f);
    return darken(col, 0.30f);
}
static uint32_t cardText(uint32_t col) {
    if (theme == CLARO) return darken(col, 0.25f);
    if (theme == NEON) return lighten(col, 0.55f);
    if (theme == PORTATIL) return 0xFFE4F6C8;
    return 0xFFFFFFFF;
}

// ------------------------------------------------------------------ estado da tela

static Gfx G;
static Text T;
static std::unordered_map<std::string, SDL_Texture *> images;   // logos, botoes, fundo
static std::unordered_map<std::string, SDL_Texture *> cards;    // capas prontas por jogo
// fundos por cor/tema, cada um do tamanho da tela: no maximo 6 (o deslize usa 2 por vez), sai o usado ha mais tempo
static Cache::LRU<SDL_Texture *> backs(6, [](SDL_Texture *&t) { SDL_DestroyTexture(t); });

static SDL_Texture *image(const std::string &path) {
    auto it = images.find(path);
    if (it != images.end()) return it->second;
    SDL_Texture *t = IMG_LoadTexture(G.r, path.c_str());
    if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    images[path] = t;
    return t;
}

// "CARREGANDO..." animado (anel de blocos e pontinhos, nas letras de pixel da logo; o mesmo do iChroma).
// data/carregando.png tem os 8 quadros lado a lado (art_src/gera_animacoes.py do repositorio scrapcade-fliperama);
// o quadro vem do relogio.
static void drawCarregando(float cx, float cy, float escala) {
    SDL_Texture *t = image(DATA + "/carregando.png");
    if (!t) return;
    int tw = 0, th = 0;
    SDL_QueryTexture(t, nullptr, nullptr, &tw, &th);
    SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);     // pixel art: sem borrar ao aumentar
    int qw = tw / 8, q = int(SDL_GetTicks() / 100 % 8);
    SDL_Rect src{q * qw, 0, qw, th};
    SDL_Rect dst{int(cx - qw * escala / 2), int(cy - th * escala / 2), int(qw * escala), int(th * escala)};
    SDL_RenderCopy(G.r, t, &src, &dst);
}

static SDL_Texture *whiteLogo(const Sys *s) {
    if (!s || s->logo.empty()) return nullptr;
    return image(DATA + "/logos_brancos/" + s->logo + ".png");
}

// Logo branco do console; sem logo, o nome escrito em negrito branco (Art.drawWhiteLogo)
static void drawWhiteLogo(const Sys *s, float x, float y, float w, float h, bool center) {
    if (SDL_Texture *t = whiteLogo(s)) {
        G.imageFit(t, x, y, w, h, center);
        return;
    }
    std::string n = s->name;
    for (auto &c : n) c = char(toupper((unsigned char)c));
    float units = h / G.u * 0.78f;
    while (units > 3 && T.width(n, units, true) > w) units *= 0.92f;
    T.draw(n, center ? x + w / 2 : x, y + h / 2, units, true, 0xFFFFFFFF, center ? 1 : 0);
}

// ------------------------------------------------------------------ medidas (Carousel.java)

static const float TITLE_H = 30, HINT_H = 22, TOP_H = 27, SIDE_SCALE = 0.68f;
static const int SIDE = 4;
static float areaH() { return G.H - (TITLE_H + HINT_H) * G.u; }
static float coverH() { return areaH() * 0.66f; }
static float coverW() { return std::min(G.W * 0.24f, coverH() * 0.72f); }
static float coverY() { return areaH() * 0.485f; }
static float coverScale(float a) { return 1 - (1 - SIDE_SCALE) * a; }
static float coverDrop(float a) { return coverH() * (1 - SIDE_SCALE) * 0.30f * a; }
static float coverX(float off) {
    float a = std::fabs(off), cw = coverW();
    float near_ = cw * (1 + SIDE_SCALE) / 2 + G.W * 0.010f, far_ = cw * SIDE_SCALE + G.W * 0.008f;
    float x = std::min(a, 1.0f) * near_ + std::max(a - 1, 0.0f) * far_;
    return off < 0 ? -x : x;
}
static float margin() { return float(int(3 * G.u)); }

// ------------------------------------------------------------------ fundo (Theme.background)

static SDL_Texture *background(uint32_t col) {
    bool fu = temaUser >= 0 && !temasUser[temaUser].fundo.empty();
    std::string key = std::to_string(theme) + "|" + std::to_string(temaUser) + "|" + std::to_string(theme == AURORA || fu ? 0 : col);
    if (SDL_Texture **guardado = backs.achar(key)) return *guardado;
    SDL_Texture *t = SDL_CreateTexture(G.r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, G.W, G.H);
    SDL_Texture *alvo = SDL_GetRenderTarget(G.r);   // o esmaecer pode estar desenhando numa textura
    SDL_SetRenderTarget(G.r, t);
    float W = float(G.W), H = float(G.H), d = G.u;
    SDL_Texture *fimg = fu ? image(temasUser[temaUser].fundo) : nullptr;
    if (fimg) {   // fundo do usuario: preenche a tela cortando as sobras, sem esticar
        int iw = 1, ih = 1;
        SDL_QueryTexture(fimg, nullptr, nullptr, &iw, &ih);
        float esc = std::max(W / iw, H / ih), sw = W / esc, sh = H / esc;
        SDL_Rect src{int((iw - sw) / 2), int((ih - sh) / 2), int(sw), int(sh)};
        SDL_FRect dst{0, 0, W, H};
        G.fillRect(0, 0, W, H, 0xFF000000);
        SDL_RenderCopyF(G.r, fimg, &src, &dst);
    } else
    switch (theme) {
    case AURORA: {
        G.fillRect(0, 0, W, H, 0xFF0B1660);
        if (SDL_Texture *f = image(DATA + "/fundo.jpg")) {
            SDL_FRect r{0, 0, W, H};
            SDL_RenderCopyF(G.r, f, nullptr, &r);
        }
        break;
    }
    case NEON:
        G.fillRect(0, 0, W, H, 0xFF020205);
        G.radial(W / 2, H * 0.47f, W * 0.55f, W * 0.55f, alpha(col, 80));
        for (float x = 0; x < W; x += 32 * d) G.fillRect(x, 0, 1, H, alpha(lighten(col, 0.3f), 26));
        for (float y = 0; y < H; y += 32 * d) G.fillRect(0, y, W, 1, alpha(lighten(col, 0.3f), 26));
        break;
    case ARCADE:
        G.gradientV(0, 0, W, H * 0.62f, 0xFF12052A, blend(0xFF5B1466, col, 0.25f));
        G.gradientV(0, H * 0.62f, W, H * 0.38f, 0xFF1A0631, 0xFF050208);
        for (int i = 0; i < 7; i++) {
            float y = H * 0.62f - i * 9 * d;
            float half = std::sqrt(std::max(0.0, 1 - std::pow(i / 7.0, 2))) * W * 0.16f;
            G.fillRect(W / 2 - half, y - 3 * d, 2 * half, 3 * d, 0x55FF7AC8);
        }
        for (int i = 0; i < 8; i++) {
            float t2 = i / 8.0f, y = H * 0.62f + H * 0.38f * t2 * t2;
            G.fillRect(0, y, W, 1.5f * d, 0x66FF3EA5);
        }
        break;
    case CLARO:
        G.gradientV(0, 0, W, H, 0xFFF4F6F9, blend(0xFFF4F6F9, col, 0.18f));
        break;
    case PIXEL: {   // ceu noturno com estrelas quadradas e chao quadriculado
        G.gradientV(0, 0, W, H * 0.66f, 0xFF07061A, 0xFF1B1550);
        unsigned seed = 7;
        for (int i = 0; i < 90; i++) {
            seed = seed * 1103515245u + 12345u;
            float x = float(seed % 10000) / 10000 * W;
            seed = seed * 1103515245u + 12345u;
            float y = float(seed % 10000) / 10000 * H * 0.6f, q = (seed % 3 + 1) * d;
            G.fillRect(std::floor(x), std::floor(y), q, q, (seed % 5) ? 0xAAFFFFFF : 0xFFFFD34E);
        }
        float hz = H * 0.66f, q = 16 * d;
        G.fillRect(0, hz, W, H - hz, 0xFF100D30);
        for (float y = hz; y < H; y += q)
            for (float x = 0; x < W; x += q)
                if ((int(x / q) + int((y - hz) / q)) % 2) G.fillRect(x, y, q, q, 0xFF1A1648);
        G.fillRect(0, hz, W, 2 * d, alpha(lighten(col, 0.3f), 200));
        break;
    }
    case PORTATIL:   // tela de LCD verde com linhas de varredura
        G.gradientV(0, 0, W, H, 0xFF3C5A22, 0xFF0F200C);
        G.radial(W / 2, H * 0.45f, W * 0.6f, H * 0.6f, 0x40C8E880);
        for (float y = 0; y < H; y += 3 * d) G.fillRect(0, y, W, d, 0x18000000);
        break;
    case OCEANO:   // azul profundo, raios de luz vindos de cima e bolhas
        G.gradientV(0, 0, W, H, 0xFF06486A, 0xFF010A16);
        for (int i = 0; i < 5; i++) {
            float cx = W * (0.15f + 0.18f * i);
            SDL_Color c0 = cor(0x30A8F0FF), c1 = cor(0x00A8F0FF);
            SDL_Vertex v[3] = {{{cx - 18 * d, 0}, c0, {0, 0}}, {{cx + 18 * d, 0}, c0, {0, 0}},
                               {{cx + (i - 2) * 60 * d, H * 0.9f}, c1, {0, 0}}};
            SDL_RenderGeometry(G.r, nullptr, v, 3, nullptr, 0);
        }
        {
            unsigned seed = 3;
            for (int i = 0; i < 26; i++) {
                seed = seed * 1103515245u + 12345u;
                float x = float(seed % 10000) / 10000 * W, y = H * (0.3f + float((seed >> 8) % 700) / 1000);
                G.radial(x, y, (2 + seed % 5) * d, (2 + seed % 5) * d, 0x50C8F4FF);
            }
        }
        break;
    default:
        G.gradientV(0, 0, W, H, darken(col, 0.45f), 0xFF06070A);
        G.radial(W / 2, H * 0.47f, W * 0.42f, W * 0.42f, alpha(lighten(col, 0.25f), 110));
        break;
    }
    SDL_SetRenderTarget(G.r, alvo);
    backs.guardar(key, t);
    return t;
}

// ------------------------------------------------------------------ capa (Carousel.drawCover)

struct Card { SDL_Texture *t; float top, side; };
static std::unordered_map<std::string, Card> cardInfo;
static bool showCovers = true;

// Nome do jogo centrado na capa sem imagem, em ate 5 linhas (Carousel.drawTitle)
static void drawCardTitle(const std::string &t, float l, float top, float r, float bottom, uint32_t col) {
    float w = (r - l) * 0.88f, avail = bottom - top, size = (r - l) * 0.125f / G.u;
    std::vector<std::string> words;
    std::stringstream ss(t);
    std::string wd;
    while (ss >> wd) words.push_back(wd);
    float longest = 0;
    for (auto &x : words) longest = std::max(longest, float(T.width(x, size, true)));
    if (longest > w) size *= w / longest;
    std::vector<std::string> lines;
    std::string cur;
    for (auto &x : words) {
        std::string next = cur.empty() ? x : cur + " " + x;
        if (T.width(next, size, true) <= w || cur.empty()) cur = next;
        else { lines.push_back(cur); cur = x; }
    }
    if (!cur.empty()) lines.push_back(cur);
    int maxl = std::max(1, std::min(5, int(avail / (size * G.u * 1.2f))));
    while (int(lines.size()) > maxl) {
        std::string a = lines.back();
        lines.pop_back();
        lines.back() += " " + a;
    }
    float lh = size * G.u * 1.2f, y = top + (avail - lh * lines.size()) / 2 + lh / 2;
    for (auto &s : lines) {
        T.draw(s, (l + r) / 2, y, size, true, col, 1, w);
        y += lh;
    }
}

static std::string fotoDoPonto(const Game &g);
static bool cartoesPonto = false;   // "Continuar jogando" aberto: as capas viram a foto do ponto salvo
static void render();
static Card &card(const Game &g) {
    std::string ponto = cartoesPonto ? fotoDoPonto(g) : "";
    std::string key = g.key() + "|" + std::to_string(theme) + (showCovers ? "" : "|s") + (ponto.empty() ? "" : "|ponto");
    auto it = cardInfo.find(key);
    if (it != cardInfo.end()) return it->second;
    float cw = coverW(), ch = coverH(), m = margin(), u = G.u;
    int bw = int(cw + 2 * m), bh = int(ch + 2 * m);
    SDL_Texture *t = SDL_CreateTexture(G.r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, bw, bh);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_Texture *alvo = SDL_GetRenderTarget(G.r);   // o esmaecer pode estar desenhando numa textura
    SDL_SetRenderTarget(G.r, t);
    SDL_SetRenderDrawColor(G.r, 0, 0, 0, 0);
    SDL_RenderClear(G.r);
    const Sys *s = g.sys;
    float rad = 2 * u, bandH = ch * 0.075f, inset = u, top = 0, side = 0;
    SDL_Texture *art = nullptr;
    int aw = 0, ah = 0;
    if (showCovers) {
        std::string p = ponto.empty() ? coverOf(g) : ponto;   // "Continuar jogando": a foto de onde voce parou
        if (!p.empty()) art = IMG_LoadTexture(G.r, p.c_str());
        if (art) SDL_QueryTexture(art, nullptr, nullptr, &aw, &ah);
    }
    if (art && aw > 0 && ah > 0) {
        // a caixa segue o formato da propria capa, sem esticar nem cortar, apoiada no chao
        float maxW = cw - 2 * inset, maxH = ch - bandH - inset, ar = float(aw) / ah;
        float artW = maxW, artH = maxW / ar;
        if (artH > maxH) { artH = maxH; artW = maxH * ar; }
        top = ch - bandH - artH - inset;
        side = (maxW - artW) / 2;
    }
    float x0 = m + side, y0 = m + top, w = cw - 2 * side, h = ch - top;
    // corpo do cartao, por tema (Theme.card)
    switch (theme) {
    case AURORA:
        G.roundRect(x0, y0, w, h, rad, 0xFF15171D);
        G.roundRectStroke(x0, y0, w, h, rad, u, lighten(s->color, 0.15f));
        break;
    case NEON:
        G.roundRect(x0, y0, w, h, rad, 0xE6050508);
        G.roundRectStroke(x0 - 2 * u, y0 - 2 * u, w + 4 * u, h + 4 * u, rad + 2 * u, 4 * u, alpha(lighten(s->color, 0.35f), 70));
        G.roundRectStroke(x0, y0, w, h, rad, 2.5f * u, lighten(s->color, 0.45f));
        break;
    case CLARO:
        G.roundRect(x0, y0 + 4 * u, w, h, rad, 0x22000000);
        G.roundRect(x0, y0, w, h, rad, 0xFFFFFFFF);
        G.fillRect(x0 + rad, y0 + h - 3 * u, w - 2 * rad, 3 * u, s->color);
        break;
    case ARCADE:
        G.roundRect(x0, y0, w, h, rad, darken(s->color, 0.2f));
        G.roundRectStroke(x0, y0, w, h, rad, 2.5f * u, 0xFFFFD34E);
        break;
    default:
        G.roundRect(x0, y0 + 7 * u, w, h, rad, 0x66000000);
        G.roundRect(x0, y0, w, h, rad, s->color);
        G.roundRectStroke(x0, y0, w, h, rad, 2 * u, 0xA6FFFFFF);
        break;
    }
    // faixa do console no alto da capa, como a lombada de uma caixa de jogo
    G.roundRect(x0, y0, w, bandH + rad, rad, band(s->color));
    // (recuado do contorno: senao cobre a borda da capa e aparecem "pontinhos" nos cantos da faixa)
    G.fillRect(x0 + 2.5f * u, y0 + bandH, w - 5 * u, rad, theme == CLARO ? 0xFFFFFFFF : (theme == AURORA ? 0xFF15171D : s->color));
    // contorno por cima da faixa: a borda de cima fica inteira e lisa (sem tracinhos nem pontinhos nos cantos)
    switch (theme) {
    case AURORA: G.roundRectStroke(x0, y0, w, h, rad, u, lighten(s->color, 0.15f)); break;
    case NEON: G.roundRectStroke(x0, y0, w, h, rad, 2.5f * u, lighten(s->color, 0.45f)); break;
    case ARCADE: G.roundRectStroke(x0, y0, w, h, rad, 2.5f * u, 0xFFFFD34E); break;
    case CLARO: break;
    default: G.roundRectStroke(x0, y0, w, h, rad, 2 * u, 0xA6FFFFFF); break;
    }
    drawWhiteLogo(s, m + cw / 2 - w * 0.40f, y0 + bandH * 0.20f, w * 0.80f, bandH * 0.60f, true);
    float ax = x0 + inset, ay = y0 + bandH, aW = w - 2 * inset, aH = h - bandH - inset;
    if (art) {
        SDL_FRect d{ax, ay, aW, aH};
        SDL_RenderCopyF(G.r, art, nullptr, &d);
        SDL_DestroyTexture(art);
    } else {
        drawCardTitle(g.title, ax, ay, ax + aW, ay + aH, cardText(s->color));
    }
    SDL_SetRenderTarget(G.r, alvo);
    cards[key] = t;
    cardInfo[key] = Card{t, top, side};
    return cardInfo[key];
}

static std::string fotoDoPonto(const Game &g) {
    std::string pid = perfilAtual >= 0 && perfilAtual < int(perfis.size()) ? perfis[perfilAtual].id : "1";
    std::string dir = "/userdata/saves/" + g.sys->id + (pid != "1" && !pid.empty() ? "/perfil-" + pid : "");
    std::string nome = g.base + ".state.auto.png";
    if (isFile(dir + "/" + nome)) return dir + "/" + nome;
    // o RetroArch guarda os saves numa subpasta com o nome do emulador (saves/nes/Mesen/...)
    std::string achado;
    if (DIR *d = opendir(dir.c_str())) {
        while (dirent *e = readdir(d)) {
            if (e->d_name[0] == '.') continue;
            std::string f = dir + "/" + e->d_name + "/" + nome;
            if (isFile(f)) { achado = f; break; }
        }
        closedir(d);
    }
    return achado;
}

static void clearCards() {
    for (auto &kv : cardInfo) SDL_DestroyTexture(kv.second.t);
    cardInfo.clear();
    cards.clear();
}

static void clearBacks() { backs.limpar(); }

// ------------------------------------------------------------------ carrossel (CarouselGL.drawCover)

static std::vector<Game> all, view;
static float pos = 0, animFrom = 0;
static int target = 0;
static Uint32 animStart = 0, lastMove = 0;
static bool animating = false;
static Uint32 ANIM_MS = 200;   // 130 com animacoes rapidas

static int mod(int a, int n) { int m = a % n; return m < 0 ? m + n : m; }
static const Game *current() { return view.empty() ? nullptr : &view[mod(target, int(view.size()))]; }

static void quad(SDL_Texture *t, float x0, float x1, float y0t, float y0b, float y1t, float y1b,
                 uint32_t c0, uint32_t c1, float u0, float u1, float v0, float v1) {
    // Em faixas verticais finas, com a textura corrigida pela perspectiva: com so dois triangulos a imagem
    // "dobra" na diagonal (capas tortas nas laterais do carrossel)
    const int N = 24;
    SDL_Color a = cor(c0), b = cor(c1);
    SDL_Vertex v[2 * (N + 1)];
    int idx[6 * N];
    float h0 = std::max(0.01f, y0b - y0t), h1 = std::max(0.01f, y1b - y1t);
    for (int i = 0; i <= N; i++) {
        float f = float(i) / N, x = x0 + (x1 - x0) * f;
        float pf = (f * h1) / ((1 - f) * h0 + f * h1);   // o lado mais baixo (mais longe) fica mais apertado
        float uu = u0 + (u1 - u0) * pf;
        v[2 * i] = {{x, y0t + (y1t - y0t) * f}, a, {uu, v0}};
        v[2 * i + 1] = {{x, y0b + (y1b - y0b) * f}, b, {uu, v1}};
    }
    for (int i = 0; i < N; i++) {
        int k = 2 * i, *q = idx + 6 * i;
        q[0] = k; q[1] = k + 2; q[2] = k + 3; q[3] = k; q[4] = k + 3; q[5] = k + 1;
    }
    SDL_RenderGeometry(G.r, t, v, 2 * (N + 1), idx, 6 * N);
}

static void drawCover(const Game &g, float off) {
    float a = std::min(1.0f, std::fabs(off));
    float scale = coverScale(a), k = 0.05f * a, thin = 1 - 0.03f * a, dim = 1 - 0.12f * a;
    float s0 = off > 0 ? 1 + k : 1 - k, s1 = off > 0 ? 1 - k : 1 + k;
    float m = margin(), cw = coverW(), ch = coverH(), u = G.u;
    float x = G.W / 2.0f + coverX(off), cy = coverY() + coverDrop(a);
    float hw = (cw + 2 * m) / 2 * scale * thin, hh = (ch + 2 * m) / 2 * scale;
    float x0 = x - hw, x1 = x + hw;
    if (x1 < 0 || x0 > G.W) return;
    Card &c = card(g);
    float bw = cw + 2 * m, bh = ch + 2 * m;
    float y0t = cy - hh * s0, y0b = cy + hh * s0, y1t = cy - hh * s1, y1b = cy + hh * s1;
    // reflexo: a parte de baixo da capa, de ponta-cabeca, sumindo
    float rh = ch * 0.24f, gap = 1.5f * u, mu = (m + c.side) / bw, mv = m / bh, vb = 1 - mv;
    float rx0 = x0 + (m + c.side) * scale * thin, rx1 = x1 - (m + c.side) * scale * thin;
    float yb0 = y0b - m * scale * s0 + gap * s0, yb1 = y1b - m * scale * s1 + gap * s1;
    int ra = int(0.38f * dim * 255);
    quad(c.t, rx0, rx1, yb0, yb0 + rh * scale * s0, yb1, yb1 + rh * scale * s1, alpha(0xFFFFFF, ra),
         0x00FFFFFF, mu, 1 - mu, vb, vb - rh / bh);
    if (a < 0.98f) {
        // borda da selecionada: aparece conforme a capa chega ao centro
        uint32_t ac = accent(g.sys->color);
        float on = 1 - a, e = 2 * u;
        float px = (m - e + c.side) * scale * thin, py = (m - e) * scale, down = c.top * scale;
        uint32_t col = alpha(ac, int(on * 255));
        quad(nullptr, x0 + px, x1 - px, y0t + (py + down) * s0, y0b - py * s0, y1t + (py + down) * s1,
             y1b - py * s1, col, col, 0, 0, 0, 0);
    }
    int lum = int(dim * 255);
    uint32_t tint = 0xFF000000 | uint32_t(lum) << 16 | uint32_t(lum) << 8 | uint32_t(lum);
    quad(c.t, x0, x1, y0t, y0b, y1t, y1b, tint, tint, 0, 1, 0, 1);
}

// Fundo do jogo: cena borrada e escurecida quando o carrossel para
static std::string backdropKey;
static SDL_Texture *backdrop = nullptr;
static bool showBackdrop = true;

static void loadBackdrop(const Game *g) {
    std::string key = g ? g->key() : "";
    if (key == backdropKey) return;
    backdropKey = key;
    if (backdrop) SDL_DestroyTexture(backdrop);
    backdrop = nullptr;
    if (!g || !showBackdrop) return;
    std::string p = coverOf(*g, "-fundo");
    if (p.empty()) return;
    SDL_Surface *raw = IMG_Load(p.c_str());
    if (!raw) return;
    // as cenas do acervo costumam vir com paleta (4 ou 8 bits): converte antes de reduzir
    SDL_Surface *src = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_FreeSurface(raw);
    if (!src) return;
    float ar = float(G.W) / G.H, sw = float(src->w), sh = float(src->h);
    float cw = std::min(sw, sh * ar), ch = cw / ar;
    SDL_Rect crop{int((sw - cw) / 2), int((sh - ch) / 2), int(cw), int(ch)};
    SDL_Surface *tiny = SDL_CreateRGBSurfaceWithFormat(0, 56, 34, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_BlitScaled(src, &crop, tiny, nullptr);
    SDL_FreeSurface(src);
    backdrop = SDL_CreateTextureFromSurface(G.r, tiny);
    SDL_FreeSurface(tiny);
    if (backdrop) SDL_SetTextureBlendMode(backdrop, SDL_BLENDMODE_BLEND);
}

// ------------------------------------------------------------------ filtros (Home.buildFilters)

// ------------------------------------------------------------------ opcoes do painel que valem no carrossel e no jogo
static const char *ORDENS[] = {"Nome", "Ano", "Mais jogados", "Últimos jogados"};
static int ordemAtual() { int v = atoi(prefs["ordem"].c_str()); return v < 0 || v > 3 ? 0 : v; }
static const int PROTECAO_MIN[] = {0, 5, 10, 30};
static int protecaoIdx() { auto it = prefs.find("protecao"); int v = it == prefs.end() || it->second.empty() ? 1 : atoi(it->second.c_str()); return v < 0 || v > 3 ? 1 : v; }   // de fabrica: 5 min
static const int DESLIGAR_MIN[] = {0, 30, 60, 120};
static int desligarIdx() { int v = atoi(prefs["desligar"].c_str()); return v < 0 || v > 3 ? 0 : v; }
static Uint32 ultimaTecla = 0;
// musica (da pasta music da SCRAP-DADOS: .ogg, .mp3, .flac, .wav) e sons do menu, desligados por padrao
static const std::string MUSICA_DIR = "/userdata/music";
static bool mixerAberto = false;
static Mix_Music *musicaAtual = nullptr;
static std::atomic<bool> musicaAcabou{false};
static Mix_Chunk *somMover = nullptr, *somOk = nullptr, *somVoltar = nullptr;
static bool abrirMixer() {
    if (mixerAberto) return true;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return false;
    if (Mix_OpenAudio(44100, AUDIO_S16SYS, 2, 1024) != 0) { SDL_QuitSubSystem(SDL_INIT_AUDIO); return false; }
    Mix_Init(MIX_INIT_OGG | MIX_INIT_MP3 | MIX_INIT_FLAC);
    mixerAberto = true;
    return true;
}
// bipe curto e suave (sem arquivo): frequencia que desliza de f0 para f1 em ms milissegundos
static Mix_Chunk *bipe(float f0, float f1, int ms) {
    int n = 44100 * ms / 1000;
    Sint16 *b = (Sint16 *)SDL_malloc(n * 4);
    double fase = 0;
    for (int i = 0; i < n; i++) {
        float t = float(i) / n, f = f0 + (f1 - f0) * t, env = t < 0.1f ? t / 0.1f : (1 - t) / 0.9f;
        fase += 2 * M_PI * f / 44100;
        Sint16 v = Sint16(sin(fase) * 6000 * env);
        b[2 * i] = b[2 * i + 1] = v;
    }
    Mix_Chunk *c = Mix_QuickLoad_RAW((Uint8 *)b, n * 4);
    return c;
}
static void tocarSom(Mix_Chunk *c) {
    if (prefs["sons"] == "0" || !c || !mixerAberto) return;
    Mix_PlayChannel(-1, c, 0);
}
static std::vector<std::string> musicas() {
    std::vector<std::string> v;
    if (DIR *d = opendir(MUSICA_DIR.c_str())) {
        while (dirent *e = readdir(d)) {
            std::string n = e->d_name;
            if (endsWith(n, ".ogg") || endsWith(n, ".mp3") || endsWith(n, ".flac") || endsWith(n, ".wav")) v.push_back(MUSICA_DIR + "/" + n);
        }
        closedir(d);
    }
    return v;
}
static void tocarMusica() {   // uma musica sorteada da pasta; quando acaba, a proxima
    if (prefs["musica"] != "1" || !abrirMixer()) return;
    auto v = musicas();
    if (v.empty()) return;
    if (musicaAtual) { Mix_HaltMusic(); Mix_FreeMusic(musicaAtual); musicaAtual = nullptr; }
    musicaAtual = Mix_LoadMUS(v[rand() % v.size()].c_str());
    if (!musicaAtual) return;
    Mix_VolumeMusic(MIX_MAX_VOLUME * 35 / 100);
    Mix_HookMusicFinished([] { musicaAcabou = true; });
    Mix_PlayMusic(musicaAtual, 1);
}
static void pararMusica() {
    if (musicaAtual) { Mix_HaltMusic(); Mix_FreeMusic(musicaAtual); musicaAtual = nullptr; }
}
static void prepararSons() {
    if (prefs["sons"] == "0" && prefs["musica"] != "1") return;
    if (!abrirMixer()) return;
    if (!somMover) { somMover = bipe(1250, 1250, 22); somOk = bipe(880, 1320, 70); somVoltar = bipe(990, 660, 60); }
}
// menu do botao de energia (o acpid manda SIGUSR1 ao ScrapCade)
static volatile sig_atomic_t botaoEnergia = 0;
static void onBotaoEnergia(int) { botaoEnergia = 1; }
// O aparelho em que o menu roda (PC ou ARM), lido uma vez ao abrir
static Aparelho::Info aparelho;
static int energiaMenu = 0;   // 0 fechado; senao 1 + opcao destacada
// No ARM nao ha Suspender: as opcoes de energia comecam no Reiniciar
static int energiaPrimeira() { return Aparelho::podeSuspender(aparelho) ? 0 : 1; }
static int energiaN() { return 4 - energiaPrimeira(); }
static const char *ENERGIA_OPCOES[] = {"Suspender", "Reiniciar", "Desligar", "Cancelar"};      // ultimo botao ou tecla (para a protecao de tela e o desligar sozinho)
static bool protecaoOn = false;
static const char *FILTROS_IMG[] = {"Nenhum", "Liso", "TV de tubo"};
static int filtroImg() { int v = atoi(prefs["filtro"].c_str()); return v < 0 || v > 2 ? 0 : v; }
// Filtro de cada console: os do pacote completo (glsl-shaders) mais usados; todos os outros ficam no menu do RetroArch (F1).
struct ShaderOpc { const char *nome, *arq; };
static const ShaderOpc SHADERS[] = {
    {"Igual aos outros", ""}, {"Nenhum", "nenhum"}, {"Liso", "liso"}, {"TV de tubo", "/usr/share/tos/shaders/tv.glslp"},
    {"CRT Easymode", "crt/crt-easymode.glslp"}, {"CRT Geom (tela curva)", "crt/crt-geom.glslp"},
    {"CRT Lottes", "crt/crt-lottes.glslp"}, {"CRT Royale (pesado)", "crt/crt-royale.glslp"},
    {"Linhas de varredura", "scanlines/scanline.glslp"}, {"LCD de portátil", "handheld/lcd3x.glslp"},
    {"Game Boy verde", "handheld/gameboy.glslp"}, {"Pixels suaves (xBR)", "xbr/xbr-lv2.glslp"},
    {"ScaleFX", "scalefx/scalefx.glslp"}, {"Nítido (sharp bilinear)", "interpolation/sharp-bilinear.glslp"},
};
static const int NSHADERS = int(sizeof(SHADERS) / sizeof(SHADERS[0]));
static int shaderSis(const std::string &sis) { int v = atoi(prefs["shader|" + sis].c_str()); return v < 0 || v >= NSHADERS ? 0 : v; }
static void gravarShaderSis(const std::string &sis) {
    std::string d = "/userdata/system/configs/shaders", p = d + "/" + sis;
    mkdirs(d);
    int v = shaderSis(sis);
    if (v == 0) { remove(p.c_str()); return; }
    std::string a = SHADERS[v].arq;
    if (a[0] != '/' && a != "nenhum" && a != "liso") a = "/usr/share/retroarch/shaders/glsl/" + a;
    std::ofstream(p) << a << "\n";
}
// Fuso horario: o relogio do ScrapCade e do sistema (TZ); Brasilia de fabrica
struct FusoOpc { const char *nome, *tz; };
static const FusoOpc FUSOS[] = {
    {"Brasília (UTC-3)", "America/Sao_Paulo"}, {"Fernando de Noronha (UTC-2)", "America/Noronha"},
    {"Manaus e Cuiabá (UTC-4)", "America/Manaus"}, {"Acre (UTC-5)", "America/Rio_Branco"},
    {"Lisboa", "Europe/Lisbon"}, {"Nova York", "America/New_York"}, {"UTC", "UTC"},
};
static const int NFUSOS = int(sizeof(FUSOS) / sizeof(FUSOS[0]));
static int fusoIdx() { int v = atoi(prefs["fuso"].c_str()); return v < 0 || v >= NFUSOS ? 0 : v; }
static void aplicarFuso() {
    mkdirs("/userdata/system/configs");
    std::ofstream("/userdata/system/configs/fuso") << FUSOS[fusoIdx()].tz << "\n";
    setenv("TZ", FUSOS[fusoIdx()].tz, 1);
    tzset();
}
// Jogar online (netplay do RetroArch): hospedar ou entrar no IP de um amigo; vale para o proximo jogo aberto
static const char *ONLINE[] = {"Desligado", "Hospedar", "Entrar num amigo"};
static int onlineIdx() { int v = atoi(prefs["online"].c_str()); return v < 0 || v > 2 ? 0 : v; }
static void gravarOnline() {
    std::string p = "/userdata/system/configs/online";
    int v = onlineIdx();
    if (v == 0) { remove(p.c_str()); return; }
    std::ofstream(p) << (v == 1 ? std::string("host") : "connect " + prefs["online_ip"]) << "\n";
}
// Conquistas: o RetroArch entra com a conta do usuario (digitada por ele) e depois guarda so o token
static const std::string CONQ_CFG = "/userdata/system/configs/conquistas.cfg";
static void gravarConquistas(const std::string &user, const std::string &senha) {
    if (user.empty()) { remove(CONQ_CFG.c_str()); return; }
    std::ofstream o(CONQ_CFG);
    o << "cheevos_enable = \"true\"\ncheevos_hardcore_mode_enable = \"false\"\n";
    o << "cheevos_username = \"" << user << "\"\ncheevos_password = \"" << senha << "\"\n";
}
// Saves sincronizados: liga o Syncthing (S48syncthing) com a pasta de saves
static bool syncLigado() { return isFile("/userdata/system/configs/syncthing"); }
static void ligarSync(bool on) {
    if (on) std::ofstream("/userdata/system/configs/syncthing") << "1\n"; else remove("/userdata/system/configs/syncthing");
    std::system(on ? "/etc/init.d/S48syncthing start >/dev/null 2>&1 &" : "/etc/init.d/S48syncthing stop >/dev/null 2>&1 &");
}
// Desempenho automatico: mede o aparelho (aparelho.h: no PC, nucleos x GHz; no ARM, o nucleo do processador) e se
// a placa de video desenha de verdade, e escolhe os emuladores mais leves nos fracos. 0 fraco, 1 medio, 2 forte.
static std::string glName;
// OpenGL feito pelo processador (o Mesa sem placa de video que ele conheca)
static bool glPorSoftware() { return glName.find("llvmpipe") != std::string::npos || glName.find("softpipe") != std::string::npos; }
static const char *DESEMPENHO[] = {"Fraco (emuladores leves)", "Médio", "Forte"};
static int medirDesempenho(std::string *conta = nullptr) { return Aparelho::nota(aparelho, glPorSoftware(), conta); }
static int desempenhoIdx() { int v = atoi(prefs["desempenho"].c_str()); return v < 0 || v > 2 ? 1 : v; }
static void aplicarDesempenho(int c) {
    prefs["desempenho"] = std::to_string(c);
    const char *leves[][2] = {{"snes", "snes9x2010"}, {"nes", "fceumm"}, {"megadrive", "picodrive"}, {"gba", "gpsp"},
                              {"mastersystem", "picodrive"}, {"segacd", "picodrive"}, {"gamegear", "picodrive"},
                              {"sg1000", "picodrive"}};
    for (auto &l : leves) {
        if (c == 0) prefs[std::string("core|") + l[0]] = l[1];
        else if (prefs[std::string("core|") + l[0]] == l[1]) prefs.erase(std::string("core|") + l[0]);
    }
    if (c == 0) prefs["runahead"] = "0";
    savePrefs();
}
// Console pesado num PC que nao aguenta: o jogo abre mesmo assim (decisao de 18/11), com o aviso na tela de abertura.
static std::string avisoPesado(const std::string &id) {
    int d = desempenhoIdx();
#if defined(__x86_64__) || defined(__i386__)
    if (id == "ps3") {   // o PS3 so existe no PC (no ARM ele fica de fora: aparelho.h)
        std::ifstream ci("/proc/cpuinfo");
        std::string t((std::istreambuf_iterator<char>(ci)), std::istreambuf_iterator<char>());
        if (t.find(" sse4_1") == std::string::npos) return "Este processador não tem SSE4.1: o PS3 não abre nele.";
        if (d < 2) return "PS3 pede um PC forte (4 núcleos ou mais e placa de vídeo): o jogo pode ficar lento.";
        return "";
    }
#endif
    if (Aparelho::pesado(aparelho, d, id))
        return Aparelho::texto(aparelho, "Este PC é fraco para este console: o jogo pode ficar lento.",
                               "Este aparelho é fraco para este console: o jogo pode ficar lento.");
    return "";
}
static void gravarMoldura(bool on) {
    std::string p = "/userdata/system/configs/moldura";
    if (on) std::ofstream(p) << "1\n"; else remove(p.c_str());
}
static const char *PROPORCOES[] = {"Original", "4:3", "Tela cheia", "Escala inteira"};
static int proporcao() { int v = atoi(prefs["proporcao"].c_str()); return v < 0 || v > 3 ? 0 : v; }
static bool prefLigada(const char *k, bool padrao) {
    auto it = prefs.find(k);
    return it == prefs.end() || it->second.empty() ? padrao : it->second != "0";
}
// O que o painel JOGANDO escolheu vai para o RetroArch por este arquivo (o tos-jogar acrescenta a configuracao)
static void gravarJogoCfg() {
    mkdirs("/userdata/system/configs");
    std::ofstream o("/userdata/system/configs/scrapcade-jogo.cfg");
    bool resume = prefLigada("resume", true), run = prefLigada("runahead", false), fps = prefLigada("fps", false);
    int f = filtroImg(), pr = proporcao();
    o << "savestate_auto_save = \"" << (resume ? "true" : "false") << "\"\n";
    o << "savestate_auto_load = \"" << (resume ? "true" : "false") << "\"\n";
    o << "video_smooth = \"" << (f == 1 ? "true" : "false") << "\"\n";
    o << "video_shader_enable = \"" << (f == 2 ? "true" : "false") << "\"\n";
    if (f == 2) o << "video_shader = \"/usr/share/tos/shaders/tv.glslp\"\n";
    o << "aspect_ratio_index = \"" << (pr == 1 ? 0 : pr == 2 ? 24 : 22) << "\"\n";   // 0 = 4:3, 22 = do console, 24 = tela cheia
    o << "video_scale_integer = \"" << (pr == 3 ? "true" : "false") << "\"\n";
    o << "run_ahead_enabled = \"" << (run ? "true" : "false") << "\"\n";
    o << "run_ahead_frames = \"1\"\n";
    o << "fps_show = \"" << (fps ? "true" : "false") << "\"\n";
}

static void abrirTecladoFwd(const std::string &titulo, bool oculto, std::function<void(bool)> fim);
static std::string tkTextoFwd();
static const std::string F_ALL = "", F_FAV = "*fav", F_TOP = "*top", F_REC = "*rec", F_COL = "*col:";
// colecoes: prefs "col|<nome>|<jogo>"; a lista de nomes sai das proprias chaves
static std::vector<std::string> colecoes() {
    std::set<std::string> s;
    for (auto &p : prefs)
        if (p.first.rfind("col|", 0) == 0) { size_t b = p.first.find('|', 4); if (b != std::string::npos) s.insert(p.first.substr(4, b - 4)); }
    return std::vector<std::string>(s.begin(), s.end());
}
static bool naColecao(const std::string &c, const Game &g) { return prefs.count("col|" + c + "|" + g.key()) > 0; }
static std::vector<std::string> filters;
static std::string filter = F_ALL;
// Disco no leitor de CD/DVD (leitor.h e disco.h): o item "*disco:<console>" na frente da fileira e das listas do LB/RB
static Leitor::Estado disco;          // o ultimo resultado da vigia do leitor
static std::string idDisco;           // "*disco:<console>" com um disco jogavel no leitor, senao ""
static Game discoJogo;                // o jogo do disco, como um jogo de arquivo (o titulo e a capa)
static bool voltouDoDisco = false;    // o menu abriu na volta de um jogo do disco
static bool discoDepois = false;      // ir para o Disco quando a tela inicial ficar na frente (tela de perfis do boot)
static bool semTecla = true;          // ninguem apertou nada desde que o menu abriu
static bool jaDesenhou = false;       // o menu ja mostrou o primeiro quadro (antes dele, a fileira vai direto ao Disco)
// Tem o que jogar: algum jogo de arquivo ou um disco jogavel no leitor (a fileira vazia explica como mandar jogos)
static bool temJogos() { return !all.empty() || !idDisco.empty(); }

// Fileira de consoles (tela inicial do PC): um item para cada lista que o LB/RB percorre. O A abre os jogos do item.
static bool naFileira = false;
static std::string fid = F_ALL;          // item escolhido (um dos filters)
static float fpos = 0, fFrom = 0;        // posicao animada da fileira, como o pos do carrossel
static int falvo = 0;                    // sem limite: o item e mod(falvo, filters.size()), como o target
static bool fAnimando = false;
static Uint32 fInicio = 0;               // comeco do deslize
static float fGiro = 0;                  // segundos de giro do item do meio desde que chegou (so contam girando)
static Uint32 fGiroQuadro = 0;           // quadro em que o giro contou pela ultima vez
static int fGiroIdx = 0;                 // no deslize: o item que saiu do meio, no angulo em que estava
static float fGiroSai = 0;
static const bool PARADO = getenv("SCRAPCADE_PARADO") != nullptr;   // bateria: miniaturas sem giro, para as fotos
static bool algoPorCima();
// A miniatura do meio gira sozinha? Nao no PC leve, na bateria, com painel por cima, protecao de tela ou menu de energia.
// Placa de video desenhando de verdade: nem o OpenGL pelo processador nem o renderizador por software do SDL
static bool videoAcelerado() {
    SDL_RendererInfo ri;
    if (!G.r || SDL_GetRendererInfo(G.r, &ri) != 0 || (ri.flags & SDL_RENDERER_SOFTWARE)) return false;
    return !glPorSoftware();
}
static bool giraAgora() {
    return Fileira::gira(desempenhoIdx(), videoAcelerado()) && !PARADO && !algoPorCima() && !protecaoOn && !energiaMenu;
}
static unsigned geracaoListas = 0;       // muda a cada buildFilters: as contagens da fileira refazem
static std::map<std::string, std::string> memoriaLista;   // por lista, o ultimo jogo escolhido nela (com o menu aberto)
static bool inicioConsoles() { return prefs["inicio"] != "todos"; }   // painel: Tela inicial
static void voltarFileira();
static void lembrarLista();
static void aplicarTelaInicial();

// Anda n itens na fileira, com o mesmo deslize do carrossel
static void andarFileira(int n) {
    if (filters.size() < 2) return;
    if (!fAnimando) {   // o item do meio sai no angulo em que estava, pelo caminho mais curto ate o angulo do lado
        fGiroIdx = falvo;
        float destino = n > 0 ? Fileira::YAW_LADO : -Fileira::YAW_LADO;
        float ang = Fileira::YAW_DESCANSO + Fileira::GIRO * fGiro;
        ang = destino + std::remainder(ang - destino, 6.2831853f);
        fGiroSai = (ang - Fileira::YAW_DESCANSO) / Fileira::GIRO;
    }
    fFrom = fpos;
    falvo += n;
    fInicio = lastMove = SDL_GetTicks();
    fAnimando = true;
    fid = filters[Fileira::pular(0, falvo, int(filters.size()))];
}

static void buildFilters() {
    std::vector<std::string> antigos = filters;
    filters = {F_ALL};
    bool fav = false, top = false, rec = false;
    for (auto &g : all) { if (isFav(g)) fav = true; if (plays(g) > 0) top = true; if (quando(g) > 0) rec = true; }
    if (rec) filters.push_back(F_REC);   // logo depois de Todos: os ultimos jogos abertos
    if (fav) filters.push_back(F_FAV);
    if (top) filters.push_back(F_TOP);
    for (auto &c : colecoes()) filters.push_back(F_COL + c);
    bool vazios = prefLigada("vazios", false);   // painel: mostrar tambem os consoles sem jogo
    for (auto &s : SYSTEMS) {
        bool tem = false;
        for (auto &g : all) if (g.sys == &s) { tem = true; break; }
        if (tem || vazios) filters.push_back(s.id);
    }
    filters = Fileira::comDisco(filters, idDisco);   // o disco do leitor, quando ha, na frente de tudo
    if (std::find(filters.begin(), filters.end(), filter) == filters.end()) filter = F_ALL;
    geracaoListas++;
    if (naFileira) {   // a fileira mudou com ela na tela: fica no mesmo item, ou no vizinho da esquerda que continua
        int i = Fileira::manterSelecao(antigos, filters, fid);
        fid = filters[i];
        falvo = i;
        fpos = fFrom = float(i);
        fAnimando = false;
    }
}

static void pixelText(const std::string &txt, float cx, float cy, float units, uint32_t cor, float maxw);

static std::string filterName(const std::string &id) {
    if (Fileira::ehDisco(id)) return discoJogo.title;
    if (id == F_REC) return "Continuar jogando";
    if (id == F_FAV) return "Favoritos";
    if (id == F_TOP) return "Mais jogados";
    if (id.rfind(F_COL, 0) == 0) return id.substr(F_COL.size());
    for (auto &s : SYSTEMS) if (s.id == id) return s.name;
    return "Todos";
}

static const int MAX_CONTINUAR = 12;   // "Continuar jogando" mostra no maximo 12 jogos

// O jogo entra na lista id? (a mesma regra para o carrossel e para a contagem da fileira)
static bool naLista(const Game &g, const std::string &id) {
    if (Fileira::ehDisco(id)) return false;   // a lista do disco tem so o jogo do leitor (applyFilter)
    if (id == F_FAV && !isFav(g)) return false;
    if (id == F_TOP && plays(g) <= 0) return false;
    if (id == F_REC && quando(g) <= 0) return false;
    if (id.rfind(F_COL, 0) == 0 && !naColecao(id.substr(F_COL.size()), g)) return false;
    if (!id.empty() && id[0] != '*' && g.sys->id != id) return false;
    return true;
}

// Quantos jogos a lista id abre (embaixo do nome, e o brilho dos consoles vazios na fileira).
// Guardado por lista ate as listas mudarem.
static int contarLista(const std::string &id) {
    if (Fileira::ehDisco(id)) return 1;   // o jogo do leitor
    static std::map<std::string, int> contas;
    static unsigned ger = ~0u;
    if (ger != geracaoListas) {
        contas.clear();
        ger = geracaoListas;
    }
    auto it = contas.find(id);
    if (it != contas.end()) return it->second;
    int n = 0;
    for (auto &g : all)
        if (naLista(g, id)) n++;
    if (id == F_REC) n = std::min(n, MAX_CONTINUAR);
    contas[id] = n;
    return n;
}

static void applyFilter(int keepIndex = -1) {
    cartoesPonto = filter == F_REC;
    view.clear();
    for (auto &g : all)
        if (naLista(g, filter)) view.push_back(g);
    if (Fileira::ehDisco(filter)) view = {discoJogo};   // a lista do disco: so o jogo do leitor
    if (filter != F_TOP && filter != F_REC) {   // Ordenar jogos (painel): nome e a ordem de sempre
        int o = ordemAtual();
        if (o == 1) std::stable_sort(view.begin(), view.end(), [](const Game &a, const Game &b) {
            Meta::Info ma, mb;
            std::string ya = Meta::get(a.key(), ma) ? ma.year : "", yb = Meta::get(b.key(), mb) ? mb.year : "";
            if (ya.empty() != yb.empty()) return !ya.empty();   // sem ano: no fim
            return ya < yb;
        });
        else if (o == 2) std::stable_sort(view.begin(), view.end(), [](const Game &a, const Game &b) { return plays(a) > plays(b); });
        else if (o == 3) std::stable_sort(view.begin(), view.end(), [](const Game &a, const Game &b) { return quando(a) > quando(b); });
    }
    if (filter == F_TOP)
        std::stable_sort(view.begin(), view.end(), [](const Game &a, const Game &b) { return plays(a) > plays(b); });
    if (filter == F_REC) {   // do mais recente para o mais antigo, no maximo 12
        std::stable_sort(view.begin(), view.end(), [](const Game &a, const Game &b) { return quando(a) > quando(b); });
        if (view.size() > size_t(MAX_CONTINUAR)) view.resize(MAX_CONTINUAR);
    }
    target = keepIndex >= 0 && !view.empty() ? std::min(keepIndex, int(view.size()) - 1) : 0;
    pos = float(target);
    animating = false;
}

// ------------------------------------------------------------------ barras (Home.buildMain, HintBar)

static std::string ipAddr() {
    std::string ip = "sem rede";
    ifaddrs *ifs = nullptr;
    if (getifaddrs(&ifs) == 0) {
        for (ifaddrs *i = ifs; i; i = i->ifa_next) {
            if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET) continue;
            char b[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &((sockaddr_in *)i->ifa_addr)->sin_addr, b, sizeof b);
            if (strncmp(b, "127.", 4)) { ip = b; break; }
        }
        freeifaddrs(ifs);
    }
    return ip;
}

static void pill(const std::string &label, float x, float cy, float &outW) {
    float u = G.u, w = T.width(label, 7.5f, true) + 10 * u, h = T.get(label, 7.5f, true, 0xFF202329).h + 3 * u;
    G.roundRect(x, cy - h / 2, w, h, 4 * u, 0xEEFFFFFF);
    T.draw(label, x + w / 2, cy, 7.5f, true, 0xFF202329, 1);
    outW = w;
}

// Na fileira (itemFileira): o console do item a esquerda e quantos consoles ela tem no meio
static void topBar(const Game *g, const std::string *itemFileira = nullptr) {
    float u = G.u, h = TOP_H * u, cy = h / 2;
    G.fillRect(0, 0, float(G.W), h, 0xB8303338);
    float x = 10 * u;
    const Sys *sl = g ? g->sys : itemFileira ? Fileira::sistema(*itemFileira) : nullptr;
    if (itemFileira && !sl) {   // Todos, as listas especiais e as colecoes: so o nome
        T.draw(filterName(*itemFileira), x, cy, 10.5f, true, 0xFFFFFFFF, 0, G.W * 0.30f - x);
    } else {
        if (sl) drawWhiteLogo(sl, x, cy - 8.5f * u, 92 * u, 17 * u, false);
        x += 92 * u + 8 * u;
        G.fillRect(x, cy - 7 * u, std::max(1.0f, 0.7f * u), 14 * u, 0x55FFFFFF);
        x += 7 * u + std::max(1.0f, 0.7f * u);
        if (sl) T.draw(emuNome(sl), x, cy, 8, false, 0xCCFFFFFF, 0, G.W * 0.30f - x);
    }
    // filtro no meio (na fileira, quantos consoles ela tem)
    if (filters.size() >= 2) {
        std::string f = itemFileira ? "Consoles (" + std::to_string(Fileira::consoles(filters)) + ")"
                                    : filterName(filter) + "  (" + std::to_string(view.size()) + ")";
        float bpx = std::max(1.0f, std::floor(9.5f * G.u / 7.0f + 0.5f));   // bloco das letras de pixel (tema 8 bits)
        float fw = (theme == PIXEL ? Pixel::largura(Pixel::maiuscula(f), bpx) : T.width(f, 10.5f, true)) + 14 * u,
              lb = T.width("LB", 7.5f, true) + 10 * u,
              rb = T.width("RB", 7.5f, true) + 10 * u;
        float sx = G.W / 2.0f - (lb + fw + rb) / 2, w1;
        pill("LB", sx, cy, w1);
        if (theme == PIXEL) pixelText(f, sx + lb + fw / 2, cy, 9.5f, 0xFFFFFFFF, fw);
        else T.draw(f, sx + lb + fw / 2, cy, 10.5f, true, 0xFFFFFFFF, 1);
        pill("RB", sx + lb + fw, cy, w1);
    }
    // hora, data e IP a direita
    time_t now = time(nullptr);
    tm lt;
    localtime_r(&now, &lt);
    char hora[16], data[32];
    strftime(hora, sizeof hora, prefs["relogio"] == "12" ? "%I:%M %p" : "%H:%M", &lt);
    static const char *DIAS[] = {"dom", "seg", "ter", "qua", "qui", "sex", "sáb"};
    snprintf(data, sizeof data, "%s, %02d/%02d", DIAS[lt.tm_wday], lt.tm_mday, lt.tm_mon + 1);
    static std::string ip;
    static Uint32 ipAt = 0;
    if (!ipAt || SDL_GetTicks() - ipAt > 5000) { ip = ipAddr(); ipAt = SDL_GetTicks(); }
    float rx = G.W - 10 * u;
    static Bateria bat;
    static Uint32 batAt = 0;
    if (!batAt || SDL_GetTicks() - batAt > 30000) { bat = lerBateria(); batAt = SDL_GetTicks(); }
    float bloco = std::max(T.width(hora, 12.5f, true), T.width(std::string(data) + "  •  " + ip, 7, false));
    float ax = rx - bloco - 12 * u;
    if (bat.tem) {   // bateria do notebook: na linha da hora, logo a esquerda dela (icone, porcentagem, raio na tomada)
        std::string pc = std::to_string(bat.pct) + "%";
        float hy = cy - 3.6f * u, fim = rx - T.width(hora, 12.5f, true) - 7 * u;
        float tw = T.width(pc, 8.5f, true), bw = 15 * u, bh = 7.5f * u, bx = fim - tw - 3 * u - bw, by = hy - bh / 2;
        uint32_t cb = bat.pct <= 15 && !bat.carregando ? 0xFFE0564A : 0xFFFFFFFF;
        G.roundRectStroke(bx, by, bw, bh, 1.5f * u, std::max(1.0f, 0.8f * u), cb);
        G.fillRect(bx + bw, by + bh * 0.3f, 1.6f * u, bh * 0.4f, cb);
        G.fillRect(bx + 1.6f * u, by + 1.6f * u, (bw - 3.2f * u) * std::min(100, bat.pct) / 100.0f, bh - 3.2f * u, cb);
        T.draw(pc, fim, hy, 8.5f, true, cb, 2);
        if (bat.carregando) T.draw("⚡", bx - 2 * u, hy, 8.5f, true, 0xFFFFD34E, 2);
        float esq = bx - (bat.carregando ? 12 : 4) * u;     // o avatar fica a esquerda de tudo
        ax = std::min(ax, esq - 8 * u);
    }
    if (int n = Central::andando()) {   // algo chegando (pen drive, pagina, jogo gratis): a seta e quantos
        std::string s = "↓ " + std::to_string(n);
        T.draw(s, ax, cy, 10, true, 0xFF2CCF9A, 2);
        ax -= T.width(s, 10, true) + 10 * u;
    }
    if (perfilAtual >= 0) {   // quem esta jogando, ao lado do relogio
        ax -= 19 * u;
        drawAvatar(&perfis[perfilAtual], 0, ax, cy - 9.5f * u, 19 * u);
        T.draw(perfis[perfilAtual].nome, ax - 6 * u, cy, 9.5f, true, 0xFFFFFFFF, 2, 120 * u);
    }
    T.draw(hora, rx, cy - 3.6f * u, 12.5f, true, 0xFFFFFFFF, 2);
    T.draw(std::string(data) + "  •  " + ip, rx, cy + 7.2f * u, 7, false, 0xBBFFFFFF, 2);
}

// Texto em letras de pixel (tema "8 bits"): blocos inteiros de tela, com sombra; corta o que nao couber
static void pixelText(const std::string &txt, float cx, float cy, float units, uint32_t cor, float maxw) {
    std::string up = Pixel::maiuscula(txt);
    float b = std::max(1.0f, std::floor(units * G.u / 7.0f + 0.5f));
    while (!up.empty() && Pixel::largura(up, b) > maxw) up.pop_back();
    float x0 = std::floor(cx - Pixel::largura(up, b) / 2), y0 = std::floor(cy - 3.5f * b);
    for (int camada = 0; camada < 2; camada++) {
        float d = camada == 0 ? std::max(1.0f, std::floor(b / 2)) : 0;
        uint32_t c = camada == 0 ? 0xA0000000 : cor;
        for (size_t i = 0; i < up.size(); i++) {
            auto it = Pixel::G.find(up[i]);
            if (it == Pixel::G.end()) continue;
            for (int k = 0; k < 35; k++)
                if (it->second[k] == '#') G.fillRect(x0 + (i * 6 + k % 5) * b + d, y0 + (k / 5) * b + d, b, b, c);
        }
    }
}

// Na fileira (itemFileira): o nome do item e quantos jogos ele tem
static void titleBar(const Game *g, const std::string *itemFileira = nullptr) {
    float u = G.u, h = TITLE_H * u, y = G.H - (TITLE_H + HINT_H) * u;
    G.fillRect(0, y, float(G.W), h, 0xB8303338);
    if (itemFileira) {
        std::string t = filterName(*itemFileira);
        if (theme == PIXEL) pixelText(T.tr(t), G.W / 2.0f, y + h * 0.36f, 13, 0xFFFFD34E, G.W - 32 * u);
        else T.draw(t, G.W / 2.0f, y + h * 0.36f, 13.5f, false, 0xFFFFFFFF, 1, G.W - 32 * u);
        std::string sub = Fileira::ehDisco(*itemFileira) ? Disco::legendaItem(disco.info)   // "disco 2 no leitor"
                                                         : Fileira::contagem(contarLista(*itemFileira));
        T.draw(sub, G.W / 2.0f, y + h * 0.78f, 8.5f, false, 0xDDFFFFFF, 1);
        return;
    }
    if (!g) return;
    std::string t = (isFav(*g) ? "★  " : "") + g->title;
    if (theme == PIXEL) pixelText((isFav(*g) ? "+ " : "") + g->title, G.W / 2.0f, y + h * 0.36f, 13, 0xFFFFD34E, G.W - 32 * u);
    else T.draw(t, G.W / 2.0f, y + h * 0.36f, 13.5f, false, 0xFFFFFFFF, 1, G.W - 32 * u);
    std::string meta = Meta::line(*g);
    std::string sub = (meta.empty() ? "" : meta + "     ") + std::to_string(mod(target, int(view.size())) + 1) + " de " +
                      std::to_string(view.size());
    T.draw(sub, G.W / 2.0f, y + h * 0.78f, 8.5f, false, 0xDDFFFFFF, 1);
}

static void hintBar() {
    float u = G.u, h = HINT_H * u, y = G.H - h;
    bool white = theme == AURORA;
    G.fillRect(0, y, float(G.W), h, white ? 0xF7FFFFFF : 0xA0000000);
    // botoes e o que fazem: na fileira, nas listas com a Tela inicial em Consoles, e o de sempre (Todos os jogos)
    static const std::vector<const char *> FILEIRA = {"lr", "escolher", "a", "ver jogos", "lb rb", "pular", "start", "continuar",
                                                      "select", "sistema"},
        LISTA = {"lr", "escolher", "a", "jogar", "x", "favorito", "y", "detalhes", "b", "consoles", "lb rb", "outro console",
                 "select", "sistema"},
        SEMPRE = {"lr", "escolher", "a", "jogar", "x", "favorito", "y", "detalhes", "lb rb", "filtrar", "select", "sistema"};
    std::vector<const char *> H = naFileira ? FILEIRA : inicioConsoles() ? LISTA : SEMPRE;
    if (naFileira && Fileira::ehDisco(fid)) H[3] = "jogar";   // o A no Disco abre o jogo direto
    if (naFileira && Fileira::indice(filters, F_REC) < 0) H.erase(H.begin() + 6, H.begin() + 8);   // sem jogo para continuar
    float x = 12 * u, cy = y + h / 2, s = 15.5f * u, letra = 9.5f, vao = 13 * u;
    auto largura = [&] {   // a barra toda, com a letra e o vao de agora
        float w = 0;
        for (size_t i = 0; i + 1 < H.size(); i += 2) {
            std::stringstream ss(H[i]);
            std::string k;
            while (ss >> k) w += s + u;
            w += 2 * u + T.width(H[i + 1], letra, false) + vao;
        }
        return w - vao;
    };
    if (largura() > G.W - 24 * u) {   // nao cabe (tela 4:3 com letra grande): vao menor e, se precisar, letra menor
        vao = 6 * u;
        while (letra > 6 && largura() > G.W - 24 * u) letra -= 0.5f;
    }
    for (size_t i = 0; i + 1 < H.size(); i += 2) {
        std::stringstream ss(H[i]);
        std::string k;
        while (ss >> k) {
            if (SDL_Texture *t = image(DATA + "/botoes/" + k + ".png")) {
                SDL_FRect d{x, cy - s / 2, s, s};
                SDL_RenderCopyF(G.r, t, nullptr, &d);
            }
            x += s + u;
        }
        T.draw(H[i + 1], x + 2 * u, cy, letra, false, white ? 0xFF5E6269 : 0xFFE6E9F0);
        x += 2 * u + T.width(H[i + 1], letra, false) + vao;
    }
}

static std::string toastMsg;
static Uint32 toastUntil = 0;
static void toast(const std::string &s, Uint32 ms = 2600) {
    toastMsg = s;
    toastUntil = SDL_GetTicks() + ms;
    fprintf(stderr, "scrapcade: aviso %s\n", s.c_str());   // cada aviso vai para o registro (a bateria le)
}

static void drawToast() {
    if (toastMsg.empty() || SDL_GetTicks() > toastUntil) return;
    float u = G.u, maxw = G.W - 40 * u, w = std::min(maxw, T.width(toastMsg, 10, false) + 24 * u), h = 22 * u;
    float x = (G.W - w) / 2, y = G.H - (TITLE_H + HINT_H) * u - h - 8 * u;
    G.roundRect(x, y, w, h, 6 * u, 0xE6202329);
    T.draw(toastMsg, G.W / 2.0f, y + h / 2, 10, false, 0xFFFFFFFF, 1, w - 16 * u);
}

static void drawEmpty() {
    float u = G.u, cy = areaH() * 0.45f;
    std::string web = "http://" + ipAddr() + ":" + std::to_string(Envio::PORT);
    const char *L[] = {"Nenhum jogo ainda.", "",
                       "No navegador do PC ou do celular, na mesma rede, abra:", web.c_str(), "",
                       "e arraste os jogos. Eles vão sozinhos para o console certo, com capa e dados."};
    for (int i = 0; i < 6; i++) {
        uint32_t c = i == 3 ? 0xFFFFD479 : 0xFFFFFFFF;
        T.draw(L[i], G.W / 2.0f, cy + (i - 2.5f) * 16 * u, i == 0 ? 14 : 10, i == 0, c, 1);
    }
}

// ---- miniaturas da fileira: texturas feitas pelo desenho do miniaturas.h

// Malhas: montadas na primeira vez que o item aparece, por forma, cor e cor da borda do pedestal
static const Mini::Malha &malhaDe(Forma f, uint32_t cor, uint32_t borda) {
    static std::map<std::tuple<int, uint32_t, uint32_t>, Mini::Malha> malhas;
    auto k = std::make_tuple(int(f), cor, borda);
    auto it = malhas.find(k);
    if (it == malhas.end()) it = malhas.emplace(k, Mini::cena(f, cor, borda)).first;
    return it->second;
}

struct MiniTex {
    SDL_Texture *t = nullptr;
    int w = 0, h = 0;     // tamanho da imagem (nas texturas redesenhadas, o canto de cima a esquerda da textura)
    unsigned uso = 0;     // cache: quando foi usada
    std::string feito;    // texturas redesenhadas: o que esta desenhado nelas agora
};
static std::map<std::string, MiniTex> miniCache;   // itens parados: os dos lados e o do meio em descanso
static MiniTex miniGiro, miniDeslize[2];           // o do meio girando e os dois que passam pelo meio no deslize
static unsigned miniUso = 0;

static void limparMiniaturas() {
    for (auto &kv : miniCache) SDL_DestroyTexture(kv.second.t);
    miniCache.clear();
    for (MiniTex *m : {&miniGiro, &miniDeslize[0], &miniDeslize[1]}) {
        if (m->t) SDL_DestroyTexture(m->t);
        *m = MiniTex();
    }
}

// O item numa imagem lado x lado, com ss x ss amostras por pixel, a mesma para a fileira inteira (Fileira::superamostra);
// no tema 8 bits, a um quarto do lado
static void desenharMini(const std::string &id, int lado, int ss, float yaw, bool sel, Mini::Imagem &img) {
    uint32_t c = Fileira::cor(id);
    int px = theme == PIXEL ? std::max(1, lado / 4) : lado;
    Mini::desenhar(malhaDe(Fileira::forma(id), c, sel ? accent(c) : c), yaw, px, px, ss, img);
}

static SDL_Texture *texturaMini(int w, int h, int acesso) {
    SDL_Texture *t = SDL_CreateTexture(G.r, SDL_PIXELFORMAT_ARGB8888, acesso, w, h);
    if (t) {
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        if (theme == PIXEL) SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
    }
    return t;
}

// Item parado, guardado: no maximo 24 texturas; passando disso, sai a usada ha mais tempo
static const MiniTex &miniParada(const std::string &id, int lado, int ss, float yaw, bool sel) {
    std::string k = id + "|" + std::to_string(lado) + "x" + std::to_string(ss) + "|" + std::to_string(std::lround(yaw * 100)) + "|" + (sel ? "s" : "n") +
                    "|" + std::to_string(theme) + "|" + std::to_string(G.W) + "x" + std::to_string(G.H);
    auto it = miniCache.find(k);
    if (it == miniCache.end()) {
        if (miniCache.size() >= 24) {
            auto velha = miniCache.begin();
            for (auto i = miniCache.begin(); i != miniCache.end(); ++i)
                if (i->second.uso < velha->second.uso) velha = i;
            SDL_DestroyTexture(velha->second.t);
            miniCache.erase(velha);
        }
        static Mini::Imagem img;
        desenharMini(id, lado, ss, yaw, sel, img);
        MiniTex m;
        if (img.w > 0 && (m.t = texturaMini(img.w, img.h, SDL_TEXTUREACCESS_STATIC))) {
            SDL_UpdateTexture(m.t, nullptr, img.px.data(), img.w * 4);
            m.w = img.w;
            m.h = img.h;
        }
        it = miniCache.emplace(k, m).first;
    }
    it->second.uso = ++miniUso;
    return it->second;
}

// Item redesenhado (girando ou no deslize), numa textura propria do tamanho do item do meio
static const MiniTex &miniRedesenhada(MiniTex &m, const std::string &id, int lado, int ss, float yaw, bool sel,
                                      int capacidade) {
    std::string feito = id + "|" + std::to_string(lado) + "x" + std::to_string(ss) + "|" + std::to_string(std::lround(yaw * 1000)) + "|" + (sel ? "s" : "n");
    if (m.t && feito == m.feito) return m;   // no mesmo angulo (giro parado): a textura ja tem o desenho
    static Mini::Imagem img;
    desenharMini(id, lado, ss, yaw, sel, img);
    int tw = 0, th = 0;
    if (m.t) SDL_QueryTexture(m.t, nullptr, nullptr, &tw, &th);
    if (img.w > tw || img.h > th) {
        if (m.t) SDL_DestroyTexture(m.t);
        int c = std::max({capacidade, img.w, img.h});
        m.t = texturaMini(c, c, SDL_TEXTUREACCESS_STREAMING);
    }
    m.w = m.h = 0;
    m.feito.clear();
    if (m.t && img.w > 0) {
        SDL_Rect r{0, 0, img.w, img.h};
        SDL_UpdateTexture(m.t, &r, img.px.data(), img.w * 4);
        m.w = img.w;
        m.h = img.h;
        m.feito = feito;
    }
    return m;
}

// Uma miniatura na tela: primeiro o reflexo (do fundo do pedestal para baixo, sumindo), depois a textura
static void mostrarMini(const MiniTex &m, float cx, float topo, int lado, float brilho) {
    if (!m.t || m.w <= 0) return;
    int tw = 0, th = 0;
    SDL_QueryTexture(m.t, nullptr, nullptr, &tw, &th);
    float us = float(m.w) / tw, vs = float(m.h) / th, x0 = cx - lado / 2.0f;
    brilho = std::min(1.0f, std::max(0.0f, brilho));
    // reflexo de 38%: nos dos lados e nos vazios o brilho entra no alfa, como no reflexo das capas
    float yb = topo + 0.85f * lado, yf = yb + 0.25f * lado;
    SDL_SetTextureColorMod(m.t, 255, 255, 255);
    quad(m.t, x0, x0 + lado, yb, yf, yb, yf, alpha(0xFFFFFF, int(std::lround(97 * brilho))), 0x00FFFFFF, 0, us, 0.85f * vs,
         0.60f * vs);
    Uint8 b = Uint8(std::lround(255 * brilho));
    SDL_SetTextureColorMod(m.t, b, b, b);
    SDL_Rect src{0, 0, m.w, m.h};
    SDL_FRect dst{x0, topo, float(lado), float(lado)};
    SDL_RenderCopyF(G.r, m.t, &src, &dst);
}

// O Disco com capa: o cartao do carrossel no lugar da miniatura, cabendo no quadrado lado x lado do item, com a
// proporcao da capa e o tom do lugar, sem giro e sem reflexo
static void desenharCapaDisco(float cx, float topo, int lado, float brilho) {
    SDL_Texture *t = card(discoJogo).t;
    int tw = 0, th = 0;
    if (!t || SDL_QueryTexture(t, nullptr, nullptr, &tw, &th) != 0 || tw <= 0 || th <= 0) return;
    float esc = std::min(lado / float(tw), lado / float(th)), w = tw * esc, h = th * esc;
    SDL_FRect d{cx - w / 2, topo + (lado - h) / 2, w, h};
    Uint8 b = Uint8(std::lround(255 * std::min(1.0f, std::max(0.0f, brilho))));
    SDL_SetTextureColorMod(t, b, b, b);
    SDL_RenderCopyF(G.r, t, nullptr, &d);
    SDL_SetTextureColorMod(t, 255, 255, 255);   // o mesmo cartao serve o carrossel
}

// Fileira de consoles: o fundo na cor do item (no deslize, misturando os dois vizinhos), as miniaturas e as barras.
// Sem nenhum jogo, a explicacao de como mandar jogos fica no lugar das miniaturas.
static void drawFileira() {
    static int temaFeito = -1, userFeito = -2, wFeito = 0, hFeito = 0;   // outro tema ou outra tela: as texturas sao refeitas
    if (theme != temaFeito || temaUser != userFeito || G.W != wFeito || G.H != hFeito) {
        limparMiniaturas();
        temaFeito = theme;
        userFeito = temaUser;
        wFeito = G.W;
        hFeito = G.H;
    }
    Uint32 now = SDL_GetTicks();
    if (fAnimando) {   // o mesmo deslize do carrossel
        float t = float(now - fInicio) / ANIM_MS;
        if (t >= 1) {
            t = 1;
            fAnimando = false;
            fGiro = falvo == fGiroIdx ? fGiroSai : 0;   // voltou para o mesmo item: segue do angulo em que ele estava
        }
        float e = 1 - (1 - t) * (1 - t) * (1 - t);
        fpos = fFrom + (falvo - fFrom) * e;
    } else {
        fpos = float(falvo);
    }
    if (!fAnimando && giraAgora() && temJogos()) fGiro += std::min<Uint32>(now - fGiroQuadro, 50) / 1000.0f;   // so conta girando
    if (!Fileira::gira(desempenhoIdx(), videoAcelerado())) fGiro = 0;   // leve ou sem aceleracao: o do meio descansa
    fGiroQuadro = now;
    int n = int(filters.size());
    uint32_t c0 = Fileira::cor(fid), c1 = c0;
    float fr = 0;
    if (n) {
        int i0 = int(std::floor(fpos));
        fr = fpos - i0;
        c0 = Fileira::cor(filters[mod(i0, n)]);
        c1 = Fileira::cor(filters[mod(i0 + 1, n)]);
    }
    SDL_RenderCopy(G.r, background(c0), nullptr, nullptr);
    if (fr > 0.01f && c1 != c0 && theme != AURORA) {
        SDL_Texture *b1 = background(c1);
        SDL_SetTextureAlphaMod(b1, Uint8(fr * 255));
        SDL_RenderCopy(G.r, b1, nullptr, nullptr);
        SDL_SetTextureAlphaMod(b1, 255);
    }
    if (!temJogos()) {
        drawEmpty();
    } else if (n > 0) {   // as miniaturas, de longe para perto, como as capas no carrossel
        float S = std::floor(areaH() * 0.56f);
        int ss = Fileira::superamostra(int(S), theme == PIXEL);   // a mesma suavizacao para a fileira inteira
        int cap = theme == PIXEL ? std::max(1, int(S) / 4) : int(S), deslize = 0;
        int base = int(std::lround(fpos));
        // Lugar do item: o do meio vai de coverY() - S/2 para baixo; os dos lados descem um pouco, como as capas
        // (a conta do coverDrop()), e os pedestais ficam quase na mesma linha
        auto lugar = [&](float off, int &lado, float &cx, float &topo) {
            lado = int(std::lround(S * Fileira::escala(off)));
            cx = G.W / 2.0f + Fileira::deslocX(off, S, float(G.W));
            topo = coverY() - lado / 2.0f + S * (1 - Fileira::ESCALA_LADO) * 0.30f * std::min(std::fabs(off), 1.0f);
        };
        {   // brilho atras do pedestal do meio (uns 35%), sumindo conforme o item sai do meio
            float off = base - fpos, a = std::fabs(off), cx, topo;
            int lado;
            lugar(off, lado, cx, topo);
            if (a < 0.5f)
                G.radial(cx, topo + 0.8f * lado, 0.6f * S, 0.6f * S,
                         alpha(accent(Fileira::cor(filters[mod(base, n)])), int(std::lround(89 * (1 - a / 0.5f)))));
        }
        for (int s = SIDE; s >= 0; s--)
            for (int sign = -1; sign <= 1; sign += 2) {
                if (s == 0 && sign > 0) continue;
                int k = s * sign;
                if (k < -(n - 1) / 2 || k > n / 2) continue;   // poucos itens: sem item repetido
                int i = base + k;
                const std::string &id = filters[mod(i, n)];
                float off = i - fpos, a = std::fabs(off), cx, topo;
                int lado;
                lugar(off, lado, cx, topo);
                if (cx + lado / 2.0f < 0 || cx - lado / 2.0f > G.W) continue;
                if (Fileira::ehDisco(id) && showCovers && !coverOf(discoJogo).empty()) {   // o Disco com capa: a capa
                    desenharCapaDisco(cx, topo, lado, Fileira::brilho(off));
                    continue;
                }
                bool sel = a < 0.5f;   // o do meio: a borda do pedestal passa para o que chega na metade do deslize
                float seg = fAnimando ? (i == fGiroIdx ? fGiroSai : 0) : (i == falvo ? fGiro : 0);
                float yaw = Fileira::yaw(off, seg, true);
                const MiniTex &m = (a >= 1 || (!fAnimando && seg == 0)) ? miniParada(id, lado, ss, yaw, sel)
                                   : fAnimando ? miniRedesenhada(miniDeslize[deslize++ & 1], id, lado, ss, yaw, sel, cap)
                                               : miniRedesenhada(miniGiro, id, lado, ss, yaw, sel, cap);
                mostrarMini(m, cx, topo, lado, Fileira::brilho(off) * (contarLista(id) > 0 ? 1 : Fileira::BRILHO_VAZIO));
            }
    }
    topBar(nullptr, &fid);
    titleBar(nullptr, &fid);
    hintBar();
}

// ------------------------------------------------------------------ detalhes (Y), como o Home.showDetails

static bool details = false;

static std::string sizeText(long long b) {
    char s[32];
    if (b >= 1024LL * 1024 * 1024) snprintf(s, sizeof s, "%.1f GB", b / 1073741824.0);
    else if (b >= 1024 * 1024) snprintf(s, sizeof s, "%.1f MB", b / 1048576.0);
    else snprintf(s, sizeof s, "%lld KB", (b + 1023) / 1024);
    return s;
}

static void drawDetails() {
    const Game *g = current();
    if (!details || !g) return;
    float u = G.u;
    G.fillRect(0, 0, float(G.W), float(G.H), 0xA0000000);
    std::vector<std::string> L;
    L.push_back("Console: " + g->sys->name + "     Emulador: " + emuNome(g->sys) +
                (nucleos(g->sys->id).size() > 1 ? "   (X troca)" : ""));
    Meta::Info m;
    bool has = Meta::get(g->key(), m);
    if (has && (!m.year.empty() || !m.dev.empty() || !m.genre.empty())) {
        std::string s;
        if (!m.year.empty()) s += "Ano: " + m.year + "     ";
        if (!m.dev.empty()) s += "Empresa: " + m.dev + "     ";
        if (!m.genre.empty()) s += "Gênero: " + Meta::genrePt(m.genre);
        L.push_back(s);
    } else {
        L.push_back(has ? "Ano, empresa e gênero: sem dados para este jogo" : "Procurando os dados do jogo...");
    }
    if (has && !m.name.empty() && m.name != g->title) L.push_back("Versão: " + m.name);
    L.push_back("");
    struct stat st;
    std::string f = "Arquivo: " + g->file;
    if (stat((g->dir + "/" + g->file).c_str(), &st) == 0) f += "  (" + sizeText(st.st_size) + ")";
    L.push_back(f);
    L.push_back("Pasta: " + g->dir);
    L.push_back("");
    int n = plays(*g);
    L.push_back(n == 0 ? "Ainda não jogado" : (n == 1 ? "Jogado 1 vez" : "Jogado " + std::to_string(n) + " vezes"));
    L.push_back(std::string("Favorito: ") + (isFav(*g) ? "sim" : "não") + "  (o botão X marca e desmarca)");
    {
        std::string cs;
        for (auto &c : colecoes()) if (naColecao(c, *g)) cs += (cs.empty() ? "" : ", ") + c;
        L.push_back("Coleções: " + (cs.empty() ? std::string("nenhuma") : cs) + "  (A escolhe)");
    }
    float w = std::min(G.W - 40 * u, 430 * u), lh = 13 * u, h = 44 * u + L.size() * lh;
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    G.roundRect(x, y, w, h, 8 * u, 0xF2202329);
    G.roundRectStroke(x, y, w, h, 8 * u, std::max(1.0f, u), alpha(accent(g->sys->color), 0xC0));
    T.draw(g->title, x + 14 * u, y + 16 * u, 13, true, 0xFFFFFFFF, 0, w - 28 * u);
    for (size_t i = 0; i < L.size(); i++)
        T.draw(L[i], x + 14 * u, y + 34 * u + i * lh, 9, false, 0xFFDDE1E8, 0, w - 28 * u);
    T.draw("B fecha", x + w - 14 * u, y + h - 10 * u, 8, false, 0x99FFFFFF, 2);
}

// ------------------------------------------------------------------ painel Sistema (Select), como o Home.buildOptions

enum { OPT_PERFIL, OPT_JOGOS, OPT_ARQUIVOS, OPT_ENERGIA, OPT_THEME, OPT_FONTE, OPT_ANIM, OPT_COVERS, OPT_BG, OPT_ENGINE, OPT_VOLUME, OPT_REDE, OPT_BLUETOOTH, OPT_SAMBA, OPT_SSH, OPT_CONTROLE, OPT_HELP, OPT_BIOS, OPT_ATUALIZAR, OPT_INSTALL, OPT_INFO, OPT_GRATIS, OPT_BACKUP, OPT_EJETAR, OPT_AUTOUPD, OPT_REBOOT, OPT_OFF,
       OPT_ORDENAR, OPT_VAZIOS, OPT_CAPAS, OPT_LIMPAR, OPT_RESUME, OPT_FILTRO, OPT_PROPORCAO, OPT_RUNAHEAD, OPT_FPS, OPT_NUCLEO, OPT_RELOGIO, OPT_ENVIAR, OPT_PADRAO, OPT_PROTECAO, OPT_DESLIGAR, OPT_MUSICA, OPT_SONS, OPT_SUSPENDER, OPT_SHADER_SIS, OPT_MOLDURA, OPT_ONLINE, OPT_FUSO, OPT_CONQUISTAS, OPT_SYNC, OPT_DESEMPENHO, OPT_IDIOMA, OPT_CENTRAL, OPT_INICIO, OPT_COUNT };
static bool sysOpen = false;

// Painel em secoes, como o menu de ajustes de um console de mesa: o dia a dia primeiro, o tecnico no fim.
// (A bateria de testes conta as opcoes nesta ordem: tests/testar.sh, funcao opt.)
struct Secao { const char *nome; std::vector<int> opts; };
static const std::vector<Secao> SECOES = {
    {"JOGOS", {OPT_PERFIL, OPT_GRATIS, OPT_CENTRAL, OPT_JOGOS, OPT_ARQUIVOS, OPT_EJETAR, OPT_ORDENAR, OPT_VAZIOS, OPT_CAPAS, OPT_LIMPAR, OPT_BIOS, OPT_BACKUP}},
    {"JOGANDO", {OPT_RESUME, OPT_FILTRO, OPT_SHADER_SIS, OPT_MOLDURA, OPT_PROPORCAO, OPT_RUNAHEAD, OPT_FPS, OPT_NUCLEO, OPT_ONLINE, OPT_CONQUISTAS}},
    {"APARÊNCIA", {OPT_INICIO, OPT_THEME, OPT_FONTE, OPT_ANIM, OPT_COVERS, OPT_BG, OPT_PROTECAO}},
    {"CONTROLE E SOM", {OPT_CONTROLE, OPT_VOLUME, OPT_BLUETOOTH, OPT_MUSICA, OPT_SONS}},
    {"TELA E ENERGIA", {OPT_ENERGIA, OPT_DESLIGAR, OPT_RELOGIO, OPT_FUSO}},
    {"REDE", {OPT_REDE, OPT_SAMBA, OPT_SSH, OPT_ENVIAR, OPT_SYNC}},
    {"SISTEMA", {OPT_IDIOMA, OPT_ATUALIZAR, OPT_AUTOUPD, OPT_INSTALL, OPT_ENGINE, OPT_DESEMPENHO, OPT_HELP, OPT_INFO, OPT_PADRAO, OPT_SUSPENDER, OPT_REBOOT, OPT_OFF}},
};
static std::vector<int> painelLinhas;   // -(secao + 1) = titulo da secao; >= 0 = opcao
static std::vector<int> painelOpts;     // so as opcoes, na ordem da tela
static int optSel = 0;                  // opcao destacada (OPT_...)
static void montarPainel() {
    painelLinhas.clear();
    painelOpts.clear();
    for (size_t i = 0; i < SECOES.size(); i++) {
        painelLinhas.push_back(-int(i) - 1);
        for (int o : SECOES[i].opts) {
            // no ARM o cartao ja e o sistema (sem Instalar) e o aparelho nao suspende
            if (o == OPT_INSTALL && !Aparelho::podeInstalar(aparelho)) continue;
            if (o == OPT_SUSPENDER && !Aparelho::podeSuspender(aparelho)) continue;
            painelLinhas.push_back(o);
            painelOpts.push_back(o);
        }
    }
}
static int painelPos(int opt) {
    for (size_t i = 0; i < painelLinhas.size(); i++) if (painelLinhas[i] == opt) return int(i);
    return 0;
}
static const char *secaoDe(int opt) {
    for (auto &sc : SECOES) for (int o : sc.opts) if (o == opt) return sc.nome;
    return "";
}
static void painelMover(int d) {   // pula os titulos das secoes
    if (painelOpts.empty()) montarPainel();
    int n = int(painelOpts.size()), i = 0;
    while (i < n && painelOpts[i] != optSel) i++;
    optSel = painelOpts[(i + d + n) % n];
}
static bool restartMenu = false;
static std::string perfilNome();
static void abrirPerfis();
static int volume = -2;   // -2 ainda nao leu, -1 sem placa de som, 0..100
static std::string textTitle;                 // painel de texto (Como jogar, Informacoes)
static std::vector<std::string> textLines;
static int cpuPct = 0, memPct = 0, diskPct = 0;
static long long cpuTotal = 0, cpuIdle = 0;
static Uint32 barsAt = 0;

// Motor grafico: os desenhos que o SDL tem neste sistema (lidos na hora, so aparece o que existe)
static std::string engineNow;                 // o que esta desenhando agora
static std::string engineWant;                // escolhido no painel (vale ao reabrir)
static std::vector<std::string> engines() {
    std::vector<std::string> v;
    for (int i = 0; i < SDL_GetNumRenderDrivers(); i++) {
        SDL_RendererInfo ri;
        if (SDL_GetRenderDriverInfo(i, &ri) == 0) v.push_back(ri.name);
    }
    return v;
}
static std::string engineName(const std::string &id) {
    if (id == "opengles2") return "GPU (OpenGL ES)";
    if (id == "opengles") return "GPU (OpenGL ES 1)";
    if (id == "opengl") return "GPU (OpenGL)";
    if (id == "vulkan") return "GPU (Vulkan)";
    if (id == "software") return "CPU (sem placa de vídeo)";
    return id;
}

static void readUsage() {
    std::ifstream st("/proc/stat");
    std::string cpu;
    long long v[8] = {0}, total = 0;
    st >> cpu;
    for (int i = 0; i < 8; i++) { st >> v[i]; total += v[i]; }
    long long idle = v[3] + v[4], dt = total - cpuTotal, di = idle - cpuIdle;
    cpuPct = dt > 0 ? int(100 - di * 100 / dt) : 0;
    cpuTotal = total;
    cpuIdle = idle;
    std::ifstream mi("/proc/meminfo");
    std::string k;
    long long val, memTotal = 0, memAvail = 0;
    std::string unit;
    while (mi >> k >> val >> unit) {
        if (k == "MemTotal:") memTotal = val;
        if (k == "MemAvailable:") memAvail = val;
    }
    memPct = memTotal > 0 ? int((memTotal - memAvail) * 100 / memTotal) : 0;
    struct statvfs fs;
    diskPct = statvfs(ROMS.c_str(), &fs) == 0 && fs.f_blocks ? int(100 - fs.f_bavail * 100 / fs.f_blocks) : 0;
}

static const char *FONTES[] = {"Normal", "Grande", "Maior"};
static int nivelFonte() { return std::max(0, std::min(2, atoi(prefs["fonte"].c_str()))); }
static float escalaFonte() { return nivelFonte() == 2 ? 1.3f : nivelFonte() == 1 ? 1.15f : 1.0f; }

static std::string emuNome(const Sys *s, const std::string &core);

static std::string optLabel(int i) {
    switch (i) {
    case OPT_ORDENAR: return std::string("Ordenar jogos:   ‹ ") + ORDENS[ordemAtual()] + " ›";
    case OPT_VAZIOS: return std::string("Consoles vazios:   ‹ ") + (prefLigada("vazios", false) ? "Mostrar" : "Esconder") + " ›";
    case OPT_CAPAS: return "Capas e dados dos jogos:   baixar de novo";
    case OPT_LIMPAR: return "Limpar \"Continuar jogando\"";
    case OPT_RESUME: return std::string("Voltar de onde parou:   ‹ ") + (prefLigada("resume", true) ? "Ligado" : "Desligado") + " ›";
    case OPT_FILTRO: return std::string("Filtro de imagem:   ‹ ") + FILTROS_IMG[filtroImg()] + " ›";
    case OPT_PROPORCAO: return std::string("Proporção da imagem:   ‹ ") + PROPORCOES[proporcao()] + " ›";
    case OPT_RUNAHEAD: return std::string("Menos atraso nos controles:   ‹ ") + (prefLigada("runahead", false) ? "Ligado" : "Desligado") + " ›";
    case OPT_FPS: return std::string("Mostrar FPS no jogo:   ‹ ") + (prefLigada("fps", false) ? "Sim" : "Não") + " ›";
    case OPT_NUCLEO: {
        const Game *g = current();
        if (!g) return "Emulador do console:   (escolha um jogo)";
        return "Emulador do " + g->sys->name + ":   ‹ " + emuNome(g->sys) + " ›";
    }
    case OPT_RELOGIO: return std::string("Relógio:   ‹ ") + (prefs["relogio"] == "12" ? "12 h (AM/PM)" : "24 h") + " ›";
    case OPT_FUSO: return std::string("Fuso horário:   ‹ ") + FUSOS[fusoIdx()].nome + " ›";
    case OPT_IDIOMA: return std::string("Idioma / Language:   ‹ ") + (prefs["idioma"] == "en" ? "English" : "Português") + " ›";
    case OPT_CONQUISTAS:
        return isFile(CONQ_CFG) ? "Conquistas (RetroAchievements):   " + prefs["conq_user"] + "   (A desliga)"
                                : std::string("Conquistas (RetroAchievements):   Desligadas   (A entra)");
    case OPT_SYNC: return syncLigado() ? "Saves sincronizados:   ‹ Ligado ›   http://" + ipAddr() + ":8384"
                                       : std::string("Saves sincronizados:   ‹ Desligado ›");
    case OPT_DESEMPENHO:
        return std::string(Aparelho::texto(aparelho, "Desempenho deste PC:", "Desempenho deste aparelho:")) + "   ‹ " +
               DESEMPENHO[desempenhoIdx()] + " ›";
    case OPT_SHADER_SIS: {
        const Game *g = current();
        if (!g) return "Filtro por console:   escolha um jogo no carrossel";
        return "Filtro do " + g->sys->name + ":   ‹ " + SHADERS[shaderSis(g->sys->id)].nome + " ›";
    }
    case OPT_MOLDURA: return std::string("Moldura em volta do jogo:   ‹ ") + (prefLigada("moldura", false) ? "Ligada" : "Desligada") + " ›";
    case OPT_ONLINE:
        if (onlineIdx() == 2) return "Jogar online:   ‹ Entrar em " + (prefs["online_ip"].empty() ? std::string("(aperte A)") : prefs["online_ip"]) + " ›";
        return std::string("Jogar online:   ‹ ") + ONLINE[onlineIdx()] + " ›";
    case OPT_ENVIAR: return "Enviar jogos do PC:   http://" + ipAddr() + ":" + std::to_string(Envio::PORT);
    case OPT_PADRAO: return "Voltar tudo ao padrão";
    case OPT_MUSICA: {
        size_t n = musicas().size();
        return std::string("Música do menu:   ‹ ") + (prefs["musica"] == "1" ? "Ligada" : "Desligada") + " ›" +
               (n ? "   (" + std::to_string(n) + (n == 1 ? " música)" : " músicas)") : "   (pasta music vazia)");
    }
    case OPT_SONS: return std::string("Sons do menu:   ‹ ") + (prefs["sons"] != "0" ? "Ligados" : "Desligados") + " ›";
    case OPT_SUSPENDER: return "Suspender (continua de onde parou)";
    case OPT_PROTECAO: { int m = PROTECAO_MIN[protecaoIdx()]; return std::string("Proteção de tela:   ‹ ") + (m ? std::to_string(m) + " min" : "Desligada") + " ›"; }
    case OPT_DESLIGAR: {
        int m = DESLIGAR_MIN[desligarIdx()];
        return std::string("Desligar sozinho:   ‹ ") + (m == 0 ? "Nunca" : m < 60 ? std::to_string(m) + " min" : std::to_string(m / 60) + " h") + " parado ›";
    }
    case OPT_PERFIL: return "Perfil:   " + perfilNome() + "   (A troca)";
    case OPT_ENERGIA: return energiaDisponivel() ? std::string("Energia:   ‹ ") + ENERGIA[energia] + " ›"
                                                 : Aparelho::texto(aparelho, "Energia:   (fixa neste computador)", "Energia:   (fixa neste aparelho)");
    case OPT_JOGOS: return "Trazer jogos do pen drive";
    case OPT_ARQUIVOS: return "Gerenciador de arquivos";
    case OPT_GRATIS: return "Jogos grátis";
    case OPT_CENTRAL: {
        int n = Central::andando();
        return n ? "Downloads e cópias   (" + std::to_string(n) + " chegando)" : std::string("Downloads e cópias");
    }
    case OPT_BACKUP: return "Cópia dos saves no pen drive";
    case OPT_EJETAR: return "Ejetar pen drive";
    case OPT_AUTOUPD: return std::string("Atualizar sozinho:   ‹ ") + (prefs["autoupd"] == "1" ? "Ligado" : "Desligado") + " ›";
    case OPT_FONTE: return std::string("Tamanho do texto:   ‹ ") + FONTES[nivelFonte()] + " ›";
    case OPT_INICIO: return std::string("Tela inicial:   ‹ ") + (inicioConsoles() ? "Consoles" : "Todos os jogos") + " ›";
    case OPT_THEME: return std::string("Tema:   ‹ ") + temaNome() + " ›   (A: imagem)";
    case OPT_ANIM: return std::string("Animações:   ‹ ") + (ANIM_MS < 200 ? "Rápidas" : "Normais") + " ›";
    case OPT_COVERS: return std::string("Capas dos jogos:   ‹ ") + (showCovers ? "Mostrar" : "Ocultar") + " ›";
    case OPT_BG: return std::string("Fundo do jogo:   ‹ ") + (showBackdrop ? "Mostrar" : "Ocultar") + " ›";
    case OPT_ENGINE:
        return "Motor gráfico:   ‹ " + engineName(engineWant) + " ›" + (engineWant != engineNow ? "   A aplica" : "");
    case OPT_VOLUME: return volume < 0 ? "Volume:   (sem placa de som)" :
                            std::string("Volume:   ‹ ") + (volume == 0 ? "mudo" : std::to_string(volume) + "%") + " ›   A testa";
    case OPT_REDE: return "Rede e Wi-Fi";
    case OPT_BLUETOOTH: return "Bluetooth (controles sem fio)";
    case OPT_SAMBA: return std::string("Pasta na rede do Windows:   ‹ ") + (servico("samba", "on") ? "Ligada" : "Desligada") + " ›";
    case OPT_SSH: return std::string("Acesso remoto (SSH):   ‹ ") + (servico("ssh", "off") ? "Ligado" : "Desligado") + " ›";
    case OPT_CONTROLE: return "Configurar controle";
    case OPT_HELP: return "Como jogar (botões)";
    case OPT_BIOS: return "BIOS dos consoles";
    case OPT_ATUALIZAR: return "Atualizar o ScrapCade OS";
    case OPT_INSTALL: return "Instalar no disco do computador";
    case OPT_INFO: return "Informações do sistema";
    case OPT_REBOOT: return "Reiniciar";
    case OPT_OFF: return "Desligar";
    }
    return "";
}

static void drawBar(const std::string &name, int pct, float x, float y, float w) {
    float u = G.u, h = 7 * u;
    T.draw(name, x, y + h / 2, 8.5f, false, 0xFF5E6269);
    float bx = x + 46 * u, bw = w - 46 * u - 30 * u;
    G.roundRect(bx, y, bw, h, h / 2, 0xFFE3E5E8);
    if (pct > 0) G.roundRect(bx, y, std::max(h, bw * std::min(pct, 100) / 100.0f), h, h / 2, pct > 85 ? 0xFFE0564A : 0xFF2CCF9A);
    T.draw(std::to_string(pct) + "%", x + w, y + h / 2, 8.5f, true, 0xFF2B2E33, 2);
}

// Painel branco com faixa cinza no alto, como o whitePanel do iChroma. Devolve o y do corpo.
static float whitePanel(const std::string &title, float x, float y, float w, float h) {
    float u = G.u, th = 22 * u;
    G.fillRect(0, 0, float(G.W), float(G.H), 0x99000000);
    G.fillRect(x, y, w, h, 0xFFFFFFFF);
    G.fillRect(x, y, w, th, 0xFF4A4D52);
    T.draw(title, x + 12 * u, y + th / 2, 13, false, 0xFFFFFFFF);
    return y + th;
}

static void panelHints(const char *const *H, int n, float x, float y, float w) {
    float u = G.u, s = 13 * u, cx = x + 12 * u, cy = y - 11 * u;
    G.fillRect(x, y - 22 * u, w, 22 * u, 0xFFF1F2F4);
    for (int i = 0; i < n; i += 2) {
        std::stringstream ss(H[i]);
        std::string k;
        while (ss >> k) {
            if (SDL_Texture *t = image(DATA + "/botoes/" + k + ".png")) {
                SDL_FRect d{cx, cy - s / 2, s, s};
                SDL_RenderCopyF(G.r, t, nullptr, &d);
            }
            cx += s + u;
        }
        T.draw(H[i + 1], cx + 2 * u, cy, 8.5f, false, 0xFF5E6269);
        cx += 2 * u + T.width(H[i + 1], 8.5f, false) + 12 * u;
    }
}

static std::string ipAddr();

static const char *optAjuda(int o) {
    switch (o) {
    case OPT_ORDENAR: return "Ordem dos jogos no carrossel: pelo nome, pelo ano (os sem ano ficam no fim), pelos mais jogados ou pelos últimos que você abriu.";
    case OPT_VAZIOS: return "Mostrar: os consoles sem jogo também aparecem nos filtros LB/RB. Esconder: só os consoles que têm jogo.";
    case OPT_CAPAS: return "Procura de novo, na internet, as capas e os dados dos jogos que ficaram sem. Bom depois de ligar a rede ou de arrumar o nome de um jogo.";
    case OPT_LIMPAR: return "Esvazia a lista \"Continuar jogando\" (os últimos jogos abertos). Favoritos e saves não são mexidos.";
    case OPT_RESUME: return "Ligado: ao sair de um jogo o ponto é guardado, e na próxima vez ele continua dali. Desligado: o jogo sempre começa do início (os saves do próprio jogo continuam valendo).";
    case OPT_FILTRO: return "Nenhum: pixels como o console mostrava. Liso: suaviza a imagem. TV de tubo: linhas de varredura leves, como numa TV antiga.";
    case OPT_PROPORCAO: return "Original: a proporção que o console usava. 4:3: como numa TV antiga. Tela cheia: estica até as bordas. Escala inteira: pixels sempre do mesmo tamanho, sem borrar.";
    case OPT_RUNAHEAD: return "Ligado: o emulador adianta um quadro para o botão responder mais rápido, como no console de verdade. Gasta mais processador: desligue se o jogo engasgar.";
    case OPT_FPS:
        return Aparelho::texto(aparelho, "Mostra os quadros por segundo no canto do jogo. Útil para ver se o computador está dando conta.",
                               "Mostra os quadros por segundo no canto do jogo. Útil para ver se o aparelho está dando conta.");
    case OPT_NUCLEO: return "Troca o emulador do console do jogo selecionado, quando há mais de um (por exemplo Snes9x ou bsnes no Super Nintendo). Vale para todos os jogos desse console.";
    case OPT_RELOGIO: return "Formato da hora na barra de cima: 24 h (14:30) ou 12 h com AM e PM (02:30 PM).";
    case OPT_FUSO: return "Fuso do relógio. Brasília de fábrica; troque se você mora em outro fuso.";
    case OPT_IDIOMA: return "Escolhe o idioma do menu e do painel. Os nomes das pastas (Jogos novos, bios, roms) ficam iguais.";
    case OPT_CONQUISTAS: return "Conquistas dos jogos clássicos com a sua conta do retroachievements.org (crie no site; a senha você digita aqui, e o RetroArch troca por um código depois do primeiro jogo). Precisa de internet.";
    case OPT_SYNC: return "Ligado: os saves ficam iguais em outros aparelhos com Syncthing (PC, celular, outro ScrapCade). Para parear, abra o endereço no navegador de um aparelho da mesma rede e compartilhe a pasta \"ScrapCade saves\".";
    case OPT_DESEMPENHO: {
        static std::string t;
        std::string conta;
        int m = medirDesempenho(&conta);
        t = std::string("Medido no primeiro uso: ") + conta + " = " + DESEMPENHO[m] + ". Fraco usa os emuladores mais leves (Snes9x 2010, FCEUmm, PicoDrive, gpSP) e desliga o \"menos atraso\". A mede de novo.";
        return t.c_str();
    }
    case OPT_SHADER_SIS: return "Filtro só para o console do jogo selecionado (vale para todos os jogos dele). \"Igual aos outros\" usa o Filtro de imagem de cima. Os outros filtros do pacote ficam no menu do jogo (Select + X).";
    case OPT_MOLDURA: return "Ligada: uma moldura preenche as bordas pretas nos consoles de mesa (imagem 4:3). Nos portáteis a imagem fica como está.";
    case OPT_ONLINE: return "Hospedar: o próximo jogo abre esperando um amigo (porta 55435 liberada no roteador). Entrar: o próximo jogo conecta no IP do amigo. Os dois precisam do mesmo jogo e do mesmo emulador.";
    case OPT_ENVIAR: return "No PC ou no celular, na mesma rede, abra este endereço no navegador e arraste os jogos. Eles vão sozinhos para o console certo.";
    case OPT_MUSICA: return "Toca as músicas que você colocar na pasta music da SCRAP-DADOS (.ogg, .mp3, .flac ou .wav), em ordem sorteada, só no menu. O ScrapCade não traz músicas.";
    case OPT_SONS: return "Um som curto ao andar pelo carrossel, ao escolher e ao voltar.";
    case OPT_SUSPENDER: return "Desliga a tela e quase tudo, como um console em descanso. Ao apertar o botão de energia (ou abrir a tampa) volta exatamente onde estava. O botão de energia também abre este menu.";
    case OPT_PROTECAO: return "Parado no menu por esse tempo, a tela escurece e a logo com a hora muda de lugar devagar (a imagem não marca a TV). Qualquer botão volta, sem fazer nada.";
    case OPT_DESLIGAR:
        return Aparelho::texto(aparelho, "Parado no menu por esse tempo, o computador desliga sozinho (avisa 1 minuto antes; qualquer botão cancela). Jogando, nunca desliga.",
                               "Parado no menu por esse tempo, o aparelho desliga sozinho (avisa 1 minuto antes; qualquer botão cancela). Jogando, nunca desliga.");
    case OPT_PADRAO: return "Volta tema, filtros, opções de jogo e do menu ao padrão de fábrica. Favoritos, saves, perfis e jogos ficam como estão.";
    }
    if (o == OPT_GRATIS) return "Jogos que os autores liberaram de graça: de fãs, freeware e shareware (pode baixar, jogar e passar adiante). Com A o ScrapCade baixa da fonte oficial, confere e coloca no console certo.";
    if (o == OPT_EJETAR) return "Solta o pen drive com segurança antes de tirar (grava o que ainda faltava). Para usar de novo, tire e coloque.";
    if (o == OPT_BACKUP) return "Copia os saves, os perfis e as configurações para uma pasta ScrapCade-saves no pen drive, com a data. Se o pen drive do sistema estragar, os saves estão guardados.";
    if (o == OPT_AUTOUPD) return "Ligado: quando sai versão nova, o ScrapCade OS baixa sozinho enquanto você joga e só avisa para reiniciar. Desligado: só avisa, e você atualiza em Atualizar o ScrapCade OS.";
    if (o == OPT_ARQUIVOS) return "Copiar, mover, renomear e apagar jogos, saves, BIOS e o que mais estiver na SCRAP-DADOS, e copiar do pen drive. Apagar manda para a pasta Lixeira, de onde da para trazer de volta.";
    if (o == OPT_FONTE) return "Deixa as letras do ScrapCade maiores: bom para TV longe do sofá ou para quem enxerga pouco. Vale para o menu, o painel e os nomes dos jogos.";
    switch (o) {
    case OPT_PERFIL: return "Troca quem está jogando. Cada perfil tem os seus favoritos, saves, tema e preferências. A abre a tela \"Quem vai jogar?\".";
    case OPT_JOGOS: return "Abre os arquivos do pen drive aqui mesmo: escolha um jogo (ou uma pasta inteira) e ele vai para \"Jogos novos\". O ScrapCade leva cada jogo ao console certo, com capa e dados.";
    case OPT_ENERGIA: return "Economia: gasta menos bateria e esquenta menos, mas jogos pesados podem engasgar. Moderado: o meio-termo. Máximo: o processador sempre no talo, para PS2, GameCube e PSP.";
    case OPT_INICIO: return "Consoles: o menu abre na fileira de consoles, e o A mostra os jogos de cada um. Todos os jogos: abre direto no carrossel com tudo, como até a v0.22.";
    case OPT_THEME: return "Muda as cores, o fundo e o jeito das capas. Com A você escolhe uma imagem (do pen drive ou da SCRAP-DADOS) e ela vira o fundo de um tema seu.";
    case OPT_ANIM: return "Normais: o carrossel desliza suave. Rápidas: anda mais depressa, bom para listas grandes ou computadores mais fracos.";
    case OPT_COVERS: return "Mostrar: desenha a capa de cada jogo. Ocultar: só o nome e a cor do console, mais leve para computadores antigos.";
    case OPT_BG: return "Mostrar: a cena do jogo selecionado aparece borrada atrás do carrossel. Ocultar: fica só o fundo do tema.";
    case OPT_ENGINE: {   // explica a opcao que esta escolhida agora (muda ao passar com < >)
        std::string d;
        if (engineWant == "opengles2") d = "GPU (OpenGL ES): desenha pela placa de vídeo. É o mais suave na maioria dos computadores.";
        else if (engineWant == "opengl") d = "GPU (OpenGL): a placa de vídeo pelo OpenGL de PC. Experimente em placas NVIDIA e AMD antigas, ou se o OpenGL ES falhar.";
        else if (engineWant == "opengles") d = "GPU (OpenGL ES 1): para placas de vídeo bem antigas, que não têm o OpenGL ES 2.";
        else if (engineWant == "vulkan") d = "GPU (Vulkan): o mais moderno; pode ser o mais rápido em placas Intel e AMD recentes.";
        else if (engineWant == "software") d = "CPU: desenha tudo pelo processador, sem a placa de vídeo. Mais lento; use se a tela ficar preta, piscando ou com cores erradas.";
        else d = engineName(engineWant) + Aparelho::texto(aparelho, ": outro jeito de desenhar que este computador oferece.",
                                                          ": outro jeito de desenhar que este aparelho oferece.");
        static std::string txt;     // a funcao devolve const char*: o texto montado fica guardado aqui
        txt = d + (engineWant != engineNow ? " Aperte A para aplicar (o ScrapCade reabre)." : " É o que está em uso agora.");
        return txt.c_str();
    }
    case OPT_VOLUME: return "Volume de tudo: menu e jogos. A toca um som de teste para conferir as caixas ou o fone.";
    case OPT_REDE: return "Mostra o cabo de rede e as redes Wi-Fi. Escolha a sua e digite a senha com o teclado da tela. Com internet o ScrapCade acha capas e atualizações.";
    case OPT_BLUETOOTH: return "Pareia controles sem fio (PS4, PS5, Switch, Xbox) e fones. Coloque o controle em modo de pareamento antes.";
    case OPT_SAMBA: return "Ligada: a pasta dos jogos aparece na rede do Windows (\\\\ e o endereço IP). Dá para copiar jogos e saves direto pelo Explorador de Arquivos.";
    case OPT_SSH: return "Acesso pelo terminal de outro computador, para manutenção. Deixe desligado se não usa: é mais seguro.";
    case OPT_CONTROLE: return "Ensina ao ScrapCade os botões de um controle que ele não conhece (os genéricos). Aperte cada botão que aparecer na tela.";
    case OPT_HELP: return "Mostra os atalhos que valem em todo jogo: Select + Start sai (segurado 2 s fecha jogo travado), Select + X abre o menu do emulador, salvar e carregar.";
    case OPT_BIOS: return "Confere as BIOS de cada console (PS1, PS2, Saturn, DS...). Verde: certa. Vermelho: falta ou é o arquivo errado.";
    case OPT_ATUALIZAR: return "Procura a versão nova do ScrapCade na internet, baixa e confere. Jogos e saves não são mexidos, e se a nova não ligar ele volta sozinho para a anterior.";
    case OPT_INSTALL: return "Copia o ScrapCade para o HD ou SSD do computador, para ligar sem o pen drive. Na tela seguinte: apagar o disco inteiro ou instalar ao lado do Windows.";
    case OPT_INFO: return "Processador, placa de vídeo, memória, versão do ScrapCade e do kernel. Útil para pedir ajuda.";
    case OPT_REBOOT: return Aparelho::texto(aparelho, "Reinicia o computador.", "Reinicia o aparelho.");
    case OPT_OFF:
        return Aparelho::texto(aparelho, "Desliga o computador. Os saves já ficam guardados.", "Desliga o aparelho. Os saves já ficam guardados.");
    }
    return "";
}

// ---- idioma: frases de /usr/share/scrapcade/en.txt; troca a frase inteira ou os pedacos (das maiores para as menores)
namespace Idioma {
static std::vector<std::pair<std::string, std::string>> frases;
static std::unordered_map<std::string, std::string> feito;
static bool letra(unsigned char c) { return isalnum(c) || c >= 0x80; }
static std::string traduz(const std::string &s) {
    if (s.empty() || frases.empty()) return s;
    auto it = feito.find(s);
    if (it != feito.end()) return it->second;
    std::string r = s;
    for (auto &f : frases) {
        if (r == f.first) { r = f.second; break; }
        for (size_t p = r.find(f.first); p != std::string::npos; p = r.find(f.first, p)) {
            size_t q = p + f.first.size();
            bool ini = p == 0 || !letra((unsigned char)r[p - 1]) || !letra((unsigned char)f.first[0]);
            bool fim = q >= r.size() || !letra((unsigned char)r[q]) || !letra((unsigned char)f.first.back());
            if (ini && fim) { r.replace(p, f.first.size(), f.second); p += f.second.size(); }
            else p = q;
        }
    }
    if (feito.size() > 4000) feito.clear();
    feito[s] = r;
    return r;
}
static void carregar(bool ingles) {
    frases.clear();
    feito.clear();
    Envio::ingles = ingles;   // a pagina do celular segue o idioma do menu
    Envio::traduzNome = [](const std::string &s) { return traduz(s); };
    if (ingles) {
        std::ifstream in(DATA + "/en.txt");
        for (std::string l; std::getline(in, l);) {
            size_t t = l.find('\t');
            if (l.empty() || l[0] == '#' || t == std::string::npos) continue;
            frases.push_back({l.substr(0, t), l.substr(t + 1)});
        }
        std::stable_sort(frases.begin(), frases.end(), [](auto &a, auto &b) { return a.first.size() > b.first.size(); });
    }
    T.traduz = frases.empty() ? std::function<std::string(const std::string &)>() : traduz;
    T.clear();
}
}

// Texto corrido quebrado em linhas que cabem na largura
static float drawParagrafo(const std::string &t0, float x, float y, float w, float units, uint32_t col, float lh, float yMax) {
    std::string t = T.tr(t0);
    std::stringstream ss(t);
    std::string pal, linha;
    auto sai = [&] { if (!linha.empty() && y + lh / 2 < yMax) T.draw(linha, x, y + lh / 2, units, false, col); y += lh; linha.clear(); };
    while (ss >> pal) {
        std::string tenta = linha.empty() ? pal : linha + " " + pal;
        if (T.width(tenta, units, false) > w && !linha.empty()) { sai(); linha = pal; }
        else linha = tenta;
    }
    sai();
    return y;
}

static void drawSystem() {
    if (!sysOpen) return;
    if (painelLinhas.empty()) montarPainel();
    float u = G.u, w = std::min(G.W - 24.0f * u, 440 * u * T.escala);   // letra maior: painel mais largo
    float rowH = 15 * u, passo = rowH + 1.6f * u;
    // secoes e opcoes numa lista so: mostra as linhas que cabem e rola junto com a selecao
    int total = int(painelLinhas.size());
    int vis = std::max(6, std::min(total, int((G.H - 110 * u) / passo)));
    int first = std::max(0, std::min(total - vis, painelPos(optSel) - vis / 2));
    float h = 22 * u + 10 * u + vis * passo + 14 * u + 22 * u;
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    float top = whitePanel("Sistema", x, y, w, h) + 8 * u;
    float lx = x + 12 * u, lw = (w - 24 * u) * 0.55f, rx = lx + lw + 14 * u, rw = x + w - 12 * u - rx;
    T.draw(secaoDe(optSel), lx, top + 5 * u, 11, false, 0xFF2B2E33);
    if (first > 0) T.draw("▲", lx + lw, top + 5 * u, 8, false, 0xFF5E6269, 2);
    if (first + vis < total) T.draw("▼", lx + lw, top + 13 * u + vis * passo + 3 * u, 8, false, 0xFF5E6269, 2);
    for (int i = first; i < first + vis && i < total; i++) {
        float ry = top + 13 * u + (i - first) * passo;
        int o = painelLinhas[i];
        if (o < 0) {   // titulo da secao: letra pequena cinza com um fio embaixo
            G.fillRect(lx, ry + rowH - 1.5f * u, lw, std::max(1.0f, u * 0.6f), 0xFFD5D8DC);
            T.draw(SECOES[-o - 1].nome, lx + 2 * u, ry + rowH / 2 + u, 7.5f, true, 0xFF8A9099);
            continue;
        }
        G.fillRect(lx, ry, lw, rowH, o == optSel ? 0xFF2CCF9A : 0xFF4A4D52);
        T.draw(optLabel(o), lx + 8 * u, ry + rowH / 2, 9.5f, false, 0xFFFFFFFF, 0, lw - 16 * u);
    }
    float ry = top + 5 * u;
    T.draw("Endereço IP", rx, ry, 11, false, 0xFF2B2E33);
    T.draw(ipAddr(), rx, ry + 14 * u, 10, false, 0xFF5E6269, 0, rw);
    ry += 34 * u;
    T.draw("Enviar jogos do PC", rx, ry, 11, false, 0xFF2B2E33);
    T.draw("http://" + ipAddr() + ":" + std::to_string(Envio::PORT), rx, ry + 14 * u, 9.5f, false, 0xFF5E6269, 0, rw);
    ry += 34 * u;
    T.draw("Uso do sistema", rx, ry, 11, false, 0xFF2B2E33);
    if (SDL_GetTicks() - barsAt > 1000) { readUsage(); barsAt = SDL_GetTicks(); }
    drawBar("CPU", cpuPct, rx, ry + 12 * u, rw);
    drawBar("Memória", memPct, rx, ry + 25 * u, rw);
    drawBar("Disco", diskPct, rx, ry + 38 * u, rw);
    // o que a opcao destacada faz
    ry += 58 * u;
    G.fillRect(rx, ry - 6 * u, rw, std::max(1.0f, u * 0.6f), 0xFFE3E5E8);
    T.draw("Sobre esta opção", rx, ry + 4 * u, 11, false, 0xFF2B2E33);
    drawParagrafo(optAjuda(optSel), rx, ry + 12 * u, rw, 9, 0xFF5E6269, 12.5f * u, y + h - 24 * u);
    static const char *H[] = {"ud", "escolher", "lr", "mudar", "a", "abrir", "b", "fechar"};
    panelHints(H, 8, x, y + h, w);
}

// Caixa "tem certeza?" generica: A faz, B cancela
static std::string confTitulo, confTexto;
static std::function<void()> confAcao;
static void abrirConfirmacao(const std::string &t, const std::string &x, std::function<void()> f) { confTitulo = t; confTexto = x; confAcao = f; }
static void drawConfirmacao() {
    if (confTitulo.empty()) return;
    float u = G.u, w = std::min(G.W - 24.0f * u, 380 * u * T.escala), lh = 12.5f * u * T.escala;
    float h = 22 * u + 12 * u + 4 * lh + 10 * u + 22 * u;
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    float top = whitePanel(confTitulo, x, y, w, h) + 12 * u;
    drawParagrafo(confTexto, x + 14 * u, top, w - 28 * u, 9.5f, 0xFF2B2E33, lh, y + h - 24 * u);
    static const char *H[] = {"a", "sim", "b", "não"};
    panelHints(H, 4, x, y + h, w);
}

static void drawProtecao() {
    if (!protecaoOn) return;
    G.fillRect(0, 0, float(G.W), float(G.H), 0xFF000000);
    // modo atracao (como os fliperamas parados): a cena de um jogo sorteado a cada 10 s, escurecida, com nome e console
    static long cenaVez = -1;
    static SDL_Texture *cena = nullptr;
    static std::string cenaNome, cenaSis;
    long vez = long(time(nullptr) / 10);
    if (vez != cenaVez) {
        cenaVez = vez;
        if (cena) { SDL_DestroyTexture(cena); cena = nullptr; }
        std::vector<const Game *> com;
        for (auto &g : all) if (!coverOf(g, "-fundo").empty()) com.push_back(&g);
        if (!com.empty()) {
            const Game *g = com[(unsigned(vez) * 2654435761u) % com.size()];
            cena = IMG_LoadTexture(G.r, coverOf(*g, "-fundo").c_str());
            cenaNome = g->title;
            cenaSis = g->sys->name;
        }
    }
    if (cena) {
        int cw = 0, chh = 0;
        SDL_QueryTexture(cena, nullptr, nullptr, &cw, &chh);
        float esc = std::max(G.W / float(std::max(1, cw)), G.H / float(std::max(1, chh)));
        SDL_FRect d{(G.W - cw * esc) / 2, (G.H - chh * esc) / 2, cw * esc, chh * esc};
        SDL_SetTextureColorMod(cena, 110, 110, 110);
        SDL_RenderCopyF(G.r, cena, nullptr, &d);
        float u = G.u;
        G.fillRect(0, G.H - 46 * u, float(G.W), 46 * u, 0x99000000);
        T.draw(cenaNome, 18 * u, G.H - 30 * u, 13, true, 0xFFFFFFFF, 0, G.W * 0.6f);
        T.draw(cenaSis, 18 * u, G.H - 13 * u, 9, false, 0xFFB8BEC8, 0);
    }
    float u = G.u, lw = 300 * u, lh = lw * 200 / 1489;   // logo de pixel (1489x200)
    unsigned semente = unsigned(time(nullptr) / 10);   // muda de lugar a cada 10 s
    semente = semente * 1103515245u + 12345u;
    float x = float(semente % 1000) / 1000 * std::max(1.0f, G.W - lw - 40 * u) + 20 * u;
    semente = semente * 1103515245u + 12345u;
    float y = float(semente % 1000) / 1000 * std::max(1.0f, G.H - lh - 60 * u) + 20 * u;
    if (SDL_Texture *t = image(DATA + "/web/logo.png")) {
        SDL_FRect d{x, y, lw, lh};
        SDL_RenderCopyF(G.r, t, nullptr, &d);
    }
    time_t now = time(nullptr);
    tm lt;
    localtime_r(&now, &lt);
    char hora[16];
    strftime(hora, sizeof hora, prefs["relogio"] == "12" ? "%I:%M %p" : "%H:%M", &lt);
    T.draw(hora, x + lw / 2, y + lh + 18 * u, 16, true, 0xCCFFFFFF, 1);
}

static void drawEnergia() {
    if (!energiaMenu) return;
    float u = G.u, w = std::min(G.W - 24.0f * u, 300 * u * T.escala), rh = 17 * u * T.escala;
    const int n = energiaN(), p = energiaPrimeira();   // no ARM, sem o Suspender
    float h = 22 * u + 8 * u + n * rh + 8 * u + 22 * u, x = (G.W - w) / 2, y = (G.H - h) / 2;
    float top = whitePanel("Energia", x, y, w, h) + 8 * u;
    for (int i = 0; i < n; i++) {
        bool sel = energiaMenu - 1 == i;
        if (sel) G.fillRect(x, top + i * rh, w, rh, 0xFF2FD09A);
        T.draw(ENERGIA_OPCOES[p + i], x + 14 * u, top + i * rh + rh / 2, 10, sel, 0xFF2B2E33);
    }
    static const char *H[] = {"ud", "escolher", "a", "fazer", "b", "cancelar"};
    panelHints(H, 6, x, y + h, w);
}

static void drawTextPanel() {
    if (textTitle.empty()) return;
    float u = G.u, w = std::min(G.W - 24.0f * u, 460 * u), lh = 12.5f * u;
    float h = 22 * u + 16 * u + textLines.size() * lh + 22 * u;
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    float top = whitePanel(textTitle, x, y, w, h) + 12 * u;
    for (size_t i = 0; i < textLines.size(); i++) {
        // tela de BIOS: verde = certo, vermelho = falta ou arquivo errado, ambar = opcional
        const std::string &l = textLines[i];
        uint32_t c = l.rfind("✓", 0) == 0 ? 0xFF1E9C4A : l.rfind("✗", 0) == 0 ? 0xFFD0362B
                   : l.rfind("•", 0) == 0 ? 0xFFB7791F : 0xFF2B2E33;
        T.draw(l, x + 14 * u, top + i * lh + lh / 2, 9, false, c, 0, w - 28 * u);
    }
    static const char *H[] = {"b", "voltar"};
    panelHints(H, 2, x, y + h, w);
}

static std::string firstLine(const char *path, const char *key) {
    std::ifstream in(path);
    std::string l;
    while (std::getline(in, l))
        if (l.compare(0, strlen(key), key) == 0) {
            size_t c = l.find(':');
            std::string v = c == std::string::npos ? l : l.substr(c + 1);
            while (!v.empty() && (v[0] == ' ' || v[0] == '\t')) v.erase(0, 1);
            return v;
        }
    return "";
}

static std::string coreEscolhido(const std::string &id);
static std::string emuNome(const Sys *s, const std::string &core);
static void openInfo() {
    struct utsname un;
    uname(&un);
    long long kbTotal = 0, kbAvail = 0;
    {
        std::ifstream mi("/proc/meminfo");
        std::string k, unit;
        long long v;
        while (mi >> k >> v >> unit) {
            if (k == "MemTotal:") kbTotal = v;
            if (k == "MemAvailable:") kbAvail = v;
        }
    }
    struct statvfs fs;
    double freeG = 0, totG = 0;
    if (statvfs(ROMS.c_str(), &fs) == 0) {
        freeG = double(fs.f_bavail) * fs.f_frsize / 1073741824.0;
        totG = double(fs.f_blocks) * fs.f_frsize / 1073741824.0;
    }
    double up = 0;
    std::ifstream("/proc/uptime") >> up;
    std::string emus;   // so os emuladores instalados nesta versao (a de 32 bits tem os leves)
    for (auto &s : SYSTEMS) {
        std::string c = coreEscolhido(s.id);
        bool tem = s.id == "ports" || s.id == "halflife" || (!c.empty() && isFile("/usr/lib/libretro/" + c + "_libretro.so"));
        std::string e = tem ? emuNome(&s) : "";
        if (!e.empty() && emus.find(e) == std::string::npos) emus += (emus.empty() ? "" : ", ") + e;
    }
    std::string ver = firstLine("/etc/os-release", "VERSION=");
    ver.erase(std::remove(ver.begin(), ver.end(), '"'), ver.end());
    if (!ver.empty() && ver[0] == '=') ver.erase(0, 1);
    char buf[160];
    textTitle = "Informações do sistema";
    textLines.clear();
    if (!aparelho.modelo.empty()) textLines.push_back("Aparelho: " + aparelho.modelo);   // ARM: o modelo da placa
    textLines.push_back("Processador: " + (aparelho.arm ? aparelho.processador : firstLine("/proc/cpuinfo", "model name")) +
                        "  (" +
                        std::to_string(sysconf(_SC_NPROCESSORS_ONLN)) + " núcleos)");
    textLines.push_back("Vídeo: " + (glName.empty() ? std::string("desenho por software") : glName));
    snprintf(buf, sizeof buf, "Memória: %lld MB livres de %lld MB", kbAvail / 1024, kbTotal / 1024);
    textLines.push_back(buf);
    snprintf(buf, sizeof buf, "Disco dos jogos: %.1f GB livres de %.1f GB", freeG, totG);
    textLines.push_back(buf);
    textLines.push_back("Tela: " + std::to_string(G.W) + " x " + std::to_string(G.H) + "     Rede: " + ipAddr());
    snprintf(buf, sizeof buf, "  •  ligado há %d min", int(up / 60));
    textLines.push_back("Sistema: ScrapCade OS v" + ver.substr(ver.find('=') + 1) + " (Linux " + un.release + ")" + buf);
    textLines.push_back("Jogos: " + std::to_string(all.size()) + ", em " + ROMS);
    textLines.push_back("Emuladores: " + emus);
    textLines.push_back("");
    textLines.push_back("Botões: Xelu's Free Controller Prompts (CC0)  •  Logos: es-theme-carbon");
    textLines.push_back("Capas: libretro-thumbnails  •  Dados dos jogos: libretro-database e FBNeo");
}

static void openHelp() {
    textTitle = "Como jogar (botões)";
    bool consoles = inicioConsoles();   // Tela inicial em Consoles: a fileira e as listas de cada console
    if (consoles)
        textLines = {
            "Na fileira de consoles:",
            "   Direcional ou analógico: escolher        A: ver os jogos",
            "   LB / RB: pular 5        Start: continuar jogando",
            "Nos jogos:",
            "   Direcional ou analógico: escolher o jogo        A: jogar",
            "   X: marcar ou desmarcar favorito        Y: detalhes do jogo",
            "   B: voltar para a fileira        LB / RB: outro console",
            "   Select: este painel Sistema",
        };
    else
        textLines = {
            "No menu:",
            "   Direcional ou analógico: escolher o jogo        A: jogar",
            "   X: marcar ou desmarcar favorito        Y: detalhes do jogo",
            "   LB / RB: filtrar (Todos, Favoritos, Mais jogados, cada console)",
            "   Select: este painel Sistema",
        };
    std::vector<std::string> resto = {
        "",
        "Durante o jogo:",
        "   Select + Start: sair do jogo (salva sozinho e continua de onde parou)",
        "   Travou? Segure Select + Start por 2 segundos",
        "   Select + X: menu do emulador     Select + RB / LB: salvar / carregar",
        "",
        consoles ? "No teclado: setas, Enter (A), Esc (B), F (favorito), D (detalhes),"
                 : "No teclado: setas, Enter (jogar), F (favorito), D (detalhes),",
        consoles ? "Q / E (LB / RB), C (Start), Tab (Sistema)." : "Q / E (filtrar), Tab (Sistema), Esc (voltar).",
        "",
        "Jogos novos: no navegador do PC ou celular, abra http://" + ipAddr() + ":" + std::to_string(Envio::PORT),
        "e arraste os jogos. Eles vão sozinhos para o console certo, com capa e dados.",
    };
    textLines.insert(textLines.end(), resto.begin(), resto.end());
}

static void powerOff(bool restart) {
    toast(restart ? "Reiniciando..." : "Desligando...", 10000);
    sync();
    // o init do BusyBox fecha os servicos e desmonta os discos antes de desligar. No ARM quem reinicia e o tos-atualizar:
    // com uma versao nova esperando no cartao, a proxima partida e a tentativa unica dela
    const char *cmd = !restart ? "/sbin/poweroff" : aparelho.arm ? "/usr/bin/tos-atualizar reiniciar" : "/sbin/reboot";
    if (system(cmd) != 0) reboot(restart ? RB_AUTOBOOT : RB_POWER_OFF);
}

static void clearCards();
static void clearBacks();

// ------------------------------------------------------------------ Samba e SSH (liga e desliga)

static bool servico(const std::string &nome, const char *padrao) {
    std::ifstream in("/userdata/system/configs/" + nome);
    std::string v;
    if (!(in >> v)) v = padrao;
    return v == "on";
}
static void trocarServico(const std::string &nome, const char *padrao) {
    bool on = !servico(nome, padrao);
    mkdirs("/userdata/system/configs");
    std::ofstream("/userdata/system/configs/" + nome) << (on ? "on" : "off") << "\n";
    std::thread([] { if (system("/etc/init.d/S91tos-rede restart") != 0) {} }).detach();
    if (nome == "samba") toast(on ? "Pasta na rede ligada: no Windows, abra \\\\ScrapCade\\jogos" : "Pasta na rede desligada.", 4000);
    else toast(on ? "SSH ligado: entre com root e a senha do administrador." : "SSH desligado.", 4000);
}

// ------------------------------------------------------------------ Bluetooth (bluetoothctl)

struct Disp { std::string mac, nome; bool pareado; };
static int btStage = 0;   // 0 fechado, 1 lista, 2 conectando, 3 resultado
static std::vector<Disp> btLista;
static bool btBusy = false;
static int btSel = 0;
static std::string btMsg;
static std::mutex btMu;

static bool temBluetooth() {
    DIR *d = opendir("/sys/class/bluetooth");
    if (!d) return false;
    bool tem = false;
    while (dirent *e = readdir(d)) if (e->d_name[0] != '.') tem = true;
    closedir(d);
    return tem;
}

static std::vector<Disp> btDevices(const std::string &filtro) {
    std::vector<Disp> v;
    std::stringstream ss(Rede::run("bluetoothctl devices " + filtro));
    std::string l;
    while (std::getline(ss, l)) {   // "Device AA:BB:CC:DD:EE:FF Nome"
        if (l.compare(0, 7, "Device ") != 0 || l.size() < 25) continue;
        std::string mac = l.substr(7, 17), nome = l.size() > 25 ? l.substr(25) : mac;
        v.push_back({mac, nome, false});
    }
    return v;
}

static void btScan() {
    if (btBusy) return;
    btBusy = true;
    std::thread([] {
        Rede::run("bluetoothctl power on");
        Rede::run("bluetoothctl --timeout 10 scan on");
        auto todos = btDevices("");
        auto par = btDevices("Paired");
        for (auto &d : todos)
            for (auto &p : par)
                if (p.mac == d.mac) d.pareado = true;
        std::sort(todos.begin(), todos.end(), [](const Disp &a, const Disp &b) { return a.pareado > b.pareado; });
        std::lock_guard<std::mutex> l(btMu);
        btLista = todos;
        btBusy = false;
        redraw();
    }).detach();
}

static void btConnect() {
    Disp d;
    {
        std::lock_guard<std::mutex> l(btMu);
        if (btSel >= int(btLista.size())) return;
        d = btLista[btSel];
    }
    btStage = 2;
    std::thread([d] {
        if (!d.pareado) Rede::run("bluetoothctl --timeout 15 pair " + d.mac);
        Rede::run("bluetoothctl trust " + d.mac);
        std::string r = Rede::run("bluetoothctl --timeout 10 connect " + d.mac);
        bool ok = r.find("Connection successful") != std::string::npos ||
                  Rede::run("bluetoothctl info " + d.mac).find("Connected: yes") != std::string::npos;
        std::lock_guard<std::mutex> l(btMu);
        btMsg = ok ? d.nome + " conectado. Nas próximas vezes ele conecta sozinho."
                   : "Não conectou em " + d.nome + ". Deixe o controle em modo de pareamento e tente de novo.";
        btStage = 3;
        redraw();
    }).detach();
}

static void drawBluetooth() {
    if (!btStage) return;
    float u = G.u, w = std::min(G.W - 24.0f * u, 460 * u), lh = 14 * u;
    std::vector<std::string> L;
    std::vector<uint32_t> C;
    auto add = [&](const std::string &t, uint32_t cc = 0xFF2B2E33) { L.push_back(t); C.push_back(cc); };
    std::vector<Disp> v;
    bool busy;
    {
        std::lock_guard<std::mutex> l(btMu);
        v = btLista;
        busy = btBusy;
    }
    const char *H1[] = {"ud", "escolher", "a", "conectar", "x", "procurar de novo", "b", "voltar"};
    const char *H3[] = {"b", "voltar"};
    const char *const *H = H1;
    int nh = 8;
    if (btStage == 1) {
        if (!temBluetooth()) {
            add(Aparelho::texto(aparelho, "Nenhum Bluetooth encontrado neste computador.", "Nenhum Bluetooth encontrado neste aparelho."),
                0xFFD0362B);
            add("Um adaptador USB de Bluetooth resolve (são baratos).", 0xFF5E6269);
        } else {
            add("Coloque o controle em modo de pareamento:", 0xFF5E6269);
            add("PS4/PS5: Share + PS   •   Switch: botão do pareamento   •   Xbox: botão de conectar", 0xFF5E6269);
            add("");
            if (busy && v.empty()) add("Procurando...");
            else if (v.empty()) add("Nenhum aparelho encontrado. Aperte X para procurar de novo.");
            for (size_t i = 0; i < v.size() && i < 9; i++)
                add(std::string(int(i) == btSel ? "▶  " : "    ") + v[i].nome + (v[i].pareado ? "   (pareado)" : ""),
                    int(i) == btSel ? 0xFF1E9C4A : 0xFF2B2E33);
            if (busy && !v.empty()) add("procurando mais...", 0xFF5E6269);
        }
    } else {
        add(btStage == 2 ? "Conectando..." : btMsg, btMsg.rfind("Não", 0) == 0 ? 0xFFD0362B : 0xFF1E9C4A);
        H = H3;
        nh = btStage == 2 ? 0 : 2;
    }
    float h = 22 * u + 16 * u + L.size() * lh + 26 * u;
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    float top = whitePanel("Bluetooth", x, y, w, h) + 10 * u;
    for (size_t i = 0; i < L.size(); i++) T.draw(L[i], x + 14 * u, top + i * lh + lh / 2, 9.5f, false, C[i], 0, w - 28 * u);
    if (nh) panelHints(H, nh, x, y + h, w);
}

// ------------------------------------------------------------------ som (amixer) e teste de som


static void readVolume() {
    std::string o = Rede::run("amixer sget Master");
    size_t a = o.find('['), b = o.find("%]");
    if (a == std::string::npos || b == std::string::npos || b < a) { volume = -1; return; }
    volume = atoi(o.c_str() + a + 1);
    if (o.find("[off]") != std::string::npos) volume = 0;
}

static void setVolume(int v) {
    if (volume < 0) return;
    volume = std::max(0, std::min(100, v));
    std::string pct = std::to_string(volume) + "%";
    Rede::run("amixer -q sset Master " + pct + (volume == 0 ? " mute" : " unmute"));
    Rede::run("amixer -q sset PCM 100% unmute");
    mkdirs("/userdata/system/configs");
    std::ofstream("/userdata/system/configs/volume") << pct << (volume == 0 ? " mute" : " unmute") << "\n";
}

// Toca dois tons curtos (o som do ScrapCade) para conferir se o som sai
static void testSound() {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { toast("Sem som: " + std::string(SDL_GetError()), 4000); return; }
    SDL_AudioSpec want{}, got{};
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    SDL_AudioDeviceID dev = SDL_OpenAudioDevice(nullptr, 0, &want, &got, 0);
    if (!dev) { toast("Sem som: " + std::string(SDL_GetError()), 4000); SDL_QuitSubSystem(SDL_INIT_AUDIO); return; }
    std::vector<int16_t> buf;
    for (int nota = 0; nota < 2; nota++) {
        float f = nota ? 880.0f : 659.25f;
        int n = got.freq * 28 / 100;
        for (int i = 0; i < n; i++) {
            float env = std::min(1.0f, std::min(i, n - i) / (got.freq * 0.02f));
            int16_t v = int16_t(std::sin(i * 6.2831853f * f / got.freq) * 9000 * env);
            buf.push_back(v);
            buf.push_back(v);
        }
    }
    SDL_QueueAudio(dev, buf.data(), Uint32(buf.size() * sizeof(int16_t)));
    SDL_PauseAudioDevice(dev, 0);
    SDL_Delay(650);
    SDL_CloseAudioDevice(dev);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

// ------------------------------------------------------------------ rede e Wi-Fi (rede.h)

static void redraw();   // pede um desenho novo (chamado de outras threads)
static int netStage = 0;    // 0 fechado, 1 lista, 2 senha, 3 conectando, 4 resultado
static std::mutex netMu;
static std::vector<Rede::Wifi> nets;
static bool netBusy = false;
static int netSel = 0;
static std::string netMsg, senha;
static int oskRow = 0, oskCol = 0;
static bool oskUpper = false, oskShow = false;
static const char *OSK[] = {"1234567890", "qwertyuiop", "asdfghjkl@", "zxcvbnm.-_", "!#$%&*+=?/"};
static const char *OSK_ESP[] = {"Aa", "espaço", "apagar", "ver", "conectar"};

static void netScan() {
    if (netBusy) return;
    netBusy = true;
    std::thread([] {
        auto v = Rede::scan();
        std::lock_guard<std::mutex> l(netMu);
        nets = v;
        netBusy = false;
        redraw();   // redesenha
    }).detach();
}

static void openRede() {
    netStage = 1;
    netSel = 0;
    netMsg.clear();
    netScan();
}

static void netConnect() {
    Rede::Wifi w;
    {
        std::lock_guard<std::mutex> l(netMu);
        if (netSel >= int(nets.size())) return;
        w = nets[netSel];
    }
    netStage = 3;
    std::string pw = senha;
    std::thread([w, pw] {
        bool ok = Rede::connect(w, pw);
        std::lock_guard<std::mutex> l(netMu);
        netMsg = ok ? "Conectado em " + w.name + "." : "Não conectou em " + w.name + ". Confira a senha e tente de novo.";
        netStage = 4;
        redraw();
    }).detach();
}

static char oskChar(int r, int c) {
    char ch = OSK[r][c];
    return oskUpper ? char(toupper((unsigned char)ch)) : ch;
}

static void drawRede() {
    if (!netStage) return;
    float u = G.u, w = std::min(G.W - 24.0f * u, 460 * u), lh = 14 * u;
    std::vector<std::string> L;
    std::vector<uint32_t> C;
    auto add = [&](const std::string &t, uint32_t c = 0xFF2B2E33) { L.push_back(t); C.push_back(c); };
    std::vector<Rede::Wifi> v;
    bool busy;
    {
        std::lock_guard<std::mutex> l(netMu);
        v = nets;
        busy = netBusy;
    }
    const char *H1[] = {"ud", "escolher", "a", "conectar", "x", "procurar de novo", "b", "voltar"};
    const char *H2[] = {"ud lr", "teclas", "a", "digitar", "b", "apagar", "start", "conectar"};
    const char *H4[] = {"b", "voltar"};
    const char *const *H = H1;
    int nh = 8;
    std::string ip = ipAddr();
    if (netStage == 1) {
        for (auto &c : Rede::cabos())
            add("Cabo (" + c.dev + "): " + (c.link ? "ligado" : "sem cabo"), c.link ? 0xFF1E9C4A : 0xFF5E6269);
        add(ip.empty() || ip == "sem rede" ? "Sem conexão." : "Conectado. Endereço: " + ip, 0xFF2B2E33);
        add("");
        if (!Rede::temWifi()) {
            add("Nenhuma placa de Wi-Fi encontrada (ou ela precisa de um driver que o ScrapCade", 0xFFD0362B);
            add("ainda não tem). Veja Registros/diagnostico.txt na página de Arquivos.", 0xFFD0362B);
        } else if (busy && v.empty()) {
            add("Procurando redes Wi-Fi...");
        } else if (v.empty()) {
            add("Nenhuma rede Wi-Fi encontrada. Aperte X para procurar de novo.");
        }
        for (size_t i = 0; i < v.size() && i < 9; i++)
            add(std::string(int(i) == netSel ? "▶  " : "    ") + v[i].name + (v[i].connected ? "   (conectado)" : v[i].saved ? "   (salva)" : ""),
                int(i) == netSel ? 0xFF1E9C4A : 0xFF2B2E33);
    } else if (netStage == 2) {
        std::string nome;
        {
            std::lock_guard<std::mutex> l(netMu);
            if (netSel < int(v.size())) nome = v[netSel].name;
        }
        add("Senha do Wi-Fi \"" + nome + "\":");
        add("  " + (oskShow ? senha : std::string(senha.size(), '*')) + "_", 0xFF1E9C4A);
        add("(o teclado do notebook também funciona: digite e aperte Enter)", 0xFF5E6269);
        H = H2;
    } else {
        add(netStage == 3 ? "Conectando..." : netMsg, netMsg.rfind("Não", 0) == 0 ? 0xFFD0362B : 0xFF1E9C4A);
        H = H4;
        nh = netStage == 3 ? 0 : 2;
    }
    float kh = netStage == 2 ? 6 * 18 * u : 0;
    float h = 22 * u + 16 * u + L.size() * lh + kh + 26 * u;
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    float top = whitePanel("Rede e Wi-Fi", x, y, w, h) + 10 * u;
    for (size_t i = 0; i < L.size(); i++) T.draw(L[i], x + 14 * u, top + i * lh + lh / 2, 9.5f, false, C[i], 0, w - 28 * u);
    if (netStage == 2) {   // teclado na tela
        float ky = top + L.size() * lh + 4 * u, kw = (w - 28 * u) / 10;
        for (int rr = 0; rr < 6; rr++) {
            int cols = rr < 5 ? 10 : 5;
            float cw = rr < 5 ? kw : (w - 28 * u) / 5;
            for (int cc = 0; cc < cols; cc++) {
                bool sel = rr == oskRow && cc == oskCol;
                float bx = x + 14 * u + cc * cw, by = ky + rr * 18 * u;
                G.roundRect(bx + u, by + u, cw - 2 * u, 16 * u, 3 * u, sel ? 0xFF2CCF9A : 0xFF4A4D52);
                std::string t = rr < 5 ? std::string(1, oskChar(rr, cc)) : OSK_ESP[cc];
                T.draw(t, bx + cw / 2, by + 9 * u, rr < 5 ? 10 : 8.5f, rr < 5, 0xFFFFFFFF, 1);
            }
        }
    }
    if (nh) panelHints(H, nh, x, y + h, w);
}

// ------------------------------------------------------------------ configurar controle (controle generico)

struct Passo { const char *key, *nome; bool eixo; };
static const Passo PASSOS[] = {
    {"a", "A  (o botão de baixo: confirmar)", false}, {"b", "B  (o botão da direita: voltar)", false},
    {"x", "X  (o botão da esquerda)", false}, {"y", "Y  (o botão de cima)", false},
    {"back", "Select", false}, {"start", "Start", false},
    {"leftshoulder", "LB  (ombro esquerdo, L1)", false}, {"rightshoulder", "RB  (ombro direito, R1)", false},
    {"lefttrigger", "LT  (gatilho esquerdo, L2)", false}, {"righttrigger", "RT  (gatilho direito, R2)", false},
    {"dpup", "Direcional para CIMA", false}, {"dpdown", "Direcional para BAIXO", false},
    {"dpleft", "Direcional para a ESQUERDA", false}, {"dpright", "Direcional para a DIREITA", false},
    {"leftx", "Analógico esquerdo: empurre para a DIREITA", true}, {"lefty", "Analógico esquerdo: empurre para BAIXO", true},
    {"rightx", "Analógico direito: empurre para a DIREITA", true}, {"righty", "Analógico direito: empurre para BAIXO", true},
};
static const int NPASSOS = int(sizeof(PASSOS) / sizeof(PASSOS[0]));
static int ctlStep = -1;   // -1 fechado
static SDL_JoystickID ctlId = -1;
static SDL_Joystick *ctlJoy = nullptr;
static std::vector<std::string> ctlMap;
static Uint32 ctlWait = 0;   // espera soltar antes do proximo passo

static void ctlStart(SDL_Joystick *j) {
    ctlJoy = j;
    ctlId = SDL_JoystickInstanceID(j);
    ctlMap.assign(NPASSOS, "");
    ctlStep = 0;
    ctlWait = SDL_GetTicks() + 600;
}

static void ctlFinish() {
    char guid[64];
    SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(ctlJoy), guid, sizeof guid);
    std::string nome = SDL_JoystickName(ctlJoy) ? SDL_JoystickName(ctlJoy) : "Controle";
    std::replace(nome.begin(), nome.end(), ',', ' ');
    std::string m = std::string(guid) + "," + nome + ",";
    for (int i = 0; i < NPASSOS; i++)
        if (!ctlMap[i].empty()) m += std::string(PASSOS[i].key) + ":" + ctlMap[i] + ",";
    m += "platform:Linux,";
    if (SDL_GameControllerAddMapping(m.c_str()) < 0) {
        toast("Não deu para salvar o controle: " + std::string(SDL_GetError()), 4000);
    } else {
        mkdirs("/userdata/system/configs");
        std::ofstream("/userdata/system/configs/controles.txt", std::ios::app) << m << "\n";
        std::ofstream("/tmp/gamecontrollerdb.txt", std::ios::app) << m << "\n";   // o RetroArch le este
        for (int i = 0; i < SDL_NumJoysticks(); i++)
            if (SDL_JoystickGetDeviceInstanceID(i) == ctlId && SDL_IsGameController(i)) SDL_GameControllerOpen(i);
        toast("Controle configurado: vale no menu e nos jogos.", 4000);
    }
    ctlStep = -1;
}

// Um botao, direcional (hat) ou eixo do controle que esta sendo configurado
static void ctlInput(const SDL_Event &e) {
    if (ctlStep < 0 || SDL_GetTicks() < ctlWait) return;
    std::string v;
    if (e.type == SDL_JOYBUTTONDOWN && e.jbutton.which == ctlId) v = "b" + std::to_string(e.jbutton.button);
    if (e.type == SDL_JOYHATMOTION && e.jhat.which == ctlId && e.jhat.value)
        v = "h" + std::to_string(e.jhat.hat) + "." + std::to_string(e.jhat.value);
    if (e.type == SDL_JOYAXISMOTION && e.jaxis.which == ctlId && std::abs(int(e.jaxis.value)) > 24000) {
        int a = e.jaxis.axis;
        if (PASSOS[ctlStep].eixo) v = "a" + std::to_string(a) + (e.jaxis.value < 0 ? "~" : "");
        else v = std::string(e.jaxis.value < 0 ? "-" : "+") + "a" + std::to_string(a);
    }
    if (v.empty()) return;
    for (int i = 0; i < ctlStep; i++)
        if (ctlMap[i] == v) return;   // ja usado: ignora (evita pegar o mesmo botao duas vezes)
    ctlMap[ctlStep] = v;
    ctlWait = SDL_GetTicks() + 450;
    if (++ctlStep >= NPASSOS) ctlFinish();
}

static void ctlSkip() {
    if (ctlStep < 0) return;
    if (++ctlStep >= NPASSOS) ctlFinish();
}

static void drawControle() {
    if (ctlStep < 0) return;
    float u = G.u, w = std::min(G.W - 24.0f * u, 440 * u), h = 150 * u;
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    float top = whitePanel("Configurar controle", x, y, w, h) + 14 * u;
    T.draw(SDL_JoystickName(ctlJoy) ? SDL_JoystickName(ctlJoy) : "Controle", x + 14 * u, top, 9, false, 0xFF5E6269, 0, w - 28 * u);
    T.draw("Passo " + std::to_string(ctlStep + 1) + " de " + std::to_string(NPASSOS), x + w - 14 * u, top, 9, false,
           0xFF5E6269, 2);
    T.draw("Aperte no controle:", x + 14 * u, top + 24 * u, 10, false, 0xFF2B2E33);
    T.draw(PASSOS[ctlStep].nome, x + 14 * u, top + 44 * u, 13, true, 0xFF1E9C4A, 0, w - 28 * u);
    T.draw("Se o controle não tiver esse botão: Espaço no teclado pula.  Esc cancela.", x + 14 * u, top + 72 * u, 8.5f,
           false, 0xFF5E6269, 0, w - 28 * u);
    float bw = w - 28 * u;
    G.roundRect(x + 14 * u, top + 88 * u, bw, 6 * u, 3 * u, 0xFFE3E5E8);
    G.roundRect(x + 14 * u, top + 88 * u, std::max(6 * u, bw * ctlStep / NPASSOS), 6 * u, 3 * u, 0xFF2CCF9A);
}

// ------------------------------------------------------------------ navegador de arquivos (pen drive e SCRAP-DADOS)
// Dentro do proprio ScrapCade: escolher uma imagem para um tema seu (modo 1) ou trazer jogos do pen drive (modo 2).

struct ItemNav { std::string nome, caminho; bool pasta; long long tam; };
static int navModo = 0;   // 0 fechado, 1 imagem do tema, 2 jogos, 3 gerenciador de arquivos
static std::string navClip;          // arquivo/pasta copiado ou recortado
static bool navClipMover = false;
static int navAcao = 0;              // 0 fechado, 1 lista de acoes, 2 confirmar apagar
static int navAcaoSel = 0;
static std::vector<std::string> navAcoes;
static std::atomic<bool> navRecarregar{false};
static const std::string LIXEIRA = "/userdata/Lixeira";
static void arqRenomear();
static void arqNovaPasta();
static void arqColar();
static void arqApagar();
static void arqClonar();
static std::string navDir;   // "" = escolher entre pen drive e SCRAP-DADOS
static std::vector<std::string> navRaizes;
static std::vector<ItemNav> navItens;
static int navSel = 0;
static std::atomic<bool> navCopiando{false};
static std::mutex navMu;
static std::string navMsg;

static bool navImagem(const std::string &n) { return endsWith(n, ".png") || endsWith(n, ".jpg") || endsWith(n, ".jpeg"); }

static void navListar() {
    navItens.clear();
    navSel = 0;
    if (navDir.empty()) {
        navRaizes.clear();
        auto raiz = [](const std::string &nome, const std::string &c) { navItens.push_back({nome, c, true, 0}); navRaizes.push_back(c); };
        if (Usb::attach()) raiz("Pen drive", Usb::MOUNT);
        if (navModo == 3) {   // gerenciador: direto nas pastas de jogos, como no iChroma
            raiz("roms", ROMS);
            raiz("Jogos novos", INBOX);
            raiz("saves", "/userdata/saves");
            raiz("bios", "/userdata/bios");
            raiz("themes", THEMES_DIR);
            if (Org::isDir(LIXEIRA)) raiz("Lixeira", LIXEIRA);
            raiz("SCRAP-DADOS (tudo)", "/userdata");
        } else raiz("SCRAP-DADOS (jogos, temas, saves)", "/userdata");
        return;
    }
    std::vector<ItemNav> ps, fs;
    if (DIR *d = opendir(navDir.c_str())) {
        while (dirent *e = readdir(d)) {
            std::string n = e->d_name;
            if (n.empty() || n[0] == '.') continue;
            std::string c = navDir + "/" + n;
            struct stat st;
            if (stat(c.c_str(), &st) != 0) continue;
            if (S_ISDIR(st.st_mode)) ps.push_back({n, c, true, 0});
            else if (navModo >= 2 || navImagem(n)) fs.push_back({n, c, false, (long long)st.st_size});
        }
        closedir(d);
    }
    auto cmp = [](const ItemNav &a, const ItemNav &b) { return strcasecmp(a.nome.c_str(), b.nome.c_str()) < 0; };
    std::sort(ps.begin(), ps.end(), cmp);
    std::sort(fs.begin(), fs.end(), cmp);
    navItens.insert(navItens.end(), ps.begin(), ps.end());
    navItens.insert(navItens.end(), fs.begin(), fs.end());
}

static void abrirNavegador(int modo) {
    navModo = modo;
    navDir = "";
    { std::lock_guard<std::mutex> l(navMu); navMsg = ""; }
    navListar();
    // um lugar so (sem pen drive) no modo jogos: avisa; no modo imagem ja entra na SCRAP-DADOS
    if (navItens.size() == 1 && modo == 1) { navDir = navItens[0].caminho; navListar(); }
}

static void navAviso(const std::string &m) { std::lock_guard<std::mutex> l(navMu); navMsg = m; redraw(); }

static std::string tamBonito(long long b) {
    char t[32];
    if (b >= 1073741824LL) snprintf(t, sizeof t, "%.1f GB", b / 1073741824.0);
    else if (b >= 1048576) snprintf(t, sizeof t, "%.1f MB", b / 1048576.0);
    else snprintf(t, sizeof t, "%lld KB", (b + 1023) / 1024);
    return t;
}

// Imagem escolhida -> tema novo em themes/<nome da imagem>/fundo.<ext>, ja aplicado
static void navUsarImagem(const ItemNav &it) {
    std::string base = it.nome.substr(0, it.nome.rfind('.'));
    std::string ext = lower(it.nome.substr(it.nome.rfind('.')));
    if (ext == ".jpeg") ext = ".jpg";
    std::string dir = Arquivos::freeName(THEMES_DIR, base);
    mkdirs(dir);
    if (!Arquivos::copy(it.caminho, dir + "/fundo" + ext)) { navAviso("Não deu para copiar a imagem."); return; }
    std::ofstream(dir + "/tema.txt") << "nome=" << dir.substr(dir.rfind('/') + 1) << "\nbase=" << THEME_NAMES[theme] << "\n";
    sync();
    temaUser = -1;
    scanTemas();
    std::string pasta = dir.substr(dir.rfind('/') + 1);
    for (size_t i = 0; i < temasUser.size(); i++)
        if (temasUser[i].pasta == pasta) { temaUser = int(i); theme = temasUser[i].base; }
    prefs["tema_usuario"] = pasta;
    prefs["theme"] = std::to_string(theme);
    savePrefs();
    clearCards();
    clearBacks();
    navModo = 0;
    toast("Tema \"" + pasta + "\" criado. Mude o nome ou a cor em themes/" + pasta + "/tema.txt", 6000);
}

// Jogo (arquivo ou pasta) -> "Jogos novos": o organizador leva ao console certo, com capa e dados
static void navCopiarJogo(const ItemNav &it) {
    if (navCopiando) return;
    navCopiando = true;
    navAviso("Copiando " + it.nome + "...");
    std::thread([it] {
        std::string tmp = "/userdata/.copiando";
        mkdirs(tmp);
        std::string dst = tmp + "/" + it.nome;
        Arquivos::del(dst);
        bool ok = Arquivos::copy(it.caminho, dst);
        if (ok) ok = rename(dst.c_str(), Arquivos::freeName(INBOX, it.nome).c_str()) == 0;
        if (!ok) Arquivos::del(dst);
        sync();
        navCopiando = false;
        navAviso(ok ? it.nome + " copiado: vai aparecer no console certo em alguns segundos."
                    : "Não deu para copiar " + it.nome + " (falta espaço?).");
    }).detach();
}

static void drawNavegador() {
    if (!navModo) return;
    if (navRecarregar.exchange(false)) { int sel = navSel; navListar(); navSel = std::min(sel, std::max(0, int(navItens.size()) - 1)); }
    // visual do gerenciador do iChroma: linhas largas, a escolhida em verde, o tipo a direita, contagem embaixo
    float u = G.u, e = T.escala, w = std::min(G.W - 24.0f * u, 560 * u * e), rh = 17 * u * e;
    int vis = std::max(5, std::min(12, int((G.H - 160 * u) / rh)));
    std::string msg;
    { std::lock_guard<std::mutex> l(navMu); msg = navMsg; }
    int n = int(navItens.size()), first = std::max(0, std::min(n - vis, navSel - vis / 2));
    std::string onde = navDir.empty() ? (navModo == 3 ? "pastas de jogos" : "onde procurar?")
                       : navDir.rfind(Usb::MOUNT, 0) == 0 ? "Pen drive" + navDir.substr(Usb::MOUNT.size())
                                                          : "SCRAP-DADOS" + navDir.substr(9);
    if (onde.size() > 46) onde = "..." + onde.substr(onde.size() - 43);
    std::string titulo = navModo == 3 ? "Arquivos" : navModo == 1 ? "Imagem para o tema" : "Trazer jogos";
    float barra = 18 * u, h = 22 * u + 6 * u + vis * rh + 6 * u + barra + 22 * u;
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    float top = whitePanel(titulo + "  •  " + onde, x, y, w, h) + 6 * u;
    if (n == 0)
        T.draw(navModo == 1 ? "Nenhuma imagem (.png ou .jpg) aqui." : "Pasta vazia.", x + 14 * u, top + rh / 2, 9.5f, false, 0xFF5E6269);
    for (int i = first; i < n && i < first + vis; i++) {
        const ItemNav &it = navItens[i];
        float ry = top + (i - first) * rh;
        bool sel = i == navSel;
        if (sel) G.fillRect(x, ry, w, rh, 0xFF2FD09A);
        std::string tipo = it.pasta ? "pasta" : tamBonito(it.tam);
        float tw = T.width(tipo, 8.5f, false);
        // pasta: barra no fim (a fonte nao tem o desenho de pasta)
        T.draw(it.nome + (it.pasta ? "  /" : ""), x + 14 * u, ry + rh / 2, 9.5f, true, 0xFF2B2E33, 0, w - tw - 44 * u);
        T.draw(tipo, x + w - 14 * u, ry + rh / 2, 8.5f, false, sel ? 0xFF2B2E33 : 0xFF8A9099, 2);
    }
    // barra de baixo: aviso, o que esta na memoria ou quantos itens
    float by = y + h - 22 * u - barra;
    G.fillRect(x, by, w, barra, 0xFFE6E8EB);
    std::string info = msg;
    uint32_t ic = msg.rfind("Não", 0) == 0 ? 0xFFD0362B : 0xFF1E9C4A;
    if (info.empty()) {
        ic = 0xFF5E6269;
        if (navDir.empty() && navModo != 3 && navRaizes.size() == 1) info = "Nenhum pen drive encontrado: coloque um e abra de novo.";
        else if (navModo == 3 && !navClip.empty()) info = "Na memória: " + navClip.substr(navClip.rfind('/') + 1) + "  •  X cola aqui";
        else if (navModo == 1) info = "Escolha uma imagem: ela vira o fundo de um tema seu.";
        else if (navModo == 2 && !navDir.empty()) info = "A copia o jogo (ou a pasta) para \"Jogos novos\"; ele vai sozinho ao console certo.";
        else info = n == 1 ? "1 item" : std::to_string(n) + " itens";
    }
    T.draw(info, x + 12 * u, by + barra / 2, 8.5f, false, ic, 0, w - 24 * u);
    bool naPasta = navSel < n && navItens[navSel].pasta;
    bool pastaJogo = navModo == 2 && naPasta && !navDir.empty();
    const char *H1[] = {"ud", "escolher", "a", naPasta ? "abrir" : (navModo == 1 ? "usar esta imagem" : "copiar"), "b", "voltar"};
    const char *H2[] = {"ud", "escolher", "a", "abrir", "x", "copiar a pasta toda", "b", "voltar"};
    const char *H3[] = {"ud", "escolher", "a", "abrir", "y", "ações", "b", "voltar"};
    const char *H4[] = {"ud", "escolher", "a", "abrir", "y", "ações", "x", "colar aqui", "b", "voltar"};
    if (navModo == 3) {
        if (navClip.empty() || navDir.empty()) panelHints(H3, 8, x, y + h, w);
        else panelHints(H4, 10, x, y + h, w);
    } else panelHints(pastaJogo ? H2 : H1, pastaJogo ? 8 : 6, x, y + h, w);
    // lista de acoes do gerenciador (botao Y) e a confirmacao de apagar
    if (navAcao) {
        std::vector<std::string> A = navAcoes;
        std::string alvo = navSel < int(navItens.size()) ? navItens[navSel].nome : "";
        if (navAcao == 2) A = {navDir == LIXEIRA ? "Apagar de vez: " + alvo : "Mandar para a Lixeira: " + alvo};
        float aw = std::min(w * 0.7f, 320 * u * e), ah = 22 * u + 8 * u + A.size() * rh + 8 * u + 22 * u;
        float ax = (G.W - aw) / 2, ay = (G.H - ah) / 2;
        float at = whitePanel(navAcao == 2 ? "Confirmar" : "O que fazer?", ax, ay, aw, ah) + 8 * u;
        for (size_t i = 0; i < A.size(); i++) {
            bool sel = navAcao == 1 && int(i) == navAcaoSel;
            if (sel) G.fillRect(ax, at + i * rh, aw, rh, 0xFF2FD09A);
            T.draw(A[i], ax + 12 * u, at + i * rh + rh / 2, 9.5f, sel, navAcao == 2 ? 0xFFD0362B : 0xFF2B2E33, 0, aw - 24 * u);
        }
        const char *HA[] = {"a", "fazer", "b", "cancelar"};
        const char *HC[] = {"a", "sim", "b", "nao"};
        panelHints(navAcao == 2 ? HC : HA, 4, ax, ay + ah, aw);
    }
}


// ------------------------------------------------------------------ jogos gratis (homebrew com licenca livre)
// Baixados do release oficial de cada autor no GitHub e conferidos pelo SHA-256 antes de entrar.
// sis: pasta do console (a capa, feita da tela do proprio jogo, vem do sistema e vai para <sis>/images)
// dentro: quando o autor publica um .zip, o arquivo do jogo que sai de dentro dele (o SHA-256 e o do .zip)
// "dentro": o arquivo dentro do .zip; com "para", o que esta em "dentro" (arquivo ou pasta) vai para roms/<sis>/<para>
// e o jogo vira um atalho (.quake, .cavestory) com o caminho "abre" dentro.
struct Gratis { const char *nome, *console, *licenca, *autor, *url, *arquivo, *sha, *sis, *dentro, *para, *abre; };
static const Gratis GRATIS[] = {
    {"µCity", "Game Boy Color", "GPLv3", "AntonioND", "https://github.com/AntonioND/ucity/releases/download/v1.3/ucity.gbc",
     "µCity.gbc", "9422ee2ca7b7ea1d46b58b2a429fff3f354dfd3e732dee1e7ae6220f148ce6e0", "gbc", ""},
    {"Nova the Squirrel", "NES", "GPLv3", "NovaSquirrel",
     "https://github.com/NovaSquirrel/NovaTheSquirrel/releases/download/v1.0.6a/nova.nes", "Nova the Squirrel.nes",
     "e4780e90b9d1587489bfb797d2ca395be21371ea9262fa9f87f99324ec6960ab", "nes", ""},
    {"Libbet and the Magic Floor", "Game Boy", "zlib", "pinobatch", "https://github.com/pinobatch/libbet/releases/download/v0.08/libbet.gb",
     "Libbet and the Magic Floor.gb", "3607412031c8287cf878299ce96e581e85b852dde703806343b95576fa3ff1a9", "gb", ""},
    {"Freedoom: Phase 1", "Doom", "BSD", "Freedoom", "https://github.com/freedoom/freedoom/releases/download/v0.13.0/freedoom-0.13.0.zip",
     "Freedoom - Phase 1.wad", "3f9b264f3e3ce503b4fb7f6bdcb1f419d93c7b546f4df3e874dd878db9688f59", "doom",
     "freedoom-0.13.0/freedoom1.wad"},
    {"Freedoom: Phase 2", "Doom", "BSD", "Freedoom", "https://github.com/freedoom/freedoom/releases/download/v0.13.0/freedoom-0.13.0.zip",
     "Freedoom - Phase 2.wad", "3f9b264f3e3ce503b4fb7f6bdcb1f419d93c7b546f4df3e874dd878db9688f59", "doom",
     "freedoom-0.13.0/freedoom2.wad"},
    {"Cave Story", "Cave Story", "freeware", "Studio Pixel", "https://buildbot.libretro.com/assets/cores/Cave%20Story/Cave%20Story%20%28En%29.zip",
     "Cave Story.cavestory", "b8e1b4ed667a6b075811abc52e468ef3c534e7e24e2ef0bc44d8ff95999c83fd", "cavestory",
     "Cave Story (en)", "Cave Story (en)", "Cave Story (en)/Doukutsu.exe"},
    {"Quake (shareware)", "Quake", "shareware", "id Software", "https://buildbot.libretro.com/assets/cores/Quake/Quake%20%28Shareware%29.zip",
     "Quake (shareware).quake", "54b818ad098f7242805a5585cbbfc897124f606e482ce7654707a04a42d6a701", "quake",
     "Quake/PAK0.PAK", "id1/pak0.pak", "id1/pak0.pak"},
    // aventuras liberadas como freeware pelos estudios (Revolution e Interactive Binary Illusions), do site do ScummVM;
    // o jogo e uma pasta em roms/scummvm e o atalho .scummvm tem o nome dela
    {"Beneath a Steel Sky", "ScummVM", "freeware", "Revolution Software",
     "https://downloads.scummvm.org/frs/extras/Beneath%20a%20Steel%20Sky/bass-cd-1.2.zip", "Beneath a Steel Sky.scummvm",
     "53209b9400eab6fd7fa71518b2f357c8de75cfeaa5ba57024575ab79cc974593", "scummvm",
     "bass-cd-1.2", "Beneath a Steel Sky", "Beneath a Steel Sky"},
    {"Flight of the Amazon Queen", "ScummVM", "freeware", "Interactive Binary Illusions",
     "https://downloads.scummvm.org/frs/extras/Flight%20of%20the%20Amazon%20Queen/FOTAQ_Talkie-1.1.zip",
     "Flight of the Amazon Queen.scummvm", "a25cdd5e003a0a5e402af99b218cc7ea81ad032cb36b8c05df3bd1167038d8a8", "scummvm",
     "queen.1c", "Flight of the Amazon Queen/queen.1c", "Flight of the Amazon Queen"},
};
static const int NGRATIS = int(sizeof(GRATIS) / sizeof(GRATIS[0]));
static bool gratisOn = false;
static int gratisSel = 0;
static std::atomic<bool> gratisBaixando{false};
static std::mutex gratisMu;
static std::string gratisMsg;

static void abrirGratis() { gratisOn = true; gratisSel = 0; std::lock_guard<std::mutex> l(gratisMu); gratisMsg = ""; }

static long long sizeOfFile(const std::string &p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0 ? (long long)st.st_size : -1;
}

static bool gratisTem(const Gratis &g) {   // ja esta na biblioteca (em qualquer console) ou chegando
    for (auto &sys : SYSTEMS) if (isFile(ROMS + "/" + sys.id + "/" + g.arquivo)) return true;
    return isFile(INBOX + "/" + g.arquivo);
}

static void gratisBaixar(int i) {
    if (gratisBaixando) return;
    gratisBaixando = true;
    { std::lock_guard<std::mutex> l(gratisMu); gratisMsg = std::string("Baixando ") + GRATIS[i].nome + "..."; }
    redraw();
    std::thread([i] {
        const Gratis &g = GRATIS[i];
        std::string tmp = "/userdata/.copiando";
        mkdirs(tmp);
        std::string f = tmp + "/" + g.arquivo;
        bool zip = g.dentro[0] != 0;
        std::string baixa = zip ? tmp + "/gratis.zip" : f;   // o SHA-256 confere o que veio do autor
        // central de downloads: o tamanho vem do arquivo crescendo (o curl roda quieto)
        std::string cid = std::string("gratis:") + g.nome;
        Central::inicia(cid, std::string("Jogo grátis: ") + g.nome, 0, "baixando de " + std::string(g.autor));
        std::atomic<bool> fim{false};
        std::thread olho([&] {
            while (!fim) { Central::avanca(cid, std::max(0LL, sizeOfFile(baixa))); std::this_thread::sleep_for(std::chrono::milliseconds(500)); }
        });
        std::string r = Rede::run("curl -fsSL -m 600 -o '" + baixa + "' '" + g.url + "' && sha256sum '" + baixa + "'");
        fim = true;
        olho.join();
        bool ok = r.rfind(g.sha, 0) == 0;
        if (ok && zip && g.para && *g.para) {   // pasta (ou arquivo) que fica em roms/<sis>, e o atalho com o caminho
            std::string x = tmp + "/gratis", dest = ROMS + "/" + g.sis + "/" + g.para;
            Rede::run("rm -rf '" + x + "' && mkdir -p '" + x + "' && unzip -q -o '" + baixa + "' -d '" + x + "'");
            mkdirs(dest.substr(0, dest.rfind('/')));
            Rede::run("rm -rf '" + dest + "' && mv '" + x + "/" + g.dentro + "' '" + dest + "'; rm -rf '" + x + "'");
            std::ofstream(f) << g.abre << "\n";
            ok = isFile(ROMS + "/" + g.sis + "/" + g.abre) || ehPasta(ROMS + "/" + g.sis + "/" + g.abre);   // ScummVM: pasta
        } else if (ok && zip) {
            Rede::run("unzip -p '" + baixa + "' '" + g.dentro + "' > '" + f + "'");
            ok = sizeOfFile(f) > 0;
        }
        if (zip) remove(baixa.c_str());
        if (ok) {
            // a capa vai antes do jogo: quando ele aparecer no carrossel, ja aparece com capa
            std::string nome = g.arquivo, stem = nome.substr(0, nome.rfind('.'));
            std::string de = DATA + "/capas-gratis/" + stem + ".png", para = ROMS + "/" + g.sis + "/images/" + stem + ".png";
            if (isFile(de) && !isFile(para)) {
                mkdirs(ROMS + "/" + g.sis + "/images");
                std::ifstream a(de, std::ios::binary);
                std::ofstream b(para, std::ios::binary);
                b << a.rdbuf();
            }
            ok = rename(f.c_str(), Arquivos::freeName(INBOX, g.arquivo).c_str()) == 0;
        } else remove(f.c_str());
        sync();
        std::lock_guard<std::mutex> l(gratisMu);
        gratisMsg = ok ? std::string(g.nome) + " baixado: aparece no " + g.console + " em alguns segundos."
                       : r.empty() ? "Não deu para baixar: confira a internet (Rede e Wi-Fi)."
                                   : "O arquivo baixado não confere (SHA-256): nada foi colocado.";
        Central::termina(cid, ok, ok ? std::string("Pronto: no ") + g.console : gratisMsg);
        gratisBaixando = false;
        redraw();
    }).detach();
}

static void drawGratis() {
    if (!gratisOn) return;
    float u = G.u, w = std::min(G.W - 24.0f * u, 520 * u * T.escala), lh = 14 * u * T.escala;
    std::string msg;
    { std::lock_guard<std::mutex> l(gratisMu); msg = gratisMsg; }
    std::vector<std::string> L;
    std::vector<uint32_t> C;
    auto add = [&](const std::string &t, uint32_t c = 0xFF2B2E33) { L.push_back(t); C.push_back(c); };
    add("Jogos que os autores liberaram de graça: pode baixar, jogar e passar adiante.", 0xFF5E6269);
    add("");
    for (int i = 0; i < NGRATIS; i++) {
        const Gratis &g = GRATIS[i];
        add(std::string(i == gratisSel ? "▶  " : "    ") + g.nome + "   (" + g.console + ", " + g.licenca + ", de " + g.autor + ")" +
                (gratisTem(g) ? "   - já tem" : ""),
            i == gratisSel ? 0xFF1E9C4A : 0xFF2B2E33);
    }
    add("");
    add(msg.empty() ? "A baixa da fonte oficial e confere antes de colocar no console." : msg,
        msg.rfind("Não", 0) == 0 || msg.rfind("O arquivo", 0) == 0 ? 0xFFD0362B : 0xFF1E9C4A);
    float h = 22 * u + 16 * u + L.size() * lh + 26 * u;
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    float top = whitePanel("Jogos grátis", x, y, w, h) + 10 * u;
    for (size_t i = 0; i < L.size(); i++) T.draw(L[i], x + 14 * u, top + i * lh + lh / 2, 9.5f, false, C[i], 0, w - 28 * u);
    static const char *H[] = {"ud", "escolher", "a", "baixar", "b", "voltar"};
    panelHints(H, 6, x, y + h, w);
}

// ------------------------------------------------------------------ central de downloads
// Tudo o que esta chegando, com a barra de cada um: pen drive -> disco, envios pela pagina, jogos gratis e a
// versao nova do sistema. Abre sozinha quando um pen drive comeca a copiar; B fecha e a copia continua.
static std::atomic<bool> centralOn{false};   // o pen drive abre de outra thread
static bool centralDoPainel = false;          // aberta pelo painel: B volta para ele
static void abrirCentral(bool doPainel = false) { centralDoPainel = doPainel; centralOn = true; }

static void drawCentral() {
    if (!centralOn) return;
    float u = G.u, w = std::min(G.W - 24.0f * u, 560 * u * T.escala), lh = 14 * u * T.escala;
    auto itens = Central::lista();
    // versao nova do sistema baixando (o tos-atualizar escreve "porcentagem mensagem")
    struct stat st;
    if (stat("/tmp/tos-atualizar.trava", &st) == 0) {
        std::ifstream in("/tmp/tos-atualizar.txt");
        int pc = 0;
        std::string msg;
        if (in >> pc) std::getline(in, msg);
        Central::Item it;
        it.id = "sistema"; it.titulo = "Versão nova do ScrapCade OS"; it.detalhe = msg.empty() ? "baixando" : msg.substr(1);
        it.feito = pc; it.total = 100; it.estado = 0;
        itens.insert(itens.begin(), it);
    }
    int linhas = itens.empty() ? 2 : 0;
    for (auto &i : itens) linhas += 3;
    float h = 22 * u + 16 * u + std::min(linhas, 24) * lh + 26 * u;
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    float top = whitePanel("Downloads e cópias", x, y, w, h) + 10 * u, yy = top;
    if (itens.empty()) {
        T.draw("Nada chegando agora.", x + 14 * u, yy + lh / 2, 9.5f, false, 0xFF2B2E33, 0, w - 28 * u);
        T.draw("Ligue um pen drive com jogos, envie pela página do celular ou baixe nos Jogos grátis.", x + 14 * u,
               yy + lh * 1.5f, 9, false, 0xFF5E6269, 0, w - 28 * u);
    }
    int mostrados = 0;
    for (auto &i : itens) {
        if (++mostrados > 8) break;
        uint32_t cor = i.estado == 2 ? 0xFFD0362B : (i.estado == 1 ? 0xFF1E9C4A : 0xFF2B2E33);
        std::string marca = i.estado == 1 ? "✓  " : (i.estado == 2 ? "✗  " : "↓  ");
        T.draw(marca + i.titulo, x + 14 * u, yy + lh / 2, 10, true, cor, 0, w - 28 * u);
        std::string tam;
        if (i.id != "sistema" && i.feito > 0)
            tam = Central::tamanho(i.feito) + (i.total > 0 ? " de " + Central::tamanho(i.total) : "");
        T.draw(i.detalhe + (tam.empty() ? "" : "   •   " + tam), x + 14 * u, yy + lh * 1.5f, 8.5f, false, 0xFF5E6269, 0, w - 28 * u);
        int pct = i.total > 0 ? int(std::min<long long>(100, i.feito * 100 / std::max(1LL, i.total))) : (i.estado == 1 ? 100 : 0);
        if (i.estado == 0 && i.total > 0) drawBar("", pct, x + 14 * u - 46 * u, yy + lh * 2.2f, w - 28 * u + 46 * u);
        yy += 3 * lh;
    }
    static const char *H[] = {"b", "fechar (o que está chegando continua)"};
    panelHints(H, 2, x, y + h, w);
}

// Copia saves, perfis e configuracoes para o pen drive (pasta ScrapCade-saves/<data>)
static void copiarSaves() {
    if (!Usb::attach()) { toast("Coloque um pen drive para guardar a cópia dos saves.", 5000); return; }
    toast("Copiando os saves para o pen drive...", 60000);
    std::thread([] {
        char d[32];
        time_t t = time(nullptr);
        tm lt;
        localtime_r(&t, &lt);
        strftime(d, sizeof d, "%Y-%m-%d_%Hh%M", &lt);
        std::string dst = Usb::MOUNT + "/ScrapCade-saves/" + d;
        bool ok = system(("mount -o remount,rw " + Usb::MOUNT).c_str()) == 0;
        if (ok) {
            mkdirs(dst);
            ok = Arquivos::copy("/userdata/saves", dst + "/saves");
            if (Arquivos::isDirP("/userdata/system/perfis")) Arquivos::copy("/userdata/system/perfis", dst + "/perfis");
            if (isFile("/userdata/system/perfis.txt")) Arquivos::copy("/userdata/system/perfis.txt", dst + "/perfis.txt");
            if (Arquivos::isDirP("/userdata/system/configs")) Arquivos::copy("/userdata/system/configs", dst + "/configs");
            sync();
        }
        if (system(("mount -o remount,ro " + Usb::MOUNT).c_str()) != 0) {}
        toast(ok ? std::string("Saves copiados para o pen drive: ScrapCade-saves/") + d : "Não deu para gravar no pen drive (cheio ou protegido?).",
              8000);
        redraw();
    }).detach();
}

// ------------------------------------------------------------------ atualizar o ScrapCade (tos-atualizar, A/B)

static int updStage = 0;   // 0 fechado, 1 procurando, 2 resultado da procura, 3 baixando, 4 terminou
static std::string updAtual, updNova, updMB, updMsg;
static std::string updAnterior;   // ARM: a versao guardada na outra pasta do cartao (vazio: nenhuma)
static bool updVolta = false;     // ARM: a tela e a da volta para a versao anterior (updNova "pronta" ou "erro")
static int updPct = 0;
static std::mutex updMu;

static std::string versaoBonita(const std::string &b) {   // 0.20.0-beta -> v0.20.0-beta; 202611132145 -> 13/11/2026 21:45
    bool data = b.size() == 12 && b.find_first_not_of("0123456789") == std::string::npos;
    if (!data) return !b.empty() && isdigit((unsigned char)b[0]) ? "v" + b : b;
    return b.substr(6, 2) + "/" + b.substr(4, 2) + "/" + b.substr(0, 4) + " " + b.substr(8, 2) + ":" + b.substr(10, 2);
}

static void abrirAtualizar() {
    updStage = 1;
    updVolta = false;
    std::thread([] {
        std::string r = Rede::run("/usr/bin/tos-atualizar verificar");
        while (!r.empty() && (r.back() == '\n' || r.back() == '\r')) r.pop_back();
        std::vector<std::string> f;
        std::stringstream ss(r);
        std::string x;
        while (std::getline(ss, x, '|')) f.push_back(x);
        std::lock_guard<std::mutex> l(updMu);
        updAtual = f.size() > 0 ? f[0] : "";
        updNova = f.size() > 1 ? f[1] : "erro";
        updMB = f.size() > 2 ? f[2] : "0";
        updAnterior = f.size() > 3 ? f[3] : "";
        updStage = 2;
        redraw();
    }).detach();
}

static void instalarAtualizacao(bool deNovo = false) {   // deNovo (ARM): tambem a versao que ja nao ligou neste aparelho
    remove("/tmp/tos-atualizar.txt");
    updPct = 0;
    updMsg = "Começando";
    updStage = 3;
    std::thread([deNovo] {
        std::string c = std::string("/usr/bin/tos-atualizar instalar") + (deNovo ? " de-novo" : "") +
                        " >> /userdata/system/logs/atualizar.log 2>&1";
        if (system(c.c_str()) != 0) {}
    }).detach();
}

static void voltarAnterior() {   // ARM: a versao guardada na outra pasta do cartao liga na proxima partida
    updStage = 1;
    updVolta = true;
    std::thread([] {
        std::string r = Rede::run("/usr/bin/tos-atualizar voltar");
        while (!r.empty() && (r.back() == '\n' || r.back() == '\r')) r.pop_back();
        std::lock_guard<std::mutex> l(updMu);
        updNova = r == "pronta" ? "pronta" : "erro";
        updStage = 2;
        redraw();
    }).detach();
}

static void drawAtualizar() {
    if (!updStage) return;
    float u = G.u, w = std::min(G.W - 24.0f * u, 440 * u), lh = 15 * u;
    std::vector<std::string> L;
    std::vector<uint32_t> C;
    auto add = [&](const std::string &t, uint32_t cc = 0xFF2B2E33) { L.push_back(t); C.push_back(cc); };
    std::string atual, nova, mb, ant;
    {
        std::lock_guard<std::mutex> l(updMu);
        atual = updAtual; nova = updNova; mb = updMB; ant = updAnterior;
    }
    const char *H2[] = {"a", "atualizar", "b", "voltar", "y", "versão anterior"};
    const char *H1[] = {"b", "voltar", "y", "versão anterior"};
    const char *H3[] = {"a", "reiniciar agora", "b", "depois"};
    const char *HF[] = {"a", "tentar de novo", "b", "voltar"};
    const char *const *H = H1;
    int nh = 2;
    bool comY = !ant.empty() && !updVolta;   // ARM: da para voltar para a versao guardada na outra pasta do cartao
    // ARM: o reinicio a seguir e a tentativa unica da outra versao; se ela nao ligar, o vigia devolve a de antes
    auto preto = [&] {   // em duas linhas, como as outras frases longas da caixa: numa so, o fim saia cortado
        if (!aparelho.arm) return;
        add("Se ficar tudo preto por mais de 5 minutos, tire da tomada", 0xFF5E6269);
        add("e ligue de novo: a versão de antes volta.", 0xFF5E6269);
    };
    if (updStage == 1) {
        add(updVolta ? "Preparando a versão anterior..." : "Procurando a versão mais nova...");
    } else if (updStage == 2 && updVolta) {
        add("Versão instalada: " + versaoBonita(atual));
        if (nova == "pronta") {
            add("Ao reiniciar, o ScrapCade volta para a versão anterior: " + versaoBonita(ant), 0xFF1E9C4A);
            preto();
            H = H3;
            nh = 4;
        } else {
            add("Não deu para voltar para a versão anterior.", 0xFFD0362B);
        }
    } else if (updStage == 2) {
        add("Versão instalada: " + versaoBonita(atual));
        if (comY) add("Versão anterior: " + versaoBonita(ant));
        if (nova == "erro") {
            add("Não deu para procurar: confira a internet (Rede e Wi-Fi).", 0xFFD0362B);
        } else if (nova == "pronta") {
            add("A versão nova já foi baixada: reinicie para usar.", 0xFF1E9C4A);
            add("A versão de agora fica guardada:", 0xFF5E6269);
            add("se a nova não ligar, o ScrapCade volta para ela sozinho.", 0xFF5E6269);
            preto();
            H = H3;
            nh = 4;
        } else if (nova == "baixando") {
            add("A versão nova está sendo baixada em segundo plano.", 0xFF1E9C4A);
            add("Pode continuar jogando: quando terminar, aparece um aviso para reiniciar.", 0xFF5E6269);
        } else if (nova.rfind("falhou:", 0) == 0) {   // ARM: a versao publicada ja nao ligou neste aparelho
            add("A versão nova não ligou neste aparelho: " + versaoBonita(nova.substr(7)), 0xFFD0362B);
            add("A versão de agora fica guardada:", 0xFF5E6269);
            add("se a nova não ligar, o ScrapCade volta para ela sozinho.", 0xFF5E6269);
            H = HF;
            nh = 4;
        } else if (nova.empty()) {
            add("O ScrapCade já está na versão mais nova.", 0xFF1E9C4A);
        } else {
            add("Versão nova: " + versaoBonita(nova) + "   (" + mb + " MB)", 0xFF1E9C4A);
            add("");
            add("Os jogos e os saves não são mexidos. A versão de agora fica guardada:");
            add("se a nova não ligar, o ScrapCade volta para ela sozinho.", 0xFF5E6269);
            H = H2;
            nh = 4;
        }
        if (comY && (H == H1 || H == H2)) nh += 2;   // y: versao anterior
    } else {
        if (updStage == 3) {
            std::ifstream in("/tmp/tos-atualizar.txt");
            int pc = 0;
            std::string msg;
            if (in >> pc) { std::getline(in, msg); updPct = pc; if (!msg.empty()) updMsg = msg.substr(1); }
            if (updPct >= 100 || updMsg.rfind("ERRO", 0) == 0) updStage = 4;
        }
        bool erro = updMsg.rfind("ERRO", 0) == 0;
        add(updStage == 3 ? "Atualizando... não desligue." : (erro ? "A atualização não terminou." : "ScrapCade atualizado!"),
            erro ? 0xFFD0362B : 0xFF2B2E33);
        add(updMsg + (updStage == 3 ? "  (" + std::to_string(updPct) + "%)" : ""), erro ? 0xFFD0362B : 0xFF1E9C4A);
        nh = updStage == 4 ? 2 : 0;
        if (updStage == 4 && !erro) { preto(); H = H3; nh = 4; }
    }
    float h = 22 * u + 16 * u + L.size() * lh + 22 * u + (updStage == 3 ? 14 * u : 0);
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    float top = whitePanel("Atualizar o ScrapCade OS", x, y, w, h) + 12 * u;
    for (size_t i = 0; i < L.size(); i++) T.draw(L[i], x + 14 * u, top + i * lh + lh / 2, 9.5f, false, C[i], 0, w - 28 * u);
    if (updStage == 3) {
        float by = top + L.size() * lh, bw = w - 28 * u;
        G.roundRect(x + 14 * u, by, bw, 8 * u, 4 * u, 0xFFE3E5E8);
        G.roundRect(x + 14 * u, by, std::max(8 * u, bw * updPct / 100.0f), 8 * u, 4 * u, 0xFF2CCF9A);
    }
    if (nh) panelHints(H, nh, x, y + h, w);
}

// ------------------------------------------------------------------ baixar o PortMaster (primeira vez), sem terminal
// O tos-portmaster baixar grava o progresso em /tmp/tos-portmaster.txt ("porcentagem mensagem"); esta tela mostra.
static int pmStage = 0;                 // 0 fechada, 1 baixando, 2 nao deu
static std::atomic<int> pmFim{0};       // 1 terminou bem (abre o PortMaster), 2 falhou
static int pmPct = 0;
static std::string pmMsg;
static bool portMasterInstalado() { return isFile(ROMS + "/ports/PortMaster/pugwash"); }
static void baixarPortMaster() {
    pmStage = 1; pmPct = 0; pmMsg = "Começando o download";
    remove("/tmp/tos-portmaster.txt");
    std::thread([] {
        int r = system("/usr/bin/tos-portmaster baixar >> /userdata/system/logs/portmaster.log 2>&1");
        pmFim = (r == 0 && portMasterInstalado()) ? 1 : 2;
        redraw();
    }).detach();
}
static void drawPortMaster() {
    if (!pmStage) return;
    float u = G.u, w = std::min(G.W - 24.0f * u, 440 * u), lh = 15 * u;
    if (pmStage == 1) {
        std::ifstream in("/tmp/tos-portmaster.txt");
        int pc = 0;
        std::string msg;
        if (in >> pc) { std::getline(in, msg); pmPct = pc; if (msg.size() > 1) pmMsg = msg.substr(1); }
    }
    bool erro = pmStage == 2;
    float h = 22 * u + 16 * u + 3 * lh + 22 * u + (erro ? 0 : 14 * u);
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    float top = whitePanel("PortMaster", x, y, w, h) + 12 * u;
    T.draw(erro ? "Não deu para baixar o PortMaster." : "Baixando o PortMaster (só na primeira vez, uns 25 MB)",
           x + 14 * u, top + lh / 2, 9.5f, false, erro ? 0xFFD0362B : 0xFF2B2E33, 0, w - 28 * u);
    T.draw(erro ? "Confira a internet em Rede e Wi-Fi e tente de novo." : pmMsg + "  (" + std::to_string(pmPct) + "%)",
           x + 14 * u, top + lh * 1.5f, 9.5f, false, erro ? 0xFF5E6269 : 0xFF1E9C4A, 0, w - 28 * u);
    T.draw("A loja de ports é o PortMaster (licença MIT, github.com/PortsMaster).", x + 14 * u, top + lh * 2.5f, 8.5f,
           false, 0xFF5E6269, 0, w - 28 * u);
    if (!erro) {
        float by = top + 3 * lh, bw = w - 28 * u;
        G.roundRect(x + 14 * u, by, bw, 8 * u, 4 * u, 0xFFE3E5E8);
        G.roundRect(x + 14 * u, by, std::max(8 * u, bw * pmPct / 100.0f), 8 * u, 4 * u, 0xFF2CCF9A);
    } else {
        const char *H[] = {"b", "voltar"};
        panelHints(H, 2, x, y + h, w);
    }
}
// ------------------------------------------------------------------ instalar no disco (tos-instalar)

static int instStage = 0;   // 0 fechado, 1 escolher o disco, 2 confirmar, 3 instalando, 4 terminou
struct Disk { std::string dev, gb, model; int livre = 0; bool windows = false; };
static std::vector<Disk> disks;
static int diskSel = 0;
static bool copyGames = true;
static bool instLado = false;   // ao lado do Windows (so no espaco livre)
static int instPct = 0;
static std::string instMsg;

static void openInstall() {
    disks.clear();
    FILE *f = popen("/usr/bin/tos-instalar listar 2>/dev/null", "r");
    char line[512];
    while (f && fgets(line, sizeof line, f)) {
        std::string l = line;
        while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
        size_t a = l.find('|'), b = l.find('|', a + 1);
        if (a == std::string::npos || b == std::string::npos) continue;
        Disk d{l.substr(0, a), l.substr(a + 1, b - a - 1), l.substr(b + 1)};
        size_t c = l.find('|', b + 1), e = c == std::string::npos ? c : l.find('|', c + 1);
        if (e != std::string::npos) {
            d.model = l.substr(b + 1, c - b - 1);
            d.livre = atoi(l.substr(c + 1, e - c - 1).c_str());
            d.windows = l.substr(e + 1) == "1";
        }
        disks.push_back(d);
    }
    if (f) pclose(f);
    diskSel = 0;
    instStage = 1;
}

static void startInstall() {
    std::string dev = disks[diskSel].dev;
    remove("/tmp/tos-instalar.txt");
    instPct = 0;
    instMsg = "Começando";
    std::string cmd = "/usr/bin/tos-instalar '" + dev + "' " + (instLado ? "lado " : "") + (copyGames ? "jogos" : "") +
                      " >> /userdata/system/logs/instalar.log 2>&1";
    std::thread([cmd] { if (system(cmd.c_str()) != 0) fprintf(stderr, "scrapcade: tos-instalar terminou com erro\n"); }).detach();
    instStage = 3;
}

static void drawInstall() {
    if (!instStage) return;
    float u = G.u, w = std::min(G.W - 24.0f * u, 440 * u), lh = 15 * u;
    std::vector<std::string> L;
    std::vector<uint32_t> C;
    auto add = [&](const std::string &t, uint32_t c = 0xFF2B2E33) { L.push_back(t); C.push_back(c); };
    const char *H1[] = {"ud", "escolher", "a", "continuar", "b", "voltar"};
    const char *H2[] = {"lr", "jogos sim/não", "a", "instalar", "b", "cancelar"};
    const char *H4[] = {"b", "fechar"};
    const char *const *H = H1;
    int nh = 6;
    if (instStage == 1) {
        add("Escolha o disco onde o ScrapCade OS vai ficar:");
        add("");
        if (disks.empty()) add("Nenhum outro disco encontrado (mínimo 4 GB).", 0xFFD0362B);
        for (size_t i = 0; i < disks.size(); i++)
            add(std::string(int(i) == diskSel ? "▶  " : "    ") + disks[i].model + "   " + disks[i].gb + " GB   (" +
                    disks[i].dev + ")",
                int(i) == diskSel ? 0xFF1E9C4A : 0xFF2B2E33);
        add("");
        add("O pen drive de onde o ScrapCade está rodando não aparece na lista.", 0xFF5E6269);
    } else if (instStage == 2) {
        const Disk &d = disks[diskSel];
        bool podeLado = d.windows && d.livre >= 8;
        if (!podeLado) instLado = false;
        if (d.windows)
            add(std::string("Como instalar:   ‹ ") + (instLado ? "Ao lado do Windows" : "Apagar o disco inteiro") + " ›   (cima/baixo)");
        if (instLado) {
            add("O Windows e os arquivos dele ficam como estão: o ScrapCade usa só os " + std::to_string(d.livre) + " GB livres.", 0xFF1E9C4A);
            add("Ao ligar, um menu de 3 segundos deixa escolher ScrapCade ou Windows (fica no último usado).", 0xFF1E9C4A);
        } else {
            add("ATENÇÃO: isso APAGA TUDO o que está no disco:", 0xFFD0362B);
            add("    " + d.model + "   " + d.gb + " GB   (" + d.dev + ")", 0xFFD0362B);
            if (d.windows && !podeLado)
                add("Para ficar ao lado do Windows, libere 8 GB ou mais nele: Gerenciamento de disco > Diminuir volume.", 0xFF5E6269);
        }
        add("");
        add(std::string("Levar também os jogos, saves e BIOS deste pen drive:   ‹ ") + (copyGames ? "Sim" : "Não") + " ›");
        add("");
        add("Aperte A para instalar, ou B para cancelar.");
        H = H2;
    } else {
        if (instStage == 3) {
            std::ifstream in("/tmp/tos-instalar.txt");
            int pc = 0;
            std::string msg;
            if (in >> pc) { std::getline(in, msg); instPct = pc; instMsg = msg.empty() ? instMsg : msg.substr(1); }
            if (instPct >= 100 || instMsg.rfind("ERRO", 0) == 0) instStage = 4;
        }
        bool erro = instMsg.rfind("ERRO", 0) == 0;
        add(instStage == 3 ? "Instalando... não desligue o computador." : (erro ? "A instalação não terminou." : "ScrapCade instalado!"),
            erro ? 0xFFD0362B : 0xFF2B2E33);
        add("");
        add(instMsg + (instStage == 3 ? "  (" + std::to_string(instPct) + "%)" : ""), erro ? 0xFFD0362B : 0xFF1E9C4A);
        add("");
        if (instStage == 4 && !erro) add("Desligue, tire o pen drive e ligue de novo: o ScrapCade abre direto do disco.");
        if (instStage == 4 && erro) add("Detalhes em Registros/instalar.log, na página de Arquivos.", 0xFF5E6269);
        H = H4;
        nh = instStage == 4 ? 2 : 0;
    }
    float h = 22 * u + 16 * u + L.size() * lh + 22 * u + (instStage == 3 ? 14 * u : 0);
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    float top = whitePanel("Instalar no disco do computador", x, y, w, h) + 12 * u;
    for (size_t i = 0; i < L.size(); i++) T.draw(L[i], x + 14 * u, top + i * lh + lh / 2, 9.5f, false, C[i], 0, w - 28 * u);
    if (instStage == 3) {   // barra de progresso
        float by = top + L.size() * lh, bw = w - 28 * u;
        G.roundRect(x + 14 * u, by, bw, 8 * u, 4 * u, 0xFFE3E5E8);
        G.roundRect(x + 14 * u, by, std::max(8 * u, bw * instPct / 100.0f), 8 * u, 4 * u, 0xFF2CCF9A);
    }
    if (nh) panelHints(H, nh, x, y + h, w);
}

// true = a tela do instalador tratou o botao
enum Btn : int;
static bool installInput(int b);

// ------------------------------------------------------------------ pergunta: instalar no HD? (uma vez so)
// Rodando de um pen drive USB e com um HD/SSD no computador, pergunta uma vez se quer instalar.
// A resposta fica guardada; a opcao continua em Sistema > Instalar no disco do computador.
static const std::string PERGUNTOU_HD = "/userdata/system/configs/perguntou-instalar";
static std::atomic<int> hdPode{0};   // 0 vendo, 1 pode perguntar, 2 nao pergunta
static int hdStage = 0;              // 0 fechado, 1 perguntando
static int hdDiscos = 0;

static void verSePergunta() {
    if (!Aparelho::podeInstalar(aparelho)) { hdPode = 2; return; }   // no ARM o cartao ja e o sistema
    std::thread([] {
        bool usb = false;
        std::string d = Usb::bootDisk();
        char buf[512];
        ssize_t n = d.empty() ? -1 : readlink(("/sys/block/" + d).c_str(), buf, sizeof buf - 1);
        if (n > 0) { buf[n] = 0; usb = std::string(buf).find("/usb") != std::string::npos; }
        int discos = 0;
        if (usb && !isFile(PERGUNTOU_HD)) {
            std::string l = Rede::run("/usr/bin/tos-instalar listar");
            for (char c : l) if (c == '\n') discos++;
        }
        hdDiscos = discos;
        hdPode = (usb && discos > 0 && !isFile(PERGUNTOU_HD)) ? 1 : 2;
    }).detach();
}

static void respondeuHD() {
    mkdirs("/userdata/system/configs");
    std::ofstream(PERGUNTOU_HD) << "sim\n";
    sync();
    hdStage = 0;
}

static void drawPerguntaHD() {
    if (!hdStage) return;
    float u = G.u, w = std::min(G.W - 24.0f * u, 460 * u * T.escala), lh = 15 * u * T.escala;
    const char *L[] = {"O ScrapCade está rodando do pen drive.",
                       "Dá para instalar no HD ou SSD deste computador e ligar sem o pen drive",
                       "(os jogos podem ir junto). Você escolhe o disco na próxima tela.",
                       "",
                       "Atenção: o disco escolhido é apagado (ou use o espaço livre ao lado do Windows).",
                       "Depois, se quiser: Sistema > Instalar no disco do computador."};
    uint32_t C[] = {0xFF2B2E33, 0xFF2B2E33, 0xFF2B2E33, 0xFF2B2E33, 0xFFD0362B, 0xFF5E6269};
    float h = 22 * u + 16 * u + 6 * lh + 26 * u;
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    float top = whitePanel("Instalar no computador?", x, y, w, h) + 10 * u;
    for (int i = 0; i < 6; i++) T.draw(L[i], x + 14 * u, top + i * lh + lh / 2, 9.5f, false, C[i], 0, w - 28 * u);
    static const char *H[] = {"a", "escolher o disco", "b", "agora não"};
    panelHints(H, 4, x, y + h, w);
}

// dir: -1/+1 = mudar valor (esquerda/direita); 0 = confirmar (A)
static void trocarNucleo(const Game *g);

static void optAction(int dir) {
    int d = dir == 0 ? 1 : dir;
    switch (optSel) {
    case OPT_ORDENAR: {
        prefs["ordem"] = std::to_string((ordemAtual() + d + 4) % 4);
        const Game *g = current();
        std::string k = g ? g->key() : "";
        applyFilter();
        for (size_t i = 0; i < view.size(); i++) if (view[i].key() == k) { target = int(i); pos = float(target); }
        break;
    }
    case OPT_INICIO:   // Tela inicial: vale na hora
        prefs["inicio"] = inicioConsoles() ? "todos" : "consoles";
        if (inicioConsoles()) {
            voltarFileira();
        } else {   // o carrossel com tudo, no jogo que estava no meio (vindo da fileira, no ultimo aberto)
            const Game *g = naFileira ? nullptr : current();
            std::string k = g ? g->key() : prefs["ultimo"];
            naFileira = false;
            filter = F_ALL;
            applyFilter();
            for (size_t i = 0; i < view.size(); i++)
                if (view[i].key() == k) { target = int(i); pos = float(target); break; }
        }
        break;
    case OPT_VAZIOS: prefs["vazios"] = prefLigada("vazios", false) ? "0" : "1"; buildFilters(); break;
    case OPT_CAPAS:
        if (dir == 0) {
            remove((ROMS + "/.sem_capa").c_str());
            remove((ROMS + "/.sem_fundo").c_str());
            toast("As capas e os dados que faltavam vão ser procurados de novo (precisa de internet).", 5000);
        }
        return;
    case OPT_LIMPAR:
        if (dir == 0) {
            for (auto it = prefs.begin(); it != prefs.end();) it = it->first.rfind("quando|", 0) == 0 ? prefs.erase(it) : std::next(it);
            savePrefs();
            buildFilters();
            applyFilter();
            toast("\"Continuar jogando\" limpo.", 3000);
        }
        return;
    case OPT_RESUME: prefs["resume"] = prefLigada("resume", true) ? "0" : "1"; gravarJogoCfg(); break;
    case OPT_FILTRO: prefs["filtro"] = std::to_string((filtroImg() + d + 3) % 3); gravarJogoCfg(); break;
    case OPT_PROPORCAO: prefs["proporcao"] = std::to_string((proporcao() + d + 4) % 4); gravarJogoCfg(); break;
    case OPT_RUNAHEAD: prefs["runahead"] = prefLigada("runahead", false) ? "0" : "1"; gravarJogoCfg(); break;
    case OPT_FPS: prefs["fps"] = prefLigada("fps", false) ? "0" : "1"; gravarJogoCfg(); break;
    case OPT_NUCLEO: if (current()) trocarNucleo(current()); return;
    case OPT_RELOGIO: prefs["relogio"] = prefs["relogio"] == "12" ? "24" : "12"; break;
    case OPT_FUSO: prefs["fuso"] = std::to_string((fusoIdx() + d + NFUSOS) % NFUSOS); aplicarFuso(); break;
    case OPT_IDIOMA: prefs["idioma"] = prefs["idioma"] == "en" ? "pt" : "en"; Idioma::carregar(prefs["idioma"] == "en"); break;
    case OPT_CONQUISTAS:
        if (dir != 0) return;
        if (isFile(CONQ_CFG)) { gravarConquistas("", ""); prefs.erase("conq_user"); toast("Conquistas desligadas.", 2500); break; }
        abrirTecladoFwd("RetroAchievements: seu usuário", false, [](bool ok) {
            std::string u = tkTextoFwd();
            if (!ok || u.empty()) return;
            abrirTecladoFwd("Senha do RetroAchievements", true, [u](bool ok2) {
                if (!ok2 || tkTextoFwd().empty()) return;
                gravarConquistas(u, tkTextoFwd());
                prefs["conq_user"] = u;
                savePrefs();
                toast("Conquistas ligadas: valem a partir do próximo jogo.", 3500);
            });
        });
        return;
    case OPT_SYNC: ligarSync(!syncLigado()); break;
    case OPT_DESEMPENHO:
        if (dir == 0) aplicarDesempenho(medirDesempenho());
        else aplicarDesempenho((desempenhoIdx() + d + 3) % 3);
        toast(std::string("Desempenho: ") + DESEMPENHO[desempenhoIdx()], 2500);
        break;
    case OPT_SHADER_SIS: {
        const Game *g = current();
        if (!g) return;
        prefs["shader|" + g->sys->id] = std::to_string((shaderSis(g->sys->id) + d + NSHADERS) % NSHADERS);
        gravarShaderSis(g->sys->id);
        break;
    }
    case OPT_MOLDURA: prefs["moldura"] = prefLigada("moldura", false) ? "0" : "1"; gravarMoldura(prefs["moldura"] == "1"); break;
    case OPT_ONLINE:
        if (dir == 0 && onlineIdx() == 2) {   // A: escrever o IP do amigo
            abrirTecladoFwd("IP do amigo (ex.: 192.168.0.20)", false, [](bool ok) {
                if (ok && !tkTextoFwd().empty()) { prefs["online_ip"] = tkTextoFwd(); gravarOnline(); savePrefs(); }
            });
            return;
        }
        prefs["online"] = std::to_string((onlineIdx() + d + 3) % 3);
        gravarOnline();
        break;
    case OPT_PROTECAO: prefs["protecao"] = std::to_string((protecaoIdx() + d + 4) % 4); break;
    case OPT_MUSICA:
        prefs["musica"] = prefs["musica"] == "1" ? "0" : "1";
        if (prefs["musica"] == "1") {
            if (musicas().empty()) toast("Coloque músicas (.ogg, .mp3, .flac, .wav) na pasta music da SCRAP-DADOS.", 6000);
            prepararSons();
            tocarMusica();
        } else pararMusica();
        break;
    case OPT_SONS: prefs["sons"] = prefs["sons"] != "0" ? "0" : "1"; prepararSons(); tocarSom(somOk); break;
    case OPT_SUSPENDER:
        if (dir == 0) { sysOpen = false; savePrefs(); render(); if (system("/usr/bin/tos-suspender") != 0) {} ultimaTecla = SDL_GetTicks(); }
        return;
    case OPT_DESLIGAR: prefs["desligar"] = std::to_string((desligarIdx() + d + 4) % 4); break;
    case OPT_ENVIAR:
        if (dir == 0) toast("No PC ou no celular, na mesma rede, abra http://" + ipAddr() + ":" + std::to_string(Envio::PORT) + " e arraste os jogos.", 6000);
        return;
    case OPT_PADRAO:
        if (dir == 0)
            abrirConfirmacao("Voltar tudo ao padrão",
                             "Tema, filtros, opções de jogo e do menu voltam ao padrão. Favoritos, saves, perfis e jogos ficam como estão. O ScrapCade reabre.", [] {
                for (auto it = prefs.begin(); it != prefs.end();) {
                    const std::string &k = it->first;
                    bool fica = k.rfind("fav|", 0) == 0 || k.rfind("plays|", 0) == 0 || k.rfind("quando|", 0) == 0 || k == "ultimo";
                    it = fica ? std::next(it) : prefs.erase(it);
                }
                savePrefs();
                gravarJogoCfg();
                restartMenu = true;   // reabre com os padroes
            });
        return;
    case OPT_JOGOS: if (dir == 0) { sysOpen = false; abrirNavegador(2); } return;
    case OPT_ARQUIVOS: if (dir == 0) { sysOpen = false; abrirNavegador(3); } return;
    case OPT_GRATIS: if (dir == 0) { sysOpen = false; abrirGratis(); } return;
    case OPT_CENTRAL: if (dir == 0) { sysOpen = false; abrirCentral(true); } return;
    case OPT_BACKUP: if (dir == 0) copiarSaves(); return;
    case OPT_EJETAR:
        if (dir == 0) toast(Usb::eject() ? "Pode tirar o pen drive." : "Nenhum pen drive em uso.", 4000);
        return;
    case OPT_AUTOUPD:
        prefs["autoupd"] = prefs["autoupd"] == "1" ? "0" : "1";
        break;
    case OPT_FONTE:
        prefs["fonte"] = std::to_string((nivelFonte() + d + 3) % 3);
        T.escala = escalaFonte();
        T.clear();
        break;
    case OPT_THEME:
        if (dir == 0) { sysOpen = false; abrirNavegador(1); return; }
    {
        scanTemas();
        int total = NTEMAS + int(temasUser.size());
        int cur = temaUser >= 0 ? NTEMAS + temaUser : theme;
        cur = (cur + d + total) % total;
        if (cur < NTEMAS) { theme = cur; temaUser = -1; prefs["tema_usuario"] = ""; }
        else { temaUser = cur - NTEMAS; theme = temasUser[temaUser].base; prefs["tema_usuario"] = temasUser[temaUser].pasta; }
        prefs["theme"] = std::to_string(theme);
    }
        clearCards();
        clearBacks();
        break;
    case OPT_ANIM:
        ANIM_MS = ANIM_MS < 200 ? 200 : 130;
        prefs["anim"] = ANIM_MS < 200 ? "rapida" : "normal";
        break;
    case OPT_COVERS:
        showCovers = !showCovers;
        prefs["covers"] = showCovers ? "1" : "0";
        clearCards();
        break;
    case OPT_BG:
        showBackdrop = !showBackdrop;
        prefs["backdrop"] = showBackdrop ? "1" : "0";
        backdropKey = "\x01";
        break;
    case OPT_ENGINE: {
        auto v = engines();
        if (v.empty()) return;
        if (dir != 0) {
            int i = int(std::find(v.begin(), v.end(), engineWant) - v.begin());
            engineWant = v[(i + dir + int(v.size()) * 2) % int(v.size())];
            return;
        }
        if (engineWant == engineNow) return;
        prefs["engine"] = engineWant;
        savePrefs();
        restartMenu = true;   // o laco principal fecha a tela e reabre o ScrapCade com o motor novo
        return;
    }
    case OPT_PERFIL: if (dir == 0) { sysOpen = false; abrirPerfis(); } return;
    case OPT_ENERGIA:
        if (!energiaDisponivel()) return;
        aplicarEnergia((energia + (dir == 0 ? 1 : dir) + 3) % 3);
        toast(std::string("Energia: ") + ENERGIA[energia] +
              (energia == 0 ? " (bateria dura mais)" : energia == 2 ? " (o mais rápido possível)" : ""), 2500);
        return;
    case OPT_VOLUME:
        if (volume == -2) readVolume();
        if (dir == 0) testSound();
        else setVolume((volume < 0 ? 0 : volume) + dir * 10);
        return;
    case OPT_REDE: if (dir == 0) { sysOpen = false; openRede(); } return;
    case OPT_BLUETOOTH:
        if (dir != 0) return;
        sysOpen = false;
        btStage = 1;
        btSel = 0;
        btScan();
        return;
    case OPT_SAMBA: trocarServico("samba", "on"); return;
    case OPT_SSH: ligarSSH(); return;
    case OPT_CONTROLE:
        if (dir != 0) return;
        if (SDL_NumJoysticks() == 0) { toast("Nenhum controle ligado: ligue um controle USB ou pareie pelo Bluetooth.", 6000); return; }
        sysOpen = false;
        ctlStart(SDL_JoystickOpen(SDL_NumJoysticks() - 1));
        return;
    case OPT_HELP: if (dir == 0) { sysOpen = false; openHelp(); } return;
    case OPT_INSTALL: if (dir == 0) { sysOpen = false; openInstall(); } return;
    case OPT_ATUALIZAR: if (dir == 0) { sysOpen = false; abrirAtualizar(); } return;
    case OPT_BIOS:
        if (dir != 0) return;
        sysOpen = false;
        textTitle = "BIOS dos consoles";
        textLines = Bios::report();
        for (auto &l : textLines) {
            size_t p = l.find("%IP%");
            if (p != std::string::npos) l.replace(p, 4, ipAddr());
        }
        return;
    case OPT_INFO: if (dir == 0) { sysOpen = false; openInfo(); } return;
    case OPT_REBOOT: if (dir == 0) powerOff(true); return;
    case OPT_OFF: if (dir == 0) powerOff(false); return;
    }
    savePrefs();
}

// Teclas e botoes enquanto um painel esta aberto. true = o painel tratou.
enum Btn : int { B_UP, B_DOWN, B_LEFT, B_RIGHT, B_A, B_B, B_SELECT, B_OTHER, B_X, B_START, B_Y };

static bool tecladoInput(int b);
static void ligarSSH();
static bool perfisInput(int b);

static bool netInput(int b) {
    if (!netStage) return false;
    int n;
    {
        std::lock_guard<std::mutex> l(netMu);
        n = int(nets.size());
    }
    if (netStage == 1) {
        if (b == B_UP && n) netSel = (netSel + n - 1) % n;
        if (b == B_DOWN && n) netSel = (netSel + 1) % n;
        if (b == B_X) netScan();
        if (b == B_A && n) { senha.clear(); oskRow = oskCol = 0; netStage = 2; }
        if (b == B_B || b == B_SELECT) { netStage = 0; sysOpen = true; }
    } else if (netStage == 2) {
        int cols = oskRow < 5 ? 10 : 5;
        if (b == B_UP) oskRow = (oskRow + 5) % 6;
        if (b == B_DOWN) oskRow = (oskRow + 1) % 6;
        if (b == B_UP || b == B_DOWN) oskCol = std::min(oskCol, (oskRow < 5 ? 10 : 5) - 1);
        if (b == B_LEFT) oskCol = (oskCol + cols - 1) % cols;
        if (b == B_RIGHT) oskCol = (oskCol + 1) % cols;
        if (b == B_B && !senha.empty()) senha.pop_back();
        if (b == B_START) netConnect();
        if (b == B_SELECT) netStage = 1;
        if (b == B_A) {
            if (oskRow < 5) senha += oskChar(oskRow, oskCol);
            else if (oskCol == 0) oskUpper = !oskUpper;
            else if (oskCol == 1) senha += ' ';
            else if (oskCol == 2) { if (!senha.empty()) senha.pop_back(); }
            else if (oskCol == 3) oskShow = !oskShow;
            else netConnect();
        }
    } else if (netStage == 4) {
        if (b == B_B || b == B_A) { netStage = 1; netScan(); }
    }
    return true;
}

static bool navInput(int b) {
    if (!navModo) return false;
    int n = int(navItens.size());
    if (navAcao == 2) {   // confirmar apagar
        if (b == B_A) arqApagar();
        if (b == B_A || b == B_B) navAcao = 0;
        return true;
    }
    if (navAcao == 1) {   // lista de acoes
        int na = int(navAcoes.size());
        if (b == B_UP && na) navAcaoSel = (navAcaoSel + na - 1) % na;
        if (b == B_DOWN && na) navAcaoSel = (navAcaoSel + 1) % na;
        if (b == B_B) navAcao = 0;
        if (b == B_A && navAcaoSel < na) {
            std::string a = navAcoes[navAcaoSel];
            navAcao = 0;
            const ItemNav &it = navItens[navSel];
            if (a == "Copiar" || a == "Mover") {
                navClip = it.caminho;
                navClipMover = a == "Mover";
                navAviso(std::string(navClipMover ? "Recortado: " : "Copiado: ") + it.nome + ". Abra a pasta de destino e aperte X para colar.");
            } else if (a == "Colar aqui") arqColar();
            else if (a == "Clonar") arqClonar();
            else if (a == "Renomear") arqRenomear();
            else if (a == "Nova pasta") arqNovaPasta();
            else if (a.rfind("Apagar", 0) == 0) navAcao = 2;
        }
        return true;
    }
    bool mexe = navDir.rfind("/userdata", 0) == 0;   // pen drive: so leitura
    if (navModo == 3 && b == B_X && !navDir.empty()) {   // colar aqui (como no iChroma)
        if (navClip.empty()) navAviso("Não há nada na memória: use Y > Copiar ou Mover.");
        else if (!mexe) navAviso("Não dá para colar no pen drive: ele é só leitura.");
        else arqColar();
        return true;
    }
    if (navModo == 3 && b == B_Y && !navDir.empty()) {   // acoes do gerenciador
        bool valido = navSel < n && !navItens[navSel].caminho.empty();
        navAcoes.clear();
        if (valido) navAcoes.push_back("Copiar");
        if (valido && mexe) { navAcoes.push_back("Mover"); navAcoes.push_back("Clonar"); navAcoes.push_back("Renomear"); }
        if (!navClip.empty() && mexe) navAcoes.push_back("Colar aqui");
        if (mexe) navAcoes.push_back("Nova pasta");
        if (valido && mexe) navAcoes.push_back(navDir == LIXEIRA ? "Apagar de vez" : "Apagar (vai para a Lixeira)");
        navAcaoSel = 0;
        if (!navAcoes.empty()) navAcao = 1;
        return true;
    }
    if (b == B_UP && n) navSel = (navSel + n - 1) % n;
    if (b == B_DOWN && n) navSel = (navSel + 1) % n;
    auto subir = [] {
        bool raiz = std::find(navRaizes.begin(), navRaizes.end(), navDir) != navRaizes.end();
        navDir = raiz ? "" : navDir.substr(0, navDir.rfind('/'));
        navListar();
    };
    if (b == B_B) {
        if (navDir.empty()) { navModo = 0; sysOpen = true; }
        else subir();
        return true;
    }
    if (b == B_A && navSel < n) {
        ItemNav it = navItens[navSel];
        if (it.pasta && it.caminho.empty()) subir();
        else if (it.pasta) { navDir = it.caminho; navListar(); }
        else if (navModo == 1) navUsarImagem(it);
        else if (navModo == 3) navAviso("Use Y para copiar, mover, clonar, renomear ou apagar.");
        else navCopiarJogo(it);
    }
    if (b == B_X && navModo == 2 && navSel < n && !navDir.empty() && navItens[navSel].pasta && !navItens[navSel].caminho.empty())
        navCopiarJogo(navItens[navSel]);
    return true;
}

static bool hdInput(int b) {
    if (!hdStage) return false;
    if (b == B_A) { respondeuHD(); openInstall(); }
    else if (b == B_B || b == B_SELECT) { respondeuHD(); toast("Fica para depois: Sistema > Instalar no disco do computador", 5000); }
    return true;
}

static bool centralInput(int b) {
    if (!centralOn) return false;
    if (b == B_B || b == B_A) { centralOn = false; if (centralDoPainel) sysOpen = true; }
    return true;
}

static bool gratisInput(int b) {
    if (!gratisOn) return false;
    if (b == B_UP) gratisSel = (gratisSel + NGRATIS - 1) % NGRATIS;
    if (b == B_DOWN) gratisSel = (gratisSel + 1) % NGRATIS;
    if (b == B_A) gratisBaixar(gratisSel);
    if (b == B_B) { gratisOn = false; sysOpen = true; }
    return true;
}

static bool pmInput(int b) {
    if (!pmStage) return false;
    if (pmStage == 2 && (b == B_A || b == B_B)) pmStage = 0;
    return true;     // baixando: os botoes esperam
}

static bool updInput(int b) {
    if (!updStage) return false;
    std::string nova, ant;
    {
        std::lock_guard<std::mutex> l(updMu);
        nova = updNova;
        ant = updAnterior;
    }
    bool falhou = nova.rfind("falhou:", 0) == 0;   // ARM: a publicada ja nao ligou aqui; o a tenta de novo
    if (updStage == 2 && b == B_A && nova == "pronta") powerOff(true);
    else if (updStage == 2 && b == B_A && !updVolta && falhou) instalarAtualizacao(true);
    else if (updStage == 2 && b == B_A && !updVolta && !nova.empty() && nova != "erro" && nova != "baixando") instalarAtualizacao();
    else if (updStage == 2 && b == B_Y && !updVolta && !ant.empty()) voltarAnterior();
    else if (updStage == 4 && b == B_A && updMsg.rfind("ERRO", 0) != 0) powerOff(true);
    else if ((updStage == 2 || updStage == 4) && (b == B_B || b == B_A)) { updStage = 0; updVolta = false; sysOpen = true; }
    return true;
}

static bool btInput(int b) {
    if (!btStage) return false;
    int n;
    {
        std::lock_guard<std::mutex> l(btMu);
        n = int(btLista.size());
    }
    if (btStage == 1) {
        if (b == B_UP && n) btSel = (btSel + n - 1) % n;
        if (b == B_DOWN && n) btSel = (btSel + 1) % n;
        if (b == B_X) btScan();
        if (b == B_A && n) btConnect();
        if (b == B_B || b == B_SELECT) { btStage = 0; sysOpen = true; }
    } else if (btStage == 3) {
        if (b == B_A || b == B_B) { btStage = 1; btScan(); }
    }
    return true;
}

static bool installInput(int b) {
    if (!instStage) return false;
    if (instStage == 1) {
        if (b == B_UP && !disks.empty()) diskSel = (diskSel + int(disks.size()) - 1) % int(disks.size());
        if (b == B_DOWN && !disks.empty()) diskSel = (diskSel + 1) % int(disks.size());
        if (b == B_A && !disks.empty()) { instStage = 2; instLado = disks[diskSel].windows && disks[diskSel].livre >= 8; }
        if (b == B_B || b == B_SELECT) { instStage = 0; sysOpen = true; }
    } else if (instStage == 2) {
        if (b == B_LEFT || b == B_RIGHT) copyGames = !copyGames;
        if ((b == B_UP || b == B_DOWN) && disks[diskSel].windows && disks[diskSel].livre >= 8) instLado = !instLado;
        if (b == B_A) startInstall();
        if (b == B_B) instStage = 1;
    } else if (instStage == 4) {
        if (b == B_B || b == B_A) { instStage = 0; sysOpen = true; }
    }
    return true;   // instalando: nada mexe no menu
}

static bool confirmacaoInput(int b) {
    if (confTitulo.empty()) return false;
    if (b == B_A) { auto f = confAcao; confTitulo.clear(); confAcao = nullptr; if (f) f(); }
    else if (b == B_B) confTitulo.clear();
    return true;
}

static bool energiaInput(int b) {
    if (!energiaMenu) return false;
    const int n = energiaN();
    if (b == B_UP) energiaMenu = (energiaMenu + n - 2) % n + 1;
    if (b == B_DOWN) energiaMenu = energiaMenu % n + 1;
    if (b == B_B) energiaMenu = 0;
    if (b == B_A) {
        int o = energiaMenu - 1 + energiaPrimeira();   // 0 Suspender, 1 Reiniciar, 2 Desligar, 3 Cancelar
        energiaMenu = 0;
        if (o == 0) { savePrefs(); render(); if (system("/usr/bin/tos-suspender") != 0) {} ultimaTecla = SDL_GetTicks(); }
        else if (o == 1) powerOff(true);
        else if (o == 2) powerOff(false);
    }
    return true;
}

// ---- colecoes: lista com as colecoes existentes e "Nova colecao"; A poe ou tira o jogo
static bool colOn = false;
static int colSel = 0;
static void abrirColecoes() { colOn = true; colSel = 0; }
static void colecaoAlterna(const std::string &c, const Game &g) {
    std::string k = "col|" + c + "|" + g.key();
    bool tinha = prefs.erase(k) > 0;
    if (!tinha) prefs[k] = "1";
    savePrefs();
    std::string f = filter;
    buildFilters();
    if (f.rfind(F_COL, 0) == 0 && std::find(filters.begin(), filters.end(), f) == filters.end()) filter = F_ALL;
    applyFilter();
    toast(tinha ? "Tirado de " + c : "Colocado em " + c, 2500);
}
static bool colecaoInput(Btn b) {
    if (!colOn) return false;
    auto cs = colecoes();
    int n = int(cs.size()) + 1;
    const Game *g = current();
    if (b == B_UP) colSel = (colSel + n - 1) % n;
    else if (b == B_DOWN) colSel = (colSel + 1) % n;
    else if (b == B_B || b == B_SELECT) colOn = false;
    else if (b == B_A && g) {
        if (colSel < int(cs.size())) colecaoAlterna(cs[colSel], *g);
        else {
            Game copia = *g;
            abrirTecladoFwd("Nome da coleção nova", false, [copia](bool ok) {
                std::string nome = tkTextoFwd();
                for (auto &c : nome) if (c == '|') c = '-';
                if (ok && !nome.empty()) colecaoAlterna(nome, copia);
            });
        }
    }
    return true;
}
static void drawColecoes() {
    if (!colOn) return;
    const Game *g = current();
    auto cs = colecoes();
    float u = G.u, w = std::min(G.W - 40 * u, 360 * u), lh = 16 * u, h = 58 * u + (cs.size() + 1) * lh;
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    G.roundRect(x, y, w, h, 8 * u, 0xF2202329);
    T.draw("Coleções", x + 14 * u, y + 16 * u, 13, true, 0xFFFFFFFF, 0, w - 28 * u);
    for (int i = 0; i <= int(cs.size()); i++) {
        float ly = y + 38 * u + i * lh;
        if (i == colSel) G.roundRect(x + 8 * u, ly - lh * 0.55f, w - 16 * u, lh, 4 * u, 0x40FFFFFF);
        std::string t = i < int(cs.size()) ? ((g && naColecao(cs[i], *g)) ? "✓  " : "     ") + cs[i] : "+  Nova coleção";
        T.draw(t, x + 16 * u, ly, 10, false, 0xFFDDE1E8, 0, w - 32 * u);
    }
    T.draw("A põe ou tira o jogo     B fecha", x + w - 14 * u, y + h - 10 * u, 8, false, 0x99FFFFFF, 2);
}

static bool panelInput(Btn b) {
    if (ctlStep >= 0) return true;   // configurando controle: o menu nao mexe
    if (energiaInput(b)) return true;
    if (confirmacaoInput(b)) return true;
    if (tecladoInput(b)) return true;
    if (perfisInput(b)) return true;
    if (netInput(b)) return true;
    if (btInput(b)) return true;
    if (updInput(b)) return true;
    if (pmInput(b)) return true;
    if (hdInput(b)) return true;
    if (navInput(b)) return true;
    if (centralInput(b)) return true;
    if (gratisInput(b)) return true;
    if (colecaoInput(b)) return true;
    if (details && !sysOpen && b == B_A && current()) { abrirColecoes(); return true; }
    if (installInput(b)) return true;
    if (!textTitle.empty()) {
        if (b == B_B || b == B_A || b == B_SELECT) { textTitle.clear(); sysOpen = true; }
        return true;
    }
    if (!sysOpen) return false;
    switch (b) {
    case B_UP: painelMover(-1); break;
    case B_DOWN: painelMover(1); break;
    case B_LEFT: optAction(-1); break;
    case B_RIGHT: optAction(1); break;
    case B_A: optAction(0); break;
    case B_B: case B_SELECT: sysOpen = false; break;
    default: break;
    }
    return true;
}

static void openSystem() {
    sysOpen = true;
    readVolume();
    optSel = 0;
    readUsage();
    barsAt = SDL_GetTicks();
}

// ------------------------------------------------------------------ perfis de jogador (tela "Quem vai jogar?")
//
// Cada perfil tem as suas preferencias (favoritos, mais jogados, tema, ultimo jogo) e os seus saves.
// Os jogos sao os mesmos para todos. Dados em SCRAP-DADOS/system/perfis.txt e system/perfis/<id>/.
// O perfil 1 usa os saves que ja existiam (saves/<console>); os outros, saves/<console>/perfil-<id>.

std::vector<Perfil> perfis;
int perfilAtual = -1;
static const std::string PERFIS_FILE = "/userdata/system/perfis.txt";
static const std::string PERFIS_DIR = "/userdata/system/perfis";
static const std::string PERFIL_AGORA = "/tmp/tos-perfil";   // some ao desligar: ao ligar, pergunta de novo

struct Avatar { uint32_t cor; const char *simbolo; };
static const Avatar AVATARES[] = {
    {0xFF32E6A8, "★"}, {0xFF2B68C8, "♫"}, {0xFFC93636, "♥"}, {0xFFD9822B, "⚡"}, {0xFF6C47C9, "♛"},
    {0xFF1E9C4A, "♣"}, {0xFF2E9EC8, "✈"}, {0xFFE0B020, "☀"}, {0xFFE0356B, "♦"}, {0xFF4A4D52, "♠"},
    {0xFF8A5A2B, "☂"}, {0xFF19B0B0, "☺"},
};
static const int NAVATARES = int(sizeof(AVATARES) / sizeof(AVATARES[0]));
static int totalAvatares() { return NAVATARES + int(avatarExtras.size()); }

static std::string sha256(const std::string &t) {
    unsigned char d[EVP_MAX_MD_SIZE];
    unsigned int n = 0;
    EVP_Digest(t.data(), t.size(), d, &n, EVP_sha256(), nullptr);
    std::string h;
    char b[3];
    for (unsigned i = 0; i < n; i++) { snprintf(b, sizeof b, "%02x", d[i]); h += b; }
    return h;
}

static void loadPerfis() {
    perfis.clear();
    std::ifstream f(PERFIS_FILE);
    std::string l;
    while (std::getline(f, l)) {
        std::vector<std::string> c;
        std::stringstream ss(l);
        std::string x;
        while (std::getline(ss, x, '|')) c.push_back(x);
        if (c.size() >= 3) perfis.push_back({c[0], c[1], c.size() > 3 ? c[3] : "", std::max(0, atoi(c[2].c_str()))});
    }
}

static void savePerfis() {
    mkdirs(PERFIS_DIR);
    std::string tmp = PERFIS_FILE + ".tmp";
    {
        std::ofstream f(tmp);
        for (auto &p : perfis) f << p.id << "|" << p.nome << "|" << p.avatar << "|" << p.hash << "\n";
    }
    rename(tmp.c_str(), PERFIS_FILE.c_str());
    sync();
}

static std::string perfilNome() { return perfilAtual >= 0 ? perfis[perfilAtual].nome : "nenhum"; }

// Foto propria: system/perfis/<id>/avatar.png (ou .jpg), colocada pela pagina de Arquivos
static std::string fotoPerfil(const Perfil &p) {
    for (const char *e : {"/avatar.png", "/avatar.jpg", "/avatar.jpeg"})
        if (isFile(PERFIS_DIR + "/" + p.id + e)) return PERFIS_DIR + "/" + p.id + e;
    return "";
}

static void drawAvatar(const Perfil *p, int av, float x, float y, float s) {
    float u = G.u;
    std::string foto = p ? fotoPerfil(*p) : "";
    if (!foto.empty()) {
        if (SDL_Texture *t = image(foto)) {
            G.roundRect(x, y, s, s, 6 * u, 0xFF101428);
            G.imageFit(t, x, y, s, s);
            return;
        }
    }
    int idx = (p ? p->avatar : av) % totalAvatares();
    if (idx >= NAVATARES) {   // avatar do usuario (pasta themes)
        if (SDL_Texture *t = image(avatarExtras[idx - NAVATARES])) {
            G.roundRect(x, y, s, s, 6 * u, 0xFF101428);
            G.imageFit(t, x, y, s, s);
            return;
        }
        idx %= NAVATARES;
    }
    const Avatar &a = AVATARES[idx];
    G.gradientV(x, y, s, s, lighten(a.cor, 0.25f), darken(a.cor, 0.25f));
    G.roundRectStroke(x, y, s, s, 2 * u, std::max(1.0f, u), 0x40FFFFFF);
    T.draw(a.simbolo, x + s / 2, y + s * 0.47f, s / u * 0.5f, true, 0xFFFFFFFF, 1);
}

static void login(int i) {
    if (perfilAtual >= 0) savePrefs();
    perfilAtual = i;
    const Perfil &p = perfis[i];
    std::string dir = PERFIS_DIR + "/" + p.id;
    mkdirs(dir);
    std::string novo = dir + "/scrapcade.conf";
    // primeiro perfil: herda as preferencias de antes dos perfis (favoritos, tema...)
    if (!isFile(novo) && p.id == "1" && isFile("/userdata/system/scrapcade.conf")) {
        std::ifstream in("/userdata/system/scrapcade.conf", std::ios::binary);
        std::ofstream(novo, std::ios::binary) << in.rdbuf();
    }
    std::string engine = prefs["engine"];
    CONF_FILE = novo;
    prefs.clear();
    loadPrefs();
    if (!engine.empty() && prefs["engine"].empty()) prefs["engine"] = engine;
    // perfil novo (ou de antes do desempenho automatico): mede o PC, como o menu faz ao ligar. Sem isso o nivel vazio
    // valia Fraco: emuladores leves, miniatura parada e o aviso de PC fraco nos consoles pesados
    if (prefs["desempenho"].empty()) aplicarDesempenho(medirDesempenho());
    aplicarTemaPrefs();
    T.escala = escalaFonte();
    T.clear();
    ANIM_MS = prefs["anim"] == "rapida" ? 130 : 200;
    showCovers = prefs["covers"] != "0";
    showBackdrop = prefs["backdrop"] != "0";
    fprintf(stderr, "scrapcade: desempenho %d no perfil %s%s\n", desempenhoIdx(), p.id.c_str(),
            videoAcelerado() ? "" : ", video sem aceleracao (miniatura parada)");   // a bateria le o nivel do perfil
    clearCards();
    clearBacks();
    buildFilters();
    applyFilter();
    for (size_t k = 0; k < view.size(); k++)
        if (view[k].key() == prefs["ultimo"]) { target = int(k); pos = float(target); break; }
    memoriaLista.clear();   // a memoria das listas era de quem jogava antes
    aplicarTelaInicial();   // cada perfil tem a sua Tela inicial (e o console do seu ultimo jogo)
    std::ofstream(PERFIL_AGORA) << p.id << "|" << p.nome << "\n";   // o tos-jogar usa (saves do perfil)
    toast("Olá, " + p.nome + "!", 2500);
}

// ---- teclado na tela (nome e senha do perfil; o teclado do PC tambem funciona)
static bool tkOn = false, tkOculto = false, tkUp = false, tkVer = false;
static std::string tkTitulo, tkTexto;
static int tkR = 1, tkC = 0;
static std::function<void(bool)> tkFim;

static void abrirTeclado(const std::string &titulo, bool oculto, std::function<void(bool)> fim) {
    tkOn = true;
    tkTitulo = titulo;
    tkTexto.clear();
    tkOculto = oculto;
    tkVer = false;
    tkR = 1;
    tkC = 0;
    tkFim = fim;
}

static void abrirTecladoFwd(const std::string &titulo, bool oculto, std::function<void(bool)> fim) { abrirTeclado(titulo, oculto, fim); }
static std::string tkTextoFwd() { return tkTexto; }

static void fecharTeclado(bool ok) {
    tkOn = false;
    auto f = tkFim;
    if (f) f(ok);
}

static void drawTeclado() {
    if (!tkOn) return;
    float u = G.u, w = std::min(G.W - 24.0f * u, 440 * u), kh = 6 * 18 * u;
    float h = 22 * u + 16 * u + 2 * 14 * u + kh + 26 * u;
    float x = (G.W - w) / 2, y = (G.H - h) / 2;
    float top = whitePanel(tkTitulo, x, y, w, h) + 10 * u;
    std::string mostra = tkOculto && !tkVer ? std::string(tkTexto.size(), '*') : tkTexto;
    G.roundRect(x + 14 * u, top, w - 28 * u, 16 * u, 3 * u, 0xFFF1F2F4);
    T.draw(mostra + "_", x + 20 * u, top + 8 * u, 10, false, 0xFF1E9C4A, 0, w - 40 * u);
    float ky = top + 26 * u, kw = (w - 28 * u) / 10;
    static const char *ESP[] = {"Aa", "espaço", "apagar", "ver", "OK"};
    for (int rr = 0; rr < 6; rr++) {
        int cols = rr < 5 ? 10 : 5;
        float cw = rr < 5 ? kw : (w - 28 * u) / 5;
        for (int cc = 0; cc < cols; cc++) {
            bool sel = rr == tkR && cc == tkC;
            float bx = x + 14 * u + cc * cw, by = ky + rr * 18 * u;
            G.roundRect(bx + u, by + u, cw - 2 * u, 16 * u, 3 * u, sel ? 0xFF2CCF9A : 0xFF4A4D52);
            char ch = rr < 5 ? (tkUp ? char(toupper((unsigned char)OSK[rr][cc])) : OSK[rr][cc]) : 0;
            T.draw(rr < 5 ? std::string(1, ch) : ESP[cc], bx + cw / 2, by + 9 * u, rr < 5 ? 10 : 8.5f, rr < 5, 0xFFFFFFFF, 1);
        }
    }
    static const char *H[] = {"ud lr", "teclas", "a", "digitar", "b", "apagar", "start", "pronto"};
    panelHints(H, 8, x, y + h, w);
}

// ---- tela de perfis
static int profStage = 0;    // 0 fechada, 1 escolher, 2 avatar do perfil novo, 3 confirmar apagar
static int profSel = 0, profAvatar = 0;
static std::string profNomeNovo;

static void abrirPerfis() {
    loadPerfis();
    profStage = 1;
    profSel = perfilAtual >= 0 ? perfilAtual : 0;
}

static void criarPerfil() {
    abrirTeclado("Novo perfil: escreva o nome", false, [](bool ok) {
        while (!tkTexto.empty() && tkTexto.back() == ' ') tkTexto.pop_back();
        if (!ok || tkTexto.empty()) return;
        std::string n = tkTexto;
        std::replace(n.begin(), n.end(), '|', ' ');
        profNomeNovo = n.substr(0, 24);
        scanTemas();   // avatares colocados agora na pasta themes
        profAvatar = int(perfis.size()) % NAVATARES;
        profStage = 2;
    });
}

// ---- assistente de primeiro uso (depois do primeiro perfil): rede, se o PC estiver sem conexao, e o controle
static int assistente = 0;   // 1: a tela de Rede foi aberta pelo assistente
static void assistenteControle() {
    if (SDL_NumJoysticks() > 0) {
        const char *n = SDL_JoystickNameForIndex(0);
        toast(std::string("Tudo pronto! Controle: ") + (n ? n : "conectado") + ". Select abre o painel Sistema.", 5000);
    } else {
        toast("Tudo pronto! Para jogar com controle, ligue um USB ou pareie pelo Bluetooth (Sistema > Controle e som).", 6500);
    }
}
static void iniciarAssistente() {
    if (ipAddr() == "sem rede") {
        openRede();
        assistente = 1;
        toast("Primeiro uso: conecte a rede (cabo ou Wi-Fi) para baixar capas e atualizações. B pula.", 6000);
    } else {
        assistenteControle();
    }
}

static void salvarPerfilNovo(const std::string &senha) {
    int maior = 0;
    for (auto &p : perfis) maior = std::max(maior, atoi(p.id.c_str()));
    perfis.push_back({std::to_string(maior + 1), profNomeNovo, senha.empty() ? "" : sha256(senha), profAvatar});
    savePerfis();
    profStage = 0;
    login(int(perfis.size()) - 1);
    if (perfis.size() == 1) iniciarAssistente();   // primeiro perfil do aparelho: o assistente curto
}

static void entrar(int i) {
    if (perfis[i].hash.empty()) { profStage = 0; login(i); return; }
    abrirTeclado("Senha de " + perfis[i].nome, true, [i](bool ok) {
        if (!ok) return;
        if (sha256(tkTexto) == perfis[i].hash) { profStage = 0; login(i); }
        else toast("Senha errada.", 2500);
    });
}

static void drawPerfis() {
    if (!profStage) return;
    float u = G.u;
    SDL_RenderCopy(G.r, background(0xFF2B68C8), nullptr, nullptr);
    G.fillRect(0, 0, float(G.W), float(G.H), 0x50000000);
    int n = int(perfis.size()) + 1;   // + "Novo perfil"
    if (profStage == 1 || profStage == 3) {
        if (SDL_Texture *lg = image(DATA + "/web/logo.png")) {   // logo do ScrapCade OS em cima (fundo transparente)
            float lh = G.H * 0.075f, lw = lh * 1489 / 200;
            G.imageFit(lg, (G.W - lw) / 2, G.H * 0.02f, lw, lh, true);
        }
        T.draw(perfis.empty() ? "Bem-vindo ao ScrapCade OS!" : "Quem vai jogar?", G.W / 2.0f, G.H * 0.18f, 20, true, 0xFFFFFFFF, 1);
        T.draw(perfis.empty() ? "Crie o seu perfil: cada pessoa tem os seus favoritos e os seus saves." :
                                "Cada perfil tem os seus favoritos e os seus saves.",
               G.W / 2.0f, G.H * 0.18f + 22 * u, 10, false, 0xDDFFFFFF, 1);
        float s = 86 * u, gap = 18 * u, tw = n * s + (n - 1) * gap;
        float x0 = std::min((G.W - tw) / 2, G.W / 2.0f - s / 2 - profSel * (s + gap)), y0 = G.H * 0.40f;
        if (tw <= G.W - 40 * u) x0 = (G.W - tw) / 2;
        for (int i = 0; i < n; i++) {
            bool sel = i == profSel;
            float k = sel ? 1.12f : 1.0f, ss = s * k, x = x0 + i * (s + gap) - (ss - s) / 2, y = y0 - (ss - s) / 2;
            if (x + ss < 0 || x > G.W) continue;
            if (i < int(perfis.size())) drawAvatar(&perfis[i], 0, x, y, ss);
            else {
                G.roundRect(x, y, ss, ss, 4 * u, 0xC0303338);
                T.draw("+", x + ss / 2, y + ss * 0.45f, ss / u * 0.5f, false, 0xFFFFFFFF, 1);
            }
            if (sel) G.roundRectStroke(x - 3 * u, y - 3 * u, ss + 6 * u, ss + 6 * u, 5 * u, 2.5f * u, 0xFF32E6A8);
            std::string nome = i < int(perfis.size()) ? perfis[i].nome : "Novo perfil";
            T.draw(nome, x + ss / 2, y + ss + 14 * u, sel ? 11 : 9.5f, sel, 0xFFFFFFFF, 1, s + gap);
            if (i < int(perfis.size()) && !perfis[i].hash.empty())
                T.draw("com senha", x + ss / 2, y + ss + 28 * u, 7.5f, false, 0xAAFFFFFF, 1);
        }
        if (profStage == 3 && profSel < int(perfis.size())) {
            float w = std::min(G.W - 24.0f * u, 400 * u), h = 92 * u, x = (G.W - w) / 2, y = (G.H - h) / 2;
            float top = whitePanel("Apagar perfil", x, y, w, h) + 14 * u;
            T.draw("Apagar o perfil " + perfis[profSel].nome + "?", x + 14 * u, top, 10, true, 0xFF2B2E33, 0, w - 28 * u);
            T.draw("Os jogos e os saves continuam guardados.", x + 14 * u, top + 16 * u, 9, false, 0xFF5E6269);
            static const char *HC[] = {"a", "apagar", "b", "voltar"};
            panelHints(HC, 4, x, y + h, w);
        }
        // barra de botoes no estilo Aurora
        float hh = HINT_H * u, hy = G.H - hh;
        G.fillRect(0, hy, float(G.W), hh, 0xF7FFFFFF);
        static const char *H[] = {"lr", "escolher", "a", "entrar", "y", "apagar perfil"};
        float hx = 12 * u, cy = hy + hh / 2, is = 15.5f * u;
        for (int i = 0; i < (perfis.empty() ? 4 : 6); i += 2) {
            std::stringstream ss2(H[i]);
            std::string kk;
            while (ss2 >> kk) {
                if (SDL_Texture *t = image(DATA + "/botoes/" + kk + ".png")) {
                    SDL_FRect d{hx, cy - is / 2, is, is};
                    SDL_RenderCopyF(G.r, t, nullptr, &d);
                }
                hx += is + u;
            }
            T.draw(H[i + 1], hx + 2 * u, cy, 9.5f, false, 0xFF5E6269);
            hx += 2 * u + T.width(H[i + 1], 9.5f, false) + 13 * u;
        }
    } else if (profStage == 2) {   // escolher o avatar do perfil novo
        T.draw("Escolha o avatar de " + profNomeNovo, G.W / 2.0f, G.H * 0.18f, 16, true, 0xFFFFFFFF, 1);
        int nav = totalAvatares(), rows = (nav + 5) / 6;
        float gap = 10 * u, s = std::min(58 * u, (G.H * 0.44f - (rows - 1) * gap) / rows);
        float tw = 6 * s + 5 * gap, x0 = (G.W - tw) / 2, y0 = G.H * 0.30f;
        for (int i = 0; i < nav; i++) {
            float x = x0 + (i % 6) * (s + gap), y = y0 + (i / 6) * (s + gap);
            drawAvatar(nullptr, i, x, y, s);
            if (i == profAvatar) G.roundRectStroke(x - 3 * u, y - 3 * u, s + 6 * u, s + 6 * u, 4 * u, 2.5f * u, 0xFF32E6A8);
        }
        T.draw("Avatares seus: imagens na pasta themes/avatares. Foto do perfil: avatar.png na pasta Perfis.",
               G.W / 2.0f, y0 + rows * (s + gap) + 6 * u, 8.5f, false, 0xCCFFFFFF, 1);
        T.draw("A: escolher este  •  depois você pode pôr uma senha (opcional)", G.W / 2.0f,
               y0 + rows * (s + gap) + 22 * u, 9, false, 0xFFFFFFFF, 1);
    }
}

// ------------------------------------------------------------------ acoes do gerenciador de arquivos

static void arqColar() {
    if (navClip.empty() || navDir.empty()) return;
    std::string origem = navClip, nome = navClip.substr(navClip.rfind('/') + 1), pasta = navDir;
    bool mover = navClipMover;
    if (pasta == origem || pasta.rfind(origem + "/", 0) == 0) { navAviso("Não dá para colar uma pasta dentro dela mesma."); return; }
    navAviso(std::string(mover ? "Movendo " : "Copiando ") + nome + "...");
    if (mover) navClip.clear();
    std::thread([origem, nome, pasta, mover] {
        std::string dst = Arquivos::freeName(pasta, nome);
        bool ok = mover && rename(origem.c_str(), dst.c_str()) == 0;   // mesma particao: so troca o nome
        if (!ok) {
            ok = Arquivos::copy(origem, dst);
            if (ok && mover) Arquivos::del(origem);
            if (!ok) Arquivos::del(dst);
        }
        sync();
        navAviso(ok ? nome + (mover ? " movido." : " copiado.") : "Não deu para colar " + nome + " (falta espaço?).");
        navRecarregar = true;
        redraw();
    }).detach();
}

// Clonar (como no iChroma): uma copia na mesma pasta, com outro nome
static void arqClonar() {
    if (navSel >= int(navItens.size()) || navItens[navSel].caminho.empty()) return;
    std::string origem = navItens[navSel].caminho, nome = navItens[navSel].nome, pasta = navDir;
    navAviso("Clonando " + nome + "...");
    std::thread([origem, nome, pasta] {
        std::string dst = Arquivos::freeName(pasta, nome);
        bool ok = Arquivos::copy(origem, dst);
        if (!ok) Arquivos::del(dst);
        sync();
        navAviso(ok ? nome + " clonado: " + dst.substr(dst.rfind('/') + 1) : "Não deu para clonar " + nome + " (falta espaço?).");
        navRecarregar = true;
        redraw();
    }).detach();
}

static void arqRenomear() {
    if (navSel >= int(navItens.size())) return;
    std::string velho = navItens[navSel].caminho, nome = navItens[navSel].nome;
    abrirTeclado("Novo nome para " + nome, false, [velho](bool ok) {
        while (!tkTexto.empty() && tkTexto.back() == ' ') tkTexto.pop_back();
        if (!ok || tkTexto.empty()) return;
        if (Arquivos::badName(tkTexto)) { navAviso("Nome inválido (sem / no nome)."); return; }
        std::string novo = velho.substr(0, velho.rfind('/') + 1) + tkTexto;
        if (isFile(novo) || Arquivos::isDirP(novo)) { navAviso("Já existe um item com esse nome."); return; }
        navAviso(rename(velho.c_str(), novo.c_str()) == 0 ? "Renomeado para " + tkTexto + "." : "Não deu para renomear.");
        sync();
        navRecarregar = true;
    });
    tkTexto = nome;
}

static void arqNovaPasta() {
    std::string pasta = navDir;
    abrirTeclado("Nome da pasta nova", false, [pasta](bool ok) {
        while (!tkTexto.empty() && tkTexto.back() == ' ') tkTexto.pop_back();
        if (!ok || tkTexto.empty()) return;
        if (Arquivos::badName(tkTexto)) { navAviso("Nome inválido (sem / no nome)."); return; }
        navAviso(mkdir((pasta + "/" + tkTexto).c_str(), 0755) == 0 ? "Pasta " + tkTexto + " criada." : "Não deu para criar a pasta.");
        navRecarregar = true;
    });
}

// Apagar manda para a Lixeira (SCRAP-DADOS/Lixeira), de onde da para trazer de volta; dentro dela, apaga de vez
static void arqApagar() {
    if (navSel >= int(navItens.size()) || navItens[navSel].caminho.empty()) return;
    std::string alvo = navItens[navSel].caminho, nome = navItens[navSel].nome;
    if (navClip == alvo) navClip.clear();
    bool ok;
    if (navDir == LIXEIRA) {
        ok = Arquivos::del(alvo);
        navAviso(ok ? nome + " apagado de vez." : "Não deu para apagar " + nome + ".");
    } else {
        mkdirs(LIXEIRA);
        ok = rename(alvo.c_str(), Arquivos::freeName(LIXEIRA, nome).c_str()) == 0;
        navAviso(ok ? nome + " foi para a Lixeira (pasta Lixeira, na SCRAP-DADOS)." : "Não deu para apagar " + nome + ".");
    }
    sync();
    navListar();
}

static bool tecladoInput(int b) {
    if (!tkOn) return false;
    int cols = tkR < 5 ? 10 : 5;
    if (b == B_UP) tkR = (tkR + 5) % 6;
    if (b == B_DOWN) tkR = (tkR + 1) % 6;
    if (b == B_UP || b == B_DOWN) tkC = std::min(tkC, (tkR < 5 ? 10 : 5) - 1);
    if (b == B_LEFT) tkC = (tkC + cols - 1) % cols;
    if (b == B_RIGHT) tkC = (tkC + 1) % cols;
    if (b == B_B) { if (!tkTexto.empty()) tkTexto.pop_back(); else fecharTeclado(false); }
    if (b == B_START) fecharTeclado(true);
    if (b == B_SELECT) fecharTeclado(false);
    if (b == B_A) {
        if (tkR < 5) tkTexto += tkUp ? char(toupper((unsigned char)OSK[tkR][tkC])) : OSK[tkR][tkC];
        else if (tkC == 0) tkUp = !tkUp;
        else if (tkC == 1) tkTexto += ' ';
        else if (tkC == 2) { if (!tkTexto.empty()) tkTexto.pop_back(); }
        else if (tkC == 3) tkVer = !tkVer;
        else fecharTeclado(true);
    }
    return true;
}

// ---- senha do administrador (root): o boot nao pede; o painel pede ao ligar o SSH, com o teclado na tela
static bool semSenhaRoot() {
    std::ifstream in("/etc/shadow");
    std::string l;
    while (std::getline(in, l))
        if (l.compare(0, 5, "root:") == 0) {
            std::string h = l.substr(5, l.find(':', 5) - 5);
            return h.empty() || h[0] == '!' || h[0] == '*';
        }
    return true;
}
static bool gravarSenhaRoot(const std::string &senha) {
    FILE *p = popen("passwd root >/dev/null 2>&1", "w");     // o passwd do BusyBox le as duas vezes da entrada
    if (!p) return false;
    fprintf(p, "%s\n%s\n", senha.c_str(), senha.c_str());
    bool ok = pclose(p) == 0 && !semSenhaRoot();
    if (ok && system("mkdir -p /userdata/system && cp /etc/shadow /userdata/system/shadow && chmod 600 /userdata/system/shadow") != 0) {}
    return ok;
}
static void ligarSSH() {
    if (servico("ssh", "off") || !semSenhaRoot()) { trocarServico("ssh", "off"); return; }
    abrirTeclado("SSH: crie a senha do administrador (root)", true, [](bool ok) {
        if (!ok) return;
        std::string a = tkTexto;
        if (a.size() < 4) { toast("A senha precisa de 4 letras ou mais.", 4000); return; }
        abrirTeclado("Repita a senha", true, [a](bool ok2) {
            if (!ok2) return;
            if (tkTexto != a) { toast("As senhas não conferem. Tente de novo.", 4000); return; }
            if (!gravarSenhaRoot(a)) { toast("Não consegui gravar a senha.", 4000); return; }
            trocarServico("ssh", "off");
        });
    });
}

static bool perfisInput(int b) {
    if (!profStage) return false;
    int n = int(perfis.size()) + 1;
    if (profStage == 1) {
        if (b == B_LEFT) profSel = (profSel + n - 1) % n;
        if (b == B_RIGHT) profSel = (profSel + 1) % n;
        if (b == B_A) { if (profSel < int(perfis.size())) entrar(profSel); else criarPerfil(); }
        if (b == B_Y && profSel < int(perfis.size())) profStage = 3;
        if ((b == B_B || b == B_SELECT) && perfilAtual >= 0) profStage = 0;   // voltar so se ja tem alguem jogando
    } else if (profStage == 2) {
        int nav = totalAvatares();
        if (b == B_LEFT) profAvatar = (profAvatar + nav - 1) % nav;
        if (b == B_RIGHT) profAvatar = (profAvatar + 1) % nav;
        if (b == B_DOWN) profAvatar = (profAvatar + 6) % nav;
        if (b == B_UP) profAvatar = (profAvatar + nav * 6 - 6) % nav;
        if (b == B_A)
            abrirTeclado("Senha de " + profNomeNovo + " (opcional: deixe vazio e aperte Start)", true,
                         [](bool ok) { if (ok) salvarPerfilNovo(tkTexto); });
        if (b == B_B) profStage = 1;
    } else if (profStage == 3) {
        if (b == B_A) {
            bool eraAtual = profSel == perfilAtual;
            perfis.erase(perfis.begin() + profSel);
            savePerfis();
            if (eraAtual) { perfilAtual = -1; remove(PERFIL_AGORA.c_str()); }
            else if (perfilAtual > profSel) perfilAtual--;
            profSel = 0;
            profStage = 1;
        }
        if (b == B_B) profStage = 1;
    }
    return true;
}

// ------------------------------------------------------------------ desenho da tela

// Paineis e avisos por cima do carrossel ou da fileira, e a tela pronta
static void drawPorCima() {
    drawDetails();
    drawSystem();
    drawTextPanel();
    drawInstall();
    drawRede();
    drawBluetooth();
    drawAtualizar();
    drawPortMaster();
    drawNavegador();
    drawGratis();
    drawCentral();
    drawColecoes();
    drawConfirmacao();
    drawPerguntaHD();
    drawControle();
    drawTeclado();
    drawEnergia();
    drawToast();
    drawProtecao();
}

// A tela inteira, sem mostrar: o render() mostra, e o trocaDeTela() guarda numa textura
static void desenharTela() {
    if (profStage) {   // tela de perfis no lugar do carrossel
        drawPerfis();
        drawTeclado();
        drawToast();
        return;
    }
    if (naFileira) {   // fileira de consoles no lugar do carrossel
        drawFileira();
        drawPorCima();
        return;
    }
    int n = int(view.size());
    Uint32 now = SDL_GetTicks();
    if (animating) {
        float t = float(now - animStart) / ANIM_MS;
        if (t >= 1) { t = 1; animating = false; }
        float e = 1 - (1 - t) * (1 - t) * (1 - t);
        pos = animFrom + (target - animFrom) * e;
    } else {
        pos = float(target);
    }
    const Game *g = current();
    // fundo do tema, misturando a cor dos dois consoles vizinhos durante o giro
    uint32_t c0 = 0xFF2B68C8, c1 = c0;
    float fr = 0;
    if (n) {
        int i0 = int(std::floor(pos));
        fr = pos - i0;
        c0 = view[mod(i0, n)].sys->color;
        c1 = view[mod(i0 + 1, n)].sys->color;
    }
    SDL_RenderCopy(G.r, background(c0), nullptr, nullptr);
    if (fr > 0.01f && c1 != c0 && theme != AURORA) {
        SDL_Texture *b1 = background(c1);
        SDL_SetTextureAlphaMod(b1, Uint8(fr * 255));
        SDL_RenderCopy(G.r, b1, nullptr, nullptr);
        SDL_SetTextureAlphaMod(b1, 255);
    }
    // fundo do jogo, aparecendo devagar depois que o carrossel para
    if (showBackdrop && g && !animating && now - lastMove > 250) {
        loadBackdrop(g);
        if (backdrop) {
            float t = std::min(1.0f, (now - lastMove - 250) / 300.0f);
            SDL_SetTextureAlphaMod(backdrop, Uint8(t * 255));
            SDL_RenderCopy(G.r, backdrop, nullptr, nullptr);
            G.fillRect(0, 0, float(G.W), float(G.H), alpha(0, int(t * 0x70)));
        }
    }
    if (n) {
        int base = int(std::lround(pos));
        for (int s = SIDE; s >= 0; s--)
            for (int sign = -1; sign <= 1; sign += 2) {
                if (s == 0 && sign > 0) continue;
                int k = s * sign;
                if (k < -(n - 1) / 2 || k > n / 2) continue;   // poucos jogos: sem capa repetida
                int i = base + k;
                drawCover(view[mod(i, n)], i - pos);
            }
        // guarda so as capas perto da selecionada
        if (cardInfo.size() > size_t(4 * SIDE + 6)) clearCards();
    } else {
        drawEmpty();
    }
    topBar(g);
    titleBar(g);
    hintBar();
    drawPorCima();
}

static SDL_Texture *telaAntes = nullptr;   // a tela de antes da troca entre a fileira e a lista
static Uint32 trocaInicio = 0;
static const Uint32 TROCA_MS = 250;
static bool trocando() { return telaAntes && SDL_GetTicks() - trocaInicio < TROCA_MS; }

static void render() {
    desenharTela();
    if (trocando()) {   // esmaecer: a tela de antes some por cima da nova
        float t = float(SDL_GetTicks() - trocaInicio) / TROCA_MS;
        SDL_SetTextureAlphaMod(telaAntes, Uint8(255 * (1 - t)));
        SDL_RenderCopy(G.r, telaAntes, nullptr, nullptr);
    }
    SDL_RenderPresent(G.r);
}

// ------------------------------------------------------------------ acoes

static void move(int dir) {
    details = false;
    if (view.size() < 2) return;
    animFrom = pos;
    target += dir;
    animStart = lastMove = SDL_GetTicks();
    animating = true;
}

// Setas, direcional e analogico: na fileira anda nela, fora dela no carrossel
static void andar(int dir) {
    if (naFileira) andarFileira(dir);
    else move(dir);
}

static void nextFilter(int dir) {
    if (filters.size() < 2) return;
    int i = int(std::find(filters.begin(), filters.end(), filter) - filters.begin());
    filter = filters[mod(i + dir, int(filters.size()))];
    applyFilter();
    lastMove = SDL_GetTicks();
}

static void toggleFav() {
    if (Fileira::ehDisco(filter)) return;   // o jogo do disco nao vira favorito
    const Game *g = current();
    if (!g) return;
    std::string k = "fav|" + g->key();
    bool on = !isFav(*g);
    if (on) prefs[k] = "1"; else prefs.erase(k);
    savePrefs();
    int at = mod(target, int(view.size()));
    buildFilters();
    applyFilter(at);
    toast(on ? "Adicionado aos favoritos" : "Tirado dos favoritos");
}

// Nucleo libretro de cada console (o tos-jogar usa a mesma tabela): o primeiro da lista que estiver instalado
static std::string coreOf(const std::string &id) {
    static const std::map<std::string, std::vector<std::string>> m = {
        {"nes", {"mesen", "fceumm"}}, {"snes", {"snes9x", "snes9x2010"}}, {"megadrive", {"genesis_plus_gx", "picodrive"}},
        {"gb", {"gambatte"}}, {"gbc", {"gambatte"}}, {"gba", {"mgba", "gpsp"}}, {"psx", {"pcsx_rearmed"}},
        {"n64", {"mupen64plus_next"}}, {"arcade", {"fbneo"}}, {"neogeo", {"fbneo"}}, {"psp", {"ppsspp"}},
        {"nds", {"melonds"}}, {"saturn", {"mednafen_saturn"}}, {"dreamcast", {"flycast"}}, {"doom", {"prboom"}}, {"dos", {"dosbox_pure"}},
        // Game Gear: a imagem de 32 bits nao tem o Genesis Plus GX; o PicoDrive dela tambem roda (ate a v0.21 nao abria)
        {"mastersystem", {"genesis_plus_gx", "picodrive"}}, {"gamegear", {"genesis_plus_gx", "picodrive"}},
        {"segacd", {"genesis_plus_gx", "picodrive"}}, {"sg1000", {"genesis_plus_gx", "picodrive"}},
        {"sega32x", {"picodrive"}}, {"pcengine", {"mednafen_pce_fast"}}, {"atari2600", {"stella2014"}}, {"atari7800", {"prosystem"}},
        {"lynx", {"handy"}}, {"ngp", {"mednafen_ngp"}}, {"wswan", {"mednafen_wswan"}}, {"virtualboy", {"mednafen_vb"}},
        {"ps2", {"pcsx2"}}, {"gamecube", {"dolphin"}}, {"wii", {"dolphin"}}, {"3ds", {"citra"}},
        {"quake", {"tyrquake"}}, {"cavestory", {"nxengine"}},
        {"atari5200", {"a5200"}}, {"jaguar", {"virtualjaguar"}}, {"colecovision", {"gearcoleco"}},
        {"intellivision", {"freeintv"}}, {"odyssey2", {"o2em"}}, {"vectrex", {"vecx"}}, {"3do", {"opera"}},
        {"neogeocd", {"neocd"}}, {"msx", {"bluemsx"}}, {"c64", {"vice_x64"}}, {"amiga", {"puae"}}, {"atarist", {"hatari"}},
        {"scummvm", {"scummvm"}}, {"easyrpg", {"easyrpg"}}};
    auto it = m.find(id);
    if (it == m.end()) return "";
    for (auto &c : it->second)
        if (isFile("/usr/lib/libretro/" + c + "_libretro.so")) return c;
    return it->second[0];
}

static std::string launchSys, launchRom, launchCore;   // jogo que abre quando a tela fecha
static std::string launchPasta;   // jogo do disco: a pasta dos saves dele (o 4o argumento do tos-jogar)
static std::string launchMarca;   // jogo do disco: a marca dele, para a pasta dos estados de cada disco (o 5o)

static std::string coreEscolhido(const std::string &id) {
    std::string pref = prefs["core|" + id];
    for (auto &n : nucleos(id))
        if (pref == n.so && isFile("/usr/lib/libretro/" + pref + "_libretro.so")) return pref;
    return coreOf(id);
}
static std::string emuNome(const Sys *s, const std::string &core) {   // core vazio: o escolhido no painel
    std::string esc = core.empty() ? coreEscolhido(s->id) : core;
    for (auto &n : nucleos(s->id))
        if (esc == n.so) { std::string t = n.nome; return t.substr(0, t.find(" (")); }
    return s->emu;
}
static void trocarNucleo(const Game *g) {
    auto v = nucleos(g->sys->id);
    std::vector<Nucleo> ok;
    for (auto &n : v) if (isFile(std::string("/usr/lib/libretro/") + n.so + "_libretro.so")) ok.push_back(n);
    if (ok.size() < 2) { toast("Este console tem um emulador só.", 2500); return; }
    std::string atual = coreEscolhido(g->sys->id);
    size_t i = 0;
    while (i < ok.size() && atual != ok[i].so) i++;
    const Nucleo &n = ok[(i + 1) % ok.size()];
    prefs["core|" + g->sys->id] = n.so;
    savePrefs();
    toast(std::string("Emulador do ") + g->sys->name + ": " + n.nome, 3000);
}

// A: abre o jogo. Antes, uma tela com os atalhos (a duvida mais comum: como sair do jogo).
static void play() {
    const Game *g = current();
    if (!g) return;
    const bool doDisco = Fileira::ehDisco(filter);   // o jogo do disco no leitor: o nucleo do disco, sem contar jogada
    std::string core = doDisco ? Disco::nucleo(g->sys->id) : coreEscolhido(g->sys->id);
    // Ports (PortMaster: o jogo e um script), Half-Life (Xash3D), Xbox (xemu) e PS3 (RPCS3): sem nucleo do RetroArch
    const std::string &sid = g->sys->id;
    bool port = sid == "ports" || sid == "halflife" || sid == "xbox" || sid == "ps3";
    // console que nao existe nesta versao (aparelho.h: PS3 e Xbox no ARM, os pesados no 32 bits)
    if (Aparelho::fora(aparelho, sid) || (sid == "xbox" && !isFile("/usr/bin/xemu")) ||
        (sid == "ps3" && !isFile("/usr/bin/rpcs3"))) {
        toast("O " + g->sys->name + Aparelho::foraTexto(aparelho), 3500);
        return;
    }
    if (g->sys->id == "ports" && g->file == "PortMaster.sh" && !portMasterInstalado()) { baixarPortMaster(); return; }
    if (!port && (core.empty() || !isFile("/usr/lib/libretro/" + core + "_libretro.so"))) {
        // o console que nao existe nesta versao ja saiu acima: aqui e um nucleo que ainda nao entrou
        toast("O " + g->sys->emu + " entra numa próxima versão do ScrapCade", 3500);
        return;
    }
    lembrarLista();
    std::ofstream("/tmp/tos-lista") << filter;   // a volta do jogo abre esta lista (Todos: o arquivo vazio)
    if (!doDisco) {   // o jogo do disco nao entra em "Continuar jogando" nem em "Mais jogados"
        prefs["plays|" + g->key()] = std::to_string(plays(*g) + 1);
        prefs["quando|" + g->key()] = std::to_string((long)time(nullptr));
        prefs["ultimo"] = g->key();
        savePrefs();
    }
    float u = G.u;
    std::string emu = port ? g->sys->emu : emuNome(g->sys, core);
    std::string aviso = avisoPesado(sid);
    for (Uint32 ini = SDL_GetTicks(); SDL_GetTicks() - ini < (aviso.empty() ? 1800u : 4000u);) {   // CARREGANDO andando; com aviso, 4 s para ler
        G.fillRect(0, 0, float(G.W), float(G.H), 0xFF101418);
        drawCarregando(G.W / 2.0f, G.H * 0.27f, 0.7f * u);
        T.draw("Abrindo " + g->title, G.W / 2.0f, G.H * 0.42f, 16, true, 0xFFFFFFFF, 1, G.W - 40 * u);
        T.draw(g->sys->name + "  •  " + emu, G.W / 2.0f, G.H * 0.42f + 22 * u, 10, false, 0xFFB8BEC8, 1);
        if (!aviso.empty()) T.draw(aviso, G.W / 2.0f, G.H * 0.42f + 44 * u, 11, true, 0xFFFFC94A, 1, G.W - 40 * u);
        T.draw("Select + Start: sair do jogo (o progresso fica salvo)", G.W / 2.0f, G.H * 0.62f, 11, false,
               accent(g->sys->color), 1);
        T.draw("Select + X: menu     Select + RB: salvar     Select + LB: carregar     Select + Y: print", G.W / 2.0f, G.H * 0.62f + 18 * u, 9.5f,
               false, 0xFFDDE1E8, 1);
        T.draw("Travou ao abrir? Segure Select + Start por 2 segundos", G.W / 2.0f, G.H * 0.62f + 34 * u, 9.5f, false, 0xFFB8BEC8, 1);
        SDL_RenderPresent(G.r);
        SDL_PumpEvents();
        SDL_Delay(33);
    }
    pararMusica();
    launchSys = g->sys->id;
    launchRom = doDisco ? disco.bloco : g->dir + "/" + g->file;   // o jogo do disco: o leitor (/dev/srN)
    launchCore = core;
    launchPasta = doDisco ? Disco::pastaSaves(disco.info) : "";
    launchMarca = doDisco ? disco.info.marca : "";
    restartMenu = true;   // o laco principal solta a tela e o tos-jogar abre o emulador
}

// ------------------------------------------------------------------ principal

// Troca rapida (como o Game Switcher dos portateis): vai direto para "Continuar jogando"; de novo, volta para Todos
static void trocaRapida() {
    details = false;
    if (filter == F_REC) { filter = F_ALL; applyFilter(); clearCards(); toast("Todos os jogos", 1500); return; }
    if (std::find(filters.begin(), filters.end(), F_REC) == filters.end()) { toast("Nenhum jogo para continuar ainda: abra um jogo primeiro.", 3500); return; }
    filter = F_REC;
    applyFilter();
    clearCards();
    toast("Continuar jogando: A volta de onde você parou", 2500);
}

// ---- fileira de consoles e as listas de cada item (Tela inicial em Consoles)

static void lembrarLista() {
    if (const Game *g = current()) memoriaLista[filter] = g->key();
}

// Jogo do meio ao chegar numa lista: o lembrado dela, senao o ultimo aberto, senao o primeiro
static void posicionarLista(const std::string &id) {
    std::vector<std::string> chaves;
    chaves.reserve(view.size());
    for (auto &g : view) chaves.push_back(g.key());
    auto m = memoriaLista.find(id);
    target = Fileira::jogoInicial(chaves, m == memoriaLista.end() ? "" : m->second, prefs["ultimo"]);
    pos = float(target);
    animating = false;
    lastMove = SDL_GetTicks();
}

// Esmaecer de 250 ms entre a fileira e a lista: guarda a tela de agora, antes da troca, e o render() desenha
// essa tela por cima da nova, sumindo
static void trocaDeTela() {
    int tw = 0, th = 0;
    if (telaAntes) SDL_QueryTexture(telaAntes, nullptr, nullptr, &tw, &th);
    if (!telaAntes || tw != G.W || th != G.H) {
        if (telaAntes) SDL_DestroyTexture(telaAntes);
        telaAntes = SDL_CreateTexture(G.r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, G.W, G.H);
        if (!telaAntes) return;
        SDL_SetTextureBlendMode(telaAntes, SDL_BLENDMODE_BLEND);
    }
    SDL_SetRenderTarget(G.r, telaAntes);
    SDL_SetRenderDrawColor(G.r, 0, 0, 0, 255);
    SDL_RenderClear(G.r);
    desenharTela();
    SDL_SetRenderTarget(G.r, nullptr);
    trocaInicio = SDL_GetTicks();
}

// A na fileira: os jogos do item no carrossel
static void abrirLista(const std::string &id) {
    trocaDeTela();   // guarda a tela de antes
    filter = id;
    applyFilter();
    clearCards();
    posicionarLista(id);
    naFileira = false;
}

// B nas listas: de volta para a fileira, no item da lista de agora
static void voltarFileira() {
    trocaDeTela();   // guarda a tela de antes
    lembrarLista();
    details = false;
    int i = std::max(Fileira::indice(filters, filter), 0);
    fid = filters.empty() ? F_ALL : filters[i];
    falvo = i;
    fpos = fFrom = float(i);
    fAnimando = false;
    naFileira = true;
    fGiro = 0;
}

// LB/RB nas listas: a lista vizinha, na ordem do LB/RB, sem passar pela fileira
static void listaVizinha(int dir) {
    if (filters.size() < 2) return;
    lembrarLista();
    int i = std::max(Fileira::indice(filters, filter), 0);
    filter = filters[Fileira::pular(i, dir, int(filters.size()))];
    applyFilter();
    posicionarLista(filter);
}

// Start: "Continuar jogando"; de novo, de volta para a fileira
static void startConsoles() {
    if (filter == F_REC && !naFileira) { voltarFileira(); return; }
    if (Fileira::indice(filters, F_REC) < 0) { toast("Nenhum jogo para continuar ainda: abra um jogo primeiro.", 3500); return; }
    if (!naFileira) lembrarLista();
    abrirLista(F_REC);
    toast("Continuar jogando: A volta de onde você parou", 2500);
}

// O carrossel no ultimo jogo aberto, se ele esta na lista
static void ficarNoUltimo() {
    for (size_t i = 0; i < view.size(); i++)
        if (view[i].key() == prefs["ultimo"]) { target = int(i); pos = float(target); break; }
}

// Tela inicial de quem esta jogando: a fileira, no console do ultimo jogo; com "Todos os jogos", o carrossel com tudo
static void aplicarTelaInicial() {
    details = false;
    if (inicioConsoles()) {
        int i = Fileira::inicial(filters, prefs["ultimo"]);
        fid = filters.empty() ? F_ALL : filters[i];
        falvo = i;
        fpos = fFrom = float(i);
        fAnimando = false;
        naFileira = true;
        fGiro = 0;
    } else {
        naFileira = false;
        filter = F_ALL;
        applyFilter();
        ficarNoUltimo();
    }
}

// Botoes que mudam com a fileira. As setas e o direcional andam pelo switch de sempre (com a repeticao).
enum class Tecla { Nada, A, B, X, Y, Lb, Rb, Start, Select };
static Tecla teclaDoTeclado(SDL_Keycode k) {
    switch (k) {
    case SDLK_RETURN: case SDLK_SPACE: return Tecla::A;
    case SDLK_ESCAPE: case SDLK_BACKSPACE: return Tecla::B;
    case SDLK_f: case SDLK_x: return Tecla::X;
    case SDLK_d: return Tecla::Y;
    case SDLK_q: case SDLK_PAGEUP: return Tecla::Lb;
    case SDLK_e: case SDLK_PAGEDOWN: return Tecla::Rb;
    case SDLK_c: return Tecla::Start;
    case SDLK_TAB: return Tecla::Select;
    default: return Tecla::Nada;
    }
}
static Tecla teclaDoControle(Uint8 b) {
    switch (b) {
    case SDL_CONTROLLER_BUTTON_A: return Tecla::A;
    case SDL_CONTROLLER_BUTTON_B: return Tecla::B;
    case SDL_CONTROLLER_BUTTON_X: return Tecla::X;
    case SDL_CONTROLLER_BUTTON_Y: return Tecla::Y;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return Tecla::Lb;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return Tecla::Rb;
    case SDL_CONTROLLER_BUTTON_START: return Tecla::Start;
    case SDL_CONTROLLER_BUTTON_BACK: return Tecla::Select;
    default: return Tecla::Nada;
    }
}

// Na fileira, com nada por cima. true = tratou.
static bool fileiraInput(Tecla t) {
    switch (t) {
    case Tecla::Lb: andarFileira(-5); return true;
    case Tecla::Rb: andarFileira(5); return true;
    case Tecla::A:
        if (Fileira::ehDisco(fid)) { filter = fid; applyFilter(); play(); }   // o Disco abre o jogo direto
        else if (!all.empty()) abrirLista(fid);
        return true;
    case Tecla::Start: startConsoles(); return true;
    case Tecla::Select: openSystem(); return true;
    case Tecla::B: case Tecla::X: case Tecla::Y: return true;   // nada na fileira
    default: return false;
    }
}

// Nas listas, com a Tela inicial em Consoles. true = tratou (com "Todos os jogos", tudo como antes).
static bool listaInput(Tecla t) {
    if (!inicioConsoles()) return false;
    switch (t) {
    case Tecla::B: if (details) details = false; else voltarFileira(); return true;
    case Tecla::Lb: listaVizinha(-1); return true;
    case Tecla::Rb: listaVizinha(1); return true;
    case Tecla::Start: startConsoles(); return true;
    default: return false;
    }
}

// Algum painel ou tela por cima do menu (ai o direcional para de andar sozinho)
static bool algoPorCima() {
    return sysOpen || !textTitle.empty() || instStage || netStage || btStage || updStage || navModo || gratisOn || centralOn ||
           hdStage || ctlStep >= 0 || profStage || tkOn;
}

// A tela inicial na frente, sem nada por cima: a fileira, ou o carrossel com a Tela inicial em "Todos os jogos"
static bool telaInicialNaFrente() {
    if (algoPorCima() || details || colOn || pmStage || energiaMenu) return false;
    return naFileira || !inicioConsoles();
}

// A selecao vai para o Disco: na fileira, o mesmo deslize do LB/RB ate o primeiro item (antes do primeiro quadro,
// direto, sem deslizar: a volta de um jogo do disco ja abre nele); no carrossel, a lista do disco
static void irParaDiscoAgora() {
    if (idDisco.empty()) return;
    if (naFileira) {
        int k = mod(falvo, int(filters.size()));
        if (!jaDesenhou) {
            fid = filters[0];
            falvo = 0;
            fpos = fFrom = 0;
            fAnimando = false;
            fGiro = 0;
            fprintf(stderr, "scrapcade: fileira direto no Disco\n");   // a bateria le
        } else if (k) {
            andarFileira(-k);
        }
    } else {
        filter = idDisco;
        applyFilter();
        lastMove = SDL_GetTicks();
    }
}

static volatile sig_atomic_t quit = 0;
static void onSignal(int) { quit = 1; }

// ------------------------------------------------------------------ trabalho de fundo (Capas.start do iChroma)

static Uint32 EV_TOAST = 0, EV_META = 0, EV_ART = 0, EV_WEB = 0, EV_DESENHA = 0, EV_DISCO = 0;
static volatile bool workStop = false;
static std::mutex workMu;
static std::string workMsg;
static Game discoCapa;                // o jogo do disco para o worker procurar a capa (sob o workMu)
static bool temDiscoCapa = false;

static void post(Uint32 type) {
    SDL_Event e;
    SDL_zero(e);
    e.type = type;
    SDL_PushEvent(&e);
}

// Arcade e Neo Geo: o nome do zip ("mslug") vira o nome oficial
static void nameGames(std::vector<Game> &games) {
    for (auto &g : games) {
        if (g.sys->id != "arcade" && g.sys->id != "neogeo") continue;
        Meta::Info m;
        if (Meta::get(g.key(), m) && !m.name.empty()) g.title = titleOf(m.name);
    }
}

static void worker() {
    curl_global_init(CURL_GLOBAL_DEFAULT);
    long long netRetry = 0;
    while (!quit && !workStop) {
        std::string usb = Usb::import([](int n, long long total) {
            { std::lock_guard<std::mutex> l(workMu); workMsg = "Pen drive: copiando " + std::to_string(n) + (n == 1 ? " arquivo..." : " arquivos..."); }
            // copia grande (jogos de CD/DVD): a central abre sozinha para acompanhar. Pequena: so o aviso e a seta na barra
            // de cima (abrir sempre roubava os botoes de quem estava mexendo no menu na hora)
            if (total >= 200LL * 1024 * 1024 && !sysOpen && !gratisOn) abrirCentral();
            post(EV_TOAST);
        });
        if (!usb.empty()) {
            { std::lock_guard<std::mutex> l(workMu); workMsg = usb; }
            post(EV_TOAST);
        }
        std::string msg = Org::run();
        if (!msg.empty()) {
            { std::lock_guard<std::mutex> l(workMu); workMsg = msg; }
            post(EV_TOAST);
        }
        auto games = scanGames();
        if (Meta::fill(games, workStop)) post(EV_META);
        if (Org::nowMs() >= netRetry && getenv("SCRAPCADE_OFFLINE") == nullptr) {
            try {
                std::vector<Game> comCapa = games;   // e o jogo do disco no leitor, quando ele tem nome
                {
                    std::lock_guard<std::mutex> l(workMu);
                    if (temDiscoCapa) comCapa.push_back(discoCapa);
                }
                if (Capas::work(comCapa, showBackdrop, workStop)) post(EV_ART);
            } catch (Capas::NetError &) {
                netRetry = Org::nowMs() + 60000;   // sem rede: tenta de novo em 1 minuto
                post(EV_ART);                      // o que ja baixou aparece
            }
        }
        for (int i = 0; i < 30 && !quit && !workStop; i++) SDL_Delay(100);
    }
    curl_global_cleanup();
}

// Lista nova de jogos, ficando no mesmo jogo se ele ainda existir
static void setGames(std::vector<Game> fresh) {
    nameGames(fresh);
    std::stable_sort(fresh.begin(), fresh.end(), [](const Game &a, const Game &b) {
        if (a.sys != b.sys) return a.sys < b.sys;
        return strcasecmp(a.title.c_str(), b.title.c_str()) < 0;
    });
    const Game *g = current();
    std::string keep = g ? g->key() : "";
    all = fresh;
    Envio::setGames(all);
    buildFilters();
    applyFilter();
    for (size_t i = 0; i < view.size(); i++)
        if (view[i].key() == keep) { target = int(i); pos = float(target); break; }
}

static void redraw() { post(EV_WEB); }

static std::string signature(const std::vector<Game> &games) {
    std::string s;
    for (auto &g : games) s += g.key() + "\n";
    return s;
}

// Resultado novo da vigia do leitor: o aviso, o item Disco, a capa, as listas e a selecao, nesta ordem
static void aplicarDisco(const Leitor::Estado &e) {
    disco = e;
    Disco::Aviso aviso{false, "", 0};
    if (e.temDisco) {
        // console que nao existe nesta versao: a mesma conta do play() (aparelho.h)
        const std::string foraT = Aparelho::fora(aparelho, e.info.console) ? Aparelho::foraTexto(aparelho) : "";
        aviso = Disco::avaliar(
            e.info, [](const std::string &n) { return isFile("/usr/lib/libretro/" + n + "_libretro.so"); }, foraT);
    }
    const Sys *sys = Fileira::sistema(e.info.console);
    bool jogavel = aviso.jogavel && sys;
    idDisco = jogavel ? "*disco:" + e.info.console : "";
    if (jogavel) {
        std::string base = e.info.nome.empty() ? e.info.marca : e.info.nome;
        discoJogo = {sys, "/userdata/system/discos/" + e.info.console, base + ".disco", base, Disco::tituloItem(e.info)};
    }
    {   // a capa: so com o nome do jogo (o indice de codigos achou)
        std::lock_guard<std::mutex> l(workMu);
        temDiscoCapa = jogavel && !e.info.nome.empty();
        discoCapa = discoJogo;
    }
    std::string antes = filter;
    buildFilters();
    if (filter != antes || Fileira::ehDisco(filter)) applyFilter();
    // disco novo: outro disco que o de /tmp/tos-disco (a volta de um jogo do disco nao avisa de novo)
    bool novo = false;
    if (e.temDisco) {
        std::string marca;
        {
            std::ifstream in("/tmp/tos-disco");
            std::getline(in, marca);
        }
        novo = marca != e.info.marca;
        std::ofstream("/tmp/tos-disco") << e.info.marca << "\n";
    } else if (e.bloco.empty()) {
        remove("/tmp/tos-disco");
    }
    if (novo) {
        toast(aviso.texto, aviso.ms);
        protecaoOn = false;   // o disco acorda a protecao de tela, como um botao
        ultimaTecla = SDL_GetTicks();
    }
    if (!idDisco.empty()) {
        switch (Fileira::irParaDisco(novo, voltouDoDisco, telaInicialNaFrente(), semTecla)) {
        case Fileira::IrDisco::Agora: irParaDiscoAgora(); break;
        case Fileira::IrDisco::Depois: discoDepois = true; break;
        case Fileira::IrDisco::Nao: break;
        }
    } else {
        discoDepois = false;
    }
    if (e.temDisco || e.bloco.empty()) voltouDoDisco = false;   // ainda lendo: espera o resultado
    auto campo = [](const std::string &t) { return t.empty() ? std::string("-") : t; };
    std::string tipo = e.bloco.empty() ? "nenhum" : campo(e.info.console.empty() ? e.info.problema : e.info.console);
    fprintf(stderr, "scrapcade: disco %s %s %s %s %s\n", campo(e.bloco).c_str(), campo(e.sg).c_str(), tipo.c_str(),
            campo(e.info.codigo).c_str(), campo(e.info.nome).c_str());
}

// No ARM, numa tela acima de 1080p (TV 4K), o menu e os jogos ficam no maior modo ate 1920x1080, o mais perto de 60 Hz,
// e a TV amplia: 4K tem quatro vezes mais pontos para o video do Pi desenhar. Numa tela de ate 1080p, ou sem nenhum
// modo ate la, fica o modo do monitor (SDL_WINDOW_FULLSCREEN_DESKTOP, como no PC). O tos-jogar le o modo em /tmp/tos-modo
static Uint32 modoDaTela(SDL_DisplayMode *modo) {
    unlink("/tmp/tos-modo");
    SDL_DisplayMode atual;
    if (!aparelho.arm || SDL_GetDesktopDisplayMode(0, &atual) != 0 || (atual.w <= 1920 && atual.h <= 1080))
        return SDL_WINDOW_FULLSCREEN_DESKTOP;
    std::vector<SDL_DisplayMode> sdl;
    std::vector<Aparelho::Modo> modos;
    for (int k = 0, n = SDL_GetNumDisplayModes(0); k < n; k++) {
        SDL_DisplayMode m;
        if (SDL_GetDisplayMode(0, k, &m) != 0) continue;
        sdl.push_back(m);
        modos.push_back({m.w, m.h, double(m.refresh_rate)});
    }
    int k = Aparelho::escolherModo(modos);
    if (k < 0) return SDL_WINDOW_FULLSCREEN_DESKTOP;
    *modo = sdl[k];
    std::ofstream("/tmp/tos-modo") << modo->w << " " << modo->h << "\n";
    fprintf(stderr, "scrapcade: tela de %dx%d: o menu e os jogos em %dx%d a %d Hz\n", atual.w, atual.h, modo->w, modo->h,
            modo->refresh_rate);
    return SDL_WINDOW_FULLSCREEN;
}

int main() {
    if (getenv("ROMS_DIR")) ROMS = getenv("ROMS_DIR");
    if (getenv("SCRAPCADE_DATA")) DATA = getenv("SCRAPCADE_DATA");
    if (getenv("SCRAPCADE_CONF")) CONF_FILE = getenv("SCRAPCADE_CONF");
    if (getenv("INBOX_DIR")) INBOX = getenv("INBOX_DIR");
    signal(SIGTERM, onSignal);
    signal(SIGINT, onSignal);
    signal(SIGUSR1, onBotaoEnergia);

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    {   // voltando de um jogo: as preferencias sao as do perfil que estava jogando
        std::ifstream pa("/tmp/tos-perfil");
        std::string l;
        if (std::getline(pa, l) && !l.empty()) {
            std::string pc = "/userdata/system/perfis/" + l.substr(0, l.find('|')) + "/scrapcade.conf";
            if (isFile(pc)) CONF_FILE = pc;
        }
    }
    loadPrefs();
    if (!prefs["engine"].empty()) SDL_SetHint(SDL_HINT_RENDER_DRIVER, prefs["engine"].c_str());
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "scrapcade: SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    TTF_Init();
    aparelho = Aparelho::ler();   // PC ou ARM, modelo e processador: uma vez, ao abrir (antes da janela: o modo dela)
    SDL_DisplayMode modo{};       // no PC e numa tela de ate 1080p, 0x0: a janela fica do tamanho da tela
    Uint32 tela = modoDaTela(&modo);
    SDL_Window *win = SDL_CreateWindow("ScrapCade", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, modo.w, modo.h,
                                       tela);
    if (!win) { fprintf(stderr, "scrapcade: janela: %s\n", SDL_GetError()); return 1; }
    if (tela == SDL_WINDOW_FULLSCREEN) SDL_SetWindowDisplayMode(win, &modo);
    G.r = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_TARGETTEXTURE);
    if (!G.r) G.r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    if (!G.r) { fprintf(stderr, "scrapcade: renderer: %s\n", SDL_GetError()); return 1; }
    // a tela de carregamento (tos-carregando, desenhada no /dev/fb0 na volta do jogo) para: o menu ja tem a tela
    if (isFile("/tmp/tos-carregando.pid") && system("/usr/bin/tos-carregando para") != 0) {}
    SDL_RendererInfo info;
    SDL_GetRendererInfo(G.r, &info);
    engineNow = engineWant = info.name;
    SDL_GetRendererOutputSize(G.r, &G.W, &G.H);
    G.u = std::min(std::max(G.W, G.H) / 533.33f, std::min(G.W, G.H) / 320.0f);
    fprintf(stderr, "scrapcade: %dx%d, desenho %s, u=%.2f\n", G.W, G.H, info.name, G.u);
    SDL_ShowCursor(SDL_DISABLE);
    T.g = &G;
    T.regular = "/usr/share/fonts/dejavu/DejaVuSans.ttf";
    T.bold = "/usr/share/fonts/dejavu/DejaVuSans-Bold.ttf";

    loadPrefs();
    Idioma::carregar(prefs["idioma"] == "en");
    gravarJogoCfg();
    montarPainel();
    prepararSons();
    tocarMusica();
    scanTemas();
    aplicarTemaPrefs();
    T.escala = escalaFonte();
    if (prefs["anim"] == "rapida") ANIM_MS = 130;
    if (prefs["covers"] == "0") showCovers = false;
    if (prefs["backdrop"] == "0") showBackdrop = false;
    if (std::string(info.name).find("opengl") != std::string::npos) {   // nome da placa, para as Informacoes
        typedef const unsigned char *(*GetStr)(unsigned);
        if (GetStr gs = (GetStr)SDL_GL_GetProcAddress("glGetString"))
            if (const unsigned char *r = gs(0x1F01)) glName = (const char *)r;   // GL_RENDERER
    }
    if (prefs["desempenho"].empty()) aplicarDesempenho(medirDesempenho());   // primeiro uso: ajusta ao PC
    fprintf(stderr, "scrapcade: desempenho %d%s\n", desempenhoIdx(), PARADO ? " (parado para teste)" : "");   // a bateria le
    mkdirs(ROMS);
    setGames(scanGames());
    {   // voltando de um jogo: a lista de onde ele saiu, no mesmo jogo; ligando ou trocando o motor: a Tela inicial
        std::ifstream li("/tmp/tos-lista");
        bool existia = li.is_open();
        std::string lista;
        if (existia) std::getline(li, lista);
        li.close();
        remove("/tmp/tos-lista");
        Fileira::Abertura ab = Fileira::aoAbrir(inicioConsoles(), existia, lista, filters);
        voltouDoDisco = ab.disco;   // voltou de um jogo do disco: a selecao volta para ele quando a vigia o ler
        if (ab.fileira || !inicioConsoles()) {
            aplicarTelaInicial();
        } else {
            filter = ab.lista;
            applyFilter();
            ficarNoUltimo();
        }
    }
    loadPerfis();
    {
        std::ifstream pa("/tmp/tos-perfil");
        std::string l, id;
        if (std::getline(pa, l)) id = l.substr(0, l.find('|'));
        for (size_t i = 0; i < perfis.size(); i++)
            if (perfis[i].id == id) perfilAtual = int(i);   // mesmo perfil, sem pedir de novo
        if (perfilAtual < 0) abrirPerfis();                 // ligou agora: quem vai jogar?
    }
    {   // o jogo nao abriu (o emulador fechou logo, ou nao ha emulador para o console): avisa em vez de voltar calado
        std::ifstream na("/tmp/tos-nao-abriu");
        std::string l;
        if (std::getline(na, l) && !l.empty()) toast(l, 15000);
        remove("/tmp/tos-nao-abriu");
    }
    std::string sig = signature(scanGames());
    lastMove = SDL_GetTicks();
    EV_TOAST = SDL_RegisterEvents(6);
    EV_META = EV_TOAST + 1;
    EV_ART = EV_TOAST + 2;
    EV_WEB = EV_TOAST + 3;
    EV_DESENHA = EV_TOAST + 4;
    EV_DISCO = EV_TOAST + 5;
    // a vigia do leitor de CD/DVD, numa linha de execucao propria: so com os eventos registrados, para o primeiro
    // resultado (que chega logo) nao se perder
    Leitor::comecar(Meta::nomeDoDisco, [] { post(EV_DISCO); });
    Central::avisa = [] { post(EV_DESENHA); };   // so redesenha (a barra da central andou)
    std::thread work(worker);
    SDL_StartTextInput();
    if (energiaDisponivel()) {   // modo de energia escolhido no painel (vale para todos os perfis)
        std::ifstream ef(ENERGIA_FILE);
        int m = 1;
        if (ef >> m) aplicarEnergia(m);
    }
    Envio::changed = [] { post(EV_WEB); };
    Envio::start();

    // a volta de um jogo do disco: espera a vigia um pouco (no maximo 0,4 s; com o disco guardado em /tmp ela responde
    // na hora), para o primeiro quadro ja abrir no Disco, sem deslizar
    if (voltouDoDisco) {
        for (Uint32 t0 = SDL_GetTicks(); !Leitor::temNovidade && SDL_GetTicks() - t0 < 400;) SDL_Delay(5);
        Leitor::Estado st;
        if (Leitor::novidade(st)) aplicarDisco(st);
    }

    Uint32 holdDir = 0, holdNext = 0, lastScan = SDL_GetTicks();
    int axisDir = 0;
    while (!quit && !restartMenu) {
        SDL_Event e;
        bool any = false;
        while (SDL_PollEvent(&e)) {
            any = true;
            bool botao = e.type == SDL_KEYDOWN || e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_JOYBUTTONDOWN ||
                         (e.type == SDL_CONTROLLERAXISMOTION && abs(e.caxis.value) > 20000);
            if (botao) {
                semTecla = false;   // alguem mexeu: um disco que entrar depois nao tira a pessoa de onde ela esta
                ultimaTecla = SDL_GetTicks();
                if (protecaoOn) { protecaoOn = false; continue; }   // acorda: o botao nao faz mais nada
                // sons do menu: andar, escolher, voltar
                int k = e.type == SDL_KEYDOWN ? e.key.keysym.sym : -1, cb = e.type == SDL_CONTROLLERBUTTONDOWN ? e.cbutton.button : -1;
                if (k == SDLK_RETURN || k == SDLK_SPACE || cb == SDL_CONTROLLER_BUTTON_A) tocarSom(somOk);
                else if (k == SDLK_ESCAPE || k == SDLK_BACKSPACE || cb == SDL_CONTROLLER_BUTTON_B) tocarSom(somVoltar);
                else if (k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_UP || k == SDLK_DOWN || cb == SDL_CONTROLLER_BUTTON_DPAD_LEFT ||
                         cb == SDL_CONTROLLER_BUTTON_DPAD_RIGHT || cb == SDL_CONTROLLER_BUTTON_DPAD_UP || cb == SDL_CONTROLLER_BUTTON_DPAD_DOWN)
                    tocarSom(somMover);
            }
            switch (e.type) {
            case SDL_QUIT: quit = 1; break;
            default:
                if (e.type == EV_TOAST) {
                    std::string m;
                    { std::lock_guard<std::mutex> l(workMu); m = workMsg; }
                    toast(m, 6000);
                    lastScan = 0;   // procura os jogos de novo agora
                } else if (e.type == EV_META) {
                    setGames(scanGames());
                } else if (e.type == EV_WEB) {   // jogo, capa ou apagado pela pagina
                    clearCards();
                    backdropKey = "\x01";
                    lastScan = 0;
                } else if (e.type == EV_ART) {
                    clearCards();
                    backdropKey = "\x01";   // recarrega o fundo do jogo selecionado
                } else if (e.type == EV_DISCO) {   // a vigia do leitor tem resultado novo
                    Leitor::Estado st;
                    if (Leitor::novidade(st)) aplicarDisco(st);
                }
                break;
            case SDL_CONTROLLERDEVICEADDED:
                if (SDL_GameController *gc = SDL_GameControllerOpen(e.cdevice.which)) {
                    // o RPCS3 (PS3) pede o nome do controle no jeito do SDL: o tos-jogar usa o primeiro que apareceu
                    struct stat st;
                    if (const char *nm = SDL_GameControllerName(gc))
                        if (stat("/tmp/tos-controle-sdl", &st) != 0) std::ofstream("/tmp/tos-controle-sdl") << nm << "\n";
                }
                break;
            case SDL_JOYDEVICEADDED:
                // controle que o banco do SDL nao conhece: abre a configuracao na hora
                if (!SDL_IsGameController(e.jdevice.which)) {
                    if (SDL_Joystick *j = SDL_JoystickOpen(e.jdevice.which)) {
                        details = false; sysOpen = false; textTitle.clear();
                        ctlStart(j);
                    }
                }
                break;
            case SDL_JOYBUTTONDOWN: case SDL_JOYHATMOTION: case SDL_JOYAXISMOTION:
                ctlInput(e);
                break;
            case SDL_TEXTINPUT:
                if (tkOn) tkTexto += e.text.text;
                else if (netStage == 2) senha += e.text.text;
                break;
            case SDL_KEYDOWN: {
                SDL_Keycode kc = e.key.keysym.sym;
                if (ctlStep >= 0) {   // configurando controle pelo teclado: so pular e cancelar
                    if (kc == SDLK_SPACE) ctlSkip();
                    if (kc == SDLK_ESCAPE) { ctlStep = -1; toast("Configuração cancelada.", 2500); }
                    break;
                }
                if (tkOn) {   // nome e senha do perfil pelo teclado do PC
                    if (kc == SDLK_BACKSPACE) { if (!tkTexto.empty()) tkTexto.pop_back(); break; }
                    if (kc == SDLK_RETURN || kc == SDLK_KP_ENTER) { fecharTeclado(true); break; }
                    if (kc == SDLK_ESCAPE) { fecharTeclado(false); break; }
                    if (kc != SDLK_UP && kc != SDLK_DOWN && kc != SDLK_LEFT && kc != SDLK_RIGHT) break;
                }
                if (netStage == 2) {   // senha pelo teclado do notebook
                    if (kc == SDLK_BACKSPACE) { if (!senha.empty()) senha.pop_back(); break; }
                    if (kc == SDLK_RETURN || kc == SDLK_KP_ENTER) { netConnect(); break; }
                    if (kc == SDLK_ESCAPE) { netStage = 1; break; }
                    if (kc != SDLK_UP && kc != SDLK_DOWN && kc != SDLK_LEFT && kc != SDLK_RIGHT) break;
                }
                Btn pb = kc == SDLK_UP ? B_UP : kc == SDLK_DOWN ? B_DOWN : kc == SDLK_LEFT ? B_LEFT :
                         kc == SDLK_RIGHT ? B_RIGHT : (kc == SDLK_RETURN || kc == SDLK_SPACE) ? B_A :
                         (kc == SDLK_ESCAPE || kc == SDLK_BACKSPACE) ? B_B : kc == SDLK_TAB ? B_SELECT :
                         kc == SDLK_x ? B_X : kc == SDLK_DELETE ? B_Y : B_OTHER;
                if (panelInput(pb)) break;
                Tecla tf = teclaDoTeclado(kc);
                if (naFileira ? fileiraInput(tf) : listaInput(tf)) break;
                switch (kc) {
                case SDLK_LEFT: andar(-1); break;
                case SDLK_RIGHT: andar(1); break;
                case SDLK_RETURN: case SDLK_SPACE: play(); break;
                case SDLK_f: case SDLK_x: toggleFav(); break;   // X como no controle
                case SDLK_d: if (!Fileira::ehDisco(filter)) details = !details; break;   // o jogo do disco nao tem detalhes
                case SDLK_ESCAPE: case SDLK_BACKSPACE: details = false; break;
                case SDLK_q: case SDLK_PAGEUP: nextFilter(-1); break;
                case SDLK_e: case SDLK_PAGEDOWN: nextFilter(1); break;
                case SDLK_TAB: details = false; openSystem(); break;
                case SDLK_c: trocaRapida(); break;
                }
                break;
            }
            case SDL_CONTROLLERBUTTONDOWN: {
                Uint8 cb = e.cbutton.button;
                Btn pb = cb == SDL_CONTROLLER_BUTTON_DPAD_UP ? B_UP : cb == SDL_CONTROLLER_BUTTON_DPAD_DOWN ? B_DOWN :
                         cb == SDL_CONTROLLER_BUTTON_DPAD_LEFT ? B_LEFT : cb == SDL_CONTROLLER_BUTTON_DPAD_RIGHT ? B_RIGHT :
                         cb == SDL_CONTROLLER_BUTTON_A ? B_A : cb == SDL_CONTROLLER_BUTTON_B ? B_B :
                         cb == SDL_CONTROLLER_BUTTON_BACK ? B_SELECT : cb == SDL_CONTROLLER_BUTTON_X ? B_X :
                         cb == SDL_CONTROLLER_BUTTON_START ? B_START : cb == SDL_CONTROLLER_BUTTON_Y ? B_Y : B_OTHER;
                if (panelInput(pb)) break;
                Tecla tf = teclaDoControle(cb);
                if (naFileira ? fileiraInput(tf) : listaInput(tf)) break;
                switch (cb) {
                case SDL_CONTROLLER_BUTTON_DPAD_LEFT: andar(-1); holdDir = Uint32(-1); holdNext = SDL_GetTicks() + 380; break;
                case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: andar(1); holdDir = 1; holdNext = SDL_GetTicks() + 380; break;
                case SDL_CONTROLLER_BUTTON_A: play(); break;
                case SDL_CONTROLLER_BUTTON_X: if (details && current()) trocarNucleo(current()); else toggleFav(); break;
                case SDL_CONTROLLER_BUTTON_Y: if (!Fileira::ehDisco(filter)) details = !details; break;
                case SDL_CONTROLLER_BUTTON_B: details = false; break;
                case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: nextFilter(-1); break;
                case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: nextFilter(1); break;
                case SDL_CONTROLLER_BUTTON_BACK: details = false; openSystem(); break;
                case SDL_CONTROLLER_BUTTON_START: trocaRapida(); break;
                }
                break;
            }
            case SDL_CONTROLLERBUTTONUP:
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_LEFT || e.cbutton.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT)
                    holdDir = 0;
                break;
            case SDL_CONTROLLERAXISMOTION:
                if (sysOpen || !textTitle.empty() || instStage || netStage || btStage || updStage || navModo || gratisOn || centralOn || hdStage || profStage || tkOn) {
                    static int ly = 0;
                    if (e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) {
                        int d = e.caxis.value < -20000 ? -1 : (e.caxis.value > 20000 ? 1 : 0);
                        if (d != ly) { ly = d; if (d) panelInput(d < 0 ? B_UP : B_DOWN); }
                    }
                    break;
                }
                if (e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX) {
                    int d = e.caxis.value < -20000 ? -1 : (e.caxis.value > 20000 ? 1 : 0);
                    if (d != axisDir) {
                        axisDir = d;
                        if (d) { andar(d); holdDir = Uint32(d); holdNext = SDL_GetTicks() + 380; }
                        else holdDir = 0;
                    }
                }
                break;
            }
        }
        Uint32 now = SDL_GetTicks();
        static bool confirmado = false;
        static std::atomic<int> voltou{0};   // ARM: a versao experimentada nao ligou e o Pi voltou para a de antes
        if (!confirmado && now > 15000) {   // a tela abriu: a versao nova serve (abrir um jogo troca o processo)
            confirmado = true;
            std::thread([] {
                if (Rede::run("/usr/bin/tos-atualizar confirmar").rfind("voltou", 0) == 0) voltou = 1;
            }).detach();
        }
        if (voltou == 1) {
            voltou = 2;
            std::string ver = firstLine("/etc/os-release", "VERSION=");   // a linha inteira: VERSION="0.26.0-beta"
            ver.erase(std::remove(ver.begin(), ver.end(), '"'), ver.end());
            toast("A versão nova não ligou neste aparelho. O ScrapCade voltou para a " + versaoBonita(ver.substr(ver.find('=') + 1)) + ".",
                  15000);
            redraw();
        }
        static bool hdVisto = false;
        if (!hdVisto) { hdVisto = true; verSePergunta(); }
        if (hdPode == 1 && now > 20000 && perfilAtual >= 0 && !profStage && !sysOpen && !instStage && !netStage &&
            !btStage && !updStage && !navModo && !tkOn && ctlStep < 0 && textTitle.empty()) {
            hdPode = 2;
            hdStage = 1;
            redraw();
        }
        // procura versao nova sozinho (uma vez por boot, com a rede ja de pe) e avisa na tela
        // 0 nao procurou, 1 procurando, 2 tem versao nova, 3 nada, 4 baixou sozinho (falta reiniciar)
        static std::atomic<int> novaVersao{0};
        if (novaVersao == 0 && now > 40000) {
            novaVersao = 1;
            bool sozinho = prefs["autoupd"] == "1";   // de fabrica so avisa
            std::thread([sozinho] {
                std::string r = Rede::run("/usr/bin/tos-atualizar verificar");
                size_t a = r.find('|'), b = a == std::string::npos ? a : r.find('|', a + 1);
                std::string n = b == std::string::npos ? "" : r.substr(a + 1, b - a - 1);
                // numero de versao nova (nao "pronta"/"baixando"); a que ja nao ligou neste aparelho (ARM, "falhou:")
                // nao e baixada sozinha: so pelo "tentar de novo" do painel
                bool tem = !n.empty() && isdigit((unsigned char)n[0]) && n.rfind("falhou:", 0) != 0;
                if (n == "pronta") { novaVersao = 4; return; }               // ja baixada: so lembrar de reiniciar
                if (tem && sozinho) {   // baixa em segundo plano; a versao de agora fica guardada (A/B)
                    if (system("/usr/bin/tos-atualizar instalar >> /userdata/system/logs/atualizar.log 2>&1") != 0) {}
                    std::ifstream in("/tmp/tos-atualizar.txt");
                    int pc = 0;
                    novaVersao = (in >> pc) && pc >= 100 ? 4 : 2;
                } else {
                    novaVersao = tem ? 2 : 3;
                }
            }).detach();
        }
        if (novaVersao == 4 && !updStage) {
            novaVersao = 3;
            toast("Versão nova do ScrapCade OS baixada: reinicie para usar (Sistema > Reiniciar)", 15000);
            redraw();
        }
        if (novaVersao == 2 && !updStage) {
            novaVersao = 3;
            toast("Versão nova do ScrapCade disponível: Sistema > Atualizar o ScrapCade OS", 9000);
            redraw();
        }
        if (botaoEnergia) {   // botao de energia apertado com o menu na tela
            botaoEnergia = 0;
            protecaoOn = false;
            ultimaTecla = now;
            energiaMenu = energiaMenu ? 0 : 1;
            any = true;
        }
        if (discoDepois && telaInicialNaFrente()) {   // o disco entrou com a tela de perfis aberta: agora vai para ele
            irParaDiscoAgora();
            discoDepois = false;
            any = true;
        }
        if (musicaAcabou.exchange(false)) tocarMusica();
        if (energiaMenu) any = true;
        // protecao de tela e desligar sozinho: so com o menu parado (jogando, o ScrapCade nem esta aberto)
        {
            if (!ultimaTecla) ultimaTecla = now;
            Uint32 parado = now - ultimaTecla;
            int pm = PROTECAO_MIN[protecaoIdx()], dm = DESLIGAR_MIN[desligarIdx()];
            if (!protecaoOn && pm && parado > Uint32(pm) * 60000u && ctlStep < 0 && !tkOn && instStage != 3) { protecaoOn = true; any = true; }
            static Uint32 ultimoDesenho = 0;
            if (protecaoOn && now - ultimoDesenho > 10000) { ultimoDesenho = now; any = true; }
            if (dm && instStage != 3 && updStage == 0) {
                Uint32 limite = Uint32(dm) * 60000u;
                static bool avisou = false;
                if (parado + 60000u > limite && !avisou) {
                    avisou = true;
                    protecaoOn = false;
                    toast(Aparelho::texto(aparelho, "Parado faz tempo: o computador desliga em 1 minuto. Aperte qualquer botão para continuar.",
                                          "Parado faz tempo: o aparelho desliga em 1 minuto. Aperte qualquer botão para continuar."),
                          60000);
                    any = true;
                }
                if (parado + 60000u <= limite) avisou = false;
                if (parado > limite) powerOff(false);
            }
        }
        // segurando o direcional: anda sozinho
        if (holdDir && algoPorCima()) holdDir = 0;
        if (holdDir && now >= holdNext) { andar(int(holdDir)); holdNext = now + 90; any = true; }
        // jogos novos na pasta: procura de novo a cada 5 s
        if (now - lastScan > 5000) {
            lastScan = now;
            auto fresh = scanGames();
            std::string s2 = signature(fresh);
            if (s2 != sig) {
                sig = s2;
                setGames(fresh);
                any = true;
            }
        }
        bool backdropFading = showBackdrop && now - lastMove < 700;
        bool toastOn = !toastMsg.empty() && now <= toastUntil + 100;
        static int minute = -1;
        time_t tt = time(nullptr);
        int mnow = localtime(&tt)->tm_min;
        static Uint32 lastBars = 0;
        bool barsDue = (sysOpen || instStage == 3 || netStage == 1 || netStage == 3 || btStage || updStage || pmStage == 1) && now - lastBars > 1000;
        if (assistente == 1 && !netStage) { assistente = 0; assistenteControle(); any = true; }   // fechou a Rede
        if (pmFim == 1) { pmFim = 0; pmStage = 0; play(); any = true; }        // PortMaster baixado: abre ele
        else if (pmFim == 2) { pmFim = 0; pmStage = 2; any = true; }
        if (ctlStep >= 0 || netStage == 2 || tkOn || profStage) any = true;
        if (barsDue) lastBars = now;
        // fileira deslizando, esmaecer ou miniatura girando: um quadro atras do outro, no maximo a cada 16 ms
        bool seguido = (naFileira && fAnimando) || trocando() || (naFileira && giraAgora() && temJogos());
        static bool seguiaAntes = false;   // e mais um quadro quando para: o ultimo do esmaecer ainda tinha a tela de antes
        bool desenhar = any || animating || seguido || seguiaAntes || backdropFading || toastOn || mnow != minute || barsDue;
        seguiaAntes = seguido;
        if (desenhar) {
            minute = mnow;
            render();
            jaDesenhou = true;
            static Uint32 quadroAnterior = 0;
            if (seguido) {   // no renderizador por software nao ha vsync: o laco nao espera sozinho
                Uint32 passou = SDL_GetTicks() - quadroAnterior;
                if (passou < 16) SDL_Delay(16 - passou);
            }
            quadroAnterior = SDL_GetTicks();
        } else {
            SDL_Delay(30);
        }
    }
    workStop = true;
    Leitor::parar();   // daqui em diante a vigia do leitor nao chama o SDL (o aviso) nem procura nome no indice
    if (restartMenu) {
        // troca de motor grafico: solta a tela e o processo vira um ScrapCade novo
        SDL_Quit();
        if (!launchRom.empty()) {
            fprintf(stderr, "scrapcade: abrindo %s (%s)\n", launchRom.c_str(), launchSys.c_str());
            execl("/usr/bin/tos-jogar", "tos-jogar", launchSys.c_str(), launchRom.c_str(), launchCore.c_str(),
                  launchPasta.c_str(), launchMarca.c_str(), (char *)nullptr);
        }
        fprintf(stderr, "scrapcade: reabrindo com o motor %s\n", prefs["engine"].c_str());
        execl("/proc/self/exe", "scrapcade", (char *)nullptr);
    }
    work.join();
    SDL_Quit();
    return 0;
}
