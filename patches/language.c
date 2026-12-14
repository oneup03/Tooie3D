// The Language row (the menu's Game page): Rare's French, German and Spanish,
// read from the player's European ROM (platform/3ds/tooie_language.cpp).
// After ReTooie's language.cpp and language_font.cpp: the hooks only mark
// the places (banjotooie.us.toml), these decide.
//
// As the game loads an asset (func_800D5B34, before it fetches it), a text
// asset comes in the chosen language, and the title font is the European
// one, which adds the accented capitals. The dialogue font is the same in
// both ROMs and already draws them.
#include "patches.h"
#include "options.h"

// Host (tooie_language.cpp): the European ROM's asset, or one language of a
// text asset (section 0..3); its size, 0 for none. Then copied out.
u32 tooie_eu_asset(u32 id, s32 section);
void tooie_eu_asset_copy(void* dst);

void* heap_alloc(s32 size);
extern u32 D_8012B440;          // the asset's table word, as func_800D5B34 reads it before the hook
extern s8 D_8012B370[128];      // the title font's glyph for each character (func_800D35D0)

#define KIND_TEXT 3
#define TITLE_FONT 0xC22        // the big title lettering (level names, the Totals)
#define FONT_TITLE 1            // func_800D35D0's font index for it

static s32 eu_title_font;       // the title font loaded last is the European one

// Hooked in func_800D5B34 before it fetches asset `id`: the asset to take
// in its place, in game heap as the game allocates its own, else 0.
u32 tooie_asset_load(u32 id) {
    s32 language = tooie_option(TOOIE_OPT_LANGUAGE);
    s32 section;
    u32 size;
    void* p;
    if (id == TITLE_FONT) {
        eu_title_font = 0;
    }
    if (language <= 0 || language > 3) {
        return 0;
    }
    if ((D_8012B440 & 0xF) == KIND_TEXT) {
        section = language;
    }
    else if (id == TITLE_FONT) {
        section = -1;
    }
    else {
        return 0;
    }
    size = tooie_eu_asset(id, section);
    if (size == 0) {
        return 0;
    }
    p = heap_alloc((s32)((size + 15) & ~15u));
    if (p == NULL) {
        return 0;
    }
    tooie_eu_asset_copy(p);
    if (id == TITLE_FONT) {
        eu_title_font = 1;
    }
    return (u32)p;
}

// Once a frame (game_tick.c). Texts are loaded as they are shown; the title
// font can still be in memory from the last title, so a new language lets go
// of it, and the next title loads its own.
void func_800D6CEC(s32 asset);  // unloads an asset nothing holds
void tooie_language_tick(void) {
    static s32 last = -1;
    const s32 language = tooie_option(TOOIE_OPT_LANGUAGE);
    if (last >= 0 && language != last) {
        func_800D6CEC(TITLE_FONT);
    }
    last = language;
}

// ---- the title font's accented capitals
//
// The game's text codes an accented capital as a byte from 0x5B to 0x78 (the
// dialogue font draws glyph code - 0x21, the letter itself). The US title
// font has none, and folds 0x61..0x7A to capitals, so a French or German
// level name showed wrong letters. The European title font adds them as
// glyphs 51 to 72 (Ä Á À É È Í Ì Ñ Ö Ó Ò Ü Ú Ù ¿ ¡ ª º Ê Ï Ô Û) and a comma as
// 73. Each code's glyph there, -1 for a letter it lacks, and its plain
// letter for the US font (and those letters). Rare's own European table
// gives À, Ï and Ô the glyphs of Á, Ä and the comma; these are the letters'.
typedef struct {
    s8 glyph;
    char plain;
} Accent;

#define ACCENT_FIRST 0x5B
#define ACCENT_LAST 0x78
#define EU_TITLE_COMMA 73

static const Accent accents[ACCENT_LAST - ACCENT_FIRST + 1] = {
    { 51, 'A' },    // 5B Ä
    { 59, 'O' },    // 5C Ö
    { 62, 'U' },    // 5D Ü
    { -1, 'S' },    // 5E ß
    { 53, 'A' },    // 5F À
    { -1, 'A' },    // 60 Â
    { -1, 'C' },    // 61 Ç
    { 54, 'E' },    // 62 É
    { 55, 'E' },    // 63 È
    { 69, 'E' },    // 64 Ê
    { -1, 'E' },    // 65 Ë
    { -1, 'I' },    // 66 Î
    { 70, 'I' },    // 67 Ï
    { 71, 'O' },    // 68 Ô
    { 72, 'U' },    // 69 Û
    { 62, 'U' },    // 6A Ü, a second code for it
    { 64, 'U' },    // 6B Ù
    { 57, 'I' },    // 6C Ì
    { 56, 'I' },    // 6D Í
    { 60, 'O' },    // 6E Ó
    { 61, 'O' },    // 6F Ò
    { 63, 'U' },    // 70 Ú
    { 64, 'U' },    // 71 Ù, a second code for it
    { 58, 'N' },    // 72 Ñ
    { 52, 'A' },    // 73 Á
    { 66, '!' },    // 74 ¡
    { 65, '?' },    // 75 ¿
    { 67, 'A' },    // 76 ª
    { 68, 'O' },    // 77 º
    { -1, '@' },    // 78 ©: both title fonts have it, at '@'
};

// Hooked at func_800D35D0's entry for the title font: a character's glyph,
// or -2 for the game's own lookup. Only while a European language is on: the
// game's English never has these codes in a title, but keeps a-z capitals.
s32 tooie_title_glyph(s32 font, s32 c) {
    if (font != FONT_TITLE || tooie_option(TOOIE_OPT_LANGUAGE) == 0) {
        return -2;
    }
    if (c >= ACCENT_FIRST && c <= ACCENT_LAST) {
        const Accent* a = &accents[c - ACCENT_FIRST];
        s8 glyph;
        if (eu_title_font && a->glyph >= 0) {
            return a->glyph;
        }
        glyph = D_8012B370[(s32)a->plain];
        return glyph < 0 ? -1 : glyph;
    }
    if (c == ',' && eu_title_font) {
        return EU_TITLE_COMMA;
    }
    return -2;
}
