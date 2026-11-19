// The game's only code that keeps 64-bit values in registers, redone with
// 32-bit operations so the recompiled code can use 32-bit registers
// (rt64-3ds RECOMP_GPR32, platform/3ds/CMakeLists.txt): core1's 8-byte copy
// and the random generator's 64-bit shift register (the same as
// Banjo-Kazooie's checksum generator, BanjoRecomp3D's gpr32_patches.c).
// banjotooie.us.toml stubs the originals, so the generated code holds no
// 64-bit register operation.
//
// The generator and its seed's store were checked against the originals'
// MIPS III operations on the PC: 1,600,000 steps from 200,000 random seeds
// and 200,000 stores, all identical.
#include "patches.h"

extern u32 D_80124A70[2];   // the generator's seed, a doubleword: [0] the high word

// Copies size / 8 doublewords (asm/core1/memory_asm.s). volatile: the copy
// stays a copy (no call to memcpy). The original loops without end for a
// size under 8, which the game never passes; this copies nothing.
RECOMP_PATCH void aligned8_memcpy(void* dest, void* src, s32 size) {
    volatile u32* d = (volatile u32*)dest;
    volatile u32* s = (volatile u32*)src;
    u32 n = (u32)size >> 3;
    while (n-- != 0) {
        d[0] = s[0];
        d[1] = s[1];
        d += 2;
        s += 2;
    }
}

// One step of the generator on its 64-bit seed: the original's 33-bit shift
// register, x' = (x >> 1 | (x & 1) << 32) ^ ((x & 0xFFFFF) << 12), folded
// by its bits 20-31; its low word returned. The high word keeps only bit 32
// (x's bit 0).
static s32 step(u32* seed) {
    u32 hi = seed[0], lo = seed[1];
    u32 t = ((lo >> 1) | (hi << 31)) ^ ((lo & 0xFFFFF) << 12);
    t ^= (t >> 20) & 0xFFF;
    seed[0] = lo & 1;
    seed[1] = t;
    return (s32)t;
}

// The game's generator (asm/nonmatchings/core2/1EF0140/func_80116850.s).
RECOMP_PATCH s32 func_80116850(void) {
    return step(D_80124A70);
}

// Its seed set to seed + 1 as a doubleword (func_80116898.s: daddiu on the
// sign-extended argument).
RECOMP_PATCH void func_80116898(s32 seed) {
    D_80124A70[0] = seed < -1 ? 0xFFFFFFFF : 0;
    D_80124A70[1] = (u32)seed + 1;
}

// The generator on a seed of the caller's (func_801168AC.s).
RECOMP_PATCH s32 func_801168AC(u32* seed) {
    return step(seed);
}
