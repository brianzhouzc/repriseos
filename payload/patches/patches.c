/* SPDX-License-Identifier: GPL-3.0-only */

#include "patch.h"
#include "native/bindings.h"
#include "patches/sites.h"

PATCH_CALL(OSOS_DISK_MODE_RELOAD_CALL, OSOS_MEDIA_DATABASE_RELOAD,
           cfw_disk_mode_reload);

/* Disk mode unloads the artwork, and its screen stops the artwork each time it is
 * shown. On Hold, or waking with the screen just off, the power controller loses the
 * disk mode event and can still put Charging over that screen. The eject takes
 * Charging away, and Apple's stop aborts. Return through the lock's release instead,
 * as it does when the artwork is already stopped. */
PATCH_WORD(OSOS_ARTWORK_STOP_UNLOADED, 0x0bf9e62b, 0x0a000001); /* beq release */

PATCH_CALL(OSOS_RESOLVE_CHILD_CALL, OSOS_FAT_LOOKUP_CHILD, cfw_reprise_lookup);
PATCH_CALL(OSOS_FAT_UNMOUNT_INVALIDATE_CALL, OSOS_FAT_INVALIDATE_VOLUME,
           cfw_reprise_invalidate_volume);

/* Song locations outside :iPod_Control:Music: */
PATCH_CALL(OSOS_ITUNESDB_IMPORT_LIBRARY_CALL, OSOS_ITUNESDB_IMPORT_LIBRARY,
           cfw_music_import_library);
PATCH_CALL(OSOS_ITUNESDB_IMPORT_LOCATION_CALL, OSOS_ITUNESDB_IMPORT_LOCATION,
           cfw_music_import_location);
PATCH_CALL(OSOS_SONG_STORE_LOCATION_CALL, OSOS_SONG_STORE_LOCATION,
           cfw_music_store_location);
PATCH_CALL(OSOS_SONG_LOCATION_PATH_DELETE_CALL, OSOS_SONG_LOCATION_PATH,
           cfw_music_location_path);
PATCH_CALL(OSOS_SONG_LOCATION_PATH_CREATE_CALL, OSOS_SONG_LOCATION_PATH,
           cfw_music_location_path);
PATCH_CALL(OSOS_SONG_LOCATION_PATH_ITEM_CALL, OSOS_SONG_LOCATION_PATH,
           cfw_music_location_path);
PATCH_CALL(OSOS_SONG_LOCATION_PATH_ITEM_SECONDARY_CALL, OSOS_SONG_LOCATION_PATH,
           cfw_music_location_path);
PATCH_CALL(OSOS_SONG_LOCATION_PATH_LOOKUP_CALL, OSOS_SONG_LOCATION_PATH,
           cfw_music_lookup_path);

/* Shared Settings hooks */
PATCH_POINTER(OSOS_SETTINGS_PROPERTY_SLOT, OSOS_SETTINGS_PROPERTY,
              cfw_settings_property);
PATCH_CALL(OSOS_PREFERENCES_LOAD_CALL, OSOS_PREFERENCES_LOAD, cfw_preferences_hook);
PATCH_CALL(OSOS_PREFERENCES_FLUSH_CALL, OSOS_PREFERENCES_FLUSH, cfw_settings_flush);
PATCH_CALL(OSOS_SLEEP_CALL, OSOS_SLEEP, cfw_sleep_hook);
PATCH_CALL(OSOS_SLEEP_REQUEST_CALL, OSOS_SLEEP, cfw_sleep_hook);
PATCH_CALL(OSOS_RESET_ALL_SETTINGS_CALL, OSOS_RESET_ALL_SETTINGS, cfw_settings_reset);
PATCH_POINTER_PAIR(OSOS_SETTINGS_ACTION_SLOT, OSOS_SETTINGS_SECONDARY_ACTION_SLOT,
                   OSOS_SETTINGS_ACTION, cfw_settings_action);

/* Reserve the payload above native BSS and stacks. */
PATCH_POINTER(OSOS_HEAP_REGION_BASE_LITERAL, OSOS_NATIVE_HEAP_BASE, __payload_limit);
PATCH_POINTER(OSOS_RUNTIME_HEAP_BASE_LITERAL, OSOS_NATIVE_HEAP_BASE, __payload_limit);

/* Panic */
PATCH_JUMP(OSOS_PANIC_ENTRY, 0xe59f1010, 0xe3a00004, cfw_panic_entry);
PATCH_JUMP(OSOS_ABORT_ENTRY, 0xe3a01000, 0xe92d4010, cfw_abort_entry);

/* Main and Music menu visibility */
PATCH_POINTER(OSOS_SETTINGS_INDEXED_PROPERTY_SLOT, OSOS_SETTINGS_INDEXED_PROPERTY,
              cfw_settings_indexed_property);
PATCH_CALL_WORD(OSOS_MAIN_MENU_INDEX_CALL, 0xe12fff31, cfw_ui_main_menu_index);
PATCH_CALL_WORD(OSOS_MUSIC_MENU_INDEX_CALL, 0xe12fff31, cfw_ui_music_menu_index);
PATCH_CALL(OSOS_MAIN_MENU_TOGGLE_CALL, OSOS_MAIN_MENU_TOGGLE, cfw_ui_main_menu_toggle);
PATCH_CALL(OSOS_MUSIC_MENU_TOGGLE_CALL, OSOS_MUSIC_MENU_TOGGLE,
           cfw_ui_music_menu_toggle);

/* Resources */
PATCH_CALL(OSOS_RESOURCE_BLOCK_APPEND_CALL, OSOS_RESOURCE_BLOCK_APPEND,
           cfw_ui_append_resource_block);
PATCH_CALL(OSOS_UI_LOAD_EVENTS_CALL, OSOS_UI_LOAD_LAYOUT_EVENTS, cfw_ui_load_events);
PATCH_CALL(OSOS_RESOURCE_INIT_CALL, OSOS_RESOURCE_BANK_INIT_OVERRIDES,
           cfw_resource_hook);

/* Movies and TV episodes have no native contextual menu. */
PATCH_POINTER_PAIR(OSOS_MOVIE_MENU_SLOT, OSOS_MOVIE_SECONDARY_MENU_SLOT,
                   OSOS_LIST_NO_CONTEXT_MENU, cfw_movie_menu);
PATCH_POINTER_PAIR(OSOS_TV_EPISODE_MENU_SLOT, OSOS_TV_EPISODE_SECONDARY_MENU_SLOT,
                   OSOS_LIST_NO_CONTEXT_MENU, cfw_tv_episode_menu);

/* The reflection row starts with a uint16_t width and skips an empty row.
 * Count down directly. Each subsequent pixel can reuse the row's 1.0 stack
 * constant and still passes through Apple's blend call. */
PATCH_WORD(OSOS_REFLECTION_PIXEL_ADVANCE, 0xe2470001, 0xe2577001); /* subs r7, r7, #1 */
PATCH_WORD(OSOS_REFLECTION_PIXEL_ADVANCE + 4, 0xe1a07800,
           0x1afffff8); /* bne pixel load */
PATCH_WORD(OSOS_REFLECTION_PIXEL_ADVANCE + 8, 0xe1a07827, 0xea000001); /* b row end */

/* Codec entries can push SysInfoExtended past 0x3500 bytes. Reserve 16 KiB
 * up front to cover the full retry range without replacing the XML buffer. */
PATCH_WORD(OSOS_SYSINFO_XML_CAPACITY, 0xe3a01c35, 0xe3a01901);
