// The analog camera (the Controls page's Analog camera row, New 3DS: 1 Turn,
// 2 Free). Turn: the C-Stick turns the camera by as much as it is pushed, as
// Scurvy Dog's port does (src/camera_analog.cpp): the game's own turn, its
// collision test and its camera modes' rules, with the stick's share of a C
// button's 45 degrees asked each frame. Free: free_camera.c's orbit. Either
// way the C-Stick aims in first person, and its left and right press no C
// buttons (main_3ds.cpp, rt64-3ds input_set_cstick_sides); up and down still
// do (C-Up: first person), but while first person aims or the free camera
// has the stick. The stick comes through the C-Stick deadzone row (rt64-3ds
// input_get_right_stick). Left alone while an attract demo plays, which the
// real stick has no part in.
#include "patches.h"
#include "common.h"
#include "overlays/bs/state.h"
#include "options.h"
#include "aim_controls.h"

void tooie_right_stick(f32* x, f32* y);     // host (recomp_api_3ds.cpp)
void tooie_cstick_buttons(s32 on);          // host: the C-Stick presses C buttons
extern s32 tooie_free_camera_running;       // free_camera.c: it had the C-Stick this frame
void tooie_free_camera_snap(void);          // free_camera.c: R, back to the game's camera

extern u8 D_80127760;       // an attract demo playing (func_800A9CAC; game_tick.c)
extern u8 D_801247A0[];     // the camera modes' rules, 16 bytes a mode (cam +0x6C)

// The C-Stick, when the analog camera (either kind) may read it.
static s32 analog_stick(f32* x, f32* y) {
    *x = *y = 0.0f;
    if (!tooie_option(TOOIE_OPT_ANALOG_CAMERA) || D_80127760 != 0) {
        return 0;
    }
    tooie_right_stick(x, y);
    return *x != 0.0f || *y != 0.0f;
}

// First person aimed this frame from its update (func_808002A4_bafpctrl),
// or another aim from the C-Stick (tooie_aim_stick), and what the host was
// last told.
static s32 fp_aimed = 0;
static s32 cstick_quiet = 0;

// The C-Stick for an aim other than first person's look (aim_controls.c:
// the Egg Aim cursor's camera, the Breegull Blaster): the analog camera's
// stick, and as for first person its C buttons are off from the next frame.
s32 tooie_aim_stick(f32* x, f32* y) {
    if (tooie_option(TOOIE_OPT_ANALOG_CAMERA) && D_80127760 == 0) {
        fp_aimed = 1;
    }
    return analog_stick(x, y);
}

// From the frame's draw (frame_draw.c), after the frame's update: while
// first person aims, or the free camera has the stick, the C-Stick presses
// no C buttons at all (C-Up would leave first person as it aimed up; X still
// presses C-Up). From the next frame neither does (the pause menu, a
// cutscene) they are back.
void tooie_analog_camera_frame(void) {
    s32 quiet = (fp_aimed || tooie_free_camera_running) && tooie_option(TOOIE_OPT_ANALOG_CAMERA) && D_80127760 == 0;
    fp_aimed = 0;
    tooie_free_camera_running = 0;
    if (quiet != cstick_quiet) {
        tooie_cstick_buttons(!quiet);
        cstick_quiet = quiet;
    }
}

// ---- third person

extern void* func_800A4CA8(PlayerState*);          // the player's camera
extern s32 func_800A4D40(PlayerState*, s32, void*);
extern s32 func_8009CC68(PlayerState*);
extern s32 func_800F65D0(void*);
extern s32 bainput_func_80097B4C(PlayerState*);     // R: behind Banjo
extern s32 bainput_should_rotate_camera_left(PlayerState*);
extern s32 bainput_should_rotate_camera_right(PlayerState*);
extern s32 func_80110EFC(void* cam, s32 press);     // a C press: 0 left, 1 right, 2 R
extern void func_80114D98(void* cam, s32 press);    // the press noted
extern s32 func_801111D0(void* cam, f32 degrees);   // the turn (its collision test, then the tween)

// The camera's mode turns with C-Left and C-Right (func_80110EFC's test).
static s32 mode_turns(void* cam) {
    s32 mode = *(s32*)((u8*)cam + 0x6C);
    return *(s16*)(D_801247A0 + mode * 16 + 0xC) != 0;
}

// @recomp The camera's C buttons, the C-Stick's turn before C-Left and
// C-Right. Otherwise the asm's (asm/nonmatchings/core2/1E7D460/func_800A4878.s).
RECOMP_PATCH s32 func_800A4878(PlayerState* self) {
    void* cam = func_800A4CA8(self);
    u8* state = *(u8**)((u8*)self + 0x38);
    f32 x, y;

    if (state[0x5] != 0) {
        return func_80110EFC(cam, 2);
    }
    if (!func_800A4D40(self, 2, cam) || func_8009CC68(self) ||
        !func_800F65D0(*(void**)((u8*)self + 0x184)) || state[0x3B] != 0) {
        return 0;
    }
    if (bainput_func_80097B4C(self)) {
        // @recomp The free camera eases back to the game's, behind Banjo.
        tooie_free_camera_snap();
        return func_80110EFC(cam, 2);
    }
    // @recomp Turn: the C-Stick's share of C-Left's or C-Right's turn, which
    // the press notes as theirs do (func_80110E00); the other way round
    // with Invert 3rd-person camera's left/right.
    if (tooie_option(TOOIE_OPT_ANALOG_CAMERA) == 1 && analog_stick(&x, &y) && x != 0.0f && mode_turns(cam)) {
        if (tooie_option(TOOIE_OPT_INVERT_CAMERA) & 1) {
            x = -x;
        }
        func_80114D98(cam, x < 0.0f ? 0 : 1);
        return func_801111D0(cam, x * 45.0f);
    }
    // @recomp Invert 3rd-person camera's left/right turns C-Left's and
    // C-Right's the other way too (func_80110E00: press 0 turns -45 degrees,
    // 1 +45, each noting its own press), as BanjoRecomp's inverts the game's
    // camera; not in the attract demos, whose presses are the game's.
    s32 swap = (tooie_option(TOOIE_OPT_INVERT_CAMERA) & 1) && D_80127760 == 0;
    if (bainput_should_rotate_camera_left(self)) {
        return func_80110EFC(cam, swap ? 1 : 0);
    }
    if (bainput_should_rotate_camera_right(self)) {
        return func_80110EFC(cam, swap ? 0 : 1);
    }
    return 0;
}

// ---- first person

extern s32 _ncba1p_entrypoint_10(void* cam);              // the first-person camera's state (2: aiming)
extern void _ncba1p_entrypoint_8(void* cam, f32 rot[3]);  // its rotation (pitch, yaw, roll)
extern void _ncba1p_entrypoint_7(void* cam, f32 rot[3]);
extern s32 baflag_isTrue(PlayerState*, s32);
extern f32 func_800D8FF8(void);                           // the frame's time
extern f32 bafpctrl_entrypoint_3(PlayerState*);           // the aim's speed
extern f32 bastick_getX(PlayerState*);
extern f32 bastick_getY(PlayerState*);
extern f32 _bsdronelook_entrypoint_2(f32 pitch);          // the pitch's limits
extern void yaw_setIdeal(PlayerState*, f32);

// @recomp First person's aim, an axis from the C-Stick while it is pushed
// that way (Scurvy Dog's), else from the Circle Pad as ever, either inverted
// by Invert 1st-person aim (1 left/right, 2 up/down, 3 both), at the game's
// own speed and limits; then the console's turn (the Gyro aim row), which
// follows the console whatever Invert says. Otherwise the asm's
// (asm/nonmatchings/overlays/ba/fpctrl/func_808002A4_bafpctrl.s).
RECOMP_PATCH void func_808002A4_bafpctrl(PlayerState* self) {
    f32 rot[3];
    f32 dt;
    f32 speed;
    f32 sx, sy;
    f32 ax, ay;

    if (_ncba1p_entrypoint_10(func_800A4CA8(self)) != 2) {
        return;
    }
    _ncba1p_entrypoint_8(func_800A4CA8(self), rot);
    if (!baflag_isTrue(self, 0x25)) {
        dt = func_800D8FF8();
        speed = bafpctrl_entrypoint_3(self) * 90.0f;
        s32 invert = tooie_option(TOOIE_OPT_INVERT_AIM);
        sy = bastick_getY(self);
        sx = bastick_getX(self);
        if (analog_stick(&ax, &ay)) {
            if (ax != 0.0f) {
                sx = ax;
            }
            if (ay != 0.0f) {
                sy = ay;
            }
        }
        if (tooie_option(TOOIE_OPT_ANALOG_CAMERA)) {
            fp_aimed = 1;
        }
        if (invert & 1) {
            sx = -sx;
        }
        if (invert & 2) {
            sy = -sy;
        }
        rot[0] = rot[0] - sy * speed * dt;
        rot[1] = rot[1] - sx * speed * dt;
        if (D_80127760 == 0 && tooie_aim_player(self)) {
            f32 right, up;
            tooie_gyro(&right, &up);
            rot[0] = rot[0] + TOOIE_PITCH_UP * up;
            rot[1] = rot[1] - right;
        }
        rot[2] = 0.0f;
        rot[0] = _bsdronelook_entrypoint_2(rot[0]);
    }
    _ncba1p_entrypoint_7(func_800A4CA8(self), rot);
    yaw_setIdeal(self, rot[1] + 180.0f);
}
