// The 3DS's 5:3 screen (widescreen.c).
#ifndef TOOIE_WIDESCREEN_H
#define TOOIE_WIDESCREEN_H

#include <ultra64.h>
#include "gfx.h"

// Narrows a camera's projection back to 4:3 when its aspect was widened for
// culling (call after func_800CB124 builds it).
void tooie_unwiden_projection(f32 aspect, f32 projection[4][4]);

#endif
