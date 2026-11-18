// The 3DS's 5:3 screen. rt64-3ds widens every 3D projection from the game's
// 4:3 to the screen (RT64's G_EX_ASPECT_AUTO), but the game culls its map
// and objects to its own 4:3 view, so the sides came up empty. Here the
// game is given a wider view to cull with, and each projection it builds
// from that view is narrowed back to 4:3 for the renderer to widen (as
// Scurvy Dog does on the PC: patches/game/native_aspect_projection.c and
// its camera's cam_unwiden_raster).
//
// The view's aspect comes from func_80015D14, which the cameras take
// (func_80015CE8 -> func_800CA510, camera+0xE8) for both their frustum
// planes and their projection (func_800CB124). The game's own 16:9 option
// is anamorphic, for a television that stretches the picture: it widens the
// 3D and narrows some 2D. The 3DS stretches nothing, so the option is kept
// off and the widening here is the screen's own.
#include "patches.h"
#include "widescreen.h"

// 5:3 over 4:3, with room for the eyes' shift in stereo and for the
// in-between frames' motion at the screen's edges.
#define WIDENING 1.3f

extern s16 widescreen_enabled;

// The aspects handed out widened, to know a camera's projection built from
// one (the cameras keep theirs from frame to frame).
#define WIDENED_SLOTS 8
static f32 widened[WIDENED_SLOTS];
static u32 widened_next;

typedef struct {
    u8 unk0[4];
    s16 x, y;
    s16 width, height;
} Viewport;

// @recomp A view's aspect (width over height), widened for a view that
// spans the whole screen. Narrower views (split screens) are left as they
// are, as the renderer does not widen them. The game's 16:9 factor
// (D_80041710) is never applied: set_widescreen keeps its option off.
RECOMP_PATCH f32 func_80015D14(Viewport* viewport) {
    f32 aspect = (f32)viewport->width / (f32)viewport->height;
    s32 i;
    if (viewport->x == 0 && viewport->width == SCREEN_WIDTH) {
        aspect *= WIDENING;
        for (i = 0; i < WIDENED_SLOTS; i++) {
            if (widened[i] == aspect) {
                return aspect;
            }
        }
        widened[widened_next] = aspect;
        widened_next = (widened_next + 1) % WIDENED_SLOTS;
    }
    return aspect;
}

// @recomp The game's 16:9 option has no effect: the port widens the view
// to the 3DS's screen itself.
RECOMP_PATCH void set_widescreen(s32 enabled) {
    widescreen_enabled = 0;
}

// A camera's projection (func_800CB124's matrix) narrowed back to 4:3 when
// the camera's aspect is one func_80015D14 widened. Within a few units in
// the last place: some cameras keep a value computed back from it.
void tooie_unwiden_projection(f32 aspect, f32 projection[4][4]) {
    s32 i;
    for (i = 0; i < WIDENED_SLOTS; i++) {
        f32 d = aspect - widened[i];
        if (widened[i] != 0.0f && d < widened[i] * 1e-5f && d > -widened[i] * 1e-5f) {
            projection[0][0] *= WIDENING;
            projection[1][0] *= WIDENING;
            projection[2][0] *= WIDENING;
            projection[3][0] *= WIDENING;
            return;
        }
    }
}
