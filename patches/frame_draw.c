// The frame's draw functions, as C, with what they are drawing recorded for
// the projections' groups (frame_state.h). Neither is decompiled: the C is
// the asm's (lib/bt-decomp asm/nonmatchings/core2/1E80A70/func_800A73F4.s,
// 1EC3810/func_800E9F20.s). Both were checked in the decomp's own build:
// func_800E9F20's object code is identical; func_800A73F4's differs only in
// its stack frame and in reading the graphics buffers' pointers through
// their address rather than a register. func_800E9F20 is Scurvy Dog's
// (tools/baseline/guest/camera-candidate/camera_emitters.c).
#include "patches.h"
#include "options.h"
#include "rt64_extended_gbi.h"
#include "rt64_3ds_gbi.h"
#include "frame_state.h"
#include "widescreen.h"
#include "../include/tooie_projection_ids.h"

u32 tooie_frame_phase = TOOIE_PHASE_OUTSIDE;
u32 tooie_sky_depth = 0;
u32 tooie_frame_epoch = 0;

// The graphics buffers' heads (D_80127658): display list, matrices, vertices.
typedef struct {
    Gfx* gfx;
    Mtx* mtx;
    Vtx* vtx;
} FrameGfx;

extern FrameGfx D_80127658;
extern s16 D_80127632;
extern s16 D_80132DCC;
extern s32 D_80127EF4;

void func_800A8670(void);
void func_800A9378(void);
void func_800F5184(void);
void func_800A8BA8(FrameGfx*, s32);
s32 func_800A8BD4(FrameGfx*, s32, s32);
s32 func_800A89F8(void);
void func_800E9F20(s32, s32);
void func_800A8CCC(FrameGfx*, s32);
void func_800A9AA4(FrameGfx*);
s32 func_800EA358(void);
void func_800EB51C(s32, FrameGfx*);
void func_800C0984(FrameGfx*);
void func_800C9358(FrameGfx*, s32);
void func_800C0130(FrameGfx*);
void func_800FA508(FrameGfx*);
void func_800B7448(FrameGfx*);
void func_800C940C(FrameGfx*, s32);
void func_800E7EF4(FrameGfx*);
void func_800F51A8(void);
void func_800D36A8(void);
void func_800FFC90(void);
void func_800A89BC(s32);
s32 func_80015184(void);    // the VI manager's frame divisor (D_8007913C)
s32 func_800C9510(void);    // a wipe (the gctransitionDll overlay) still running: the map change waits
void tooie_frame_list_check(Gfx* end);   // frame_lists.c
void tooie_distance_fog(Gfx** gfx);      // distance.c
void tooie_analog_camera_frame(void);     // analog_camera.c
void tooie_aim_controls_frame(void);      // aim_controls.c

// @recomp Builds the frame: each part's phase recorded before its call.
RECOMP_PATCH void func_800A73F4(s32 arg0, s32 arg1) {
    FrameGfx* frame = &D_80127658;
    Mtx* mtx_start = frame->mtx;
    Vtx* vtx_start = frame->vtx;

    // @recomp The C-Stick's C buttons for the frame's update just run
    // (analog_camera.c).
    tooie_analog_camera_frame();
    tooie_aim_controls_frame();
    // @recomp A new frame, and its 3D scene.
    tooie_frame_epoch++;
    tooie_frame_phase = TOOIE_PHASE_SCENE;
    tooie_sky_depth = 0;
    tooie_model_frame_begin();
    // @recomp The views' widening for this frame, before func_800A8670 sets
    // the views up (func_800C54F0: their cameras' aspects).
    tooie_widening_frame();

    func_800A8670();
    func_800A9378();
    func_800F5184();
    func_800A8BA8(frame, arg1);
    // @recomp After the list's head: RT64's extended commands on, and the
    // game's rate (60 over its VI divisor: 30, or 20 in some scenes, as low
    // as 4 in a demo's lag frames), from which frame interpolation draws
    // its in-betweens.
    gEXEnable(frame->gfx++);
    {
        s32 divisor = func_80015184();
        gEXSetRefreshRate(frame->gfx++, divisor >= 1 && divisor <= 15 ? 60 / divisor : 30);
    }
    // @recomp The level cut-off's fog (distance.c).
    tooie_distance_fog(&frame->gfx);
    while (func_800A8BD4(frame, -1, arg1)) {
        func_800E9F20(func_800A89F8(), arg1);
    }
    func_800A8CCC(frame, arg1);
    if (D_80127632 == 5) {
        func_800A9AA4(frame);
    }
    if (func_800EA358()) {
        func_800EB51C(3, frame);
    }
    tooie_frame_phase = TOOIE_PHASE_C0984;
    func_800C0984(frame);
    tooie_frame_phase = TOOIE_PHASE_C9358;
    func_800C9358(frame, arg1);
    tooie_frame_phase = TOOIE_PHASE_C0130;
    func_800C0130(frame);
    tooie_frame_phase = TOOIE_PHASE_EB51C_4;
    if (func_800EA358()) {
        func_800EB51C(4, frame);
    }
    tooie_frame_phase = TOOIE_PHASE_FA508;
    func_800FA508(frame);
    tooie_frame_phase = TOOIE_PHASE_B7448;
    func_800B7448(frame);
    tooie_frame_phase = TOOIE_PHASE_C940C;
    func_800C940C(frame, arg1);
    // @recomp A frame the N64 never shows. With a map change asked for and
    // no wipe holding it back any more (a wipe's time moves on as this frame
    // draws it, so this is asked here, at the end), the next tick
    // (func_800A7D84) changes the map, and func_800A76F4 then has the swap
    // that would show this frame skipped (func_80015768): the screen keeps
    // the frame before through the load.
    if (TOOIE_MAP_CHANGE_PENDING != 0 && !func_800C9510()) {
        gEX3DSFrameNotShown(frame->gfx++);
    }
    tooie_frame_phase = TOOIE_PHASE_LIST_END;
    func_800E7EF4(frame);
    tooie_frame_phase = TOOIE_PHASE_OUTSIDE;
    // @recomp The list within its buffer (frame_lists.c).
    tooie_frame_list_check(frame->gfx);

    osWritebackDCache(mtx_start, (frame->mtx - mtx_start) * sizeof(Mtx));
    osWritebackDCache(vtx_start, (frame->vtx - vtx_start) * sizeof(Vtx));
    func_800F51A8();
    func_800D36A8();
    func_800FFC90();
    func_800A89BC(0);
}

void* func_800A7180(void);
void func_800BE9B0(void);
void func_800BFD6C(void*, s32);
void func_800E44FC(void*);
void func_800D2A44(void*);
void func_800BC8F8(void*);
void func_800BE9E4(void*);
void func_800BD594(void*);
void func_800F5008(void*);
void func_800B525C(void*);
s32 func_800BF3E4(void);
void func_800BEA24(void*);
void func_800B7BB0(void);
void func_800F50D0(void*);
void func_800B52EC(void*);
void func_800BC948(void*);
void _sufade_entrypoint_1(void*);
void func_800A8EF0(void*, s32);
void func_800F51CC(void);

// @recomp A viewport's scene: the sky's draw marked, so the projection it
// loads is the sky's.
RECOMP_PATCH void func_800E9F20(s32 arg0, s32 arg1) {
    void* gfx = func_800A7180();
    if (D_80132DCC == 0) {
        func_800E44FC(gfx);
        return;
    }
    func_800BE9B0();
    tooie_sky_depth++;
    func_800BFD6C(gfx, arg0);
    tooie_sky_depth--;
    func_800E44FC(gfx);
    func_800D2A44(gfx);
    func_800BC8F8(gfx);
    func_800BE9E4(gfx);
    func_800BD594(gfx);
    func_800EB51C(1, gfx);
    func_800EB51C(5, gfx);
    func_800F5008(gfx);
    func_800EB51C(0, gfx);
    func_800B525C(gfx);
    if (func_800BF3E4()) {
        func_800BEA24(gfx);
    }
    func_800B7BB0();
    func_800F50D0(gfx);
    func_800EB51C(2, gfx);
    func_800B52EC(gfx);
    func_800BC948(gfx);
    func_800EB51C(6, gfx);
    if (D_80127EF4) {
        _sufade_entrypoint_1(gfx);
    }
    func_800A8EF0(gfx, arg0);
    func_800F51CC();
}
