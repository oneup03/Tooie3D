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
#include "tooie_projection_ids.h"
#include "tooie_options.h"
#include "tooie_language.h"
#include "librecomp/rsp.hpp"
#include "ultramodern/ultra64.h"

extern "C" void recomp_entrypoint(uint8_t* rdram, recomp_context* ctx);
gpr get_entrypoint_address();
extern RspUcodeFunc n_aspMain;
void tooie_on_init(uint8_t* rdram, recomp_context* ctx);     // recomp_api_3ds.cpp

// The game options' values (include/tooie_options.h): the menu's rows set
// them, the patches read them (tooie_option, recomp_api_3ds.cpp). Quick
// start is on by default, the rest off.
static_assert(TOOIE_OPT_QUICK_START == 0, "quick start first");
int g_tooie_options[TOOIE_OPT_COUNT] = { 1 };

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

// The stereo classes of the projection groups patches/projection_tagging.c
// gives the game's projections (include/tooie_projection_ids.h): the 3D
// scene is the world (a camera's id, or the scene's when the camera has
// none), the sky's projection at infinity, the 2D and the 3D icons drawn
// after the scene on the HUD's plane, the transitions (fades, wipes) on the
// screen's. The first matching rule wins; the World rules are also the depth
// cameras.
using rt64_3ds::ProjKind;
using rt64_3ds::StereoClass;
const rt64_3ds::StereoRule kStereoRules[] = {
    { TOOIE_CAM_FIRST(TOOIE_PROJ_PERSP), TOOIE_CAM_LAST(TOOIE_PROJ_PERSP), ProjKind::Perspective, StereoClass::World },
    { TOOIE_PROJ_ID(TOOIE_PHASE_SCENE, TOOIE_PROJ_PERSP), TOOIE_PROJ_ID(TOOIE_PHASE_SCENE, TOOIE_PROJ_PERSP),
      ProjKind::Perspective, StereoClass::World },
    { TOOIE_CAM_FIRST(TOOIE_PROJ_SKY), TOOIE_CAM_LAST(TOOIE_PROJ_SKY), ProjKind::Perspective, StereoClass::Infinity },
    { TOOIE_PROJ_ID(TOOIE_PHASE_SCENE, TOOIE_PROJ_SKY), TOOIE_PROJ_ID(TOOIE_PHASE_SCENE, TOOIE_PROJ_SKY),
      ProjKind::Perspective, StereoClass::Infinity },
    { TOOIE_PROJ_ID(TOOIE_PHASE_C940C, 0), TOOIE_PROJ_ID(TOOIE_PHASE_C940C, 0xF),
      ProjKind::Any, StereoClass::None },
    { TOOIE_PROJ_ID(TOOIE_PHASE_C0984, 0), TOOIE_PROJ_ID(TOOIE_PHASE_LIST_END, 0xF),
      ProjKind::Any, StereoClass::Hud },
};

// The game's own options (include/tooie_options.h), read by the patches
// through tooie_option() (recomp_api_3ds.cpp): quality of life on the Game
// page, the Talon Trot on the Controls page, the cheats on the Mods page.
const char* const kOffOn[] = { "Off", "On" };
const char* const kTextSpeedNames[] = { "Normal", "Twice", "4 times", "Page at once" };
const char* const kTransitionNames[] = { "Normal", "Fast", "Instant" };
const char* const kTrotNames[] = { "Hold Z", "Press Z again" };
// Rare's translations need the player's European ROM in the folder
// (tooie_language.cpp); without one the row says so.
const char* const kLanguageNames[] = { "English", "French", "German", "Spanish" };
const char* const kLanguageNamesNoRom[] = { "English", "No EU ROM", "No EU ROM", "No EU ROM" };
#define WARP_NAME(name, map, exit) name,
const char* const kWarpNames[] = { "-", TOOIE_WARP_PLACES(WARP_NAME) };
constexpr int kWarpCount = sizeof(kWarpNames) / sizeof(kWarpNames[0]) - 1;
#define CHEATO_NAME(name, flag) name,
const char* const kCheatoNames[] = { TOOIE_CHEATOS(CHEATO_NAME) };
constexpr int kCheatoCount = sizeof(kCheatoNames) / sizeof(kCheatoNames[0]);
static_assert(TOOIE_OPT_CHEATO_FIRST + kCheatoCount == TOOIE_OPT_COUNT, "an option per Cheato code");

const MenuOption kFixedOptions[] = {
    { "quick_start", "Skip logos with START", 0, 1, &g_tooie_options[TOOIE_OPT_QUICK_START], kOffOn },
    { "text_speed", "Text speed", 0, 3, &g_tooie_options[TOOIE_OPT_TEXT_SPEED], kTextSpeedNames },
    { "transitions", "Level transitions", 0, 2, &g_tooie_options[TOOIE_OPT_TRANSITIONS], kTransitionNames },
    // A one-shot: back to "-" once the game has warped (or could not).
    { "warp", "Warp to", 0, kWarpCount, &g_tooie_options[TOOIE_OPT_WARP], kWarpNames },
    // The game's text from the next time it loads it (the next conversation,
    // menu or area).
    { "language", "Language", 0, 3, &g_tooie_options[TOOIE_OPT_LANGUAGE], kLanguageNames },
    { "talon_trot_toggle", "Talon Trot", 0, 1, &g_tooie_options[TOOIE_OPT_TROT_TOGGLE], kTrotNames,
      nullptr, PageControls },
    { "cheat_eggs", "Infinite eggs", 0, 1, &g_tooie_options[TOOIE_OPT_INF_EGGS], kOffOn, nullptr, PageMods },
    { "cheat_feathers", "Infinite feathers", 0, 1, &g_tooie_options[TOOIE_OPT_INF_FEATHERS], kOffOn, nullptr, PageMods },
    { "cheat_glowbos", "Infinite Glowbos", 0, 1, &g_tooie_options[TOOIE_OPT_INF_GLOWBOS], kOffOn, nullptr, PageMods },
    { "cheat_ice_keys", "Infinite ice keys", 0, 1, &g_tooie_options[TOOIE_OPT_INF_ICE_KEYS], kOffOn, nullptr, PageMods },
    { "cheat_all_moves", "All moves learned", 0, 1, &g_tooie_options[TOOIE_OPT_ALL_MOVES], kOffOn, nullptr, PageMods },
    { "cheat_stop_n_swop", "Stop 'n' Swop eggs", 0, 1, &g_tooie_options[TOOIE_OPT_STOP_N_SWOP], kOffOn, nullptr, PageMods },
};
constexpr int kFixedCount = sizeof(kFixedOptions) / sizeof(kFixedOptions[0]);

// The rows: the fixed ones, then a row per Cheato code (key "cheato_<code>",
// label "Cheato: <CODE>"), built at start.
MenuOption g_options[kFixedCount + kCheatoCount];
std::string g_cheato_keys[kCheatoCount], g_cheato_labels[kCheatoCount];

void build_options() {
    const bool european = tooie_language::init("sdmc:/3ds/Tooie3D");
    for (int i = 0; i < kFixedCount; i++) {
        g_options[i] = kFixedOptions[i];
        if (g_options[i].value == &g_tooie_options[TOOIE_OPT_LANGUAGE] && !european) {
            g_options[i].names = kLanguageNamesNoRom;
        }
    }
    for (int i = 0; i < kCheatoCount; i++) {
        std::string lower = kCheatoNames[i];
        for (char& c : lower) c = (char)tolower((unsigned char)c);
        g_cheato_keys[i] = "cheato_" + lower;
        g_cheato_labels[i] = std::string("Cheato: ") + kCheatoNames[i];
        g_options[kFixedCount + i] = MenuOption{ g_cheato_keys[i].c_str(), g_cheato_labels[i].c_str(), 0, 1,
            &g_tooie_options[TOOIE_OPT_CHEATO_FIRST + i], kOffOn, nullptr, PageMods };
    }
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
    build_options();
    desc.menu_options = g_options;
    desc.menu_option_count = sizeof(g_options) / sizeof(g_options[0]);

    desc.render.game_name = "Banjo-Tooie";
    // The game's framebuffer (lib/bt-decomp/include/gfx.h).
    desc.render.vi_width = 304;
    desc.render.vi_height = 228;
    // The game draws into colour images of its own and samples them: every
    // frame it clears an 8-bit image at 0x3AB540, the screen's width, and
    // draws part of it back (the title screen's shadows). Rendered into GPU
    // textures; off, the interpreter took that image for the screen (it is
    // as wide) and its clear to 0xFE painted the frame white. That image is
    // the shadow of Banjo in the air: his silhouette drawn from the world
    // camera, flat on the ground, laid over the frame by two rectangles. In
    // 3D those rectangles take the silhouette's depth, not the screen's.
    desc.render.render_to_texture = true;
    desc.render.offscreen_overlay_depth = true;
    desc.render.rules = kStereoRules;
    desc.render.rule_count = sizeof(kStereoRules) / sizeof(kStereoRules[0]);
    desc.render.unclassified_persp = StereoClass::None;
    desc.render.unclassified_ortho = StereoClass::Hud;
    desc.render.hud_k_persp = 1.5455f;     // Banjo-Kazooie's perspective HUD shift
    // "60 interp." on the Frame rate row: in-between frames from the
    // projections' groups (patches/projection_tagging.c; a camera's id
    // changes when it is cut), the models' and bones' groups
    // (patches/model_identity.c) and the game's rate (patches/frame_draw.c).
    // Not the default until it has been tried on a console. The in-betweens draw into eye
    // targets of their own, and the game hears a list drawn once it is read,
    // as Banjo-Kazooie's frame limiter needs (Tooie's scheduler is the same
    // engine's: to be measured on a console).
    desc.render.frame_interpolation = true;
    desc.render.double_eyes = true;
    desc.render.early_drawn = true;
    // The renderer's own cut test (a camera that jumps from near rest) is a
    // backstop here: the patches give a camera a new id at each cut the game
    // makes (camera_identity.c). At its default of 5 units it took every
    // start of the camera for one, several a second, each a dropped
    // in-between (Azahar, Spiral Mountain, 2026-11-19: walks starting at 7-10
    // units a list from under 1, the C buttons' swings at 130-250 from under
    // 16). 500 is twice the fastest swing.
    desc.render.cut_min_jump = 500.0f;
    // The GPU's share of a frame, as all the other ports have it (the
    // console showed Banjo-Kazooie's and DK64's busiest scenes GPU-bound
    // with 3D on): 16-bit eye depth (the N64's own is 18-bit), I and IA
    // textures as LA8 (the same texels, half the size), and the frame's
    // leading full-screen fill (Tooie's clear, every frame) done as the
    // eyes' clear.
    desc.render.eye_depth16 = true;
    desc.render.intensity_textures16 = true;
    desc.render.fill_clear = true;
    // The 8-bit image at 0x3AB540 (the characters' shadows, the title
    // screen's) is cleared and drawn anew in the frames that sample it, so
    // those keep their in-betweens, which draw their own.
    desc.render.inbetween_offscreen = true;
    // Banjo-Kazooie's auto convergence, for the same kind of cutscenes:
    // close-ups low in the frame, cutting often, at 20 fps.
    desc.render.autoconv.region_bottom = 0.9f;
    desc.render.autoconv.history = 5;
    desc.render.autoconv.approach = 0.4f;
    desc.render.autoconv.retreat = 0.08f;
    desc.render.autoconv.cut_ratio = 1.8f;
    desc.render.autoconv.ease_in = 0.25f;
    desc.render.autoconv.ease_out = 0.08f;

    // The Audio engine row's DSP mode (rt64-3ds dsp_synth.h): the voices play
    // on DSP channels, as banjotooie.us.toml's n_alSyn* hooks report them, and
    // the audio task is skipped. Tooie's n_audio is DK64's build, not
    // Banjo-Kazooie's: the stock N_ALSynth (no player slots, so the field
    // defaults hold) with n_syn at 0x800411F4, StartVoiceParams' ramp time at
    // sp+36, DK64's ALFx layout, and the sound modes (surround, mono,
    // headphones) at 0x8007EA30 moving pan. Unlike DK64's, this microcode
    // runs its effect's low-pass, so fx_lowpass keeps its default. Its wave
    // tables are Rare's own, with the loop and the book inside them (the
    // ADPCM filter's setup, func_8002CC9C).
    desc.synth = recomp3ds::SynthFlavor::NAudio;
    desc.synth.wave = recomp3ds::SynthWave::Embedded;
    desc.synth.synth_global = 0x800411F4;
    desc.synth.start_t_stack = 36;
    desc.synth.fx = recomp3ds::SynthFx::Dk64;
    desc.synth.sound_modes = 0x8007EA30;

    // The 32 MB ROM in memory on a New 3DS; an Old 3DS reads it from the SD
    // card if it does not fit.
    desc.rom_new3ds = recomp3ds::GameDesc::RomPlace::Memory;
    desc.rom_old3ds = recomp3ds::GameDesc::RomPlace::Auto;

    // With two cores (an Old 3DS) the game takes core 0, which the
    // application has whole, and the renderer, the audio task and the synth
    // core 1's share, as Banjo-Kazooie's port has it: the game's own work is
    // the larger load (on a New 3DS, 25-43% of core 0 in Spiral Mountain,
    // the renderer's core less at 30 fps), and with the game on core 1
    // Banjo-Kazooie made 90% of its audio and underran five times as often.
    // settings.ini's dbg_cores=1 is the other layout, for comparison at the
    // Old clock (dbg_old_clock=1). The lists' read on the game's core
    // (two_cores_read_on_game_core) waits for a console: it pays only if the
    // game waits for each list's read, as Banjo-Kazooie's does.
    desc.two_cores_game_on_core0 = true;

#ifdef TOOIE_NULL_RENDERER
    desc.null_renderer = true;
#endif
    return recomp3ds::run(desc);
}
