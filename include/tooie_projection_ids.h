// Projection-group ids (RT64's gEXMatrixGroup) that the patches give the
// game's projections (patches/projection_tagging.c), and the stereo rules
// (platform/3ds/main_3ds.cpp) classify. Plain C: the patches and the host both
// include it.
//
// A projection the world's camera loads in the 3D scene has its camera's id
// (patches/camera_identity.c), which frame interpolation pairs from frame to
// frame and which changes when the camera is cut:
//   TOOIE_CAM_ID(kind, serial) = 0xA0000000 | kind << 16 | serial
// Every other projection has an id saying where it was loaded:
//   TOOIE_PROJ_ID(phase, kind) = 0x1000 | phase << 4 | kind
// kind is what was loaded, phase the part of the frame func_800A73F4 was
// drawing (patches/frame_draw.c).
#ifndef TOOIE_PROJECTION_IDS_H
#define TOOIE_PROJECTION_IDS_H

// Kinds.
#define TOOIE_PROJ_PERSP 0      // func_800E44FC: the camera's view-projection
#define TOOIE_PROJ_SKY   1      // ... loaded by the sky draw (func_800BFD6C)
#define TOOIE_PROJ_ORTHO 2      // func_800E42F0: the 2D projection
#define TOOIE_PROJ_VIEWMODEL 3  // func_800E44FC for a player's first-person camera: its model
                                // in first person (func_80093E18: the Breegull Blaster's Kazooie)

// Phases: what func_800A73F4 is drawing.
#define TOOIE_PHASE_SCENE      0   // the viewports' scenes (func_800E9F20), func_800A9AA4, func_800EB51C(3)
#define TOOIE_PHASE_C0984      1   // func_800C0984 (the paused game's picture)
#define TOOIE_PHASE_C9358      2   // func_800C9358
#define TOOIE_PHASE_C0130      3   // func_800C0130 (the dialogue text)
#define TOOIE_PHASE_EB51C_4    4   // func_800EB51C(4)
#define TOOIE_PHASE_FA508      5   // func_800FA508 (the HUD)
#define TOOIE_PHASE_B7448      6   // func_800B7448
#define TOOIE_PHASE_C940C      7   // func_800C940C (the transitions)
#define TOOIE_PHASE_LIST_END   8   // func_800E7EF4 (closes the list)
#define TOOIE_PHASE_OUTSIDE    15  // outside func_800A73F4: another frame builder

#define TOOIE_PROJ_BASE 0x1000
#define TOOIE_PROJ_ID(phase, kind) (TOOIE_PROJ_BASE | ((phase) << 4) | (kind))

#define TOOIE_CAM_BASE 0xA0000000u
#define TOOIE_CAM_ID(kind, serial) (TOOIE_CAM_BASE | ((kind) << 16) | (serial))
#define TOOIE_CAM_FIRST(kind) TOOIE_CAM_ID(kind, 0x0001)
#define TOOIE_CAM_LAST(kind) TOOIE_CAM_ID(kind, 0xFFFF)

#endif
