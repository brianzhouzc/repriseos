/* SPDX-License-Identifier: GPL-3.0-only */

/* What the iPodBT fork of the RepriseOS core exports as the library
 * `ipodbt-ui` (ipodbt-ui.toml): grayed rows, two-row entries and compact
 * value-and-chevron rows on an extension's list and dynamic list screens. List
 * it under `[libraries] optional`. The extension then also runs on other
 * cores, where the function is NULL: call it through RV_OPTIONAL or test it
 * first. Guard every action in C as well, since a row is not grayed there. */

#ifndef IPODBT_UI_H
#define IPODBT_UI_H
#include <stdint.h>
#include "rv_api.h"

enum {
    /* Title and value in gray, no submenu arrow; the wheel and the Up and
     * Down keys (a remote's arrows) skip the row, and Select on it does
     * nothing. A list with nothing else keeps an internal cursor with no
     * highlight and no click. */
    IPODBT_ROW_GRAYED = 1,
    /* The second line of the row shown above it, in Apple's smaller font. The
     * two stay 24-pixel rows under one highlight, and moving onto the first
     * scrolls both into view. The subtitle takes no focus and does nothing on
     * Select. It joins only a row of the screen's own that is no subtitle: not
     * on the first row, under a subtitle, or under a hosted or stock Settings
     * row. Clear it when the row above is hidden. A dynamic list's row is
     * then an ordinary row; a list's row keeps its smaller line (below) and
     * shows gray, with no focus. Hide that row too to take it away. */
    IPODBT_ROW_SUBTITLE = 2,
    /* A 24-pixel row with its value beside the label and Apple's submenu
     * arrow, which the iPod shows on the highlighted row. For a row with a
     * value: a setting or info row of a list, a dynamic list's row. */
    IPODBT_ROW_SUBMENU = 4,
};

/* Flags the rows of the extension's list or dynamic list screen `screen` (its
 * id) with `flags`, NULL to stop; one callback per screen, a second replaces
 * the first. Register before the screen is first pushed, from the module
 * entry. The core asks the callback for each visible row when the screen is
 * pushed, at each rv_ui_refresh that reads the screen, when a list shows again
 * after the flags were asked for another frame of its screen, when a push of
 * the screen fails while another frame of it is open, and when a row another
 * extension hosts in a list first appears at the list's first build, or is
 * shown or hidden; never while the list draws. A screen open more than once
 * (pushed again with another `arg`) shows the rows of its frame on top, and
 * the flags are that frame's: the callback gets that frame's context, and a
 * refresh asks for that frame only.
 * `row` is the declared row's index in a list (ctx->row is the same),
 * the row's index in a dynamic list. A hosted row or a stock Settings row is
 * never asked, and a screen with more than 128 visible rows has no flags.
 *
 * GRAYED changes at each refresh. SUBTITLE and SUBMENU choose a row's type:
 * a dynamic list's rows take theirs at each refresh, a list's declared rows
 * when the list is first built, and keep it until the iPod restarts. After
 * that, clearing SUBTITLE on a list's row only unpairs it, and SUBMENU is
 * read no more. A dynamic list whose detail is not beside the label has
 * 44-pixel rows: there only GRAYED applies, and its rows keep their type.
 *
 * A refresh moves no highlight of its own. When it leaves the list's row count
 * as it was, the highlight stays where it was, on a row the refresh grayed
 * too: that row then draws with no highlight, Select on it does nothing, and
 * the next wheel step or Up or Down moves the highlight to a row that can be
 * used. When a refresh changes the count, Apple's list goes to its first row,
 * and the core moves the highlight on to the next row below that can be used.
 * When a hosted row comes or goes, the highlight stays on the row it was on;
 * when that row is the one that goes, on the row after it, or on the one
 * above when it was the last.
 *
 * `flags` must be code of a loaded module; it is dropped when that module
 * unloads. RV_OK; RV_NOT_FOUND to stop a screen without a callback;
 * RV_BAD_ARGUMENT for an empty id or one of 32 characters or more, or a
 * callback outside the extension's code; RV_NO_MEMORY. */
int (ipodbt_ui_row_flags)(rv_extension_handle self, const char *screen,
                          uint32_t (*flags)(const struct rv_context *ctx, uint32_t row));

#endif
