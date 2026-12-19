/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

/* Row flags of an RVX list screen (rvx-sdk/ipodbt-ui.h), as the runtime
 * answers them for a list's visible rows. */
enum {
    CFW_ROW_GRAYED = 1,   /* gray, no arrow, skipped by the wheel and Up and Down,
                             Select ignored */
    CFW_ROW_SUBTITLE = 2, /* the second line of the row above: no focus, no event */
    CFW_ROW_SUBMENU = 4,  /* 24 pixels with the value beside and the submenu arrow */
    /* The most visible rows of a list the flags cover; a longer list has none. */
    CFW_ROWS_MAX = 128,
};

/* The MenuView and MenuList methods the row flags replace (menu_rows.c). Each
 * forwards to Apple's method for a list whose screen registered no flags. */
int cfw_menu_rows_move(void *view, int delta);
int cfw_menu_rows_group_move(void *view, int delta);
int cfw_menu_rows_move_up(void *view, int rows);
int cfw_menu_rows_move_down(void *view, int rows);
void cfw_menu_rows_select(void *view, int index, int notify);
void cfw_menu_rows_draw(void *view, uint32_t argument, void *clip, uint32_t row,
                        void *rect, int selected, int alternate);
void cfw_menu_rows_invalidate(void *view, int index);
int cfw_menu_rows_query(void *model, uint32_t kind, uint32_t property, int index,
                        uintptr_t *out);
/* MenuList's one-time type-12 provider: also registers types 32 and 33. */
void *cfw_menu_rows_provider(void *storage, int arrow, int width);
/* View::Draw: the background of a row of a highlighted two-row entry. */
void cfw_menu_rows_view_draw(void *view, void *argument, const int32_t *clip);
