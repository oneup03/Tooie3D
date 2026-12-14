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

// Host (recomp_api_3ds.cpp): the eyes' separation, and how far near things
// come in from the sides (rt64_3ds::stereo_near_reach), an f32's bits.
u32 tooie_stereo_separation(void);
u32 tooie_stereo_near_reach(void);

extern s16 widescreen_enabled;

// The widening this frame's views take: the screen's, and in 3D the eyes'
// shift too. Each eye sees the far distance moved sideways by the
// separation (a fraction of the half width; twice it for the other eye
// with an aiming eye): what lies that far past the edge comes into one eye,
// and was culled. 1.3 in 2D, 1.425 at a 3D depth of 100, up to 1.675 at 300
// (2.05 with an aiming eye).
static f32 widening = SCREEN_WIDENING + MOTION_ROOM;
static f32 near_reach = 0.0f;

void tooie_widening_frame(void) {
    union { u32 u; f32 f; } sep, reach;
    reach.u = tooie_stereo_near_reach();
    near_reach = reach.f > 0.0f && reach.f < 10000.0f ? reach.f : 0.0f;
    sep.u = tooie_stereo_separation();
    if (!(sep.f > 0.0f) || sep.f > 1.0f) {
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

// Whether a full-screen camera's aspect, over that of its viewport, has the
// widening in it. The camera's own effects scale it on top: under water a
// wobble of up to 7%, twice that for a frame of two updates (they add up,
// func_800C4B90). So: nearer to the widened aspect than to the plain one.
// Within a tenth, as it was, lost the widening for such a frame, which jumped.
static s32 is_widened(f32 ratio) {
    return ratio * ratio > widening && ratio < widening * 1.4f;
}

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
    // scale it (is_widened); the narrowing takes the widening off and keeps
    // them.
    if (view >= 0 && view < VIEW_COUNT && D_80127688[view].camera == camera && D_80127688[view].viewport != NULL) {
        const Viewport* viewport = D_80127688[view].viewport;
        if (full_screen(viewport) && viewport->height > 0) {
            if (is_widened(aspect / ((f32)viewport->width / (f32)viewport->height))) {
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

// ---- the side planes in 3D
//
// Each eye moves what is nearer than the convergence the other way from what
// is farther, and by more the nearer it is (rt64_3ds::stereo_near_reach): a
// wall beside the camera shows at one eye's edge, though the widened view
// doesn't have it. At a 3D depth of 300 one eye lost whole pieces of the
// level there. The side planes are moved outwards by that.

// The projection's w is half the distance along the view (func_800CB124).
#define DISTANCE_PER_W 2.0f

// Hooked in func_800CAF34 (banjotooie.us.toml) once a camera's planes are
// made: +0x24 and +0x34 its sides (a unit normal outwards, and d), +0xF8 the
// first's normal in the camera's own axes.
void tooie_camera_side_planes(u32 camera) {
    const f32 aspect = *(f32*)(camera + 0xE8);
    const f32 f = *(f32*)(camera + 0xF4);       // 1 / tan(fovy / 2)
    f32 slant, out;
    if (near_reach <= 0.0f || !(f > 0.0f) || !is_widened(aspect / ((f32)SCREEN_WIDTH / (f32)SCREEN_HEIGHT))) {
        return;
    }
    slant = *(f32*)(camera + 0xF8);
    if (slant < 0.0f) {
        slant = -slant;
    }
    // The screen's half width at a distance of one, from the camera's aspect
    // without the room (the widening's other parts).
    out = near_reach * DISTANCE_PER_W * (aspect / widening * SCREEN_WIDENING / f) * slant;
    *(f32*)(camera + 0x30) -= out;
    *(f32*)(camera + 0x40) -= out;
}

// @recomp Whether a sphere is in a camera's view (the actors and models): by
// the planes' own distances, which have the sides moved, where the asm's
// (asm/nonmatchings/core2/1EA3AA0/func_800CACEC.s) took the normals from the
// camera's position. The same when they are not.
RECOMP_PATCH s32 func_800CACEC(f32* camera, f32 position[3], f32 radius) {
    const f32* plane = camera + 0x24 / 4;
    s32 i;
    for (i = 0; i < 4; i++, plane += 4) {
        if (radius <= plane[0] * position[0] + plane[1] * position[1] + plane[2] * position[2] + plane[3]) {
            return 0;
        }
    }
    return 1;
}

// ---- The first-person reticle's width
//
// The egg cursor (baeggcursor_entrypoint_1, the first-person reticle) asks
// the sprite draw to correct its width for the view's aspect
// (func_800E24CC(1), D_8012D470 + 0x23; nothing else sets it): its x scale
// (+ 0x2C) times 4:3 (D_80125D98) over the aspect of the view being drawn
// (func_800A8AF0: func_80015D14 above). For the game's 16:9 option that
// narrowed it against the television's stretch. Here that aspect is the one
// widened for culling, and nothing stretches: the reticle was narrower than
// tall by the widening (23x31 of the game's pixels). The view's own aspect
// instead, unwidened.

extern u8 D_8012D470[];
extern f32 D_80125D98;
f32 func_800A8AF0(s32 view);

// @recomp asm/nonmatchings/core2/1EBB4F0/func_800E2DF0.s with the view's
// aspect unwidened.
RECOMP_PATCH f32 func_800E2DF0(void) {
    f32 scale = *(f32*)(D_8012D470 + 0x2C);
    if (D_8012D470[0x23] != 0) {
        s32 view = D_80127674;
        f32 aspect;
        if (view >= 0 && view < VIEW_COUNT && D_80127688[view].viewport != NULL && D_80127688[view].viewport->height > 0) {
            aspect = (f32)D_80127688[view].viewport->width / (f32)D_80127688[view].viewport->height;
        }
        else {
            aspect = func_800A8AF0(view);
        }
        scale *= D_80125D98 / aspect;
    }
    return scale;
}

// ---- a point on the frame into the world

extern u8* func_800A8984(s32 view);                                 // the view's camera
extern void func_800A8A04(s32 view, s32* x, s32* y, s32* w, s32* h);  // its viewport
extern f32 func_800F214C(f32 value, f32 epsilon);                   // 0 within epsilon of 0
extern void func_800EFD24(f32 v[3]);                                // zeroed
extern void func_800F23D0(f32 rotation[3], f32 in[3], f32 out[3]);  // turned by a rotation
extern void func_800CA7E4(u8* camera, f32 position[3]);
extern void func_800EF04C(f32 v[3], f32 add[3]);
extern f32 D_80125898;

// @recomp A point on the view's frame (x, y in its viewport's pixels, and a
// distance) into the world, for the eggs fired at the Egg Aim cursor
// (baeggfire_entrypoint_3), the Breegull Blaster's (func_808035EC_bsfirstp)
// and func_800E40DC: through the camera's aspect taken back to the view's
// own. The cursor is drawn on the game's 4:3 frame, which the renderer puts
// at the screen's centre, and that is what a 4:3 projection shows there; the
// widened aspect sent the eggs a quarter further out to the side than the
// cursor or more. Otherwise the asm's
// (asm/nonmatchings/core2/1E9E480/func_800C4E58.s).
RECOMP_PATCH void func_800C4E58(s32 view, f32 in[3], f32 out[3]) {
    u8* camera = func_800A8984(view);
    s32 vx, vy, vw, vh;
    f32 f, half, aspect, z, pos[3];

    func_800A8A04(view, &vx, &vy, &vw, &vh);
    f = *(f32*)(camera + 0xF4);                 // 1 / tan(fovy / 2) (func_800CA79C)
    half = f * (f32)vh * 0.5f;
    if (func_800F214C(half, D_80125898) == 0.0f) {
        func_800EFD24(out);
        return;
    }
    // The camera's aspect (func_800CA6FC): the view's widened by this
    // frame's widening (func_80015D14), and its own effects on top (under
    // water a wobble of a few percent, kept). Eggs are fired in the game's
    // update, outside the view's draw (widened_by_camera's test), so it is
    // checked against the view's own viewport.
    aspect = *(f32*)(camera + 0xE8);
    if (vw > 0 && vh > 0) {
        if (is_widened(aspect / ((f32)vw / (f32)vh))) {
            aspect /= widening;
        }
    }
    z = -*(f32*)(camera + 0xEC) - in[2];        // func_800CA7B4: the near plane's distance
    out[2] = z;
    out[1] = z * (in[1] - (f32)vh * 0.5f) / half;
    out[0] = (z * -(in[0] - (f32)vw * 0.5f) / half) / (((f32)vw / (f32)vh) / aspect);
    func_800F23D0((f32*)(camera + 0x64), out, out);   // func_800CA7A4: the camera's rotation
    func_800CA7E4(camera, pos);
    func_800EF04C(out, pos);
}
