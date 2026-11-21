// The Talon Trot toggle (the Mods page's Talon Trot row on Toggle): Z again stops
// the trot instead of letting go of Z. On the 3DS, Z is the L button, held
// with the hand that holds the console. Scurvy Dog's toggle
// (tools/baseline/guest/minimum-host/talon_trot_toggle.c): bs_setState and
// bainput_update are the decomp's with its additions; the trot's exit test
// and the roster's pointer move are its C from their asm, checked against
// that asm (asm/nonmatchings/overlays/bs/btrot/func_80800710_bsbtrot.s,
// core2/1ECE0B0/func_800F86D8.s). The trot entered while the row is off,
// and the row turned off, keep the original hold.
#include "patches.h"
#include "common.h"
#include "overlays/bs/state.h"
#include "overlays/ba/input.h"
#include "options.h"

extern void (*func_8009CAAC(PlayerState*, BanjoStateId))(PlayerState*);
extern void (*func_8009CAF8(PlayerState*, BanjoStateId))(PlayerState*);
extern s32 func_8009CA70(PlayerState*, BanjoStateId, s32);
extern s32 func_8008E39C(PlayerState*);
extern s32 bakey_released(PlayerState*, ButtonId);
extern s32 bakey_pressed(PlayerState*, ButtonId);
extern f32 func_800D8FF8(void);
extern f32 func_800F0E00(f32, f32);
extern PlayerState* func_800F46D8(PlayerState*);
extern PlayerState* D_80135490[8];

// The one trot the toggle owns: entered while the row was on, its states
// followed unbroken since.
enum { NONE, AWAIT_RELEASE, ARMED, EXIT_PENDING };
static struct {
    u32 owner;                  // its PlayerState
    BanjoStateId last_current;  // the state it was last seen in
    u8 phase;                   // the Z that entered it let go, then pressed again
} trot = { 0, BS_STATE_0_INVALID, NONE };

#define TROT_FAMILY 0x40        // func_8009CA70: the Talon Trot's states

static void trot_retire(u32 self) {
    if (trot.owner != 0 && trot.owner == self) {
        trot.owner = 0;
        trot.last_current = BS_STATE_0_INVALID;
        trot.phase = NONE;
    }
}

static s32 trot_enabled(void) {
    s32 on = tooie_option(TOOIE_OPT_TROT_TOGGLE);
    if (!on && trot.owner != 0) {
        trot_retire(trot.owner);
    }
    return on;
}

// A state change: a trot entered from outside its family is the toggle's.
static void trot_commit(PlayerState* self, BanjoStateId previous, BanjoStateId current) {
    s32 inside = func_8009CA70(self, current, TROT_FAMILY);
    if (trot.owner == (u32)self) {
        if (previous != trot.last_current || !inside) {
            trot_retire((u32)self);
        }
        else {
            trot.last_current = current;
        }
    }
    if (trot.owner == 0 && inside && !func_8009CA70(self, previous, TROT_FAMILY)) {
        trot.owner = (u32)self;
        trot.last_current = current;
        trot.phase = AWAIT_RELEASE;
    }
}

static s32 trot_owned(PlayerState* self) {
    if (trot.owner != (u32)self) {
        return 0;
    }
    if (self->state->current == trot.last_current) {
        return 1;
    }
    trot_retire((u32)self);
    return 0;
}

static void trot_sample(PlayerState* self) {
    if (!trot_owned(self)) {
        return;
    }
    if (trot.phase == AWAIT_RELEASE) {
        if (bakey_released(self, BUTTON_Z)) {
            trot.phase = ARMED;
        }
    }
    else if (trot.phase == ARMED) {
        if (bakey_pressed(self, BUTTON_Z)) {
            trot.phase = EXIT_PENDING;
        }
    }
}

// @recomp The decomp's, the toggle told of every committed state change.
RECOMP_PATCH void bs_setState(PlayerState* self, BanjoStateId nextState) {
    if (nextState != BS_STATE_0_INVALID) {
        self->state->next = nextState;
        if (func_8009CAAC(self, self->state->current) != NULL) {
            func_8009CAAC(self, self->state->current)(self);
        }
        self->state->previous = self->state->current;
        self->state->current = self->state->next;
        self->state->next = NULL;
        // @recomp After the commit, before the new state's init.
        if (trot_enabled()) {
            trot_commit(self, self->state->previous, self->state->current);
        }
        if (func_8009CAF8(self, self->state->current) != NULL) {
            func_8009CAF8(self, self->state->current)(self);
        }
    }
}

// @recomp The decomp's, the toggle sampling Z at its end.
RECOMP_PATCH void bainput_update(PlayerState* self) {
    if (self->input->dive_cooldown != 0.0f) {
        self->input->dive_cooldown = func_800F0E00(self->input->dive_cooldown - func_800D8FF8(), 0.0f);
    }
    bainput_enable(self, 6, 0);
    if (trot_enabled()) {
        trot_sample(self);
    }
}

// @recomp The trot's exit test: the toggle's trot ends at the second Z,
// any other at letting go of Z.
RECOMP_PATCH s32 func_80800710_bsbtrot(PlayerState* self) {
    if (self->unk164.word) {
        return 1;
    }
    if (func_8008E39C(self)) {
        return 0;
    }
    if (!trot_enabled() || !trot_owned(self)) {
        return bakey_released(self, BUTTON_Z);
    }
    return trot.phase == EXIT_PENDING;
}

// @recomp The roster's players moved in memory (the heap's defrag): the
// toggle's owner moved with them.
RECOMP_PATCH void func_800F86D8(void) {
    PlayerState** entry;
    for (entry = D_80135490; entry != D_80135490 + 8; ++entry) {
        PlayerState* old = *entry;
        if (old != NULL) {
            PlayerState* next = func_800F46D8(old);
            if (old != next && trot.owner == (u32)old) {
                trot.owner = (u32)next;
            }
            *entry = next;
        }
    }
}

// ---- Quiet Talon Trot (the Mods page's row; PunishedBigs' mod for
// Banjo-Kazooie, in BanjoRecomp3D): Kazooie's squawk (sound 0x4433) on each
// step, left and right at their two pitches, left out. The trot's
// (asm/nonmatchings/overlays/bs/btrot/func_808000DC_bsbtrot.s, the Turbo
// Trainers' trot too) and the Wading Boots' (blongleg/func_80800020_bsblongleg.s);
// otherwise the asm's.
extern void func_8009DE38(PlayerState*, s32 sfx, f32 pitch);

// @recomp The trot's step squawk, unless Quiet Talon Trot is on.
RECOMP_PATCH void func_808000DC_bsbtrot(PlayerState* self, s32 first) {
    if (tooie_option(TOOIE_OPT_QUIET_TROT)) {
        return;
    }
    func_8009DE38(self, 0x4433, first ? 0.96f : 1.04f);
}

// @recomp The Wading Boots' step squawk, likewise.
RECOMP_PATCH void func_80800020_bsblongleg(PlayerState* self, s32 first) {
    if (tooie_option(TOOIE_OPT_QUIET_TROT)) {
        return;
    }
    func_8009DE38(self, 0x4433, first ? 0.88f : 0.96f);
}
