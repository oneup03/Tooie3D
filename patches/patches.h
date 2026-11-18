#ifndef TOOIE_PATCHES_H
#define TOOIE_PATCHES_H

#include <ultra64.h>

// A function of the game's that a patch replaces (patches.toml's
// strict_patch_mode checks that the game has it), or one added for others.
#define RECOMP_PATCH __attribute__((section(".recomp_patch")))
#define RECOMP_FORCE_PATCH __attribute__((section(".recomp_force_patch")))
#define RECOMP_EXPORT __attribute__((section(".recomp_export")))

#endif
