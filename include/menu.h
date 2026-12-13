// In-game settings menu for the gyro-aim plugin.
//
// A PS4 plugin cannot draw into the game's frame buffer, so the menu is
// "rendered" with system notifications (toasts) and the lightbar: the
// lightbar turns magenta while the menu is open, and the currently
// selected item + value is shown as a notification each time it changes.
// While the menu is open ALL controller input is hidden from the game.
//
// Controls (while open):
//   D-pad UP / DOWN      select item
//   D-pad LEFT / RIGHT   change value (hold = auto-repeat, then faster)
//   CROSS                toggle on/off items, run actions, or reset a
//                        numeric value to its default
//   SQUARE               save current settings to gyroaim.ini
//   CIRCLE / TRIANGLE    close the menu
// Open with the MenuButtons combo (default R1 + LEFT).
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "pad.h"

// Call once from plugin_load, after the profile has been loaded.
// ini_path: config file to save to / reload from. title_id: used as the
// per-game section name when saving (may be NULL or empty).
void menu_init(const char* ini_path, const char* title_id);

// Called for every pad sample from gyro_process_sample(). Returns true if
// the menu consumed the sample (pData has already been neutralized and the
// caller must skip the rest of its processing for it).
bool menu_process_sample(int32_t handle, ScePadData* pData);

bool menu_is_open(void);
