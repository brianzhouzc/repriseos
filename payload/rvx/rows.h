/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "screen.h"

/* Row flags of extensions' list screens (rows.c, the library ipodbt-ui). */
struct rows;
struct core_screen;

/* Asks the flags of the visible rows of list frame `f` again, with `ctx` as
 * the context the callback gets (its row set per row); nothing for a screen
 * without flags. For a frame under another open frame of its screen, the
 * flags are asked for that one, with its own context: the list shows its
 * rows (rvx_owner_of). */
void rvx_rows_update(struct frame *f, const struct context *ctx);
/* List frame `f` shows again, as the one above it closes: asks its flags,
 * for `f` itself even while frames above it are still open, when they were
 * last asked for another frame of its screen. */
void rvx_rows_shown(struct frame *f);
/* The rows of list screen `s` changed without a refresh (a hosted row was
 * shown or hidden, or made at the list's first build): asks the flags of its
 * open frame again. Nothing for NULL or a screen no frame shows. */
void rvx_rows_changed(const struct core_screen *s);
/* The flags of visible row `position` of the list showing ITEM table `table`,
 * 0 past its rows; -1 for a table no screen with flags shows. */
int rvx_rows_flags(u32 table, u32 position);
/* 1 when visible row `position` of list frame `f` is grayed or a subtitle:
 * Select on it does nothing. */
int rvx_rows_inert(const struct frame *f, u32 position);
/* Drops `p`'s registrations whose callback lies in `bytes` at `image`. */
void rvx_rows_forget(Pkg *p, const void *image, u32 bytes);
/* Property_Layout of row `row`, or Property_LayoutSet, of dynamic list frame
 * `f` when its row is styled (core_lists_row_styled); 0 otherwise. */
int rvx_rows_layout(const struct frame *f, u32 row, u32 type, uintptr_t *out);
/* The flags of declared row `row` of list screen `s` (while it builds), asked
 * with no controller; 0 for a screen without flags. */
u32 rvx_rows_ask(const struct core_screen *s, u32 row);
/* The registration for list screen `s`, NULL for none. */
const struct rows *rvx_rows_of(const struct core_screen *s);
