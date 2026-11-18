// Prototypes for the host functions the generated C calls without declaring
// them (banjotooie.us.toml's hook text). Force-included into RecompiledFuncs
// only: on a 32-bit target an implicitly declared function taking ctx->r4 (a
// 64-bit value) gets its arguments wrong.
#ifndef TOOIE_HOST_PROTOS_H
#define TOOIE_HOST_PROTOS_H

#include "recomp.h"

// The originals in RecompiledFuncs must yield to the patched versions in
// RecompiledPatches. Clang's RECOMP_FUNC is weak, which gives that for free;
// GCC's is not, so this header (force-included only into RecompiledFuncs)
// redefines it weak for the originals. The patches keep the strong symbol.
#undef RECOMP_FUNC
#define RECOMP_FUNC __attribute__((weak, noipa, optimize("rounding-math")))

#ifdef __cplusplus
extern "C" {
#endif

// The overlay loader's hooks (recomp_api_3ds.cpp).
void tooie_read_overlay_key(uint8_t* rdram, recomp_context* ctx);
void tooie_overlay_placed(uint8_t* rdram, recomp_context* ctx);
void tooie_overlay_unloading(uint8_t* rdram, recomp_context* ctx);
// A busy-wait's preemption point.
void tooie_preempt_point(uint8_t* rdram, recomp_context* ctx);
// What the frame is drawing, for the projection groups (patches/projection_tagging.c).
void tooie_frame_phase(uint8_t* rdram, recomp_context* ctx, int phase);
void tooie_sky_scope(uint8_t* rdram, recomp_context* ctx, int on);
// The DSP synthesizer's hooks on n_audio (rt64-3ds src/platform/dsp_synth.h).
void recomp3ds_synth_hook(uint8_t* rdram, void* ctx, int which);
int recomp3ds_synth_skip_build(uint8_t* rdram, uint32_t synth, int32_t len, uint32_t list_end);

#ifdef __cplusplus
}
#endif

#endif
