/* SPDX-License-Identifier: GPL-3.0-only */
/* Row flags on Apple's lists: grayed rows, two-row entries and compact
 * value-and-chevron rows, for the RVX list screens whose extension registered
 * flags through the fork-private library ipodbt-ui (rvx/rows.c). Every other
 * list, and every list while the runtime is down, takes Apple's code: each hook
 * first asks the runtime whether the list's ITEM table is one with flags.
 * Ported from iPodBT's custom firmware (cfw/bt_ui_native.c), where the same
 * hooks served its Bluetooth menus. */
#include <limits.h>
#include "menu_rows.h"
#include "native/menu_view.h"

enum {
    KIND_ITEM = 0x4c69746d,   /* Litm: visible index -> ITEM id */
    KIND_COLOR = 0x436f6c72,  /* Colr */
    KIND_STRING = 0x53747220, /* Str  */
    DISCLOSURE_NORMAL = 0x8027,
    DISCLOSURE_SELECTED = 0x8028,
    /* Private view-property identities of types 32 and 33, outside Apple's
     * 0x801c..0x8029 text and image properties. */
    TYPE_COMPACT = 0x0cfe0020,
    TYPE_SUBTITLE = 0x0cfe0021,
    UNFOCUSABLE = CFW_ROW_GRAYED | CFW_ROW_SUBTITLE,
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
int rows_original_move_up(void *view, int rows);
int rows_original_move_down(void *view, int rows);
void rows_original_invalidate(void *view, int index);
void *rows_original_provider(void *storage, int arrow, int width);
void **rows_provider_slots(void);
const uint32_t *rows_small_font(void);
void *rows_paint_root(void *view, int alternate);
void *rows_parent(void *view);
void rows_update_row(void *view, int alternate);
void rows_pair_gradient(void *view, int half);
void rows_keep_pair_visible(void *view, int index);
void rows_original_view_draw(void *view, void *argument, const int32_t *clip);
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
/* Up and Down from MenuView's key handler (a remote's arrows) go to MoveUp and
 * MoveDown, not to Move. Apple's MoveUp hands Select the next row whatever it
 * is, after clearing the old one, so Select cannot tell the direction: the
 * final row is chosen here too. */
PATCH_POINTER(OSOS_MENU_VIEW_0_MOVE_UP_SLOT, OSOS_MENU_VIEW_MOVE_UP,
              cfw_menu_rows_move_up);
PATCH_POINTER(OSOS_MENU_VIEW_1_MOVE_UP_SLOT, OSOS_MENU_VIEW_MOVE_UP,
              cfw_menu_rows_move_up);
PATCH_POINTER(OSOS_MENU_VIEW_2_MOVE_UP_SLOT, OSOS_MENU_VIEW_MOVE_UP,
              cfw_menu_rows_move_up);
PATCH_POINTER(OSOS_MENU_VIEW_3_MOVE_UP_SLOT, OSOS_MENU_VIEW_MOVE_UP,
              cfw_menu_rows_move_up);
PATCH_POINTER(OSOS_MENU_VIEW_0_MOVE_DOWN_SLOT, OSOS_MENU_VIEW_MOVE_DOWN,
              cfw_menu_rows_move_down);
PATCH_POINTER(OSOS_MENU_VIEW_1_MOVE_DOWN_SLOT, OSOS_MENU_VIEW_MOVE_DOWN,
              cfw_menu_rows_move_down);
PATCH_POINTER(OSOS_MENU_VIEW_2_MOVE_DOWN_SLOT, OSOS_MENU_VIEW_MOVE_DOWN,
              cfw_menu_rows_move_down);
PATCH_POINTER(OSOS_MENU_VIEW_3_MOVE_DOWN_SLOT, OSOS_MENU_VIEW_MOVE_DOWN,
              cfw_menu_rows_move_down);
PATCH_POINTER(OSOS_MENU_LIST_QUERY_SLOT, OSOS_MENU_LIST_QUERY, cfw_menu_rows_query);
/* Before any row is built; slots 32 and 33 are free in this firmware. */
PATCH_CALL(OSOS_MENU_PROVIDER_CONSTRUCTOR_CALL, OSOS_MENU_PROVIDER_CONSTRUCTOR,
           cfw_menu_rows_provider);
/* Paint only: no list or template rectangle is ever resized. */
PATCH_JUMP(OSOS_VIEW_DRAW_ENTRY, OSOS_VIEW_DRAW_WORD_0, OSOS_VIEW_DRAW_WORD_1,
           cfw_menu_rows_view_draw);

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

static int rows_original_move_up(void *view, int rows)
{
    return ((int (*)(void *, int))OSOS_MENU_VIEW_MOVE_UP)(view, rows);
}

static int rows_original_move_down(void *view, int rows)
{
    return ((int (*)(void *, int))OSOS_MENU_VIEW_MOVE_DOWN)(view, rows);
}

static void rows_original_invalidate(void *view, int index)
{
    ((void (*)(void *, int))OSOS_MENU_VIEW_INVALIDATE_ROW)(view, index);
}

static void *rows_original_provider(void *storage, int arrow, int width)
{
    return ((void *(*)(void *, int, int))OSOS_MENU_PROVIDER_CONSTRUCTOR)(storage, arrow,
                                                                         width);
}

static void **rows_provider_slots(void)
{
    return (void **)OSOS_MENU_PROVIDER_SLOTS;
}

static const uint32_t *rows_small_font(void)
{
    return *(const uint32_t *const *)OSOS_MENU_SMALL_FONT_LITERAL;
}

static void *rows_paint_root(void *view, int alternate)
{
    return (
        (void **)view)[(alternate ? OSOS_MENU_VIEW_ALT_ROW : OSOS_MENU_VIEW_ROW) / 4];
}

static void *rows_parent(void *view)
{
    return ((void **)view)[OSOS_VIEW_PARENT / 4];
}

static void rows_update_row(void *view, int alternate)
{
    void *root = rows_paint_root(view, alternate);
    ((void (*)(void *))(*(uintptr_t **)root)[OSOS_VIEW_UPDATE_SLOT / 4])(root);
}

/* This view's half of one 48-pixel selection gradient, drawn with Apple's
 * graphics context and clip. The 24-pixel bounds and layout flags stay as
 * they are; the colours follow the stock blue selection's ends. */
static void rows_pair_gradient(void *view, int half)
{
    uint32_t context[17];
    int32_t bounds[4], line[4];
    osos_graphics_construct(context);
    osos_view_bind_graphics(view, context);
    osos_view_local_rect(view, bounds);
    for (int y = 0; y < 24; ++y) {
        int position = half * 24 + y, r, g, b;
        if (position == 0) {
            r = 150;
            g = 197;
            b = 218;
        } else if (position == 47) {
            r = 0;
            g = 67;
            b = 134;
        } else {
            r = 9 - 9 * (position - 1) / 45;
            g = 164 - 65 * (position - 1) / 45;
            b = 225 - 14 * (position - 1) / 45;
        }
        unsigned char color[4] = {(unsigned char)r, (unsigned char)g, (unsigned char)b,
                                  0xff};
        line[0] = bounds[0] + y;
        line[1] = bounds[1];
        line[2] = line[0] + 1;
        line[3] = bounds[3];
        osos_graphics_set_color(context, color);
        ((void (*)(void *, const int32_t *))OSOS_GRAPHICS_FILL_RECT)(context, line);
    }
    ((void (*)(void *))OSOS_GRAPHICS_DESTROY)(context);
}

/* Scrolls the pair's subtitle into view with MenuView's own row scroll, after
 * Apple's scroll to the highlighted first row: both rows are then shown. The
 * scroll aligns to whole rows in the parent's space, as for any row. */
static void rows_keep_pair_visible(void *view, int index)
{
    ((void (*)(void *, int))(
        *(uintptr_t **)view)[OSOS_MENU_VIEW_SCROLL_TO_ROW_SLOT / 4])(view, index + 1);
}

void rows_original_view_draw(void *view, void *argument, const int32_t *clip);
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

/* 0 for the first row of a two-row entry, 1 for its subtitle, -1 for any
 * other row. The runtime only flags a subtitle under a row of its own list. */
static int pair_half(uint32_t table, int index, int count)
{
    if (index < 0 || index >= count || count > CFW_ROWS_MAX)
        return -1;
    if (flags_at(table, index) & CFW_ROW_SUBTITLE)
        return index > 0 && !(flags_at(table, index - 1) & CFW_ROW_SUBTITLE) ? 1 : -1;
    return index + 1 < count && (flags_at(table, index + 1) & CFW_ROW_SUBTITLE) ? 0
                                                                                : -1;
}

/* Set during one synchronous row draw of a two-row entry, never kept past it;
 * the saved previous scope covers nested native painting. */
static struct {
    void *root;
    int half, selected;
} pair_paint;

static uint32_t pair_font[4];
/* Points into type 33's provider, which lasts for the boot, never into a list. */
static uint32_t *pair_font_slot;

PATCH_ARM void cfw_menu_rows_view_draw(void *view, void *argument, const int32_t *clip)
{
    const int *words = view;
    if (pair_paint.root && pair_paint.selected && words &&
        words[OSOS_VIEW_BOTTOM / 4] - words[OSOS_VIEW_TOP / 4] == 24 &&
        words[OSOS_VIEW_RIGHT / 4] > words[OSOS_VIEW_LEFT / 4] &&
        words[OSOS_VIEW_RIGHT / 4] - words[OSOS_VIEW_LEFT / 4] ==
            ((const int *)pair_paint.root)[OSOS_VIEW_RIGHT / 4] -
                ((const int *)pair_paint.root)[OSOS_VIEW_LEFT / 4]) {
        /* Only a full-width 24-pixel view of the row being drawn. */
        void *ancestor = view;
        for (unsigned depth = 0; ancestor && depth < 6;
             ++depth, ancestor = rows_parent(ancestor))
            if (ancestor == pair_paint.root) {
                rows_pair_gradient(view, pair_paint.half);
                return;
            }
    }
    rows_original_view_draw(view, argument, clip);
}

PATCH_ARM void *cfw_menu_rows_provider(void *storage, int arrow, int width)
{
    /* Each built on its own: a copy of a live provider would share its cached
     * SORC reference and embedded object. Static storage lasts for the boot,
     * as the registry does; it never holds a list or a view. */
    static uint32_t compact[OSOS_MENU_PROVIDER_BYTES / 4],
        subtitle[OSOS_MENU_PROVIDER_BYTES / 4];
    void *original = rows_original_provider(storage, arrow, width);
    void **slots = rows_provider_slots();
    const uint32_t *submenu = slots[OSOS_MENU_PROVIDER_SUBMENU];
    rows_original_provider(compact, 1, 0);
    ((uint8_t *)compact)[OSOS_MENU_PROVIDER_SLOT_BYTE] = 32;
    compact[OSOS_MENU_PROVIDER_TYPE / 4] = TYPE_COMPACT;
    /* Type 12's factory already builds the arrow with bit 0 set; its query
     * provider takes type 5's normal and selected glyph descriptors. Title,
     * value and the 24-pixel geometry stay type 12's. */
    for (unsigned i = OSOS_MENU_PROVIDER_DISCLOSURES / 4;
         i < OSOS_MENU_PROVIDER_DISCLOSURES_END / 4; ++i)
        compact[i] = submenu[i];
    slots[32] = compact;
    /* A 24-pixel subtitle row in the smaller font of stock types 6 and 7. The
     * live descriptor is read at construction, so this may precede the theme;
     * drawing substitutes a copy with its own colour. */
    rows_original_provider(subtitle, 0, 0);
    ((uint8_t *)subtitle)[OSOS_MENU_PROVIDER_SLOT_BYTE] = 33;
    subtitle[OSOS_MENU_PROVIDER_TYPE / 4] = TYPE_SUBTITLE;
    pair_font_slot = &subtitle[OSOS_MENU_PROVIDER_FONT / 4];
    *pair_font_slot = (uint32_t)(uintptr_t)rows_small_font();
    slots[33] = subtitle;
    return original;
}

PATCH_ARM int cfw_menu_rows_query(void *model, uint32_t kind, uint32_t property,
                                  int index, uintptr_t *out)
{
    static const uint32_t gray = 0xff808080; /* bytes R, G, B, alpha */
    static const uint32_t white = 0xffffffff;
    static const char none[] = "";
    uintptr_t item = 0;
    int disclosure = kind == KIND_STRING &&
                     (property == DISCLOSURE_NORMAL || property == DISCLOSURE_SELECTED);
    if ((kind == KIND_COLOR || disclosure) && out) {
        uint32_t table = rows_model_table(model);
        if (owned(table) && rows_original_query(model, KIND_ITEM, 0, index, &item)) {
            int flags = flags_at(table, index);
            if (flags & UNFOCUSABLE) {
                /* A subtitle under its highlighted first row is white. */
                if (kind == KIND_COLOR && pair_paint.root && pair_paint.selected &&
                    (flags & CFW_ROW_SUBTITLE)) {
                    *out = (uintptr_t)&white;
                    return 1;
                }
                /* The arrow has separate normal and selected Str slots. */
                *out = disclosure ? (uintptr_t)none : (uintptr_t)&gray;
                return 1;
            }
        }
    }
    return rows_original_query(model, kind, property, index, out);
}

/* The wheel, and the Up and Down keys, on a list with flags, before Apple's
 * clicker admission: 0 for any other list; otherwise *moved says whether the
 * highlight really moved. Apple's callers pass the direction; looking at the
 * rows in Select would be too late, as a parent method may already have
 * decided to click for that row, and Apple's scroll to the selection clears
 * the old row before it calls Select. */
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
        if (pair_half(table, chosen, count) == 0)
            rows_keep_pair_visible(view, chosen);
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

/* MoveUp and MoveDown by `rows`, as Move's halves: the remote's Up and Down
 * cross grayed rows and subtitles as the wheel does and stop at the ends. */
PATCH_ARM int cfw_menu_rows_move_up(void *view, int rows)
{
    int moved;
    return move_rows(view, rows == INT_MIN ? INT_MAX : -rows, &moved)
               ? moved
               : rows_original_move_up(view, rows);
}

PATCH_ARM int cfw_menu_rows_move_down(void *view, int rows)
{
    int moved;
    return move_rows(view, rows, &moved) ? moved : rows_original_move_down(view, rows);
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
    uint32_t table = rows_view_table(view);
    if (!owned(table)) {
        rows_original_draw(view, argument, clip, row, rect, selected, alternate);
        return;
    }
    int half = pair_half(table, (int)row, view_count(view));
    if (half < 0) {
        if (!focusable(table, (int)row))
            selected = 0;
        rows_original_draw(view, argument, clip, row, rect, selected, alternate);
        return;
    }
    void *previous_root = pair_paint.root;
    int previous_half = pair_paint.half, previous_selected = pair_paint.selected;
    uint32_t previous_font = pair_font_slot ? *pair_font_slot : 0, saved_font[4];
    int nested = previous_font == (uint32_t)(uintptr_t)pair_font;
    if (nested)
        for (unsigned i = 0; i < 4; ++i)
            saved_font[i] = pair_font[i];
    if (half == 1) {
        /* The subtitle shows its first row's highlight. */
        uint32_t flags = ((const uint32_t *)view)[OSOS_VIEW_FLAGS / 4];
        selected = rows_selection(view) == (int)row - 1 && (flags & 1) &&
                   !(flags & 0x1000000) && focusable(table, (int)row - 1);
    } else if (!focusable(table, (int)row))
        selected = 0;
    pair_paint.root = rows_paint_root(view, alternate);
    pair_paint.half = half;
    pair_paint.selected = selected;
    if (half == 1) {
        /* A fresh copy of the theme's descriptor at each draw, so a later
         * theme change leaves no stale font; only the copy's colour changes. */
        for (unsigned i = 0; i < 4; ++i)
            pair_font[i] = rows_small_font()[i];
        pair_font[2] = selected ? 0xffffffff : 0xff808080;
        if (pair_font_slot)
            *pair_font_slot = (uint32_t)(uintptr_t)pair_font;
        rows_update_row(view, alternate);
    }
    rows_original_draw(view, argument, clip, row, rect, selected, alternate);
    if (pair_font_slot)
        *pair_font_slot = previous_font;
    if (nested)
        for (unsigned i = 0; i < 4; ++i)
            pair_font[i] = saved_font[i];
    pair_paint.root = previous_root;
    pair_paint.half = previous_half;
    pair_paint.selected = previous_selected;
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
    /* A focus change damages the focused row; the subtitle is a second row,
     * so both halves lose or gain the highlight. */
    int half = pair_half(table, index, view_count(view));
    if (half >= 0)
        rows_original_invalidate(view, index + (half ? -1 : 1));
}
