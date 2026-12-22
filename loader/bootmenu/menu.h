/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef CFW_BOOTMENU_MENU_H
#define CFW_BOOTMENU_MENU_H

#include <stdbool.h>
#include <stddef.h>

/* Characters of a label that fit on a row. */
#define BOOT_MENU_LABEL 22

/* reason says why an entry cannot be started; NULL when it can. */
struct boot_entry {
    const char *label, *reason;
};

/* The entry `step` rows from `from`, passing over those that cannot be started.
 * Stays at `from` when there is none that way. */
int boot_menu_move(const struct boot_entry *entries, int count, int from, int step);

/* Copy the first line of `length` bytes of text as a label: printable ASCII, other
 * bytes as '?', without spaces around it. False when nothing is left. */
bool boot_menu_label(char out[BOOT_MENU_LABEL + 1], const char *text, size_t length);

/* Show the entries and return the one chosen with the center button. notice is a
 * line above them, or NULL. Powers off after a minute without input on battery. */
int boot_menu_run(const struct boot_entry *entries, int count, const char *notice);
#endif
