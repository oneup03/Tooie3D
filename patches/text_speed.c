// Dialogue text speed, the Game page's Text speed row. After ReTooie's
// dialogue_speed.cpp, the hook only marking its place (banjotooie.us.toml)
// and this deciding.
#include "patches.h"
#include "options.h"

static f32 f32_of(u32 bits) {
    union { u32 u; f32 f; } v;
    v.u = bits;
    return v.f;
}

// ---- dialogue: a text box (the zoombox overlay) in its printing state adds
// the frame time to its print timer (+0x1D4) and prints a letter for every
// interval the timer holds, punctuation's pauses taken off it too. Hooked in
// gczoombox_entrypoint_4 just after that addition, with the box and the
// frame time: adding more speeds both the letters and the pauses up; a
// page at once fills the timer (the next page starts it again from 0).

#define TEXT_TIMER 0x1D4
#define TEXT_AT_ONCE 1000.0f

void tooie_text_timer_advanced(u32 box, u32 frame_time_bits) {
    f32 dt = f32_of(frame_time_bits);
    volatile f32* timer = (volatile f32*)(box + TEXT_TIMER);
    switch (tooie_option(TOOIE_OPT_TEXT_SPEED)) {
        case 1: *timer += dt; break;
        case 2: *timer += 3.0f * dt; break;
        case 3: *timer += TEXT_AT_ONCE; break;
        default: break;
    }
}
