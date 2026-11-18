// Projection-group ids (RT64's gEXMatrixGroup) that patches/projection_tagging.c
// gives the game's projections, and the stereo rules (platform/3ds/main_3ds.cpp)
// classify. Plain C: the patches and the host both include it.
//
// id = TOOIE_PROJ_BASE | phase << 4 | kind
//   kind:  what was loaded (TOOIE_PROJ_*)
//   phase: which part of the frame loaded it. func_800A73F4 builds the frame:
//          the 3D scene, then the 2D and the screen effects, one call each;
//          banjotooie.us.toml marks each call (tooie_frame_phase).
#ifndef TOOIE_PROJECTION_IDS_H
#define TOOIE_PROJECTION_IDS_H

#define TOOIE_PROJ_BASE 0x1000

// Kinds.
#define TOOIE_PROJ_PERSP 0      // func_800E44FC: the camera's view-projection
#define TOOIE_PROJ_SKY   1      // ... loaded by the sky draw (func_800BFD6C)
#define TOOIE_PROJ_ORTHO 2      // func_800E42F0: the 2D projection

// Phases: what func_800A73F4 is drawing.
#define TOOIE_PHASE_SCENE      0   // the viewports' scenes, func_800A9AA4, func_800EB51C(3)
#define TOOIE_PHASE_C0984      1   // func_800C0984 (the paused game's picture)
#define TOOIE_PHASE_C9358      2   // func_800C9358
#define TOOIE_PHASE_C0130      3   // func_800C0130
#define TOOIE_PHASE_EB51C_4    4   // func_800EB51C(4)
#define TOOIE_PHASE_FA508      5   // func_800FA508
#define TOOIE_PHASE_B7448      6   // func_800B7448
#define TOOIE_PHASE_C940C      7   // func_800C940C (the transitions)
#define TOOIE_PHASE_LIST_END   8   // func_800E7EF4 (closes the list)
#define TOOIE_PHASE_OUTSIDE    15  // outside func_800A73F4: another frame builder

#define TOOIE_PROJ_ID(phase, kind) (TOOIE_PROJ_BASE | ((phase) << 4) | (kind))

#endif
