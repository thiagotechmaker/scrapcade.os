// ScrapCade - de que console e um .chd? Licenca: GPLv3.
//
// O CHD (formato do MAME) guarda o disco comprimido em blocos ("hunks"). Aqui so o minimo para reconhecer o console:
//  - a lista de faixas (metadados CHT2/CHGD/DVD): GD-ROM e Dreamcast, primeira faixa de audio e PC Engine CD,
//    primeira faixa MODE2 e PlayStation;
//  - o comeco do disco, descomprimido (cdlz/cdzl/lzma/zlib ou sem compressao): assinatura de Sega CD, Saturn e 3DO
//    no setor 0, e o nome do sistema no setor 16 dos DVDs (PSP ou PS2).
// So a versao 5 do formato (a do chdman desde 2012). Escrito a partir do libchdr (BSD), sem copiar codigo.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <lzma.h>
#include <string>
#include <vector>
#include <zlib.h>

namespace Chd {

static uint64_t be(const unsigned char *b, int n) {
    uint64_t v = 0;
    for (int i = 0; i < n; i++) v = v << 8 | b[i];
    return v;
}

struct Bits {   // leitura de bits do mais alto para o mais baixo, como no CHD
    const std::vector<unsigned char> &d;
    size_t pos = 0;   // em bits
    explicit Bits(const std::vector<unsigned char> &v) : d(v) {}
    uint32_t read(int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; i++, pos++) {
            size_t byte = pos >> 3;
            int bit = byte < d.size() ? (d[byte] >> (7 - (pos & 7))) & 1 : 0;
            v = v << 1 | uint32_t(bit);
        }
        return v;
    }
    bool over() const { return (pos >> 3) > d.size(); }
};

// Huffman canonico de 16 simbolos (tipos de compressao do mapa), arvore gravada em RLE.
struct Huff {
    int len[16] = {0};
    uint32_t code[16] = {0};
    bool load(Bits &b) {
        int n = 0;
        while (n < 16) {
            int v = int(b.read(4));
            if (v != 1) { len[n++] = v; continue; }
            v = int(b.read(4));
            if (v == 1) { len[n++] = 1; continue; }
            int rep = int(b.read(4)) + 3;
            if (n + rep > 16) return false;
            while (rep--) len[n++] = v;
        }
        uint32_t histo[33] = {0}, start = 0;
        for (int i = 0; i < 16; i++) {
            if (len[i] > 8) return false;
            histo[len[i]]++;
        }
        for (int l = 32; l > 0; l--) {
            uint32_t next = (start + histo[l]) >> 1;
            if (l != 1 && next * 2 != start + histo[l]) return false;
            histo[l] = start;
            start = next;
        }
        for (int i = 0; i < 16; i++)
            if (len[i] > 0) code[i] = histo[len[i]]++;
        return true;
    }
    int decode(Bits &b) {
        uint32_t c = 0;
        for (int l = 1; l <= 8; l++) {
            c = c << 1 | b.read(1);
            for (int i = 0; i < 16; i++)
                if (len[i] == l && code[i] == c) return i;
        }
        return -1;
    }
};

struct File {
    FILE *f = nullptr;
    uint32_t hunkbytes = 0, unitbytes = 0;
    uint64_t logical = 0, mapoff = 0, metaoff = 0;
    uint32_t comp[4] = {0};
    struct Hunk { int type; uint64_t off; uint32_t len; };
    std::vector<Hunk> map;

    ~File() { if (f) fclose(f); }

    bool readAt(uint64_t off, void *buf, size_t n) {
        return fseeko(f, off_t(off), SEEK_SET) == 0 && fread(buf, 1, n, f) == n;
    }

    bool open(const std::string &path) {
        f = fopen(path.c_str(), "rb");
        unsigned char h[124];
        if (!f || !readAt(0, h, sizeof h) || memcmp(h, "MComprHD", 8) != 0 || be(h + 12, 4) != 5) return false;
        for (int i = 0; i < 4; i++) comp[i] = uint32_t(be(h + 16 + 4 * i, 4));
        logical = be(h + 32, 8);
        mapoff = be(h + 40, 8);
        metaoff = be(h + 48, 8);
        hunkbytes = uint32_t(be(h + 56, 4));
        unitbytes = uint32_t(be(h + 60, 4));
        return hunkbytes > 0 && hunkbytes <= (1u << 24) && unitbytes > 0;
    }

    // Metadados: (etiqueta, texto) de cada entrada
    std::vector<std::pair<std::string, std::string>> meta() {
        std::vector<std::pair<std::string, std::string>> v;
        uint64_t off = metaoff;
        for (int guard = 0; off && guard < 400; guard++) {
            unsigned char m[16];
            if (!readAt(off, m, 16)) break;
            uint32_t len = uint32_t(be(m + 4, 4)) & 0xFFFFFF;
            std::string tag(reinterpret_cast<char *>(m), 4), txt;
            if (len < 4096) {
                txt.resize(len);
                if (len && !readAt(off + 16, &txt[0], len)) break;
            }
            v.push_back({tag, txt.c_str()});
            off = be(m + 8, 8);
        }
        return v;
    }

    // Le o mapa comprimido (versao 5): tipo, posicao e tamanho de cada bloco
    bool loadMap() {
        if (!comp[0]) return false;   // CHD sem compressao tem outro mapa; nao vale a pena aqui
        uint64_t hunks = (logical + hunkbytes - 1) / hunkbytes;
        if (hunks == 0 || hunks > (1u << 24)) return false;
        unsigned char h[16];
        if (!readAt(mapoff, h, 16)) return false;
        uint32_t mapbytes = uint32_t(be(h, 4));
        uint64_t first = be(h + 4, 6);
        int lenbits = h[12], selfbits = h[13], parentbits = h[14];
        if (mapbytes > (64u << 20)) return false;
        std::vector<unsigned char> d(mapbytes);
        if (mapbytes && !readAt(mapoff + 16, d.data(), mapbytes)) return false;
        Bits b(d);
        Huff hf;
        if (!hf.load(b)) return false;
        map.assign(size_t(hunks), Hunk{0, 0, 0});
        int last = 0, rep = 0;
        for (auto &m : map) {   // 1a passada: o tipo de cada bloco (com repeticoes em RLE)
            if (rep > 0) { m.type = last; rep--; continue; }
            int v = hf.decode(b);
            if (v < 0) return false;
            if (v == 7) { m.type = last; rep = 2 + hf.decode(b); }
            else if (v == 8) { m.type = last; rep = 2 + 16 + (hf.decode(b) << 4); rep += hf.decode(b); }
            else m.type = last = v;
        }
        uint64_t cur = first, lastSelf = 0, lastParent = 0;
        for (size_t i = 0; i < map.size(); i++) {   // 2a passada: posicao e tamanho
            Hunk &m = map[i];
            m.off = cur;
            switch (m.type) {
            case 0: case 1: case 2: case 3:
                m.len = b.read(lenbits); cur += m.len; b.read(16); break;
            case 4:
                m.len = hunkbytes; cur += m.len; b.read(16); break;
            case 5: m.off = lastSelf = b.read(selfbits); break;
            case 6: m.off = lastParent = b.read(parentbits); break;
            case 10: lastSelf++; /* fallthrough */
            case 9: m.type = 5; m.off = lastSelf; break;
            case 11: m.type = 6; m.off = lastParent = i * hunkbytes / unitbytes; break;
            case 13: lastParent += hunkbytes / unitbytes; /* fallthrough */
            case 12: m.type = 6; m.off = lastParent; break;
            default: return false;
            }
            if (b.over()) return false;
        }
        return true;
    }

    static bool inflateRaw(const unsigned char *src, size_t n, unsigned char *dst, size_t want) {
        z_stream z{};
        if (inflateInit2(&z, -MAX_WBITS) != Z_OK) return false;
        z.next_in = const_cast<unsigned char *>(src);
        z.avail_in = uInt(n);
        z.next_out = dst;
        z.avail_out = uInt(want);
        int r = inflate(&z, Z_FINISH);
        size_t got = want - z.avail_out;
        inflateEnd(&z);
        return (r == Z_STREAM_END || r == Z_OK || r == Z_BUF_ERROR) && got == want;
    }

    // LZMA "cru" (sem cabecalho, sem marca de fim): lc=3 lp=0 pb=2, como o encoder nivel 9 do CHD
    static bool lzmaRaw(const unsigned char *src, size_t n, unsigned char *dst, size_t want) {
        lzma_options_lzma o{};
        if (lzma_lzma_preset(&o, 9)) return false;
        o.lc = 3; o.lp = 0; o.pb = 2;
        o.dict_size = want < 4096 ? 4096 : uint32_t(want);
        lzma_filter fs[2] = {{LZMA_FILTER_LZMA1, &o}, {LZMA_VLI_UNKNOWN, nullptr}};
        lzma_stream s = LZMA_STREAM_INIT;
        if (lzma_raw_decoder(&s, fs) != LZMA_OK) return false;
        s.next_in = src; s.avail_in = n;
        s.next_out = dst; s.avail_out = want;
        lzma_ret r = LZMA_OK;
        while (s.avail_out > 0 && r == LZMA_OK) {
            r = lzma_code(&s, s.avail_in ? LZMA_RUN : LZMA_FINISH);
            if (r == LZMA_OK && s.avail_in == 0 && s.avail_out > 0) {   // acabou a entrada antes da hora
                r = lzma_code(&s, LZMA_FINISH);
                break;
            }
        }
        bool ok = s.avail_out == 0;
        lzma_end(&s);
        return ok;
    }

    static uint32_t tag(const char *t) { return uint32_t(be(reinterpret_cast<const unsigned char *>(t), 4)); }

    // Bloco descomprimido (hunkbytes). Nos CDs, cada quadro tem 2352 bytes de setor + 96 de subcodigo.
    bool hunk(size_t i, std::vector<unsigned char> &out, int depth = 0) {
        if (i >= map.size() || depth > 4) return false;
        const Hunk &m = map[i];
        out.assign(hunkbytes, 0);
        if (m.type == 5) return hunk(size_t(m.off), out, depth + 1);
        if (m.type == 4) return readAt(m.off, out.data(), hunkbytes);
        if (m.type > 3 || m.len == 0 || m.len > hunkbytes * 2 + 64) return false;
        std::vector<unsigned char> src(m.len);
        if (!readAt(m.off, src.data(), m.len)) return false;
        uint32_t c = comp[m.type];
        if (c == tag("zlib")) return inflateRaw(src.data(), src.size(), out.data(), hunkbytes);
        if (c == tag("lzma")) return lzmaRaw(src.data(), src.size(), out.data(), hunkbytes);
        if (c == tag("cdzl") || c == tag("cdlz")) {
            // cabecalho: mapa de ECC (1 bit por quadro) + tamanho comprimido dos setores; depois os setores
            uint32_t frames = hunkbytes / 2448, ecc = (frames + 7) / 8, lb = hunkbytes < 65536 ? 2 : 3;
            if (src.size() < ecc + lb) return false;
            uint32_t clen = uint32_t(be(&src[ecc], int(lb)));
            if (ecc + lb + clen > src.size()) return false;
            std::vector<unsigned char> sec(size_t(frames) * 2352);
            bool ok = c == tag("cdzl") ? inflateRaw(&src[ecc + lb], clen, sec.data(), sec.size())
                                       : lzmaRaw(&src[ecc + lb], clen, sec.data(), sec.size());
            if (!ok) return false;
            for (uint32_t fr = 0; fr < frames; fr++) memcpy(&out[size_t(fr) * 2448], &sec[size_t(fr) * 2352], 2352);
            return true;
        }
        return false;   // flac, zstd, huff: nao precisa para reconhecer (o setor 0 quase nunca sai assim)
    }
};

// Valor de um campo "CHAVE:valor" do texto de faixa (ex.: "TRACK:1 TYPE:MODE2_RAW SUBTYPE:NONE FRAMES:...")
static std::string field(const std::string &t, const char *key) {
    size_t a = t.find(key);
    if (a == std::string::npos) return "";
    a += strlen(key);
    size_t b = t.find(' ', a);
    return t.substr(a, b == std::string::npos ? std::string::npos : b - a);
}

// Pasta do console de um .chd, ou "" se nao deu para saber
static std::string kind(const std::string &path) {
    File c;
    if (!c.open(path)) return "";
    std::string type1;   // tipo da primeira faixa do CD
    bool dvd = false;
    for (auto &m : c.meta()) {
        if (m.first == "CHGD" || m.first == "CHGT") return "dreamcast";
        if (m.first == "DVD ") dvd = true;
        if ((m.first == "CHT2" || m.first == "CHTR") && field(m.second, "TRACK:") == "1") type1 = field(m.second, "TYPE:");
    }
    if (!dvd && type1.empty()) return "";
    if (type1 == "AUDIO") return "pcengine";        // o aviso "nao toque no CD player" vem antes dos dados
    if (type1.rfind("MODE2", 0) == 0) return "psx";
    std::vector<unsigned char> h;
    if (!c.loadMap()) return dvd ? "ps2" : "";
    if (dvd) {   // setor 16 (descritor ISO 9660): "PSP GAME" ou "PLAYSTATION"
        uint64_t at = 16 * 2048;
        if (c.hunk(size_t(at / c.hunkbytes), h)) {
            const unsigned char *v = &h[at % c.hunkbytes];
            if (memcmp(v + 1, "CD001", 5) == 0 && memcmp(v + 8, "PSP GAME", 8) == 0) return "psp";
        }
        return "ps2";
    }
    if (!c.hunk(0, h)) return "";
    // MODE1_RAW: o setor tem 16 bytes de sincronia e cabecalho antes dos dados; MODE1 (2048) comeca direto
    size_t u = type1.find("RAW") != std::string::npos ? 16 : 0;
    std::string s0(reinterpret_cast<char *>(&h[u]), 256);
    if (s0.find("SEGADISCSYSTEM") != std::string::npos) return "segacd";
    if (s0.find("SEGA SEGASATURN") != std::string::npos) return "saturn";
    if (memcmp(&h[u], "\x01\x5A\x5A\x5A\x5A\x5A\x01", 7) == 0 || memcmp(&h[0], "\x01\x5A\x5A\x5A\x5A\x5A\x01", 7) == 0) return "3do";
    return "neogeocd";   // CD de dados sem assinatura: dos consoles de CD do ScrapCade, so sobra o Neo Geo CD
}

}  // namespace Chd
