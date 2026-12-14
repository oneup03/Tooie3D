// The models' identity, for frame interpolation: each model the game draws
// through its model renderer (func_800DE498) gets an RT64 matrix group id
// for its root, and each of its bones the root's id plus 1 + its skeleton
// bone, so RT64 pairs every bone with the same bone of the last frame
// instead of the closest-looking matrix (which tears a character's limbs).
// Numbered by skeleton bone rather than by the walk (as Banjo-Kazooie's and
// Scurvy Dog's are), a bone keeps its id when a selector draws other parts
// before it, without reserving every alternative's span (Vidanox's port
// keys its player's bones the same way).
// An actor's id comes from when it was created (a reused actor slot does not
// inherit the last actor's motion), the player's from its roster slot (Banjo
// and Kazooie apart keep their own).
//
// After Scurvy Dog's shared pipeline (tools/baseline/guest/silo-candidate:
// bk_pipeline.c, draw_boundaries.c, bone_handler.c, render_bridge.c), itself
// adapted from Banjo-Kazooie's recompilation (transform_tagging.c,
// marker_transform_tagging.c), without its float vertex streams, selector
// continuity, shadow, menu and backpack owners. Its C for the functions the
// decomp has as asm (func_800EBED4, func_800DCF48) was checked against that
// asm; func_80101808 and func_800DE448 are the decomp's.
#include "patches.h"
#include "common.h"
#include "rt64_extended_gbi.h"
#include "frame_state.h"

// ---- ids: 256 per model sample (a draw in one viewport and render pass)

#define IDS_PER_SAMPLE 256u
#define VIEWS 4u
#define PHASES 7u
#define OWNER_STRIDE (VIEWS * PHASES * IDS_PER_SAMPLE)
#define PLAYER_SLOTS 8u
#define PLAYER_ATTACHMENTS 16u      // 0 its own draw, 1..7 nested; 8 the second draw, 9..15 nested
#define PLAYER_SECOND 8u
#define PLAYER_ID_START 0x20000000u
#define ACTOR_ATTACHMENTS 4u        // 0 its own draw, 1..3 nested
#define ACTOR_ID_START 0x50000000u
#define ACTOR_ID_END 0x90000000u
#define ACTOR_GENERATIONS ((ACTOR_ID_END - ACTOR_ID_START) / (ACTOR_ATTACHMENTS * OWNER_STRIDE))

#define OWNER_NONE 0u
#define OWNER_ACTOR 1u
#define OWNER_PLAYER 2u

#define SCOPE_DEPTH 8u
#define ROOT_DEPTH 8u
#define DRAW_DEPTH 8u

typedef struct {
    u32 kind, birth, view, phase, base_attachment, attachments, own_draw_pending;
} Owner;

static Owner owner;
static u32 cur_id;              // the model being drawn's id, 0: none
// Added to the bones' ids of a player's draw: which of his models it is. Banjo
// and Kazooie have one for near and one for far (low_models.c), whose bones are
// numbered their own ways: under the same ids, a change of model drew the
// frame in between with limbs on their way to others' places.
static u32 bone_variant;
#define BONE_VARIANT 0x100000u  // past every player id (PLAYER_ID_START + 0xE0000)
void tooie_player_level(s32 asset);     // low_models.c

static struct { u32 prev_id, nested; Owner prev; } scopes[SCOPE_DEPTH];
static u32 scope_depth;

static u32 root_pushed[ROOT_DEPTH];     // a root group was pushed
static u32 root_depth;

static u32 draw_roots[DRAW_DEPTH];  // root_depth at each func_800DE448 entry
static u32 draw_depth;

s32 func_800A89F8(void);    // the viewport being drawn
s32 func_800EB854(void);    // the render pass

static u32 actor_id(u32 birth, u32 attachment, u32 view, u32 phase) {
    if (birth == 0 || attachment >= ACTOR_ATTACHMENTS || view >= VIEWS || phase >= PHASES) {
        return 0;
    }
    return ACTOR_ID_START + ((birth - 1) % ACTOR_GENERATIONS) * ACTOR_ATTACHMENTS * OWNER_STRIDE +
        attachment * OWNER_STRIDE + (view * PHASES + phase) * IDS_PER_SAMPLE;
}

static u32 player_id(u32 slot, u32 attachment, u32 view, u32 phase) {
    if (slot >= PLAYER_SLOTS || attachment >= PLAYER_ATTACHMENTS || view >= VIEWS || phase >= PHASES) {
        return 0;
    }
    return PLAYER_ID_START + slot * PLAYER_ATTACHMENTS * OWNER_STRIDE +
        attachment * OWNER_STRIDE + (view * PHASES + phase) * IDS_PER_SAMPLE;
}

static int guest_ptr(u32 p, u32 size) {
    return p >= 0x80000000u && p <= 0x80800000u - size && (p & 3) == 0;
}

// Called as the frame starts (frame_draw.c).
void tooie_model_frame_begin(void) {
    owner.kind = OWNER_NONE;
    owner.own_draw_pending = 0;
    cur_id = 0;
    bone_variant = 0;
    scope_depth = 0;
    root_depth = 0;
    draw_depth = 0;
}

// ---- owner scopes: the id in force saved, and put back at the scope's end

static u32 scope_open(u32 nested) {
    if (scope_depth >= SCOPE_DEPTH) {
        return 0;
    }
    scopes[scope_depth].prev_id = cur_id;
    scopes[scope_depth].nested = nested;
    scopes[scope_depth].prev = owner;
    scope_depth++;
    return scope_depth;
}

static void scope_end(u32 token) {
    u32 attachments;
    if (token == 0 || token != scope_depth) {
        return;
    }
    attachments = owner.attachments;
    cur_id = scopes[token - 1].prev_id;
    owner = scopes[token - 1].prev;
    // An attachment's scope leaves its owner's count, so the next one advances.
    if (scopes[token - 1].nested) {
        owner.attachments = attachments;
    }
    owner.own_draw_pending = 0;
    scope_depth = token - 1;
}

// ---- actors: a creation stamp per actor descriptor (D_80132ED0, 200 x 0x30)

#define DESCRIPTORS 200
#define DESCRIPTOR_SIZE 0x30

extern u8 D_80132ED0[];
extern u8 D_80135450[];     // the descriptors in use, a bit each
static u32 births[DESCRIPTORS];
static u32 birth_cursor = 1;

static u32 actor_birth(u32 actor) {
    u32 descriptor, offset, slot;
    if (!guest_ptr(actor, 4)) {
        return 0;
    }
    descriptor = *(u32*)actor;
    offset = descriptor - (u32)D_80132ED0;
    if (descriptor < (u32)D_80132ED0 || offset >= DESCRIPTORS * DESCRIPTOR_SIZE || offset % DESCRIPTOR_SIZE != 0) {
        return 0;
    }
    slot = offset / DESCRIPTOR_SIZE;
    if (!(D_80135450[slot >> 3] & (0x80 >> (slot & 7)))) {
        return 0;
    }
    return births[slot];
}

static u32 owner_actor(u32 actor, u32 own_draw_pending) {
    u32 birth, view, phase, id, token;
    if ((birth = actor_birth(actor)) == 0) {
        return 0;
    }
    view = (u32)func_800A89F8();
    phase = (u32)func_800EB854();
    id = actor_id(birth, 0, view, phase);
    if (id == 0 || (token = scope_open(0)) == 0) {
        return 0;
    }
    owner.kind = OWNER_ACTOR;
    owner.birth = birth;
    owner.view = view;
    owner.phase = phase;
    owner.base_attachment = 0;
    owner.attachments = 0;
    owner.own_draw_pending = own_draw_pending;
    cur_id = id;
    return token;
}

void* func_800EBD78(void);
s32 func_800EC854(void);
void func_800EBB50(void);
void func_800EBE74(void*, void*, s32);
void _bzero(void*, s32);   // libultra's bzero

// @recomp A new actor descriptor: its creation stamp.
RECOMP_PATCH void* func_800EBED4(void* arg0, s32 arg1, s32 arg2, s32 arg3) {
    u8* descriptor = (u8*)func_800EBD78();
    u32 serial, offset;
    _bzero(descriptor, 0x30);
    serial = (u32)func_800EC854();
    *(u16*)(descriptor + 0x12) = (u16)((serial << 1) | (*(u16*)(descriptor + 0x12) & 1));
    *(u16*)(descriptor + 0x24) = (u16)(((u32)arg2 << 6) | (*(u16*)(descriptor + 0x24) & 0x3F));
    descriptor[0x13] = (u8)(((u32)arg3 & 1) | (descriptor[0x13] & 0xFE));
    *(u32*)(descriptor + 8) = (u32)func_800EBB50;
    descriptor[0x2A] |= 2;
    // @recomp The stamp, before the descriptor is published.
    offset = (u32)descriptor - (u32)D_80132ED0;
    if ((u32)descriptor >= (u32)D_80132ED0 && offset < DESCRIPTORS * DESCRIPTOR_SIZE && offset % DESCRIPTOR_SIZE == 0) {
        births[offset / DESCRIPTOR_SIZE] = birth_cursor;
        birth_cursor = birth_cursor >= 0xFFFFFFF0u ? 1 : birth_cursor + 1;
    }
    func_800EBE74(arg0, descriptor, arg1);
    return descriptor;
}

void func_800DF47C(s32 (*)(Actor*), Actor*);
f32* func_801027F4(Actor*);
f32* func_801018D8(Actor*);
s32 func_8010347C(void*);
void* func_800DE448(f32*, f32*, f32, f32*, s32);

// @recomp An actor's draw (src/core2/1EDAEA0.c): its id in force for its model.
RECOMP_PATCH void func_80101808(Actor* arg0, s32 (*arg1)(Actor*)) {
    f32* sp2C;
    f32* sp28;
    s32 model;
    u32 token;
    func_800DF47C(arg1, arg0);
    sp28 = func_801027F4(arg0);
    sp2C = func_801018D8(arg0);
    model = func_8010347C(arg0->unk0);
    token = owner_actor((u32)arg0, 1);
    func_800DE448(arg0->position, sp28, arg0->scale, sp2C, model);
    scope_end(token);
}

// ---- the model draw's wrapper (src/core2/1EB5E70.c)

extern u32 D_8012C948[];    // the draw staged by func_800DF47C: [24] its callback, [25] its object
extern u32 D_80135490[];    // the player roster
#define PLAYER_DRAW 0x80092234u
#define PLAYER_SECOND_DRAW 0x80092224u
#define ACTOR_WORLD_DRAW 0x801017D0u
#define PLAYER_SLOT_OFFSET 0x184

static u32 player_slot(u32 state) {
    u32 slot;
    if (!guest_ptr(state, PLAYER_SLOT_OFFSET + 4)) {
        return 0;
    }
    slot = *(u32*)(state + PLAYER_SLOT_OFFSET);
    if (slot >= PLAYER_SLOTS || D_80135490[slot] != state) {
        return 0;
    }
    return slot + 1;
}

static u32 draw_begin(u32 position) {
    u32 depth, view, phase, id, token, ordinal;
    depth = ++draw_depth;
    if (depth <= DRAW_DEPTH) {
        draw_roots[depth - 1] = root_depth;
    }
    if (owner.own_draw_pending) {
        // The actor's own draw (func_80101808).
        owner.own_draw_pending = 0;
        return 0;
    }
    if (owner.kind != OWNER_NONE && depth > 1) {
        // A draw inside an owner's: the owner's next attachment.
        if ((token = scope_open(1)) == 0) {
            return 0;
        }
        ordinal = ++owner.attachments;
        if (owner.kind == OWNER_PLAYER) {
            id = ordinal < PLAYER_SECOND
                ? player_id(owner.birth - 1, owner.base_attachment + ordinal, owner.view, owner.phase) : 0;
        }
        else {
            id = actor_id(owner.birth, ordinal, owner.view, owner.phase);
        }
        cur_id = id;
        return token;
    }
    if (depth != 1) {
        return 0;
    }
    if (D_8012C948[24] == PLAYER_DRAW || D_8012C948[24] == PLAYER_SECOND_DRAW) {
        u32 base = D_8012C948[24] == PLAYER_SECOND_DRAW ? PLAYER_SECOND : 0;
        u32 slot = player_slot(D_8012C948[25]);
        if (slot != 0) {
            view = (u32)func_800A89F8();
            phase = (u32)func_800EB854();
            id = player_id(slot - 1, base, view, phase);
            if (id == 0 || (token = scope_open(0)) == 0) {
                return 0;
            }
            owner.kind = OWNER_PLAYER;
            owner.birth = slot;
            owner.view = view;
            owner.phase = phase;
            owner.base_attachment = base;
            owner.attachments = 0;
            owner.own_draw_pending = 0;
            cur_id = id;
            if (base == 0) {
                // The model in use (func_800941C8: 0x62A, 0x62B, 0x838, 0x839 or 0x992), 0 for the rest.
                const u32 model = *(u32*)(D_8012C948[25] + 0x50);
                if (guest_ptr(model, 0x110)) {
                    bone_variant = (*(u32*)(model + 0x10C) & 0xF) * BONE_VARIANT;
                    tooie_player_level(*(s32*)(model + 0x10C));
                }
            }
            return token;
        }
    }
    if (D_8012C948[24] == ACTOR_WORLD_DRAW && position == D_8012C948[25] + 4) {
        // An actor drawn straight into the world: this draw is its own.
        return owner_actor(D_8012C948[25], 0);
    }
    if (cur_id != 0 && owner.kind == OWNER_NONE) {
        // An unowned draw never inherits a stale id.
        if ((token = scope_open(0)) == 0) {
            return 0;
        }
        cur_id = 0;
        return token;
    }
    return 0;
}

void tooie_model_root_end(u32 buffers);

static void draw_end(u32 token, u32 buffers) {
    u32 depth = draw_depth;
    // A root still open here left the renderer another way: closed late.
    if (depth != 0 && depth <= DRAW_DEPTH) {
        while (root_depth > draw_roots[depth - 1]) {
            tooie_model_root_end(buffers);
        }
    }
    scope_end(token);
    if (depth <= 1) {
        bone_variant = 0;
    }
    if (depth != 0) {
        draw_depth = depth - 1;
    }
}

void* func_800A7180(void);
void* func_800DE498(void*, f32*, f32*, f32, f32*, s32);

// @recomp A model's draw: its owner's id chosen, and put back after.
RECOMP_PATCH void* func_800DE448(f32* position, f32* rotation, f32 scale, f32* extra, s32 model) {
    u32 token = draw_begin((u32)position);
    void* buffers = func_800A7180();
    void* result = func_800DE498(buffers, position, rotation, scale, extra, model);
    draw_end(token, (u32)buffers);
    return result;
}

// ---- the model's root and bones

typedef struct {
    Gfx* gfx;
    Mtx* mtx;
} Buffers;

static void group_push(Gfx** gfx, u32 id, u32 mode, u32 texcoords) {
    gEXMatrixGroup((*gfx)++, id, mode, G_EX_PUSH, G_MTX_MODELVIEW,
        G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE,
        G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_INTERPOLATE, G_EX_COMPONENT_SKIP,
        G_EX_COMPONENT_INTERPOLATE, G_EX_ORDER_LINEAR, G_EX_EDIT_NONE, G_EX_ASPECT_AUTO,
        texcoords, G_EX_COMPONENT_AUTO);
}

// Hooked in func_800DE498 at 0x800DF0B0, after the root's matrix load and
// before the model's walk: `cursor_slot` holds the live display list head
// (sp+0xCC), `model` is the model drawn (sp+0x10C). A model whose header has
// bit 0x40 loads no modelview root (it is placed through the projection):
// no root group for it.
void tooie_model_root_begin(u32 cursor_slot, u32 model) {
    u32 bit40;
    if (root_depth >= ROOT_DEPTH) {
        root_depth++;
        return;
    }
    root_pushed[root_depth] = 0;
    bit40 = guest_ptr(model, 0xC) && (*(u16*)(model + 0xA) & 0x40);
    if (!bit40 && cur_id != 0) {
        Gfx* cursor = *(Gfx**)cursor_slot;
        group_push(&cursor, cur_id, G_EX_INTERPOLATE_DECOMPOSE, G_EX_COMPONENT_INTERPOLATE);
        *(Gfx**)cursor_slot = cursor;
        root_pushed[root_depth] = 1;
    }
    root_depth++;
}

// Hooked in func_800DE498 at 0x800DF238, where both paths out of the root
// meet after its matrix pop; `buffers` is the renderer's (sp+0xF8).
void tooie_model_root_end(u32 buffers) {
    Buffers* b = (Buffers*)buffers;
    if (root_depth == 0) {
        return;
    }
    root_depth--;
    if (root_depth >= ROOT_DEPTH) {
        return;
    }
    if (root_pushed[root_depth]) {
        gEXPopMatrixGroup(b->gfx++, G_MTX_MODELVIEW);
    }
}

extern void* D_8012C968;    // the animation's bone matrices
extern u8 D_8012CE58[];
void* func_800ADE2C(void*, s32);
void func_80019AA0(void*, void*);
void mlMtxApply(Mtx*);
void mlMtxPop(void);
void func_800DE2A4(Buffers*, u8*);

// @recomp A bone: its group, the root's id plus its place in the walk.
RECOMP_PATCH void func_800DCF48(Buffers* buffers, u8* node) {
    void* animation = D_8012C968;
    u32 grouped = 0;
    u8 child;
    if (animation != NULL) {
        func_80019AA0(D_8012CE58, func_800ADE2C(animation, *(s8*)(node + 9)));
        mlMtxApply(buffers->mtx);
        gSPMatrix(buffers->gfx++, buffers->mtx, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_PUSH);
        buffers->mtx++;
        // @recomp The bone's id: the root's plus 1 + its skeleton bone (the
        // index the animation is read with), not its place in the walk, so a
        // model whose selectors draw other parts keeps every bone's id.
        if (cur_id != 0) {
            group_push(&buffers->gfx, cur_id + bone_variant + 1 + (u8)node[9], G_EX_INTERPOLATE_SIMPLE, G_EX_COMPONENT_SKIP);
            grouped = 1;
        }
    }
    child = node[8];
    if (child != 0) {
        func_800DE2A4(buffers, node + child);
    }
    if (D_8012C968 != NULL) {
        mlMtxPop();
        gSPPopMatrix(buffers->gfx++, G_MTX_MODELVIEW);
    }
    if (grouped) {
        gEXPopMatrixGroup(buffers->gfx++, G_MTX_MODELVIEW);
    }
}
