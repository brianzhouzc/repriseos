/* SPDX-License-Identifier: GPL-3.0-only */
/* The row flags' registrations and cache (payload/rvx/rows.c): what the
 * visible rows of a list and a dynamic list answer, the subtitle rules, the
 * 128-row limit and the Select guard, the frame the flags and a list's
 * `available` follow when one screen is open twice, a page that shows again
 * after a refresh between the pop and its show, a push that fails, and a
 * hosted row shown or hidden, with the highlight on the row it was on, the
 * row types Apple's list gets, and the row a screen opens on as it is pushed,
 * against stubs of the runtime's lists. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* The runtime's layout assertions assume 32-bit pointers; this runs on the host. */
#define _Static_assert(...)
#include "../../../payload/native/bindings.h"
/* Where Apple's resource bank would keep the row types. */
static uint32_t stored[128], stored_type, stored_id, stored_bytes;

static void store(void *bank, uint32_t type, uint32_t id, const void *data,
                  uint32_t bytes)
{
    (void)bank;
    assert(bytes <= sizeof stored);
    stored_type = type;
    stored_id = id;
    stored_bytes = bytes;
    memcpy(stored, data, bytes);
}
#undef OSOS_RESOURCE_SET
#define OSOS_RESOURCE_SET ((uintptr_t)store)
#include "../../../rvx-sdk/osos-2.0.5.h"
#include "osos.h"
/* What a push does, in order: Initial, State, Push, Refresh, sElect. */
static char steps[16];

static void step(char what)
{
    size_t n = strlen(steps);
    assert(n + 1 < sizeof steps);
    steps[n] = what;
    steps[n + 1] = 0;
}

/* The row last selected in Apple's list. */
static uint32_t selected_row;

static void select_in_list(uint32_t row)
{
    step('E');
    selected_row = row;
}
#define osos_ui_list_select select_in_list
/* Where Apple keeps the state a screen comes in with. */
static uint32_t state_screen, state[4];
static int layout_manager;

static void *get_layout_manager(void)
{
    return &layout_manager;
}

static void set_screen_state(void *manager, uint32_t screen, uint32_t first,
                             uint32_t item, uint32_t row, uint32_t offset)
{
    assert(manager == &layout_manager);
    state_screen = screen;
    state[0] = first;
    state[1] = item;
    state[2] = row;
    state[3] = offset;
    step('S');
}
#undef ADDR_UI_GetLayoutManager
#define ADDR_UI_GetLayoutManager ((uintptr_t)get_layout_manager)
#undef ADDR_UI_SetScreenState
#define ADDR_UI_SetScreenState ((uintptr_t)set_screen_state)
#include "../../../payload/rvx/rows.c"
#undef _Static_assert

u32 cfw_rvx_running;
struct frame *rvx_top;
void *rvx_bank;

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

/* A list's own visible rows, without the guests (native_screens.c). */
u32 rvx_row_count(struct frame *f)
{
    assert(f->screen->kind != RV_SCREEN_KIND_CANVAS);
    return f->screen->kind == RV_SCREEN_KIND_LIST ? shown - rvx_guest_count(f->native)
                                                  : dynamic_rows;
}

/* The guests shown in a list (menus.c): the visible rows that name none of
 * its declared rows. */
u32 rvx_guest_count(const struct core_screen *s)
{
    (void)s;
    u32 guests = 0;
    for (u32 i = 0; i < shown; i++)
        guests += visible[i] < 0;
    return guests;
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

/* A half-screen list opens under an id of its own (native_lists.c). */
uint32_t core_lists_screen_id(const struct core_screen *s, int split)
{
    return split ? s->id + 0x40 : s->id;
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

/* A list's ITEM table, which every frame of its screen shares: its
 * `available` writes there which declared rows show (native_lists.c), and the
 * visible rows are laid out from them. `table_arg` is the arg of the frame
 * whose answers the table holds. */
static const void *table_arg;
static u32 available_asked;

void core_lists_ask_available(const struct core_screen *s, const struct screen *d,
                              const struct context *ctx)
{
    (void)s;
    if (d->kind != RV_SCREEN_KIND_LIST || !d->list.available)
        return;
    available_asked++;
    table_arg = ctx->arg;
    shown = 0;
    for (u32 i = 0; i < d->list.count; i++)
        if (d->list.available(ctx, i))
            visible[shown++] = (int)i;
}

/* What the extension answers, by declared row (a list) or row (a dynamic list). */
static u32 answers[CFW_ROWS_MAX + 8];
/* How many rows the callbacks were asked for. */
static u32 asked;

static uint32_t flags(const struct rv_context *ctx, uint32_t row)
{
    assert(ctx->row == (int32_t)row && cfw_rvx_running == 0x1234);
    asked++;
    return answers[row];
}

static uint32_t other(const struct rv_context *ctx, uint32_t row)
{
    (void)ctx;
    (void)row;
    return 0;
}

/* A page that grays the row its arg names, as a folder-style screen pushed
 * again from itself with arg + 1 would. */
static uint32_t by_arg(const struct rv_context *ctx, uint32_t row)
{
    assert(ctx->row == (int32_t)row && cfw_rvx_running == 0x1234);
    asked++;
    return row == (uint32_t)(uintptr_t)ctx->arg ? IPODBT_ROW_GRAYED : 0;
}

/* The extension: one module whose code holds the callbacks. */
static struct rvx_manifest manifest = {.modules = 1};
static struct rvx_module module;
static Pkg extension;

static Pkg *package(void)
{
    Pkg *p = &extension;
    const uintptr_t code[] = {(uintptr_t)flags, (uintptr_t)other, (uintptr_t)by_arg};
    uintptr_t low = code[0], high = code[0];
    for (unsigned i = 1; i < sizeof code / sizeof *code; i++) {
        low = code[i] < low ? code[i] : low;
        high = code[i] > high ? code[i] : high;
    }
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

/* A push, as screens.c makes it: the frame's flags are asked while it is
 * prepared, with no controller, before it joins the open frames; once its
 * controller is pushed, the other frames of its screen are marked. */
static void push(struct frame *f)
{
    struct context ctx = f->ctx;
    ctx.controller = NULL;
    ctx.row = -1;
    f->parent = rvx_top;
    rvx_rows_update(f, &ctx);
    rvx_top = f;
    if (core_lists_kind(f->screen->kind))
        rvx_rows_cover(f);
}

/* rv_ui_refresh(self, NULL) (services.c): every open frame from the top down. */
static void refresh(void)
{
    for (struct frame *f = rvx_top; f; f = f->parent)
        rvx_rows_update(f, &f->ctx);
}

/* A pop: the top frame closes, then the list below activates (screens.c). */
static void pop(void)
{
    rvx_top = rvx_top->parent;
    rvx_rows_shown(rvx_top);
}

/* A push whose controller cannot be made, as present() (screens.c) takes it
 * back: prepared, then never opened. */
static void failed_push(struct frame *f)
{
    struct context ctx = f->ctx;
    ctx.controller = NULL;
    ctx.row = -1;
    f->parent = rvx_top;
    rvx_rows_update(f, &ctx);
    rvx_top = f->parent;
    rvx_rows_changed(f->native);
}

/* 1 when visible row `row` of `table` is grayed and nothing else. */
static int gray(u32 table, u32 row)
{
    return rvx_rows_flags(table, row) == CFW_ROW_GRAYED;
}

/* One dynamic list open three times, with arg 0, 1 and 2, and another
 * screen of the extension, whose flags none registered. The list reads the
 * top frame of its screen. */
static struct named_screen pages = {.s = {.id = 0x71000300}};
static struct named_screen plain = {.s = {.id = 0x71000400}};
static struct screen pages_screen = {.id = "pages", .kind = RV_SCREEN_KIND_DYNAMIC_LIST};
static struct screen plain_screen = {.id = "plain", .kind = RV_SCREEN_KIND_DYNAMIC_LIST};
static struct frame page[3], other_screen;
enum { PAGES = 0x71000303 }; /* its ITEM table */

static void open_pages(Pkg *p)
{
    strcpy(pages.s.name, "pages");
    strcpy(plain.s.name, "plain");
    pages.s.owner = plain.s.owner = p;
    for (unsigned i = 0; i < 3; i++)
        page[i] = (struct frame){.ctx = {.self = p, .arg = (void *)(uintptr_t)i},
                                 .screen = &pages_screen,
                                 .native = &pages.s};
    other_screen = (struct frame){
        .ctx = {.self = p}, .screen = &plain_screen, .native = &plain.s};
    assert(ipodbt_ui_row_flags((rv_extension_handle)p, "pages", by_arg) == RV_OK);
    dynamic_rows = 4;
    styled = 1;
    rvx_top = NULL;
}

static void close_pages(Pkg *p)
{
    rvx_top = NULL;
    assert(ipodbt_ui_row_flags((rv_extension_handle)p, "pages", NULL) == RV_OK);
}

/* A refresh with two pages open: the flags are the top page's. */
static void test_refresh(Pkg *p)
{
    open_pages(p);
    push(&page[0]);
    assert(gray(PAGES, 0) && !gray(PAGES, 1));
    push(&page[1]);
    assert(!gray(PAGES, 0) && gray(PAGES, 1));
    /* rv_ui_refresh asks for both frames, the top one first. */
    refresh();
    assert(!gray(PAGES, 0) && gray(PAGES, 1));
    assert(rvx_rows_inert(&page[1], 1) && !rvx_rows_inert(&page[1], 0));
    /* With another screen between them, too. */
    push(&other_screen);
    push(&page[2]);
    refresh();
    assert(gray(PAGES, 2) && !gray(PAGES, 0) && !gray(PAGES, 1));
    close_pages(p);
}

/* A pop: the page below shows its own flags again. The order of Apple's
 * deactivation of the page above, the activation of the page below and the
 * destroy of the page above is not measured, so each order is tried. */
static void test_pop(Pkg *p)
{
    open_pages(p);
    push(&page[0]);
    /* The activation that follows a push asks nothing again. */
    asked = 0;
    rvx_rows_shown(&page[0]);
    assert(asked == 0);
    /* Page 1 closes, then page 0 activates. */
    push(&page[1]);
    pop();
    assert(rvx_top == &page[0] && gray(PAGES, 0) && !gray(PAGES, 1));
    assert(rvx_rows_inert(&page[0], 0) && !rvx_rows_inert(&page[0], 1));
    asked = 0;
    rvx_rows_shown(&page[0]);
    assert(asked == 0);
    /* The same after a refresh, which left page 1's flags. */
    push(&page[1]);
    refresh();
    pop();
    assert(gray(PAGES, 0) && !gray(PAGES, 1));
    /* Page 0 activates while page 1 is still open, not closing yet and then
     * closing. Until page 1 is destroyed, a refresh and a hosted row shown
     * pass over it. */
    for (uint8_t closing = 0; closing < 2; closing++) {
        push(&page[1]);
        page[1].leaving = closing;
        rvx_rows_shown(&page[0]);
        assert(gray(PAGES, 0) && !gray(PAGES, 1));
        page[1].leaving = 1;
        refresh();
        assert(gray(PAGES, 0) && !gray(PAGES, 1));
        rvx_rows_changed(&pages.s);
        assert(gray(PAGES, 0) && !gray(PAGES, 1));
        page[1].leaving = 0;
        rvx_top = &page[0];
    }
    /* Two pages close at once, as a pop to a screen does: page 2 closing,
     * page 1 under it and not. */
    push(&page[1]);
    push(&page[2]);
    page[2].leaving = 1;
    rvx_rows_shown(&page[0]);
    assert(gray(PAGES, 0) && !gray(PAGES, 1) && !gray(PAGES, 2));
    page[2].leaving = 0;
    rvx_top = &page[0];
    /* Another screen between two pages: its own activation leaves the
     * flags alone, and the page below takes them back when it shows. */
    push(&other_screen);
    push(&page[2]);
    assert(gray(PAGES, 2) && !gray(PAGES, 0));
    pop();
    assert(rvx_top == &other_screen && gray(PAGES, 2));
    pop();
    assert(rvx_top == &page[0] && gray(PAGES, 0) && !gray(PAGES, 2));
    close_pages(p);
}

/* What screens.c asks to draw a page pushed over another of its screen, or
 * shown again after one (iPodBT #139): whether another frame shares the
 * screen, whether the show asked again, and where the highlight goes. */
static void test_shared(Pkg *p)
{
    open_pages(p);
    push(&page[0]);
    assert(!rvx_rows_cover(&page[0]));
    /* Page 0 grays Row 0: its highlight starts on Row 1. */
    assert(rvx_rows_usable(&page[0], 0) == 1 && rvx_rows_usable(&page[0], 3) == 3);
    push(&other_screen);
    assert(!rvx_rows_cover(&other_screen));
    push(&page[1]);
    assert(rvx_rows_cover(&page[1]));
    /* Page 1 grays Row 1: a highlight there, or past the rows, goes to Row 0. */
    assert(rvx_rows_usable(&page[1], 0) == 0 && rvx_rows_usable(&page[1], 1) == 0);
    assert(rvx_rows_usable(&page[1], 4) == 0);
    /* The pops: the other screen's show asks nothing; page 0's asks again and
     * says so, once. */
    rvx_top = &other_screen;
    assert(rvx_rows_shown(&other_screen) == 0);
    rvx_top = &page[0];
    assert(rvx_rows_shown(&page[0]) == 1 && gray(PAGES, 0));
    assert(rvx_rows_shown(&page[0]) == 0 && !rvx_rows_cover(&page[0]));
    /* Every row gray: the highlight stays on the first. */
    assert(ipodbt_ui_row_flags((rv_extension_handle)p, "pages", flags) == RV_OK);
    for (u32 i = 0; i < 4; i++)
        answers[i] = IPODBT_ROW_GRAYED;
    update(&page[0]);
    assert(rvx_rows_usable(&page[0], 2) == 0);
    memset(answers, 0, sizeof answers);
    close_pages(p);
}

/* A page whose `closed` refreshes, or a hosted row shown or hidden, between
 * the pop and the show of the page below: that asks the table for the page
 * below already, and its show still says that the list drew another page
 * last, so that it draws again and takes its highlight back. */
static void test_closing(Pkg *p)
{
    open_pages(p);
    push(&page[0]);
    for (int hosted = 0; hosted < 2; hosted++) {
        push(&page[1]);
        page[1].leaving = 1;
        if (hosted)
            rvx_rows_changed(&pages.s);
        else
            refresh();
        assert(gray(PAGES, 0) && !gray(PAGES, 1));
        page[1].leaving = 0;
        rvx_top = &page[0];
        asked = 0;
        assert(rvx_rows_shown(&page[0]) == 1 && asked == 0);
        assert(rvx_rows_shown(&page[0]) == 0);
    }
    /* Two levels: page 1 shows again after page 2, then page 0 after it. */
    push(&page[1]);
    push(&page[2]);
    page[2].leaving = 1;
    refresh();
    page[2].leaving = 0;
    rvx_top = &page[1];
    assert(rvx_rows_shown(&page[1]) == 1 && gray(PAGES, 1));
    page[1].leaving = 1;
    refresh();
    page[1].leaving = 0;
    rvx_top = &page[0];
    assert(rvx_rows_shown(&page[0]) == 1 && gray(PAGES, 0));
    /* Another screen over a page leaves it as it was. */
    push(&other_screen);
    rvx_top = &page[0];
    assert(rvx_rows_shown(&page[0]) == 0);
    close_pages(p);
}

/* A push that fails while another page is open: the flags stay that page's. */
static void test_failed_push(Pkg *p)
{
    open_pages(p);
    push(&page[0]);
    failed_push(&page[1]);
    assert(rvx_top == &page[0] && gray(PAGES, 0) && !gray(PAGES, 1));
    assert(rvx_rows_inert(&page[0], 0) && !rvx_rows_inert(&page[0], 1));
    /* With no other frame of the screen open, nothing is asked again. */
    rvx_top = &other_screen;
    other_screen.parent = NULL;
    asked = 0;
    failed_push(&page[2]);
    assert(asked == 4 && rvx_top == &other_screen);
    close_pages(p);
}

/* A folder-style list pushed again from itself with arg + 1: page `arg`
 * hides a declared row with its `available`, row 4 on page 0 and row 0 on
 * page 1, and grays declared row `arg`. On page 1 the hidden row is above
 * the gray one, so the gray row sits one row higher than page 0's rows would
 * put it. Its frames share one ITEM table, which holds the shown page's
 * answers. */
static int folder_available(const struct context *ctx, u32 row)
{
    return row != (ctx->arg ? 0 : DECLARED - 1);
}

static struct named_screen folder = {.s = {.id = 0x71000700}};
enum { FOLDER = 0x71000703 }; /* its ITEM table */

/* 1 when the ITEM table holds page `arg`'s answers. */
static int table_shows(u32 arg)
{
    u32 hidden = arg ? 0 : DECLARED - 1;
    for (u32 i = 0, at = 0; i < DECLARED; i++)
        if (i != hidden && visible[at++] != (int)i)
            return 0;
    return table_arg == (const void *)(uintptr_t)arg && shown == DECLARED - 1;
}

/* 1 when the list shows page `arg`'s rows and flags. */
static int folder_shows(u32 arg)
{
    if (!table_shows(arg))
        return 0;
    for (u32 at = 0; at < shown; at++)
        if (gray(FOLDER, at) != (visible[at] == (int)arg))
            return 0;
    return 1;
}

static void test_available(Pkg *p)
{
    struct row rows[DECLARED] = {0};
    struct screen d = {.id = "folder", .kind = RV_SCREEN_KIND_LIST};
    struct frame f[2];
    d.list.rows = rows;
    d.list.count = DECLARED;
    d.list.available = folder_available;
    strcpy(folder.s.name, "folder");
    folder.s.owner = p;
    for (unsigned i = 0; i < 2; i++)
        f[i] = (struct frame){.ctx = {.self = p, .arg = (void *)(uintptr_t)i},
                              .screen = &d,
                              .native = &folder.s};
    assert(ipodbt_ui_row_flags((rv_extension_handle)p, "folder", by_arg) == RV_OK);
    memset(types, 0, sizeof types);
    rvx_top = NULL;
    push(&f[0]);
    assert(folder_shows(0));
    push(&f[1]);
    assert(folder_shows(1));
    /* The activation that follows a push asks nothing again. */
    available_asked = 0;
    rvx_rows_shown(&f[1]);
    assert(available_asked == 0);
    /* A refresh asks the top page only: the table keeps its answers. */
    refresh();
    assert(folder_shows(1));
    assert(available_asked == 1);
    /* A pop: page 0 shows its own rows again. */
    pop();
    assert(rvx_top == &f[0] && folder_shows(0));
    available_asked = 0;
    rvx_rows_shown(&f[0]);
    assert(available_asked == 0);
    /* A push of page 1 that fails leaves page 0's rows. */
    failed_push(&f[1]);
    assert(rvx_top == &f[0] && folder_shows(0));
    /* A hosted row shown or hidden asks the flags, not `available`. */
    available_asked = 0;
    rvx_rows_changed(&folder.s);
    assert(available_asked == 0 && folder_shows(0));
    rvx_top = NULL;
    assert(ipodbt_ui_row_flags((rv_extension_handle)p, "folder", NULL) == RV_OK);
    /* The same list with no row flags, as every stock extension's is: its
     * `available` is asked at the same times. */
    static struct named_screen bare = {.s = {.id = 0x71000800}};
    struct screen plain_list = d;
    plain_list.id = "bare";
    strcpy(bare.s.name, "bare");
    bare.s.owner = p;
    for (unsigned i = 0; i < 2; i++)
        f[i] = (struct frame){.ctx = {.self = p, .arg = (void *)(uintptr_t)i},
                              .screen = &plain_list,
                              .native = &bare.s};
    table_arg = &bare;
    push(&f[0]);
    assert(table_shows(0));
    push(&f[1]);
    assert(table_shows(1));
    available_asked = 0;
    refresh();
    assert(table_shows(1) && available_asked == 1);
    pop();
    assert(rvx_top == &f[0] && table_shows(0));
    failed_push(&f[1]);
    assert(rvx_top == &f[0] && table_shows(0));
    rvx_top = NULL;
}

/* Another extension's row in a list with flags, shown and hidden by its own
 * setting while the list is open: the flags past it move with it. */
static void test_hosted(Pkg *p)
{
    static struct named_screen named = {.s = {.id = 0x71000500}};
    static struct named_screen elsewhere = {.s = {.id = 0x71000600}};
    struct row rows[DECLARED] = {0};
    struct screen d = {.id = "host", .kind = RV_SCREEN_KIND_LIST};
    struct frame f = {.ctx = {.self = p}, .screen = &d, .native = &named.s};
    const u32 table = 0x71000503;
    strcpy(named.s.name, "host");
    named.s.owner = p;
    d.list.rows = rows;
    d.list.count = DECLARED;
    assert(ipodbt_ui_row_flags((rv_extension_handle)p, "host", flags) == RV_OK);
    memset(types, 0, sizeof types);
    memset(answers, 0, sizeof answers);
    answers[1] = answers[3] = IPODBT_ROW_GRAYED;
    shown = DECLARED;
    for (u32 i = 0; i < DECLARED; i++)
        visible[i] = (int)i;
    rvx_top = NULL;
    push(&f);
    assert(!gray(table, 0) && gray(table, 1) && !gray(table, 2) && gray(table, 3));
    /* A guest row shows after Row 0. */
    shown = DECLARED + 1;
    visible[0] = 0, visible[1] = -1;
    for (u32 i = 1; i < DECLARED; i++)
        visible[i + 1] = (int)i;
    rvx_rows_changed(&named.s);
    assert(!gray(table, 0) && !gray(table, 1) && gray(table, 2) && !gray(table, 3));
    assert(gray(table, 4) && !gray(table, 5));
    assert(!rvx_rows_inert(&f, 1) && rvx_rows_inert(&f, 2));
    /* The guest counts among the rows a highlight may go to. */
    assert(rvx_rows_usable(&f, 5) == 5 && rvx_rows_usable(&f, 6) == 0);
    /* And hides again. */
    shown = DECLARED;
    for (u32 i = 0; i < DECLARED; i++)
        visible[i] = (int)i;
    rvx_rows_changed(&named.s);
    assert(gray(table, 1) && !gray(table, 2) && gray(table, 3));
    /* A screen no frame shows, and none at all, ask nothing. */
    asked = 0;
    rvx_rows_changed(&elsewhere.s);
    rvx_rows_changed(NULL);
    rvx_top = NULL;
    rvx_rows_changed(&named.s);
    assert(asked == 0);
    assert(ipodbt_ui_row_flags((rv_extension_handle)p, "host", NULL) == RV_OK);
}

/* Declared rows 0 to 4, with `guests` guests after declared row `after`. */
static void lay_out(u32 after, u32 guests)
{
    shown = 0;
    for (u32 i = 0; i < DECLARED; i++) {
        visible[shown++] = (int)i;
        for (u32 g = 0; i == after && g < guests; g++)
            visible[shown++] = -1;
    }
}

/* The highlighted position of the open list, as Apple's MenuView keeps it. */
static int32_t on_screen;

/* A guest after declared row `after`, at visible position `position`, is
 * shown or hidden (`on`) while its host list `s` is open, leaving
 * `guests` there, as rvx_setting_updated (menus.c) takes it: the highlight is
 * read (-1 under a context menu), the list rebuilds with a row more or less
 * and Apple puts its highlight on its first row (MenuView's reload), then the
 * row it was on is selected again. */
static void guest_changes(struct named_screen *s, u32 after, u32 guests, int on,
                          u32 position, int32_t highlight)
{
    lay_out(after, guests);
    rvx_rows_changed(&s->s);
    on_screen = 0;
    highlight = rvx_rows_moved(&s->s, position, on, highlight);
    if (highlight >= 0)
        on_screen = highlight;
}

/* The highlight stays on the row it was on when a hosted row above it, below
 * it, or itself comes or goes (iPodBT #156). */
static void test_moved(Pkg *p)
{
    static struct named_screen named = {.s = {.id = 0x71000700}};
    static struct named_screen elsewhere = {.s = {.id = 0x71000800}};
    struct row rows[DECLARED] = {0};
    struct screen d = {.id = "moved", .kind = RV_SCREEN_KIND_LIST};
    struct frame f = {.ctx = {.self = p}, .screen = &d, .native = &named.s};
    struct frame g = {.ctx = {.self = p}, .screen = &d, .native = &elsewhere.s};
    strcpy(named.s.name, "moved");
    strcpy(elsewhere.s.name, "elsewhere");
    named.s.owner = elsewhere.s.owner = p;
    d.list.rows = rows;
    d.list.count = DECLARED;
    memset(types, 0, sizeof types);
    lay_out(1, 1); /* 0, 1, guest, 2, 3, 4 */
    rvx_top = NULL;
    push(&f);
    /* On Row 1, above the guest: it stays on Row 1 both ways. */
    on_screen = 1;
    guest_changes(&named, 1, 0, 0, 2, on_screen);
    assert(on_screen == 1);
    guest_changes(&named, 1, 1, 1, 2, on_screen);
    assert(on_screen == 1);
    /* On Row 3, below it: one place up as it goes, one down as it comes. */
    on_screen = 4;
    f.selected = 4;
    guest_changes(&named, 1, 0, 0, 2, on_screen);
    assert(on_screen == 3 && f.selected == 3);
    guest_changes(&named, 1, 1, 1, 2, on_screen);
    assert(on_screen == 4 && f.selected == 4);
    /* On Row 2, in the place the guest comes to: it follows Row 2. */
    guest_changes(&named, 1, 0, 0, 2, on_screen);
    on_screen = 2;
    guest_changes(&named, 1, 1, 1, 2, on_screen);
    assert(on_screen == 3);
    /* On the guest as it hides itself: Row 2, which takes its place. */
    on_screen = 2;
    guest_changes(&named, 1, 0, 0, 2, on_screen);
    assert(on_screen == 2);
    /* The last row, hidden while highlighted: the row above it. */
    lay_out(4, 1);
    rvx_rows_changed(&named.s);
    on_screen = 5;
    f.selected = 5;
    guest_changes(&named, 4, 0, 0, 5, on_screen);
    assert(on_screen == 4 && f.selected == 4);
    /* Two guests of one setting after Row 0, the highlight on the last row:
     * menus.c shows or hides them one at a time, each a step, with the rows
     * counted as Apple's list has them after it. */
    lay_out(0, 2); /* 0, guest, guest, 1, 2, 3, 4 */
    rvx_rows_changed(&named.s);
    on_screen = 6;
    f.selected = 6;
    guest_changes(&named, 0, 1, 0, 1, on_screen);
    assert(on_screen == 5 && f.selected == 5);
    guest_changes(&named, 0, 0, 0, 1, on_screen);
    assert(on_screen == 4 && f.selected == 4);
    guest_changes(&named, 0, 1, 1, 1, on_screen);
    guest_changes(&named, 0, 2, 1, 2, on_screen);
    assert(on_screen == 6 && f.selected == 6);
    /* Under a context menu nothing is selected, and the row the list last
     * chose still moves. */
    f.selected = 4;
    on_screen = 0;
    guest_changes(&named, 1, 1, 1, 2, -1);
    assert(on_screen == 0 && f.selected == 5);
    /* The list of another screen on top, or none: nothing moves. */
    push(&g);
    f.selected = 5;
    assert(rvx_rows_moved(&named.s, 2, 0, 5) == -1 && f.selected == 5);
    rvx_top = &f;
    f.leaving = 1;
    assert(rvx_rows_moved(&named.s, 2, 0, 5) == -1 && f.selected == 5);
    rvx_top = NULL;
    assert(rvx_rows_moved(&named.s, 2, 0, 5) == -1);
    assert(rvx_rows_moved(NULL, 2, 0, 5) == -1);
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

static u32 initial(const struct context *ctx)
{
    step('I');
    return (u32)(uintptr_t)ctx->arg;
}

void rvx_native_refresh(struct frame *f)
{
    (void)f;
    step('R');
}

/* Apple's push, of a frame that may close before it returns. */
static struct frame *pushed;
static void *pushed_over;
static int closes;

static void controller_push(void *parent, void *controller)
{
    assert(controller == pushed->ctx.controller);
    pushed_over = parent;
    step('P');
    if (closes == 1)
        pushed->leaving = 1;
    else if (closes == 2)
        rvx_top = pushed->parent;
}

/* Pushes `f` and checks what was done, in order. */
static int push_steps(struct frame *f, const char *expected)
{
    static uintptr_t methods[0xd0 / 4 + 1];
    static uintptr_t *parent = methods;
    methods[0xd0 / 4] = (uintptr_t)controller_push;
    steps[0] = 0;
    pushed = f;
    pushed_over = NULL;
    f->parent = rvx_top;
    rvx_top = f;
    int there = rvx_rows_push(f, &parent);
    assert(pushed_over == &parent);
    if (strcmp(steps, expected)) {
        fprintf(stderr, "push did %s, not %s\n", steps, expected);
        abort();
    }
    rvx_top = f->parent;
    return there;
}

/* The row a screen opens on is Apple's state for it before the push, under the
 * id the screen opens with (its half-screen layout has another), and is
 * selected after it. */
static void test_push(Pkg *p)
{
    static struct named_screen named = {.s = {.id = 0x71000400}};
    int controllers[2];
    struct screen d = {.id = "open", .kind = RV_SCREEN_KIND_DYNAMIC_LIST};
    struct frame f = {.ctx = {.self = p, .arg = (void *)3, .controller = controllers},
                      .screen = &d,
                      .native = &named.s};
    struct frame under = {.ctx = {.self = p, .controller = controllers + 1},
                          .screen = &d,
                          .native = &named.s};
    dynamic_rows = 4;
    assert(push_steps(&f, "P")); /* names no row: Apple's own stays */
    d.dynamic.initial = initial;
    assert(push_steps(&f, "ISPE") && f.selected == 3 && selected_row == 3);
    assert(state_screen == 0x71000400);
    assert(!state[0] && !state[1] && state[2] == 3 && state[3] == UINT32_MAX);
    f.split = 1;
    f.ctx.arg = (void *)1;
    assert(push_steps(&f, "ISPE") && state_screen == 0x71000440);
    assert(state[2] == 1 && selected_row == 1);
    f.ctx.arg = (void *)4; /* past the rows */
    assert(push_steps(&f, "IP"));
    /* Over another frame of its screen: Apple's list reads its rows again. */
    f.ctx.arg = (void *)2;
    rvx_top = &under;
    assert(push_steps(&f, "ISPRE") && selected_row == 2 && under.covered);
    d.dynamic.initial = NULL;
    assert(push_steps(&f, "PRE") && !selected_row);
    rvx_top = NULL;
    d = (struct screen){.id = "open", .kind = RV_SCREEN_KIND_CHOICE};
    f.selected = 2;
    assert(push_steps(&f, "SPE") && state[2] == 2 && selected_row == 2);
    /* Gone, or leaving, once the push returns: nothing more is done. */
    closes = 1;
    assert(!push_steps(&f, "SP"));
    f.leaving = 0;
    closes = 2;
    assert(!push_steps(&f, "SP"));
    closes = 0;
    d.kind = RV_SCREEN_KIND_LIST;
    assert(push_steps(&f, "P"));
    d.kind = RV_SCREEN_KIND_CANVAS; /* has no rows to ask for */
    assert(push_steps(&f, "P"));
}

/* Apple's own list view gets every default type and the two of the flags. */
static void test_types(void)
{
    rvx_rows_register();
    assert(stored_type == 0x45454545 && stored_id == 0x0dad01b3);
    assert(stored[0] == 25 && stored_bytes == 4 + 25 * 12);
    for (u32 i = 0; i < 25; i++) {
        const u32 *block = stored + 1 + 3 * i;
        assert(block[0] == 4 && block[1] == 0x45454545);
        assert(block[2] == (i < 23 ? i + 2 : i + 9));
    }
}

int main(void)
{
    Pkg *p = package();
    test_types();
    test_registration(p);
    test_list(p);
    test_refresh(p);
    test_pop(p);
    test_shared(p);
    test_closing(p);
    test_failed_push(p);
    test_available(p);
    test_hosted(p);
    test_moved(p);
    test_dynamic(p);
    test_push(p);
    return 0;
}
