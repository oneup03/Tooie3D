// Rare's French, German and Spanish, read from the player's own European
// (PAL) Banjo-Tooie beside the US one in sdmc:/3ds/Tooie3D. Nothing of either
// ROM is in the program; which assets are swapped, and when, is the patches'
// (patches/language.c). This side only reads the European ROM.
//
// The European ROM holds the same assets under the same ids as the US one.
// Its asset table is a count, 0xFFFFFFFF, then a word an asset: the offset
// into the data after the table (word >> 6), compressed (bit 4) and the kind
// (low 4 bits); an asset's size is the next offset minus its own. A
// compressed asset is a 16-bit size (in 16-byte units), then raw deflate. A
// text asset there holds four languages: a count of 4, four 16-bit
// little-endian offsets, then the English, French, German and Spanish
// sections; the US game's text asset is one section behind 01 03 00 (as
// ReTooie's language.cpp found, src/game/language.cpp).
#include "tooie_language.h"

#include <dirent.h>
#include <sys/stat.h>
#include <zlib.h>

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "recomp.h"

namespace {

constexpr uint32_t kRomSize = 32u * 1024 * 1024;
constexpr uint32_t kTableSearchEnd = 0x40000;

FILE* g_rom = nullptr;
uint32_t g_swap = 0;                // file byte of ROM byte a: a ^ g_swap (0 .z64, 1 .v64, 3 .n64)
std::vector<uint32_t> g_words;      // the asset table's words
uint32_t g_data = 0;                // where the assets' data starts
std::vector<uint8_t> g_out;         // the asset last asked for (tooie_eu_asset)
std::vector<char> g_buf;            // the ROM file's stdio buffer

// ROM bytes [at, at + n), big-endian whatever the file's order.
bool read_rom(FILE* f, uint32_t swap, uint32_t at, uint32_t n, uint8_t* out) {
    const uint32_t base = at & ~3u, end = (at + n + 3) & ~3u;
    std::vector<uint8_t> block(end - base);
    if (fseek(f, (long)base, SEEK_SET) != 0 || fread(block.data(), 1, block.size(), f) != block.size()) return false;
    for (uint32_t i = 0; i < n; i++) out[i] = block[((at + i) ^ swap) - base];
    return true;
}

uint32_t be32(const uint8_t* b) { return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | b[3]; }

// The file's byte order from the ROM's first word, or -1 if it is no N64 ROM.
int byte_order(const uint8_t* head) {
    if (head[0] == 0x80 && head[1] == 0x37 && head[2] == 0x12 && head[3] == 0x40) return 0;
    if (head[0] == 0x37 && head[1] == 0x80 && head[2] == 0x40 && head[3] == 0x12) return 1;
    if (head[0] == 0x40 && head[1] == 0x12 && head[2] == 0x37 && head[3] == 0x80) return 3;
    return -1;
}

// A European Banjo-Tooie: its name, and the region byte 'P'.
bool is_european(FILE* f, uint32_t* swap) {
    uint8_t raw[4];
    if (fseek(f, 0, SEEK_SET) != 0 || fread(raw, 1, 4, f) != 4) return false;
    const int order = byte_order(raw);
    if (order < 0) return false;
    uint8_t head[0x40];
    if (!read_rom(f, (uint32_t)order, 0, sizeof(head), head)) return false;
    if (memcmp(head + 0x20, "BANJO TOOIE", 11) != 0 || head[0x3E] != 'P') return false;
    *swap = (uint32_t)order;
    return true;
}

// The asset table: a count, 0xFFFFFFFF, then words with rising offsets.
bool read_table() {
    std::vector<uint8_t> head(kTableSearchEnd);
    if (!read_rom(g_rom, g_swap, 0, kTableSearchEnd, head.data())) return false;
    for (uint32_t at = 0x1000; at + 72 < kTableSearchEnd; at += 4) {
        const uint32_t count = be32(&head[at]);
        if (count <= 0x1000 || count >= 0x10000 || be32(&head[at + 4]) != 0xFFFFFFFFu) continue;
        bool rising = true;
        for (uint32_t k = 0; k < 15 && rising; k++) rising = (be32(&head[at + 8 + k * 4]) >> 6) <= (be32(&head[at + 12 + k * 4]) >> 6);
        if (!rising) continue;
        std::vector<uint8_t> words(count * 4);
        if (!read_rom(g_rom, g_swap, at + 8, count * 4, words.data())) return false;
        g_words.resize(count);
        for (uint32_t i = 0; i < count; i++) g_words[i] = be32(&words[i * 4]);
        g_data = at + 8 + count * 4;
        return true;
    }
    return false;
}

// An asset as the game would load it (decompressed); empty when it can't be read.
std::vector<uint8_t> asset(uint32_t id) {
    std::vector<uint8_t> out;
    if (id + 1 >= g_words.size()) return out;
    const uint32_t word = g_words[id], next = g_words[id + 1];
    if ((next >> 6) < (word >> 6)) return out;
    const uint32_t size = (next >> 6) - (word >> 6);
    if (size < 3) return out;
    std::vector<uint8_t> src(size);
    if (!read_rom(g_rom, g_swap, g_data + (word >> 6), size, src.data())) return out;
    if (((word >> 4) & 1) == 0) return src;
    out.resize(((uint32_t)src[0] << 8 | src[1]) * 16u);
    z_stream z{};
    if (inflateInit2(&z, -MAX_WBITS) != Z_OK) return {};
    z.next_in = src.data() + 2;
    z.avail_in = size - 2;
    z.next_out = out.data();
    z.avail_out = (uInt)out.size();
    const int err = inflate(&z, Z_FINISH);
    const size_t produced = out.size() - z.avail_out;
    inflateEnd(&z);
    if (err != Z_STREAM_END) return {};
    out.resize(produced);
    return out;
}

// Language n (0 English, 1 French, 2 German, 3 Spanish) of a four-language
// text asset, as a one-language asset (01 03 00, then the section); empty
// when the asset is no such text.
std::vector<uint8_t> one_section(const std::vector<uint8_t>& a, int n) {
    if (n < 0 || n > 3 || a.size() < 9 || a[0] != 4) return {};
    uint32_t offs[5];
    for (int i = 0; i < 4; i++) offs[i] = a[1 + 2 * i] | (a[2 + 2 * i] << 8);
    offs[4] = (uint32_t)a.size();
    if (offs[0] != 9) return {};
    for (int i = 0; i < 4; i++) if (offs[i] > offs[i + 1]) return {};
    std::vector<uint8_t> out = { 1, 3, 0 };
    out.insert(out.end(), a.begin() + offs[n], a.begin() + offs[n + 1]);
    return out;
}

bool rom_name(const char* name) {
    const char* dot = strrchr(name, '.');
    if (dot == nullptr) return false;
    std::string ext(dot + 1);
    for (char& c : ext) c = (char)tolower((unsigned char)c);
    return ext == "z64" || ext == "v64" || ext == "n64";
}

}   // namespace

bool tooie_language::init(const char* folder) {
    DIR* dir = opendir(folder);
    if (dir == nullptr) return false;
    std::string found;
    while (dirent* e = readdir(dir)) {
        if (!rom_name(e->d_name)) continue;
        const std::string path = std::string(folder) + "/" + e->d_name;
        struct stat st{};
        if (stat(path.c_str(), &st) != 0 || (uint32_t)st.st_size != kRomSize) continue;
        FILE* f = fopen(path.c_str(), "rb");
        if (f == nullptr) continue;
        uint32_t swap = 0;
        if (is_european(f, &swap)) {
            g_rom = f;
            g_swap = swap;
            found = path;
            break;
        }
        fclose(f);
    }
    closedir(dir);
    if (g_rom == nullptr) {
        fprintf(stderr, "language: no European Banjo-Tooie in %s; French, German and Spanish need one\n", folder);
        return false;
    }
    g_buf.resize(16 * 1024);
    setvbuf(g_rom, g_buf.data(), _IOFBF, g_buf.size());
    if (!read_table()) {
        fprintf(stderr, "language: %s has no asset table where one was expected (a bad dump?)\n", found.c_str());
        fclose(g_rom);
        g_rom = nullptr;
        return false;
    }
    fprintf(stderr, "language: European Banjo-Tooie %s, %zu assets\n", found.c_str(), g_words.size());
    return true;
}

bool tooie_language::available() {
    return g_rom != nullptr;
}

// u32 tooie_eu_asset(u32 id, s32 section): the European ROM's asset `id`,
// decompressed (section -1), or language `section` of it as a one-language
// text asset; its size, 0 for none. tooie_eu_asset_copy writes it out.
extern "C" void tooie_eu_asset(uint8_t* /*rdram*/, recomp_context* ctx) {
    const uint32_t id = (uint32_t)ctx->r4;
    const int32_t section = (int32_t)ctx->r5;
    static int logged = 0;
    g_out.clear();
    if (g_rom != nullptr) {
        std::vector<uint8_t> a = asset(id);
        g_out = section < 0 ? std::move(a) : one_section(a, section);
    }
    if (logged < 8 || section < 0) {
        logged++;
        fprintf(stderr, "language: asset %04X (%s %d): %zu bytes%s\n", id, section < 0 ? "whole" : "language", (int)section,
                g_out.size(), g_rom == nullptr ? " (no European ROM)" : "");
    }
    ctx->r2 = (gpr)(int32_t)g_out.size();
}

// void tooie_eu_asset_copy(void* dst): the asset tooie_eu_asset read, to dst.
extern "C" void tooie_eu_asset_copy(uint8_t* rdram, recomp_context* ctx) {
    const gpr dst = ctx->r4;
    for (size_t i = 0; i < g_out.size(); i++) {
        MEM_B((int32_t)i, dst) = (int8_t)g_out[i];
    }
}
