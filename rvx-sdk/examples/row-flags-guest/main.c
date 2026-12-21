/* SPDX-License-Identifier: GPL-3.0-only */

/* Rows hosted in the list of the example row-flags, for the emulator and the
 * iPod: Show Guest Row, after its Action row, shows and hides Guest Row and
 * Guest Row 2, both on one setting, while the list is open; Guest Row hides
 * both when chosen; Show Guest Row (End), after the list's last row, shows
 * and hides them from below. The list's grayed and compact rows below them
 * keep their flags as the rows above them come and go (ipodbt-ui.h), and the
 * highlight stays on the row it was on (iPodBT #156). Without row-flags
 * running, none shows. */

#include "rv_api.h"
#include "rv_ui.h"

enum { SHOWN = 1 };

static void hide(const struct rv_context *ctx)
{
    rv_setting_set_int(ctx->self, SHOWN, 0);
}

static void show_or_hide(const struct rv_context *ctx)
{
    rv_setting_set_int(ctx->self, SHOWN, !rv_setting_get_int(ctx->self, SHOWN));
}

static const struct rv_setting settings[] = {
    RV_SETTING_BOOL(SHOWN, RV_TEXT(guest), 1),
};

static const struct rv_menu_entry entries[] = {
    {.row = RV_ROW_ACTION(RV_TEXT(show_guest), show_or_hide),
     .host = "row-flags",
     .host_screen = "rows",
     .host_after = "action"},
    {.row = RV_ROW_ACTION(RV_TEXT(guest), hide),
     .shown_by = SHOWN,
     .host = "row-flags",
     .host_screen = "rows",
     .host_after = "action"},
    {.row = RV_ROW_ACTION(RV_TEXT(guest2), hide),
     .shown_by = SHOWN,
     .host = "row-flags",
     .host_screen = "rows",
     .host_after = "action"},
    {.row = RV_ROW_ACTION(RV_TEXT(show_guest_end), show_or_hide),
     .host = "row-flags",
     .host_screen = "rows"},
};

static const struct rv_descriptor extension = {
    .size = sizeof extension,
    RV_SETTINGS(settings),
    RV_ENTRIES(entries),
};

const struct rv_descriptor *rv_module_entry(rv_extension_handle self)
{
    (void)self;
    return &extension;
}
