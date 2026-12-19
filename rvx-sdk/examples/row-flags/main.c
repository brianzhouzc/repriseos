/* SPDX-License-Identifier: GPL-3.0-only */

/* Row flags of the iPodBT fork's library ipodbt-ui (ipodbt-ui.h), for the
 * emulator and the iPod: grayed rows, two-row entries and compact rows with a
 * value and an arrow, on a list and a dynamic list, and a page with nothing to
 * select. On a core without the library every row is an ordinary row. A
 * dynamic list's title names the last row Select reached. */

#include "rv_api.h"
#include "rv_menus.h"
#include "rv_ui.h"
#include "rv_libc.h"
#include "ipodbt-ui.h"

enum { GRAY = 1, CHOSEN, HIDE };

static void nothing(const struct rv_context *ctx)
{
    (void)ctx;
}

/* Flips the third row between grayed and not; the change shows at the
 * refresh, as an extension's state change would. */
static void toggle(const struct rv_context *ctx)
{
    rv_setting_set_int(ctx->self, GRAY, !rv_setting_get_int(ctx->self, GRAY));
    rv_ui_refresh(ctx->self, NULL);
}

/* Hides Confirm, and with it the warning's place as its subtitle. */
static void hide_confirm(const struct rv_context *ctx)
{
    rv_setting_set_int(ctx->self, HIDE, !rv_setting_get_int(ctx->self, HIDE));
    rv_ui_refresh(ctx->self, NULL);
}

static const struct rv_row rows[] = {
    RV_ROW_ACTION(RV_TEXT(action), nothing),
    RV_ROW_SETTING(RV_TEXT(grayed_info), GRAY),
    RV_ROW_ACTION(RV_TEXT(toggled), nothing),
    RV_ROW_SETTING(RV_TEXT(device), GRAY),
    RV_ROW_SETTING(RV_TEXT(grayed_device), GRAY),
    RV_ROW_ACTION(RV_TEXT(confirm), nothing),
    RV_ROW_INFO(RV_TEXT(warning), NULL),
    RV_ROW_ACTION(RV_TEXT(toggle), toggle),
    RV_ROW_ACTION(RV_TEXT(hide), hide_confirm),
    RV_ROW_PUSH(RV_TEXT(dynamic), "dynamic"),
    RV_ROW_PUSH(RV_TEXT(below), "below"),
    RV_ROW_PUSH(RV_TEXT(info), "info"),
};

static int row_shown(const struct rv_context *ctx, uint32_t row)
{
    return row != 5 || !rv_setting_get_int(ctx->self, HIDE);
}

static uint32_t list_flags(const struct rv_context *ctx, uint32_t row)
{
    switch (row) {
    case 1:
        return IPODBT_ROW_GRAYED;
    case 2:
        return rv_setting_get_int(ctx->self, GRAY) ? IPODBT_ROW_GRAYED : 0;
    case 3:
        return IPODBT_ROW_SUBMENU;
    case 4:
        return IPODBT_ROW_SUBMENU | IPODBT_ROW_GRAYED;
    case 6:
        /* No longer a subtitle once Confirm is hidden, as ipodbt-ui.h asks. */
        return rv_setting_get_int(ctx->self, HIDE) ? 0 : IPODBT_ROW_SUBTITLE;
    default:
        return 0;
    }
}

/* A pair at the top, devices, and a pair at the bottom of a list that
 * scrolls. */
enum { DEVICES = 10, DYNAMIC_ROWS = DEVICES + 4 };

static uint32_t dynamic_count(const struct rv_context *ctx)
{
    (void)ctx;
    return DYNAMIC_ROWS;
}

static const char *dynamic_row(const struct rv_context *ctx, uint32_t index,
                               const char **value)
{
    static char name[16];
    if (index == 0)
        return "Search Again";
    if (index == 1)
        return "Not searching";
    if (index == DYNAMIC_ROWS - 2)
        return rv_text(ctx->self, RV_TEXT(confirm));
    if (index == DYNAMIC_ROWS - 1)
        return rv_text(ctx->self, RV_TEXT(warning));
    *value = rv_text(ctx->self, index == 2 ? RV_TEXT(connected) : RV_TEXT(saved));
    rv_format(name, sizeof name, "Device %u", (unsigned)(index - 1));
    return name;
}

static uint32_t dynamic_flags(const struct rv_context *ctx, uint32_t row)
{
    (void)ctx;
    if (row == 1 || row == DYNAMIC_ROWS - 1)
        return IPODBT_ROW_SUBTITLE;
    if (row >= 2 && row < DYNAMIC_ROWS - 2)
        return IPODBT_ROW_SUBMENU | (row == 3 ? IPODBT_ROW_GRAYED : 0);
    return 0;
}

static int chosen(const struct rv_context *ctx, uint32_t index)
{
    rv_setting_set_int(ctx->self, CHOSEN, (int32_t)index + 1);
    rv_ui_refresh(ctx->self, NULL);
    return 0;
}

static const char *dynamic_title(const struct rv_context *ctx)
{
    static char title[24];
    int32_t last = rv_setting_get_int(ctx->self, CHOSEN);
    if (!last)
        return rv_text(ctx->self, RV_TEXT(dynamic));
    rv_format(title, sizeof title, "Chose %d", (int)(last - 1));
    return title;
}

static uint32_t info_count(const struct rv_context *ctx)
{
    (void)ctx;
    return 4;
}

static const char *info_row(const struct rv_context *ctx, uint32_t index,
                            const char **value)
{
    static const char *const labels[] = {"Version", "Module", "Session", "Result"};
    static const char *const values[] = {"1.0", "IDC777", "Inactive", "OK"};
    (void)ctx;
    *value = values[index];
    return labels[index];
}

static uint32_t all_grayed(const struct rv_context *ctx, uint32_t row)
{
    (void)ctx;
    (void)row;
    return IPODBT_ROW_GRAYED;
}

static const struct rv_setting settings[] = {
    RV_SETTING_BOOL(GRAY, RV_TEXT(toggle), 1),
    RV_SETTING_INT(CHOSEN, RV_TEXT(dynamic), 0, 0, DYNAMIC_ROWS),
    RV_SETTING_BOOL(HIDE, RV_TEXT(hide), 0),
};

/* A long-press menu on the lists with flags. */
static const struct rv_context_row context[] = {
    RV_CONTEXT_ROW(RV_ROW_ACTION(RV_TEXT(toggle), toggle)),
};

static const struct rv_screen screens[] = {
    RV_SCREEN_LIST("rows", RV_TEXT(row_flags), rows, .list.available = row_shown,
                   .layout = RV_LAYOUT_FULL, RV_SCREEN_CONTEXT(context)),
    RV_SCREEN_DYNAMIC_LIST("dynamic", RV_TEXT(dynamic), dynamic_count, dynamic_row,
                           .dynamic.select = chosen, .title_text = dynamic_title,
                           .layout = RV_LAYOUT_FULL, RV_SCREEN_CONTEXT(context)),
    /* The detail below: 44-pixel rows, where only GRAYED applies. */
    RV_SCREEN_DYNAMIC_LIST("below", RV_TEXT(below), dynamic_count, dynamic_row,
                           .dynamic.detail = RV_DETAIL_BELOW, .layout = RV_LAYOUT_FULL),
    RV_SCREEN_DYNAMIC_LIST("info", RV_TEXT(info), info_count, info_row,
                           .dynamic.select = chosen, .layout = RV_LAYOUT_FULL),
};

static const struct rv_menu_entry entries[] = {
    RV_MENU_ENTRY(RV_MENU_SETTINGS, RV_SETTINGS_LEGAL,
                  RV_ROW_PUSH(RV_TEXT(row_flags), "rows"),
                  .pane = RV_PANE(.caption = RV_TEXT(row_flags_caption))),
};

static const struct rv_descriptor extension = {
    .size = sizeof extension,
    RV_SETTINGS(settings),
    RV_SCREENS(screens),
    RV_ENTRIES(entries),
};

const struct rv_descriptor *rv_module_entry(rv_extension_handle self)
{
    RV_OPTIONAL(ipodbt_ui_row_flags, 0, self, "rows", list_flags);
    RV_OPTIONAL(ipodbt_ui_row_flags, 0, self, "dynamic", dynamic_flags);
    RV_OPTIONAL(ipodbt_ui_row_flags, 0, self, "below", dynamic_flags);
    RV_OPTIONAL(ipodbt_ui_row_flags, 0, self, "info", all_grayed);
    return &extension;
}
