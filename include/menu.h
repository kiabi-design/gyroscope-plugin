// In-game settings menu for the gyro-aim plugin.
//
// The menu is drawn on screen by overlay.c (when MenuRender = overlay and
// the game's frame buffers are supported) or shown as PS4 notifications
// (fallback / default). Either way the game KEEPS RUNNING while the menu is
// open: every button still reaches the game except the ones the menu
// captures -- the D-pad plus the configured select and back buttons.
// Gyro aiming keeps working too, so you can tune it live.
//
// Controls (while open):
//   D-pad UP / DOWN      select item
//   D-pad LEFT / RIGHT   change value (hold = auto-repeat, then faster)
//   SELECT button        toggle on/off items, run actions, reset a number
//                        to its default (MenuSelectButtons, default TOUCH_PAD)
//   BACK button          close the menu (MenuBackButtons, default OPTIONS)
// Open with the MenuButtons combo (default R1 + LEFT).
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "pad.h"

#define MENU_VIEW_MAX_ITEMS 24

typedef struct MenuViewItem {
    char label[40];
    char value[40];
    bool is_action;     // no editable value (shown as a button)
} MenuViewItem;

// Snapshot of what should currently be on screen (consumed by overlay.c).
typedef struct MenuView {
    bool open;
    bool unsaved;
    int count;
    int selected;
    MenuViewItem items[MENU_VIEW_MAX_ITEMS];
    char status[72];    // transient message ("Saved ..."), empty if none
    char hint[96];      // button legend for the footer
} MenuView;

// Call once from plugin_load, after the profile has been loaded.
// ini_path: config file to save to / reload from. title_id: used as the
// per-game section name when saving (may be NULL or empty).
void menu_init(const char* ini_path, const char* title_id);

// Called for every pad sample from gyro_process_sample(), BEFORE the gyro
// logic. Edits pData->buttons in place (hides captured buttons from the
// game while the menu is open). Returns true if the menu is open.
bool menu_process_sample(int32_t handle, ScePadData* pData);

bool menu_is_open(void);

// Fills *out with the current menu contents. Safe to call from another
// thread (the overlay renderer); values may be momentarily stale.
void menu_get_view(MenuView* out);
// Increases on every visible change (open/close/navigate/edit/status).
uint32_t menu_view_version(void);
