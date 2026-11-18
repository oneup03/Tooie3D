// What the frame is drawing, for the projections' groups: set by the frame's
// draw functions (frame_draw.c), read by the projection builders
// (projection_tagging.c) and the cameras' identity (camera_identity.c).
#ifndef TOOIE_FRAME_STATE_H
#define TOOIE_FRAME_STATE_H

#include <ultra64.h>

extern u32 tooie_frame_phase;   // TOOIE_PHASE_*
extern u32 tooie_sky_depth;     // inside the sky's draw
extern u32 tooie_frame_epoch;   // counts the frames func_800A73F4 builds

// The camera's id for a projection it loads in the scene (TOOIE_PROJ_PERSP
// or TOOIE_PROJ_SKY) in viewport `view`: 1..0xFFFF, the same from frame to
// frame until the camera is cut; 0 when it has none (camera_identity.c).
u32 tooie_camera_serial(u32 camera, s32 view, u32 kind);

// The models' identity starts each frame afresh (model_identity.c).
void tooie_model_frame_begin(void);

#endif
