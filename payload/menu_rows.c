/* SPDX-License-Identifier: GPL-3.0-only */
/* Row flags on Apple's lists: grayed rows, for the RVX list screens whose
 * extension registered flags through the fork-private library ipodbt-ui
 * (rvx/rows.c). Every other
 * list, and every list while the runtime is down, takes Apple's code: each hook
 * first asks the runtime whether the list's ITEM table is one with flags.
 * Ported from iPodBT's custom firmware (cfw/bt_ui_native.c), where the same
 * hooks served its Bluetooth menus. */
#include "menu_rows.h"
#include "native/menu_view.h"

enum {
    KIND_ITEM = 0x4c69746d,   /* Litm: visible index -> ITEM id */
    KIND_COLOR = 0x436f6c72,  /* Colr */
    KIND_STRING = 0x53747220, /* Str  */
    DISCLOSURE_NORMAL = 0x8027,
    DISCLOSURE_SELECTED = 0x8028,
    UNFOCUSABLE = CFW_ROW_GRAYED,
};

#ifdef CFW_MENU_ROWS_HOST
/* The host tests (patching/tests/fixtures/menu_rows.c) supply these. */
#define PATCH_ARM
uint32_t rows_view_table(void *view);
uint32_t rows_model_table(void *model);
int rows_flags(uint32_t table, uint32_t position);
int rows_selection(void *view);
void rows_show_selection(void *view, int index);
const int *rows_ordinary_row(void *view);
void rows_damage_all(void *view);
void rows_original_select(void *view, int index, int notify);
void rows_original_draw(void *view, uint32_t argument, void *clip, uint32_t row,
                        void *rect, int selected, int alternate);
int rows_original_query(void *model, uint32_t kind, uint32_t property, int index,
                        uintptr_t *out);
int rows_original_move(void *view, int delta);
int rows_original_group_move(void *view, int delta);
void rows_original_invalidate(void *view, int index);
#else
#include "osos.h"
#include "patch.h"
#include "rvx/runtime.h"

/* The four MenuView classes: every list on the iPod is one of them. */
PATCH_POINTER(OSOS_MENU_VIEW_0_SELECT_SLOT, OSOS_MENU_VIEW_SELECT,
              cfw_menu_rows_select);
PATCH_POINTER(OSOS_MENU_VIEW_1_SELECT_SLOT, OSOS_MENU_VIEW_SELECT,
              cfw_menu_rows_select);
PATCH_POINTER(OSOS_MENU_VIEW_2_SELECT_SLOT, OSOS_MENU_VIEW_SELECT,
              cfw_menu_rows_select);
PATCH_POINTER(OSOS_MENU_VIEW_3_SELECT_SLOT, OSOS_MENU_VIEW_SELECT,
              cfw_menu_rows_select);
PATCH_POINTER(OSOS_MENU_VIEW_0_DRAW_SLOT, OSOS_MENU_VIEW_DRAW_ROW, cfw_menu_rows_draw);
PATCH_POINTER(OSOS_MENU_VIEW_1_DRAW_SLOT, OSOS_MENU_VIEW_DRAW_ROW, cfw_menu_rows_draw);
PATCH_POINTER(OSOS_MENU_VIEW_2_DRAW_SLOT, OSOS_MENU_VIEW_DRAW_ROW, cfw_menu_rows_draw);
PATCH_POINTER(OSOS_MENU_VIEW_3_DRAW_SLOT, OSOS_MENU_VIEW_DRAW_ROW, cfw_menu_rows_draw);
/* Every reference to MenuView::InvalidateRow, also from the selection and
 * layout code. */
PATCH_POINTER(OSOS_MENU_VIEW_0_INVALIDATE_SLOT, OSOS_MENU_VIEW_INVALIDATE_ROW,
              cfw_menu_rows_invalidate);
PATCH_POINTER(OSOS_MENU_VIEW_1_INVALIDATE_SLOT, OSOS_MENU_VIEW_INVALIDATE_ROW,
              cfw_menu_rows_invalidate);
PATCH_POINTER(OSOS_MENU_VIEW_2_INVALIDATE_SLOT, OSOS_MENU_VIEW_INVALIDATE_ROW,
              cfw_menu_rows_invalidate);
PATCH_POINTER(OSOS_MENU_VIEW_3_INVALIDATE_SLOT, OSOS_MENU_VIEW_INVALIDATE_ROW,
              cfw_menu_rows_invalidate);
/* The wheel's final row is chosen before Apple reports a move to the clicker:
 * ordinary detents (+0x1e4) and accelerated groups (+0x1f0). */
PATCH_POINTER(OSOS_MENU_VIEW_0_MOVE_SLOT, OSOS_MENU_VIEW_MOVE, cfw_menu_rows_move);
PATCH_POINTER(OSOS_MENU_VIEW_1_MOVE_SLOT, OSOS_MENU_VIEW_MOVE, cfw_menu_rows_move);
PATCH_POINTER(OSOS_MENU_VIEW_2_MOVE_SLOT, OSOS_MENU_VIEW_MOVE, cfw_menu_rows_move);
PATCH_POINTER(OSOS_MENU_VIEW_3_MOVE_SLOT, OSOS_MENU_VIEW_MOVE, cfw_menu_rows_move);
PATCH_POINTER(OSOS_MENU_VIEW_0_GROUP_MOVE_SLOT, OSOS_MENU_VIEW_GROUP_MOVE,
              cfw_menu_rows_group_move);
PATCH_POINTER(OSOS_MENU_VIEW_1_GROUP_MOVE_SLOT, OSOS_MENU_VIEW_GROUP_MOVE,
              cfw_menu_rows_group_move);
PATCH_POINTER(OSOS_MENU_VIEW_2_GROUP_MOVE_SLOT, OSOS_MENU_VIEW_GROUP_MOVE,
              cfw_menu_rows_group_move);
PATCH_POINTER(OSOS_MENU_VIEW_3_GROUP_MOVE_SLOT, OSOS_MENU_VIEW_GROUP_MOVE,
              cfw_menu_rows_group_move);
PATCH_POINTER(OSOS_MENU_LIST_QUERY_SLOT, OSOS_MENU_LIST_QUERY, cfw_menu_rows_query);

static void *view_model(void *view)
{
    void *source = ((void **)view)[OSOS_MENU_VIEW_SOURCE / 4];
    void *model = source ? ((void *(*)(void *, uint32_t))OSOS_VIEW_INTERFACE)(
                               source, OSOS_MENU_LIST_INTERFACE)
                         : 0;
    return model && *(const uint32_t *)model == OSOS_MENU_LIST_VTABLE ? model : 0;
}

/* The ITEM table a MenuList shows, as Apple's getter 08194448 reads it; not
 * its notification alias at +0x2c. */
static uint32_t rows_model_table(void *model)
{
    const uint32_t *reference = (const uint32_t *)(uintptr_t)((
        const uint32_t *)model)[OSOS_MENU_LIST_REFERENCE / 4];
    return reference ? reference[OSOS_MENU_LIST_REFERENCE_ID / 4] : 0;
}

static uint32_t rows_view_table(void *view)
{
    void *model = view_model(view);
    return model ? rows_model_table(model) : 0;
}

static int rows_flags(uint32_t table, uint32_t position)
{
    return cfw_rvx_row_flags(table, position);
}

static int rows_selection(void *view)
{
    return ((int (*)(void *))OSOS_MENU_VIEW_SELECTION)(view);
}

/* MenuView's scroll to the selection (+0x174) keeps Apple's focus cleanup,
 * ListS events and delayed selection. It gets the final row, so its own
 * cursor writes cannot bring back a row the wheel skipped. */
static void rows_show_selection(void *view, int index)
{
    ((void (*)(void *, int))(
        *(uintptr_t **)view)[OSOS_MENU_VIEW_SHOW_SELECTION_SLOT / 4])(view, index);
}

static const int *rows_ordinary_row(void *view)
{
    return ((const int **)view)[OSOS_MENU_VIEW_ROW / 4];
}

static void rows_damage_all(void *view)
{
    ((void (*)(void *))OSOS_MENU_VIEW_DAMAGE_ALL)(view);
}

static void rows_original_select(void *view, int index, int notify)
{
    ((void (*)(void *, int, int))OSOS_MENU_VIEW_SELECT)(view, index, notify);
}

static void rows_original_draw(void *view, uint32_t argument, void *clip, uint32_t row,
                               void *rect, int selected, int alternate)
{
    ((void (*)(void *, uint32_t, void *, uint32_t, void *, int,
               int))OSOS_MENU_VIEW_DRAW_ROW)(view, argument, clip, row, rect, selected,
                                             alternate);
}

static int rows_original_query(void *model, uint32_t kind, uint32_t property, int index,
                               uintptr_t *out)
{
    return (
        (int (*)(void *, uint32_t, uint32_t, int, uintptr_t *))OSOS_MENU_LIST_QUERY)(
        model, kind, property, index, out);
}

static int rows_original_move(void *view, int delta)
{
    return ((int (*)(void *, int))OSOS_MENU_VIEW_MOVE)(view, delta);
}

static int rows_original_group_move(void *view, int delta)
{
    return ((int (*)(void *, int))OSOS_MENU_VIEW_GROUP_MOVE)(view, delta);
}

static void rows_original_invalidate(void *view, int index)
{
    ((void (*)(void *, int))OSOS_MENU_VIEW_INVALIDATE_ROW)(view, index);
}

#endif

static int view_count(void *view)
{
    return ((const int *)view)[OSOS_MENU_VIEW_COUNT / 4];
}

static int view_first(void *view)
{
    return ((const int *)view)[OSOS_MENU_VIEW_FIRST / 4];
}

/* 1 when the list showing `table` belongs to a screen with row flags. */
static int owned(uint32_t table)
{
    return table && rows_flags(table, UINT32_MAX) >= 0;
}

/* The flags of visible row `index` of an owned list; 0 past its rows. */
static int flags_at(uint32_t table, int index)
{
    int flags = index < 0 ? 0 : rows_flags(table, (uint32_t)index);
    return flags < 0 ? 0 : flags;
}

static int focusable(uint32_t table, int index)
{
    return !(flags_at(table, index) & UNFOCUSABLE);
}

PATCH_ARM int cfw_menu_rows_query(void *model, uint32_t kind, uint32_t property,
                                  int index, uintptr_t *out)
{
    static const uint32_t gray = 0xff808080; /* bytes R, G, B, alpha */
    static const char none[] = "";
    uintptr_t item = 0;
    int disclosure = kind == KIND_STRING &&
                     (property == DISCLOSURE_NORMAL || property == DISCLOSURE_SELECTED);
    if ((kind == KIND_COLOR || disclosure) && out) {
        uint32_t table = rows_model_table(model);
        if (owned(table) && rows_original_query(model, KIND_ITEM, 0, index, &item)) {
            int flags = flags_at(table, index);
            if (flags & UNFOCUSABLE) {
                /* The arrow has separate normal and selected Str slots. */
                *out = disclosure ? (uintptr_t)none : (uintptr_t)&gray;
                return 1;
            }
        }
    }
    return rows_original_query(model, kind, property, index, out);
}

/* The wheel on a list with flags, before Apple's clicker admission: 0 for any
 * other list; otherwise *moved says whether the highlight really moved. Apple's
 * wheel callers pass the direction; looking at the rows in Select would be too
 * late, as a parent method may already have decided to click for that row. */
static int move_rows(void *view, int delta, int *moved)
{
    uint32_t table = rows_view_table(view), steps;
    const int first = view_first(view), count = view_count(view);
    int current, chosen, candidate, direction = delta > 0 ? 1 : -1;
    if (!owned(table))
        return 0;
    *moved = 0;
    if (first < 0 || first >= count || count > CFW_ROWS_MAX || !delta ||
        !rows_ordinary_row(view))
        return 1;
    current = rows_selection(view);
    chosen = current >= first && current < count ? current
             : direction > 0                     ? first - 1
                                                 : count;
    /* Unsigned negation covers INT_MIN; the work stays bounded by the rows. */
    steps = delta > 0 ? (uint32_t)delta : 0u - (uint32_t)delta;
    if (steps > CFW_ROWS_MAX)
        steps = CFW_ROWS_MAX;
    while (steps--) {
        for (candidate = chosen + direction; candidate >= first && candidate < count;
             candidate += direction)
            if (focusable(table, candidate))
                break;
        if (candidate < first || candidate >= count)
            break;
        chosen = candidate;
    }
    if (chosen >= first && chosen < count && chosen != current) {
        rows_show_selection(view, chosen);
        *moved = rows_selection(view) != current;
    }
    /* A page with nothing to focus keeps its cursor, with no move and no
     * click; so does an edge. */
    return 1;
}

PATCH_ARM int cfw_menu_rows_move(void *view, int delta)
{
    int moved;
    return move_rows(view, delta, &moved) ? moved : rows_original_move(view, delta);
}

PATCH_ARM int cfw_menu_rows_group_move(void *view, int delta)
{
    int moved;
    return move_rows(view, delta, &moved) ? moved
                                          : rows_original_group_move(view, delta);
}

PATCH_ARM void cfw_menu_rows_select(void *view, int index, int notify)
{
    uint32_t table = rows_view_table(view);
    int count = view_count(view), requested = index, step, candidate, chosen = -1;
    if (!owned(table)) {
        rows_original_select(view, requested, notify);
        return;
    }
    if (count >= 0 && count <= CFW_ROWS_MAX && index >= count)
        index = count - 1; /* Apple's upper clamp */
    if (index < 0 || focusable(table, index)) {
        rows_original_select(view, requested, notify);
        return;
    }
    if (count < 0 || count > CFW_ROWS_MAX)
        return;
    step = index >= rows_selection(view) ? 1 : -1;
    for (candidate = index + step; candidate >= 0 && candidate < count;
         candidate += step)
        if (focusable(table, candidate)) {
            chosen = candidate;
            break;
        }
    if (chosen < 0)
        for (candidate = index - step; candidate >= 0 && candidate < count;
             candidate -= step)
            if (focusable(table, candidate)) {
                chosen = candidate;
                break;
            }
    /* A page with nothing to focus still needs a valid cursor: an index of -1
     * gives empty row text and zero height while the list sizes itself. It
     * keeps an internal row; drawing hides its highlight. */
    rows_original_select(view, chosen < 0 ? index : chosen, notify);
}

PATCH_ARM void cfw_menu_rows_draw(void *view, uint32_t argument, void *clip,
                                  uint32_t row, void *rect, int selected, int alternate)
{
    /* A grayed row never shows a highlight: a page with nothing to focus
     * keeps its cursor on one. */
    uint32_t table = rows_view_table(view);
    if (owned(table) && !focusable(table, (int)row))
        selected = 0;
    rows_original_draw(view, argument, clip, row, rect, selected, alternate);
}

PATCH_ARM void cfw_menu_rows_invalidate(void *view, int index)
{
    uint32_t table = rows_view_table(view);
    if (!owned(table)) {
        rows_original_invalidate(view, index);
        return;
    }
    /* Setting the bounds up can invalidate a row while the row template has
     * zero height, also from within a native callback; Apple's per-row damage
     * divides by that height. Damage to the whole view needs no row geometry
     * and lets Apple finish before the next paint. */
    const int *row = rows_ordinary_row(view);
    if (index >= view_first(view) && index < view_count(view) && row &&
        row[OSOS_VIEW_BOTTOM / 4] <= row[OSOS_VIEW_TOP / 4]) {
        rows_damage_all(view);
        return;
    }
    rows_original_invalidate(view, index);
}
