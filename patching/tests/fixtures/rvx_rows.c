/* SPDX-License-Identifier: GPL-3.0-only */
/* The row flags' registrations and cache (payload/rvx/rows.c): what the
 * visible rows of a list and a dynamic list answer, the subtitle rules, the
 * 128-row limit and the Select guard, against stubs of the runtime's lists. */
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
/* The runtime's layout assertions assume 32-bit pointers; this runs on the host. */
#define _Static_assert(...)
#include "../../../payload/rvx/rows.c"
#undef _Static_assert

u32 cfw_rvx_running;

void *rvx_alloc(Pkg *p, u32 bytes)
{
    (void)p;
    return malloc(bytes);
}

void rvx_free(Pkg *p, void *data)
{
    (void)p;
    free(data);
}

/* A list of five declared rows, some hidden, with guests between them: the
 * visible rows name a declared row, or -1 for a guest. */
enum { DECLARED = 5 };

static int visible[CFW_ROWS_MAX + 8];
static u32 shown, dynamic_rows;
static u32 types[DECLARED];
static int styled = 1;

u32 rvx_row_count(struct frame *f)
{
    return f->screen->kind == RV_SCREEN_KIND_LIST ? shown : dynamic_rows;
}

u32 rvx_guest_count(const struct core_screen *s)
{
    (void)s;
    return 0; /* the guests are counted in `shown` */
}

const struct installed *rvx_guest_at(const struct core_screen *s,
                                     const struct screen *d, u32 position, u32 *index)
{
    (void)s;
    (void)d;
    if (visible[position] < 0)
        return (const struct installed *)1;
    *index = (u32)visible[position];
    return NULL;
}

uint32_t core_lists_row_type(const struct core_screen *s, const struct screen *d,
                             uint32_t i)
{
    (void)s;
    (void)d;
    return types[i];
}

int core_lists_styled(const struct core_screen *s)
{
    (void)s;
    return styled;
}

int core_lists_row_styled(const struct core_screen *s, const struct screen *d)
{
    return core_lists_styled(s) && d->kind == RV_SCREEN_KIND_DYNAMIC_LIST;
}

uint32_t core_lists_base_style(const struct screen *d, uint32_t i)
{
    (void)d;
    (void)i;
    return 12;
}

/* What the extension answers, by declared row (a list) or row (a dynamic list). */
static u32 answers[CFW_ROWS_MAX + 8];

static uint32_t flags(const struct rv_context *ctx, uint32_t row)
{
    assert(ctx->row == (int32_t)row && cfw_rvx_running == 0x1234);
    return answers[row];
}

static uint32_t other(const struct rv_context *ctx, uint32_t row)
{
    (void)ctx;
    (void)row;
    return 0;
}

/* The extension: one module whose code holds both callbacks. */
static struct rvx_manifest manifest = {.modules = 1};
static struct rvx_module module;
static Pkg extension;

static Pkg *package(void)
{
    Pkg *p = &extension;
    uintptr_t low =
        (uintptr_t)flags < (uintptr_t)other ? (uintptr_t)flags : (uintptr_t)other;
    uintptr_t high =
        (uintptr_t)flags < (uintptr_t)other ? (uintptr_t)other : (uintptr_t)flags;
    /* The core drops a Thumb bit before the range check; on the host a
     * function may start at an odd address, so the image starts below it. */
    low &= ~(uintptr_t)1;
    module.image = (uint8_t *)low;
    module.size = module.text = (u32)(high - low + 16);
    p->manifest = &manifest;
    p->modules = &module;
    p->owner = 0x1234;
    return p;
}

struct named_screen {
    struct core_screen s;
    char name[16];
};

static void test_registration(Pkg *p)
{
    assert(ipodbt_ui_row_flags(NULL, "rows", flags) == RV_BAD_ARGUMENT);
    assert(ipodbt_ui_row_flags((rv_extension_handle)p, "", flags) == RV_BAD_ARGUMENT);
    /* 31 characters at most. */
    assert(ipodbt_ui_row_flags((rv_extension_handle)p,
                               "a_screen_id_of_31_characters___", flags) == RV_OK);
    assert(ipodbt_ui_row_flags((rv_extension_handle)p,
                               "a_screen_id_of_32_characters____",
                               flags) == RV_BAD_ARGUMENT);
    assert(ipodbt_ui_row_flags((rv_extension_handle)p,
                               "a_screen_id_of_31_characters___", NULL) == RV_OK);
    assert(ipodbt_ui_row_flags((rv_extension_handle)p, "rows", NULL) == RV_NOT_FOUND);
    /* A callback outside the extension's code is refused. */
    assert(ipodbt_ui_row_flags((rv_extension_handle)p, "rows",
                               (uint32_t(*)(const struct rv_context *,
                                            uint32_t))abort) == RV_BAD_ARGUMENT);
    assert(!registered);
}

static void update(struct frame *f)
{
    struct context ctx = {.self = f->ctx.self, .row = -1};
    rvx_rows_update(f, &ctx);
}

static void test_list(Pkg *p)
{
    static struct named_screen named = {.s = {.id = 0x71000100}};
    struct row rows[DECLARED] = {0};
    struct screen d = {.id = "rows", .kind = RV_SCREEN_KIND_LIST};
    struct frame f = {.ctx = {.self = p}, .screen = &d, .native = &named.s};
    const u32 table = 0x71000103;
    strcpy(named.s.name, "rows");
    named.s.owner = p;
    d.list.rows = rows;
    d.list.count = DECLARED;
    assert(ipodbt_ui_row_flags((rv_extension_handle)p, "rows", flags) == RV_OK);
    /* Cancel, Device (built as type 32), Confirm and its warning (built as
     * type 33), and Restart. */
    memset(types, 0, sizeof types);
    types[1] = 32;
    types[3] = 33;
    memset(answers, 0, sizeof answers);
    answers[1] = IPODBT_ROW_SUBMENU | IPODBT_ROW_GRAYED;
    answers[3] = IPODBT_ROW_SUBTITLE;
    shown = DECLARED;
    for (u32 i = 0; i < DECLARED; i++)
        visible[i] = (int)i;
    update(&f);
    assert(rvx_rows_flags(table, 0) == 0);
    assert(rvx_rows_flags(table, 1) == (CFW_ROW_SUBMENU | CFW_ROW_GRAYED));
    assert(rvx_rows_flags(table, 2) == 0);
    assert(rvx_rows_flags(table, 3) == CFW_ROW_SUBTITLE);
    assert(rvx_rows_flags(table, 4) == 0 && rvx_rows_flags(table, 99) == 0);
    assert(rvx_rows_flags(table, UINT32_MAX) == 0); /* owned */
    assert(rvx_rows_flags(table + 1, 0) == -1);     /* any other table */
    assert(rvx_rows_inert(&f, 1) && rvx_rows_inert(&f, 3) && !rvx_rows_inert(&f, 2));
    /* A list's rows keep the type they were built with: a SUBTITLE answered
     * for a row not built as one, or a SUBMENU taken away, changes nothing. */
    answers[2] = IPODBT_ROW_SUBTITLE;
    answers[1] = IPODBT_ROW_GRAYED;
    update(&f);
    assert(rvx_rows_flags(table, 2) == 0);
    assert(rvx_rows_flags(table, 1) == (CFW_ROW_SUBMENU | CFW_ROW_GRAYED));
    answers[2] = 0;
    /* Confirm hidden, the warning still flagged: it joins Device, now the row
     * above it, as the header warns. */
    shown = 4;
    visible[0] = 0, visible[1] = 1, visible[2] = 3, visible[3] = 4;
    update(&f);
    assert(rvx_rows_flags(table, 2) == CFW_ROW_SUBTITLE);
    /* Cleared, as the header asks: the line joins no row and stays a gray
     * line with no focus, as it keeps its smaller type. */
    answers[3] = 0;
    update(&f);
    assert(rvx_rows_flags(table, 2) == CFW_ROW_GRAYED && rvx_rows_inert(&f, 2));
    /* Under a guest, or first, it joins nothing either. */
    answers[3] = IPODBT_ROW_SUBTITLE;
    visible[1] = -1;
    update(&f);
    assert(rvx_rows_flags(table, 1) == 0 && rvx_rows_flags(table, 2) == CFW_ROW_GRAYED);
    shown = 2;
    visible[0] = 3, visible[1] = 4;
    update(&f);
    assert(rvx_rows_flags(table, 0) == CFW_ROW_GRAYED);
    /* A stock Settings row is never asked. */
    rows[0].kind = RV_ROW_KIND_STOCK;
    answers[0] = IPODBT_ROW_GRAYED;
    shown = 1;
    visible[0] = 0;
    update(&f);
    assert(rvx_rows_flags(table, 0) == 0);
    assert(ipodbt_ui_row_flags((rv_extension_handle)p, "rows", NULL) == RV_OK);
    assert(rvx_rows_flags(table, 0) == -1);
}

static void test_dynamic(Pkg *p)
{
    static struct named_screen named = {.s = {.id = 0x71000200}};
    struct screen d = {.id = "dynamic", .kind = RV_SCREEN_KIND_DYNAMIC_LIST};
    struct frame f = {.ctx = {.self = p}, .screen = &d, .native = &named.s};
    const u32 table = 0x71000203;
    uintptr_t out = 0;
    strcpy(named.s.name, "dynamic");
    named.s.owner = p;
    assert(ipodbt_ui_row_flags((rv_extension_handle)p, "dynamic", flags) == RV_OK);
    memset(answers, 0, sizeof answers);
    /* A subtitle first, a pair, two subtitles in a row, compact rows. */
    answers[0] = IPODBT_ROW_SUBTITLE;
    answers[2] = IPODBT_ROW_SUBTITLE;
    answers[3] = IPODBT_ROW_SUBTITLE;
    answers[4] = IPODBT_ROW_SUBMENU;
    answers[5] = IPODBT_ROW_SUBMENU | IPODBT_ROW_GRAYED;
    dynamic_rows = 6;
    styled = 1;
    update(&f);
    assert(rvx_rows_flags(table, 0) == 0);
    assert(rvx_rows_flags(table, 2) == CFW_ROW_SUBTITLE);
    assert(rvx_rows_flags(table, 3) == 0);
    assert(rvx_rows_flags(table, 4) == CFW_ROW_SUBMENU);
    assert(rvx_rows_flags(table, 5) == (CFW_ROW_SUBMENU | CFW_ROW_GRAYED));
    /* The model's row types follow the flags. */
    assert(rvx_rows_layout(&f, 2, Property_Layout, &out) && out == 33);
    assert(rvx_rows_layout(&f, 4, Property_Layout, &out) && out == 32);
    assert(rvx_rows_layout(&f, 1, Property_Layout, &out) && out == 12);
    assert(rvx_rows_layout(&f, 0, Property_LayoutSet, &out));
    assert(((const u32 *)out)[0] == 12 && ((const u32 *)out)[1] == 32 &&
           ((const u32 *)out)[2] == 33 && ((const u32 *)out)[3] == 0);
    /* Unstyled (the detail below, 44-pixel rows): only GRAYED, and the model
     * keeps its own row types. */
    styled = 0;
    update(&f);
    assert(rvx_rows_flags(table, 2) == 0 && rvx_rows_flags(table, 4) == 0);
    assert(rvx_rows_flags(table, 5) == CFW_ROW_GRAYED);
    assert(!rvx_rows_layout(&f, 4, Property_Layout, &out));
    styled = 1;
    /* More rows than the hooks cover: no flags at all, Apple's code. */
    dynamic_rows = CFW_ROWS_MAX + 1;
    update(&f);
    assert(rvx_rows_flags(table, 0) == -1 && !rvx_rows_inert(&f, 5));
    dynamic_rows = CFW_ROWS_MAX;
    update(&f);
    assert(rvx_rows_flags(table, 5) == (CFW_ROW_SUBMENU | CFW_ROW_GRAYED));
    /* The module holding the callback unloads: the registration goes. */
    rvx_rows_forget(p, module.image, module.size);
    assert(!registered && rvx_rows_flags(table, 0) == -1);
    assert(ipodbt_ui_row_flags((rv_extension_handle)p, "dynamic", NULL) ==
           RV_NOT_FOUND);
}

int main(void)
{
    Pkg *p = package();
    test_registration(p);
    test_list(p);
    test_dynamic(p);
    return 0;
}
