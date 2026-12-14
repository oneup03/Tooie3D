// Rare's French, German and Spanish, read from the player's own European
// (PAL) Banjo-Tooie beside the US one in sdmc:/3ds/Tooie3D. Nothing of either
// ROM is in the program; which assets are swapped, and when, is the patches'
// (patches/language.c). This side reads the two ROMs.
//
// The European ROM holds the same assets under the same ids as the US one,
// save the credits. Its asset table is a count, 0xFFFFFFFF, then a word an
// asset: the offset into the data after the table (word >> 6), compressed
// (bit 4) and the kind (low 4 bits); an asset's size is the next offset minus
// its own. A compressed asset is a 16-bit size (in 16-byte units), then raw
// deflate. A text asset there holds four languages: a count of 4, four 16-bit
// little-endian offsets, then the English, French, German and Spanish
// sections; the US game's text asset is one section behind 01 03 00 (as
// ReTooie's language.cpp found, src/game/language.cpp).
//
// A section is a run of groups, each a count and that many entries: a
// command byte, one more byte when the command is 3 (who speaks), a length
// byte and that many bytes. Commands 3 and 0x80 up are lines of text ending
// in a 0 byte, the rest steer the conversation. The European game's own
// code differs where its text does, so a translation is the US asset with
// only its lines replaced (as ReTooie's translation files are), each by the
// line in the same place as the European English one that matches it, or
// in the same place as it when none does (Europe reworded the line). The
// two ROMs, compared asset by asset: of the 2,252 US text assets, the
// European English of 2,204 is the US's, and the rest:
// - the credits (1B6F to 1B90) sit 3 to 11 ids later in Europe, which
//   added its translators: they are found by their English;
// - the Settings and Multiplayer menus (18E2, 18E1) gained lines, which
//   shifts their numbers; 18AC lacks the US "???";
// - French holds each Spiral Mountain area name twice (18AD, 18AE), German
//   and Spanish a placeholder as the second; German adds or drops a 0B
//   control in four conversations (0FB5, 14F7, 14F8, 1809);
// - ten lines were reworded or fixed ("HALLEY'S COMET", the quiz's
//   "RAT'S HAT").
#include "tooie_language.h"

#include <dirent.h>
#include <sys/stat.h>
#include <zlib.h>

extern "C" {
#include <3ds/types.h>
#include <3ds/os.h>
#include <3ds/svc.h>
}

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "recomp.h"
#include "librecomp/game.hpp"

namespace {

constexpr uint32_t kRomSize = 32u * 1024 * 1024;
constexpr uint32_t kTableSearchEnd = 0x40000;
constexpr uint8_t kKindText = 3;
// How far from a US credits asset's id its European one is looked for.
constexpr uint32_t kMoveSearch = 16;

FILE* g_rom = nullptr;
uint32_t g_swap = 0;                // file byte of ROM byte a: a ^ g_swap (0 .z64, 1 .v64, 3 .n64)
std::vector<uint8_t> g_out;         // the asset last asked for (tooie_eu_asset)
std::vector<char> g_buf;            // the ROM file's stdio buffer

// ROM bytes [at, at + n) of the file, big-endian whatever its order.
bool read_rom(FILE* f, uint32_t swap, uint32_t at, uint32_t n, uint8_t* out) {
    const uint32_t base = at & ~3u, end = (at + n + 3) & ~3u;
    std::vector<uint8_t> block(end - base);
    if (fseek(f, (long)base, SEEK_SET) != 0 || fread(block.data(), 1, block.size(), f) != block.size()) return false;
    for (uint32_t i = 0; i < n; i++) out[i] = block[((at + i) ^ swap) - base];
    return true;
}

// Parts of the European ROM kept in memory once a language is on
// (hold_text): a conversation, a sign or a level's name each asks for a few
// assets, and a slow SD card stopped the game at each.
struct Held {
    uint32_t at = 0, size = 0;
    uint8_t* bytes = nullptr;       // big-endian; null: not held
};
Held g_held[2];                     // the text, the title font

bool eu_read(uint32_t at, uint32_t n, uint8_t* out) {
    for (const Held& h : g_held) {
        if (h.bytes != nullptr && at >= h.at && n <= h.size && at - h.at <= h.size - n) {
            memcpy(out, h.bytes + (at - h.at), n);
            return true;
        }
    }
    return read_rom(g_rom, g_swap, at, n, out);
}

// The US game's ROM as the runtime holds it, in memory or read from storage.
bool us_read(uint32_t at, uint32_t n, uint8_t* out) {
    const std::span<const uint8_t> rom = recomp::get_rom();
    if (!rom.empty()) {
        if ((uint64_t)at + n > rom.size()) return false;
        memcpy(out, rom.data() + at, n);
        return true;
    }
    if (const recomp::RomStream* stream = recomp::get_rom_stream()) {
        stream->read(at, out, n);
        return true;
    }
    return false;
}

struct Rom {
    bool (*read)(uint32_t at, uint32_t n, uint8_t* out);
    std::vector<uint32_t> words;    // the asset table's words
    uint32_t data = 0;              // where the assets' data starts
};

Rom g_eu{ eu_read };
Rom g_us{ us_read };
bool g_us_tried = false;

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
bool read_table(Rom& rom) {
    std::vector<uint8_t> head(kTableSearchEnd);
    if (!rom.read(0, kTableSearchEnd, head.data())) return false;
    for (uint32_t at = 0x1000; at + 72 < kTableSearchEnd; at += 4) {
        const uint32_t count = be32(&head[at]);
        if (count <= 0x1000 || count >= 0x10000 || be32(&head[at + 4]) != 0xFFFFFFFFu) continue;
        bool rising = true;
        for (uint32_t k = 0; k < 15 && rising; k++) rising = (be32(&head[at + 8 + k * 4]) >> 6) <= (be32(&head[at + 12 + k * 4]) >> 6);
        if (!rising) continue;
        std::vector<uint8_t> words(count * 4);
        if (!rom.read(at + 8, count * 4, words.data())) return false;
        rom.words.resize(count);
        for (uint32_t i = 0; i < count; i++) rom.words[i] = be32(&words[i * 4]);
        rom.data = at + 8 + count * 4;
        return true;
    }
    return false;
}

// An asset as the game would load it (decompressed), or its first `limit`
// bytes; empty when it can't be read.
std::vector<uint8_t> asset(const Rom& rom, uint32_t id, size_t limit = SIZE_MAX) {
    std::vector<uint8_t> out;
    if (id + 1 >= rom.words.size()) return out;
    const uint32_t word = rom.words[id], next = rom.words[id + 1];
    if ((next >> 6) < (word >> 6)) return out;
    const uint32_t size = (next >> 6) - (word >> 6);
    if (size < 3) return out;
    std::vector<uint8_t> src(size);
    if (!rom.read(rom.data + (word >> 6), size, src.data())) return out;
    if (((word >> 4) & 1) == 0) {
        if (src.size() > limit) src.resize(limit);
        return src;
    }
    out.resize(std::min<size_t>(((uint32_t)src[0] << 8 | src[1]) * 16u, limit));
    z_stream z{};
    if (inflateInit2(&z, -MAX_WBITS) != Z_OK) return {};
    z.next_in = src.data() + 2;
    z.avail_in = size - 2;
    z.next_out = out.data();
    z.avail_out = (uInt)out.size();
    const int err = inflate(&z, Z_FINISH);
    const size_t produced = out.size() - z.avail_out;
    inflateEnd(&z);
    if (err != Z_STREAM_END && !(limit != SIZE_MAX && produced == out.size())) return {};
    out.resize(produced);
    return out;
}

// The text assets' ids (the same 2,252 in both ROMs, but for the credits,
// up to kMoveSearch later in Europe), one after another in the ROM: 704 KB
// in all, the four languages. The title font is elsewhere.
constexpr uint32_t kTextFirst = 0xCDA, kTextLast = 0x1C6B + kMoveSearch;
constexpr uint32_t kTitleFont = 0xC22;

// Assets first..last of the European ROM into memory, in one read.
void hold(Held& h, uint32_t first, uint32_t last) {
    if (last + 1 >= g_eu.words.size() || (g_eu.words[last + 1] >> 6) <= (g_eu.words[first] >> 6)) return;
    const uint32_t begin = g_eu.data + (g_eu.words[first] >> 6), end = g_eu.data + (g_eu.words[last + 1] >> 6);
    const uint32_t at = begin & ~3u, size = ((end + 3) & ~3u) - at;
    if (size > kRomSize - at || size > 2u * 1024 * 1024) return;
    uint8_t* bytes = (uint8_t*)malloc(size);
    if (bytes == nullptr) {
        fprintf(stderr, "language: no memory for %lu KB of text; read from the SD card as it's needed\n", (unsigned long)(size >> 10));
        return;
    }
    if (fseek(g_rom, (long)at, SEEK_SET) != 0 || fread(bytes, 1, size, g_rom) != size) {
        free(bytes);
        return;
    }
    if (g_swap != 0) {
        for (uint32_t i = 0; i + 4 <= size; i += 4) {
            const uint8_t w[4] = { bytes[i], bytes[i + 1], bytes[i + 2], bytes[i + 3] };
            for (uint32_t k = 0; k < 4; k++) bytes[i + k] = w[k ^ g_swap];
        }
    }
    h.at = at;
    h.size = size;
    h.bytes = bytes;
}

// ---- text

struct Entry {
    uint8_t cmd;
    int speaker;                    // command 3's extra byte, -1 for none
    std::vector<uint8_t> data;
};
using Group = std::vector<Entry>;
using Text = std::vector<Group>;

bool is_line(uint8_t cmd) {
    return cmd == 3 || cmd >= 0x80;
}

bool parse_section(const uint8_t* s, size_t size, Text& out) {
    out.clear();
    size_t i = 0;
    while (i < size) {
        Group group;
        const uint8_t count = s[i++];
        for (uint8_t n = 0; n < count; n++) {
            if (i >= size) return false;
            Entry e{ s[i++], -1, {} };
            if (e.cmd == 3) {
                if (i >= size) return false;
                e.speaker = s[i++];
            }
            if (i >= size) return false;
            const uint8_t len = s[i++];
            if (i + len > size) return false;
            e.data.assign(s + i, s + i + len);
            i += len;
            group.push_back(std::move(e));
        }
        out.push_back(std::move(group));
    }
    return true;
}

// A US text asset's one section.
bool us_text(const std::vector<uint8_t>& a, Text& out) {
    return a.size() >= 3 && a[0] == 1 && a[1] == 3 && a[2] == 0 && parse_section(a.data() + 3, a.size() - 3, out);
}

// Language n (0 English, 1 French, 2 German, 3 Spanish) of a European text asset.
bool eu_text(const std::vector<uint8_t>& a, int n, Text& out) {
    if (n < 0 || n > 3 || a.size() < 9 || a[0] != 4) return false;
    uint32_t offs[5];
    for (int i = 0; i < 4; i++) offs[i] = a[1 + 2 * i] | (a[2 + 2 * i] << 8);
    offs[4] = (uint32_t)a.size();
    if (offs[0] != 9) return false;
    for (int i = 0; i < 4; i++) if (offs[i] > offs[i + 1]) return false;
    return parse_section(a.data() + offs[n], offs[n + 1] - offs[n], out);
}

std::vector<uint8_t> write_text(const Text& text) {
    std::vector<uint8_t> out = { 1, 3, 0 };
    for (const Group& group : text) {
        out.push_back((uint8_t)group.size());
        for (const Entry& e : group) {
            out.push_back(e.cmd);
            if (e.speaker >= 0) out.push_back((uint8_t)e.speaker);
            out.push_back((uint8_t)e.data.size());
            out.insert(out.end(), e.data.begin(), e.data.end());
        }
    }
    return out;
}

bool empty_line(const Entry& e) {
    return e.data.empty() || (e.data.size() == 1 && e.data[0] == 0);
}

// How many of the US text's lines (empty ones aside) the English has, and
// how many it has in all.
int shared_lines(const Text& us, const Text& english, int* lines) {
    std::multiset<std::vector<uint8_t>> have;
    for (const Group& g : english) for (const Entry& e : g) if (is_line(e.cmd) && !empty_line(e)) have.insert(e.data);
    int shared = 0;
    *lines = 0;
    for (const Group& g : us) {
        for (const Entry& e : g) {
            if (!is_line(e.cmd) || empty_line(e)) continue;
            (*lines)++;
            auto it = have.find(e.data);
            if (it != have.end()) {
                shared++;
                have.erase(it);
            }
        }
    }
    return shared;
}

// The entry of a group with this command and this many before it with it.
const Entry* nth_with(const Group& g, uint8_t cmd, int nth) {
    for (const Entry& e : g) {
        if (e.cmd == cmd && nth-- == 0) return &e;
    }
    return nullptr;
}

// The US text with its lines in the language: each US line by the
// language's line in the place of the European English line that matches
// it (a group's n-th of that text there), else in its own place (its
// group, its command and how many before it have that command) when the
// English has a line there too. Lines with neither stay English; *kept
// counts them.
Text translate(const Text& us, const Text& english, const Text& lang, int* kept) {
    Text out = us;
    *kept = 0;
    for (size_t gi = 0; gi < out.size(); gi++) {
        Group& group = out[gi];
        std::map<uint8_t, int> cmd_seen;
        std::map<std::vector<uint8_t>, int> text_seen;
        for (Entry& e : group) {
            if (!is_line(e.cmd)) continue;
            const int own_nth = cmd_seen[e.cmd]++;
            const int text_nth = text_seen[e.data]++;
            const Entry* from = nullptr;
            // The English line that matches, the text_nth-th in its group.
            if (gi < english.size() && gi < lang.size()) {
                std::map<uint8_t, int> en_cmd_seen;
                bool matched = false;
                int n = text_nth;
                for (const Entry& en : english[gi]) {
                    if (!is_line(en.cmd)) continue;
                    const int en_nth = en_cmd_seen[en.cmd]++;
                    if (en.data == e.data && n-- == 0) {
                        from = nth_with(lang[gi], en.cmd, en_nth);
                        matched = true;
                        break;
                    }
                }
                if (!matched && nth_with(english[gi], e.cmd, own_nth) != nullptr) {
                    from = nth_with(lang[gi], e.cmd, own_nth);
                }
            }
            if (from == nullptr || from->data.size() > 255) {
                if (!empty_line(e)) (*kept)++;
                continue;
            }
            e.data = from->data;
        }
    }
    return out;
}

std::map<uint32_t, uint32_t> g_moved;  // a US text asset's European id, where it differs
std::set<uint32_t> g_logged;           // the assets already told of in the log

// The European asset holding a US text asset's English: its own id when
// that has most of the lines, else the one nearby that has most (the
// credits), else its own. Its English is put in *english.
uint32_t european_id(uint32_t id, const Text& us, std::vector<uint8_t>* a, Text* english) {
    auto moved = g_moved.find(id);
    if (moved != g_moved.end()) id = moved->second;
    *a = asset(g_eu, id);
    if (!eu_text(*a, 0, *english)) english->clear();
    int lines = 0;
    const int own = shared_lines(us, *english, &lines);
    if (moved != g_moved.end() || lines == 0 || own * 2 > lines) return id;
    uint32_t best = id;
    int best_shared = own;
    for (uint32_t d = 1; d <= kMoveSearch; d++) {
        for (const uint32_t j : { id + d, id - d }) {
            if (j >= g_eu.words.size() || (g_eu.words[j] & 0xF) != kKindText) continue;
            Text en;
            if (!eu_text(asset(g_eu, j), 0, en)) continue;
            int n = 0;
            const int shared = shared_lines(us, en, &n);
            if (shared > best_shared) {
                best = j;
                best_shared = shared;
            }
        }
    }
    if (best == id || best_shared * 2 <= lines) return id;
    g_moved[id] = best;
    *a = asset(g_eu, best);
    if (!eu_text(*a, 0, *english)) english->clear();
    return best;
}

// Language n of US text asset `id`, as a US text asset; empty when it is no text.
std::vector<uint8_t> translated(uint32_t id, int n) {
    if (!g_us_tried) {
        g_us_tried = true;
        if (!read_table(g_us)) fprintf(stderr, "language: the US ROM's asset table wasn't found; the game stays English\n");
    }
    if (g_us.words.empty()) return {};
    // Most of the game's kind-3 assets are no text: three bytes tell.
    const std::vector<uint8_t> head = asset(g_us, id, 3);
    if (head.size() < 3 || head[0] != 1 || head[1] != 3 || head[2] != 0) return {};
    Text us;
    if (!us_text(asset(g_us, id), us)) return {};
    std::vector<uint8_t> a;
    Text english, lang;
    const uint32_t from = european_id(id, us, &a, &english);
    if (!eu_text(a, n, lang)) return {};
    int kept = 0;
    const std::vector<uint8_t> out = write_text(translate(us, english, lang, &kept));
    if ((from != id || kept > 0) && g_logged.insert(id).second) {
        fprintf(stderr, "language: text %04X in language %d from the European %04X, %d line(s) left English\n", id, n, from, kept);
    }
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
    if (!read_table(g_eu)) {
        fprintf(stderr, "language: %s has no asset table where one was expected (a bad dump?)\n", found.c_str());
        fclose(g_rom);
        g_rom = nullptr;
        return false;
    }
    fprintf(stderr, "language: European Banjo-Tooie %s, %zu assets\n", found.c_str(), g_eu.words.size());
    return true;
}

void tooie_language::hold_text() {
    static bool tried = false;
    if (g_rom == nullptr || tried) return;
    tried = true;
    const u64 start = svcGetSystemTick();
    hold(g_held[0], kTextFirst, kTextLast);
    hold(g_held[1], kTitleFont, kTitleFont);
    fprintf(stderr, "language: %lu KB of the European ROM held in memory, read in %lu ms\n",
            (unsigned long)((g_held[0].size + g_held[1].size) >> 10), (unsigned long)((svcGetSystemTick() - start) / (SYSCLOCK_ARM11 / 1000)));
}

bool tooie_language::available() {
    return g_rom != nullptr;
}

// u32 tooie_eu_asset(u32 id, s32 section): the European ROM's asset `id`,
// decompressed (section -1), or US text asset `id` with its lines in
// language `section` (translated); its size, 0 for none. tooie_eu_asset_copy
// writes it out.
extern "C" void tooie_eu_asset(uint8_t* /*rdram*/, recomp_context* ctx) {
    const uint32_t id = (uint32_t)ctx->r4;
    const int32_t section = (int32_t)ctx->r5;
    static int logged = 0;
    g_out.clear();
    if (g_rom != nullptr) {
        tooie_language::hold_text();    // a language picked since the start
        g_out = section < 0 ? asset(g_eu, id) : translated(id, section);
    }
    if ((logged < 8 && !g_out.empty()) || section < 0) {
        logged++;
        fprintf(stderr, "language: asset %04X (%s %d): %zu bytes%s\n", id, section < 0 ? "whole" : "language", (int)section,
                g_out.size(), g_rom == nullptr ? " (no European ROM)" : "");
    }
    ctx->r2 = (gpr)(int32_t)g_out.size();
}

// The European title font's letters (banjotooie.us.toml's hooks on
// func_800B81CC): its texels are IA4 (sprite format 0x80), for which the US
// game's glyph loader has no case, so it drew none. The first hook sends such
// a glyph down the I4 case (format 0x20: the same sizes, loaded as 8-bit and
// sampled as 4-bit) with the display list's position here; at the cases'
// join, the commands that case wrote (a set-image, a load tile and a render
// tile, among seven ending at $a2) are turned from I to IA.
extern "C" {
uint32_t tooie_font_ia4_dl = 0;
}

extern "C" void tooie_font_ia4_fix(uint8_t* rdram, recomp_context* ctx) {
    const uint32_t start = tooie_font_ia4_dl;
    const uint32_t last = (uint32_t)ctx->r6;
    tooie_font_ia4_dl = 0;
    constexpr uint32_t kFmtShift = 21, kFmtI = 4, kFmtIA = 3;
    for (uint32_t p = start; p <= last && p - start < 16 * 8; p += 8) {
        const uint32_t w = (uint32_t)MEM_W(0, (gpr)(int32_t)p);
        const uint32_t op = w >> 24;
        if ((op == 0xFD || op == 0xF5) && ((w >> kFmtShift) & 7) == kFmtI) {
            MEM_W(0, (gpr)(int32_t)p) = (int32_t)((w & ~(7u << kFmtShift)) | (kFmtIA << kFmtShift));
        }
    }
}

// void tooie_eu_asset_copy(void* dst): the asset tooie_eu_asset read, to dst.
extern "C" void tooie_eu_asset_copy(uint8_t* rdram, recomp_context* ctx) {
    const gpr dst = ctx->r4;
    for (size_t i = 0; i < g_out.size(); i++) {
        MEM_B((int32_t)i, dst) = (int8_t)g_out[i];
    }
}
