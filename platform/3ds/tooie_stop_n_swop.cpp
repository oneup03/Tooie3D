// Stop 'n' Swop: the items collected in Banjo-Kazooie's 3DS port
// (BanjoRecomp3D), read from its save. Banjo-Kazooie keeps them in the
// EEPROM's last 32 bytes of 512, a block its three files share
// (BanjoRecomp3D lib/bk-decomp: include/core1/sns.h, src/core2/code_B5040.c):
// a big-endian word of flags, 24 unused bytes and a checksum. From bit 31,
// seven flags say what can be collected and the next seven what was: the
// yellow, red, green, blue, pink and cyan eggs, then the Ice Key. Tooie has a
// place for the blue and pink eggs and the key only.
//
// Read once, before the game starts: Banjo-Kazooie can't run meanwhile, and
// nothing waits on the SD card later. Never written.
#include "tooie_stop_n_swop.h"

#include <cstdint>
#include <cstdio>
#include <string>

#include "recomp.h"

namespace {

constexpr long kBlock = 0x1E0;
constexpr size_t kBlockSize = 0x20, kCrcAt = 0x1C;
constexpr uint32_t kBlueEgg = 1u << 21, kPinkEgg = 1u << 20, kIceKey = 1u << 18;

uint32_t g_items = 0;

uint32_t word(const uint8_t* p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

// Banjo-Kazooie's glcrc_calc_checksum, its two sums folded into one as
// savedata_update_crc stores them.
uint32_t checksum(const uint8_t* p, size_t n) {
    uint64_t seed = 0x8F809F473108B3C1ull;
    uint32_t shift = 0, sum = 0;
    auto step = [&](uint8_t byte, uint32_t by) {
        seed += (uint64_t)byte << (shift & 15);
        const uint32_t hi = (uint32_t)(seed >> 32), lo = (uint32_t)seed;
        uint32_t t = ((lo >> 1) | (hi << 31)) ^ ((lo & 0xFFFFF) << 12);
        t ^= (t >> 20) & 0xFFF;
        seed = (uint64_t)(lo & 1) << 32 | t;
        shift += by;
        sum ^= t;
    };
    for (size_t i = 0; i < n; i++) step(p[i], 7);
    for (size_t i = n; i-- > 0;) step(p[i], 3);
    return sum;
}

// The block of a save file; false when there is none or it is damaged.
bool read_block(const std::string& path, uint32_t* flags) {
    FILE* f = fopen(path.c_str(), "rb");
    if (f == nullptr) return false;
    uint8_t block[kBlockSize];
    const bool read = fseek(f, kBlock, SEEK_SET) == 0 && fread(block, 1, sizeof(block), f) == sizeof(block);
    fclose(f);
    if (!read || checksum(block, kCrcAt) != word(block + kCrcAt)) {
        fprintf(stderr, "stop 'n' swop: %s has no valid Stop 'n' Swop block\n", path.c_str());
        return false;
    }
    *flags = word(block);
    return true;
}

}   // namespace

void tooie_stop_n_swop::init(const char* bk_save) {
    uint32_t flags = 0;
    // The runtime's backup holds the save before the last one written.
    if (!read_block(bk_save, &flags) && !read_block(std::string(bk_save) + ".bak", &flags)) {
        fprintf(stderr, "stop 'n' swop: no Banjo-Kazooie save to read at %s\n", bk_save);
        return;
    }
    if (flags & kBlueEgg) g_items |= TOOIE_SWOP_BLUE_EGG;
    if (flags & kPinkEgg) g_items |= TOOIE_SWOP_PINK_EGG;
    if (flags & kIceKey) g_items |= TOOIE_SWOP_ICE_KEY;
    fprintf(stderr, "stop 'n' swop: from Banjo-Kazooie's save:%s%s%s%s\n", g_items & TOOIE_SWOP_BLUE_EGG ? " blue egg" : "",
            g_items & TOOIE_SWOP_PINK_EGG ? " pink egg" : "", g_items & TOOIE_SWOP_ICE_KEY ? " Ice Key" : "", g_items == 0 ? " nothing" : "");
}

// u32 tooie_stop_n_swop_items(void): TOOIE_SWOP_* bits (patches/stop_n_swop.c).
extern "C" void tooie_stop_n_swop_items(uint8_t* /*rdram*/, recomp_context* ctx) {
    ctx->r2 = (int32_t)g_items;
}
