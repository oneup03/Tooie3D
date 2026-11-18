// Projection groups: every projection the game loads carries an RT64 matrix
// group id saying what it is (include/tooie_projection_ids.h). The 3DS's
// stereo rules classify the draws by it (the world behind the screen, the sky
// at infinity, the 2D on the HUD's plane), and frame interpolation matches a
// frame's projections to the last frame's by it.
//
// The game's two projection builders (src/core2/1EBCFC0.c) are the decomp's,
// with the group put in front of each projection load. Which part of the
// frame is drawing comes from the host (tooie_projection_id), as the frame's
// and the sky's draw functions are not decompiled: banjotooie.us.toml marks
// their calls.
#include "patches.h"
#include "core1/mlmtx.h"
#include "gfx.h"
#include "rt64_extended_gbi.h"
#include "../include/tooie_projection_ids.h"

typedef struct {
    Gfx* unk0;
    Mtx* unk4;
} Unkfunc_800E44FC;

extern s32 D_8012D500;
extern s32 D_8012D508;
extern Mtx* D_8012D554;
extern Mtx* D_8012D558;

s32 func_80018BC4();
f32 func_800CA6E8(s32);
void func_800CA7E4(s32, f32[3]);
u16 func_800CB124(s32, MtxF*);
void func_800E443C(MtxF*, f32[3], f32);

// Host (platform/3ds/recomp_api_3ds.cpp, patches/syms.ld): the group id for a
// projection of this kind (TOOIE_PROJ_PERSP or TOOIE_PROJ_ORTHO) loaded now.
u32 tooie_projection_id(u32 kind);

// The group the last view-projection (D_8012D558) was loaded under, for
// func_800E4640's reloads of it.
static u32 viewproj_id = TOOIE_PROJ_ID(TOOIE_PHASE_SCENE, TOOIE_PROJ_PERSP);

// A projection's group: interpolated whole (RT64's cameras look better
// without decomposition), matched by id, widened to the screen.
static void projection_group(Gfx** gfx, u32 id) {
    gEXMatrixGroup((*gfx)++, id, G_EX_INTERPOLATE_SIMPLE, G_EX_NOPUSH, G_MTX_PROJECTION,
        G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE,
        G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_SKIP,
        G_EX_COMPONENT_INTERPOLATE, G_EX_ORDER_LINEAR, G_EX_EDIT_NONE, G_EX_ASPECT_AUTO,
        G_EX_COMPONENT_SKIP, G_EX_COMPONENT_AUTO);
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
    projection_group(&cur_gfx, tooie_projection_id(TOOIE_PROJ_ORTHO));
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
    gSPPerspNormalize(arg0->unk0++, persp_norm);

    func_800E443C(&proj, translation, func_800CA6E8(D_8012D500));
    if (func_80018BC4()) {
        func_800E443C(&proj, translation, 2.0f * func_800CA6E8(D_8012D500));
    }

    mlMtxApply(arg0->unk4);
    // @recomp The group first, remembered for the reloads.
    viewproj_id = tooie_projection_id(TOOIE_PROJ_PERSP);
    projection_group(&arg0->unk0, viewproj_id);
    gSPMatrix(arg0->unk0++, OS_K0_TO_PHYSICAL(arg0->unk4++), G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
    D_8012D558 = arg0->unk4 - 1;

    guMtxIdent(arg0->unk4);
    gSPMatrix(arg0->unk0++, OS_K0_TO_PHYSICAL(arg0->unk4++), G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
}

// @recomp Reloads the last view-projection under the group it was built with.
RECOMP_PATCH void func_800E4640(Gfx** gfx) {
    if (D_8012D508 != 0) {
        gSPDisplayList((*gfx)++, 0x08000000);
        return;
    }
    projection_group(gfx, viewproj_id);
    gSPMatrix((*gfx)++, OS_K0_TO_PHYSICAL(D_8012D558), G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
}
