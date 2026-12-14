// The game's distances, for speed (the Game page's rows; 0 keeps the game's):
// - Draw distance scales the distance scale func_800E42C0 returns (the
//   camera's world scale, +0x164). Every distance cut-off reads it: a model's
//   (func_800DE498: its own or its actor's distance, else 30000, or for one
//   4000 or more away 50 times its size; faded over the last 700 when
//   asked), the cube system's prop radius (func_800D3104, from the scene's
//   draw: four cubes) and a sprite's (func_800E1C00: 20000). The level's own
//   models are left alone (below), and so is everything outside the scene:
//   the pause menu's totals, the dialogue's boxes and the HUD are models and
//   sprites before cameras of their own.
// - Level cut-off gives the level's own geometry a cut-off it doesn't have:
//   a box of it (the geo box node, func_800DDC28, about 1100-1400 units a
//   box) lying wholly farther ahead of the camera is skipped like one out of
//   view. "Ahead" is along the view (the camera's side planes give it), as
//   the renderer's fade counts distance (the projection's w): the world
//   fades into the sky behind it before the cut (tooie_distance_fog, from
//   the frame's draw), so no box is seen to go.
// All are read once a frame.
#include "patches.h"
#include "options.h"
#include "frame_state.h"
#include "rt64_3ds_gbi.h"
#include "../include/tooie_projection_ids.h"

static u32 distance_epoch = 0xFFFFFFFF;
static f32 draw_distance_scale = 1.0f;
static f32 level_cut_off = 0.0f;       // the level's cut-off ahead of the camera, 0 none

static void distance_refresh(void) {
    s32 pct;
    if (distance_epoch == tooie_frame_epoch) {
        return;
    }
    distance_epoch = tooie_frame_epoch;
    pct = tooie_option(TOOIE_OPT_DRAW_DISTANCE);
    draw_distance_scale = pct > 0 ? pct / 100.0f : 1.0f;
    pct = tooie_option(TOOIE_OPT_LEVEL_CUTOFF);
    level_cut_off = pct > 0 ? (f32)pct : 0.0f;
}

extern s32 D_8012D500;      // the current camera
extern f32 D_8012C82C;      // the model being drawn's cut-off (func_800DF428)
f32 func_800CA6E8(s32);     // a camera's world scale (+0x164)

// The level's own models (func_800BE7F8, Jolly Roger's sections in
// gcmapsects) are drawn with a cut-off of 29999, measured from the level's
// origin: scaled, a big level would vanish whole. They are culled by their
// geometry's boxes against the view instead, at no distance.
#define LEVEL_CUT_OFF 29999.0f

// @recomp The distance scale, times Draw distance's (src/core2/1EBCFC0.c),
// in the scene alone, and there but for the level's own models.
RECOMP_PATCH f32 func_800E42C0(void) {
    f32 scale = func_800CA6E8(D_8012D500);
    distance_refresh();
    if (draw_distance_scale != 1.0f && tooie_frame_phase == TOOIE_PHASE_SCENE && D_8012C82C != LEVEL_CUT_OFF) {
        scale *= draw_distance_scale;
    }
    return scale;
}

// ---- the level's cut-off

extern f32 D_8012C948;      // the model being drawn's scale (the draw state's first field)
extern f32 D_8012CE98[3];   // the camera's position
s32 func_800E3D0C(f32* min, f32* max);      // a box in view of the current camera
void func_800DE2A4(void* buffers, u8* node);

// The current camera's view direction: against the sum of its four side
// planes' outward normals (+0x24, +0x34, +0x44, +0x54: nx, ny, nz, d; the
// game's own box test, func_800CAA24, reads them so), kept for the frame.
static s32 ahead_camera = 0;
static u32 ahead_epoch = 0xFFFFFFFF;
static f32 ahead[3];
static int view_ahead(void) {
    s32 camera = D_8012D500;
    f32 n[3] = { 0.0f, 0.0f, 0.0f };
    f32 len;
    s32 i;
    if (camera == ahead_camera && ahead_epoch == tooie_frame_epoch) {
        return 1;
    }
    if ((u32)camera < 0x80000000u || (u32)camera >= 0x807FFF00u) {
        return 0;
    }
    for (i = 0; i < 4; i++) {
        const f32* p = (const f32*)((u8*)camera + 0x24 + i * 0x10);
        n[0] += p[0]; n[1] += p[1]; n[2] += p[2];
    }
    len = __builtin_sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (len < 1e-6f) {
        return 0;
    }
    ahead[0] = -n[0] / len; ahead[1] = -n[1] / len; ahead[2] = -n[2] / len;
    ahead_camera = camera;
    ahead_epoch = tooie_frame_epoch;
    return 1;
}

// How far ahead of the camera a box's nearest point is, over the camera's
// world scale as the view has it (func_800E443C: the world's distances
// divided by it; it is 1 in the levels seen so far).
static f32 box_ahead(const f32* min, const f32* max) {
    f32 depth = 0.0f;
    s32 i;
    for (i = 0; i < 3; i++) {
        const f32 c = ahead[i] >= 0.0f ? min[i] : max[i];
        depth += ahead[i] * (c - D_8012CE98[i]);
    }
    return depth / func_800CA6E8(D_8012D500);
}

// @recomp A geo box node (the level's geometry, cut into boxes): its child is
// drawn while its box, scaled by the model's, is in view; for the level's own
// models also while some of it is within Level cut-off ahead of the camera.
// Otherwise the asm's (asm/nonmatchings/core2/1EB5E70/func_800DDC28.s).
RECOMP_PATCH void func_800DDC28(void* buffers, u8* node) {
    f32 min[3];
    f32 max[3];
    f32 scale;
    s32 i;

    if (*(s16*)(node + 0x14) == 0) {
        return;
    }
    scale = D_8012C948;
    for (i = 0; i < 3; i++) {
        min[i] = (f32)((s16*)(node + 0x8))[i] * scale;
        max[i] = (f32)((s16*)(node + 0xE))[i] * scale;
    }
    if (!func_800E3D0C(min, max)) {
        return;
    }
    distance_refresh();
    if (level_cut_off > 0.0f && D_8012C82C == LEVEL_CUT_OFF && view_ahead() && box_ahead(min, max) > level_cut_off) {
        return;
    }
    func_800DE2A4(buffers, node + *(s16*)(node + 0x14));
}

// The projection's w for a distance ahead: the game builds its perspective
// (func_800CB124) times a half, so w is half the view's distance.
#define PROJECTION_W(distance) ((distance) * 0.5f)

// From the frame's draw (frame_draw.c), at its list's head: with a cut-off,
// the renderer's fade from 55% of the way to it until 95%, where the world has faded into the sky (rt64_3ds_gbi.h gEX3DSFog,
// in the projection's w).
void tooie_distance_fog(Gfx** gfx) {
    u32 start, end;
    distance_refresh();
    if (level_cut_off <= 0.0f) {
        return;
    }
    start = (u32)PROJECTION_W(level_cut_off * 0.55f);
    end = (u32)PROJECTION_W(level_cut_off * 0.95f);
    gEX3DSFog(*gfx, start, end);
    *gfx += 2;
}
