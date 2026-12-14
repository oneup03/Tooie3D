// The menu's cheats (the Mods page): infinite Glowbos, every move learned
// and the Code Chamber's Cheato codes (NESTKING: infinite eggs and
// feathers). After
// ReTooie's cheats (src/game/cheats.cpp, src/gameplay/progress_cheats.cpp),
// in the game's own terms: the item caps the game checks, and its flags.
#include "patches.h"
#include "options.h"

void func_800DA3B8(s32 index, s32 set);     // the game's flag setter
s32 bitfield_get_bit(u8* array, s32 index);

// ---- infinite Glowbos: the item table's caps (data at 0x8011AF50, a (item
// id, cap) halfword pair per item, the eggs first). The game checks a cap
// when it adds to a counter, and 0xFFFE is its own "no limit".

typedef struct {
    u16 id;
    u16 cap;
} ItemCap;
#define ITEM_CAPS ((volatile ItemCap*)0x8011AF50)
#define ITEM_FIRST_ID 209       // the blue eggs: the table is loaded
#define CAP_NONE 0xFFFE

#define ITEM_GLOWBOS 8

static void glowbos(s32 on) {
    static u16 saved;           // the game's cap while ours is in place
    static u8 lifted;
    volatile ItemCap* item = &ITEM_CAPS[ITEM_GLOWBOS];
    if (on) {
        // Taken again whenever the game put its own back.
        if (item->cap != CAP_NONE) {
            saved = item->cap;
            lifted = 1;
            item->cap = CAP_NONE;
        }
    }
    else if (lifted) {
        if (item->cap == CAP_NONE) {
            item->cap = saved;
        }
        lifted = 0;
    }
}

// ---- flags: the Cheato codes, set while their row is on and cleared after
// only when it was the row that set them (a code typed in the Code Chamber
// stays), in the save file they were set in.

#define CHEATO_FLAG(name, flag) flag,
static const s16 cheato_flags[] = { TOOIE_CHEATOS(CHEATO_FLAG) };
#define CHEATO_COUNT (sizeof(cheato_flags) / sizeof(cheato_flags[0]))
#define SAVE_SLOTS 8

static u8 cheato_ours[SAVE_SLOTS][CHEATO_COUNT];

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

// Three of the codes work through the item table's caps, which the game sets
// only from its own Cheato menu (func_800D3FD4): FEATHERS and EGGS double
// them, NESTKING lifts them. So they are set here too whenever one of the
// flags changes, and again when the game has put its own back (an upgrade
// learned, another save).
#define ITEM_EGGS 0
#define ITEM_FEATHERS 6
#define FLAG_FEATHERS 0x534
#define FLAG_EGGS 0x535
#define FLAG_NESTKING 0x53D
void func_800D3FD4(s32 show);       // the caps by the codes that are on; 1 also shows the counters

static void item_codes(void) {
    static u16 eggs, feathers;      // the caps as set
    static s32 set;                 // the codes they were set for
    const s32 on = flag_get_raw(FLAG_FEATHERS) | flag_get_raw(FLAG_EGGS) << 1 | flag_get_raw(FLAG_NESTKING) << 2;
    if (on == set && (on == 0 || (ITEM_CAPS[ITEM_EGGS].cap == eggs && ITEM_CAPS[ITEM_FEATHERS].cap == feathers))) {
        return;
    }
    func_800D3FD4(0);
    set = on;
    eggs = ITEM_CAPS[ITEM_EGGS].cap;
    feathers = ITEM_CAPS[ITEM_FEATHERS].cap;
}

// Once a frame (game_tick.c).
void tooie_cheats_tick(void) {
    s32 i, slot;
    if (ITEM_CAPS[0].id == ITEM_FIRST_ID) {
        glowbos(tooie_option(TOOIE_OPT_INF_GLOWBOS));
    }
    if (!tooie_in_save()) {
        return;
    }
    slot = TOOIE_SAVE_SLOT;
    for (i = 0; i < (s32)CHEATO_COUNT; i++) {
        flag(cheato_flags[i], tooie_option(TOOIE_OPT_CHEATO_FIRST + i), &cheato_ours[slot][i]);
    }
    if (ITEM_CAPS[0].id == ITEM_FIRST_ID) {
        item_codes();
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
