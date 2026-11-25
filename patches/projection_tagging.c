// Projection groups: every projection the game loads carries an RT64 matrix
// group id saying what it is (include/tooie_projection_ids.h). The 3DS's
// stereo rules classify the draws by it (the world behind the screen, the sky
// at infinity, the 2D on the HUD's plane), and frame interpolation pairs a
// frame's projections with the last frame's by it.
//
// The game's two projection builders (src/core2/1EBCFC0.c) are the decomp's,
// with the group put in front of each projection load. What the frame is
// drawing comes from its draw functions (frame_draw.c); a camera's projection
// in a viewport's scene has the camera's id (camera_identity.c) and is
// interpolated, every other one keeps its place's id and is not.
#include "patches.h"
#include "core1/mlmtx.h"
#include "gfx.h"
#include "rt64_extended_gbi.h"
#include "frame_state.h"
#include "widescreen.h"
#include "../include/tooie_projection_ids.h"

typedef struct {
    Gfx* unk0;
    Mtx* unk4;
} Unkfunc_800E44FC;

extern s32 D_8012D500;
extern s32 D_8012D508;
extern s32 D_80127674;      // the viewport being drawn
extern Mtx* D_8012D554;
extern Mtx* D_8012D558;

s32 func_80018BC4();
f32 func_800CA6E8(s32);
void func_800CA7E4(s32, f32[3]);
u16 func_800CB124(s32, MtxF*);
void func_800E443C(MtxF*, f32[3], f32);

extern u32 D_80135490[8];   // the players' PlayerStates

// Whether `camera` is a player's first-person camera (func_800A5090:
// player + 0x38, then + 0x3C; bsfirstp makes it). func_80093E18 draws the
// player's first-person model with it in place of the view's camera, after
// the world: Kazooie in Banjo's hands as the Breegull Blaster, at w 0.5-1
// where the world starts at 8. The stereo rules give it a depth of its own
// (TOOIE_PROJ_VIEWMODEL; rt64-3ds RenderDesc::view_model_conv).
static s32 first_person_camera(s32 camera) {
    s32 i;
    if (camera == 0) {
        return 0;
    }
    for (i = 0; i < 8; i++) {
        u32 player = D_80135490[i];
        u32 block;
        if (player < 0x80000000u || player >= 0x81000000u) {
            continue;
        }
        block = *(u32*)(player + 0x38);
        if (block >= 0x80000000u && block < 0x81000000u && *(s32*)(block + 0x3C) == camera) {
            return 1;
        }
    }
    return 0;
}

// The group the last view-projection (D_8012D558) was loaded under, for
// func_800E4640's reloads of it.
static u32 viewproj_id = TOOIE_PROJ_ID(TOOIE_PHASE_SCENE, TOOIE_PROJ_PERSP);
static u32 viewproj_interpolated = 0;

// A projection's group. Interpolated: whole (RT64's cameras look better
// without decomposition), matched by id, widened to the screen. Not: every
// component skipped, the id kept for the stereo rules.
static void projection_group(Gfx** gfx, u32 id, u32 interpolated) {
    if (interpolated) {
        gEXMatrixGroup((*gfx)++, id, G_EX_INTERPOLATE_SIMPLE, G_EX_NOPUSH, G_MTX_PROJECTION,
            G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE,
            G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_SKIP,
            G_EX_COMPONENT_INTERPOLATE, G_EX_ORDER_LINEAR, G_EX_EDIT_NONE, G_EX_ASPECT_AUTO,
            G_EX_COMPONENT_SKIP, G_EX_COMPONENT_AUTO);
    }
    else {
        gEXMatrixGroup((*gfx)++, id, G_EX_INTERPOLATE_SIMPLE, G_EX_NOPUSH, G_MTX_PROJECTION,
            G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP,
            G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP,
            G_EX_COMPONENT_SKIP, G_EX_ORDER_LINEAR, G_EX_EDIT_NONE, G_EX_ASPECT_AUTO,
            G_EX_COMPONENT_SKIP, G_EX_COMPONENT_SKIP);
    }
}

// @recomp The orthographic projection, with its group.
RECOMP_PATCH void func_800E42F0(Unkfunc_800E44FC* arg0, s32 use_widescreen) {
    Gfx* cur_gfx;
    Mtx* cur_mtx;
    cur_gfx = arg0->unk0;
    cur_mtx = arg0->unk4;

    if (use_widescreen && widescreen_enabled) {
        guOrtho(cur_mtx,
            -(s32)(SCREEN_WIDTH * 2 * WIDESCREEN_ADJUSTMENT), (s32)(SCREEN_WIDTH * 2 * WIDESCREEN_ADJUSTMENT),
            -SCREEN_HEIGHT * 2, SCREEN_HEIGHT * 2,
            -50.0f, 50.0f,
            1.0f);
    } else {
        guOrtho(cur_mtx,
            -SCREEN_WIDTH * 2, SCREEN_WIDTH * 2,
            -SCREEN_HEIGHT * 2, SCREEN_HEIGHT * 2,
            -50.0f, 50.0f,
            1.0f);
    }

    // @recomp The group first.
    projection_group(&cur_gfx, TOOIE_PROJ_ID(tooie_frame_phase, TOOIE_PROJ_ORTHO), 1);
    gSPMatrix(cur_gfx++, OS_K0_TO_PHYSICAL(cur_mtx++), G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    D_8012D554 = cur_mtx - 1;

    guMtxIdent(cur_mtx);
    gSPMatrix(cur_gfx++, OS_K0_TO_PHYSICAL(cur_mtx++), G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);

    arg0->unk0 = cur_gfx;
    arg0->unk4 = cur_mtx;
}

// @recomp The camera's view-projection, with its group.
RECOMP_PATCH void func_800E44FC(Unkfunc_800E44FC* arg0) {
    u16 persp_norm;
    MtxF proj;
    f32 translation[3];

    func_800CA7E4(D_8012D500, translation);

    persp_norm = func_800CB124(D_8012D500, &proj);
    // @recomp Back to 4:3 if the camera's aspect was widened for culling
    // (widescreen.c): the renderer widens it to the screen.
    tooie_unwiden_projection((u32)D_8012D500, proj.m);
    gSPPerspNormalize(arg0->unk0++, persp_norm);

    func_800E443C(&proj, translation, func_800CA6E8(D_8012D500));
    if (func_80018BC4()) {
        func_800E443C(&proj, translation, 2.0f * func_800CA6E8(D_8012D500));
    }

    mlMtxApply(arg0->unk4);
    // @recomp The group first, remembered for the reloads: the camera's in a
    // viewport's scene (the sky's draw loads the sky's, a first-person
    // camera its model's), else the phase's.
    {
        u32 kind = tooie_sky_depth != 0 ? TOOIE_PROJ_SKY
                 : first_person_camera(D_8012D500) ? TOOIE_PROJ_VIEWMODEL : TOOIE_PROJ_PERSP;
        u32 serial = tooie_frame_phase == TOOIE_PHASE_SCENE
            ? tooie_camera_serial((u32)D_8012D500, D_80127674, kind) : 0;
        viewproj_id = serial != 0 ? TOOIE_CAM_ID(kind, serial) : TOOIE_PROJ_ID(tooie_frame_phase, kind);
        viewproj_interpolated = serial != 0;
    }
    projection_group(&arg0->unk0, viewproj_id, viewproj_interpolated);
    gSPMatrix(arg0->unk0++, OS_K0_TO_PHYSICAL(arg0->unk4++), G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    D_8012D558 = arg0->unk4 - 1;

    guMtxIdent(arg0->unk4);
    gSPMatrix(arg0->unk0++, OS_K0_TO_PHYSICAL(arg0->unk4++), G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
}

// The scene's segment-8 reloads (func_800BC948, src/core2/1E95F80.c): two
// static lists of 0x30 bytes at D_801282E0 + 0xC8, one a frame, each the
// N64's six commands (a reload, one more, an end; a reload, an end). With
// D_8012D508 set, the draws after reload the view-projection by calling
// segment 8, which points at one of them. A group in them would run past
// their end into the cube system's state (D_80128410), whose pointer the
// heap's defrag then follows: a crash entering Jiggywiggy's Temple.
extern u8 D_801282E0[];
#define SEGMENT_RELOAD_LISTS (D_801282E0 + 0xC8)
#define SEGMENT_RELOAD_LISTS_SIZE 0x60

// @recomp Reloads the last view-projection under the group it was built with:
// in front of the segment's call, or of the load itself, but none inside the
// segment-8 lists, which have no room for one.
RECOMP_PATCH void func_800E4640(Gfx** gfx) {
    if (D_8012D508 != 0) {
        projection_group(gfx, viewproj_id, viewproj_interpolated);
        gSPDisplayList((*gfx)++, 0x08000000);
        return;
    }
    if ((u32)((u8*)*gfx - SEGMENT_RELOAD_LISTS) >= SEGMENT_RELOAD_LISTS_SIZE) {
        projection_group(gfx, viewproj_id, viewproj_interpolated);
    }
    gSPMatrix((*gfx)++, OS_K0_TO_PHYSICAL(D_8012D558), G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
}
