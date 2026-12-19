/* SPDX-License-Identifier: GPL-3.0-only */
/* View::Draw as Apple wrote it, for menu_rows.c's hook on its entry: the two
 * words the hook replaced, then the rest of the function. */
#include "native/menu_view.h"
.syntax unified
.arm
.text
.balign 4
.global rows_original_view_draw
.type rows_original_view_draw,%function
rows_original_view_draw:
    .word OSOS_VIEW_DRAW_WORD_0
    .word OSOS_VIEW_DRAW_WORD_1
    ldr pc, =OSOS_VIEW_DRAW_CONTINUE
.size rows_original_view_draw, .-rows_original_view_draw
.ltorg
