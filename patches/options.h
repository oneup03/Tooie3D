// The 3DS menu's game options (include/tooie_options.h) and the game state
// the option patches check.
#ifndef TOOIE_PATCH_OPTIONS_H
#define TOOIE_PATCH_OPTIONS_H

#include <ultra64.h>
#include "../include/tooie_options.h"

// Host (platform/3ds/recomp_api_3ds.cpp, patches/syms.ld): an option's value,
// and putting a one-shot option (the warp) back to 0.
s32 tooie_option(u32 id);
void tooie_option_clear(u32 id);

// The game's state (decomp: D_80127630, the map change request; ReTooie's
// debug/warp.cpp and progress_cheats.cpp).
#define TOOIE_MAP_TITLE 0x18B           // the boot logos, the title's flight and the title
#define TOOIE_MAP_FILE_SELECT 0x158
extern u16 D_80132DC2;                  // the map being played
#define TOOIE_CURRENT_MAP (D_80132DC2)
#define TOOIE_MAP_CHANGE_PENDING (*(volatile u8*)0x80127642)    // D_80127630.unk12: a map change asked for
#define TOOIE_SAVE_SLOT (*(volatile s8*)0x8012B3F1)             // the open save file, -1 for none
#define TOOIE_GAME_MODE (*(volatile u8*)0x8012B3F2)             // 2 in a replay, which has flags of its own
#define TOOIE_LEVEL (*(volatile u8*)0x8012762C)                 // the level being played

// A save file is being played: not the title, the file select or a replay.
static inline int tooie_in_save(void) {
    u16 map = TOOIE_CURRENT_MAP;
    s8 slot = TOOIE_SAVE_SLOT;
    return map != 0 && map != TOOIE_MAP_TITLE && map != TOOIE_MAP_FILE_SELECT &&
        slot >= 0 && slot < 8 && TOOIE_GAME_MODE != 2;
}

// Banjo is in a level of a save being played, with no map change under way
// (levels 0x0F..0x1B but 0x11, as the game saves): not the intro or a
// cutscene's map, where a warp would cut the scene short.
static inline int tooie_in_level(void) {
    u8 level = TOOIE_LEVEL;
    return tooie_in_save() && level >= 0x0F && level < 0x1C && level != 0x11 && TOOIE_MAP_CHANGE_PENDING == 0;
}

void func_800A7990(s32 map, s32 exit, s32 transition);   // the game's map change request

#endif
