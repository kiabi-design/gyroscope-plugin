// In-game settings menu for the gyro-aim plugin. See menu.h for the
// player-facing description and controls.
//
// Design notes
// ------------
// * Rendering: a GoldHEN plugin has no safe way to draw into the game's
//   frame buffer, so the menu is shown through system notifications (via
//   platform_notify) plus lightbar color. Notifications are throttled
//   (leading + trailing edge) so holding LEFT/RIGHT doesn't flood the
//   notification queue; the last value always gets shown.
// * Input isolation: while the menu is open every sample is neutralized
//   (buttons = 0, both sticks centered, L2/R2 = 0, no touches) so the game
//   cannot react to menu navigation. After closing, input stays neutralized
//   until all buttons have been released once (or a short timeout), so the
//   button used to close the menu doesn't leak into the game either.
//   The very first sample(s) of the open combo (e.g. R1 pressed a few ms
//   before LEFT) are seen by the game -- unavoidable without delaying all
//   input; pick a combo whose buttons are harmless in your games.
// * Edits are applied LIVE (gyro_set_profile on every change) so the effect
//   can be tried immediately after closing the menu. They are only written
//   to gyroaim.ini when the player asks (SQUARE or the "Save" item).
// * Timing uses platform_time_ms(), never sample counts, so hold-to-repeat
//   feels the same whether the game polls at 60 Hz or the pad reports at
//   250 Hz.
#include "menu.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "gyro.h"
#include "gyro_common.h"
#include "platform.h"

#define MENU_REPEAT_DELAY_MS 350       // hold time before auto-repeat starts
#define MENU_REPEAT_INTERVAL_MS 70     // auto-repeat period
#define MENU_FAST_AFTER_REPEATS 12     // after this many repeats, step x5
#define MENU_FAST_MULT 5
#define MENU_NOTIFY_MIN_INTERVAL_MS 600  // min gap between item toasts
#define MENU_RELEASE_TIMEOUT_MS 1500   // max time input stays masked after close

#define MENU_DIR_BUTTONS (SCE_PAD_BUTTON_UP | SCE_PAD_BUTTON_DOWN | SCE_PAD_BUTTON_LEFT | SCE_PAD_BUTTON_RIGHT)
#define MENU_LIGHTBAR_R 200
#define MENU_LIGHTBAR_G 0
#define MENU_LIGHTBAR_B 255

typedef enum ItemKind { K_BOOL, K_FLOAT, K_INT, K_SCOPE, K_ACTION } ItemKind;
typedef enum ItemAction { A_NONE, A_RECAL, A_SAVE, A_RELOAD } ItemAction;

typedef struct MenuItem {
    const char* label;
    const char* key;     // gyroaim.ini key (NULL for scope/actions)
    ItemKind kind;
    size_t offset;       // offsetof(GyroProfile, member)
    float min, max, step;
    const char* fmt;     // printf format for K_FLOAT display
    ItemAction action;
} MenuItem;

#define M_BOOL(lbl, key, member) \
    { lbl, key, K_BOOL, offsetof(GyroProfile, member), 0, 0, 0, NULL, A_NONE }
#define M_FLOAT(lbl, key, member, mn, mx, st, f) \
    { lbl, key, K_FLOAT, offsetof(GyroProfile, member), mn, mx, st, f, A_NONE }
#define M_INT(lbl, key, member, mn, mx, st) \
    { lbl, key, K_INT, offsetof(GyroProfile, member), mn, mx, st, NULL, A_NONE }
#define M_ACTION(lbl, act) \
    { lbl, NULL, K_ACTION, 0, 0, 0, 0, NULL, act }

static const MenuItem kItems[] = {
    M_BOOL("Gyro aim", "Enabled", enabled),
    M_BOOL("Invert horizontal (X)", "InvertX", invert_x),
    M_BOOL("Invert vertical (Y)", "InvertY", invert_y),
    M_FLOAT("Speed horizontal", "SensitivityH", sensitivity_h, 0.05f, 5.0f, 0.05f, "%.2f"),
    M_FLOAT("Speed vertical", "SensitivityV", sensitivity_v, 0.05f, 5.0f, 0.05f, "%.2f"),
    M_FLOAT("Dead zone", "DeadZone", dead_zone, 0.0f, 0.20f, 0.002f, "%.3f"),
    M_INT("Dead zone bias", "DeadZoneBias", dead_zone_bias, 0, 60, 1),
    M_FLOAT("Smoothing (1.00 = off)", "LowPassAlpha", lowpass_alpha, 0.05f, 1.0f, 0.05f, "%.2f"),
    M_FLOAT("Damping", "DampingFactor", damping_factor, 0.0f, 1.0f, 0.02f, "%.2f"),
    M_FLOAT("Saturation", "SaturationStrength", saturation_strength, 0.5f, 8.0f, 0.25f, "%.2f"),
    M_BOOL("Yaw from Z axis", "YawFromZ", yaw_from_z),
    M_FLOAT("Yaw tilt weight", "YawTiltWeight", yaw_tilt_weight, 0.0f, 1.0f, 0.05f, "%.2f"),
    M_INT("L2 trigger threshold", "TriggerThreshold", trigger_threshold, 1, 255, 5),
    M_BOOL("Gyro drift correction", "DriftCorrectionEnabled", drift_correction_enabled),
    M_BOOL("Stick drift correction", "StickDriftCorrectionEnabled", stick_drift_correction_enabled),
    M_ACTION("Recalibrate gyro", A_RECAL),
    { "Save target", NULL, K_SCOPE, 0, 0, 0, 0, NULL, A_NONE },
    M_ACTION("Save to gyroaim.ini", A_SAVE),
    M_ACTION("Reload from gyroaim.ini", A_RELOAD),
};
#define ITEM_COUNT ((int)(sizeof(kItems) / sizeof(kItems[0])))

// ---- state ------------------------------------------------------------
static char g_ini_path[160];
static char g_title_id[32];

static bool g_open = false;
static int32_t g_handle = -1;           // pad that opened the menu
static GyroProfile g_p;                 // working copy while open
static int g_sel = 0;
static bool g_scope_all = false;        // save target: false = this game
static bool g_unsaved = false;
static bool g_recal_on_close = false;
static bool g_backup_done = false;

static bool g_prev_combo = false;       // open-combo edge detector
static bool g_wait_release = false;     // masking input after close
static uint32_t g_wait_start = 0;

static uint32_t g_armed = 0;            // buttons allowed to act (released
                                        // at least once since opening)
static uint32_t g_prev_eff = 0;
static uint32_t g_hold_btn = 0;
static uint32_t g_next_repeat = 0;
static int g_repeat_n = 0;

static bool g_notify_pending = false;
static uint32_t g_last_notify_ms = 0;
static bool g_notified_once = false;

// ---- helpers ----------------------------------------------------------
// Full neutralization: zeros everything (for post-close masking to prevent leaks).
static void neutralize(ScePadData* pData) {
    pData->buttons = 0;
    pData->leftStick.x = 128;
    pData->leftStick.y = 128;
    pData->rightStick.x = 128;
    pData->rightStick.y = 128;
    pData->analogButtons.l2 = 0;
    pData->analogButtons.r2 = 0;
    pData->touchData.touchNum = 0;
}

// Menu-only neutralization: zero out ONLY buttons used by the menu UI,
// leave sticks, triggers, gyro data, and all other buttons untouched
// so the player can live-test gyro aim while the menu is open.
static void neutralize_menu_only(ScePadData* pData) {
    // Buttons intercepted by menu: D-pad, Cross, Square, Circle, Triangle
    // (R1/Left are the open combo; they're already masked via g_armed logic)
    static const uint32_t MENU_BUTTON_MASK =
        SCE_PAD_BUTTON_UP
      | SCE_PAD_BUTTON_DOWN
      | SCE_PAD_BUTTON_LEFT
      | SCE_PAD_BUTTON_RIGHT
      | SCE_PAD_BUTTON_CROSS
      | SCE_PAD_BUTTON_SQUARE
      | SCE_PAD_BUTTON_CIRCLE
      | SCE_PAD_BUTTON_TRIANGLE;

    pData->buttons &= ~MENU_BUTTON_MASK;
    // DO NOT touch: leftStick, rightStick, analogButtons.l2/r2, angularVelocity,
    // acceleration, touchData -- let gyro aim and normal gameplay continue.
}

static float snap_clamp(float v, float step, float lo, float hi) {
    if (step > 0.0f) v = roundf(v / step) * step;
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    return v;
}

static void notify_now(uint32_t now, const char* text) {
    platform_notify(text);
    g_last_notify_ms = now;
    g_notified_once = true;
}

static void format_item(int idx, char* out, size_t n) {
    const MenuItem* it = &kItems[idx];
    const uint8_t* base = (const uint8_t*)&g_p;
    switch (it->kind) {
        case K_BOOL:
            snprintf(out, n, "%s: %s", it->label, *(const bool*)(base + it->offset) ? "ON" : "OFF");
            break;
        case K_FLOAT: {
            char val[24];
            snprintf(val, sizeof(val), it->fmt, (double)*(const float*)(base + it->offset));
            snprintf(out, n, "%s: %s", it->label, val);
            break;
        }
        case K_INT:
            snprintf(out, n, "%s: %d", it->label, *(const int*)(base + it->offset));
            break;
        case K_SCOPE:
            if (g_scope_all) {
                snprintf(out, n, "%s: ALL games [default]", it->label);
            } else if (g_title_id[0] != '\0') {
                snprintf(out, n, "%s: this game [%s]", it->label, g_title_id);
            } else {
                snprintf(out, n, "%s: this game (no title id -> [default])", it->label);
            }
            break;
        case K_ACTION:
        default:
            snprintf(out, n, "[X] %s", it->label);
            break;
    }
}

static void flush_notify(uint32_t now) {
    if (!g_notify_pending) return;
    if (g_notified_once && (uint32_t)(now - g_last_notify_ms) < MENU_NOTIFY_MIN_INTERVAL_MS) return;
    char line[96];
    char text[160];
    format_item(g_sel, line, sizeof(line));
    snprintf(text, sizeof(text), "GYRO MENU %d/%d%s\n%s", g_sel + 1, ITEM_COUNT,
             g_unsaved ? " *" : "", line);
    g_notify_pending = false;
    notify_now(now, text);
}

static void apply_live(void) {
    gyro_set_profile(&g_p);
    g_unsaved = true;
}

static void adjust_value(int dir, int mult) {
    const MenuItem* it = &kItems[g_sel];
    uint8_t* base = (uint8_t*)&g_p;
    switch (it->kind) {
        case K_BOOL:
            *(bool*)(base + it->offset) = (dir > 0);   // LEFT = off, RIGHT = on
            apply_live();
            break;
        case K_FLOAT: {
            float* v = (float*)(base + it->offset);
            *v = snap_clamp(*v + (float)(dir * mult) * it->step, it->step, it->min, it->max);
            apply_live();
            break;
        }
        case K_INT: {
            int* v = (int*)(base + it->offset);
            int step = (int)it->step;
            if (step < 1) step = 1;
            int nv = *v + dir * mult * step;
            if (nv < (int)it->min) nv = (int)it->min;
            if (nv > (int)it->max) nv = (int)it->max;
            *v = nv;
            apply_live();
            break;
        }
        case K_SCOPE:
            g_scope_all = (dir > 0);                    // LEFT = this game, RIGHT = all
            break;
        case K_ACTION:
        default:
            break;
    }
}

static void reset_item_to_default(void) {
    const MenuItem* it = &kItems[g_sel];
    GyroProfile d;
    gyro_profile_set_defaults(&d);
    const uint8_t* src = (const uint8_t*)&d;
    uint8_t* dst = (uint8_t*)&g_p;
    if (it->kind == K_FLOAT) {
        *(float*)(dst + it->offset) = *(const float*)(src + it->offset);
    } else if (it->kind == K_INT) {
        *(int*)(dst + it->offset) = *(const int*)(src + it->offset);
    } else {
        return;
    }
    apply_live();
}

// ---- save / reload ------------------------------------------------------
static void backup_once(void) {
    if (g_backup_done) return;
    g_backup_done = true;
    char bak[200];
    snprintf(bak, sizeof(bak), "%s.menu.bak", g_ini_path);
    FILE* in = fopen(g_ini_path, "rb");
    if (in == NULL) return;
    FILE* out = fopen(bak, "wb");
    if (out == NULL) {
        fclose(in);
        return;
    }
    char buf[512];
    size_t got;
    while ((got = fread(buf, 1, sizeof(buf), in)) > 0) {
        fwrite(buf, 1, got, out);
    }
    fclose(in);
    fclose(out);
}

static void value_to_text(const MenuItem* it, char* out, size_t n) {
    const uint8_t* base = (const uint8_t*)&g_p;
    if (it->kind == K_BOOL) {
        snprintf(out, n, "%s", *(const bool*)(base + it->offset) ? "true" : "false");
    } else if (it->kind == K_FLOAT) {
        snprintf(out, n, "%.4f", (double)*(const float*)(base + it->offset));
    } else {
        snprintf(out, n, "%d", *(const int*)(base + it->offset));
    }
}

static bool save_to_ini(void) {
    ini_table_s* table = ini_table_create();
    if (table == NULL) return false;
    // A missing file is fine -- we just create it.
    bool existed = ini_table_read_from_file(table, g_ini_path);
    if (existed) backup_once();

    const char* section = (!g_scope_all && g_title_id[0] != '\0') ? g_title_id : "default";
    bool has_title_section = (g_title_id[0] != '\0') && (_ini_section_find(table, g_title_id) != NULL);

    for (int i = 0; i < ITEM_COUNT; i++) {
        const MenuItem* it = &kItems[i];
        if (it->key == NULL) continue;
        char val[32];
        value_to_text(it, val, sizeof(val));
        ini_table_create_entry(table, section, it->key, val);
        // Saving for ALL games: a per-title override of the same key would
        // keep winning over [default] on the next load and make the save
        // look like it did nothing for this game. Keep it in sync.
        if (g_scope_all && has_title_section && ini_table_check_entry(table, g_title_id, it->key)) {
            ini_table_create_entry(table, g_title_id, it->key, val);
        }
    }

    bool ok = ini_table_write_to_file(table, g_ini_path);
    ini_table_destroy(table);
    return ok;
}

static void do_save(uint32_t now) {
    bool ok = save_to_ini();
    char text[160];
    if (ok) {
        g_unsaved = false;
        const char* target = (!g_scope_all && g_title_id[0] != '\0') ? g_title_id : "default";
        snprintf(text, sizeof(text), "GYRO MENU\nSaved to gyroaim.ini [%s]", target);
    } else {
        snprintf(text, sizeof(text), "GYRO MENU\nSAVE FAILED - cannot write gyroaim.ini");
    }
    notify_now(now, text);
    g_notify_pending = true;   // re-show the selected item afterwards
}

static void do_reload(uint32_t now) {
    GyroProfile p;
    gyro_profile_set_defaults(&p);
    bool ok = gyro_profile_load(g_ini_path, g_title_id, &p);
    if (ok) {
        g_p = p;
        gyro_set_profile(&g_p);
        g_unsaved = false;
        notify_now(now, "GYRO MENU\nReloaded from gyroaim.ini");
    } else {
        notify_now(now, "GYRO MENU\nReload failed (file missing or unreadable)");
    }
    g_notify_pending = true;
}

// ---- open / close -------------------------------------------------------
static void open_menu(int32_t handle, uint32_t cur_buttons, uint32_t now) {
    g_open = true;
    g_handle = handle;
    g_p = gyro_get_profile();
    g_armed = ~cur_buttons;       // buttons still held from the combo can't act
    g_prev_eff = 0;
    g_hold_btn = 0;
    g_repeat_n = 0;
    g_unsaved = false;
    g_recal_on_close = false;
    g_notify_pending = true;      // item toast follows the help toast
    platform_set_lightbar(handle, MENU_LIGHTBAR_R, MENU_LIGHTBAR_G, MENU_LIGHTBAR_B);
    notify_now(now, "GYRO MENU\nUp/Down: select  Left/Right: change\n"
                    "X: toggle/reset  Square: save  O: close");
}

static void close_menu(uint32_t now) {
    g_open = false;
    g_wait_release = true;
    g_wait_start = now;
    g_notify_pending = false;
    g_hold_btn = 0;
    gyro_reset_aim_state();
    if (g_recal_on_close) {
        gyro_request_recalibration();
        g_recal_on_close = false;
    }
    notify_now(now, g_unsaved ? "Gyro menu closed\nChanges active, NOT saved (Square saves)"
                              : "Gyro menu closed");
}

// ---- per-button actions ---------------------------------------------------
static void do_dir(uint32_t btn, int mult, bool repeat) {
    if (btn == SCE_PAD_BUTTON_UP) {
        if (g_sel > 0) g_sel--;
        else if (!repeat) g_sel = ITEM_COUNT - 1;
    } else if (btn == SCE_PAD_BUTTON_DOWN) {
        if (g_sel < ITEM_COUNT - 1) g_sel++;
        else if (!repeat) g_sel = 0;
    } else if (btn == SCE_PAD_BUTTON_LEFT) {
        adjust_value(-1, mult);
    } else if (btn == SCE_PAD_BUTTON_RIGHT) {
        adjust_value(+1, mult);
    }
    g_notify_pending = true;
}

static void do_cross(uint32_t now) {
    const MenuItem* it = &kItems[g_sel];
    switch (it->kind) {
        case K_BOOL:
            adjust_value(*(const bool*)((const uint8_t*)&g_p + it->offset) ? -1 : +1, 1);
            g_notify_pending = true;
            break;
        case K_SCOPE:
            adjust_value(g_scope_all ? -1 : +1, 1);
            g_notify_pending = true;
            break;
        case K_FLOAT:
        case K_INT:
            reset_item_to_default();
            g_notify_pending = true;
            break;
        case K_ACTION:
            if (it->action == A_RECAL) {
                g_recal_on_close = true;
                notify_now(now, "GYRO MENU\nWill recalibrate when the menu closes.\n"
                                "Put the controller down and keep it still.");
                g_notify_pending = true;
            } else if (it->action == A_SAVE) {
                do_save(now);
            } else if (it->action == A_RELOAD) {
                do_reload(now);
            }
            break;
    }
}

// ---- public API -------------------------------------------------------------
void menu_init(const char* ini_path, const char* title_id) {
    snprintf(g_ini_path, sizeof(g_ini_path), "%s", ini_path != NULL ? ini_path : "");
    snprintf(g_title_id, sizeof(g_title_id), "%s", title_id != NULL ? title_id : "");
    g_open = false;
    g_handle = -1;
    g_sel = 0;
    g_scope_all = false;
    g_unsaved = false;
    g_prev_combo = false;
    g_wait_release = false;
    g_notify_pending = false;
    g_notified_once = false;
    g_backup_done = false;
}

bool menu_is_open(void) {
    return g_open;
}

bool menu_process_sample(int32_t handle, ScePadData* pData) {
    if (!pData->connected) return false;
    uint32_t now = platform_time_ms();
    uint32_t cur = pData->buttons;

    if (!g_open) {
        bool just_left_wait = false;
        if (g_wait_release && handle == g_handle) {
            if (cur == 0 || (uint32_t)(now - g_wait_start) > MENU_RELEASE_TIMEOUT_MS) {
                g_wait_release = false;
                just_left_wait = true;
            } else {
                neutralize(pData);
                return true;
            }
        }

        GyroProfile prof = gyro_get_profile();
        if (!prof.menu_enabled || prof.menu_buttons == 0) {
            g_prev_combo = false;
            return false;
        }
        uint32_t mask = (uint32_t)prof.menu_buttons;
        bool combo = ((cur & mask) == mask);
        bool edge = combo && !g_prev_combo;
        g_prev_combo = combo;
        if (just_left_wait) {
            // Never open straight out of the post-close masking window,
            // even if the combo happens to still be held.
            return false;
        }
        if (!edge) return false;

        open_menu(handle, cur, now);
        neutralize_menu_only(pData);
        return true;
    }

    // ---- menu is open ----
    if (handle != g_handle) return false;   // other controllers play on
    neutralize_menu_only(pData);

    g_armed |= ~cur;
    uint32_t eff = cur & g_armed;
    uint32_t pressed = eff & ~g_prev_eff;
    g_prev_eff = eff;

    if (pressed & (SCE_PAD_BUTTON_CIRCLE | SCE_PAD_BUTTON_TRIANGLE)) {
        close_menu(now);
        return true;
    }
    if (pressed & SCE_PAD_BUTTON_SQUARE) do_save(now);
    if (pressed & SCE_PAD_BUTTON_CROSS) do_cross(now);

    uint32_t dir_pressed = pressed & MENU_DIR_BUTTONS;
    if (dir_pressed != 0) {
        uint32_t btn = dir_pressed & (~dir_pressed + 1u);   // lowest set bit
        g_hold_btn = btn;
        g_next_repeat = now + MENU_REPEAT_DELAY_MS;
        g_repeat_n = 0;
        do_dir(btn, 1, false);
    } else if (g_hold_btn != 0) {
        if ((eff & g_hold_btn) == 0) {
            g_hold_btn = 0;
        } else if ((int32_t)(now - g_next_repeat) >= 0) {
            g_repeat_n++;
            g_next_repeat = now + MENU_REPEAT_INTERVAL_MS;
            do_dir(g_hold_btn, g_repeat_n >= MENU_FAST_AFTER_REPEATS ? MENU_FAST_MULT : 1, true);
        }
    }

    flush_notify(now);
    return true;
}
