// Tooie3D: Banjo-Tooie recompiled, the Nintendo 3DS entry point.
//
// The game's identity, its RSP microcode, its overlays, the buttons, the
// threads' names, the stereo classification, the HUD on the touch screen,
// the DSP synthesizer and the settings menu's options.
#include <atomic>
#include <cinttypes>
#include <cstdio>
#include <string>

extern "C" {
#include <3ds/types.h>
#include <3ds/services/hid.h>
#include <3ds/services/apt.h>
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
// them, the patches read them (tooie_option, recomp_api_3ds.cpp). Their
// defaults are build_options'; the rest are off.
int g_tooie_options[TOOIE_OPT_COUNT] = {};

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
// The Breegull Blaster on an Old 3DS, which has no C-Stick (its Strafe
// controls, tooie_set_blaster_buttons): the face buttons are the C buttons,
// which turn (Y left, A right) and look (X up, B down) while the Circle Pad
// walks and strafes; A and B move to the D-pad's up and down and to two
// buttons on the touch screen (kBlasterTouch). A New 3DS keeps kButtons, the
// C-Stick turning and looking.
const ButtonMap kBlasterButtonsOld3ds[] = {
    { KEY_DUP, N64_A }, { KEY_DDOWN, N64_B }, { KEY_L, N64_Z }, { KEY_R, N64_R }, { KEY_START, N64_START },
    { KEY_X, N64_CUP }, { KEY_B, N64_CDOWN },
    { KEY_ZL | KEY_DLEFT | KEY_Y, N64_CLEFT }, { KEY_ZR | KEY_DRIGHT | KEY_A, N64_CRIGHT },
};
const recomp3ds::TouchButton kBlasterTouch[] = {
    { "A", N64_A, N64_A, true },
    { "B", N64_B, N64_B, true },
};
// Tap R on Camera: eggs switched from the touch screen, by the N64's D-pad
// up, which the game never reads (patches/tap_r.c).
const recomp3ds::TouchButton kEggTouch[] = {
    { "Switch eggs", N64_DUP, 0 },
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
// The first-person egg aim's reticle (baeggcursor_entrypoint_1: sprite
// 0x64E, a 32x32 CI4 drawn as orthographic triangles), placed at the depth
// under it as it moves across the screen (RenderDesc::aim_texture_hashes;
// debug10's capture of Witchyworld's Saucer of Peril).
const uint64_t kAimTextures[] = { 0x5462cdbfd227e153ull };
const rt64_3ds::TexShape kAimShapes[] = { { 32, 32, 2, 0 } };

const rt64_3ds::StereoRule kStereoRules[] = {
    { TOOIE_CAM_FIRST(TOOIE_PROJ_PERSP), TOOIE_CAM_LAST(TOOIE_PROJ_PERSP), ProjKind::Perspective, StereoClass::World },
    { TOOIE_PROJ_ID(TOOIE_PHASE_SCENE, TOOIE_PROJ_PERSP), TOOIE_PROJ_ID(TOOIE_PHASE_SCENE, TOOIE_PROJ_PERSP),
      ProjKind::Perspective, StereoClass::World },
    { TOOIE_CAM_FIRST(TOOIE_PROJ_SKY), TOOIE_CAM_LAST(TOOIE_PROJ_SKY), ProjKind::Perspective, StereoClass::Infinity },
    // A player's first-person model, by its own camera (RenderDesc::view_model_conv).
    { TOOIE_CAM_FIRST(TOOIE_PROJ_VIEWMODEL), TOOIE_CAM_LAST(TOOIE_PROJ_VIEWMODEL), ProjKind::Perspective, StereoClass::ViewModel },
    { TOOIE_PROJ_ID(TOOIE_PHASE_SCENE, TOOIE_PROJ_VIEWMODEL), TOOIE_PROJ_ID(TOOIE_PHASE_SCENE, TOOIE_PROJ_VIEWMODEL),
      ProjKind::Perspective, StereoClass::ViewModel },
    { TOOIE_PROJ_ID(TOOIE_PHASE_SCENE, TOOIE_PROJ_SKY), TOOIE_PROJ_ID(TOOIE_PHASE_SCENE, TOOIE_PROJ_SKY),
      ProjKind::Perspective, StereoClass::Infinity },
    { TOOIE_PROJ_ID(TOOIE_PHASE_C940C, 0), TOOIE_PROJ_ID(TOOIE_PHASE_C940C, 0xF),
      ProjKind::Any, StereoClass::None },
    { TOOIE_PROJ_ID(TOOIE_PHASE_C0984, 0), TOOIE_PROJ_ID(TOOIE_PHASE_LIST_END, 0xF),
      ProjKind::Any, StereoClass::Hud },
};

// The touch-screen HUD's background (RenderDesc::hud_bottom_background):
// Banjo-Kazooie's port's darkened jiggy-puzzle image, 320x240 RGB565
// (CMakeLists.txt).
__asm__(".section .rodata\n.balign 4\ntooie_hud_background:\n.incbin \"" TOOIE_HUD_BACKGROUND "\"\n.previous\n");
extern "C" const uint16_t tooie_hud_background[320 * 240];

// The game's own options (include/tooie_options.h), read by the patches
// through tooie_option() (recomp_api_3ds.cpp): quality of life on the Game
// page, the camera on the Controls page, the language, the warp, the Talon
// Trot's rows and the cheats on the Mods page.
const char* const kOffOn[] = { "Off", "On" };
const char* const kTextSpeedNames[] = { "Normal", "Twice", "4 times", "Page at once" };
const char* const kTrotNames[] = { "Hold", "Toggle" };
const char* const kInvertNames[] = { "Off", "Left/right", "Up/down", "Both" };
const char* const kAnalogCameraNames[] = { "Off", "Turn", "Free" };
const char* const kModelNames[] = { "Full", "Low" };
const char* const kBlasterNames[] = { "Strafe", "Original" };
const char* const kTapRNames[] = { "Switch eggs", "Camera" };

// The game's touch buttons: the Breegull Blaster's while they are on (there
// R switches eggs), else Tap R's.
std::atomic<bool> g_blaster_buttons{ false };
void update_touch_buttons() {
    if (g_blaster_buttons.load()) recomp3ds::touch_pad_set_buttons(kBlasterTouch, sizeof(kBlasterTouch) / sizeof(kBlasterTouch[0]));
    else if (g_tooie_options[TOOIE_OPT_TAP_R] == 1) recomp3ds::touch_pad_set_buttons(kEggTouch, sizeof(kEggTouch) / sizeof(kEggTouch[0]));
    else recomp3ds::touch_pad_set_buttons(nullptr, 0);
}
void on_tap_r(int) {
    update_touch_buttons();
}

// The analog camera turns from the C-Stick's left and right itself
// (patches/analog_camera.c): they press no C buttons while it is on.
void on_analog_camera(int v) {
    recomp3ds::input_set_cstick_sides(v == 0);
}
// The gyroscope only while the Gyro aim row is on (it costs power); the
// patches take its turn only while they aim (tooie_gyro).
void on_gyro_aim(int percent) {
    recomp3ds::input_set_gyro(percent > 0);
}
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
    { "text_speed", "Text speed", 0, 3, &g_tooie_options[TOOIE_OPT_TEXT_SPEED], kTextSpeedNames },
    // The Controls page: the camera, on a New 3DS (an Old 3DS has no
    // C-Stick): the C-Stick turning it (patches/analog_camera.c, Scurvy
    // Dog's) or orbiting it (patches/free_camera.c, Banjo Re-Tooie's), and
    // aiming in first person either way. Third person's camera inverted on
    // both: left/right also turns C-Left's and C-Right's the other way,
    // up/down is the free camera's tilt (so an Old 3DS has left/right
    // alone, build_options); first person's aim inverted from either stick.
    { "analog_camera", "Analog camera", 0, 2, &g_tooie_options[TOOIE_OPT_ANALOG_CAMERA], kAnalogCameraNames,
      on_analog_camera, PageControls, 1, nullptr, nullptr, true },
    { "invert_camera", "Invert 3rd-person camera", 0, 3, &g_tooie_options[TOOIE_OPT_INVERT_CAMERA], kInvertNames,
      nullptr, PageControls },
    { "invert_aim", "Invert 1st-person aim", 0, 3, &g_tooie_options[TOOIE_OPT_INVERT_AIM], kInvertNames, nullptr,
      PageControls },
    // R in third person (patches/tap_r.c): the game's, where a tap switches
    // eggs and a hold puts the camera behind Banjo, or the camera at once,
    // the eggs switched in first person and from the touch screen.
    { "tap_r", "Tap R", 0, 1, &g_tooie_options[TOOIE_OPT_TAP_R], kTapRNames, on_tap_r, PageControls },
    // Aiming by turning the console (DK64's row): first person, the
    // Breegull Blaster and the egg cursor's rides, in percent of the
    // console's turn. The gyro follows the console whatever Invert says.
    { "gyro_aim", "Gyro aim", 0, 500, &g_tooie_options[TOOIE_OPT_GYRO_AIM], nullptr, on_gyro_aim, PageControls, 25,
      "%", "Off" },
    // The Breegull Blaster's controls (patches/aim_controls.c): Strafe, the
    // Circle Pad walks and strafes and the C-Stick (or C buttons) turns and
    // looks; on an Old 3DS the face buttons are its C buttons there
    // (kBlasterButtonsOld3ds). Original: the game's, the stick turning.
    { "blaster_controls", "Breegull Blaster", 0, 1, &g_tooie_options[TOOIE_OPT_BLASTER_CONTROLS], kBlasterNames,
      nullptr, PageControls },
    // The Mods page: first the game's text, from the next time it loads it
    // (the next conversation, menu or area); then the warp, a one-shot (back
    // to "-" once the game has warped, or could not; patches/game_tick.c).
    { "language", "Language", 0, 3, &g_tooie_options[TOOIE_OPT_LANGUAGE], kLanguageNames, nullptr, PageMods },
    { "warp", "Warp to", 0, kWarpCount, &g_tooie_options[TOOIE_OPT_WARP], kWarpNames, nullptr, PageMods },
    // The Talon Trot (patches/talon_trot.c): Toggle (Scurvy Dog's: Z again
    // stops it), and its squawk muted (PunishedBigs' Quiet Talon Trot, as in
    // BanjoRecomp3D).
    { "talon_trot_toggle", "Talon Trot", 0, 1, &g_tooie_options[TOOIE_OPT_TROT_TOGGLE], kTrotNames,
      nullptr, PageMods },
    { "quiet_trot", "Quiet Talon Trot", 0, 1, &g_tooie_options[TOOIE_OPT_QUIET_TROT], kOffOn, nullptr, PageMods },
    { "cheat_glowbos", "Infinite Glowbos", 0, 1, &g_tooie_options[TOOIE_OPT_INF_GLOWBOS], kOffOn, nullptr, PageMods },
    { "cheat_all_moves", "All moves learned", 0, 1, &g_tooie_options[TOOIE_OPT_ALL_MOVES], kOffOn, nullptr, PageMods },
    // Distances, for speed (patches/distance.c): the models' and props'
    // cut-offs in percent of the game's ("Game": its own; from 50%), and a
    // cut-off for the level's own geometry, which has none, in the game's
    // units ahead of the camera (from 3000), a fade into the sky always
    // hiding it.
    { "draw_distance_pct", "Draw distance", 0, 200, &g_tooie_options[TOOIE_OPT_DRAW_DISTANCE], nullptr,
      nullptr, PageGame, 10, "%", "Game", false, 50 },
    { "level_cutoff", "Level cut-off", 0, 30000, &g_tooie_options[TOOIE_OPT_LEVEL_CUTOFF], nullptr,
      nullptr, PageGame, 1000, nullptr, "Off", false, 3000 },
    // Low: Banjo and Kazooie by multiplayer's model, at the better of its
    // two levels (patches/low_models.c; BanjoRecomp3D's row).
    { "models", "Models", 0, 1, &g_tooie_options[TOOIE_OPT_LOW_MODELS], kModelNames, nullptr, PageGame },
};
constexpr int kFixedCount = sizeof(kFixedOptions) / sizeof(kFixedOptions[0]);

// The rows: the fixed ones, then a row per Cheato code (key "cheato_<code>",
// label "Cheato: <CODE>"), built at start.
MenuOption g_options[kFixedCount + kCheatoCount];
std::string g_cheato_keys[kCheatoCount], g_cheato_labels[kCheatoCount];

void build_options() {
    // The game's rows' defaults (settings.ini overrides): the free camera,
    // first person's aim inverted up and down; the rest off, the distances
    // the game's own.
    g_tooie_options[TOOIE_OPT_ANALOG_CAMERA] = 2;
    g_tooie_options[TOOIE_OPT_INVERT_AIM] = 2;
    const bool european = tooie_language::init("sdmc:/3ds/Tooie3D");
    bool is_new_3ds = false;
    APT_CheckNew3DS(&is_new_3ds);
    for (int i = 0; i < kFixedCount; i++) {
        g_options[i] = kFixedOptions[i];
        if (g_options[i].value == &g_tooie_options[TOOIE_OPT_LANGUAGE] && !european) {
            g_options[i].names = kLanguageNamesNoRom;
        }
        // An Old 3DS's camera has no tilt to invert: Off or Left/right.
        if (g_options[i].value == &g_tooie_options[TOOIE_OPT_INVERT_CAMERA] && !is_new_3ds) {
            g_options[i].hi = 1;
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

// Defaults for the library's rows, as BanjoRecomp3D's (the user's settings
// on the console, 2026-11-20); settings.ini, once written, keeps what the
// player chose.
const MenuDefault kDefaults[] = {
    { "separation", 50 },               // 3D depth
    { "convergence_tenths", 100 },      // 10.0
    { "stick_deadzone", 15 },           // percent
    { "cstick_deadzone", 20 },          // percent
    // C-Up is Banjo's first person: the C-Stick's up doesn't enter it (X and
    // D-pad up still press C-Up); its up tilts the free camera anyway.
    { "cstick_up", 0 },
    { "tap_r", 1 },                     // the camera behind Banjo at once
    { "gyro_aim", 200 },                // percent, as DK64's
    // An Old 3DS: the distances the user tried there (2026-11-20, 25
    // minutes of the game's demos and a few of play at 60% and 4000, the
    // game's 20 fps held 90% of the time), the cut-off since moved out to
    // 6000 (the user, 2026-11-28); a New 3DS keeps the game's own.
    { "draw_distance_pct", 60, MenuDefault::Old3dsOnly },
    { "level_cutoff", 6000, MenuDefault::Old3dsOnly },
    // The lighter Banjo and Kazooie on an Old 3DS (the Models row).
    { "models", 1, MenuDefault::Old3dsOnly },
};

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

// The Breegull Blaster's buttons (recomp_api_3ds.cpp's tooie_shooter_buttons):
// on an Old 3DS its own map while its Strafe controls run, the game's
// otherwise; a New 3DS's buttons stay as they are.
void tooie_set_blaster_buttons(bool on) {
    static bool is_new_3ds = [] { bool n = false; APT_CheckNew3DS(&n); return n; }();
    static int last = -1;
    if (is_new_3ds || (int)on == last) return;
    last = on;
    if (on) {
        recomp3ds::input_set_map(kBlasterButtonsOld3ds, sizeof(kBlasterButtonsOld3ds) / sizeof(kBlasterButtonsOld3ds[0]));
    }
    else {
        recomp3ds::input_set_map(kButtons, sizeof(kButtons) / sizeof(kButtons[0]));
    }
    g_blaster_buttons.store(on);
    update_touch_buttons();
    fprintf(stderr, "Banjo-Tooie: Breegull Blaster buttons %s\n", on ? "on" : "off");
}

int main(int argc, char** argv) {
    (void)argc; (void)argv;

    recomp3ds::GameDesc desc{};
    // sdmc:/3ds/Tooie3D/BanjoTooie.z64
    desc.game_id = u8"BanjoTooie";
    desc.sd_dir = "Tooie3D";
    // The ROM's header code, US. The European ROM the translations are read
    // from (tooie_language.cpp) sits in the same folder under the same
    // internal name: this tells the ROM finder the two apart.
    desc.rom_code = "NB7E";
    desc.rom_extra_code = "NB7P";
    desc.rom_extra_use = "only for the translations";
    desc.rom_hint = "Needs Banjo-Tooie for the N64, USA version, 32 MB: a .z64, .v64 or .n64 file, extracted from any zip.";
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
    desc.menu_defaults = kDefaults;
    desc.menu_default_count = sizeof(kDefaults) / sizeof(kDefaults[0]);

    desc.render.game_name = "Banjo-Tooie";
    // The game's framebuffer (lib/bt-decomp/include/gfx.h).
    desc.render.vi_width = 304;
    desc.render.vi_height = 228;
    // The text is point sampled, and 228 rows on the screen's 240 drew some of
    // its rows and columns twice.
    desc.render.smooth_scaled_text = true;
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
    // That shadow, drawn in the eyes instead of an image: the silhouette is
    // a decal against the frame's depth, so on the N64 a rock or a step in
    // its way cuts it; as an image it lay across them.
    desc.render.shadow_mask_image = 0x3AB540;
    desc.render.rules = kStereoRules;
    desc.render.rule_count = sizeof(kStereoRules) / sizeof(kStereoRules[0]);
    desc.render.unclassified_persp = StereoClass::None;
    desc.render.unclassified_ortho = StereoClass::Hud;
    desc.render.hud_k_persp = 1.5455f;     // Banjo-Kazooie's perspective HUD shift
    // The Breegull Blaster's Kazooie (w 0.5-1 in its camera's units): a
    // little behind its far end, the beak by the screen's centre, so it sits
    // just out of the screen (1.1 suited the owner on the console). The 3D
    // page's row moves it (settings.ini view_model_conv_tenths).
    desc.render.view_model_conv = 1.1f;
    desc.render.view_model_row = "Gun convergence";
    // The 3D page's Aiming eye row: the eye that sees the frame as the N64
    // drew it while aiming (the crosshair, Egg Aim, the Breegull Blaster),
    // where Kazooie and the eggs she fires line up with the crosshair.
    desc.render.aim_eye_row = "Aiming eye";
    desc.render.aim_texture_hashes = kAimTextures;
    desc.render.aim_texture_count = sizeof(kAimTextures) / sizeof(kAimTextures[0]);
    desc.render.aim_texture_shapes = kAimShapes;
    desc.render.aim_texture_shape_count = sizeof(kAimShapes) / sizeof(kAimShapes[0]);
    // The HUD's counters on the touch screen (patches/hud_screen.c marks
    // them), the Game page's HUD row choosing, over Banjo-Kazooie's
    // background.
    desc.render.hud_on_bottom_supported = true;
    desc.render.hud_bottom_background = tooie_hud_background;
    // The player's touch buttons (the Controls page) there: the right half
    // (x 176..319, y 56..199), below the honeycombs and the air, the other
    // counters in a grid on the left (patches/hud_screen.c).
    desc.touch_area_hud = { 22, 7, 18, 18 };
    // "60 interp." on the Frame rate row: in-between frames from the
    // projections' groups (patches/projection_tagging.c; a camera's id
    // changes when it is cut), the models' and bones' groups
    // (patches/model_identity.c) and the game's rate (patches/frame_draw.c).
    // Not the default: the game's own rate is (the Frame rate row). The in-betweens draw into eye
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
    // On an Old 3DS the 80MB CIA's heap (52.7 MB) holds the 32 MB ROM beside
    // 12 MB of RDRAM (CMakeLists.txt) and the rest: 28 minutes of the
    // demos and play with the ROM held peaked at 48.6 MB in use, 3.6 MB
    // beyond the ROM and RDRAM (2026-11-20), so 6 MB of room. A .3dsx in the
    // Homebrew Launcher's 64 MB streams it. Streamed, the cache is 16 MB:
    // at the library's 2 MB the opening cinematic read 244 MB of the ROM in
    // 11 minutes and waited 86 s for the card.
    desc.rom_room_mb = 6;
    desc.rom_cache_mb = 16;

    // With two cores (an Old 3DS) the game takes core 1's share and the
    // renderer, the audio task and the synth core 0, which the application
    // has whole: the renderer is the larger load there. Measured on an Old
    // 3DS over the same 25 minutes of the game's demos (2026-11-20/21, draw
    // distance 60%, cut-off 4000): the game's 20 fps was met 90% of the
    // time and its 30 fps 33%. With the game on core 0 and the renderer on
    // core 1, core 1 ran at 85-93% (the opening cinematic); with the lists'
    // read on core 0 beside the game (two_cores_read_on_game_core), 83% and
    // 13%, core 0 full: Tooie's game works through each list's read, unlike
    // Banjo-Kazooie's. Those two made more of the audio (seconds with an
    // underrun 6% against 17.5%). settings.ini's dbg_cores=2 tries the game
    // on core 0.
    desc.two_cores_game_on_core0 = false;

#ifdef TOOIE_NULL_RENDERER
    desc.null_renderer = true;
#endif
    return recomp3ds::run(desc);
}
