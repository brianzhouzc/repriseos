/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

/* OSOS 2.0.5 fonts and their glyph strikes (payload/fonts.c). Native entries
 * use ARM state.
 *
 * A font draws only the glyphs its strikes hold: blocks of glyphs rendered
 * ahead from the font file. Apple's preload builds the characters of its own
 * strings; payload/rvx/text.c adds those of the RVX text pools. Two classes
 * have strikes, ScalableFont (Helvetica, vtable 0x0898baec) and the class of
 * the CJK fallback fonts ("All iPodFont W6-3", vtable 0x089af018). Their
 * vtables share one layout. The method offsets are the RVX SDK's
 * (rvx-sdk/osos-2.0.5.h); Font_built_glyph_method is named upstream in
 * 3ae1d00. */
/* Font_glyph_index_method: a character's glyph index in the file, or 0. */
#define OSOS_FONT_GLYPH_INDEX 0x08
/* Font_build_glyphs_method(font, kind, built *): the glyph set into a strike. */
#define OSOS_FONT_BUILD_GLYPHS 0x1c
/* Font_built_glyph_method: the glyph index if a strike holds it, else 0. */
#define OSOS_FONT_BUILT_GLYPH 0x20
/* Font_glyph_set_method: the characters the next build takes, made on first use. */
#define OSOS_FONT_GLYPH_SET 0x28
/* Font_open_method: opens the file if it is closed; 0 if it cannot. */
#define OSOS_FONT_OPEN 0x2c

/* Each class's built glyph method and its slot, and the fields its methods
 * read: the glyph cache that holds the strikes (0x0812380c stores it), and
 * the glyph set, NULL until characters are queued and again after a build. */
#define OSOS_SCALABLE_FONT_BUILT_GLYPH 0x082914d4
#define OSOS_SCALABLE_FONT_BUILT_GLYPH_SLOT 0x0898bb0c
#define OSOS_SCALABLE_FONT_STRIKES 0x70
#define OSOS_SCALABLE_FONT_GLYPH_SET 0x8c
#define OSOS_CJK_FONT_BUILT_GLYPH 0x0829d848
#define OSOS_CJK_FONT_BUILT_GLYPH_SLOT 0x089af038
#define OSOS_CJK_FONT_STRIKES 0x9c
#define OSOS_CJK_FONT_GLYPH_SET 0xa0

/* A glyph cache's count of strikes (GlyphCache_Contains 0x0828e890 walks
 * them all for each glyph); BitSet_count, the characters a set holds. */
#define OSOS_GLYPH_CACHE_STRIKES 0x08
#define OSOS_BIT_SET_COUNT 0x04
/* BitSet_Set(set, bit, value). A glyph set holds characters below U+FFFF. */
#define OSOS_BIT_SET 0x0826b0ec
#define OSOS_GLYPH_SET_LIMIT 0xffff
/* GlyphStrikeKind_Append: a build of this kind frees no strike. A Normal
 * build (0) in a font that holds ten or more first frees every strike but the
 * permanent ones (0x08104c6c). */
#define OSOS_GLYPH_STRIKE_APPEND 1
