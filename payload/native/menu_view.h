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
#define OSOS_MENU_VIEW_INVALIDATE_ROW 0x0827df18
#define OSOS_MENU_VIEW_DAMAGE_ALL 0x08265628
#define OSOS_MENU_VIEW_SELECTION 0x0829d298

#define OSOS_MENU_VIEW_0_SELECT_SLOT 0x08989540
#define OSOS_MENU_VIEW_0_DRAW_SLOT 0x0898957c
#define OSOS_MENU_VIEW_0_INVALIDATE_SLOT 0x08989580
#define OSOS_MENU_VIEW_0_MOVE_SLOT 0x08989594
#define OSOS_MENU_VIEW_0_GROUP_MOVE_SLOT 0x089895a0
#define OSOS_MENU_VIEW_1_SELECT_SLOT 0x08994664
#define OSOS_MENU_VIEW_1_DRAW_SLOT 0x089946a0
#define OSOS_MENU_VIEW_1_INVALIDATE_SLOT 0x089946a4
#define OSOS_MENU_VIEW_1_MOVE_SLOT 0x089946b8
#define OSOS_MENU_VIEW_1_GROUP_MOVE_SLOT 0x089946c4
#define OSOS_MENU_VIEW_2_SELECT_SLOT 0x089ae8d4
#define OSOS_MENU_VIEW_2_DRAW_SLOT 0x089ae910
#define OSOS_MENU_VIEW_2_INVALIDATE_SLOT 0x089ae914
#define OSOS_MENU_VIEW_2_MOVE_SLOT 0x089ae928
#define OSOS_MENU_VIEW_2_GROUP_MOVE_SLOT 0x089ae934
#define OSOS_MENU_VIEW_3_SELECT_SLOT 0x089aeb48
#define OSOS_MENU_VIEW_3_DRAW_SLOT 0x089aeb84
#define OSOS_MENU_VIEW_3_INVALIDATE_SLOT 0x089aeb88
#define OSOS_MENU_VIEW_3_MOVE_SLOT 0x089aeb9c
#define OSOS_MENU_VIEW_3_GROUP_MOVE_SLOT 0x089aeba8

/* MenuView fields and methods. +0x104 is the row count MenuView::SetCount
 * (0827ac9c) writes; +0x164 is a method slot, not a count. */
#define OSOS_MENU_VIEW_SOURCE 0x38
#define OSOS_MENU_VIEW_ROW 0xec /* the ordinary row template */
#define OSOS_MENU_VIEW_FIRST 0x100
#define OSOS_MENU_VIEW_COUNT 0x104
#define OSOS_MENU_VIEW_SHOW_SELECTION_SLOT 0x174

/* View fields. */
#define OSOS_VIEW_TOP 0x80
#define OSOS_VIEW_BOTTOM 0x88

/* MenuList, the model behind a MenuView: Object_GetInterface 6 of its source. */
#define OSOS_MENU_LIST_INTERFACE 6
#define OSOS_MENU_LIST_VTABLE 0x08992c70
#define OSOS_MENU_LIST_QUERY_SLOT 0x08992cf0
#define OSOS_MENU_LIST_QUERY 0x08194ecc /* MenuList_GetRowProperty */
#define OSOS_MENU_LIST_REFERENCE 0x18 /* ResourceBlockList; +0x0c: the ITEM table id */
#define OSOS_MENU_LIST_REFERENCE_ID 0x0c
