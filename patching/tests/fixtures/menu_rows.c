/* SPDX-License-Identifier: GPL-3.0-only */
/* Row flags on Apple's lists (payload/menu_rows.c): the wheel, the Up and Down
 * keys, Select, drawing,
 * the model's colour and arrow answers, damage, two-row entries and the
 * private row types, against a host model of MenuView and MenuList. Ported
 * from iPodBT's custom firmware regressions (cfw/tests/test_ui_native.c). */
#include <assert.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define CFW_MENU_ROWS_HOST
#include "../../../payload/menu_rows.c"

enum { OWNED = 0x71000003, FOREIGN = 0x41, ROWS = 16 };

/* A MenuView and its MenuList in one, with Apple's offsets where the hooks
 * read the view directly. */
struct list {
    uint32_t reserved0[0x48 / 4];
    uint32_t flags;
    uint32_t reserved1[(0x100 - 0x4c) / 4];
    int first, count;
    int selected, data_cursor;
    uint32_t table;
    int *row;
};

_Static_assert(offsetof(struct list, flags) == OSOS_VIEW_FLAGS, "drawing flags");
_Static_assert(offsetof(struct list, first) == OSOS_MENU_VIEW_FIRST, "first row");
_Static_assert(offsetof(struct list, count) == OSOS_MENU_VIEW_COUNT, "row count");

/* The flags the runtime answers for the owned table, by visible row. */
static uint8_t row_flags[ROWS];
static int runtime_down;
static unsigned flag_queries;

int rows_flags(uint32_t table, uint32_t position)
{
    ++flag_queries;
    if (runtime_down || table != OWNED)
        return -1;
    return position < ROWS ? row_flags[position] : 0;
}

uint32_t rows_view_table(void *view)
{
    return ((struct list *)view)->table;
}

uint32_t rows_model_table(void *model)
{
    return ((struct list *)model)->table;
}

static unsigned select_calls, show_calls, move_calls, group_moves, clicks;
static unsigned draw_calls, invalidations, damage_all, scrolls;
static int last_delta, drawn_selected, scrolled_to;

int rows_selection(void *view)
{
    return ((struct list *)view)->selected;
}

void rows_original_select(void *view, int index, int notify)
{
    assert(notify == 7);
    ++select_calls;
    ((struct list *)view)->selected = index;
}

/* Apple's scroll to the selection (0827d1c4) clears the old row before it calls
 * Select, and writes the index it is given into its own cursors after it: it
 * must be the final row, never a skipped one. */
void rows_show_selection(void *view, int index)
{
    ++show_calls;
    ((struct list *)view)->selected = 0;
    cfw_menu_rows_select(view, index, 7);
    ((struct list *)view)->data_cursor = index;
}

const int *rows_ordinary_row(void *view)
{
    return ((struct list *)view)->row;
}

void rows_damage_all(void *view)
{
    assert(view);
    ++damage_all;
}

int rows_original_move(void *view, int delta)
{
    assert(view);
    ++move_calls;
    last_delta = delta;
    return 31;
}

int rows_original_group_move(void *view, int delta)
{
    assert(view);
    ++group_moves;
    last_delta = delta;
    return 41;
}

static unsigned original_ups, original_downs;

int rows_original_move_up(void *view, int rows)
{
    assert(view);
    ++original_ups;
    last_delta = rows;
    return 51;
}

int rows_original_move_down(void *view, int rows)
{
    assert(view);
    ++original_downs;
    last_delta = rows;
    return 61;
}

void rows_original_invalidate(void *view, int index)
{
    struct list *l = view;
    ++invalidations;
    /* Apple's per-row damage divides by the row height: an owned row of zero
     * height must never reach it. */
    if (l->table == OWNED && !runtime_down && l->row && index >= l->first &&
        index < l->count)
        assert(l->row[OSOS_VIEW_BOTTOM / 4] > l->row[OSOS_VIEW_TOP / 4]);
}

/* The wheel as Apple's callers use it: a click only for a reported move. */
static int wheel(void *view, int delta, int accelerated)
{
    int moved = accelerated ? cfw_menu_rows_group_move(view, delta)
                            : cfw_menu_rows_move(view, delta);
    if (moved)
        ++clicks;
    return moved;
}

void rows_keep_pair_visible(void *view, int index)
{
    assert(view);
    ++scrolls;
    scrolled_to = index;
}

/* Two-row entries: the row being drawn, its paint root and the background. */
static int pair_root[0x90 / 4];
static const uint32_t small_font[] = {0x1234, 11, 0xff808080, 0};
static unsigned gradients, backgrounds, row_updates;
static int gradient_half;
static uint32_t drawn_color;

const uint32_t *rows_small_font(void)
{
    return small_font;
}

void *rows_paint_root(void *view, int alternate)
{
    assert(view);
    (void)alternate;
    return pair_root;
}

void *rows_parent(void *view)
{
    (void)view;
    return NULL;
}

void rows_update_row(void *view, int alternate)
{
    assert(view);
    (void)alternate;
    ++row_updates;
}

void rows_pair_gradient(void *view, int half)
{
    assert(view == pair_root);
    ++gradients;
    gradient_half = half;
}

void rows_original_view_draw(void *view, void *argument, const int32_t *clip)
{
    assert(view && argument == (void *)21 && clip == (const int32_t *)22);
    ++backgrounds;
}

static uint32_t queried_kind;

int rows_original_query(void *model, uint32_t kind, uint32_t property, int index,
                        uintptr_t *out)
{
    struct list *l = model;
    (void)property;
    queried_kind = kind;
    if (index < 0 || index >= l->count)
        return 0;
    *out = kind == KIND_ITEM ? (uintptr_t)(1000 + index) : (uintptr_t)0x12345678;
    return 1;
}

/* Apple's row draw paints the row's background, then its title with the
 * colour the model answers. */
void rows_original_draw(void *view, uint32_t argument, void *clip, uint32_t row,
                        void *rect, int selected, int alternate)
{
    assert(view && argument == 12 && clip == (void *)13 && rect == (void *)14 &&
           alternate == 15);
    ++draw_calls;
    drawn_selected = selected;
    cfw_menu_rows_view_draw(pair_root, (void *)21, (const int32_t *)22);
    uintptr_t color = 0;
    drawn_color = cfw_menu_rows_query(view, KIND_COLOR, 0x801d, (int)row, &color) &&
                          color != 0x12345678
                      ? *(const uint32_t *)color
                      : 0;
}

static void draw(struct list *l, int row, int selected)
{
    cfw_menu_rows_draw(l, 12, (void *)13, (uint32_t)row, (void *)14, selected, 15);
}

/* The registry MenuList fills, and the type-12 constructor. */
static uint32_t stock_submenu[0x184 / 4], stock_compact[0x184 / 4];
static void *provider_slots[34];
static unsigned constructions;

void **rows_provider_slots(void)
{
    return provider_slots;
}

void *rows_original_provider(void *storage, int arrow, int width)
{
    uint32_t *p = storage;
    ++constructions;
    assert(width == 0 && (arrow == 0 || arrow == 1));
    p[0] = 0x089a0340;
    p[1] = (uint32_t)arrow;
    p[2] = 24;
    ((uint8_t *)p)[0xb4] = 12;
    p[0xb8 / 4] = 0x800b;
    p[0x178 / 4] = p[0x17c / 4] = 0; /* its own empty source cache */
    return storage;
}

static void set_flags(const uint8_t *flags, unsigned count)
{
    memset(row_flags, 0, sizeof row_flags);
    memcpy(row_flags, flags, count);
}

enum { G = CFW_ROW_GRAYED, S = CFW_ROW_SUBTITLE, M = CFW_ROW_SUBMENU };

static void test_providers(void)
{
    provider_slots[5] = stock_submenu;
    for (unsigned i = 0x90 / 4; i < 0xa8 / 4; ++i)
        stock_submenu[i] = 0x12340000 + i;
    stock_submenu[0x178 / 4] = 123;
    stock_submenu[0x17c / 4] = 456;
    assert(cfw_menu_rows_provider(stock_compact, 0, 0) == stock_compact);
    const uint32_t *compact = provider_slots[32], *subtitle = provider_slots[33];
    assert(constructions == 3 && compact && subtitle && compact != subtitle);
    assert(compact != stock_compact && compact != stock_submenu);
    /* Type 32: type 12 built with its arrow, type 5's glyphs, 24 pixels. */
    assert(compact[1] == 1 && compact[2] == 24 &&
           ((const uint8_t *)compact)[0xb4] == 32);
    assert(compact[0xb8 / 4] == TYPE_COMPACT && !compact[0x178 / 4] &&
           !compact[0x17c / 4]);
    assert(compact[0xb8 / 4] < 0x8000 || compact[0xb8 / 4] > 0x8029);
    for (unsigned i = 0x90 / 4; i < 0xa8 / 4; ++i)
        assert(compact[i] == stock_submenu[i]);
    /* Type 33: no arrow, the smaller font, its own cache. */
    assert(subtitle[1] == 0 && subtitle[2] == 24 &&
           ((const uint8_t *)subtitle)[0xb4] == 33);
    assert(subtitle[0xb8 / 4] == TYPE_SUBTITLE && !subtitle[0x178 / 4]);
    assert(subtitle[0x20 / 4] == (uint32_t)(uintptr_t)small_font);
    /* Apple's providers stay as they were. */
    assert(stock_compact[1] == 0 && ((const uint8_t *)stock_compact)[0xb4] == 12);
    assert(provider_slots[5] == stock_submenu && stock_submenu[0x178 / 4] == 123);
}

static void test_select_and_draw(void)
{
    struct list l = {.count = 5, .table = OWNED};
    set_flags((const uint8_t[]){0, G, G, 0, G}, 5);
    cfw_menu_rows_select(&l, 1, 7);
    assert(l.selected == 3); /* skips forwards */
    cfw_menu_rows_select(&l, 2, 7);
    assert(l.selected == 0); /* and backwards */
    l.selected = 3;
    cfw_menu_rows_select(&l, 4, 7);
    assert(l.selected == 3); /* a grayed last row: back to the last focusable */
    cfw_menu_rows_select(&l, 99, 7);
    assert(l.selected == 3); /* Apple's upper clamp lands on the grayed last row */
    cfw_menu_rows_select(&l, -1, 7);
    assert(l.selected == -1); /* clearing passes through */
    /* Nothing to focus: a valid internal cursor, drawn without a highlight. */
    set_flags((const uint8_t[]){G, G, G, G, G}, 5);
    cfw_menu_rows_select(&l, 1, 7);
    assert(l.selected == 1);
    draw(&l, 1, 1);
    assert(!drawn_selected && drawn_color == 0xff808080);
    set_flags((const uint8_t[]){0, G}, 2);
    draw(&l, 0, 1);
    assert(drawn_selected && !drawn_color); /* Apple's colour */
    /* A subtitle is never focused either. */
    set_flags((const uint8_t[]){0, S, 0}, 3);
    l.count = 3;
    l.selected = 0;
    cfw_menu_rows_select(&l, 1, 7);
    assert(l.selected == 2);
}

static void test_query(void)
{
    struct list l = {.count = 3, .table = OWNED};
    uintptr_t out = 0;
    set_flags((const uint8_t[]){G, 0, G | M}, 3);
    assert(cfw_menu_rows_query(&l, KIND_COLOR, 0x801d, 0, &out) == 1);
    assert(*(const uint32_t *)out == 0xff808080); /* gray, opaque */
    assert(cfw_menu_rows_query(&l, KIND_COLOR, 0x801d, 1, &out) == 1 &&
           out == 0x12345678);
    assert(queried_kind == KIND_COLOR);
    /* A grayed submenu row has no arrow, in either glyph slot. */
    for (uint32_t slot = DISCLOSURE_NORMAL; slot <= DISCLOSURE_SELECTED; ++slot) {
        assert(cfw_menu_rows_query(&l, KIND_STRING, slot, 2, &out) == 1 &&
               !*(const char *)out);
        assert(cfw_menu_rows_query(&l, KIND_STRING, slot, 1, &out) == 1 &&
               out == 0x12345678);
    }
    row_flags[2] = M; /* the arrow is back once the row is not grayed */
    assert(cfw_menu_rows_query(&l, KIND_STRING, DISCLOSURE_NORMAL, 2, &out) == 1 &&
           out == 0x12345678);
    /* Other strings and kinds are Apple's; so is a row that does not exist. */
    assert(cfw_menu_rows_query(&l, KIND_STRING, 0x801d, 0, &out) == 1 &&
           out == 0x12345678);
    assert(cfw_menu_rows_query(&l, KIND_ITEM, 0, 0, &out) == 1 && out == 1000);
    assert(!cfw_menu_rows_query(&l, KIND_COLOR, 0x801d, 3, &out));
}

static void test_wheel(void)
{
    int frame[0x90 / 4] = {0};
    struct list v = {
        .count = 5, .table = OWNED, .row = frame, .selected = 4, .data_cursor = 4};
    unsigned before = clicks, shown = show_calls;
    /* Search, a status and an information row, then devices. */
    set_flags((const uint8_t[]){0, G, G, 0, 0}, 5);
    for (unsigned i = 0; i < 3; ++i) {
        /* A slow detent crosses both grayed rows in one move and leaves every
         * cursor on the row it reached; the ends report no move. */
        assert(wheel(&v, -1, 0) && v.selected == 3 && v.data_cursor == 3);
        assert(wheel(&v, -1, 0) && v.selected == 0 && v.data_cursor == 0);
        assert(!wheel(&v, -1, 0) && v.selected == 0);
        assert(wheel(&v, 1, 0) && v.selected == 3 && v.data_cursor == 3);
        assert(wheel(&v, 1, 0) && v.selected == 4 && v.data_cursor == 4);
        assert(!wheel(&v, 1, 0) && v.selected == 4);
    }
    assert(clicks == before + 12 && show_calls == shown + 12);
    assert(wheel(&v, -2, 1) && v.selected == 0 && v.data_cursor == 0);
    assert(wheel(&v, 2, 1) && v.selected == 4 && v.data_cursor == 4);
    assert(wheel(&v, INT32_MIN, 1) && v.selected == 0);
    assert(wheel(&v, INT32_MAX, 0) && v.selected == 4);
    assert(!wheel(&v, 0, 0) && !wheel(&v, 0, 1));
    /* Nothing to focus: no move, no click, the cursor stays. */
    v.count = 4;
    v.selected = v.data_cursor = 0;
    set_flags((const uint8_t[]){G, G, G, G}, 4);
    before = clicks;
    shown = show_calls;
    for (int mode = 0; mode < 2; ++mode)
        for (int i = 0; i < 8; ++i)
            assert(!wheel(&v, 1, mode) && !wheel(&v, -1, mode));
    v.selected = v.data_cursor = 3;
    assert(!wheel(&v, 4, 1) && !wheel(&v, -4, 1) && v.selected == 3 &&
           v.data_cursor == 3);
    assert(clicks == before && show_calls == shown);
    /* A list being built or out of bounds asks Apple for nothing. */
    v.count = 0;
    assert(!wheel(&v, 1, 0));
    v.count = CFW_ROWS_MAX + 1;
    assert(!wheel(&v, 1, 1));
    v.count = 4;
    v.first = 4;
    assert(!wheel(&v, -1, 0));
    v.first = 0;
    v.row = NULL;
    assert(!wheel(&v, 1, 1) && show_calls == shown);
    /* Unselected: the first focusable row in the direction. */
    v.row = frame;
    v.selected = -1;
    set_flags((const uint8_t[]){G, G, 0, G}, 4);
    assert(wheel(&v, 1, 0) && v.selected == 2 && v.data_cursor == 2);
    v.selected = -1;
    assert(wheel(&v, -1, 1) && v.selected == 2);
}

/* The Up and Down keys (a remote's arrows) reach MoveUp and MoveDown from
 * MenuView's key handler, not Move: they cross grayed rows and subtitles as
 * the wheel does (iPodBT #30). */
static void test_keys(void)
{
    int frame[0x90 / 4] = {0};
    /* Add Device after a search: Search Again over its status, then devices. */
    struct list v = {
        .count = 6, .table = OWNED, .row = frame, .selected = 2, .data_cursor = 2};
    unsigned ups = original_ups, downs = original_downs, before = clicks;
    unsigned scrolled = scrolls;
    set_flags((const uint8_t[]){0, S, 0, 0, 0, 0}, 6);
    assert(cfw_menu_rows_move_up(&v, 1) && v.selected == 0 && v.data_cursor == 0);
    assert(scrolls == scrolled + 1 && scrolled_to == 0); /* the whole pair shows */
    assert(!cfw_menu_rows_move_up(&v, 1) && v.selected == 0); /* the top */
    assert(cfw_menu_rows_move_down(&v, 1) && v.selected == 2 && v.data_cursor == 2);
    assert(cfw_menu_rows_move_down(&v, 3) && v.selected == 5);
    assert(!cfw_menu_rows_move_down(&v, 1) && v.selected == 5); /* the bottom */
    /* A device page after a failed job: Status, Connect, Forget This Device,
     * "Operation failed", Device Info. */
    v.count = 5;
    v.selected = v.data_cursor = 4;
    set_flags((const uint8_t[]){G, 0, 0, G, 0}, 5);
    assert(cfw_menu_rows_move_up(&v, 1) && v.selected == 2 && v.data_cursor == 2);
    assert(cfw_menu_rows_move_up(&v, 1) && v.selected == 1);
    assert(!cfw_menu_rows_move_up(&v, 1) && v.selected == 1); /* Status is no stop */
    assert(cfw_menu_rows_move_down(&v, 1) && v.selected == 2);
    assert(cfw_menu_rows_move_down(&v, 1) && v.selected == 4 && v.data_cursor == 4);
    /* Up by a negative count is down, as in Apple's MoveUp; no overflow. */
    assert(cfw_menu_rows_move_up(&v, INT_MAX) && v.selected == 1);
    assert(cfw_menu_rows_move_up(&v, INT_MIN) && v.selected == 4);
    assert(cfw_menu_rows_move_down(&v, INT_MIN) && v.selected == 1);
    assert(!cfw_menu_rows_move_down(&v, 0) && !cfw_menu_rows_move_up(&v, 0));
    /* Nothing to focus: the cursor stays. */
    set_flags((const uint8_t[]){G, G, G, G, G}, 5);
    assert(!cfw_menu_rows_move_up(&v, 1) && !cfw_menu_rows_move_down(&v, 1) &&
           v.selected == 1);
    /* Apple's own are never asked, and nothing clicks: the key handler plays
     * no click for these. */
    assert(original_ups == ups && original_downs == downs && clicks == before);
}

static void test_pairs(void)
{
    int frame[0x90 / 4] = {0};
    frame[OSOS_VIEW_BOTTOM / 4] = 24;
    /* A pair at the top: Search Again over its status, then devices. */
    struct list v = {.count = 5, .table = OWNED, .row = frame, .flags = 0x801};
    set_flags((const uint8_t[]){0, S, 0, 0, 0}, 5);
    pair_root[OSOS_VIEW_BOTTOM / 4] = 24;
    pair_root[OSOS_VIEW_RIGHT / 4] = 160; /* a narrow split-screen list too */
    unsigned dirty = invalidations, before = clicks, painted = backgrounds;
    cfw_menu_rows_invalidate(&v, 0);
    assert(invalidations == dirty + 2); /* both halves lose or gain the highlight */
    cfw_menu_rows_invalidate(&v, 1);
    assert(invalidations == dirty + 4);
    draw(&v, 0, 1);
    assert(drawn_selected && gradients == 1 && gradient_half == 0);
    draw(&v, 1, 0);
    assert(drawn_selected && gradients == 2 && gradient_half == 1 && row_updates == 1);
    /* The subtitle is white under the highlight, in the smaller font's copy. */
    assert(drawn_color == 0xffffffff && pair_font[2] == 0xffffffff);
    assert(*pair_font_slot == (uint32_t)(uintptr_t)small_font); /* restored */
    assert(pair_root[OSOS_VIEW_BOTTOM / 4] == 24);              /* never resized */
    assert(wheel(&v, 1, 0) && v.selected == 2 && clicks == before + 1);
    draw(&v, 1, 0);
    assert(!drawn_selected && drawn_color == 0xff808080 && gradients == 2);
    assert(backgrounds == painted + 1); /* unhighlighted: Apple's background */
    assert(wheel(&v, -1, 1) && v.selected == 0 && clicks == before + 2);
    assert(scrolls == 1 && scrolled_to == 0); /* the whole pair scrolls into view */
    /* A grayed first row: the pair stays, without a highlight. */
    row_flags[0] = G;
    draw(&v, 0, 1);
    assert(!drawn_selected && gradients == 2);
    draw(&v, 1, 0);
    assert(!drawn_selected && gradients == 2);
    /* Drawing scope cannot leak out of a draw. */
    cfw_menu_rows_view_draw(pair_root, (void *)21, (const int32_t *)22);
    assert(pair_paint.root == NULL && backgrounds == painted + 4);
    /* A pair at the bottom of a list that scrolls: Cancel, devices, then
     * Confirm over its warning, the last two rows. */
    struct list b = {.count = 12, .table = OWNED, .row = frame, .flags = 0x801};
    memset(row_flags, 0, sizeof row_flags);
    row_flags[3] = G;
    row_flags[11] = S;
    b.selected = 9;
    unsigned shown = scrolls, gradient_count = gradients;
    dirty = invalidations;
    cfw_menu_rows_invalidate(&b, 10);
    cfw_menu_rows_invalidate(&b, 11);
    assert(invalidations == dirty + 4);
    assert(wheel(&b, 1, 0) && b.selected == 10 && scrolls == shown + 1 &&
           scrolled_to == 10);
    assert(!wheel(&b, 1, 0) && b.selected == 10); /* the subtitle is no stop */
    draw(&b, 10, 1);
    assert(drawn_selected && gradient_half == 0);
    draw(&b, 11, 0);
    assert(drawn_selected && gradient_half == 1 && gradients == gradient_count + 2);
    assert(wheel(&b, -1, 0) && b.selected == 9);
    draw(&b, 11, 0);
    assert(!drawn_selected);
    /* Accelerated movement lands on the pair the same way. */
    assert(wheel(&b, 5, 1) && b.selected == 10 && scrolled_to == 10);
}

static void test_damage(void)
{
    int frame[0x90 / 4] = {0};
    struct list v = {.count = 3, .first = 1, .table = OWNED, .row = frame};
    set_flags((const uint8_t[]){0, 0, 0}, 3);
    unsigned calls = invalidations, whole = damage_all;
    /* A zero-height row while the bounds are set up: damage the whole view. */
    cfw_menu_rows_invalidate(&v, 1);
    assert(invalidations == calls && damage_all == whole + 1);
    frame[OSOS_VIEW_TOP / 4] = 8;
    frame[OSOS_VIEW_BOTTOM / 4] = 7;
    cfw_menu_rows_invalidate(&v, 2);
    assert(invalidations == calls && damage_all == whole + 2);
    assert(frame[OSOS_VIEW_TOP / 4] == 8 && frame[OSOS_VIEW_BOTTOM / 4] == 7);
    frame[OSOS_VIEW_BOTTOM / 4] = 32;
    cfw_menu_rows_invalidate(&v, 1);
    assert(invalidations == ++calls); /* an ordinary row: Apple's damage */
    frame[OSOS_VIEW_BOTTOM / 4] = 8;
    cfw_menu_rows_invalidate(&v, 0);
    assert(invalidations == ++calls); /* before the first row */
    cfw_menu_rows_invalidate(&v, 3);
    assert(invalidations == ++calls); /* past the last */
    v.row = NULL;
    cfw_menu_rows_invalidate(&v, 1);
    assert(invalidations == ++calls && damage_all == whole + 2);
}

/* Lists without flags, and every list while the runtime is down, take Apple's
 * methods with nothing changed. */
static void test_passthrough(void)
{
    int frame[0x90 / 4] = {0};
    for (int down = 0; down < 2; ++down) {
        struct list v = {.count = 3, .table = down ? OWNED : FOREIGN, .row = frame};
        uintptr_t out = 0;
        runtime_down = down;
        set_flags((const uint8_t[]){G, S, G}, 3);
        unsigned moves = move_calls, groups = group_moves, shown = show_calls;
        assert(cfw_menu_rows_move(&v, -3) == 31 && move_calls == moves + 1 &&
               last_delta == -3);
        assert(cfw_menu_rows_group_move(&v, 4) == 41 && group_moves == groups + 1 &&
               last_delta == 4);
        unsigned ups = original_ups, downs = original_downs;
        assert(cfw_menu_rows_move_up(&v, 2) == 51 && original_ups == ups + 1 &&
               last_delta == 2);
        assert(cfw_menu_rows_move_down(&v, 3) == 61 && original_downs == downs + 1 &&
               last_delta == 3);
        assert(show_calls == shown);
        cfw_menu_rows_select(&v, 0, 7);
        assert(v.selected == 0);
        draw(&v, 0, 1);
        assert(drawn_selected && !drawn_color);
        assert(cfw_menu_rows_query(&v, KIND_COLOR, 0x801d, 0, &out) &&
               out == 0x12345678);
        assert(cfw_menu_rows_query(&v, KIND_STRING, DISCLOSURE_NORMAL, 2, &out) &&
               out == 0x12345678);
        unsigned calls = invalidations, whole = damage_all;
        cfw_menu_rows_invalidate(&v, 0); /* zero height, still Apple's */
        assert(invalidations == calls + 1 && damage_all == whole);
    }
    runtime_down = 0;
    /* Without a table no runtime is asked at all. */
    unsigned asked = flag_queries;
    struct list none = {.count = 1};
    cfw_menu_rows_select(&none, 0, 7);
    assert(flag_queries == asked);
}

int main(void)
{
    test_providers();
    test_select_and_draw();
    test_query();
    test_wheel();
    test_pairs();
    test_keys();
    test_damage();
    test_passthrough();
    return 0;
}
