/* SPDX-License-Identifier: GPL-3.0-only */

/* Two rows hosted in the list of the example row-flags, after its Action row,
 * for the emulator and the iPod: Show Guest Row shows and hides Guest Row
 * while the list is open. The list's grayed and compact rows below them keep
 * their flags as the rows above them come and go (ipodbt-ui.h). Without
 * row-flags running, neither row shows. */

#include "rv_api.h"
#include "rv_ui.h"

enum { SHOWN = 1 };

static void nothing(const struct rv_context *ctx)
{
    (void)ctx;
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
    {.row = RV_ROW_ACTION(RV_TEXT(guest), nothing),
     .shown_by = SHOWN,
     .host = "row-flags",
     .host_screen = "rows",
     .host_after = "action"},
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
