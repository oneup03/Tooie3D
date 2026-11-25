// Aiming beyond first person's look (analog_camera.c's func_808002A4_bafpctrl):
// the Egg Aim cursor, which C-Up's first person uses once Egg Aim is learned
// (on the ground, flying and swimming alike) and the rides and minigames
// that hold the camera still (the Saucer of Peril, the Code Chamber); and
// the Breegull Blaster. The Controls page's Gyro aim row turns each by the
// console's turn (tooie_gyro), following the console whatever Invert says.
// Left alone while an attract demo plays.
#include "patches.h"
#include "common.h"
#include "overlays/bs/state.h"
#include "options.h"
#include "aim_controls.h"

extern u8 D_80127760;       // an attract demo playing (func_800A9CAC; game_tick.c)

extern s32 baflag_isTrue(PlayerState*, s32);
extern f32 bastick_getX(PlayerState*);
extern f32 bastick_getY(PlayerState*);
extern f32 func_800D8FF8(void);                           // the frame's time
extern void* func_800A4CA8(PlayerState*);                 // the player's first-person camera
extern void _ncba1p_entrypoint_8(void* cam, f32 rot[3]);  // its rotation (pitch, yaw, roll)
extern void _ncba1p_entrypoint_7(void* cam, f32 rot[3]);
extern f32 _bsdronelook_entrypoint_2(f32 pitch);          // the pitch's limits
extern f32 _bafpctrl_entrypoint_3(PlayerState*);          // first person's aim speed
extern s32 _bafpctrl_entrypoint_1(PlayerState*);          // the camera held still (first person's flag 1)
extern s32 func_800A4C68(PlayerState*);                   // the player's view
extern u8* func_800A8984(s32 view);                       // its camera (+0xF4: 1 / tan(fovy / 2))

static f32 clamp1(f32 v) {
    return v > 1.0f ? 1.0f : v < -1.0f ? -1.0f : v;
}

// ---- the Egg Aim cursor

extern void _baeggcursor_entrypoint_3(PlayerState*, f32* x, f32* y);   // the cursor's position
extern void _baeggcursor_entrypoint_10(PlayerState*, f32 x, f32 y);
extern f32 func_80800008_baeggaim(f32 at, f32 target, f32 max_step);   // eased towards the target

// The cursor's range in the game's 304x228 frame: the stick's reach
// around the centre (152, 114).
#define CURSOR_X0 38.0f
#define CURSOR_X1 266.0f
#define CURSOR_Y0 28.5f
#define CURSOR_Y1 199.5f
#define CURSOR_CX 152.0f
#define CURSOR_CY 114.0f

// The cursor's offset from the centre while it is shown (its states 2, and
// 5 for a moment after each shot: baeggcursor_entrypoint_8), kept from frame
// to frame: where the stick and the gyro left it. Back to the centre when it
// comes or goes.
static f32 cursor_at[2];

// Where the view follows the player, steering brings the cursor back to the
// middle, the further the stick is pushed the sooner: the share of its
// offset a full push takes off in a second.
#define CURSOR_RECENTRE 6.0f

// Pixels of the cursor per degree of the view: 114 from the centre to the
// frame's top is tan(fovy / 2) (304 / 228 is 4:3 both ways), through the
// player's camera, zoomed or not.
static f32 cursor_px_per_degree(PlayerState* self) {
    u8* camera = func_800A8984(func_800A4C68(self));
    f32 f = camera != NULL ? *(f32*)(camera + 0xF4) : 0.0f;
    if (!(f > 0.1f && f < 100.0f)) {
        f = 2.7475f;            // the game's 40 degrees
    }
    return 114.0f * f * (3.14159265f / 180.0f);
}

// The aim's stick, -1..1, x right and y up: the Circle Pad, or the C-Stick
// where it is pushed, inverted as the Invert 1st-person aim row says (the
// game's look takes y off the pitch: up looks down unless inverted).
static void aim_sticks(PlayerState* self, f32* x, f32* y) {
    s32 invert = tooie_option(TOOIE_OPT_INVERT_AIM);
    f32 sx, sy;
    *x = bastick_getX(self);
    *y = bastick_getY(self);
    if (tooie_aim_stick(&sx, &sy)) {
        if (sx != 0.0f) {
            *x = sx;
        }
        if (sy != 0.0f) {
            *y = sy;
        }
    }
    if (invert & 1) {
        *x = -*x;
    }
    if (invert & 2) {
        *y = -*y;
    }
}

// Turns the camera where Egg Aim's view is free (on the ground): the
// sticks at first person's look speed (aim_sticks), and the gyro. No pitch
// with flag 0x3A (Pot o' Gold), as the game's edge turn.
static void cursor_camera(PlayerState* self, f32 x, f32 y, f32 right, f32 up) {
    f32 rot[3];
    f32 speed;
    void* cam;

    if (x == 0.0f && y == 0.0f && right == 0.0f && up == 0.0f) {
        return;
    }
    speed = _bafpctrl_entrypoint_3(self) * 90.0f * func_800D8FF8();
    cam = func_800A4CA8(self);
    _ncba1p_entrypoint_8(cam, rot);
    rot[1] = rot[1] - x * speed - right;
    if (!baflag_isTrue(self, 0x3A)) {
        rot[0] = _bsdronelook_entrypoint_2(rot[0] - y * speed + TOOIE_PITCH_UP * up);
    }
    rot[2] = 0.0f;
    _ncba1p_entrypoint_7(cam, rot);
}

// @recomp The Egg Aim cursor. The game's puts it where the Circle Pad is
// pushed, springing back to the middle as it is let go (and turns the
// camera at the frame's edges, func_80800264_baeggaim). Here, for the
// player in control:
// - where the view is free (on the ground: Banjo and Kazooie, Kazooie
//   alone, the bee, the washing machine), the cursor stays in the middle
//   and the sticks and the gyro turn the view, as first person's look does
//   (Pot o' Gold, with no pitch: up and down move the cursor);
// - where the camera is held still (flag 0x2E: the Code Chamber, the Saucer
//   of Peril), the sticks move the cursor at the look's speed and it stays
//   where they leave it;
// - where the view follows the player (first person's flag 1: flying,
//   swimming, the submarine, the bee flying, Balloon Burst), whose stick
//   steers, the gyro moves the cursor and steering brings it back to the
//   middle (CURSOR_RECENTRE);
// and in the last two the gyro moves the cursor as far on the frame as the
// console turned the view. A shot leaves the cursor where it is.
// A demo's, or another player's: the asm's
// (asm/nonmatchings/overlays/ba/egg/aim/func_808000B4_baeggaim.s).
RECOMP_PATCH void func_808000B4_baeggaim(PlayerState* self, f32 pos[2]) {
    s32 state = *(u8*)(*(u8**)((u8*)self + 0x68) + 0x9);   // 2 shown, 5 just fired (3 coming, 4 going)
    s32 shown = state == 2 || state == 5;
    f32 x = 0.0f, y = 0.0f, right = 0.0f, up = 0.0f;
    f32 tx, ty, k, rate;
    s32 still, free;

    _baeggcursor_entrypoint_3(self, &pos[0], &pos[1]);
    if (D_80127760 != 0 || !tooie_aim_player(self)) {
        tx = bastick_getX(self) * 114.0f + 114.0f + 38.0f;
        ty = bastick_getY(self) * 85.5f + 85.5f + 28.5f;
        pos[0] = func_80800008_baeggaim(pos[0], tx, 7.4f);
        pos[1] = func_80800008_baeggaim(pos[1], ty, 5.5f);
        _baeggcursor_entrypoint_10(self, pos[0], pos[1]);
        return;
    }
    tooie_gyro(&right, &up);
    still = baflag_isTrue(self, 0x2E);
    free = !still && !_bafpctrl_entrypoint_1(self);
    if (free || still) {
        aim_sticks(self, &x, &y);
    }
    if (!shown) {
        cursor_at[0] = cursor_at[1] = 0.0f;
    }
    k = cursor_px_per_degree(self);
    rate = _bafpctrl_entrypoint_3(self) * 90.0f * func_800D8FF8() * k;   // px this frame at a full push
    if (free) {
        cursor_camera(self, x, y, right, up);
        cursor_at[0] = 0.0f;
        if (!baflag_isTrue(self, 0x3A)) {
            cursor_at[1] = 0.0f;
        }
        else if (shown) {
            cursor_at[1] += y * rate - up * k;
        }
    }
    else if (shown) {
        if (still) {
            cursor_at[0] += x * rate;
            cursor_at[1] += y * rate;   // the look's way: up moves it down unless inverted
        }
        else {
            f32 sx = bastick_getX(self), sy = bastick_getY(self);
            f32 push = (sx < 0.0f ? -sx : sx) > (sy < 0.0f ? -sy : sy) ? (sx < 0.0f ? -sx : sx) : (sy < 0.0f ? -sy : sy);
            f32 keep = 1.0f - push * CURSOR_RECENTRE * func_800D8FF8();
            keep = keep < 0.0f ? 0.0f : keep > 1.0f ? 1.0f : keep;
            cursor_at[0] *= keep;
            cursor_at[1] *= keep;
        }
        cursor_at[0] += right * k;
        cursor_at[1] -= up * k;
    }
    if (cursor_at[0] < CURSOR_X0 - CURSOR_CX) cursor_at[0] = CURSOR_X0 - CURSOR_CX;
    if (cursor_at[0] > CURSOR_X1 - CURSOR_CX) cursor_at[0] = CURSOR_X1 - CURSOR_CX;
    if (cursor_at[1] < CURSOR_Y0 - CURSOR_CY) cursor_at[1] = CURSOR_Y0 - CURSOR_CY;
    if (cursor_at[1] > CURSOR_Y1 - CURSOR_CY) cursor_at[1] = CURSOR_Y1 - CURSOR_CY;
    tx = CURSOR_CX + cursor_at[0];
    ty = CURSOR_CY + cursor_at[1];
    if (shown) {
        // Where the sticks and the gyro put it, at once.
        pos[0] = tx;
        pos[1] = ty;
    }
    else {
        pos[0] = func_80800008_baeggaim(pos[0], tx, 7.4f);
        pos[1] = func_80800008_baeggaim(pos[1], ty, 5.5f);
    }
    _baeggcursor_entrypoint_10(self, pos[0], pos[1]);
}

// ---- the Breegull Blaster

extern void func_80804488_bsfirstp(PlayerState*, s32 minus, s32 plus, f32* ramp);   // two buttons as -1..1
extern void func_808045FC_bsfirstp(void* channel, f32 value);                       // an input channel's value
extern s32 func_800A3274(PlayerState*);       // the player's form (9: the Breegull Blaster)
extern f32 yaw_get(PlayerState*);
extern void yaw_set(PlayerState*, f32);
extern void yaw_setIdeal(PlayerState*, f32);
extern f32 func_800136E4(f32 degrees);        // into 0..360

// The Breegull Blaster's state memory (player + 0x188; bsfirstp): its
// inputs' channels, which everything after reads (the turn, the walk, the
// strafe, the pitch, the crosshair, the auto-levelling).
#define BB_AUTO_LEVEL 0x10      // s32: pitch eases back while walking with none asked
#define BB_C_SIDE 0x11C         // f32: C-Left -1 .. C-Right +1, ramped
#define BB_C_VERT 0x124         // f32: C-Down -1 .. C-Up +1, ramped
#define BB_STRAFE 0x12C         // channels (0x1C bytes each)
#define BB_FORWARD 0x148
#define BB_TURN 0x164
#define BB_PITCH 0x180
#define BB_AIMING 0x118         // s32: R held, the stick moves the crosshair
#define BB_PITCH_MAX 0x1E8      // f32 limits: down to PITCH_MIN + PITCH_BASE
#define BB_PITCH_MIN 0x1EC
#define BB_PITCH_NOW 0x20C      // f32: the pitch, degrees
#define BB_PITCH_BASE 0x25C

// The Strafe controls read the pad this frame, and what the host was last
// told (an Old 3DS's buttons; tooie_aim_controls_frame).
static s32 blaster_frame = 0;
static s32 blaster_buttons = 0;

// The console's turn: Banjo's yaw (the camera's, less 180) and the pitch,
// within the game's limits. The auto-levelling would pull a tilt back.
static void blaster_gyro(PlayerState* self, u8* m) {
    f32 right, up, pitch, lo, hi;

    tooie_gyro(&right, &up);
    if (tooie_option(TOOIE_OPT_GYRO_AIM) != 0) {
        *(s32*)(m + BB_AUTO_LEVEL) = 0;
    }
    if (right != 0.0f) {
        f32 yaw = func_800136E4(yaw_get(self) - right);
        yaw_setIdeal(self, yaw);
        yaw_set(self, yaw);
    }
    if (up != 0.0f) {
        pitch = *(f32*)(m + BB_PITCH_NOW) + TOOIE_PITCH_UP * up;
        lo = *(f32*)(m + BB_PITCH_MIN) + *(f32*)(m + BB_PITCH_BASE);
        hi = *(f32*)(m + BB_PITCH_MAX);
        if (lo < hi) {
            pitch = pitch < lo ? lo : pitch > hi ? hi : pitch;
        }
        *(f32*)(m + BB_PITCH_NOW) = pitch;
    }
}

// @recomp The Breegull Blaster's pad (single player, mode 0), by the
// Controls page's Breegull Blaster row. Strafe (0): the Circle Pad walks
// and strafes, the C-Stick and the C buttons turn and look (inverted as
// first person's look), an Old 3DS's face buttons being its C buttons
// (tooie_shooter_buttons). Original (1): the game's, the stick turning and
// the C buttons strafing and looking, the C-Stick's analog in with them.
// R held (aiming the crosshair) is the game's either way. Then the gyro.
// Otherwise the asm's (asm/nonmatchings/overlays/bs/firstp/func_80804848_bsfirstp.s).
RECOMP_PATCH void func_80804848_bsfirstp(PlayerState* self, s32 mode) {
    u8* m = *(u8**)((u8*)self + 0x188);
    f32 side, vert, strafe, forward, turn, pitch;
    s32 aiming, blaster = 0;

    func_80804488_bsfirstp(self, BUTTON_C_LEFT, BUTTON_C_RIGHT, (f32*)(m + BB_C_SIDE));
    func_80804488_bsfirstp(self, BUTTON_C_DOWN, BUTTON_C_UP, (f32*)(m + BB_C_VERT));
    side = *(f32*)(m + BB_C_SIDE);
    vert = *(f32*)(m + BB_C_VERT);
    aiming = *(s32*)(m + BB_AIMING);
    if (mode == -1) {
        strafe = forward = turn = pitch = 0.0f;
    } else if (mode == 1) {
        strafe = side;
        forward = aiming ? 0.0f : vert;
        turn = bastick_getX(self);
        pitch = bastick_getY(self);
    } else if (mode == 0) {
        blaster = func_800A3274(self) == 9 && D_80127760 == 0;
        if (blaster && !aiming) {
            f32 sx, sy;
            tooie_aim_stick(&sx, &sy);
            if (tooie_option(TOOIE_OPT_BLASTER_CONTROLS) == 0) {
                s32 invert = tooie_option(TOOIE_OPT_INVERT_AIM);
                strafe = bastick_getX(self);
                forward = bastick_getY(self);
                turn = side + sx;
                pitch = vert + sy;
                if (invert & 1) {
                    turn = -turn;
                }
                if (invert & 2) {
                    pitch = -pitch;
                }
                blaster_frame = 1;
            } else {
                strafe = side + sx;
                forward = bastick_getY(self);
                turn = bastick_getX(self);
                pitch = vert + sy;
            }
            strafe = clamp1(strafe);
            turn = clamp1(turn);
            pitch = clamp1(pitch);
        } else {
            strafe = side;
            forward = aiming ? 0.0f : bastick_getY(self);
            turn = bastick_getX(self);
            pitch = aiming ? bastick_getY(self) : vert;
        }
    } else {
        return;
    }
    func_808045FC_bsfirstp(m + BB_STRAFE, strafe);
    func_808045FC_bsfirstp(m + BB_FORWARD, forward);
    func_808045FC_bsfirstp(m + BB_TURN, turn);
    func_808045FC_bsfirstp(m + BB_PITCH, pitch);
    if (mode == 0 && blaster) {
        blaster_gyro(self, m);
    }
}

// From the frame's draw (frame_draw.c), after the frame's update: the
// Strafe controls' buttons on while the Breegull Blaster read its pad this
// frame, off from the first frame it does not (the pause menu, a cutscene,
// back to Banjo).
void tooie_aim_controls_frame(void) {
    s32 on = blaster_frame;
    blaster_frame = 0;
    if (on != blaster_buttons) {
        tooie_shooter_buttons(on);
        blaster_buttons = on;
    }
}
