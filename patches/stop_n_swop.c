// Stop 'n' Swop: the blue and pink mystery eggs and the Ice Key collected in
// Banjo-Kazooie's 3DS port (the host reads its save,
// platform/3ds/tooie_stop_n_swop.cpp) are Banjo's here too. Each is given as
// its own pickup gives it: the eggs' (chsecreteggs, from the Banjo-Kazooie
// Game Paks) sets its flag and counts one more egg, the key's (chicekey)
// counts a key. A Game Pak whose item Banjo has is gone, as after its own
// pickup (chbkcart).
#include "patches.h"
#include "options.h"

u32 tooie_stop_n_swop_items(void);      // host: TOOIE_SWOP_* bits

s32 func_800DA298(s32 index);           // a flag
void func_800DA544(s32 index);          // sets a flag
s32 func_800D1A04(s32 item);            // how many of an item
void func_800D1844(s32 item);           // one more of it

// lib/bt-decomp/include/gameflags.h.
#define FLAG_BLUE_ACQUIRED 0x3E3
#define FLAG_BLUE_HATCHED 0x3E4
#define FLAG_PINK_ACQUIRED 0x3E5
#define FLAG_PINK_HATCHED 0x3E6
#define FLAG_VAULT_OPEN 0x3E2           // the key used (chicekeydoor)
#define ITEM_MYSTERY_EGG 0x52
#define ITEM_ICE_KEY 0x53

static void give_egg(s32 acquired, s32 hatched) {
    if (!func_800DA298(acquired) && !func_800DA298(hatched)) {
        func_800DA544(acquired);
        func_800D1844(ITEM_MYSTERY_EGG);
    }
}

// Once a frame (game_tick.c), and once for each time a file is played: Heggy
// takes an egg some time before it counts as hatched, and the vault's door
// the key before it counts as open, when a second look would give it again.
void tooie_stop_n_swop_tick(void) {
    static s32 given_slot = -1;
    u32 items;
    if (!tooie_in_save()) {
        given_slot = -1;
        return;
    }
    if (given_slot == TOOIE_SAVE_SLOT || !tooie_in_level()) {
        return;
    }
    given_slot = TOOIE_SAVE_SLOT;
    items = tooie_stop_n_swop_items();
    if (items & TOOIE_SWOP_BLUE_EGG) {
        give_egg(FLAG_BLUE_ACQUIRED, FLAG_BLUE_HATCHED);
    }
    if (items & TOOIE_SWOP_PINK_EGG) {
        give_egg(FLAG_PINK_ACQUIRED, FLAG_PINK_HATCHED);
    }
    if ((items & TOOIE_SWOP_ICE_KEY) && !func_800DA298(FLAG_VAULT_OPEN) && func_800D1A04(ITEM_ICE_KEY) == 0) {
        func_800D1844(ITEM_ICE_KEY);
    }
}
