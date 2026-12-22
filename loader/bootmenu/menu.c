/* The bootloader's menu of systems, drawn with the built-in font.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "menu.h"
#include "config.h"
#include "ata.h"
#include "button.h"
#include "font.h"
#include "kernel.h"
#include "lcd.h"
#include "power.h"
#include <string.h>

#define ROW_TOP 64
#define ROW_HEIGHT 40
#define MARGIN 20
/* The driver sends 24 wheel events a turn. */
#define EVENTS_PER_ROW 3
#define IDLE_TICKS (60 * HZ)

int boot_menu_move(const struct boot_entry *entries, int count, int from, int step)
{
    for (int i = from + step; i >= 0 && i < count; i += step)
        if (!entries[i].reason)
            return i;
    return from;
}

bool boot_menu_label(char out[BOOT_MENU_LABEL + 1], const char *text, size_t length)
{
    size_t start = 0, used = 0;
    if (length >= 3 && !memcmp(text, "\xef\xbb\xbf", 3))
        start = 3;
    while (start < length && text[start] == ' ')
        start++;
    for (size_t i = start; i < length && used < BOOT_MENU_LABEL; i++) {
        unsigned char c = text[i];
        if (c == '\0' || c == '\r' || c == '\n')
            break;
        out[used++] = c >= ' ' && c < 0x7f ? c : '?';
    }
    while (used && out[used - 1] == ' ')
        used--;
    out[used] = '\0';
    return used != 0;
}

static void draw_text(const char *text, int x, int y, int scale, unsigned color)
{
    struct font *font = font_get(FONT_SYSFIXED);
    lcd_set_foreground(color);
    for (; *text; text++, x += SYSFONT_WIDTH * scale) {
        const unsigned char *bits = font_get_bits(font, (unsigned char)*text);
        for (int i = 0; i < SYSFONT_WIDTH * SYSFONT_HEIGHT; i++) {
            int column = i % SYSFONT_WIDTH, row = i / SYSFONT_WIDTH;
            if (bits[column] >> row & 1)
                lcd_fillrect(x + column * scale, y + row * scale, scale, scale);
        }
    }
}

static void draw(const struct boot_entry *entries, int count, const char *notice,
                 int selected)
{
    lcd_clear_display();
    draw_text("Start", MARGIN, 16, 3, LCD_WHITE);
    if (notice)
        draw_text(notice, MARGIN, 46, 1, LCD_RGBPACK(255, 200, 0));
    for (int i = 0; i < count; i++) {
        const struct boot_entry *entry = entries + i;
        int y = ROW_TOP + i * ROW_HEIGHT;
        if (i == selected) {
            lcd_set_foreground(LCD_RGBPACK(0, 100, 220));
            lcd_fillrect(0, y, LCD_WIDTH, ROW_HEIGHT);
        }
        draw_text(entry->label, MARGIN, y + (entry->reason ? 6 : 12), 2,
                  entry->reason ? LCD_RGBPACK(120, 120, 120) : LCD_WHITE);
        if (entry->reason)
            draw_text(entry->reason, MARGIN, y + 26, 1, LCD_RGBPACK(120, 120, 120));
    }
    draw_text("Wheel: choose    Center: start", MARGIN, LCD_HEIGHT - 20, 1,
              LCD_RGBPACK(170, 170, 170));
    lcd_update();
}

/* Switch off at the deadline. Input and external power put it a minute away. */
static void check_idle(long *deadline, bool input)
{
    if (input || power_input_status() != POWER_INPUT_NONE)
        *deadline = current_tick + IDLE_TICKS;
    else if (TIME_AFTER(current_tick, *deadline)) {
        ata_sleepnow();
        power_off();
    }
}

int boot_menu_run(const struct boot_entry *entries, int count, const char *notice)
{
    int selected = boot_menu_move(entries, count, -1, 1), turned = 0;
    draw(entries, count, notice, selected);

    /* The press that opened the menu does not choose. */
    long deadline = current_tick + IDLE_TICKS;
    while (button_status() != BUTTON_NONE) {
        check_idle(&deadline, false);
        sleep(HZ / 50);
    }
    button_clear_queue();

    while (1) {
        int button = button_get_w_tmo(HZ);
        /* A button that stays down, in a pocket for example, is no input. */
        bool wheel = button & (BUTTON_SCROLL_FWD | BUTTON_SCROLL_BACK);
        check_idle(&deadline,
                   button != BUTTON_NONE && (wheel || !(button & BUTTON_REPEAT)));

        int step = 0;
        switch (button & ~BUTTON_REPEAT) {
        case BUTTON_SCROLL_FWD:
            step = 1;
            break;
        case BUTTON_SCROLL_BACK:
            step = -1;
            break;
        case BUTTON_SELECT | BUTTON_REL:
            if (selected >= 0)
                return selected;
            break;
        }
        if (!step)
            continue;
        turned = turned * step > 0 ? turned + step : step;
        if (turned * step < EVENTS_PER_ROW)
            continue;
        turned = 0;
        int next = boot_menu_move(entries, count, selected, step);
        if (next != selected) {
            selected = next;
            draw(entries, count, notice, selected);
        }
    }
}
