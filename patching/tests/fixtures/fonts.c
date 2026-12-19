/* SPDX-License-Identifier: GPL-3.0-only */
/* Glyphs built on demand (payload/fonts.c), against fake fonts. A lookup that
 * misses a glyph the font file has builds that character as an append strike
 * and answers again. Hits, characters the file lacks, fonts without strikes,
 * an open file or a glyph set, characters Apple has queued, fonts that hold
 * STRIKES_LIMIT strikes, characters past the set and lookups during a build
 * take Apple's answer. A failure is kept per font and character, not retried
 * until eight newer; a success keeps nothing, nor does the limit. */
#include <assert.h>
#include <stdint.h>
#include <string.h>
#define CFW_FONTS_HOST
#include "../../../payload/fonts.c"

/* The vtable word at +0 comes first, where Apple's fonts keep it. The glyph
 * cache counts strikes in its third word, as Apple's does at +8; a queued set
 * counts characters in its second, as BitSet does at +4. The first two
 * strikes are the permanent ones Apple built at boot. */
enum { PERMANENT = 2 };

struct fake {
    const font_method *vtable;
    uint8_t file[0x10000], strikes[0x10000], permanent[0x10000], set[0x10000];
    uint32_t cache[3], queued[2];
    unsigned strikes_at, set_at;
    int has_cache, has_queued, open, has_set, builds, last_kind, index_calls;
    uint32_t reenter, reentered;
};

static struct fake scalable, cjk, other;

static struct fake *fake(void *font)
{
    return (struct fake *)font;
}

const uint32_t *fonts_field(void *font, unsigned offset)
{
    struct fake *f = fake(font);
    if (offset == f->strikes_at)
        return f->has_cache ? f->cache : NULL;
    assert(offset == f->set_at);
    return f->has_queued ? f->queued : NULL;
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

/* Apple's build: a Normal one (kind 0) in a font of ten strikes or more first
 * frees all but the permanent ones; then the set becomes one more strike. */
static void free_strikes(struct fake *f)
{
    for (uint32_t character = 0; character < 0x10000; character++)
        f->strikes[character] = f->permanent[character];
    f->cache[2] = PERMANENT;
}

static uintptr_t build_glyphs(void *font, uintptr_t kind, uintptr_t built)
{
    struct fake *f = fake(font);
    assert(built && *(const uint32_t *)built == 0);
    f->builds++;
    f->last_kind = (int)kind;
    if (kind == 0 && f->cache[2] >= 10)
        free_strikes(f);
    for (uint32_t character = 0; character < 0x10000; character++)
        if (f->set[character]) {
            f->set[character] = 0;
            f->strikes[character] = f->file[character];
        }
    f->cache[2]++;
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

static void make(struct fake *f, unsigned strikes_at, unsigned set_at)
{
    memset(f, 0, sizeof *f);
    f->vtable = vtable;
    f->strikes_at = strikes_at;
    f->set_at = set_at;
    f->has_cache = f->open = f->has_set = 1;
    f->cache[2] = PERMANENT;
    for (uint32_t character = 0x20; character < 0x180; character++)
        f->file[character] = character < 0x7f || character >= 0xa0;
    /* Apple's strings lack the capital X. */
    const char *built = "ABCDEFGHIJKLMNOPQRSTUVWYZabcdefghijklmnopqrstuvwxyz0123456789";
    for (const char *c = built; *c; c++)
        f->strikes[(uint8_t)*c] = f->permanent[(uint8_t)*c] = 1;
}

static void make_scalable(struct fake *f)
{
    make(f, OSOS_SCALABLE_FONT_STRIKES, OSOS_SCALABLE_FONT_GLYPH_SET);
}

static uint32_t look(struct fake *f, uint32_t character)
{
    return cfw_fonts_scalable_built_glyph(f, character);
}

int main(void)
{
    /* A glyph a strike holds: Apple's answer, nothing built. */
    make_scalable(&scalable);
    assert(look(&scalable, 'M') == 'M' + 1);
    assert(scalable.index_calls == 0 && scalable.builds == 0);

    /* The X the strikes lack and the file has: one append build, then a
     * strike holds it, and the success leaves no failure behind. */
    unsigned ring = next_failed;
    assert(look(&scalable, 'X') == 'X' + 1);
    assert(scalable.builds == 1 && scalable.last_kind == OSOS_GLYPH_STRIKE_APPEND);
    assert(scalable.strikes['X'] && !scalable.set['X'] && scalable.cache[2] == 3);
    assert(look(&scalable, 'X') == 'X' + 1 && scalable.builds == 1);
    assert(next_failed == ring);

    /* Freed by a later build of Apple's, the X is built again. */
    scalable.strikes['X'] = 0;
    assert(look(&scalable, 'X') == 'X' + 1 && scalable.builds == 2);

    /* A character the file lacks: no build, and the next lookups do not ask
     * the file again. */
    assert(look(&scalable, 0x4e2d) == 0 && scalable.builds == 2);
    int calls = scalable.index_calls;
    assert(look(&scalable, 0x4e2d) == 0 && scalable.index_calls == calls);

    /* The CJK fonts: their own lookup, glyph cache and set. A character
     * Helvetica failed first, as text drawing asks it before its fallback
     * fonts, still builds in the CJK font. */
    make(&cjk, OSOS_CJK_FONT_STRIKES, OSOS_CJK_FONT_GLYPH_SET);
    cjk.file[0x4e2d] = 1;
    assert(cfw_fonts_cjk_built_glyph(&cjk, 0x4e2d) == 0x4e2d + 1);
    assert(cjk.builds == 1 && cjk.strikes[0x4e2d]);

    /* Characters past the glyph set, and fonts without a glyph cache: Apple's
     * answer only. */
    calls = scalable.index_calls;
    assert(look(&scalable, 0x10000) == 0 && look(&scalable, 0xffff) == 0);
    assert(scalable.index_calls == calls);
    make_scalable(&other);
    other.has_cache = 0;
    assert(look(&other, '#') == 0);
    assert(other.index_calls == 0 && other.builds == 0);

    /* Characters Apple has queued: no build and no failure kept, so the
     * first lookup after Apple's build tries again. */
    make_scalable(&other);
    other.has_queued = 1;
    other.queued[1] = 3;
    ring = next_failed;
    assert(look(&other, '#') == 0 && other.builds == 0 && other.index_calls == 0);
    assert(next_failed == ring);
    other.queued[1] = 0; /* built and emptied */
    assert(look(&other, '#') == '#' + 1 && other.builds == 1);
    other.has_queued = 0; /* freed */
    assert(look(&other, '$') == '$' + 1 && other.builds == 2);

    /* A file that cannot be opened, or no glyph set: no build. */
    make_scalable(&other);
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
    make_scalable(&scalable);
    scalable.reenter = '&';
    assert(look(&scalable, '(') == '(' + 1);
    assert(scalable.builds == 1 && scalable.reentered == 0 && !scalable.strikes['&']);
    scalable.reenter = 0;
    assert(look(&scalable, '&') == '&' + 1 && scalable.builds == 2);

    /* Below STRIKES_LIMIT strikes a font builds appends; at the limit it
     * builds nothing more, asks nothing and keeps no failure, until Apple's
     * own build frees strikes. */
    make_scalable(&scalable);
    uint32_t character = 0x21;
    while (scalable.cache[2] < STRIKES_LIMIT) {
        while (scalable.strikes[character] || !scalable.file[character])
            character++;
        assert(look(&scalable, character) == character + 1);
        assert(scalable.last_kind == OSOS_GLYPH_STRIKE_APPEND);
    }
    while (scalable.strikes[character] || !scalable.file[character])
        character++;
    int builds = scalable.builds;
    calls = scalable.index_calls;
    ring = next_failed;
    assert(look(&scalable, character) == 0);
    assert(scalable.builds == builds && scalable.index_calls == calls);
    assert(next_failed == ring && scalable.cache[2] == STRIKES_LIMIT);
    free_strikes(&scalable);
    assert(look(&scalable, character) == character + 1);
    assert(scalable.builds == builds + 1 && scalable.cache[2] == PERMANENT + 1);
    return 0;
}
