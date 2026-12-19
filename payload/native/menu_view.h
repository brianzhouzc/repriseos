/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

/* OSOS 2.0.5 MenuView and MenuList code and fields the row flags use
 * (payload/menu_rows.c). Native entries use ARM state. */

/* MenuView methods. Four MenuView classes share them: their vtables hold the
 * same entries in the slots below. */
#define OSOS_MENU_VIEW_MOVE 0x0827c4cc
#define OSOS_MENU_VIEW_SELECT 0x0827c518
#define OSOS_MENU_VIEW_DRAW_ROW 0x0827c6f4
#define OSOS_MENU_VIEW_GROUP_MOVE 0x0827cc00
/* MoveUp and MoveDown by n rows (vtable +0x1ac, +0x1b0): Move's halves, and
 * what MenuView's key handler (0827ca88) calls for Up and Down (UI keys 0x57
 * and 0x58), a remote's arrows among them. */
#define OSOS_MENU_VIEW_MOVE_UP 0x0827d27c
#define OSOS_MENU_VIEW_MOVE_DOWN 0x0827d588
#define OSOS_MENU_VIEW_INVALIDATE_ROW 0x0827df18
#define OSOS_MENU_VIEW_DAMAGE_ALL 0x08265628
#define OSOS_MENU_VIEW_SELECTION 0x0829d298

#define OSOS_MENU_VIEW_0_SELECT_SLOT 0x08989540
#define OSOS_MENU_VIEW_0_DRAW_SLOT 0x0898957c
#define OSOS_MENU_VIEW_0_INVALIDATE_SLOT 0x08989580
#define OSOS_MENU_VIEW_0_MOVE_UP_SLOT 0x0898955c
#define OSOS_MENU_VIEW_0_MOVE_DOWN_SLOT 0x08989560
#define OSOS_MENU_VIEW_0_MOVE_SLOT 0x08989594
#define OSOS_MENU_VIEW_0_GROUP_MOVE_SLOT 0x089895a0
#define OSOS_MENU_VIEW_1_SELECT_SLOT 0x08994664
#define OSOS_MENU_VIEW_1_DRAW_SLOT 0x089946a0
#define OSOS_MENU_VIEW_1_INVALIDATE_SLOT 0x089946a4
#define OSOS_MENU_VIEW_1_MOVE_UP_SLOT 0x08994680
#define OSOS_MENU_VIEW_1_MOVE_DOWN_SLOT 0x08994684
#define OSOS_MENU_VIEW_1_MOVE_SLOT 0x089946b8
#define OSOS_MENU_VIEW_1_GROUP_MOVE_SLOT 0x089946c4
#define OSOS_MENU_VIEW_2_SELECT_SLOT 0x089ae8d4
#define OSOS_MENU_VIEW_2_DRAW_SLOT 0x089ae910
#define OSOS_MENU_VIEW_2_INVALIDATE_SLOT 0x089ae914
#define OSOS_MENU_VIEW_2_MOVE_UP_SLOT 0x089ae8f0
#define OSOS_MENU_VIEW_2_MOVE_DOWN_SLOT 0x089ae8f4
#define OSOS_MENU_VIEW_2_MOVE_SLOT 0x089ae928
#define OSOS_MENU_VIEW_2_GROUP_MOVE_SLOT 0x089ae934
#define OSOS_MENU_VIEW_3_SELECT_SLOT 0x089aeb48
#define OSOS_MENU_VIEW_3_DRAW_SLOT 0x089aeb84
#define OSOS_MENU_VIEW_3_INVALIDATE_SLOT 0x089aeb88
#define OSOS_MENU_VIEW_3_MOVE_UP_SLOT 0x089aeb64
#define OSOS_MENU_VIEW_3_MOVE_DOWN_SLOT 0x089aeb68
#define OSOS_MENU_VIEW_3_MOVE_SLOT 0x089aeb9c
#define OSOS_MENU_VIEW_3_GROUP_MOVE_SLOT 0x089aeba8

/* MenuView fields and methods. +0x104 is the row count MenuView::SetCount
 * (0827ac9c) writes; +0x164 is a method slot, not a count. */
#define OSOS_MENU_VIEW_SOURCE 0x38
#define OSOS_MENU_VIEW_ROW 0xec     /* the ordinary row template */
#define OSOS_MENU_VIEW_ALT_ROW 0xf0 /* the alternate row template */
#define OSOS_MENU_VIEW_FIRST 0x100
#define OSOS_MENU_VIEW_COUNT 0x104
#define OSOS_MENU_VIEW_SHOW_SELECTION_SLOT 0x174
/* Scrolls row `index` into view (0827d664): its rectangle in the parent's
 * space, aligned to whole rows, through the parent's +0x148. */
#define OSOS_MENU_VIEW_SCROLL_TO_ROW_SLOT 0x1a0

/* View fields and methods. */
#define OSOS_VIEW_PARENT 0x34
#define OSOS_VIEW_FLAGS 0x48
#define OSOS_VIEW_TOP 0x80
#define OSOS_VIEW_LEFT 0x84
#define OSOS_VIEW_BOTTOM 0x88
#define OSOS_VIEW_RIGHT 0x8c
#define OSOS_VIEW_UPDATE_SLOT 0xd8

/* MenuList, the model behind a MenuView: Object_GetInterface 6 of its source. */
#define OSOS_MENU_LIST_INTERFACE 6
#define OSOS_MENU_LIST_VTABLE 0x08992c70
#define OSOS_MENU_LIST_QUERY_SLOT 0x08992cf0
#define OSOS_MENU_LIST_QUERY 0x08194ecc /* MenuList_GetRowProperty */
#define OSOS_MENU_LIST_REFERENCE 0x18 /* ResourceBlockList; +0x0c: the ITEM table id */
#define OSOS_MENU_LIST_REFERENCE_ID 0x0c

/* View::Draw: its entry, the two words it starts with and where it goes on. */
#define OSOS_VIEW_DRAW_ENTRY 0x0826576c
#define OSOS_VIEW_DRAW_CONTINUE 0x08265774
#define OSOS_VIEW_DRAW_WORD_0 0xe92d4010 /* push {r4, lr} */
#define OSOS_VIEW_DRAW_WORD_1 0xe1a04000 /* mov r4, r0 */

/* MenuList's one call that builds the type-12 row provider, before any row is
 * built, and the provider registry it fills: 34 slots, 32 and 33 free in this
 * firmware. Slot 5 is the submenu row's. */
#define OSOS_MENU_PROVIDER_CONSTRUCTOR_CALL 0x081955d8
#define OSOS_MENU_PROVIDER_CONSTRUCTOR 0x0821f5c8
#define OSOS_MENU_PROVIDER_SLOTS 0x08ae0318
#define OSOS_MENU_PROVIDER_SUBMENU 5
#define OSOS_MENU_PROVIDER_BYTES 0x184
#define OSOS_MENU_PROVIDER_FONT 0x20
#define OSOS_MENU_PROVIDER_DISCLOSURES 0x90
#define OSOS_MENU_PROVIDER_DISCLOSURES_END 0xa8
#define OSOS_MENU_PROVIDER_SLOT_BYTE 0xb4
#define OSOS_MENU_PROVIDER_TYPE 0xb8
/* The literal holding the Font descriptor of stock types 6 and 7's second
 * line; the theme fills it in. */
#define OSOS_MENU_SMALL_FONT_LITERAL 0x0822b958

#define OSOS_GRAPHICS_FILL_RECT 0x0825ae34
#define OSOS_GRAPHICS_DESTROY 0x0825b038
