// The Controls page's Tap R row. The game tells R's two uses apart by how
// long it was held: from its 9th update on the camera goes behind Banjo
// (bainput_func_80097B4C, read by func_800A4878), and let go before that it
// switches eggs (bainput_func_80097C7C, read by func_80094864). That wait is
// 0.3 s at 30 fps and half a second at an Old 3DS's 20. With Camera, R turns
// the camera from its first update, and eggs are switched by R in first
// person alone; anywhere, by the N64's D-pad up, which the game never reads:
// the touch screen's Switch eggs button (main_3ds.cpp), or a button the player
// maps to it. Not in the attract demos, whose presses are the game's.
#include "patches.h"
#include "common.h"
#include "overlays/ba/input.h"
#include "options.h"

extern s32 bakey_heldCount(PlayerState*, ButtonId);         // updates it has been held, 0 not held
extern s32 bakey_pressed(PlayerState*, ButtonId);
extern s32 bakey_newlyReleased(PlayerState*, ButtonId);
extern s32 bakey_func_80091940(PlayerState*, ButtonId, s32);    // the count an update ago
extern u8 D_80127760;                       // an attract demo playing (game_tick.c)
extern void* func_800A4CA8(PlayerState*);   // the player's camera, NULL none
extern s32 _ncba1p_entrypoint_10(void* cam);    // its first-person state (2: aiming)
extern s32 func_800A3274(PlayerState*);     // the player's form
extern s32 func_800F424C(PlayerState*);
extern s32 func_800F8004(s32);
extern s32 func_80091E80(PlayerState*, s32);

#define FORM_BREEGULL_BLASTER 9
#define R_HOLD 9                            // the game's, in updates

static s32 row_on(void) {
    return tooie_option(TOOIE_OPT_TAP_R) == 1 && D_80127760 == 0;
}

// Whether R is the camera's alone: the row, and the player in third person.
static s32 r_is_camera(PlayerState* self) {
    void* cam;
    if (!row_on() || func_800A3274(self) == FORM_BREEGULL_BLASTER) {
        return 0;
    }
    cam = func_800A4CA8(self);
    return cam != NULL && _ncba1p_entrypoint_10(cam) != 2;
}

// @recomp R, for the camera behind Banjo.
RECOMP_PATCH int bainput_func_80097B4C(PlayerState* self) {
    return bakey_heldCount(self, BUTTON_R) >= (r_is_camera(self) ? 1 : R_HOLD);
}

// @recomp R let go, for the next eggs, or D-pad up (src/core2/bainput.c).
RECOMP_PATCH int bainput_func_80097C7C(PlayerState* self) {
    if (!func_800F424C(self) || bainput_isEnabled(self, 6) || func_800F8004(self->unk184) || !func_80091E80(self, 0x40)) {
        return 0;
    }
    if (row_on() && bakey_pressed(self, BUTTON_D_UP)) {
        return 1;
    }
    return !r_is_camera(self) && bakey_newlyReleased(self, BUTTON_R) && bakey_func_80091940(self, BUTTON_R, 1) < R_HOLD;
}
