/* SPDX-License-Identifier: GPL-3.0-only */
/* Glyphs built on demand (payload/fonts.c), against fake fonts: a lookup that
 * misses a glyph the font file has builds that character as an append strike
 * and answers again. Hits, characters the file lacks, fonts without strikes,
 * an open file or a glyph set, characters past the set and lookups during a
 * build take Apple's answer. A failure is not retried until eight newer. */
#include <assert.h>
#include <stdint.h>
#include <string.h>
#define CFW_FONTS_HOST
#include "../../../payload/fonts.c"

/* The vtable word at +0 and the strikes word at the class's offset come
 * first, where Apple's fonts keep them; then what the file and the strikes
 * hold. */
struct fake {
    union {
        const font_method *vtable;
        uint8_t bytes[0xa0];
    } font;
    uint8_t file[0x10000], strikes[0x10000], set[0x10000];
    int open, has_set, builds, last_kind, index_calls;
    uint32_t reenter, reentered;
};

static struct fake scalable, cjk, other;

static struct fake *fake(void *font)
{
    return (struct fake *)font;
}

static uint32_t answer(struct fake *f, uint32_t character)
{
    return character < 0x10000 && f->strikes[character] ? character + 1 : 0;
}

uint32_t fonts_scalable_built_glyph(void *font, uint32_t character)
{
    assert(fake(font) != &cjk);
    return answer(fake(font), character);
}

uint32_t fonts_cjk_built_glyph(void *font, uint32_t character)
{
    assert(fake(font) == &cjk);
    return answer(fake(font), character);
}

void fonts_bit_set(void *set, uint32_t bit, uint32_t value)
{
    assert(bit < OSOS_GLYPH_SET_LIMIT && value == 1);
    ((uint8_t *)set)[bit] = 1;
}

static uintptr_t glyph_index(void *font, uintptr_t character, uintptr_t unused)
{
    (void)unused;
    fake(font)->index_calls++;
    return character < 0x10000 && fake(font)->file[character] ? character + 1 : 0;
}

static uintptr_t build_glyphs(void *font, uintptr_t kind, uintptr_t built)
{
    struct fake *f = fake(font);
    assert(built && *(const uint32_t *)built == 0);
    f->builds++;
    f->last_kind = (int)kind;
    for (uint32_t character = 0; character < 0x10000; character++)
        if (f->set[character]) {
            f->set[character] = 0;
            f->strikes[character] = f->file[character];
        }
    if (f->reenter)
        f->reentered = cfw_fonts_scalable_built_glyph(font, f->reenter);
    return 1;
}

static uintptr_t glyph_set(void *font, uintptr_t unused, uintptr_t unused2)
{
    (void)unused;
    (void)unused2;
    return fake(font)->has_set ? (uintptr_t)fake(font)->set : 0;
}

static uintptr_t open_font(void *font, uintptr_t unused, uintptr_t unused2)
{
    (void)unused;
    (void)unused2;
    return (uintptr_t)fake(font)->open;
}

static const font_method vtable[12] = {
    [OSOS_FONT_GLYPH_INDEX / 4] = glyph_index,
    [OSOS_FONT_BUILD_GLYPHS / 4] = build_glyphs,
    [OSOS_FONT_GLYPH_SET / 4] = glyph_set,
    [OSOS_FONT_OPEN / 4] = open_font,
};

static void make(struct fake *f, unsigned strikes)
{
    const uint32_t present = 1;
    memset(f, 0, sizeof *f);
    f->font.vtable = vtable;
    memcpy(f->font.bytes + strikes, &present, sizeof present);
    f->open = 1;
    f->has_set = 1;
    for (uint32_t character = 0x20; character < 0x7f; character++)
        f->file[character] = 1;
    /* Apple's strings lack the capital X. */
    const char *built = "ABCDEFGHIJKLMNOPQRSTUVWYZabcdefghijklmnopqrstuvwxyz0123456789";
    for (const char *c = built; *c; c++)
        f->strikes[(uint8_t)*c] = 1;
}

static uint32_t look(struct fake *f, uint32_t character)
{
    return cfw_fonts_scalable_built_glyph(f, character);
}

int main(void)
{
    /* A glyph a strike holds: Apple's answer, nothing built. */
    make(&scalable, OSOS_SCALABLE_FONT_STRIKES);
    assert(look(&scalable, 'M') == 'M' + 1);
    assert(scalable.index_calls == 0 && scalable.builds == 0);

    /* The X the strikes lack and the file has: one append build, then a
     * strike holds it. */
    assert(look(&scalable, 'X') == 'X' + 1);
    assert(scalable.builds == 1 && scalable.last_kind == OSOS_GLYPH_STRIKE_APPEND);
    assert(scalable.strikes['X'] && !scalable.set['X']);
    assert(look(&scalable, 'X') == 'X' + 1 && scalable.builds == 1);

    /* A character the file lacks: no build, and the next lookups do not ask
     * the file again. */
    assert(look(&scalable, 0x4e2d) == 0 && scalable.builds == 1);
    int calls = scalable.index_calls;
    assert(look(&scalable, 0x4e2d) == 0 && scalable.index_calls == calls);

    /* Characters past the glyph set, and fonts without strikes: Apple's
     * answer only. */
    calls = scalable.index_calls;
    assert(look(&scalable, 0x10000) == 0 && look(&scalable, 0xffff) == 0);
    assert(scalable.index_calls == calls);
    make(&other, 0x80);
    assert(look(&other, '#') == 0);
    assert(other.index_calls == 0 && other.builds == 0);

    /* A file that cannot be opened, or no glyph set: no build. */
    make(&other, OSOS_SCALABLE_FONT_STRIKES);
    other.open = 0;
    assert(look(&other, '#') == 0 && other.builds == 0);
    other.open = 1;
    other.has_set = 0;
    assert(look(&other, '!') == 0 && other.builds == 0);
    other.has_set = 1;

    /* The failure stands for eight newer ones, then the character is tried
     * again. */
    assert(look(&other, '#') == 0 && other.builds == 0);
    for (uint32_t character = 0x4e00; character < 0x4e08; character++)
        assert(look(&other, character) == 0);
    assert(look(&other, '#') == '#' + 1 && other.builds == 1);

    /* A lookup made during a build misses without a second build. */
    make(&scalable, OSOS_SCALABLE_FONT_STRIKES);
    scalable.reenter = '&';
    assert(look(&scalable, '(') == '(' + 1);
    assert(scalable.builds == 1 && scalable.reentered == 0 && !scalable.strikes['&']);
    scalable.reenter = 0;
    assert(look(&scalable, '&') == '&' + 1 && scalable.builds == 2);

    /* The CJK fonts: their own lookup and their strikes word at +0x9c. */
    make(&cjk, OSOS_CJK_FONT_STRIKES);
    cjk.file[0x65e5] = 1;
    assert(cfw_fonts_cjk_built_glyph(&cjk, 0x65e5) == 0x65e5 + 1);
    assert(cjk.builds == 1 && cjk.strikes[0x65e5]);
    return 0;
}
