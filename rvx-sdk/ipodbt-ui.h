/* SPDX-License-Identifier: GPL-3.0-only */

/* What the iPodBT fork of the RepriseOS core exports as the library
 * `ipodbt-ui` (ipodbt-ui.toml): grayed rows on an extension's list and dynamic
 * list screens. List it under `[libraries] optional`. The extension then also
 * runs on other cores, where the function is NULL: call it through
 * RV_OPTIONAL or test it first. Guard every action in C as well, since a row
 * is not grayed there. */

#ifndef IPODBT_UI_H
#define IPODBT_UI_H
#include <stdint.h>
#include "rv_api.h"

enum {
    /* Title and value in gray, no submenu arrow; the wheel skips the row and
     * Select on it does nothing. A list with nothing else keeps an internal
     * cursor with no highlight and no click. */
    IPODBT_ROW_GRAYED = 1,
};

/* Flags the rows of the extension's list or dynamic list screen `screen` (its
 * id) with `flags`, NULL to stop; one callback per screen, a second replaces
 * the first. Register before the screen is first pushed, from the module
 * entry. The core asks the callback for each visible row when the screen is
 * pushed and at each rv_ui_refresh that reads the screen, never while the list
 * draws. `row` is the declared row's index in a list (ctx->row is the same),
 * the row's index in a dynamic list. A hosted row or a stock Settings row is
 * never asked, and a screen with more than 128 visible rows has no flags.
 *
 * `flags` must be code of a loaded module; it is dropped when that module
 * unloads. RV_OK; RV_NOT_FOUND to stop a screen without a callback;
 * RV_BAD_ARGUMENT for an empty id or one of 32 characters or more, or a
 * callback outside the extension's code; RV_NO_MEMORY. */
int (ipodbt_ui_row_flags)(rv_extension_handle self, const char *screen,
                          uint32_t (*flags)(const struct rv_context *ctx, uint32_t row));

#endif
