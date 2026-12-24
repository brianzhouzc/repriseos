/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "screen.h"

/* Row flags of extensions' list screens (rows.c, the library ipodbt-ui), and
 * the rows a list's `available` hides, which every frame of its screen shares
 * in one ITEM table. */
struct rows;
struct core_screen;

/* Adds the row types 32 and 33 (menu_rows.c) to Apple's list. Apple builds a
 * list's row templates when it builds the list's template, for the types in
 * the EEEE stored under its list view's id, or for its default types when
 * there is none, as for this list. Called when the UI's resources are
 * registered, before Apple builds its templates. Lists with row flags then show
 * through the same template as every other list: Apple slides a list alone
 * only between layouts that share its template, and the whole screen between
 * others (iPodBT #274). */
void rvx_rows_register(void);

/* Asks list frame `f`'s `available` (a list's) and the flags of its visible
 * rows again, with `ctx` as the context the callbacks get (the flags' row set
 * per row); no flags for a screen without them. Nothing for a frame under
 * another open frame of its screen: the list shows that one's rows
 * (rvx_owner_of). For a push and for rv_ui_refresh, which asks the frames
 * from the top down. */
void rvx_rows_update(struct frame *f, const struct context *ctx);
/* List frame `f` shows again, as the one above it closes: asks its
 * `available` and its flags, for `f` itself even while frames above it are
 * still open, when they were last asked for another frame of its screen.
 * Returns 1 when it asked, or when another frame of its screen was pushed
 * over it since it last showed (rvx_rows_cover), whoever was asked since: the
 * list then shows another frame's rows and highlight. */
int rvx_rows_shown(struct frame *f);
/* The rows of list screen `s` changed without a refresh (a hosted row was
 * shown or hidden, or made at the list's first build), or a push of it failed
 * after it was prepared: asks the flags of its open frame again, and its
 * `available` too when they were last asked for another frame. Nothing for
 * NULL or a screen no frame shows. */
void rvx_rows_changed(const struct core_screen *s);
/* Pushes frame `f`, whose controller is made, over controller `parent`, and
 * puts its highlight on the row it opens on. 0 when `f` is gone or leaving once
 * the push returns; nothing may read `f` then.
 * A choice screen opens on `selected`, a dynamic list on the row its
 * `.dynamic.initial` names. That row is stored before the push as the state
 * Apple keeps for the screen, as Apple does before a push of its own: Apple's
 * list comes in on that state, and a half-screen list slides in as it was drawn
 * then. Without it the list slid in on the row it was left on, and the highlight
 * jumped once it was there (iPodBT #278). The row is selected after the push as
 * well: over another frame of its screen, Apple saves that one's row in the same
 * state as the push starts. */
int rvx_rows_push(struct frame *f, void *parent);
/* List frame `f` was pushed: marks the other open frames of its screen,
 * whose rows and highlight Apple's list now draws for `f`, so that each draws
 * again when it next shows (rvx_rows_shown). Returns 1 when there was one.
 * They share its ids, and Apple's list keeps the rows and the highlight it
 * drew for one of them until the model says the rows changed and a row is
 * selected (iPodBT #139). */
int rvx_rows_cover(struct frame *f);
/* Visible row `row` of list frame `f` when it is there and not grayed or a
 * subtitle; else its first such row, 0 for none. Where its highlight goes. */
u32 rvx_rows_usable(struct frame *f, u32 row);
/* The hosted row at visible position `position` of list screen `s` was shown
 * (`shown`) or hidden. Apple's list, its row count changed, put its highlight
 * on its first row (iPodBT #156). Its rows are counted as Apple's list has
 * them now (rvx_row_count and rvx_guest_count). When the top frame shows `s`:
 * moves the row it last chose (`selected`) with the rows, and returns where
 * the highlight goes from `highlight`, the position it had before: the row it
 * was on, wherever that row is now. A hidden row's highlight goes to the row
 * that takes its place, or to the one above it when it was the last. -1 when
 * `highlight` is -1 or no top frame shows `s`. */
int32_t rvx_rows_moved(const struct core_screen *s, u32 position, int shown,
                       int32_t highlight);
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
