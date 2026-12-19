/* SPDX-License-Identifier: GPL-3.0-only */
/* The library ipodbt-ui (rvx-sdk/ipodbt-ui.h), private to the iPodBT fork:
 * an extension registers a callback that flags the rows of one of its list
 * screens, and the core keeps the flags of each such screen's visible rows for
 * the patches on Apple's lists (payload/menu_rows.c). The callback is asked
 * when the screen is prepared for a push and at each rv_ui_refresh, never
 * while a list draws. */
#include "screen.h"
#include "native_ui.h"
#include "cfw.h"
#include "rows.h"
#include "../menu_rows.h"
#include "../../rvx-sdk/ipodbt-ui.h"

_Static_assert((int)IPODBT_ROW_GRAYED == (int)CFW_ROW_GRAYED, "row flags");
_Static_assert(sizeof(struct context) == sizeof(struct rv_context) &&
                   offsetof(struct context, row) == offsetof(struct rv_context, row),
               "RVX context ABI");

enum { FLAGS = CFW_ROW_GRAYED };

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
    uintptr_t address = (uintptr_t)function & ~1u;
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

void rvx_rows_update(struct frame *f, const struct context *base)
{
    const struct screen *d = f->screen;
    if (!registered || !f->native || !d->id ||
        (d->kind != RV_SCREEN_KIND_LIST && d->kind != RV_SCREEN_KIND_DYNAMIC_LIST))
        return;
    struct rows *r = *find(f->ctx.self, d->id);
    if (!r)
        return;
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
        if (!list)
            flags = ask(r, &ctx, i);
        else if (!rvx_guest_at(s, d, i, &row) && row < d->list.count &&
                 d->list.rows[row].kind != RV_ROW_KIND_STOCK)
            flags = ask(r, &ctx, row);
        r->cached[i] = (uint8_t)flags;
    }
    r->count = count;
}

int rvx_rows_inert(const struct frame *f, u32 position)
{
    const struct rows *r = f->native ? rvx_rows_of(f->native) : NULL;
    return r && r->active && r->screen == f->native && position < r->count &&
           (r->cached[position] & CFW_ROW_GRAYED);
}

int rvx_rows_flags(u32 table, u32 position)
{
    for (const struct rows *r = registered; r; r = r->next)
        if (r->screen && r->active && r->screen->id + 3 == table)
            return position < r->count ? r->cached[position] & FLAGS : 0;
    return -1;
}
