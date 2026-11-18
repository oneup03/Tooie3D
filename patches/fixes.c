// Fixes for reads the N64 got away with and a recompiled game cannot.
#include "patches.h"

// The entry of the list at D_801354F0 (0x3C bytes each) whose first byte is
// `id`, or null (core2, hand-written as asm in the decomp).
u8* func_800F88A0(s32 id);

// A field of that entry. In Clockwork Kazooie there is none, and the N64
// read the half-word at 0x22 behind the null pointer: 0 then, as ReTooie
// found the Xbox 360 version returns.
RECOMP_PATCH s32 func_800F8A5C(s32 id) {
    u8* entry = func_800F88A0(id);
    if (entry == NULL) {
        return 0;
    }
    return *(s16*)(entry + 0x22);
}
