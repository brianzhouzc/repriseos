/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "screen.h"

/* Row flags of extensions' list screens (rows.c, the library ipodbt-ui). */
struct rows;
struct core_screen;

/* Asks the flags of the visible rows of list frame `f` again, with `ctx` as
 * the context the callback gets (its row set per row); nothing for a screen
 * without flags. */
void rvx_rows_update(struct frame *f, const struct context *ctx);
/* The flags of visible row `position` of the list showing ITEM table `table`,
 * 0 past its rows; -1 for a table no screen with flags shows. */
int rvx_rows_flags(u32 table, u32 position);
/* 1 when visible row `position` of list frame `f` is grayed: Select on it
 * does nothing. */
int rvx_rows_inert(const struct frame *f, u32 position);
/* Drops `p`'s registrations whose callback lies in `bytes` at `image`. */
void rvx_rows_forget(Pkg *p, const void *image, u32 bytes);
/* The registration for list screen `s`, NULL for none. */
const struct rows *rvx_rows_of(const struct core_screen *s);
