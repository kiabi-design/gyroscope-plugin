// In-game settings menu for the gyro-aim plugin. See menu.h for the
// player-facing description and controls.
//
// Design notes
// ------------
// * The game keeps running. While the menu is open only the buttons the
//   menu captures (D-pad, MenuSelectButtons, MenuBackButtons) are removed
//   from pData->buttons; everything else, sticks, triggers and the gyro
//   aiming itself keep working, so values can be tuned live. After the
//   menu closes the captured buttons stay hidden until released once (or a
//   short timeout) so the closing press doesn't leak into the game.
//   The very first sample(s) of the open combo (e.g. R1 pressed a few ms
//   before LEFT) are seen by the game -- unavoidable without delaying
//   input; R1 is not captured at all.
// * Rendering: overlay.c draws menu_get_view() on screen when the overlay
//   backend is active; otherwise this file shows system notifications
//   (throttled) instead. Both show the same state.
// * Edits are applied LIVE (gyro_set_profile on every change) and only
//   written to gyroaim.ini when the player picks "Save".
// * Timing uses platform_time_ms(), never sample counts, so hold-to-repeat
//   feels the same at any polling rate.
#include "menu.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "gyro.h"
#include "gyro_common.h"
#include "overlay.h"
#include "platform.h"

#define MENU_REPEAT_DELAY_MS 350
#define MENU_REPEAT_INTERVAL_MS 70
#define MENU_FAST_AFTER_REPEATS 12
#define MENU_FAST_MULT 5
#define MENU_NOTIFY_MIN_INTERVAL_MS 600   // notification fallback only
#define MENU_RELEASE_TIMEOUT_MS 1500
#define MENU_STATUS_MS 3000

#define MENU_DPAD (SCE_PAD_BUTTON_UP | SCE_PAD_BUTTON_DOWN | SCE_PAD_BUTTON_LEFT | SCE_PAD_BUTTON_RIGHT)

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
_Static_assert(sizeof(kItems) / sizeof(kItems[0]) <= MENU_VIEW_MAX_ITEMS, "increase MENU_VIEW_MAX_ITEMS");

// ---- state ------------------------------------------------------------
static char g_ini_path[160];
static char g_title_id[32];

static volatile bool g_open = false;
static int32_t g_handle = -1;           // pad that opened the menu
static GyroProfile g_p;                 // working copy while open
static volatile int g_sel = 0;
static bool g_scope_all = false;        // save target: false = this game
static bool g_unsaved = false;
static bool g_backup_done = false;

static bool g_prev_combo = false;       // open-combo edge detector
static bool g_wait_release = false;     // hiding captured buttons after close
static uint32_t g_wait_start = 0;
static uint32_t g_wait_mask = 0;

static uint32_t g_armed = 0;            // buttons allowed to act (released
                                        // at least once since opening)
static uint32_t g_prev_eff = 0;
static bool g_prev_select = false;
static bool g_prev_back = false;
static uint32_t g_hold_btn = 0;
static uint32_t g_next_repeat = 0;
static int g_repeat_n = 0;

static bool g_notify_pending = false;
static uint32_t g_last_notify_ms = 0;
static bool g_notified_once = false;

static char g_status[72];
static uint32_t g_status_until = 0;
static volatile uint32_t g_version = 0;

static void touch_view(void) { g_version++; }

// ---- helpers ----------------------------------------------------------
static float snap_clamp(float v, float step, float lo, float hi) {
    if (step > 0.0f) v = roundf(v / step) * step;
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    return v;
}

static void item_value_text(int idx, char* out, size_t n) {
    const MenuItem* it = &kItems[idx];
    const uint8_t* base = (const uint8_t*)&g_p;
    switch (it->kind) {
        case K_BOOL:
            snprintf(out, n, "%s", *(const bool*)(base + it->offset) ? "ON" : "OFF");
            break;
        case K_FLOAT:
            snprintf(out, n, it->fmt, (double)*(const float*)(base + it->offset));
            break;
        case K_INT:
            snprintf(out, n, "%d", *(const int*)(base + it->offset));
            break;
        case K_SCOPE:
            if (g_scope_all) snprintf(out, n, "ALL games");
            else if (g_title_id[0] != '\0') snprintf(out, n, "%s", g_title_id);
            else snprintf(out, n, "this game");
            break;
        case K_ACTION:
        default:
            out[0] = '\0';
            break;
    }
}

static void buttons_to_text(uint32_t mask, char* out, size_t n) {
    static const struct { uint32_t bit; const char* name; } kNames[] = {
        { SCE_PAD_BUTTON_L1, "L1" }, { SCE_PAD_BUTTON_R1, "R1" },
        { SCE_PAD_BUTTON_L3, "L3" }, { SCE_PAD_BUTTON_R3, "R3" },
        { SCE_PAD_BUTTON_OPTIONS, "OPTIONS" }, { SCE_PAD_BUTTON_TOUCH_PAD, "TOUCHPAD" },
        { SCE_PAD_BUTTON_CROSS, "X" }, { SCE_PAD_BUTTON_CIRCLE, "O" },
        { SCE_PAD_BUTTON_SQUARE, "SQUARE" }, { SCE_PAD_BUTTON_TRIANGLE, "TRIANGLE" },
        { SCE_PAD_BUTTON_UP, "UP" }, { SCE_PAD_BUTTON_DOWN, "DOWN" },
        { SCE_PAD_BUTTON_LEFT, "LEFT" }, { SCE_PAD_BUTTON_RIGHT, "RIGHT" },
    };
    out[0] = '\0';
    for (size_t i = 0; i < sizeof(kNames) / sizeof(kNames[0]); i++) {
        if (!(mask & kNames[i].bit)) continue;
        if (out[0] != '\0') strncat(out, "+", n - strlen(out) - 1);
        strncat(out, kNames[i].name, n - strlen(out) - 1);
    }
}

static void set_status(uint32_t now, const char* text) {
    snprintf(g_status, sizeof(g_status), "%s", text);
    g_status_until = now + MENU_STATUS_MS;
    touch_view();
    if (!overlay_is_active()) {
        platform_notify(text);
        g_last_notify_ms = now;
        g_notified_once = true;
    }
}

// Notification fallback: one throttled toast with the selected item.
static void flush_notify(uint32_t now) {
    if (!g_notify_pending) return;
    if (overlay_is_active()) { g_notify_pending = false; return; }
    if (g_notified_once && (uint32_t)(now - g_last_notify_ms) < MENU_NOTIFY_MIN_INTERVAL_MS) return;
    char val[40], text[160];
    item_value_text(g_sel, val, sizeof(val));
    snprintf(text, sizeof(text), "GYRO MENU %d/%d%s\n%s%s%s", g_sel + 1, ITEM_COUNT,
             g_unsaved ? " *" : "", kItems[g_sel].label, val[0] ? ": " : "", val);
    g_notify_pending = false;
    platform_notify(text);
    g_last_notify_ms = now;
    g_notified_once = true;
}

static void apply_live(void) {
    gyro_set_profile(&g_p);
    g_unsaved = true;
    touch_view();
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
            touch_view();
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

static void value_to_ini_text(const MenuItem* it, char* out, size_t n) {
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
    bool existed = ini_table_read_from_file(table, g_ini_path);
    if (existed) backup_once();

    const char* section = (!g_scope_all && g_title_id[0] != '\0') ? g_title_id : "default";
    bool has_title_section = (g_title_id[0] != '\0') && (_ini_section_find(table, g_title_id) != NULL);

    for (int i = 0; i < ITEM_COUNT; i++) {
        const MenuItem* it = &kItems[i];
        if (it->key == NULL) continue;
        char val[32];
        value_to_ini_text(it, val, sizeof(val));
        ini_table_create_entry(table, section, it->key, val);
        // Saving for ALL games: keep an existing per-title override of the
        // same key in sync, otherwise it would keep winning over [default].
        if (g_scope_all && has_title_section && ini_table_check_entry(table, g_title_id, it->key)) {
            ini_table_create_entry(table, g_title_id, it->key, val);
        }
    }

    bool ok = ini_table_write_to_file(table, g_ini_path);
    ini_table_destroy(table);
    return ok;
}

static void do_save(uint32_t now) {
    if (save_to_ini()) {
        g_unsaved = false;
        char text[80];
        snprintf(text, sizeof(text), "Saved to gyroaim.ini [%s]",
                 (!g_scope_all && g_title_id[0] != '\0') ? g_title_id : "default");
        set_status(now, text);
    } else {
        set_status(now, "SAVE FAILED - cannot write gyroaim.ini");
    }
    g_notify_pending = true;
}

static void do_reload(uint32_t now) {
    GyroProfile p;
    gyro_profile_set_defaults(&p);
    if (gyro_profile_load(g_ini_path, g_title_id, &p)) {
        g_p = p;
        gyro_set_profile(&g_p);
        g_unsaved = false;
        set_status(now, "Reloaded from gyroaim.ini");
    } else {
        set_status(now, "Reload failed (file missing or unreadable)");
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
    g_prev_select = g_prev_back = false;
    g_hold_btn = 0;
    g_repeat_n = 0;
    g_unsaved = false;
    g_status[0] = '\0';
    g_notify_pending = true;
    touch_view();
    if (!overlay_is_active()) {
        platform_notify("GYRO MENU\nD-pad: select / change value\n"
                        "TOUCHPAD: toggle / reset   OPTIONS: close");
        g_last_notify_ms = now;
        g_notified_once = true;
    }
}

static void close_menu(uint32_t now, uint32_t capture) {
    g_open = false;
    g_wait_release = true;
    g_wait_start = now;
    g_wait_mask = capture;
    g_notify_pending = false;
    g_hold_btn = 0;
    g_status[0] = '\0';
    touch_view();
    if (!overlay_is_active()) {
        platform_notify(g_unsaved ? "Gyro menu closed\nChanges active, NOT saved"
                                  : "Gyro menu closed");
    }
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
    touch_view();
}

static void do_select(uint32_t now) {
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
                gyro_request_recalibration();
                set_status(now, "Recalibrating - keep the controller still");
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
    g_status[0] = '\0';
}

bool menu_is_open(void) {
    return g_open;
}

uint32_t menu_view_version(void) {
    return g_version;
}

void menu_get_view(MenuView* out) {
    memset(out, 0, sizeof(*out));
    out->open = g_open;
    if (!out->open) return;
    out->unsaved = g_unsaved;
    out->count = ITEM_COUNT;
    out->selected = g_sel;
    for (int i = 0; i < ITEM_COUNT; i++) {
        snprintf(out->items[i].label, sizeof(out->items[i].label), "%s", kItems[i].label);
        item_value_text(i, out->items[i].value, sizeof(out->items[i].value));
        out->items[i].is_action = (kItems[i].kind == K_ACTION);
    }
    if (g_status[0] != '\0' && (int32_t)(platform_time_ms() - g_status_until) < 0) {
        snprintf(out->status, sizeof(out->status), "%s", g_status);
    }
    GyroProfile prof = gyro_get_profile();
    char sel[24], back[24];
    buttons_to_text((uint32_t)prof.menu_select_buttons, sel, sizeof(sel));
    buttons_to_text((uint32_t)prof.menu_back_buttons, back, sizeof(back));
    snprintf(out->hint, sizeof(out->hint), "D-pad:move  %s:OK  %s:close", sel, back);
}

bool menu_process_sample(int32_t handle, ScePadData* pData) {
    if (!pData->connected) return false;
    uint32_t now = platform_time_ms();
    uint32_t cur = pData->buttons;

    GyroProfile prof = gyro_get_profile();
    uint32_t select_mask = (uint32_t)prof.menu_select_buttons;
    uint32_t back_mask = (uint32_t)prof.menu_back_buttons;
    uint32_t capture = MENU_DPAD | select_mask | back_mask;

    if (!g_open) {
        // After closing keep hiding the captured buttons until released.
        if (g_wait_release && handle == g_handle) {
            if ((cur & g_wait_mask) == 0 || (uint32_t)(now - g_wait_start) > MENU_RELEASE_TIMEOUT_MS) {
                g_wait_release = false;
            } else {
                pData->buttons &= ~g_wait_mask;
            }
            uint32_t m = (uint32_t)prof.menu_buttons;
            g_prev_combo = (m != 0) && ((cur & m) == m);   // never open straight out of this window
            return false;
        }

        if (!prof.menu_enabled || prof.menu_buttons == 0) {
            g_prev_combo = false;
            return false;
        }
        uint32_t mask = (uint32_t)prof.menu_buttons;
        bool combo = ((cur & mask) == mask);
        bool edge = combo && !g_prev_combo;
        g_prev_combo = combo;
        if (!edge) return false;

        open_menu(handle, cur, now);
        pData->buttons &= ~capture;
        return true;
    }

    // ---- menu is open: the game keeps everything except captured buttons ----
    if (handle != g_handle) return false;   // other controllers play on
    pData->buttons &= ~capture;

    g_armed |= ~cur;
    uint32_t eff = cur & g_armed;
    uint32_t pressed = eff & ~g_prev_eff;
    g_prev_eff = eff;

    bool sel_now = (select_mask != 0) && ((eff & select_mask) == select_mask);
    bool back_now = (back_mask != 0) && ((eff & back_mask) == back_mask);
    bool sel_edge = sel_now && !g_prev_select;
    bool back_edge = back_now && !g_prev_back;
    g_prev_select = sel_now;
    g_prev_back = back_now;

    if (back_edge) {
        close_menu(now, capture);
        return true;
    }
    if (sel_edge) do_select(now);

    uint32_t dir_pressed = pressed & MENU_DPAD & ~(select_mask | back_mask);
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

    if (g_status[0] != '\0' && (int32_t)(now - g_status_until) >= 0) {
        g_status[0] = '\0';
        touch_view();
    }
    flush_notify(now);
    return true;
}
