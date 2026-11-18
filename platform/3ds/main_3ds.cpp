// Tooie3D: Banjo-Tooie recompiled, the Nintendo 3DS entry point.
//
// Bring-up: the game's identity, its RSP microcode, its overlays, the
// buttons and the threads' names. The stereo classification, the HUD on the
// touch screen, the DSP synthesizer and the settings menu's options come
// later.
#include <cinttypes>
#include <cstdio>
#include <string>

extern "C" {
#include <3ds/types.h>
#include <3ds/services/hid.h>
}

#include "recomp3ds.h"
#include "rt64_3ds.h"
#include "ovl_patches.hpp"
#include "librecomp/rsp.hpp"
#include "ultramodern/ultra64.h"

extern "C" void recomp_entrypoint(uint8_t* rdram, recomp_context* ctx);
gpr get_entrypoint_address();
extern RspUcodeFunc n_aspMain;
void tooie_on_init(uint8_t* rdram, recomp_context* ctx);     // recomp_api_3ds.cpp

namespace {

using namespace recomp3ds;

// Banjo-Kazooie's layout (BanjoRecomp3D), as the two games share their
// controls: A jump, B attack, L the N64's Z (crouch, eggs), R the camera,
// the C buttons on X/Y/ZL/ZR and the D-pad (C-Up first person).
const ButtonMap kButtons[] = {
    { KEY_A, N64_A }, { KEY_B, N64_B }, { KEY_L, N64_Z }, { KEY_R, N64_R }, { KEY_START, N64_START },
    { KEY_X | KEY_DUP, N64_CUP }, { KEY_Y | KEY_DDOWN, N64_CDOWN },
    { KEY_ZL | KEY_DLEFT, N64_CLEFT }, { KEY_ZR | KEY_DRIGHT, N64_CRIGHT },
};

// The game's thread ids (lib/bt-decomp/include/threads.h), for the logs.
// Id 0 is also libultra's PI manager.
std::string get_game_thread_name(const OSThread* t) {
    static const char* const kNames[] = {
        "VI", "IDLE", "TIDY", "CIC6105", "AUDIO", "SCHED", "MAIN", "JOY", "MOTOR", "CRASH",
    };
    std::string name = "[Game] ";
    if (t->id == 0 && t->priority == 150) {
        name += "PIMGR";
    }
    else if (t->id >= 0 && t->id < (OSId)(sizeof(kNames) / sizeof(kNames[0]))) {
        name += kNames[t->id];
    }
    else {
        name += std::to_string(t->id);
    }
    return name;
}

// The CPU runs the audio microcode; RT64 draws the graphics tasks.
RspUcodeFunc* get_rsp_microcode(const OSTask* task) {
    switch (task->t.type) {
        case M_AUDTASK:
            return n_aspMain;
        default:
            fprintf(stderr, "Unknown RSP task: %" PRIu32 "\n", task->t.type);
            return nullptr;
    }
}

}   // namespace

int main(int argc, char** argv) {
    (void)argc; (void)argv;

    recomp3ds::GameDesc desc{};
    // sdmc:/3ds/Tooie3D/BanjoTooie.z64
    desc.game_id = u8"BanjoTooie";
    desc.sd_dir = "Tooie3D";
    desc.rom_hint = "Banjo-Tooie (USA), big-endian .z64";
    desc.entry = recomp::GameEntry{
        .rom_hash = 0x00F70DE5F2D70EA2ULL,  // XXH3 of the NTSC-U ROM
        .internal_name = "BANJO TOOIE",
        .display_name = "Banjo-Tooie",
        .game_id = u8"BanjoTooie",
        .mod_game_id = "",                  // no mods on the 3DS
        .save_type = recomp::SaveType::Eep16k,
        .thumbnail_bytes = {},
        .is_enabled = false,
        // The game inflates its own code from the cartridge ROM; the
        // decompressed image is only the recompiler's input.
        .decompression_routine = nullptr,
        .has_compressed_code = false,
        .entrypoint_address = get_entrypoint_address(),
        .entrypoint = recomp_entrypoint,
        .on_init_callback = tooie_on_init,
    };
    desc.rsp.get_rsp_microcode = get_rsp_microcode;
    desc.register_overlays = tooie::register_overlays;
    desc.register_patches = tooie::register_patches;
    desc.get_game_thread_name = get_game_thread_name;
    desc.button_map = kButtons;
    desc.button_map_count = sizeof(kButtons) / sizeof(kButtons[0]);

    desc.render.game_name = "Banjo-Tooie";
    // The game's framebuffer (lib/bt-decomp/include/gfx.h).
    desc.render.vi_width = 304;
    desc.render.vi_height = 228;
    // The game draws into colour images of its own and samples them: every
    // frame it clears an 8-bit image at 0x3AB540, the screen's width, and
    // draws part of it back (the title screen's shadows). Rendered into GPU
    // textures; off, the interpreter took that image for the screen (it is
    // as wide) and its clear to 0xFE painted the frame white.
    desc.render.render_to_texture = true;

    // The 32 MB ROM in memory on a New 3DS; an Old 3DS reads it from the SD
    // card if it does not fit.
    desc.rom_new3ds = recomp3ds::GameDesc::RomPlace::Memory;
    desc.rom_old3ds = recomp3ds::GameDesc::RomPlace::Auto;

#ifdef TOOIE_NULL_RENDERER
    desc.null_renderer = true;
#endif
    return recomp3ds::run(desc);
}
