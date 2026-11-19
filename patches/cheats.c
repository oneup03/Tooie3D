// The menu's cheats (the Mods page): infinite items, every move learned,
// the Stop 'n' Swop eggs and the Code Chamber's Cheato codes. After
// ReTooie's cheats (src/game/cheats.cpp, src/gameplay/progress_cheats.cpp),
// in the game's own terms: the item caps the game checks, and its flags.
#include "patches.h"
#include "options.h"

void func_800DA3B8(s32 index, s32 set);     // the game's flag setter
s32 bitfield_get_bit(u8* array, s32 index);

// ---- infinite items: the item table's caps (data at 0x8011AF50, a (item
// id, cap) halfword pair per item, the eggs first). The game checks a cap
// when it adds to a counter, and 0xFFFE is its own "no limit".

typedef struct {
    u16 id;
    u16 cap;
} ItemCap;
#define ITEM_CAPS ((volatile ItemCap*)0x8011AF50)
#define ITEM_CAP_COUNT 20
#define ITEM_FIRST_ID 209       // the blue eggs: the table is loaded
#define CAP_NONE 0xFFFE

// The items each infinite-items row lifts the cap of, -1 ending.
static const s8 eggs[] = { 0, 1, 2, 3, 4, 5, -1 };     // blue, fire, ice, grenade, clockwork, mine
static const s8 feathers[] = { 6, 7, -1 };             // red, gold
static const s8 glowbos[] = { 8, -1 };
static const s8 ice_keys[] = { 19, -1 };

static u16 cap_saved[ITEM_CAP_COUNT];   // the game's cap while ours is in place
static u8 cap_lifted[ITEM_CAP_COUNT];

static void items(const s8* list, s32 on) {
    s32 i;
    for (i = 0; list[i] >= 0; i++) {
        volatile ItemCap* item = &ITEM_CAPS[list[i]];
        if (on) {
            // The game changes caps itself (an upgrade learned): taken again
            // whenever it put one back.
            if (item->cap != CAP_NONE) {
                cap_saved[list[i]] = item->cap;
                cap_lifted[list[i]] = 1;
                item->cap = CAP_NONE;
            }
        }
        else if (cap_lifted[list[i]]) {
            if (item->cap == CAP_NONE) {
                item->cap = cap_saved[list[i]];
            }
            cap_lifted[list[i]] = 0;
        }
    }
}

// ---- flags: the Cheato codes and the Stop 'n' Swop eggs, set while their
// row is on and cleared after only when it was the row that set them (a
// code typed in the Code Chamber stays), in the save file they were set in.

#define CHEATO_FLAG(name, flag) flag,
static const s16 cheato_flags[] = { TOOIE_CHEATOS(CHEATO_FLAG) };
#define CHEATO_COUNT (sizeof(cheato_flags) / sizeof(cheato_flags[0]))
static const s16 swop_flags[] = { 0x3E3, 0x3E5 };   // the blue and pink eggs' "acquired" flags
#define SWOP_COUNT (sizeof(swop_flags) / sizeof(swop_flags[0]))
#define SAVE_SLOTS 8

static u8 cheato_ours[SAVE_SLOTS][CHEATO_COUNT];
static u8 swop_ours[SAVE_SLOTS][SWOP_COUNT];

static s32 flag_get_raw(s32 index);

static void flag(s16 index, s32 on, u8* ours) {
    if (on) {
        if (!flag_get_raw(index)) {
            func_800DA3B8(index, 1);
            *ours = 1;
        }
    }
    else if (*ours) {
        func_800DA3B8(index, 0);
        *ours = 0;
    }
}

// Once a frame (game_tick.c).
void tooie_cheats_tick(void) {
    s32 i, slot;
    if (ITEM_CAPS[0].id == ITEM_FIRST_ID) {
        items(eggs, tooie_option(TOOIE_OPT_INF_EGGS));
        items(feathers, tooie_option(TOOIE_OPT_INF_FEATHERS));
        items(glowbos, tooie_option(TOOIE_OPT_INF_GLOWBOS));
        items(ice_keys, tooie_option(TOOIE_OPT_INF_ICE_KEYS));
    }
    if (!tooie_in_save()) {
        return;
    }
    slot = TOOIE_SAVE_SLOT;
    for (i = 0; i < (s32)CHEATO_COUNT; i++) {
        flag(cheato_flags[i], tooie_option(TOOIE_OPT_CHEATO_FIRST + i), &cheato_ours[slot][i]);
    }
    for (i = 0; i < (s32)SWOP_COUNT; i++) {
        flag(swop_flags[i], tooie_option(TOOIE_OPT_STOP_N_SWOP), &swop_ours[slot][i]);
    }
}

// ---- every move learned: move n is learned when flag 237 + n is set (the
// sixty moves 237..296). The flag getter answers yes for them while the row
// is on; the save keeps its own.

#define MOVE_FIRST 237
#define MOVE_LAST 296

extern u32 D_8011B990;
extern u8* D_8012C770[3];
extern u8 D_8012C780[12];
extern u8 D_8012C78C[6];

// The decomp's func_800DA298 (src/core2/1EB3750.c).
static s32 flag_get_raw(s32 index) {
    if ((index >= 0) && (index < 0x20)) {
        return ((1 << index) & D_8011B990) ? 1 : 0;
    }
    if ((index > 0x28) && (index < 0x5A5)) {
        return bitfield_get_bit(D_8012C770[0], index - 0x28);
    }
    if ((index > 0x640) && (index < 0x6ED)) {
        return bitfield_get_bit(D_8012C770[1], index - 0x640);
    }
    if ((index > 0x9C4) && (index < 0xAC4)) {
        return bitfield_get_bit(D_8012C770[2], index - 0x9C4);
    }
    if ((index > 0xBB8) && (index < 0xC16)) {
        return bitfield_get_bit(D_8012C780, index - 0xBB8);
    }
    if ((index > 0xD48) && (index < 0xD75)) {
        return bitfield_get_bit(D_8012C78C, index - 0xD48);
    }
    return 0;
}

// @recomp The game's flag getter: the moves learned while the row is on.
RECOMP_PATCH s32 func_800DA298(s32 index) {
    if (index >= MOVE_FIRST && index <= MOVE_LAST && tooie_option(TOOIE_OPT_ALL_MOVES)) {
        return 1;
    }
    return flag_get_raw(index);
}
