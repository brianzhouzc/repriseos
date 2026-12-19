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
#endif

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

static uint32_t lookup(void *font, uint32_t character, built_glyph original,
                       unsigned strikes)
{
    uint32_t glyph = original(font, character);
    if (glyph || building || character >= OSOS_GLYPH_SET_LIMIT ||
        !*(const uint32_t *)((const char *)font + strikes))
        return glyph;
    for (unsigned i = 0; i < FAILED; i++)
        if (failed[i].font == font && failed[i].character == character)
            return 0;
    /* A lookup made during the build, by the build itself or by another
     * task, takes Apple's answer and starts no second build. */
    building = 1;
    if (method(font, OSOS_FONT_GLYPH_INDEX, character, 0) &&
        method(font, OSOS_FONT_OPEN, 0, 0)) {
        void *set = (void *)method(font, OSOS_FONT_GLYPH_SET, 0, 0);
        uint32_t built = 0;
        if (set) {
            fonts_bit_set(set, character, 1);
            /* One character per build. A Normal build in a font past ten
             * strikes would free the strikes of the other characters on
             * the screen, which would then miss and build again at every
             * draw. */
            method(font, OSOS_FONT_BUILD_GLYPHS, OSOS_GLYPH_STRIKE_APPEND,
                   (uintptr_t)&built);
            glyph = original(font, character);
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
    return lookup(font, character, fonts_scalable_built_glyph,
                  OSOS_SCALABLE_FONT_STRIKES);
}

PATCH_ARM uint32_t cfw_fonts_cjk_built_glyph(void *font, uint32_t character)
{
    return lookup(font, character, fonts_cjk_built_glyph, OSOS_CJK_FONT_STRIKES);
}
