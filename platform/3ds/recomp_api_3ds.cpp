// Banjo-Tooie's host functions for the 3DS: the hooks and ignored functions
// of banjotooie.us.toml, the overlay subsystem's link to librecomp, and the
// libultra SI functions the game calls directly. What each replaces was
// found by the Banjo-Tooie PC recompilations (ReTooie and Vidanox's
// BanjoTooieRecompiled, both GPL-3.0) and checked against the decomp.
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

#include "recomp.h"
#include "librecomp/addresses.hpp"
#include "librecomp/game.hpp"
#include "librecomp/overlays.hpp"
#include "ultramodern/ultra64.h"
#include "ultramodern/ultramodern.hpp"
#include "ultramodern/error_handling.hpp"
#include "ovl_patches.hpp"
#include "tooie_options.h"
#include "tooie_language.h"
#include "tooie_stop_n_swop.h"
#include "recomp3ds.h"
#include "rt64_3ds.h"

extern "C" {
#include <3ds/types.h>
#include <3ds/services/apt.h>
}

// librecomp/src/overlays.cpp: an overlay's section mapped by its position
// in overlay_sections_by_index (the game's overlay index - 1).
extern "C" void load_overlay_by_id(uint32_t id, uint32_t ram_addr);
extern "C" void unload_overlay_by_id(uint32_t id);

// The game's own functions (RecompiledFuncs).
extern "C" void syscall_handler(uint8_t* rdram, recomp_context* ctx);
extern "C" void ovl_unload(uint8_t* rdram, recomp_context* ctx);

namespace {

// struct Overlay (lib/bt-decomp/include/overlays.h): the header the loader
// builds in the heap in front of the overlay's code.
constexpr int32_t kOvlFlags = 0x0F;         // header.flags
constexpr uint8_t kOvlFlagPinned = 0x04;    // ovl_unload leaves it loaded
constexpr int32_t kOvlIndex = 0x2C;         // fields.overlay_index (1-based)

constexpr uint32_t kOsWrite = 1;            // libultra's OS_WRITE: RDRAM to the device

[[noreturn]] void fail(const char* what, uint32_t value) {
    char msg[160];
    snprintf(msg, sizeof(msg), "Banjo-Tooie: %s (0x%08X)", what, value);
    fprintf(stderr, "%s\n", msg);
    ultramodern::error_handling::message_box(msg);
    ULTRAMODERN_QUICK_EXIT();
}

// A big-endian word of the cartridge ROM, whether the ROM is in memory or
// read from the SD card as needed.
uint32_t rom_word(uint32_t offset) {
    uint8_t b[4] = {};
    std::span<const uint8_t> rom = recomp::get_rom();
    if (offset + 4 <= rom.size()) {
        std::memcpy(b, rom.data() + offset, 4);
    }
    else if (const recomp::RomStream* stream = recomp::get_rom_stream()) {
        stream->read(offset, b, 4);
    }
    else {
        fail("ROM read outside the ROM", offset);
    }
    return (uint32_t(b[0]) << 24) | (uint32_t(b[1]) << 16) | (uint32_t(b[2]) << 8) | uint32_t(b[3]);
}

uint32_t overlay_index_checked(uint8_t* rdram, gpr ovl) {
    uint32_t index = MEM_HU(kOvlIndex, ovl);
    if (tooie::overlay_section(index) < 0) {
        fail("No code section for overlay", index);
    }
    return index;
}

} // namespace

extern int g_tooie_options[TOOIE_OPT_COUNT];   // main_3ds.cpp

// ---------------------------------------------------------------------------
// Start-up

// GameEntry::on_init_callback: boot, core1 and core2 are mapped where they
// run, so that calls through pointers into them find their functions.
// Bootproc fills them in RDRAM before it jumps to core1. The save of
// Banjo-Kazooie's port is read here too, before any of the game's code runs.
void tooie_on_init(uint8_t* /*rdram*/, recomp_context* /*ctx*/) {
    tooie::load_static_sections();
    tooie_stop_n_swop::init("sdmc:/3ds/BanjoRecomp/saves/BK.bin");
    // The translation's text into memory, with a language on.
    if (g_tooie_options[TOOIE_OPT_LANGUAGE] != 0) {
        tooie_language::hold_text();
    }
}

// Bootproc (func_80000450) runs these three of the boot segment's libultra:
// the runtime is set up already, and its DMA of core1 is a ROM read.
extern "C" void boot_osInitialize(uint8_t* /*rdram*/, recomp_context* /*ctx*/) {
}

// s32 __osPiRawStartDma(s32 direction, u32 devAddr, void* dramAddr, u32 size),
// devAddr a ROM offset.
extern "C" void boot___osPiRawStartDma(uint8_t* rdram, recomp_context* ctx) {
    uint32_t dev_addr = (uint32_t)ctx->r5;
    if (dev_addr < recomp::rom_base) {
        dev_addr += recomp::rom_base;
    }
    recomp::do_rom_read(rdram, ctx->r6, dev_addr, (uint32_t)ctx->r7);
    ctx->r2 = 0;
}

// The DMA above is done when it returns.
extern "C" void boot_osPiGetStatus(uint8_t* /*rdram*/, recomp_context* ctx) {
    ctx->r2 = 0;
}

// ---------------------------------------------------------------------------
// The overlay subsystem
//
// Each entry point of an overlay is called through an 8-byte thunk in core2
// (overlay_syscalls): `syscall <overlay index>` then `addi $t0, $zero,
// <entry * 4>`. The N64 took the syscall exception, and the game's
// syscall_handler loaded the overlay, rewrote its thunks into `j <stub>`,
// built the stub in the overlay's header (func_80081F64) and re-ran the
// thunk with `jr $t0`. Recompiled, the thunk's syscall is a call to
// recomp_syscall_handler, which does what the rewritten code would.

namespace {

// The one-shot stub (ovl_entrypoint_alternate): `jal <entry>`, then `jal
// func_80081E30`, which unloads the overlay (the stub is 0x10 into its
// header) and returns to the caller with the entry's v0, v1, f0 and f2.
void call_one_shot_stub(uint8_t* rdram, recomp_context* ctx, gpr stub, uint32_t stub_word0) {
    gpr entry = (gpr)(int32_t)(((uint32_t)stub & 0xF0000000) | ((stub_word0 & 0x03FFFFFF) << 2));
    LOOKUP_FUNC(entry)(rdram, ctx);

    gpr v0 = ctx->r2, v1 = ctx->r3;
    fpr f0 = ctx->f0, f2 = ctx->f2;
    ctx->r29 = ADD32(ctx->r29, -0x20);  // func_80081E30's frame
    ctx->r4 = ADD32(stub, -0x10);
    ctx->r5 = 1;
    ovl_unload(rdram, ctx);
    ctx->r29 = ADD32(ctx->r29, 0x20);
    ctx->r2 = v0;
    ctx->r3 = v1;
    ctx->f0 = f0;
    ctx->f2 = f2;
}

} // namespace

extern "C" void recomp_syscall_handler(uint8_t* rdram, recomp_context* ctx, int32_t instruction_vram) {
    gpr thunk = (gpr)instruction_vram;
    uint32_t word0 = (uint32_t)MEM_W(0, thunk);

    if ((word0 & 0xFC00003F) == 0x0000000C) {
        // Still a syscall: the overlay is not loaded. syscall_handler reads
        // the thunk through $t0, loads the overlay and finishes with `jr
        // $t0`, which re-enters the thunk (and this handler) rewritten.
        ctx->r8 = thunk;
        syscall_handler(rdram, ctx);
        return;
    }
    if ((word0 >> 26) != 0x02) {
        fail("Overlay thunk is neither a syscall nor a jump", word0);
    }

    // `j <stub>`, with `addi $t0, $zero, <entry * 4>` in its delay slot.
    gpr stub = (gpr)(int32_t)(((uint32_t)thunk & 0xF0000000) | ((word0 & 0x03FFFFFF) << 2));
    ctx->r8 = (int16_t)(MEM_W(4, thunk) & 0xFFFF);

    uint32_t stub_word0 = (uint32_t)MEM_W(0, stub);
    if ((stub_word0 >> 26) == 0x03) {
        call_one_shot_stub(rdram, ctx, stub, stub_word0);
        return;
    }

    // The usual stub (ovl_entrypoint):
    //     lui  $t1, %hi(table)
    //     ori  $t1, $t1, %lo(table)
    //     add  $t2, $t0, $t1
    //     lw   $t3, 0($t2)
    //     jr   $t3
    //     sh   $zero, -6($t1)
    uint32_t lui = stub_word0;
    uint32_t ori = (uint32_t)MEM_W(4, stub);
    if ((lui >> 16) != 0x3C09 || (ori >> 16) != 0x3529) {
        fail("Unknown overlay entry stub", lui);
    }
    gpr table = (gpr)(int32_t)(((lui & 0xFFFF) << 16) | (ori & 0xFFFF));
    ctx->r9 = table;
    ctx->r10 = ADD32(ctx->r8, table);
    ctx->r11 = MEM_W(0, ctx->r10);
    MEM_H(-6, table) = 0;
    LOOKUP_FUNC(ctx->r11)(rdram, ctx);
}

// func_80082088 (the loader) at 0x80082148, in place of `lw $s5, 0x40($s5)`
// with $s5 = 0xB0000000 + index * 4: the overlay's key, a ROM word in the
// IPL3 area.
extern "C" void tooie_read_overlay_key(uint8_t* /*rdram*/, recomp_context* ctx) {
    uint32_t offset = 0x40 + ((uint32_t)ctx->r21 & 0x0FFFFFFF);
    ctx->r21 = (int32_t)rom_word(offset);
}

// func_80082088 at 0x800821D4: the overlay whose header was its argument
// (saved at 0x28($sp)) is relocated, its code at $s2. A move by ovl_shift
// comes here too, so a mapping it had is dropped first.
extern "C" void tooie_overlay_placed(uint8_t* rdram, recomp_context* ctx) {
    gpr ovl = MEM_W(0x28, ctx->r29);
    uint32_t index = overlay_index_checked(rdram, ovl);
    unload_overlay_by_id(index - 1);
    load_overlay_by_id(index - 1, (uint32_t)ctx->r18);
}

// ovl_unload's entry: the overlay in $a0 is unloaded unless it is pinned.
extern "C" void tooie_overlay_unloading(uint8_t* rdram, recomp_context* ctx) {
    gpr ovl = ctx->r4;
    if (MEM_BU(kOvlFlags, ovl) & kOvlFlagPinned) {
        return;
    }
    unload_overlay_by_id(overlay_index_checked(rdram, ovl) - 1);
}

// ---------------------------------------------------------------------------
// Other hooks and replaced functions

// A busy-wait's preemption point: the external events queued meanwhile (a
// VI, a finished task, a timer) are delivered, and a woken higher-priority
// game thread runs, as at an N64 interrupt. Called directly, it does not
// wait for the runtime's gate (which a 3DS host may keep shut).
extern "C" void tooie_preempt_point(uint8_t* rdram, recomp_context* /*ctx*/) {
    ultramodern::ultramodern_preempt(rdram);
}

// ---------------------------------------------------------------------------
// The game options (include/tooie_options.h; main_3ds.cpp's menu rows)

// s32 tooie_option(u32 id): an option's value, for the patches.
extern "C" void tooie_option(uint8_t* /*rdram*/, recomp_context* ctx) {
    const uint32_t id = (uint32_t)ctx->r4;
    // The warp row acts once the menu is closed: stepping through its places
    // would warp at each one.
    if (id == TOOIE_OPT_WARP && recomp3ds::settings_menu_open()) {
        ctx->r2 = 0;
        return;
    }
    ctx->r2 = id < TOOIE_OPT_COUNT ? g_tooie_options[id] : 0;
}

// void tooie_option_clear(u32 id): a one-shot option (the warp) done.
extern "C" void tooie_option_clear(uint8_t* /*rdram*/, recomp_context* ctx) {
    const uint32_t id = (uint32_t)ctx->r4;
    if (id < TOOIE_OPT_COUNT) {
        g_tooie_options[id] = 0;
    }
}

// u32 tooie_stereo_separation(void): the shift of the eye the frames shift
// furthest, an f32's bits (rt64_3ds::stereo_separation: a fraction of the
// half width at infinity, twice the separation with an aiming eye, 0 while
// 3D is off).
extern "C" void tooie_stereo_separation(uint8_t* /*rdram*/, recomp_context* ctx) {
    const float sep = rt64_3ds::stereo_separation();
    uint32_t bits;
    memcpy(&bits, &sep, sizeof(bits));
    ctx->r2 = (int32_t)bits;
}

// u32 tooie_stereo_near_reach(void): rt64_3ds::stereo_near_reach's bits. 0 on
// an Old 3DS, which is better off drawing less.
extern "C" void tooie_stereo_near_reach(uint8_t* /*rdram*/, recomp_context* ctx) {
    static const bool new_3ds = [] { bool n = false; APT_CheckNew3DS(&n); return n; }();
    const float reach = new_3ds ? rt64_3ds::stereo_near_reach() : 0.0f;
    uint32_t bits;
    memcpy(&bits, &reach, sizeof(bits));
    ctx->r2 = (int32_t)bits;
}

// s32 tooie_hud_on_bottom(void): the HUD's counters are on the touch screen
// (the Game page's HUD row), so patches/hud_screen.c keeps them shown there
// through play.
extern "C" void tooie_hud_on_bottom(uint8_t* /*rdram*/, recomp_context* ctx) {
    ctx->r2 = recomp3ds::hud_on_bottom() ? 1 : 0;
}

// void tooie_right_stick(f32* x, f32* y): the C-Stick through the C-Stick
// deadzone row, -1..1 (the analog camera, analog_camera.c).
extern "C" void tooie_right_stick(uint8_t* rdram, recomp_context* ctx) {
    float x = 0.0f, y = 0.0f;
    recomp3ds::input_get_right_stick(&x, &y);
    uint32_t xb, yb;
    memcpy(&xb, &x, sizeof(xb));
    memcpy(&yb, &y, sizeof(yb));
    MEM_W(0, ctx->r4) = (int32_t)xb;
    MEM_W(0, ctx->r5) = (int32_t)yb;
}

// void tooie_cstick_buttons(s32 on): whether the C-Stick presses the C
// buttons (off while first person aims with it, analog_camera.c).
extern "C" void tooie_cstick_buttons(uint8_t* /*rdram*/, recomp_context* ctx) {
    recomp3ds::input_set_cstick_buttons((int32_t)ctx->r4 != 0);
}

// void tooie_gyro(f32* turn_right, f32* look_up): the degrees the console
// turned right (about gravity) and tilted up, the top towards the player,
// since the last call, times the Gyro aim row (100%: as far as the console
// turned); 0 with the row off. Anything older than a quarter second is
// dropped (rt64-3ds input_take_gyro), so an aim does not open with a jump.
extern "C" void tooie_gyro(uint8_t* rdram, recomp_context* ctx) {
    float right = 0.0f, up = 0.0f;
    const int percent = g_tooie_options[TOOIE_OPT_GYRO_AIM];
    if (percent > 0) {
        recomp3ds::input_take_gyro(&right, &up);
        right *= (float)percent / 100.0f;
        up *= (float)percent / 100.0f;
    }
    uint32_t rb, ub;
    memcpy(&rb, &right, sizeof(rb));
    memcpy(&ub, &up, sizeof(ub));
    MEM_W(0, ctx->r4) = (int32_t)rb;
    MEM_W(0, ctx->r5) = (int32_t)ub;
}

// void tooie_shooter_buttons(s32 on): the Breegull Blaster's Strafe controls
// started or stopped (aim_controls.c): an Old 3DS's face buttons become its
// C buttons meanwhile (main_3ds.cpp).
void tooie_set_blaster_buttons(bool on);    // main_3ds.cpp
extern "C" void tooie_shooter_buttons(uint8_t* /*rdram*/, recomp_context* ctx) {
    tooie_set_blaster_buttons((int32_t)ctx->r4 != 0);
}

// void recomp_error(const char* message): a patch found the game in a state
// it can't go on from (patches/frame_lists.c): the message, then quit.
extern "C" void recomp_error(uint8_t* rdram, recomp_context* ctx) {
    char msg[160];
    size_t n = 0;
    const gpr str = ctx->r4;
    for (; n + 1 < sizeof(msg) && MEM_B((int32_t)n, str) != 0; n++) {
        msg[n] = (char)MEM_B((int32_t)n, str);
    }
    msg[n] = 0;
    fprintf(stderr, "Banjo-Tooie: %s\n", msg);
    ultramodern::error_handling::message_box(msg);
    ULTRAMODERN_QUICK_EXIT();
}

// s32 rom_read_word(u32 address, u32* out): a ROM word through the PI's
// I/O registers.
extern "C" void rom_read_word(uint8_t* rdram, recomp_context* ctx) {
    MEM_W(0, ctx->r5) = (int32_t)rom_word((uint32_t)ctx->r4 & 0x0FFFFFFF);
    ctx->r2 = 0;
}

// u32 func_8001DDC0(void): cop0 Count plus an offset the game keeps,
// p[1] - p[0] with p = *(u32**)0x80041490.
extern "C" void func_8001DDC0(uint8_t* rdram, recomp_context* ctx) {
    ctx->r8 = MEM_W(0x1490, (gpr)(int32_t)0x80040000);
    ctx->r9 = MEM_W(4, ctx->r8);
    ctx->r10 = MEM_W(0, ctx->r8);
    ctx->r2 = (int32_t)(osGetCount() + (uint32_t)ctx->r9 - (uint32_t)ctx->r10);
}

// u32 __osGetSR_2(void): the status register. The scheduler waits until an
// interrupt mask bit is set; a recompiled thread's status register has none,
// where a running N64 thread has them all and IE.
extern "C" void __osGetSR_2(uint8_t* /*rdram*/, recomp_context* ctx) {
    ctx->r2 = (int32_t)(ctx->status_reg | 0xFF01);
}

// ---------------------------------------------------------------------------
// The CIC-NUS-6105 challenge
//
// A game thread (func_8001DEE8) sends the cartridge's lockout chip 15-byte
// challenges through PIF RAM with raw SI DMAs and uses the answers: it
// writes the 64-byte PIF RAM image with the challenge at 0x30-0x3E and the
// command bit 0x02 in 0x3F, waits for the SI interrupt, and reads the image
// back with the response in place of the challenge. Nothing else uses the
// SI directly (the controllers and EEPROM are the runtime's).

namespace {

uint8_t pif_ram[64];

// The CIC-NUS-6105 response, one nibble per step (X-Scale's description, as
// mupen64plus implements it).
void cic_6105_response(const uint8_t* challenge, uint8_t* response, int len) {
    static const uint8_t lut0[16] = { 0x4, 0x7, 0xA, 0x7, 0xE, 0x5, 0xE, 0x1, 0xC, 0xF, 0x8, 0xF, 0x6, 0x3, 0x6, 0x9 };
    static const uint8_t lut1[16] = { 0x4, 0x1, 0xA, 0x7, 0xE, 0x5, 0xE, 0x1, 0xC, 0x9, 0x8, 0x5, 0x6, 0x3, 0xC, 0x9 };
    uint8_t key = 0xB;
    const uint8_t* lut = lut0;
    for (int i = 0; i < len; i++) {
        response[i] = (key + 5 * challenge[i]) & 0xF;
        key = lut[response[i]];
        int sgn = (response[i] >> 3) & 0x1;
        int mag = ((sgn == 1) ? ~response[i] : response[i]) & 0x7;
        int mod = (mag % 3 == 1) ? sgn : 1 - sgn;
        if (lut == lut1 && (response[i] == 0x1 || response[i] == 0x9)) {
            mod = 1;
        }
        if (lut == lut1 && (response[i] == 0xB || response[i] == 0xE)) {
            mod = 0;
        }
        lut = (mod == 1) ? lut1 : lut0;
    }
}

void run_pif_command() {
    if ((pif_ram[0x3F] & 0x02) == 0) {
        fprintf(stderr, "Banjo-Tooie: unhandled PIF command 0x%02X\n", pif_ram[0x3F]);
        return;
    }
    uint8_t challenge[30], response[30];
    for (int i = 0; i < 15; i++) {
        challenge[i * 2] = (pif_ram[0x30 + i] >> 4) & 0x0F;
        challenge[i * 2 + 1] = pif_ram[0x30 + i] & 0x0F;
    }
    cic_6105_response(challenge, response, 30);
    for (int i = 0; i < 15; i++) {
        pif_ram[0x30 + i] = (response[i * 2] << 4) | response[i * 2 + 1];
    }
    pif_ram[0x3F] = 0;
}

} // namespace

// The SI's access queue, held only around the raw DMAs below.
extern "C" void __osSiGetAccess_recomp(uint8_t* /*rdram*/, recomp_context* /*ctx*/) {
}

extern "C" void __osSiRelAccess_recomp(uint8_t* /*rdram*/, recomp_context* /*ctx*/) {
}

// s32 __osSiRawStartDma(s32 direction, void* dramAddr): PIF RAM to or from
// RDRAM, then the SI interrupt.
extern "C" void __osSiRawStartDma_recomp(uint8_t* rdram, recomp_context* ctx) {
    gpr dram_addr = ctx->r5;
    if ((uint32_t)ctx->r4 == kOsWrite) {
        for (int i = 0; i < 64; i++) {
            pif_ram[i] = MEM_BU(i, dram_addr);
        }
        run_pif_command();
    }
    else {
        for (int i = 0; i < 64; i++) {
            MEM_B(i, dram_addr) = pif_ram[i];
        }
    }
    ultramodern::send_si_message();
    ctx->r2 = 0;
}

// u32 osViGetCurrentLine(void): the half-line the VI is scanning
// (VI_CURRENT), from the clock: 525 a field, 60 fields a second (NTSC).
// Only wait_one_frame reads it, waiting for the next field's start (300
// times on the crash screen, wait_five_seconds_gzpublic).
extern "C" void osViGetCurrentLine_recomp(uint8_t* /*rdram*/, recomp_context* ctx) {
    constexpr uint64_t field_us = 1000000 / 60;
    uint64_t us = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    ctx->r2 = (int32_t)((us % field_us) * 525 / field_us);
}

// s32 osPfsInit(OSMesgQueue*, OSPfs*, int channel): no Controller Pak.
extern "C" void osPfsInit_recomp(uint8_t* /*rdram*/, recomp_context* ctx) {
    ctx->r2 = 1;    // PFS_ERR_NOPACK
}
