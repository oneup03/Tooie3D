// Dialogue text speed and level transition speed, the menu's Text speed and
// Transitions rows. After ReTooie's dialogue_speed.cpp and
// fast_transitions.cpp, the hooks only marking their places
// (banjotooie.us.toml) and these deciding.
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

// ---- transitions: a screen wipe (the gctransitionDll overlay) adds the
// frame time to its timer (+0x28) until the timer passes its length (+0xC);
// a wipe with a model also plays an animation (its controller at +0x2C,
// the length at +0xC). Only the wipes of a map change are sped up, those
// while it is asked for and the fade-in on the map it leads to, so a
// cutscene's fades keep their pace.

#define WIPE_ACTIVE 0x8
#define WIPE_TIMER 0x28
#define WIPE_LENGTH 0xC
#define WIPE_ANIM 0x2C
#define ANIM_LENGTH 0xC
#define MAP_CHANGE_TARGET (*(volatile u16*)0x80127640)     // D_80127630's map asked for

static s32 change_target = -1;      // the map of the last map change asked for
static u32 fade_in_wipe;            // the first wipe on that map: its fade-in

static s32 speed(void) {
    switch (tooie_option(TOOIE_OPT_TRANSITIONS)) {
        case 1: return 4;
        case 2: return 16;
        default: return 1;
    }
}

static s32 map_change_wipe(void) {
    if (TOOIE_MAP_CHANGE_PENDING != 0) {
        change_target = MAP_CHANGE_TARGET;
        fade_in_wipe = 0;
        return 1;
    }
    return change_target == (s32)TOOIE_CURRENT_MAP;
}

// Hooked in gctransitionDll_entrypoint_9 once the frame time is in $f0 and
// $f2 (`wipe` in $a3): the factor the hook multiplies them by.
s32 tooie_transition_frame(u32 wipe) {
    s32 k = speed();
    if (k == 1 || *(volatile u8*)(wipe + WIPE_ACTIVE) == 0 || !map_change_wipe()) {
        return 1;
    }
    if (TOOIE_MAP_CHANGE_PENDING == 0) {
        // The fade-in: only the first wipe on the new map, until it is over.
        if (fade_in_wipe == 0) {
            fade_in_wipe = wipe;
        }
        else if (fade_in_wipe != wipe) {
            change_target = -1;
            return 1;
        }
        if (*(volatile f32*)(wipe + WIPE_TIMER) >= *(volatile f32*)(wipe + WIPE_LENGTH)) {
            change_target = -1;
        }
    }
    return k;
}

// Hooked in func_808000D8_gctransitionDll after anctrl_setDuration (`wipe`
// in $s0): the wipe's animation shortened to match.
void tooie_transition_anim_length(u32 wipe) {
    s32 k = speed();
    u32 anim;
    if (k == 1 || !map_change_wipe()) {
        return;
    }
    anim = *(volatile u32*)(wipe + WIPE_ANIM);
    if (anim != 0) {
        *(volatile f32*)(anim + ANIM_LENGTH) /= (f32)k;
    }
}
