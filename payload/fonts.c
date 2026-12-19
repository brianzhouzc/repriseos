/* SPDX-License-Identifier: GPL-3.0-only */
/* Glyphs built on demand. A font draws only the glyphs its strikes hold
 * (native/fonts.h), and Apple builds those for the characters of its own
 * strings. Any other character, from an accessory's device name, a file or an
 * extension, was measured and drawn as nothing: an X in a settings value, a
 * "#" or "ß" in a list row. Here a font whose strikes lack a glyph that its
 * file has builds that character, as an append strike, and answers again. */
#include <stdint.h>
#include "native/fonts.h"

#ifdef CFW_FONTS_HOST
/* The host tests (patching/tests/fixtures/fonts.c) supply these. */
#define PATCH_ARM
typedef uint32_t (*built_glyph)(void *font, uint32_t character);
uint32_t fonts_scalable_built_glyph(void *font, uint32_t character);
uint32_t fonts_cjk_built_glyph(void *font, uint32_t character);
void fonts_bit_set(void *set, uint32_t bit, uint32_t value);
const uint32_t *fonts_field(void *font, unsigned offset);
#else
#include "patch.h"

PATCH_POINTER(OSOS_SCALABLE_FONT_BUILT_GLYPH_SLOT, OSOS_SCALABLE_FONT_BUILT_GLYPH,
              cfw_fonts_scalable_built_glyph);
PATCH_POINTER(OSOS_CJK_FONT_BUILT_GLYPH_SLOT, OSOS_CJK_FONT_BUILT_GLYPH,
              cfw_fonts_cjk_built_glyph);

typedef uint32_t (*built_glyph)(void *font, uint32_t character);
#define fonts_scalable_built_glyph ((built_glyph)OSOS_SCALABLE_FONT_BUILT_GLYPH)
#define fonts_cjk_built_glyph ((built_glyph)OSOS_CJK_FONT_BUILT_GLYPH)

static void fonts_bit_set(void *set, uint32_t bit, uint32_t value)
{
    ((void (*)(void *, uint32_t, uint32_t))OSOS_BIT_SET)(set, bit, value);
}

/* The object a font keeps at `offset`: its glyph cache or its glyph set. */
static const uint32_t *fonts_field(void *font, unsigned offset)
{
    return *(const uint32_t *const *)((const char *)font + offset);
}
#endif

/* A font with this many strikes builds no more. Every glyph a font draws
 * walks all its strikes; Apple's hold many characters each, the ones built
 * here one, and only Apple's next Normal build (its preload, past ten
 * strikes) or disk mode frees them. Freeing them here, with a Normal build,
 * would also free Apple's own later strikes, which hold most of the letters
 * of its strings: in the emulator its rows then drew "Discoect". Below the
 * limit fit the characters a font lacks of any one 48-byte device name: at
 * most 35, as 23 ASCII symbols (Device Info's value font lacks 23, the row
 * font 18) and 12 two-byte letters, beside Apple's two or three strikes and
 * the append strike the runtime's text pools add (payload/rvx/text.c) after
 * each preload pass or language switch that brings new characters. Past the
 * limit a new character stays undrawn until Apple frees strikes. */
#define STRIKES_LIMIT 40

struct font_class {
    built_glyph built;
    uint8_t strikes, set;
};

static const struct font_class scalable_fonts = {fonts_scalable_built_glyph,
                                                 OSOS_SCALABLE_FONT_STRIKES,
                                                 OSOS_SCALABLE_FONT_GLYPH_SET};
static const struct font_class cjk_fonts = {fonts_cjk_built_glyph,
                                            OSOS_CJK_FONT_STRIKES,
                                            OSOS_CJK_FONT_GLYPH_SET};

typedef uintptr_t (*font_method)(void *font, uintptr_t first, uintptr_t second);

static uintptr_t method(void *font, unsigned offset, uintptr_t first, uintptr_t second)
{
    const font_method *vtable = *(const font_method *const *)font;
    return vtable[offset / 4](font, first, second);
}

/* Characters a font could not build lately: not in its file, the file
 * closed, or no strike built. Each would otherwise cost a build per lookup. */
enum { FAILED = 8 };
static struct {
    void *font;
    uint32_t character;
} failed[FAILED];
static uint8_t next_failed, building;

static uint32_t lookup(void *font, uint32_t character, const struct font_class *class)
{
    uint32_t glyph = class->built(font, character);
    if (glyph || building || character >= OSOS_GLYPH_SET_LIMIT)
        return glyph;
    const uint32_t *strikes = fonts_field(font, class->strikes);
    const uint32_t *queued = fonts_field(font, class->set);
    /* Characters Apple has queued wait for its own build: one of its preload
     * passes, which builds a font at a time, or its build on another task.
     * Building them here would take its set from under it. The next draw
     * after that build asks again. */
    if (!strikes || (queued && queued[OSOS_BIT_SET_COUNT / 4]) ||
        strikes[OSOS_GLYPH_CACHE_STRIKES / 4] >= STRIKES_LIMIT)
        return 0;
    for (unsigned i = 0; i < FAILED; i++)
        if (failed[i].font == font && failed[i].character == character)
            return 0;
    /* A lookup made during the build, by the build itself or by another
     * task, takes Apple's answer and starts no second build. This assumes
     * that Apple builds the font on no other task meanwhile: the set above
     * is empty, and Apple's builds on another task were seen only at boot. */
    building = 1;
    if (method(font, OSOS_FONT_GLYPH_INDEX, character, 0) &&
        method(font, OSOS_FONT_OPEN, 0, 0)) {
        void *set = (void *)method(font, OSOS_FONT_GLYPH_SET, 0, 0);
        uint32_t built = 0;
        if (set) {
            fonts_bit_set(set, character, 1);
            /* One character per build, as an append strike: a Normal build
             * past ten strikes would free those of the other characters on
             * the screen, which would then miss and build again at every
             * draw, and Apple's own. */
            method(font, OSOS_FONT_BUILD_GLYPHS, OSOS_GLYPH_STRIKE_APPEND,
                   (uintptr_t)&built);
            glyph = class->built(font, character);
        }
    }
    building = 0;
    if (!glyph) {
        failed[next_failed].font = font;
        failed[next_failed].character = character;
        next_failed = (uint8_t)((next_failed + 1) % FAILED);
    }
    return glyph;
}

PATCH_ARM uint32_t cfw_fonts_scalable_built_glyph(void *font, uint32_t character)
{
    return lookup(font, character, &scalable_fonts);
}

PATCH_ARM uint32_t cfw_fonts_cjk_built_glyph(void *font, uint32_t character)
{
    return lookup(font, character, &cjk_fonts);
}
