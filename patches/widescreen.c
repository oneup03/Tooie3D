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

// 5:3 over 4:3, and room for the in-between frames' motion at the edges.
#define SCREEN_WIDENING 1.25f
#define MOTION_ROOM 0.05f

// Host (recomp_api_3ds.cpp): the eyes' separation, an f32's bits.
u32 tooie_stereo_separation(void);

extern s16 widescreen_enabled;

// The widening this frame's views take: the screen's, and in 3D the eyes'
// shift too. Each eye sees the far distance moved sideways by the
// separation (a fraction of the half width): what lies that far past the
// edge comes into one eye, and was culled. 1.3 in 2D, up to 1.425 at the
// widest separation.
static f32 widening = SCREEN_WIDENING + MOTION_ROOM;

void tooie_widening_frame(void) {
    union { u32 u; f32 f; } sep;
    sep.u = tooie_stereo_separation();
    if (!(sep.f > 0.0f) || sep.f > 0.5f) {
        sep.f = 0.0f;
    }
    widening = SCREEN_WIDENING * (1.0f + sep.f) + MOTION_ROOM;
}

// The aspects handed out widened and by how much, to know the projection
// of a camera other than a view's own built from one (the cameras keep
// theirs from frame to frame).
#define WIDENED_SLOTS 8
static f32 widened[WIDENED_SLOTS];
static f32 widened_by[WIDENED_SLOTS];
static u32 widened_next;

typedef struct {
    u8 unk0[4];
    s16 x, y;
    s16 width, height;
} Viewport;

// The game's views (D_80127688: func_800A8984 the camera, func_800A8AD4 the
// field of view) and the one being drawn (func_800A89BC; -1 outside).
typedef struct {
    Viewport* viewport;
    u32 camera;
    f32 fov;
} View;
#define VIEW_COUNT 5
extern View D_80127688[VIEW_COUNT];
extern s32 D_80127674;

static s32 full_screen(const Viewport* viewport) {
    return viewport->x == 0 && viewport->width == SCREEN_WIDTH;
}

// @recomp A view's aspect (width over height), widened for a view that
// spans the whole screen. Narrower views (split screens) are left as they
// are, as the renderer does not widen them. The game's 16:9 factor
// (D_80041710) is never applied: set_widescreen keeps its option off.
RECOMP_PATCH f32 func_80015D14(Viewport* viewport) {
    f32 aspect = (f32)viewport->width / (f32)viewport->height;
    s32 i;
    if (full_screen(viewport)) {
        aspect *= widening;
        for (i = 0; i < WIDENED_SLOTS; i++) {
            if (widened[i] == aspect && widened_by[i] == widening) {
                return aspect;
            }
        }
        widened[widened_next] = aspect;
        widened_by[widened_next] = widening;
        widened_next = (widened_next + 1) % WIDENED_SLOTS;
    }
    return aspect;
}

// @recomp The game's 16:9 option has no effect: the port widens the view
// to the 3DS's screen itself.
RECOMP_PATCH void set_widescreen(s32 enabled) {
    widescreen_enabled = 0;
}

// How much a camera's aspect was widened, 0 for not.
static f32 widened_by_camera(u32 camera) {
    f32 aspect = *(volatile f32*)(camera + 0xE8);
    s32 view = D_80127674;
    s32 i;
    // The camera of the full-screen view being drawn: func_800C54F0 gives it
    // the view's widened aspect every frame, then the camera's own effects
    // scale it (under water a wobble of a few percent, never one of the
    // values handed out). Within a tenth of the widened aspect it is that,
    // scaled; the narrowing takes the widening off and keeps the wobble.
    if (view >= 0 && view < VIEW_COUNT && D_80127688[view].camera == camera && D_80127688[view].viewport != NULL) {
        const Viewport* viewport = D_80127688[view].viewport;
        if (full_screen(viewport) && viewport->height > 0) {
            f32 ratio = aspect / ((f32)viewport->width / (f32)viewport->height * widening);
            if (ratio > 0.9f && ratio < 1.1f) {
                return widening;
            }
        }
    }
    // Another camera: one of the aspects handed out, within a few units in
    // the last place (some cameras keep a value computed back from it).
    for (i = 0; i < WIDENED_SLOTS; i++) {
        f32 d = aspect - widened[i];
        if (widened[i] != 0.0f && d < widened[i] * 1e-5f && d > -widened[i] * 1e-5f) {
            return widened_by[i];
        }
    }
    return 0.0f;
}

// A camera's projection (func_800CB124's matrix) narrowed back to 4:3 when
// its aspect was widened.
void tooie_unwiden_projection(u32 camera, f32 projection[4][4]) {
    f32 by = widened_by_camera(camera);
    if (by != 0.0f) {
        projection[0][0] *= by;
        projection[1][0] *= by;
        projection[2][0] *= by;
        projection[3][0] *= by;
    }
}
