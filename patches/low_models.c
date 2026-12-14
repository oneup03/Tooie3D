// The Models row of the Game page, for speed. Banjo with Kazooie (the
// player's model 0x607) is one of two models by the distance from the camera,
// 0x62A (984 triangles) and 0x62B (696), loaded as he needs them. Multiplayer
// has a simpler model, 0x992, which Low plays with: the first of its two levels
// of detail (526 triangles) at any distance. The second (357), which
// multiplayer draws from 450 on, has no pupils.
// Hardly any other model in single player has a simpler version.
#include "patches.h"
#include "options.h"
#include "frame_state.h"

static s32 low_models(void) {
    static u32 epoch = 0xFFFFFFFF;
    static s32 low = 0;
    if (epoch != tooie_frame_epoch) {
        epoch = tooie_frame_epoch;
        low = tooie_option(TOOIE_OPT_LOW_MODELS);
    }
    return low;
}

// ---- Banjo with Kazooie

#define MODEL_BANJO_KAZOOIE 0x607
#define MODEL_BANJO_KAZOOIE_MULTI 0x992
#define PLAYERS 8

// His models (a distance, the free memory asked for, the model, and the one
// with Dragon Kazooie): the detailed one, and the simpler.
typedef struct {
    f32 distance;
    s32 memory;
    s32 model, model_dragon;
} PlayerDetail;

extern PlayerDetail D_80117DD0[2];
extern u32 D_80135490[];        // the player roster
s32 func_8009EA2C(void);        // Dragon Kazooie learned

// The parts worn (a player's +0x138, func_800A0714's selectors) that the
// multiplayer model has: no footwear but the first pair (0xF: 1 none, 2 ..
// 4), no Wading Boots on Kazooie's legs (0x11), and Banjo not hidden (0x12:
// the Sack Pack and the like).
static s32 multi_model_fits(void) {
    s32 i;
    for (i = 0; i < PLAYERS; i++) {
        const u32 player = D_80135490[i];
        u32 model, parts;
        if (player < 0x80000000u || player >= 0x80800000u) {
            continue;
        }
        model = *(u32*)(player + 0x50);
        parts = *(u32*)(player + 0x138);
        if (model < 0x80000000u || model >= 0x80800000u || *(s16*)(model + 0xC) != MODEL_BANJO_KAZOOIE ||
            parts < 0x80000000u || parts >= 0x80800000u) {
            continue;
        }
        return ((u8*)parts)[0xF] <= 2 && ((u8*)parts)[0x11] == 0 && ((u8*)parts)[0x12] != 0;
    }
    return 1;
}

// @recomp Banjo and Kazooie's model for a detail, 0 near and 1 far (src:
// asm/nonmatchings/core2/1E6B900/func_80093F30.s). With Models at Low the
// multiplayer one, or the game's simpler one while it lacks a part he wears;
// the game loads the one asked for and changes to it when it is there
// (func_80094070).
RECOMP_PATCH s32 func_80093F30(s32 detail) {
    const s32 dragon = func_8009EA2C();
    if (low_models()) {
        if (!dragon && multi_model_fits()) {
            return MODEL_BANJO_KAZOOIE_MULTI;
        }
        detail = 1;
    }
    return dragon ? D_80117DD0[detail].model_dragon : D_80117DD0[detail].model;
}

void func_800D70F8(s32 asset, s32 keep);
void func_800D6CEC(s32 asset);
void func_80100E18(s16 vertices);       // lets go of a vertex copy
s32 func_80093F7C(u8* player, s32);     // the model above, loaded
s32 func_800B26F0(s32 model);           // it has vertices the animation moves
s32 func_800A25D0(u8* player);          // drawn with the colours kept apart from the vertices
// A vertex copy, and with `coloured` the colours apart, from a table or the
// model's own (0): its number.
u8 func_80100D24(s32 model, s32 asset, s32 copy, s32 coloured, s32 colours, s32 tint);
// A vertex copy painted with a table of colours, its number at `vertices`.
void func_80093070(u8* player, s32 colours, s32 asset, u8* vertices);

// The multiplayer model's colours for the first player. It has none itself.
#define COLOURS_BANJO_KAZOOIE 0xC5E

// @recomp Changes Banjo and Kazooie to a model, 0 for none (src:
// asm/nonmatchings/core2/1E6B900/func_800941C8.s). The multiplayer model is
// painted: by the table in the colours kept apart, or as multiplayer does it
// (func_8009312C).
RECOMP_PATCH void func_800941C8(u8* player, s32 asset) {
    u8* model = *(u8**)(player + 0x50);
    if (*(s32*)(model + 0x10C) != 0) {
        func_800D70F8(*(s32*)(model + 0x10C), 0);
        func_800D6CEC(*(s32*)(model + 0x10C));
    }
    if (model[0x12] != 0) {
        func_80100E18(model[0x12]);
        model[0x12] = 0;
    }
    *(s32*)(model + 0x10C) = asset;
    *(s32*)(model + 0x110) = 0;
    if (asset != 0) {
        s32 loaded, coloured;
        *(f32*)(model + 0x114) = 0.0f;
        loaded = func_80093F7C(player, 0);
        func_800D70F8(asset, 1);
        coloured = func_800A25D0(player);
        if (asset == MODEL_BANJO_KAZOOIE_MULTI && coloured == 0) {
            func_80093070(player, COLOURS_BANJO_KAZOOIE, asset, model + 0x12);
        }
        else {
            const s32 colours = asset == MODEL_BANJO_KAZOOIE_MULTI ? COLOURS_BANJO_KAZOOIE : 0;
            const s32 copy = func_800B26F0(loaded) != 0;
            model[0x12] = func_80100D24(loaded, asset, copy, coloured, colours, 0);
        }
    }
}

extern s16 D_8012CA38[2];   // [0] draw only the model's nth level of detail, 0 by distance (func_800DF574)

// From a player's draw, before its model's (model_identity.c), which puts the
// switch back after it: `asset` is his model as loaded, 0 for one of no detail.
void tooie_player_level(s32 asset) {
    if (asset == MODEL_BANJO_KAZOOIE_MULTI) {
        D_8012CA38[0] = 1;
    }
}
