// Aiming: first person's look (analog_camera.c), the Egg Aim cursor and the
// Breegull Blaster (aim_controls.c), and the gyro in each.
#ifndef TOOIE_AIM_CONTROLS_H
#define TOOIE_AIM_CONTROLS_H

#include <ultra64.h>

// First person's camera rotation (pitch, yaw, roll in degrees: the _ncba1p
// camera's, and the Breegull Blaster's pitch at its state memory + 0x20C):
// the sign of a look up. The game's stick looks down when pushed up
// (func_808002A4_bafpctrl takes the stick's y off the pitch), so up is
// positive. Yaw going down turns right.
#define TOOIE_PITCH_UP 1.0f

// Host (recomp_api_3ds.cpp): the degrees the console turned right and
// tilted up since the last call, times the Gyro aim row; 0 with it off.
void tooie_gyro(f32* turn_right, f32* look_up);
// Host: the Breegull Blaster's controls are on (an Old 3DS's face buttons
// turn and look; a New 3DS's are left alone).
void tooie_shooter_buttons(s32 on);

// analog_camera.c: the C-Stick for an aim, -1..1 (0 with the analog camera
// off or in a demo); its C buttons are off from the next frame.
s32 tooie_aim_stick(f32* x, f32* y);

// aim_controls.c: once a frame, after the frame's update (frame_draw.c).
void tooie_aim_controls_frame(void);

// The player the console controls (the character in control after a
// split-up, D_801354DC; free_camera.c): first person runs once per player,
// and only that one aims by the gyro.
extern u32 D_80135490[8];
extern u32 D_801354DC;
static inline s32 tooie_aim_player(void* self) {
    u32 i = D_801354DC;
    return i < 8 && D_80135490[i] == (u32)self;
}

#endif
