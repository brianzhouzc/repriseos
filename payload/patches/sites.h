/* SPDX-License-Identifier: GPL-3.0-only */

#pragma once

#define OSOS_RESOLVE_CHILD_CALL 0x082d80dc
#define OSOS_FAT_UNMOUNT_INVALIDATE_CALL 0x082d71c0

#define OSOS_RESOURCE_BLOCK_APPEND_CALL 0x0817a88c

#define OSOS_DISK_MODE_RELOAD_CALL 0x081aec20
/* MediaArtworkProvider_Stop's abort when the artwork is already unloaded. */
#define OSOS_ARTWORK_STOP_UNLOADED 0x081ac7b8
#define OSOS_SYSINFO_XML_CAPACITY 0x08147a04
#define OSOS_PREFERENCES_LOAD_CALL 0x08058808
/* Preferences call inside MediaDatabase_FlushPersistentState. */
#define OSOS_PREFERENCES_FLUSH_CALL 0x0806392c
/* The only two calls to native light sleep, both dispatched from 0x0819aaf4; the
 * first is idle sleep. */
#define OSOS_SLEEP_CALL 0x0819b32c
#define OSOS_SLEEP_REQUEST_CALL 0x0819bba8
/* The Reset All Settings confirmation; the other caller, 0x080f3cb0, keeps the
 * native reset only. */
#define OSOS_RESET_ALL_SETTINGS_CALL 0x08212844
#define OSOS_SETTINGS_ACTION_SLOT 0x089a3bf4
#define OSOS_SETTINGS_SECONDARY_ACTION_SLOT 0x089a7c3c
#define OSOS_HEAP_REGION_BASE_LITERAL 0x0804b478
#define OSOS_RUNTIME_HEAP_BASE_LITERAL 0x0807c048
#define OSOS_PANIC_ENTRY 0x0803930c
#define OSOS_ABORT_ENTRY 0x0802606c
#define OSOS_RESOURCE_INIT_CALL 0x081c7ea8
#define OSOS_UI_LOAD_EVENTS_CALL 0x081d63f8
#define OSOS_NATIVE_HEAP_BASE 0x08b3b1b0

#define OSOS_SETTINGS_PROPERTY_SLOT 0x08997b60
#define OSOS_SETTINGS_INDEXED_PROPERTY_SLOT 0x08997b7c
#define OSOS_MAIN_MENU_INDEX_CALL 0x081d2214
#define OSOS_MUSIC_MENU_INDEX_CALL 0x081dd6dc
#define OSOS_MAIN_MENU_TOGGLE_CALL 0x081d225c
#define OSOS_MUSIC_MENU_TOGGLE_CALL 0x081dd724

/* Movie and TV episode lists: primary and secondary contextual-menu vtable slots. */
#define OSOS_MOVIE_MENU_SLOT 0x089a3ac8
#define OSOS_MOVIE_SECONDARY_MENU_SLOT 0x089a7b14
#define OSOS_TV_EPISODE_MENU_SLOT 0x089a5c94
#define OSOS_TV_EPISODE_SECONDARY_MENU_SLOT 0x089aa080

#define OSOS_REFLECTION_PIXEL_ADVANCE 0x0826a898

/* Song locations outside :iPod_Control:Music:. The only caller of the library
 * importer, of the MHOD 2 handler and of the record's location store. */
#define OSOS_ITUNESDB_IMPORT_LIBRARY_CALL 0x0805d95c
#define OSOS_ITUNESDB_IMPORT_LOCATION_CALL 0x0808ae0c
#define OSOS_SONG_STORE_LOCATION_CALL 0x080da144
/* Every call to the location-to-path converter: voice memo delete, record creation
 * from a file, the media item's file request (twice) and lookup by path. The lookup
 * keeps the path it searches for at sp+0x104, beside the converter's output. */
#define OSOS_SONG_LOCATION_PATH_DELETE_CALL 0x080482a8
#define OSOS_SONG_LOCATION_PATH_CREATE_CALL 0x080cc3e0
#define OSOS_SONG_LOCATION_PATH_ITEM_CALL 0x080d804c
#define OSOS_SONG_LOCATION_PATH_ITEM_SECONDARY_CALL 0x080d8088
#define OSOS_SONG_LOCATION_PATH_LOOKUP_CALL 0x080da228
