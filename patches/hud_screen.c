// The HUD on the 3DS's touch screen (the Game page's HUD row, there by
// default). rt64-3ds draws the display list's marked spans there
// (rt64_3ds_gbi.h) and ignores the markers while the row says the top screen.
//
// The HUD's counters (health, notes, feathers, eggs, jiggies...) are 48 slots
// of 0x1C bytes at D_80123880, each drawn by the scinfobar overlay at the
// slot's place (func_800FA508, from the frame's draw: frame_draw.c). A slot's
// counter id, where the game set one, is at D_8012B2C0 (func_800D22E0; ids
// after Scurvy Dog's src/hud_layout.cpp). On the touch screen (func_800FA508
// below) the honeycombs keep their place with the air across beside them, and
// the other counters of the main HUD line up in a grid at the left, Banjo-
// Kazooie's port's layout, the right half left to the touch buttons
// (main_3ds.cpp's touch_area_hud). Timers stay on the top screen, as do the
// pause menu, dialogue, the egg aim and the transitions, drawn elsewhere.
// While the counters are on the touch screen, the pause's set of them stays
// up through play (tooie_hud_tick).
#include "patches.h"
#include "options.h"
#include "rt64_3ds_gbi.h"

// A slot (D_80123880): where it rests and where it is drawn this frame
// (sliding in and out between the two), its state, and the scinfobar object
// it draws (func_800FA708 sets it up, func_800FA240 slides it, func_800FA8E8
// reads it).
typedef struct {
    s16 home_x;     // 0x00
    s16 home_y;     // 0x02
    u8 slide_from;  // 0x04: the side it slides in from: 0 left, 1 bottom, 2 right, 3 top
    u8 layout;      // 0x05: its counter's (HudCounter's) when made
    s16 x;          // 0x06
    s16 y;          // 0x08
    s16 unkA;
    u8 state;       // 0x0C: 0 hidden, 1 sliding in, 2 shown, 3 sliding out
    u8 unkD;
    s8 icon;        // 0x0E
    u8 unkF;
    u8 wanted;      // 0x10: 1 shown, 0 hidden
    u8 unk11;
    u8 kind;        // 0x12
    f32 time;       // 0x14: seconds left shown
    void* object;   // 0x18: null for a free slot
} HudSlot;
_Static_assert(sizeof(HudSlot) == 0x1C, "the game's HUD slot");

#define HUD_SLOT_COUNT 48

extern HudSlot D_80123880[HUD_SLOT_COUNT];
extern u16 D_8012B2C0[HUD_SLOT_COUNT];    // the slot's counter id, 0xFFFF for none
extern u8 D_801357B0;                     // the HUD is drawn

s32 func_800A9C98(void);
s32 func_800DB9B0(void);
void _scinfobar_entrypoint_24(void* gfx, void* object, s32 x, s32 y);

// ---- The pause's counters kept shown through play
//
// On the N64 a counter slides in when it changes and out a few seconds
// later; the pause shows a set of them (gcnewpause func_80800E10). With the
// HUD on the touch screen that set stays up through play, as Banjo-Kazooie's
// port does: each frame the counters are shown again the way the game shows
// them when they change, which starts their few seconds over (a slot's time).
//
// A slot that another counter holds is left to it: the game's own pop-ups
// (a gold feather in the red feathers' slot, a jinjo in the jiggies', a
// Glowbo in the gold feathers') and anything a minigame or boss places.
// Once it has slid out, the set's counter slides back in.

s32 tooie_hud_on_bottom(void);      // host (recomp_api_3ds.cpp)

extern void* D_80128AF0;            // the pause's state, while paused (func_800C08F8)

s32 func_800D24E8(s32 id, s32 count, s32 arg2);  // a counter changed: show it (rolling to count)
s32 func_800D035C(s16 kind);        // the notes' (6) and jiggies' (1) totals
void func_800A1294(s32 fresh);      // the honeycombs (fresh 0: as a change)
s32 func_800C6E38(s32 ability);     // a move learned
s32 func_800D1C5C(u32 item);        // an item's counter id
s32 func_800D1A04(s32 item);        // an item's count
s32 func_800D27A4(s32 id);          // a counter's icon
s32 func_800D28E8(s32 id);          // a counter's kind
s32 func_800FA708(s32 count, s32 slot, s32 icon, s32 kind);

#define HUD_NO_ID 0xFFFF

// The eggs and feathers of the pause's set (gcnewpause D_808020D8, entries
// 12-18): the item, the slot the pause puts it in, and the move it needs
// (0x3C: none).
static const struct {
    u16 item;
    u8 slot;
    u8 ability;
} kEggsFeathers[] = {
    { 0x40, 4, 0x31 },  // blue eggs
    { 0x41, 5, 0x2C },  // fire eggs
    { 0x42, 7, 0x2F },  // grenade eggs
    { 0x43, 6, 0x2D },  // ice eggs
    { 0x44, 8, 0x2E },  // clockwork eggs
    { 0x46, 3, 0x09 },  // red feathers
    { 0x47, 9, 0x12 },  // gold feathers
};
#define ITEM_GOLD_FEATHERS 0x47
#define HUD_ID_GOLD_FEATHERS 0xD8
#define SLOT_FEATHERS 3

// Whether counter `id` (icon `icon`) may be shown in `slot`: no other
// counter holds it, by id (the game's pop-ups) or on screen (whatever is
// placed there directly).
static int hud_slot_free_for(s32 slot, u16 id, s32 icon) {
    u16 owner = D_8012B2C0[slot];
    if (owner != HUD_NO_ID && owner != id) {
        return 0;
    }
    return D_80123880[slot].object == NULL || D_80123880[slot].state == 0 || D_80123880[slot].icon == icon;
}

// In play, with the HUD drawn whole: not paused (the pause shows the set
// itself), not a demo or the HUD's restricted mode (func_800FA508), not the
// title or the file select.
static int hud_keep_shown(void) {
    return tooie_hud_on_bottom() && tooie_in_save() && D_80128AF0 == NULL && D_801357B0 != 0 &&
        func_800A9C98() == 0 && func_800DB9B0() == 0;
}

static void hud_keep(u16 id, s32 slot, s32 count) {
    if (hud_slot_free_for(slot, id, func_800D27A4(id))) {
        func_800D24E8(id, count, 0);
    }
}

// Once a frame from tooie_game_tick (game_tick.c), before the game's update.
void tooie_hud_tick(void) {
    u32 i;
    if (!hud_keep_shown()) {
        return;
    }
    if (hud_slot_free_for(0, 0xCF, func_800D27A4(0xCF))) {
        func_800A1294(0);                           // the honeycombs (slot 0)
    }
    hud_keep(0xD0, 2, func_800D035C(6));            // notes
    hud_keep(0xD6, 10, func_800D035C(1));           // jiggies
    for (i = 0; i < sizeof(kEggsFeathers) / sizeof(kEggsFeathers[0]); i++) {
        u32 item = kEggsFeathers[i].item;
        s32 slot = kEggsFeathers[i].slot;
        s32 id;
        if (kEggsFeathers[i].ability != 0x3C && !func_800C6E38(kEggsFeathers[i].ability)) {
            continue;
        }
        id = func_800D1C5C(item);
        if (item != ITEM_GOLD_FEATHERS) {
            hud_keep(id, slot, func_800D1A04(item));
        }
        // The gold feathers' counter shares the red feathers' slot as a
        // pop-up; the pause puts it in slot 9, as here, without an id. Not
        // while a gold feather pops up in the feathers' slot, which would
        // show it twice.
        else if (D_8012B2C0[SLOT_FEATHERS] != HUD_ID_GOLD_FEATHERS &&
                 hud_slot_free_for(slot, HUD_NO_ID, func_800D27A4(id))) {
            func_800FA708(func_800D1A04(item), slot, func_800D27A4(id), func_800D28E8(id));
        }
    }
}

// ---- The slots' draws on the touch screen

// A slot's scinfobar counter (scinfobar_entrypoint_0 makes it), the fields
// the touch screen's draw changes while it draws one.
typedef struct {
    u8 type;        // 0x00: 0x64 hidden, 0x65 changing icon, 0x66 shown
    u8 layout;      // 0x01: its direction in quarter turns, for its backing
                    // (fxdialog_entrypoint_3) and its digits (sccustom):
                    // 0 rightwards, icon then number; 2 leftwards, number
                    // then icon; 3 downwards (the air)
    u8 unk2;
    u8 unk3;
    s16 icon;       // 0x04: drawn at the counter's place (func_80800608)
    s16 next_icon;  // 0x06: while changing icon, -1 for none
} HudCounter;

#define HUD_KIND_AIR 3
#define HUD_ICON_CLOCK 14           // the timers' (taxi, Clinker's Cavern, the mine shoot...)
#define HUD_ID_BANJO_TIMER 0x105    // a timer of Banjo's (func_80094390), in the feathers' slot

// The counters' table (D_8011AFB0, by id - 0xC0; func_800D21D0).
typedef struct {
    u8 group;
    u8 icon;
    u8 kind;
    u8 pad;
    s16 count;
    s16 arg;        // the honeycombs': the most there are (func_800A1294)
    f32 shown;
} HudItem;
extern HudItem D_8011AFB0[0x5B];
#define HUD_ID_HEALTH 0xCF

// Read by sccustom_banjo_entrypoint_1 (below) while the air is drawn.
static s32 tooie_hud_air_across;

// A timer: on the top screen, where the game has it.
static int hud_is_timer(s32 i) {
    return D_80123880[i].icon == HUD_ICON_CLOCK || D_8012B2C0[i] == HUD_ID_BANJO_TIMER;
}

// The grid at the left of the touch screen, in the game's coordinates (its
// 304x228 frame sits at 8, 6 on the 320x240 screen): two columns, the
// counters' icons on them and their numbers to the right. The first has
// the notes, the jiggies and the feathers, then the slots the other
// counters pop up in; the second the eggs, as the game stacks them. A
// counter that pops up in another's slot (a jinjo in the jiggies', a Glowbo
// in the gold feathers') shows in that one's place.
#define GRID_X 22
#define GRID_COLUMN 78
#define GRID_Y 58
#define GRID_ROW 28
static int hud_grid_cell(s32 i, s32* x, s32* y) {
    s32 column = 0;
    s32 row;
    switch (i) {
        case 2: row = 0; break;     // notes
        case 10: row = 1; break;    // jiggies
        case 3: row = 2; break;     // red feathers
        case 9: row = 3; break;     // gold feathers
        case 11: row = 4; break;
        case 46: row = 5; break;
        case 4:                     // blue eggs
        case 5:                     // fire eggs
        case 6:                     // ice eggs
        case 7:                     // grenade eggs
        case 8:                     // clockwork eggs
            column = 1;
            row = i - 4;
            break;
        default:
            return 0;
    }
    *x = GRID_X + column * GRID_COLUMN;
    *y = GRID_Y + row * GRID_ROW;
    return 1;
}

// The air's place: across, 4 px right of the last honeycomb there can be
// now. The honeycombs are 13 px apart from 26 px right of the counter's
// place (sccustom_banjo_entrypoint_0 at the counters' 0.65 scale), each
// about 13 px wide; the air's bubbles the same from 26 px right of its. With
// the most honeycombs (10) the bubbles end at x 260, within the frame.
static s32 hud_air_x(HudSlot* health) {
    s32 most = D_8011AFB0[HUD_ID_HEALTH - 0xC0].arg;
    if (most < 1 || most > 12) {
        most = 5;
    }
    return health->home_x + 10 + 13 * most;
}

// A slot's draw on the touch screen. A counter sliding in or out keeps the
// distance it has to go, from the left for the grid's and from the right for
// the air (the game's sides would cross the screen to the new places).
static void hud_draw_bottom(void* frame, s32 i, HudSlot* slot) {
    HudCounter* counter = slot->object;
    s32 dx = slot->x - slot->home_x;
    s32 dy = slot->y - slot->home_y;
    s32 slide = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
    s32 x, y;
    u8 layout = counter->layout;

    if (i == 1 && slot->kind == HUD_KIND_AIR) {
        // The air: across, beside the honeycombs, without its own copy of
        // the honeycombs' face (both sit at the same place in the game).
        s16 icon = counter->icon;
        s16 next_icon = counter->next_icon;
        counter->layout = 0;
        counter->icon = 0;
        counter->next_icon = 0;
        tooie_hud_air_across = 1;
        _scinfobar_entrypoint_24(frame, counter, hud_air_x(&D_80123880[0]) + slide, slot->home_y);
        tooie_hud_air_across = 0;
        counter->icon = icon;
        counter->next_icon = next_icon;
    }
    else if (hud_grid_cell(i, &x, &y)) {
        counter->layout = 0;
        _scinfobar_entrypoint_24(frame, counter, x - slide, y);
    }
    else {
        // The honeycombs, and the minigames' and the pause totals' own
        // layouts (slots 12-47), where the game has them.
        _scinfobar_entrypoint_24(frame, counter, slot->x, slot->y);
    }
    counter->layout = layout;
}

// The graphics buffers' heads (frame_draw.c's FrameGfx): the list first.
typedef struct {
    Gfx* gfx;
} HudGfx;

// @recomp The HUD's slots: on the touch screen in its layout (but the
// timers), or where the game has them. The game's own walk otherwise
// (lib/bt-decomp asm/nonmatchings/core2/1ED3900/func_800FA508.s): while
// func_800A9C98 or func_800DB9B0 holds, only slots 10, 11 and 45 are drawn.
RECOMP_PATCH void func_800FA508(HudGfx* frame) {
    s32 restricted;
    s32 bottom;
    s32 n;
    int span = 0;

    if (D_801357B0 == 0) {
        return;
    }
    restricted = func_800A9C98() != 0 || func_800DB9B0() != 0;
    bottom = tooie_hud_on_bottom();
    for (n = 0; n < HUD_SLOT_COUNT; n++) {
        // @recomp On the touch screen the air first: its backing can reach
        // under the last honeycombs.
        s32 i = bottom && n < 2 ? 1 - n : n;
        HudSlot* slot = &D_80123880[i];
        if (slot->object == NULL) {
            continue;
        }
        if (restricted && i != 10 && i != 11 && i != 45) {
            continue;
        }
        if (!bottom || hud_is_timer(i)) {
            if (span) {
                gEX3DSTopScreen(frame->gfx++);
                span = 0;
            }
            _scinfobar_entrypoint_24(frame, slot->object, slot->x, slot->y);
            continue;
        }
        if (!span) {
            gEX3DSBottomScreen(frame->gfx++, 0, 0);
            span = 1;
        }
        hud_draw_bottom(frame, i, slot);
    }
    if (span) {
        gEX3DSTopScreen(frame->gfx++);
    }
}

// ---- The air's bubbles across

void* func_800D674C(s32 asset);
s32 _scinfobar_entrypoint_11(void* counter);
f32 _scinfobar_entrypoint_18(void* counter);
s32 func_800CF6B0(void);            // the air's bubbles full
s32 func_800CF6D0(void);            // the air's bubbles
void func_800E24F8(s32 r, s32 g, s32 b);
void func_800E257C(s32 alpha);
void func_800E253C(f32 scale);
void func_800E30E0(void* gfx, void* sprite, s32 arg2, s32* xy);

// @recomp The air's bubbles: down from the counter's place, as the game draws
// them, or across on the touch screen. Otherwise the game's own
// (lib/bt-decomp asm/nonmatchings/overlays/sc/custom_banjo/
// sccustom_banjo_entrypoint_1.s); in the decomp's build this C (drawing
// down) differs from it only in register use and in turning the 40 into a
// float at run time.
RECOMP_PATCH void sccustom_banjo_entrypoint_1(void* gfx, void* counter, s32 x, s32 y) {
    void* sprite = func_800D674C(0x9DA);
    s32 limit = _scinfobar_entrypoint_11(counter);
    f32 scale = _scinfobar_entrypoint_18(counter);
    s32 full = func_800CF6B0();
    s32 total = func_800CF6D0();
    s32 fade = 0x100;
    s32 edge = 40.0f * scale;
    s32 i;

    if (limit < edge) {
        fade = (1.0f - (f32)(edge - limit) / edge) * 256.0f;
    }
    for (i = total - 1; i >= 0; i--) {
        s32 alpha = 0x78;
        s32 pos = (i * 20 + 40) * scale;
        s32 xy[2];
        if (limit < pos) {
            pos = limit;
        }
        if (i < full) {
            func_800E24F8(0x80, 0x80, 0xFF);
            alpha = 0xFF;
        }
        func_800E257C((alpha * fade) >> 8);
        func_800E253C(scale);
        // @recomp Across on the touch screen.
        if (tooie_hud_air_across) {
            xy[0] = (x + pos) * 4;
            xy[1] = y * 4;
        }
        else {
            xy[0] = x * 4;
            xy[1] = (y + pos) * 4;
        }
        func_800E30E0(gfx, sprite, 0, xy);
    }
}
