// Once a frame on the game thread, at the entry of the game's state update
// (func_800A7D84, hooked in banjotooie.us.toml): the menu's options that act
// on the game's state. After ReTooie's warp tick (src/debug/warp.cpp).
#include "patches.h"
#include "options.h"

void tooie_cheats_tick(void);   // cheats.c

// ---- quick start: START during the boot logos goes to the file select
//
// The logos, the title's flight and the title screen are one map. The game
// listens for START only once the title is up, and then asks for the file
// select itself; a press noted earlier asks for the same map change two
// frames later, unless the game has asked for one of its own by then.

extern OSContPad D_80079B40[4];     // the controllers as last read (func_800165F0)

static u16 last_buttons;
static s32 start_wait;              // frames since a START press, 0: none

static void quick_start_tick(void) {
    u16 buttons = D_80079B40[0].button;
    if ((buttons & START_BUTTON) && !(last_buttons & START_BUTTON)) {
        start_wait = 1;
    }
    last_buttons = buttons;
    if (start_wait == 0 || ++start_wait < 3) {
        return;
    }
    start_wait = 0;
    if (tooie_option(TOOIE_OPT_QUICK_START) && TOOIE_CURRENT_MAP == TOOIE_MAP_TITLE &&
        TOOIE_MAP_CHANGE_PENDING == 0) {
        func_800A7990(TOOIE_MAP_FILE_SELECT, 0, 1);
    }
}

// ---- the level warp: the menu's Warp row, once, while Banjo is in a level

#define WARP_MAP(name, map, exit) map,
#define WARP_EXIT(name, map, exit) exit,
static const u16 warp_maps[] = { TOOIE_WARP_PLACES(WARP_MAP) };
static const u8 warp_exits[] = { TOOIE_WARP_PLACES(WARP_EXIT) };

static void warp_tick(void) {
    s32 place = tooie_option(TOOIE_OPT_WARP);
    if (place <= 0) {
        return;
    }
    // Asked for where there is nowhere to warp from (the title, a cutscene's
    // map): dropped, not kept for later.
    tooie_option_clear(TOOIE_OPT_WARP);
    if (place <= (s32)(sizeof(warp_maps) / sizeof(warp_maps[0])) && tooie_in_level()) {
        func_800A7990(warp_maps[place - 1], warp_exits[place - 1], 1);
    }
}

void tooie_game_tick(void) {
    quick_start_tick();
    warp_tick();
    tooie_cheats_tick();
}
