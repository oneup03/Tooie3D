// The frame's display lists, in the patches' RAM and larger than the game's.
//
// Tooie builds each frame into one of two display lists on its heap that it
// never checks the end of: 0x76C0 bytes each (func_8001A3A0), or in
// multiplayer 0x7000 bytes a player (40000 on map 0x189; func_8001A578,
// which the frame takes instead while they exist). The port's extended
// commands (the interpolation and stereo groups, the 3DS markers) make a
// frame's list longer than the N64's: Spiral Mountain's reached 12.3 KB of
// the 30.4 KB in Azahar, and a busy scene, or four players, could run past
// the end into the heap. The frame is drawn into these lists instead; the
// game's own stay allocated as on the N64, so its heap (and what the defrag
// moves) is unchanged. The end is checked once the frame is built
// (frame_draw.c): past it the patches' RAM is overwritten, and the game stops
// with a message rather than runs on.
#include "patches.h"

// Eight times the game's single-player lists, twice four players'.
#define FRAME_LIST_BYTES 0x3C000
#define FRAME_LIST_COMMANDS (FRAME_LIST_BYTES / sizeof(Gfx))

static Gfx frame_lists[2][FRAME_LIST_COMMANDS] __attribute__((aligned(16)));

// The frame's buffers (D_80127658, frame_draw.c's FrameGfx).
typedef struct {
    Gfx* gfx;
    Mtx* mtx;
    Vtx* vtx;
} FrameBuffers;

extern s16 D_8007BEDA;      // which of the two buffers the frame has (flips each frame)
extern Mtx* D_8007BCD8[2];  // the matrices (func_8001A3A0)
extern Vtx* D_8007BCE0[2];  // the vertices (func_8001A3A0)
extern Mtx* D_8007BCF0[2];  // multiplayer's matrices, while they exist (func_8001A578)

void recomp_error(const char* message);

// @recomp The next frame's buffers: the other of the two, as the game's
// (asm/nonmatchings/core1/1E31B40/func_8001A4B8.s), but its list one of ours
// in place of D_8007BCD0's (or multiplayer's D_8007BCE8's).
RECOMP_PATCH void func_8001A4B8(FrameBuffers* frame) {
    s16 i = 1 - D_8007BEDA;
    D_8007BEDA = i;
    frame->gfx = frame_lists[i];
    frame->mtx = D_8007BCF0[0] != NULL ? D_8007BCF0[i] : D_8007BCD8[i];
    frame->vtx = D_8007BCE0[i];
}

// The frame's list, built (frame_draw.c, after func_800E7EF4): within its
// buffer, or the game stops.
void tooie_frame_list_check(Gfx* end) {
    Gfx* start = frame_lists[D_8007BEDA];
    if (end >= start && end > start + FRAME_LIST_COMMANDS) {
        recomp_error("The frame's display list ran past its buffer (patches/frame_lists.c).");
    }
}
