// The cameras' identity, for frame interpolation: each camera the game
// allocates gets a record, and each projection it loads in a viewport's scene
// an id that stays the same from frame to frame until the camera is cut
// (reset, copied over, or updated with a forced jump). RT64 pairs a
// projection with the last frame's of the same id, so an in-between is never
// blended across a cut, which the renderer's own test (a jump in the camera's
// position) can miss.
//
// After Scurvy Dog's camera identity (tools/baseline/guest/camera-candidate:
// camera_lifecycle.c, camera_ncpod.c, camera_internal*.h, camera_emitters.c),
// without its transition views and matrix pools. Its C for the
// functions the decomp has as asm (func_800CA334, func_800CA440,
// func_8010FD08) was checked against that asm; the others are the decomp's.
#include "patches.h"
#include "frame_state.h"

#define CAMERA_RECORDS 8
#define CAMERA_VIEWS 4
#define CAMERA_KINDS 4      // TOOIE_PROJ_PERSP, TOOIE_PROJ_SKY, (ORTHO: none), TOOIE_PROJ_VIEWMODEL

typedef struct {
    u32 camera;     // the game's camera (0x168 bytes, func_800CA334); 0: free
    u16 serial[CAMERA_VIEWS][CAMERA_KINDS];     // 0: none yet since its last cut
    u32 seen[CAMERA_VIEWS][CAMERA_KINDS];       // the frame (epoch) it last had one
} CameraRecord;

static CameraRecord cameras[CAMERA_RECORDS];
static u32 next_serial = 1;

// The backup func_800E41CC makes of the current camera, which func_800E4208
// copies back: not a cut.
static u32 backup_source, backup_copy;

static CameraRecord* camera_find(u32 camera) {
    s32 i;
    if (camera == 0) {
        return NULL;
    }
    for (i = 0; i < CAMERA_RECORDS; i++) {
        if (cameras[i].camera == camera) {
            return &cameras[i];
        }
    }
    return NULL;
}

static void camera_clear(CameraRecord* r) {
    s32 v, k;
    for (v = 0; v < CAMERA_VIEWS; v++) {
        for (k = 0; k < CAMERA_KINDS; k++) {
            r->serial[v][k] = 0;
            r->seen[v][k] = 0;
        }
    }
}

// A cut: the camera's next projections get new ids.
static void camera_cut(u32 camera) {
    CameraRecord* r = camera_find(camera);
    if (r != NULL) {
        camera_clear(r);
    }
}

static void camera_birth(u32 camera) {
    CameraRecord* r = camera_find(camera);
    s32 i;
    if (r == NULL) {
        for (i = 0; i < CAMERA_RECORDS; i++) {
            if (cameras[i].camera == 0) {
                r = &cameras[i];
                break;
            }
        }
    }
    if (r == NULL) {
        return;     // more cameras than records: this one goes without
    }
    r->camera = camera;
    camera_clear(r);
}

u32 tooie_camera_serial(u32 camera, s32 view, u32 kind) {
    CameraRecord* r = camera_find(camera);
    u16 serial;
    if (r == NULL || view < 0 || view >= CAMERA_VIEWS || kind >= CAMERA_KINDS) {
        return 0;
    }
    // A second projection of the same camera, view and kind in one frame (a
    // first-person view loads two) has no partner of its own: none.
    if (r->seen[view][kind] == tooie_frame_epoch) {
        return 0;
    }
    r->seen[view][kind] = tooie_frame_epoch;
    serial = r->serial[view][kind];
    if (serial == 0) {
        serial = (u16)next_serial;
        next_serial = next_serial >= 0xFFFF ? 1 : next_serial + 1;
        r->serial[view][kind] = serial;
    }
    return serial;
}

// ---- the camera's lifecycle (src/core2/1EA3AA0.c)

void* heap_alloc(s32 size);
void heap_free(void* mem);
void* defrag(void* mem);
void aligned4_memcpy(void* dst, void* src, int length);
void func_800CA5F8(void*, f32, f32, f32);
void func_800CA688(void*, f32, f32, f32);
void func_800CA6C0(void*, f32, f32);
void func_800CA6F0(void*, f32);
f32 func_800139F8(f32);
void func_800CA218(void*, f32);
void func_800CA2A8(void*, f32);
s32 func_800CAF34(void*);
s32 func_800CA440(void*);
extern f32 D_80125970;

// @recomp A copy over a camera is a cut, unless it is the backup's restore.
RECOMP_PATCH void func_800CA314(void* dst, void* src) {
    aligned4_memcpy(dst, src, 0x168);
    if (!((u32)dst == backup_source && (u32)src == backup_copy)) {
        camera_cut((u32)dst);
    }
}

// @recomp A new camera's record.
RECOMP_PATCH void* func_800CA334(void) {
    void* camera = heap_alloc(0x168);
    func_800CA440(camera);
    camera_birth((u32)camera);
    return camera;
}

// @recomp A freed camera's record goes.
RECOMP_PATCH void func_800CA364(void* camera) {
    CameraRecord* r = camera_find((u32)camera);
    heap_free(camera);
    if (r != NULL) {
        r->camera = 0;
    }
}

// @recomp A camera the heap moves keeps its record.
RECOMP_PATCH void* func_800CA384(void* camera) {
    CameraRecord* r = camera_find((u32)camera);
    void* moved = defrag(camera);
    if (r != NULL) {
        CameraRecord* other = camera_find((u32)moved);
        if (other != NULL && other != r) {
            other->camera = 0;
        }
        r->camera = (u32)moved;
    }
    return moved;
}

// @recomp A camera's reset is a cut.
RECOMP_PATCH s32 func_800CA440(void* camera) {
    u8* c = (u8*)camera;
    f32 half_angle;
    s32 result;
    func_800CA5F8(camera, 0.0f, 0.0f, 0.0f);
    func_800CA688(camera, 0.0f, 0.0f, 0.0f);
    func_800CA6C0(camera, 1.0f, 10000.0f);
    func_800CA6F0(camera, 1.0f);
    *(f32*)(c + 0xE4) = 40.0f;
    half_angle = 40.0f * 0.5f;
    *(f32*)(c + 0xF4) = 1.0f / func_800139F8(half_angle);
    *(f32*)(c + 0xE8) = D_80125970;
    func_800CA218(camera, half_angle);
    func_800CA2A8(camera, half_angle);
    result = func_800CAF34(camera);
    camera_cut((u32)camera);
    return result;
}

// ---- the current camera's backup (src/core2/1EBCFC0.c)

extern void* D_8012D500;
extern void* D_8012D504;

RECOMP_PATCH void func_800E41CC(void) {
    D_8012D504 = func_800CA334();
    func_800CA314(D_8012D504, D_8012D500);
    // @recomp The restore of this backup is not a cut.
    backup_source = (u32)D_8012D500;
    backup_copy = (u32)D_8012D504;
}

RECOMP_PATCH void func_800E4208(void) {
    func_800CA314(D_8012D500, D_8012D504);
    func_800CA364(D_8012D504);
    D_8012D504 = NULL;
    backup_source = 0;
    backup_copy = 0;
}

// ---- a camera wrapper's forced update (1EE92B0)

s32 func_8010FC38(void*);

// @recomp The update with the jump flag (+0x19) set moves the camera straight
// to its target: a cut of the wrapper's camera (+0).
RECOMP_PATCH s32 func_8010FD08(void* wrapper) {
    u8* w = (u8*)wrapper;
    s32 result;
    w[0x19] = 1;
    result = func_8010FC38(wrapper);
    camera_cut(*(u32*)w);
    w[0x19] = 0;
    return result;
}

// ---- pod cameras (the ncpod overlay): a camera switched to a pod (a
// dialogue's, a user camera's, a fixed position's) is placed on it the next
// time the pod is applied: a cut, as Scurvy Dog's camera_ncpod.c has it.

#define PODS 8
static u32 pod_pending[PODS];   // pod states switched to a mode, not yet applied

// Hooked at ncpod_entrypoint_12's entry: the pod `state` switches to `mode`
// (1 dialogue, 2 user camera, 3 fixed position; anything else cancels).
void tooie_pod_mode(u32 state, u32 mode) {
    s32 i, free_slot = -1;
    mode &= 0xFF;
    for (i = 0; i < PODS; i++) {
        if (pod_pending[i] == state) {
            pod_pending[i] = 0;
        }
        if (pod_pending[i] == 0 && free_slot < 0) {
            free_slot = i;
        }
    }
    if (mode >= 1 && mode <= 3 && free_slot >= 0 && state != 0) {
        pod_pending[free_slot] = state;
    }
}

// Hooked in ncpod_entrypoint_14 after func_8010FE14 has placed the camera
// wrapper's camera (the wrapper's first word) on the pod `state`.
void tooie_pod_applied(u32 state, u32 wrapper) {
    s32 i;
    for (i = 0; i < PODS; i++) {
        if (state != 0 && pod_pending[i] == state) {
            pod_pending[i] = 0;
            if (wrapper >= 0x80000000u && wrapper < 0x80800000u && (wrapper & 3) == 0) {
                camera_cut(*(u32*)wrapper);
            }
        }
    }
}
