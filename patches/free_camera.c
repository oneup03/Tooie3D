// The free camera (the Controls page's Analog camera row on Free): the
// C-Stick orbits the camera about Banjo (split up, about whichever of Banjo
// and Kazooie is played), left and right, and tilts it, up and down, as
// Banjo Re-Tooie's free camera does (Locme/Banjo-ReTooie,
// src/gameplay/free_camera.cpp, GPL-3.0; its host C++ as C here, without its
// mouse, gyro, photo mode, water camera and distance button). Once the stick
// has been used the camera's yaw, height and aim are held in the world (kept
// through a cutscene, talking or a fixed camera, which have the camera
// meanwhile) until first person, a map change, or R, which asks for the
// game's camera behind Banjo (held: bainput_func_80097B4C), the free camera
// easing back to it. Walking follows the turned
// camera: the game reads the viewport camera's yaw for the stick.
//
// Where: func_8010FC38 steps a viewport's camera controller (+0x00 the
// viewport camera, +0x04 the dynamic camera, +0x16 its mode, 2 the dynamic
// camera; +0x18 and +0x19 updating). Its mode's update places the viewport
// camera (position +0x00, pitch/yaw/roll in degrees +0x18); then the
// position and rotation are read back, the shake added (func_800E1A58) and
// the matrices built. The free camera turns the placed camera's offset from
// Banjo about Banjo in between, so the game's own camera logic (the dynamic
// camera's own position +0x74 and rotation +0x80) goes on underneath and only
// the picture moves.
//
// Whose: each player has a camera controller of their own (D_80127728, made
// by func_800A907C; +0x1C the player, which the dynamic camera keeps at +0x68
// and follows: func_801107B0, func_800F5A00, the player's +0xE4), and
// func_800A8E9C steps them all. After a split-up Banjo's and Kazooie's both
// run, and the view shows the camera of the character in control:
// func_800F8128 sets D_801354DC and the view's camera together
// (func_800A91A8). The free camera is that controller's alone, about that
// character; the others are the game's. A switch lets the hold go, as the
// game carries the camera over to the other character (func_801100E4).
#include "patches.h"
#include "options.h"

void tooie_right_stick(f32* x, f32* y);     // host (recomp_api_3ds.cpp)

extern u8 D_80127760;       // an attract demo playing (game_tick.c)
extern u32 D_80135490[8];   // the players' PlayerStates
extern u32 D_801354DC;      // the character in control, an index into them (func_800F54E4)
extern f32 func_800D8FF8(void);             // the frame's time, seconds
// The camera's swept line test, as the game's camera uses it
// (func_80113640): moves `to` back to where it first hits.
extern s32 func_800FAB50(f32 from[3], f32 to[3], f32 normal[3], s32 flags, f32 radius);

#define SWEEP_FLAGS 0x820020
#define SWEEP_RADIUS 45.0f
#define HOVER_RADIUS 12.0f          // the thin test: Banjo still in sight past a small object
#define PIVOT_HEIGHT 60.0f          // the orbit's centre above Banjo's feet
#define YAW_SPEED 150.0f            // degrees a second at full tilt
#define PITCH_RATIO 0.5f
#define MIN_ELEVATION -20.0f        // the camera's height above the centre, degrees
#define MAX_ELEVATION 70.0f
#define MIN_AIM -5.0f               // how far above the centre it looks (view pitch plus elevation)
#define MAX_AIM 20.0f
#define LOOK_MIN_ELEVATION -30.0f   // look-up tilt: the lowest eye, then the view tips up
#define LOOK_MAX_PITCH 80.0f
#define FLOOR_PROBE_UP 40.0f
#define FLOOR_PROBE_DOWN 60.0f
#define PIVOT_RATE 8.0f             // the centre's height following Banjo's, a second
#define PIVOT_SNAP 300.0f           // a jump this big is a warp: the height snaps
#define MIN_ZOOM 0.25f              // past the tilt's limits: times the game's distance
#define MAX_ZOOM 1.6f
#define ZOOM_RATE (1.0f / 40.0f)
#define EASE_RATE 2.0f              // back to the game's camera (R), a second
#define EASE_DONE 1.0f
#define WALL_IN_RATE 18.0f          // the pull-in at a wall, and back out
#define WALL_OUT_RATE 3.0f
#define WALL_LAG (0.75f * SWEEP_RADIUS)
#define FADE_FAR 110.0f             // Banjo whole this far from the camera, gone this close
#define FADE_NEAR 45.0f

#define PI 3.14159265358979f
#define DEG (PI / 180.0f)

// ---- small float maths (the patches have no libm)

static f32 fc_floor(f32 x) {
    s32 i = (s32)x;
    return (f32)i > x ? (f32)(i - 1) : (f32)i;
}

static f32 fc_abs(f32 x) {
    return x < 0.0f ? -x : x;
}

static f32 fc_clamp(f32 v, f32 lo, f32 hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

static f32 fc_sqrt(f32 x) {
    return x > 0.0f ? __builtin_sqrtf(x) : 0.0f;
}

static f32 wrap_degrees(f32 a) {
    a -= 360.0f * fc_floor(a / 360.0f);
    return a >= 360.0f ? a - 360.0f : a < 0.0f ? a + 360.0f : a;
}

static f32 signed_degrees(f32 a) {
    return a > 180.0f ? a - 360.0f : a;
}

static f32 angle_delta(f32 to, f32 from) {
    f32 d = wrap_degrees(to - from);
    return d > 180.0f ? d - 360.0f : d;
}

static f32 fc_sin(f32 x) {
    f32 x2;
    x -= 2.0f * PI * fc_floor((x + PI) / (2.0f * PI));
    if (x > 0.5f * PI) {
        x = PI - x;
    }
    else if (x < -0.5f * PI) {
        x = -PI - x;
    }
    x2 = x * x;
    return x * (1.0f - x2 / 6.0f * (1.0f - x2 / 20.0f * (1.0f - x2 / 42.0f * (1.0f - x2 / 72.0f))));
}

static f32 fc_cos(f32 x) {
    return fc_sin(x + 0.5f * PI);
}

// |z| <= 1, within 1e-5.
static f32 fc_atan(f32 z) {
    f32 z2 = z * z;
    return z * (0.9998660f + z2 * (-0.3302995f + z2 * (0.1801410f + z2 * (-0.0851330f + z2 * 0.0208351f))));
}

static f32 fc_atan2(f32 y, f32 x) {
    f32 a;
    if (x == 0.0f && y == 0.0f) {
        return 0.0f;
    }
    if (fc_abs(x) >= fc_abs(y)) {
        a = fc_atan(y / x);
        if (x < 0.0f) {
            a += y >= 0.0f ? PI : -PI;
        }
    }
    else {
        a = 0.5f * PI - fc_atan(x / y);
        if (y < 0.0f) {
            a -= PI;
        }
    }
    return a;
}

// 1 - e^(-rate * dt): the share of the way an ease at `rate` a second covers.
static f32 ease(f32 rate, f32 dt) {
    f32 x = rate * dt;
    f32 y, e;
    if (x <= 0.0f) {
        return 0.0f;
    }
    if (x > 10.0f) {
        return 1.0f;
    }
    y = x / 16.0f;
    e = 1.0f + y * (1.0f + y / 2.0f * (1.0f + y / 3.0f * (1.0f + y / 4.0f)));
    e *= e; e *= e; e *= e; e *= e;
    return 1.0f - 1.0f / e;
}

static s32 valid_ptr(const void* p) {
    return (u32)p >= 0x80000000u && (u32)p < 0x81000000u;
}

// ---- the free camera

static struct {
    s32 active;         // the stick has been used: the camera is held
    f32 yaw;            // held yaw, degrees
    f32 elevation;      // held height above the centre, degrees
    f32 aim;            // view pitch plus elevation
    f32 zoom;           // times the game's distance
    s32 snap;           // R: easing back to the game's camera
    f32 pivot_y;        // the centre's height, eased towards Banjo's
    f32 pivot_target;
    s32 has_pivot;
    f32 look;           // look-up tilt: degrees the view is raised past the lowest eye
    f32 wall;           // the camera's distance as a share of the wanted one
    u16 map;
    s32 player;         // whose camera: the index into D_80135490
} fc = { 0, 0.0f, 0.0f, 0.0f, 1.0f, 0, 0.0f, 0.0f, 0, 0.0f, 1.0f, 0xFFFF, -1 };

// That player's draw alpha, times this (func_80092258), as the camera comes
// close.
static f32 player_fade = 1.0f;
// The free camera has the C-Stick this frame (analog_camera.c: its C
// buttons are kept from the game then).
s32 tooie_free_camera_running = 0;

// R pressed with the free camera held (analog_camera.c): back to the game's.
void tooie_free_camera_snap(void) {
    if (fc.active) {
        fc.snap = 1;
    }
}

// Player states in which the game has Banjo, not the player (ReTooie's
// locked_state): none, first person's 0x98, signposts, talking, cutscenes,
// and dead. Kazooie alone has states of her own (D_80117F38): 0x93 is her
// drone (bskazstill's, the game moving her), already ReTooie's; 0x8F her rest
// (bskazstill's, bsrest's as the washer's 0x92) and 0x101 her death
// (bskazdie) are added.
static s32 locked_state(u32 s) {
    return s == 0 || s == 0x98 || s == 0x97 || s == 0x93 || s == 0x92 || s == 0x5D || s == 0x75 || s == 0x9A ||
           s == 0x41 || s == 0x8F || s == 0x101;
}

// How high the camera is above the centre, as seen from it, in degrees.
static f32 game_elevation(const f32 pos[3], const f32 target[3]) {
    f32 dx = pos[0] - target[0];
    f32 dy = pos[1] - (target[1] + PIVOT_HEIGHT);
    f32 dz = pos[2] - target[2];
    return fc_atan2(dy, fc_sqrt(dx * dx + dz * dz)) / DEG;
}

static s32 sweep(const f32 from[3], f32 to[3], f32 radius) {
    f32 a[3], b[3], normal[3] = { 0.0f, 0.0f, 0.0f };
    s32 i, hit;
    for (i = 0; i < 3; i++) {
        a[i] = from[i];
        b[i] = to[i];
    }
    hit = func_800FAB50(a, b, normal, SWEEP_FLAGS, radius);
    if (hit) {
        for (i = 0; i < 3; i++) {
            to[i] = b[i];
        }
    }
    return hit;
}

static void free_camera_step(u8* ctl) {
    u8* camera = *(u8**)(ctl + 0x00);
    u8* dynamic = *(u8**)(ctl + 0x04);
    s16 mode = *(s16*)(ctl + 0x16);
    s32 updating = ctl[0x18] != 0 || ctl[0x19] != 0;
    s32 index = *(s32*)(ctl + 0x1C);
    u8* player;
    f32* transform;
    s32 on = tooie_option(TOOIE_OPT_ANALOG_CAMERA) == 2;
    s32 invert = tooie_option(TOOIE_OPT_INVERT_CAMERA);
    s32 gameplay, paused, stick, i;
    u32 player_state = 0;
    f32 pos[3], rot[3], target[3];
    f32 sx = 0.0f, sy = 0.0f;
    f32 dt, fade = 1.0f;

    // Another character's camera, not the one shown: the game's, and the
    // hold kept. If the fade was that character's, they are whole again.
    if (index < 0 || index >= 8 || (u32)index != D_801354DC) {
        if (index == fc.player) {
            player_fade = 1.0f;
        }
        return;
    }
    // Control has moved to this character: the game's camera (carried over)
    // has it until the stick is used again.
    if (index != fc.player) {
        fc.active = 0;
        fc.snap = 0;
        fc.player = index;
        player_fade = 1.0f;
    }
    player = (u8*)D_80135490[index];
    transform = valid_ptr(player) ? *(f32**)(player + 0xE4) : NULL;

    gameplay = on && updating && mode == 2 && valid_ptr(camera) && valid_ptr(dynamic) && valid_ptr(transform);
    if (gameplay) {
        u8* block = *(u8**)(player + 0x120);
        player_state = valid_ptr(block) ? *(u32*)(block + 0x04) : 0;
    }
    paused = gameplay && (dynamic[0x71] != 0 || dynamic[0x72] != 0 || locked_state(player_state) || D_80127760 != 0);
    // First person lets the hold go: the game's camera comes back behind
    // Banjo, facing where he looked (ReTooie kept the old yaw, which faced
    // him afterwards). Other pauses keep it.
    if (!gameplay || TOOIE_CURRENT_MAP != fc.map || dynamic[0x71] != 0) {
        fc.active = 0;
        fc.map = TOOIE_CURRENT_MAP;
    }
    if (!gameplay || paused) {
        // The game's camera: Banjo whole (the held yaw kept for afterwards).
        player_fade = 1.0f;
        return;
    }
    tooie_free_camera_running = 1;

    for (i = 0; i < 3; i++) {
        pos[i] = *(f32*)(camera + 0x00 + 4 * i);
        rot[i] = *(f32*)(camera + 0x18 + 4 * i);
        target[i] = transform[i];
    }
    dt = fc_clamp(func_800D8FF8(), 0.0f, 0.1f);
    tooie_right_stick(&sx, &sy);
    if (invert & 1) {
        sx = -sx;
    }
    if (invert & 2) {
        sy = -sy;
    }
    stick = sx != 0.0f || sy != 0.0f;

    if (!fc.active && stick) {
        fc.active = 1;
        fc.yaw = rot[1];
        fc.elevation = fc_clamp(game_elevation(pos, target), MIN_ELEVATION, MAX_ELEVATION);
        fc.aim = fc_clamp(signed_degrees(rot[0]) + game_elevation(pos, target), MIN_AIM, MAX_AIM);
        fc.zoom = 1.0f;
        fc.has_pivot = 0;
        fc.look = 0.0f;
        fc.wall = 1.0f;
    }
    if (stick) {
        fc.snap = 0;
    }
    // R: towards the game's camera, which R puts behind Banjo; once they
    // meet, the game's camera has it again.
    if (fc.active && fc.snap) {
        f32 k = ease(EASE_RATE, dt);
        f32 elevation = fc_clamp(game_elevation(pos, target), MIN_ELEVATION, MAX_ELEVATION);
        f32 aim = fc_clamp(signed_degrees(rot[0]) + game_elevation(pos, target), MIN_AIM, MAX_AIM);
        fc.yaw = wrap_degrees(fc.yaw + angle_delta(rot[1], fc.yaw) * k);
        fc.elevation += (elevation - fc.elevation) * k;
        fc.aim += (aim - fc.aim) * k;
        fc.zoom += (1.0f - fc.zoom) * k;
        fc.look -= fc.look * k;
        fc.wall += (1.0f - fc.wall) * k;
        if (fc_abs(angle_delta(rot[1], fc.yaw)) < EASE_DONE && fc_abs(elevation - fc.elevation) < EASE_DONE &&
            fc_abs(aim - fc.aim) < EASE_DONE && fc_abs(1.0f - fc.zoom) < 0.01f && fc.look < EASE_DONE && fc.wall > 0.99f) {
            fc.active = 0;
        }
    }
    if (!fc.active) {
        fc.snap = 0;
        player_fade = 1.0f;
        return;
    }

    {
        f32 tilt, pivot_target, pivot[3], ox, oy, oz, turn, c, s, rx, rz, horizontal, distance;
        f32 wanted, want[3], hit[3], full, view_pitch;
        s32 blocked;

        // Right turns the view right (yaw grows to the left); up looks up,
        // so the camera drops.
        fc.yaw = wrap_degrees(fc.yaw - sx * YAW_SPEED * dt);
        tilt = -sy * YAW_SPEED * PITCH_RATIO * dt;

        // The centre's height follows Banjo's with an ease (stairs don't
        // bob the camera); a jump past PIVOT_SNAP is a warp and snaps it,
        // and a long fall trails by at most that.
        pivot_target = target[1] + PIVOT_HEIGHT;
        if (!fc.has_pivot || fc_abs(pivot_target - fc.pivot_target) > PIVOT_SNAP) {
            fc.pivot_y = pivot_target;
        }
        else {
            fc.pivot_y += (pivot_target - fc.pivot_y) * ease(PIVOT_RATE, dt);
            fc.pivot_y = fc_clamp(fc.pivot_y, pivot_target - PIVOT_SNAP, pivot_target + PIVOT_SNAP);
        }
        fc.pivot_target = pivot_target;
        fc.has_pivot = 1;
        pivot[0] = target[0];
        pivot[1] = fc.pivot_y;
        pivot[2] = target[2];

        // The game's offset from the centre, turned about the vertical to
        // the held yaw.
        ox = pos[0] - pivot[0];
        oy = pos[1] - pivot[1];
        oz = pos[2] - pivot[2];
        turn = angle_delta(fc.yaw, rot[1]) * DEG;
        c = fc_cos(turn);
        s = fc_sin(turn);
        rx = ox * c + oz * s;
        rz = -ox * s + oz * c;
        horizontal = fc_sqrt(rx * rx + rz * rz);
        distance = fc_sqrt(horizontal * horizontal + oy * oy);

        // Tilted to the held elevation. Past the lowest eye the view tips
        // up (look-up tilt); tilting back lowers it first. Past the highest
        // the camera pulls out, and a push back the other way undoes a zoom
        // before it tilts.
        if (tilt > 0.0f && fc.look > 0.0f) {
            f32 used = tilt < fc.look ? tilt : fc.look;
            fc.look -= used;
            tilt -= used;
        }
        if (tilt < 0.0f && fc.zoom > 1.0f) {
            f32 used = (1.0f - fc.zoom) / ZOOM_RATE;
            used = tilt > used ? tilt : used;
            fc.zoom += used * ZOOM_RATE;
            tilt -= used;
        }
        else if (tilt > 0.0f && fc.zoom < 1.0f) {
            f32 used = (1.0f - fc.zoom) / ZOOM_RATE;
            used = tilt < used ? tilt : used;
            fc.zoom += used * ZOOM_RATE;
            tilt -= used;
        }
        wanted = fc.elevation + tilt;
        if (wanted < LOOK_MIN_ELEVATION) {
            fc.look += LOOK_MIN_ELEVATION - wanted;
            wanted = LOOK_MIN_ELEVATION;
        }
        else if (wanted > MAX_ELEVATION) {
            fc.zoom = fc_clamp(fc.zoom + (wanted - MAX_ELEVATION) * ZOOM_RATE, MIN_ZOOM, MAX_ZOOM);
            wanted = MAX_ELEVATION;
        }
        fc.elevation = wanted;

        want[0] = pivot[0] + rx;
        want[1] = pivot[1] + oy;
        want[2] = pivot[2] + rz;
        if (horizontal > 1.0f && distance > 1.0f) {
            f32 d = distance * fc.zoom;
            f32 h = d * fc_cos(wanted * DEG);
            want[0] = pivot[0] + rx / horizontal * h;
            want[1] = pivot[1] + d * fc_sin(wanted * DEG);
            want[2] = pivot[2] + rz / horizontal * h;
        }

        // In front of any wall between Banjo and the camera (the game's
        // camera line test). A small object near the line stops the wide
        // test but not the view of Banjo: if a thin line is clear, the
        // camera hovers over it.
        for (i = 0; i < 3; i++) {
            hit[i] = want[i];
        }
        blocked = sweep(pivot, hit, SWEEP_RADIUS);
        if (blocked) {
            f32 thin[3] = { want[0], want[1], want[2] };
            if (!sweep(pivot, thin, HOVER_RADIUS)) {
                for (i = 0; i < 3; i++) {
                    hit[i] = want[i];
                }
                blocked = 0;
            }
        }
        // The pull-in eases: quick towards a wall (but never further behind
        // the hit than most of the test's radius), slow back out; Banjo
        // fades as the camera comes close to him.
        full = fc_sqrt((want[0] - pivot[0]) * (want[0] - pivot[0]) + (want[1] - pivot[1]) * (want[1] - pivot[1]) +
                       (want[2] - pivot[2]) * (want[2] - pivot[2]));
        if (full > 1.0f) {
            f32 reach = fc_sqrt((hit[0] - pivot[0]) * (hit[0] - pivot[0]) + (hit[1] - pivot[1]) * (hit[1] - pivot[1]) +
                                (hit[2] - pivot[2]) * (hit[2] - pivot[2]));
            f32 target = blocked ? fc_clamp(reach / full, 0.0f, 1.0f) : 1.0f;
            if (target < fc.wall) {
                fc.wall += (target - fc.wall) * ease(WALL_IN_RATE, dt);
                if (fc.wall > target + WALL_LAG / full) {
                    fc.wall = target + WALL_LAG / full;
                }
            }
            else {
                fc.wall += (target - fc.wall) * ease(WALL_OUT_RATE, dt);
            }
            for (i = 0; i < 3; i++) {
                want[i] = pivot[i] + (want[i] - pivot[i]) * fc.wall;
            }
            fade = fc_clamp((full * fc.wall - FADE_NEAR) / (FADE_FAR - FADE_NEAR), 0.0f, 1.0f);
        }
        else {
            for (i = 0; i < 3; i++) {
                want[i] = hit[i];
            }
            fc.wall = 1.0f;
        }

        // Off the floor: a low eye is lifted onto the floor under it (the
        // test rests its radius above the surface).
        {
            f32 from[3] = { want[0], want[1] + FLOOR_PROBE_UP, want[2] };
            f32 down[3] = { want[0], want[1] - FLOOR_PROBE_DOWN, want[2] };
            if (sweep(from, down, SWEEP_RADIUS) && down[1] > want[1]) {
                want[1] = down[1];
            }
        }

        // The look-up tilt aims the view further up without moving the eye.
        view_pitch = fc.aim - wanted;
        if (fc.look > 0.0f) {
            f32 room = LOOK_MAX_PITCH - view_pitch;
            if (room < 0.0f) {
                room = 0.0f;
            }
            if (fc.look > room) {
                fc.look = room;
            }
            view_pitch += fc.look;
        }

        *(f32*)(camera + 0x00) = want[0];
        *(f32*)(camera + 0x04) = want[1];
        *(f32*)(camera + 0x08) = want[2];
        *(f32*)(camera + 0x18) = wrap_degrees(view_pitch);
        *(f32*)(camera + 0x1C) = fc.yaw;
    }
    player_fade = fade;
}

// ---- the camera controller's step

extern void func_80110588(void* dynamic);                   // mode 2: the dynamic camera
extern void _ncfixposrot_entrypoint_6(void* fixed, void* ctl);  // mode 3: a fixed camera
extern void _ncpod_entrypoint_14(s16 id, void* ctl);        // mode 8
extern void func_800CA8B4(void* camera, f32 pos[3], f32 rot[3]);
extern void func_800E1A58(f32 pos[3], f32 rot[3]);          // the shake
extern void func_800CA628(void* camera, f32 pos[3], f32 rot[3]);
extern void func_801151C4(void*);

// @recomp A viewport's camera step, the free camera between its mode's
// update and the shake. Otherwise the asm's
// (asm/nonmatchings/core2/1EE92B0/func_8010FC38.s; mode 2's update reads no
// second argument).
RECOMP_PATCH void func_8010FC38(u8* ctl) {
    f32 pos[3];
    f32 rot[3];
    s16 mode = *(s16*)(ctl + 0x16);
    void* extra;

    if (ctl[0x18] == 0 && ctl[0x19] == 0) {
        mode = 0;
    }
    if (mode == 2) {
        func_80110588(*(void**)(ctl + 0x04));
    }
    else if (mode == 3) {
        _ncfixposrot_entrypoint_6(*(void**)(ctl + 0x08), ctl);
    }
    else if (mode == 8) {
        _ncpod_entrypoint_14(*(s16*)(ctl + 0x14), ctl);
    }
    // @recomp The free camera.
    free_camera_step(ctl);
    func_800CA8B4(*(void**)(ctl + 0x00), pos, rot);
    func_800E1A58(pos, rot);
    func_800CA628(*(void**)(ctl + 0x00), pos, rot);
    extra = *(void**)(ctl + 0x0C);
    if (extra != NULL) {
        func_801151C4(extra);
    }
}

// ---- the character's fade with the camera close

extern s32 func_8009AD78(void* self, s32);
extern s32 func_80093DF4(void* self, s32);
extern s32 func_800A89F8(void);
extern s32 func_800A4C68(void* self);
extern f32 _bainvisible_entrypoint_2(void* self, s32 own_view);

// @recomp A player's draw alpha, times the free camera's fade for the player
// it follows (+0x184 the player's index; after a split-up the other
// character stays whole). Otherwise the asm's
// (asm/nonmatchings/core2/1E6B900/func_80092258.s: its conversion truncates,
// as the FPU's rounding mode there).
RECOMP_PATCH s32 func_80092258(u8* self) {
    u8* model = *(u8**)(self + 0x50);
    f32 alpha = model[0x88] != 0 ? (f32)model[0x8C] : (f32)model[0x14];
    s32 out;
    if (func_8009AD78(self, 0xC)) {
        s32 own = 0;
        if (func_80093DF4(self, 2)) {
            s32 view = func_800A89F8();
            if (func_800A4C68(self) == view) {
                own = 1;
            }
        }
        alpha *= _bainvisible_entrypoint_2(self, own);
    }
    out = (s32)(u32)alpha & 0xFF;
    if (player_fade < 1.0f && *(s32*)(self + 0x184) == fc.player) {
        out = (s32)((f32)out * player_fade);
    }
    return out;
}
