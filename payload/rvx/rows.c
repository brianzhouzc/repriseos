/* SPDX-License-Identifier: GPL-3.0-only */
/* The library ipodbt-ui (rvx-sdk/ipodbt-ui.h), private to the iPodBT fork:
 * an extension registers a callback that flags the rows of one of its list
 * screens, and the core keeps the flags of each such screen's visible rows for
 * the patches on Apple's lists (payload/menu_rows.c). The callback is asked
 * when the screen is prepared for a push, at each rv_ui_refresh, when a list
 * shows again after the flags were asked for another frame of its screen, when
 * a push of the screen fails, and when a hosted row in it is made, shown or
 * hidden; never while a list draws.
 *
 * Every frame of one screen shares its record, ids and ITEM table, so the list
 * reads the screen's top frame (rvx_owner_of). The rows a list's `available`
 * hides live in that table, so it is asked here too, at the same times, and
 * the table and the flags are both the top frame's. Apple's list keeps the
 * rows and the highlight it drew for one frame of the screen when another
 * shows. screens.c pushes a frame through here (rvx_rows_push), which marks the
 * frames it covers, and asks here when one shows again (rvx_rows_shown) and
 * where its highlight goes (rvx_rows_usable). When a hosted row comes or goes,
 * Apple's list puts its highlight on its first row: menus.c asks here where the
 * row it was on went (rvx_rows_moved). */
#include "screen.h"
#include "native_ui.h"
#include "cfw.h"
#include "rows.h"
#include "../menu_rows.h"
#include "../../rvx-sdk/ipodbt-ui.h"

_Static_assert((int)IPODBT_ROW_GRAYED == (int)CFW_ROW_GRAYED &&
                   (int)IPODBT_ROW_SUBTITLE == (int)CFW_ROW_SUBTITLE &&
                   (int)IPODBT_ROW_SUBMENU == (int)CFW_ROW_SUBMENU,
               "row flags");
_Static_assert(sizeof(struct context) == sizeof(struct rv_context) &&
                   offsetof(struct context, row) == offsetof(struct rv_context, row),
               "RVX context ABI");

enum {
    FLAGS = CFW_ROW_GRAYED | CFW_ROW_SUBTITLE | CFW_ROW_SUBMENU,
    OWN = 0x80,   /* a row of the screen's own list, not a guest's or Apple's */
    COMPACT = 32, /* the row types menu_rows.c registers */
    SUBTITLE_ROW = 33,
    STOCK_ROW_TYPES = 24,        /* Apple's default row types, 2 to 24 */
    ROW_TYPES_KIND = 0x45454545, /* EEEE, a list view's row types */
};

struct rows {
    struct rows *next;
    Pkg *owner;
    u32 (*flags)(const struct context *, u32);
    /* The screen's record once it was prepared; it stays for the boot. */
    const struct core_screen *screen;
    u32 count;      /* visible rows in `cached` */
    uint8_t active; /* 0 for a list longer than CFW_ROWS_MAX: Apple's code */
    uint8_t cached[CFW_ROWS_MAX];
    char name[32];
};

static struct rows *registered;

void rvx_rows_register(void)
{
    /* A count, then a block (bytes, kind, data) per type. */
    u32 types[1 + 3 * (STOCK_ROW_TYPES + 1)], count = 0;
    for (u32 type = 2; type <= SUBTITLE_ROW; type++) {
        if (type > STOCK_ROW_TYPES && type < COMPACT)
            continue;
        u32 *block = types + 1 + 3 * count++;
        block[0] = sizeof type;
        block[1] = ROW_TYPES_KIND;
        block[2] = type;
    }
    types[0] = count;
    native_set(ROW_TYPES_KIND, RES_SettingsList_View, types, sizeof types);
}

static struct rows **find(const Pkg *p, const char *name)
{
    struct rows **link = &registered;
    for (; *link; link = &(*link)->next)
        if ((*link)->owner == p && cfw_string_equal((*link)->name, name))
            break;
    return link;
}

/* 1 when `function` is code of one of `p`'s loaded modules. */
static int in_code(const Pkg *p, const void *function)
{
    uintptr_t address = (uintptr_t)function & ~(uintptr_t)1;
    for (u32 i = 0; p->manifest && p->modules && i < p->manifest->modules; i++) {
        const struct rvx_module *m = p->modules + i;
        if (m->image && address - (uintptr_t)m->image < m->text)
            return 1;
    }
    return 0;
}

int ipodbt_ui_row_flags(rv_extension_handle self, const char *screen,
                        uint32_t (*flags)(const struct rv_context *, uint32_t))
{
    Pkg *p = (Pkg *)self;
    unsigned length = 0;
    if (!p || !screen)
        return RV_BAD_ARGUMENT;
    while (screen[length])
        if (++length >= sizeof registered->name)
            return RV_BAD_ARGUMENT;
    if (!length)
        return RV_BAD_ARGUMENT;
    struct rows **link = find(p, screen), *r = *link;
    if (!flags) {
        if (!r)
            return RV_NOT_FOUND;
        *link = r->next;
        rvx_free(p, r);
        return RV_OK;
    }
    if (!in_code(p, (const void *)flags))
        return RV_BAD_ARGUMENT;
    if (!r) {
        r = rvx_alloc(p, sizeof *r);
        if (!r)
            return RV_NO_MEMORY;
        uint8_t *bytes = (uint8_t *)r;
        for (unsigned i = 0; i < sizeof *r; i++)
            bytes[i] = 0;
        for (unsigned i = 0; i <= length; i++)
            r->name[i] = screen[i];
        r->owner = p;
        r->next = registered;
        registered = r;
    }
    r->flags = (u32(*)(const struct context *, u32))flags;
    return RV_OK;
}

void rvx_rows_forget(Pkg *p, const void *image, u32 bytes)
{
    for (struct rows **link = &registered; *link;) {
        struct rows *r = *link;
        if (r->owner == p && (uintptr_t)r->flags - (uintptr_t)image < bytes) {
            *link = r->next;
            rvx_free(p, r);
            continue;
        }
        link = &r->next;
    }
}

const struct rows *rvx_rows_of(const struct core_screen *s)
{
    for (const struct rows *r = registered; r; r = r->next)
        if (r->owner == s->owner && cfw_string_equal(r->name, s->name))
            return r;
    return NULL;
}

static u32 ask(const struct rows *r, struct context *ctx, u32 row)
{
    ctx->row = (int32_t)row;
    u32 outer = rvx_enter(r->owner);
    u32 flags = r->flags(ctx, row) & FLAGS;
    rvx_leave(outer);
    return flags;
}

u32 rvx_rows_ask(const struct core_screen *s, u32 row)
{
    const struct rows *r = rvx_rows_of(s);
    struct context ctx = {.self = s->owner, .row = -1};
    return r && r->flags ? ask(r, &ctx, row) : 0;
}

/* The frame of `f`'s screen that the list reads: the topmost open one that is
 * not closing, or `f` while it is being pushed and not open yet. */
static struct frame *top_of(struct frame *f)
{
    struct frame *top = f;
    for (struct frame *g = rvx_top; g; g = g->parent) {
        if (g == f)
            return top;
        if (top == f && g->native == f->native && !g->leaving)
            top = g;
    }
    return f;
}

/* The registration of list frame `f`'s screen, NULL for none. */
static struct rows *registration(const struct frame *f)
{
    const struct screen *d = f->screen;
    if (!registered || !f->native || !d->id ||
        (d->kind != RV_SCREEN_KIND_LIST && d->kind != RV_SCREEN_KIND_DYNAMIC_LIST))
        return NULL;
    return *find(f->ctx.self, d->id);
}

/* Asks `r`'s callback for the visible rows of list frame `f`, with `base` as
 * the context (its row set per row). */
static void fill(struct rows *r, struct frame *f, const struct context *base)
{
    const struct screen *d = f->screen;
    const struct core_screen *s = f->native;
    int list = d->kind == RV_SCREEN_KIND_LIST;
    u32 count = rvx_row_count(f) + (list ? rvx_guest_count(s) : 0);
    r->screen = s;
    r->active = count <= CFW_ROWS_MAX;
    if (!r->active) {
        r->count = 0;
        return;
    }
    struct context ctx = *base;
    for (u32 i = 0; i < count; i++) {
        u32 row = i, flags = 0;
        int line = 0; /* a list's row built as a subtitle */
        /* A dynamic list's row types are the model's while it is styled. */
        if (!list)
            flags = (ask(r, &ctx, i) &
                     (core_lists_styled(s) ? FLAGS : (u32)CFW_ROW_GRAYED)) |
                    OWN;
        else if (!rvx_guest_at(s, d, i, &row) && row < d->list.count &&
                 d->list.rows[row].kind != RV_ROW_KIND_STOCK) {
            /* A list's rows took their type when the list was built. One built
             * as a subtitle is a subtitle while the callback still says so. */
            u32 type = core_lists_row_type(s, d, row), asked = ask(r, &ctx, row);
            line = type == SUBTITLE_ROW;
            flags = (asked & (CFW_ROW_GRAYED | (line ? CFW_ROW_SUBTITLE : 0))) | OWN |
                    (type == COMPACT ? CFW_ROW_SUBMENU : 0);
        }
        /* A subtitle joins a row of the screen's own list above it, one that
         * is no subtitle itself. */
        if ((flags & CFW_ROW_SUBTITLE) &&
            (!i || !(r->cached[i - 1] & OWN) || (r->cached[i - 1] & CFW_ROW_SUBTITLE)))
            flags &= ~(u32)CFW_ROW_SUBTITLE;
        /* A list's subtitle line that joins no row keeps its smaller type: it
         * stays gray, with no focus. */
        if (line && !(flags & CFW_ROW_SUBTITLE))
            flags |= CFW_ROW_GRAYED;
        r->cached[i] = (uint8_t)flags;
    }
    r->count = count;
}

/* Asks frame `f`'s `available` into its screen's ITEM table (a list's), then
 * its row flags, with `ctx` as the context (its row set per row). */
static void follow(struct frame *f, const struct context *ctx)
{
    struct rows *r = registration(f);
    core_lists_ask_available(f->native, f->screen, ctx);
    f->native->asked = f;
    if (r)
        fill(r, f, ctx);
}

void rvx_rows_update(struct frame *f, const struct context *ctx)
{
    /* A frame under another of its screen leaves the table and the flags to
     * that one, whose rows the list shows: rv_ui_refresh asks the frames from
     * the top down, so that one was asked already. */
    if (f->native && top_of(f) == f)
        follow(f, ctx);
}

int rvx_rows_shown(struct frame *f)
{
    /* The frame that activates is the one the list shows once the pop is
     * over, whether or not the frames above it are closing yet: the order of
     * Apple's deactivation, activation and destroy is not measured, so the
     * ask is for `f` itself. What the list drew last is the mark's to say,
     * not the table's: a refresh or a hosted row between the pop and this
     * show (a `closed` that refreshes) asks the table for `f` already. */
    int covered = f->covered;
    f->covered = 0;
    if (f->native && f->native->asked != f) {
        follow(f, &f->ctx);
        return 1;
    }
    return covered;
}

void rvx_rows_changed(const struct core_screen *s)
{
    for (struct frame *f = rvx_top; s && f; f = f->parent)
        if (f->native == s && !f->leaving) {
            struct rows *r = registration(f);
            /* The table is another frame's after a push that failed. */
            if (f->native->asked != f)
                follow(f, &f->ctx);
            else if (r)
                fill(r, f, &f->ctx);
            return;
        }
}

int rvx_rows_cover(struct frame *f)
{
    int shared = 0;
    for (struct frame *g = rvx_top; f->native && g; g = g->parent)
        if (g != f && g->native == f->native)
            g->covered = 1, shared = 1;
    return shared;
}

u32 rvx_rows_usable(struct frame *f, u32 row)
{
    const struct screen *d = f->screen;
    u32 rows = rvx_row_count(f) +
               (d->kind == RV_SCREEN_KIND_LIST ? rvx_guest_count(f->native) : 0);
    if (row < rows && !rvx_rows_inert(f, row))
        return row;
    for (u32 i = 0; i < rows; i++)
        if (!rvx_rows_inert(f, i))
            return i;
    return 0;
}

/* Leaves row `selected` as the state Apple keeps for `f`'s screen, when the
 * screen is a choice screen or names the row it opens on: 1 then. 0 for any
 * other screen, or a row the list does not have. */
static int store_row(struct frame *f)
{
    const struct screen *d = f->screen;
    if ((d->kind != RV_SCREEN_KIND_CHOICE &&
         (d->kind != RV_SCREEN_KIND_DYNAMIC_LIST || !d->dynamic.initial)) ||
        f->selected >= rvx_row_count(f))
        return 0;
    /* A half-screen list opens under an id of its own. The state: the first
     * visible row, the highlighted row's item (0 for none), the highlighted
     * row, and what goes with the item (-1, Apple's default). */
    u32 screen = core_lists_screen_id(f->native, f->split);
    NATIVE_CALL(UI_SetScreenState)
    (NATIVE_CALL(UI_GetLayoutManager)(), screen, 0, 0, f->selected, UINT32_MAX);
    return 1;
}

int rvx_rows_push(struct frame *f, void *parent)
{
    const struct screen *d = f->screen;
    void *controller = f->ctx.controller;
    if (d->kind == RV_SCREEN_KIND_DYNAMIC_LIST && d->dynamic.initial)
        f->selected = d->dynamic.initial(&f->ctx);
    int named = store_row(f);
    osos_controller_push(parent, controller);
    struct frame *open = rvx_top;
    while (open && open->ctx.controller != controller)
        open = open->parent;
    if (open != f || f->leaving)
        return 0;
    /* Over another frame of its screen, the list keeps the rows and the
     * highlight it drew for that one: it reads its rows again, and the
     * highlight starts on its first usable row. */
    int again = core_lists_kind(d->kind) && rvx_rows_cover(f);
    if (again)
        rvx_native_refresh(f);
    if (named)
        osos_ui_list_select(f->selected);
    else if (again)
        osos_ui_list_select(rvx_rows_usable(f, 0));
    return 1;
}

/* Where visible row `row` of a list now of `rows` rows went once the hosted
 * row at `position` came (`shown`) or went: the rows past it moved one place.
 * The row that went leaves its place to the row after it, or to the one
 * above it when it was the last. */
static u32 moved(u32 row, u32 position, int shown, u32 rows)
{
    row = shown ? row + (row >= position) : row - (row > position);
    return rows && row >= rows ? rows - 1 : row;
}

int32_t rvx_rows_moved(const struct core_screen *s, u32 position, int shown,
                       int32_t highlight)
{
    struct frame *f = rvx_top;
    if (!s || !f || f->native != s || f->leaving)
        return -1;
    u32 rows = rvx_row_count(f) + rvx_guest_count(s);
    f->selected = moved(f->selected, position, shown, rows);
    return highlight < 0 ? -1 : (int32_t)moved((u32)highlight, position, shown, rows);
}

int rvx_rows_inert(const struct frame *f, u32 position)
{
    const struct rows *r = f->native ? rvx_rows_of(f->native) : NULL;
    return r && r->active && r->screen == f->native && position < r->count &&
           (r->cached[position] & (CFW_ROW_GRAYED | CFW_ROW_SUBTITLE));
}

int rvx_rows_flags(u32 table, u32 position)
{
    for (const struct rows *r = registered; r; r = r->next)
        if (r->screen && r->active && r->screen->id + 3 == table)
            return position < r->count ? r->cached[position] & FLAGS : 0;
    return -1;
}

/* The flags of row `row` of dynamic list frame `f`. */
static u32 flags_of(const struct frame *f, u32 row)
{
    const struct rows *r = rvx_rows_of(f->native);
    return r && r->active && r->screen == f->native && row < r->count
               ? r->cached[row] & FLAGS
               : 0;
}

/* The styles a row of `base` style may take, zero-terminated; Apple builds a
 * template of each for the list. Static: the answer stays valid. */
static const u32 *layout_set(u32 base)
{
    static u32 sets[8][4];
    unsigned i = 0;
    for (; i < 7 && sets[i][0] && sets[i][0] != base; i++) {
    }
    sets[i][0] = base;
    sets[i][1] = COMPACT;
    sets[i][2] = SUBTITLE_ROW;
    return sets[i];
}

int rvx_rows_layout(const struct frame *f, u32 row, u32 type, uintptr_t *out)
{
    const struct screen *d = f->screen;
    if (!f->native || !core_lists_row_styled(f->native, d))
        return 0;
    u32 base = core_lists_base_style(d, 0);
    if (type == Property_LayoutSet) {
        *out = (uintptr_t)layout_set(base);
        return 1;
    }
    if (type != Property_Layout)
        return 0;
    u32 flags = flags_of(f, row);
    *out = flags & CFW_ROW_SUBTITLE  ? SUBTITLE_ROW
           : flags & CFW_ROW_SUBMENU ? COMPACT
                                     : base;
    return 1;
}
