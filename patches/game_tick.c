// Once a frame on the game thread, at the entry of the game's state update
// (func_800A7D84, hooked in banjotooie.us.toml): the menu's options that act
// on the game's state. After ReTooie's warp tick (src/debug/warp.cpp).
#include "patches.h"
#include "options.h"

void tooie_cheats_tick(void);   // cheats.c
void tooie_hud_tick(void);      // hud_screen.c
void tooie_language_tick(void);
void tooie_stop_n_swop_tick(void);  // stop_n_swop.c

// ---- quick start: START during the boot logos goes to the file select
// (always)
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
    if (TOOIE_CURRENT_MAP == TOOIE_MAP_TITLE && TOOIE_MAP_CHANGE_PENDING == 0) {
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

// ---- the attract demos at their recorded pace
//
// A demo (the attract mode's) plays a recording of 6-byte frames: the
// stick, the buttons and the VIs the frame took when it was recorded. Its
// player (func_8001608C, _glrecord_entrypoint_0) sets each frame's time
// from that count, but the frame is still shown at the map's VI divisor:
// recorded mostly at 3 VIs a frame (an N64 lagging) on maps that ask for 2,
// a demo ran half again as fast as it should once the 3DS kept up with the
// divisor. While one plays, each frame waits for the VIs it took when it
// was recorded, the game's divisor kept for when it ends. That is the N64's
// own pace, its lag included: a frame recorded at 4 or 5 VIs moves the game
// on by 3 (the frame time's cap, 0.05 s) and takes them all, slower, as it
// did there (paced to 3 instead, a demo ran 4-8% fast). The tick runs after
// the controllers are read and before the frame is swapped (func_800123F4).

extern u8 D_80127760;               // a demo playing (func_800A9CAC)
extern s32 D_8007913C;              // the VI divisor the frame swap waits for
extern u32 D_8012C764;              // the frame's VIs as func_800D8FA0 took them (1..15)

static s32 game_divisor = 2;        // the divisor the game last asked for
static s32 demo_paced;              // a demo's pace in D_8007913C instead

// @recomp The decomp's (the VI divisor), the game's own request kept.
RECOMP_PATCH void func_80015178(s32 divisor) {
    game_divisor = divisor;
    D_8007913C = divisor;
}

static void demo_pace_tick(void) {
    if (D_80127760 != 0) {
        s32 vis = (s32)D_8012C764;
        D_8007913C = vis < 1 ? 1 : vis > 15 ? 15 : vis;
        demo_paced = 1;
    }
    else if (demo_paced) {
        D_8007913C = game_divisor;
        demo_paced = 0;
    }
}

void tooie_game_tick(void) {
    quick_start_tick();
    warp_tick();
    tooie_cheats_tick();
    tooie_stop_n_swop_tick();
    tooie_language_tick();
    demo_pace_tick();
    tooie_hud_tick();
}
