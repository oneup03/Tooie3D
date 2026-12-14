// The game's own options on the 3DS menu (platform/3ds/main_3ds.cpp's rows,
// kept in settings.ini), which the patches read through tooie_option()
// (patches/options.h). Plain C: the patches and the host both include it.
#ifndef TOOIE_OPTIONS_H
#define TOOIE_OPTIONS_H

enum TooieOption {
    // Quality of life (patches/game_tick.c, patches/text_speed.c,
    // patches/talon_trot.c).
    TOOIE_OPT_TEXT_SPEED,       // 0 normal, 1 twice, 2 four times, 3 a page at once
    TOOIE_OPT_TROT_TOGGLE,      // 1: Z again stops the Talon Trot (0: it lasts while Z is held)
    TOOIE_OPT_QUIET_TROT,       // 1: no squawk from Kazooie on the Talon Trot's and the Wading Boots' steps
    // The camera (patches/analog_camera.c).
    TOOIE_OPT_ANALOG_CAMERA,    // the C-Stick: 1 turns the camera, 2 the free camera (patches/free_camera.c); aims in first person
    TOOIE_OPT_INVERT_CAMERA,    // third person's camera inverted: 1 left/right (the C buttons' and the C-Stick's), 2 up/down (the free camera's), 3 both
    TOOIE_OPT_INVERT_AIM,       // first person's aim inverted: 1 left/right, 2 up/down, 3 both
    TOOIE_OPT_TAP_R,            // a tap of R in third person: 0 the game's, the next eggs; 1 the camera behind Banjo (patches/tap_r.c)
    // Aiming by turning the console (tooie_gyro): percent of its turn, 0 off.
    TOOIE_OPT_GYRO_AIM,
    // The Breegull Blaster (patches/aim_controls.c): 0 the stick walks and
    // strafes, the C-Stick and C buttons turn and look; 1 the game's own.
    TOOIE_OPT_BLASTER_CONTROLS,
    TOOIE_OPT_WARP,             // 0, else a place of TOOIE_WARP_PLACES + 1: warps there, then back to 0
    // The game's text (patches/language.c): 0 the game's English, 1 French,
    // 2 German, 3 Spanish, Rare's own from the player's European ROM.
    TOOIE_OPT_LANGUAGE,
    // Cheats (patches/cheats.c).
    TOOIE_OPT_INF_GLOWBOS,      // (NESTKING has the eggs and feathers)
    TOOIE_OPT_ALL_MOVES,        // every move counts as learned (the save keeps its own)
    // Distances (patches/distance.c), for speed: 0 the game's own.
    TOOIE_OPT_DRAW_DISTANCE,    // the models', the cubes' props' and the sprites' cut-offs, in percent
    TOOIE_OPT_LEVEL_CUTOFF,     // the level's own geometry: a cut-off in the game's units along the view, 0 none
    TOOIE_OPT_LOW_MODELS,       // 1: Banjo and Kazooie by multiplayer's model (patches/low_models.c)
    TOOIE_OPT_CHEATO_FIRST,     // the Code Chamber's codes, in TOOIE_CHEATOS' order
    TOOIE_OPT_COUNT = TOOIE_OPT_CHEATO_FIRST + 11,
};

// The Cheato codes: the menu's name, and the game flag that has it on
// (decomp include/gameflags.h; ReTooie's progress_cheats.cpp).
#define TOOIE_CHEATOS(X) \
    X("FEATHERS", 0x534) X("EGGS", 0x535) X("FALLPROOF", 0x536) X("HONEYBACK", 0x537) \
    X("JUKEBOX", 0x538) X("GETJIGGY", 0x539) X("SUPERBANJO", 0x53A) X("SUPERBADDY", 0x53B) \
    X("HONEYKING", 0x53C) X("NESTKING", 0x53D) X("HOMING", 0x5A3)

// What Banjo-Kazooie's save has of Stop 'n' Swop (tooie_stop_n_swop_items):
// the items Tooie has a place for.
#define TOOIE_SWOP_BLUE_EGG 1
#define TOOIE_SWOP_PINK_EGG 2
#define TOOIE_SWOP_ICE_KEY 4

// The level warp's places: the menu's name (12 characters), the map and its
// exit (ReTooie's level_warp_places.inc): Spiral Mountain, the Isle o' Hags'
// areas and each world's entrance.
#define TOOIE_WARP_PLACES(X) \
    X("Spiral Mtn", 0x0AF, 0) X("Jinjo Vlg", 0x142, 0) X("Wooded Holl.", 0x14F, 0) \
    X("Plateau", 0x152, 0) X("Pine Grove", 0x154, 0) X("Cliff Top", 0x155, 0) \
    X("Wasteland", 0x15A, 0) X("Quagmire", 0x15C, 0) X("Mayahem", 0x0B8, 0) \
    X("Glitter Gul.", 0x0C7, 0) X("Witchyworld", 0x0D6, 0) X("Jolly Roger", 0x1A7, 0) \
    X("Terrydactyl", 0x112, 0) X("Grunty Ind.", 0x100, 0) X("Hailfire", 0x127, 0) \
    X("Cloud Cuckoo", 0x136, 0) X("Cauldron Kp.", 0x15D, 0)

#endif
